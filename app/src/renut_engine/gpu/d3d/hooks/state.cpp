/**
 * @file    gpu/d3d/hooks/state.cpp
 * @brief   N&B's D3D state calls, hooked with the native ports (d3d_native.h).
 *
 * The render and sampler state setters are the ones N&B's state tables name
 * (D3D::InitializeApiState puts them into every device's dispatch table,
 * which the game's inline SetRenderState / SetSamplerState call through).
 * The rest are D3DDevice_Set* and the CDevice internals that write the ring.
 */
#include "renut_engine/gpu/ssasr_host50.h"  // ssasr-nx (2026-11-26, batch 4)
#include <rex/latched_switch.h>  // port 459
#include <cstring>

#include <rex/hook.h>

#include "renut_engine/gpu/banjo_renut_select.h"
#include <rex/types.h>

#include "renut_engine/gpu/d3d/d3d_native.h"
#include "renut_engine/gpu/d3d/d3d_native_setters.h"  // port 1402
#include "renut_engine/gpu/guest/guest_memory.h"
#include "renut_engine/gpu/banjo_renut_tuning.h"  // blur-nx (2026-11-10, port 76; its key 213): OcclusionQueriesOn
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/surfaces.h"  // blur-nx (2026-11-10, port 76; its key 215): NoteSurfaceHeader
#include "renut_engine/gpu/backend/queued.h"  // dmc_devil-nx: FlushDeferredVertices (D3DDevice_EndIndexedVertices_hook)
// Port 395 (Gears-NX): real occlusion queries (renut_occlusion_real)
#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/banjo_renut_record.h"  // record::ReportCounter
#include "renut_engine/gpu/banjo_renut_checks.h"  // port 1091: QueueKickFlush
#include "renut_engine/gpu/backend/render_thread.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/guest/command_buffers.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <plume_render_interface.h>
#if defined(PLUME_DEKO3D)
#include <plume_deko3d.h>
#endif
#include <algorithm>
#include <bit>
#include <chrono>
#include <thread>  // port 1091

#include <rex/cvar.h>
#include "renut_engine/gpu/d3d/gpu_constants_rule.h"  // port 2022 (tested)
#include "renut_engine/gpu/occlusion_count_rule.h"  // port 550 (tested)

// katamari-nx (2026-11-24, the collection screen's columns 2 and 4): the game's viewport and scissor calls as given,
// and what the device holds after each, for a short window.
REXCVAR_DEFINE_INT32(katamari_diag_viewport_log_s, 0, "Katamari/Debug",
                     "Diagnostic: this many seconds after the first SetViewport, log the next "
                     "katamari_diag_viewport_log_count SetViewport / SetScissorRect calls with their arguments and the "
                     "device's viewport and window scissor after each ([vplog]; 0 = off)");
REXCVAR_DEFINE_INT32(katamari_diag_viewport_log_count, 400, "Katamari/Debug",
                     "Diagnostic: how many calls katamari_diag_viewport_log_s logs");
// dmc_devil-nx (527367bb, its D3DDevice_EndVertices_hook; BUGLOG DMC-02): see D3DDevice_EndIndexedVertices_hook.
REXCVAR_DEFINE_BOOL(dmc_end_vertices_flush, true, "Banjo/Enhancements",
                    "dmc_devil-nx: the end of a Begin*Vertices draw (EndIndexedVertices, or XDK 21119's called "
                    "EndVertices, where a port binds the same body) queues the device's deferred draw at once, with "
                    "its vertices and indices as the game has written them, as an ordinary draw is queued at its call "
                    "(on the 360 the inline data is complete in the ring at End). Exact: the device's next hook "
                    "copied the same bytes. "
                    "Inert until a port binds the hook. false: the ring pointer restored only, as before")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

using namespace renut::gpu;

namespace {

// katamari_diag_viewport_log_s, read once (0: no [vplog]).
int32_t ViewportLogAt() {
  static std::atomic<int64_t> at_slot{std::numeric_limits<int64_t>::min()};  // port 1178
  return ::rex::LatchedInt(at_slot, [] { return REXCVAR_GET(katamari_diag_viewport_log_s); });
}
// Whether this call is in its window (game thread only): from that second for 15 s, calls
// that pass 'wanted' (the full-screen ones are thousands a frame), at most katamari_diag_viewport_log_count.
bool ViewportLogOn(bool wanted) {
  const int32_t at = ViewportLogAt();
  static const auto start = std::chrono::steady_clock::now();
  static int32_t left = REXCVAR_GET(katamari_diag_viewport_log_count);
  const auto since = std::chrono::steady_clock::now() - start;
  if (!wanted || left <= 0 || since < std::chrono::seconds(at) || since > std::chrono::seconds(at + 15))
    return false;
  --left;
  return true;
}

void ViewportLogAfter(const char *what, u32 device) {
  const native::Device d = native::ReadDevice(device);
  if (!d)
    return;
  const auto f = [&](u32 o) { return std::bit_cast<float>(d.W(o)); };
  const u32 tl = d.W(native::off::WindowScissorTL), br = d.W(native::off::WindowScissorBR);
  RGPU_INFO("[vplog]   after {}: viewport {} {} {} {} | scissor rect {} {} {} {} test {} | window {},{} - {},{} | "
            "vport x {} + {} y {} + {}",
            what, f(0x32E0), f(0x32E4), f(0x32E8), f(0x32EC), i32(d.W(0x32FC)), i32(d.W(0x3300)), i32(d.W(0x3304)),  // clos2-nx: 0x3160->0x32E0, 0x3164->0x32E4, 0x3168->0x32E8, 0x316C->0x32EC, 0x317C->0x32FC, 0x3180->0x3300, 0x3184->0x3304
            i32(d.W(0x3308)), d.W(0x3000), tl & 0x7FFF, (tl >> 16) & 0x7FFF, br & 0x7FFF, (br >> 16) & 0x7FFF,  // clos2-nx: 0x3188->0x3308, 0x2E48->0x3000
            f(0x2908), f(0x290C), f(0x2910), f(0x2914));
}

// Port 1402 (host code round, 2026-12-27): the function of a hook with a short way (QuickHook, below the hooks) is a call of its
// own, not part of the hook: what the short way leaves.
#define QUICK_HOOKS_REST [[gnu::noinline]]
// (Port 1402: the drawing device's calls take the short way, QuickHook below the hooks; these are what is left.)
template <u32 State>
void SetRenderStateHook(u32 device, u32 value) {
  native::SetRenderStateHooked(device, State, value);
}

template <u32 State>
void SetSamplerStateHook(u32 device, u32 sampler, u32 value) {
  native::SetSamplerStateHooked(device, sampler, State, value);
}

template <u32 State>
u32 GetRenderStateHook(u32 device) {
  return native::GetRenderState(device, State);
}

template <u32 State>
u32 GetSamplerStateHook(u32 device, u32 sampler) {
  return native::GetSamplerState(device, sampler, State);
}

// The device's AddRef of a resource it hands out (D3DResource_AddRef,
// resource.cpp).
u32 AddRefResource(u32 resource) {
  return native::AddRefResource(resource);
}

// D3DSurface *GetRenderTarget(D3DDevice*, DWORD Index) [0x82636ED0]
u32 D3DDevice_GetRenderTarget_hook(u32 device, u32 index) {
  const native::Device d = native::ReadDevice(device);
  const u32 surface = d && index < 4 ? d.W(native::off::RenderTargets + index * 4) : 0;
  if (surface)
    AddRefResource(surface);
  return surface;
}

// D3DSurface *GetDepthStencilSurface(D3DDevice*) [0x82636F10]
u32 D3DDevice_GetDepthStencilSurface_hook(u32 device) {
  const native::Device d = native::ReadDevice(device);
  const u32 surface = d ? d.W(native::off::DepthStencil) : 0;
  if (surface)
    AddRefResource(surface);
  return surface;
}

// D3DVertexBuffer *GetStreamSource(D3DDevice*, UINT StreamNumber,
//     UINT *pOffsetInBytes, UINT *pStride) [0x82636E40]: the offset is the
// stream's fetch constant address less the buffer's.
u32 D3DDevice_GetStreamSource_hook(u32 device, u32 stream, mapped_u32 offset, mapped_u32 stride) {
  const native::Device d = native::ReadDevice(device);
  if (!d || stream >= 16)
    return 0;
  const u32 buffer = d.W(native::off::StreamSources + stream * 4);
  u32 bytes = 0;
  if (buffer) {
    const u32 fetch = d.W(native::off::TextureFetch + (95 - stream) * 8);
    bytes = fetch - native::GpuAddress(GuestPtr<const be_u32>(buffer)[6]);
    AddRefResource(buffer);
  }
  if (offset)
    *offset = bytes;
  if (stride)
    *stride = u32(d.B(native::off::StreamStrides + stream)) << 2;
  return buffer;
}

// void D3DDevice_GetViewport(D3DDevice*, D3DVIEWPORT9*) [0x82244B18]
void D3DDevice_GetViewport_hook(u32 device, mapped_u32 viewport) {
  const native::Device d = native::ReadDevice(device);
  if (!d || !viewport)
    return;
  for (u32 i = 0; i < 4; ++i)  // fctidz, the low word
    viewport[i] = u32(native::TruncateToI64(d.F(d3d::kDeviceOffsetViewport + i * 4)));  // dmc_devil-nx: d3d.h's (katamari-nx: 0x3170->0x3160)
  viewport[4] = d.W(d3d::kDeviceOffsetViewport + 16);  // min z, 0x3170 (katamari-nx: 0x3180->0x3170)
  viewport[5] = d.W(d3d::kDeviceOffsetViewport + 20);  // max z, 0x3174 (katamari-nx: 0x3184->0x3174)
}

// void D3DDevice_SetClipPlane(D3DDevice*, DWORD Index, const float *pPlane) [0x826370E8]
void D3DDevice_SetClipPlane_hook(u32 device, u32 index, mapped_u32 plane) {
  native::Device d = native::DeviceOf(device);
  if (!d || !plane || index >= 6)
    return;
  const u32 words[4] = {plane[0], plane[1], plane[2], plane[3]};
  d.SetWords(0x2820 + index * 16, words);
  d.Dirty(4, u64(1) << (54 - index));
}

// void D3DDevice_SetVertexFetchConstant(D3DDevice*, UINT VertexFetchRegister,
//     D3DVertexBuffer*, UINT Offset) [0x82637138]: a vertex fetch slot of the
// 3 in a fetch constant, made a vertex fetch constant first.
void D3DDevice_SetVertexFetchConstant_hook(u32 device, u32 reg, u32 vertex_buffer, u32 offset) {
  native::Device d = native::DeviceOf(device);
  const auto *vb = vertex_buffer ? GuestPtr<const be_u32>(vertex_buffer) : nullptr;
  if (!d || !vb || reg > 0x5F)
    return;
  const u32 slot = (0x5F - reg) / 3;
  const u32 part = (0x5F - reg) - slot * 3;
  const u32 constant = native::off::TextureFetch + slot * 24;
  const u32 type = d.W(constant) & 3;
  if (type == 0 || type == 2)
    std::memset(d.bytes + constant, 0, 24);
  d.TouchRange(constant, 24);  // banjo-nx (2026-10-26, banjo_renut_tags)
  d.SetW(constant, native::Insert(d.W(constant), 1, 0, 2));
  d.Dirty(3, u64(1) << (31 - slot));
  d.SetW(constant + part * 8, native::GpuAddress(u32(vb[6]) + offset));
  d.SetW(constant + part * 8 + 4, native::Insert(u32(vb[7]) - offset, 1, 28, 2));
}

// The boolean and integer shader constants (D3DDevice_Set{Vertex,Pixel}
// ShaderConstant{B,I}): bits from 0x2780 (vertex) / 0x2790 (pixel), a word
// of x, y, z bytes each from 0x27A0 / 0x27E0.
void SetShaderConstantsB(u32 device, u32 base, u32 start, mapped_u32 data, u32 count) {
  native::Device d = native::DeviceOf(device);
  if (!d || !data)
    return;
  // pgr4-nx (2026-12-10, the main game thread's host code): each word's bits gathered and set once (SetW's
  // compare-on-set and mark once a word, not once a bool). The same words, the same marks.
  for (u32 i = 0; i < count;) {
    const u32 first = start & 31;
    const u32 n = std::min<u32>(32 - first, count - i);
    u32 mask = 0, bits = 0;
    for (u32 k = 0; k < n; ++k) {
      mask |= 1u << (first + k);
      bits |= (u32(data[i + k]) & 1) << (first + k);
    }
    const u32 word = base + (start >> 5) * 4;
    d.SetW(word, (d.W(word) & ~mask) | bits);
    i += n;
    start += n;
  }
  d.Dirty(4, u64(1) << 56);
}

void SetShaderConstantsI(u32 device, u32 base, u32 start, mapped_u32 data, u32 count) {
  native::Device d = native::DeviceOf(device);
  if (!d || !data)
    return;
  for (u32 i = 0; i < count; ++i) {
    const u32 x = u32(data[i * 4]) & 0xFF, y = u32(data[i * 4 + 1]) & 0xFF;
    const u32 z = u32(data[i * 4 + 2]) & 0xFF;
    d.SetW(base + (start + i) * 4, (z << 16) | (y << 8) | x);
  }
  d.Dirty(4, u64(1) << 56);
}

// void D3DDevice_SetVertexShaderConstantB(D3DDevice*, UINT StartRegister,
//     const BOOL*, UINT BoolCount) [0x821F0B40], and the others alike.
void D3DDevice_SetVertexShaderConstantB_hook(u32 device, u32 start, mapped_u32 data, u32 count) {
  SetShaderConstantsB(device, 0x2780, start, data, count);
}
void D3DDevice_SetPixelShaderConstantB_hook(u32 device, u32 start, mapped_u32 data, u32 count) {
  SetShaderConstantsB(device, 0x2790, start, data, count);
}
void D3DDevice_SetVertexShaderConstantI_hook(u32 device, u32 start, mapped_u32 data, u32 count) {
  SetShaderConstantsI(device, 0x27A0, start, data, count);
}
void D3DDevice_SetPixelShaderConstantI_hook(u32 device, u32 start, mapped_u32 data, u32 count) {
  SetShaderConstantsI(device, 0x27E0, start, data, count);
}

// void D3DDevice_EndIndexedVertices(D3DDevice*) [0x8263ED90]: the inline end
// of BeginIndexedVertices, back to the ring pointer it saved.
// dmc_devil-nx (527367bb): XDK 21119 ends both Begin*Vertices forms with a called D3DDevice_EndVertices (DmC's
// sub_8253A390, "D3DDevice_EndVertices / EndIndexedVertices"); a port at such an XDK binds this body there:
//   BANJO_RENUT_HOOK(sub_<its address>, D3DDevice_EndIndexedVertices_hook);
// The saved ring pointer is d3d.h's kDeviceOffsetVerticesRingEnd (0x3474 here, the literal before), the one
// BeginVertices / BeginIndexedVertices store, so a port's remap of d3d.h moves both.
void D3DDevice_EndIndexedVertices_hook(u32 device) {
  native::Device d = native::DeviceOf(device);
  if (d)
    d.SetW(native::off::Ring, d.W(d3d::kDeviceOffsetVerticesRingEnd));  // katamari-nx: 0x3484->0x3474
  // dmc_devil-nx (dmc_end_vertices_flush): the draw's data is complete here; queued now rather than at the device's
  // next hook (the same bytes: the game writes a Begin*Vertices draw's data only between Begin and End).
  static std::atomic<int8_t> flush_latch{0};  // port 459: latched without a guard
  const bool flush = ::rex::LatchedFlag(flush_latch, [&] { return bool(REXCVAR_GET(dmc_end_vertices_flush)); });
  if (flush && d)
    FlushDeferredVertices(device);
}

// void D3DDevice_SetTexture(D3DDevice*, DWORD Sampler, D3DBaseTexture*,
//     UINT64 PendingMask3) [0x821FE558]; the mask is the sampler's fetch
// constant bit, which the port derives from Sampler.
QUICK_HOOKS_REST void D3DDevice_SetTexture_hook(u32 device, u32 sampler, u32 texture) {
  namespace h50 = ::ssasr::host50;
  if (h50::CensusOn()) [[unlikely]] {  // ssasr-nx (2026-11-26, batch 4 #50, #8): its time, and whether it changed anything
    const native::Device d = native::DeviceAt(device);
    const uint64_t before = d ? native::g_touch[d.slot].chunks : 0;
    if (d)
      native::g_touch[d.slot].chunks = 0;
    const uint64_t t0 = h50::Ticks();
    native::SetTexture(d, sampler, texture);
    h50::Add(h50::kTextureTicks, h50::Ticks() - t0);
    h50::Add(h50::kTextureCalls);
    if (d) {
      if (!native::g_touch[d.slot].chunks)
        h50::Add(h50::kTextureSame);
      native::g_touch[d.slot].chunks |= before;
    }
    return;
  }
  native::SetTexture(native::DeviceAt(device), sampler, texture);
}

// void D3DDevice_SetStreamSource(D3DDevice*, UINT StreamNumber, D3DVertexBuffer*,
//     UINT OffsetInBytes, UINT Stride, UINT64 PendingMask3) [0x821F9438]
QUICK_HOOKS_REST void D3DDevice_SetStreamSource_hook(u32 device, u32 stream, u32 vertex_buffer, u32 offset,
                                    u32 stride) {
  namespace h50 = ::ssasr::host50;
  if (h50::CensusOn()) [[unlikely]] {  // ssasr-nx (2026-11-26, batch 4 #50, #12)
    const native::Device d = native::DeviceAt(device);
    const uint64_t before = d ? native::g_touch[d.slot].chunks : 0;
    if (d)
      native::g_touch[d.slot].chunks = 0;
    const uint64_t t0 = h50::Ticks();
    native::SetStreamSource(d, stream, vertex_buffer, offset, stride);
    h50::Add(h50::kStreamTicks, h50::Ticks() - t0);
    h50::Add(h50::kStreamCalls);
    if (d) {
      if (!native::g_touch[d.slot].chunks)
        h50::Add(h50::kStreamSame);
      native::g_touch[d.slot].chunks |= before;
    }
    return;
  }
  native::SetStreamSource(native::DeviceAt(device), stream, vertex_buffer, offset, stride);
}

// void D3DDevice_SetIndices(D3DDevice*, D3DIndexBuffer*) [0x821DE438]
QUICK_HOOKS_REST void D3DDevice_SetIndices_hook(u32 device, u32 index_buffer) {
  native::SetIndices(native::DeviceAt(device), index_buffer);
}

// void D3DDevice_SetVertexDeclaration(D3DDevice*, D3DVertexDeclaration*) [0x821D5060]
QUICK_HOOKS_REST void D3DDevice_SetVertexDeclaration_hook(u32 device, u32 declaration) {
  native::SetVertexDeclaration(native::DeviceAt(device), declaration);
}

// Port 1408 (host code round, 2026-12-27): the [vplog] diagnostic's side of the three hooks below, out of them: each does the
// whole call with its two lines and says so, or says that this call is not one to log.
[[gnu::cold, gnu::noinline]] bool LoggedSetViewport(u32 device, u32 viewport) {
  const auto *v = GuestPtr<const be_u32>(viewport);
  if (!v || !ViewportLogOn(u32(v[2]) <= 300 || u32(v[3]) <= 300))
    return false;
  RGPU_INFO("[vplog] SetViewport(struct {:08X}): {} {} {} {} z {} {}", viewport, u32(v[0]), u32(v[1]), u32(v[2]),
            u32(v[3]), std::bit_cast<float>(u32(v[4])), std::bit_cast<float>(u32(v[5])));
  native::SetViewport(native::DeviceOf(device), viewport);
  ViewportLogAfter("SetViewport", device);
  return true;
}
[[gnu::cold, gnu::noinline]] bool LoggedSetViewport(u32 device, float x, float y, float width, float height, float min_z,
                                                    float max_z) {
  if (!ViewportLogOn(width <= 300.0f || height <= 300.0f))
    return false;
  RGPU_INFO("[vplog] D3D::SetViewport(floats): {} {} {} {} z {} {}", x, y, width, height, min_z, max_z);
  native::SetViewport(native::DeviceOf(device), x, y, width, height, min_z, max_z);
  ViewportLogAfter("D3D::SetViewport", device);
  return true;
}
[[gnu::cold, gnu::noinline]] bool LoggedSetScissorRect(u32 device, mapped_u32 rect) {
  const i32 r[4] = {i32(u32(rect[0])), i32(u32(rect[1])), i32(u32(rect[2])), i32(u32(rect[3]))};
  if (!ViewportLogOn(!(r[0] == 0 && r[1] == 0 && ((r[2] == 65535 && r[3] == 65535) || (r[2] == 1280 && r[3] == 720)))))
    return false;
  RGPU_INFO("[vplog] SetScissorRect: {} {} {} {}", r[0], r[1], r[2], r[3]);
  native::SetScissorRect(native::DeviceOf(device), r[0], r[1], r[2], r[3]);
  ViewportLogAfter("SetScissorRect", device);
  return true;
}

// void D3DDevice_SetViewport(D3DDevice*, const D3DVIEWPORT9*) [0x821F2090]
QUICK_HOOKS_REST void D3DDevice_SetViewport_hook(u32 device, u32 viewport) {
  if (ViewportLogAt() > 0 && LoggedSetViewport(device, viewport)) [[unlikely]]
    return;
  native::SetViewport(native::DeviceAt(device), viewport);
}

// void D3D::SetViewport(D3DDevice*, float X, float Y, float Width, float Height,
//     float MinZ, float MaxZ) [0x821F2110]
void D3D_SetViewport_hook(u32 device, float x, float y, float width, float height, float min_z,
                          float max_z) {
  if (ViewportLogAt() > 0 && LoggedSetViewport(device, x, y, width, height, min_z, max_z)) [[unlikely]]
    return;
  native::SetViewport(native::DeviceAt(device), x, y, width, height, min_z, max_z);
}

// void D3DDevice_SetScissorRect(D3DDevice*, const RECT*) [0x821F2368]
QUICK_HOOKS_REST void D3DDevice_SetScissorRect_hook(u32 device, mapped_u32 rect) {
  if (!rect)
    return;
  if (ViewportLogAt() > 0 && LoggedSetScissorRect(device, rect)) [[unlikely]]
    return;
  native::SetScissorRect(native::DeviceAt(device), i32(u32(rect[0])), i32(u32(rect[1])),
                         i32(u32(rect[2])), i32(u32(rect[3])));
}

// void D3D::SetSurfaceClip(CDevice*, int, int, int, int) [0x821F2460]: the
// window scissor and per-tile clip packets, nothing else.
void D3D_SetSurfaceClip_hook(u32 /*device*/, u32, u32, u32, u32) {}

// void D3DDevice_SetRenderTarget(D3DDevice*, DWORD Index, D3DSurface*) [0x82248BD0]
QUICK_HOOKS_REST void D3DDevice_SetRenderTarget_hook(u32 device, u32 index, u32 surface) {
  NoteSurfaceHeader(surface);  // blur-nx (2026-11-10, port 76; its key 215: blur_renut_stack_surface_headers)
  native::SetRenderTarget(native::DeviceOf(device), index, surface);
}

// void D3DDevice_SetDepthStencilSurface(D3DDevice*, D3DSurface*) [0x82248FB0]
QUICK_HOOKS_REST void D3DDevice_SetDepthStencilSurface_hook(u32 device, u32 surface) {
  NoteSurfaceHeader(surface);  // blur-nx (2026-11-10, port 76; its key 215: blur_renut_stack_surface_headers)
  native::SetDepthStencilSurface(native::DeviceOf(device), surface);
}

// clos2-nx (2026-12-24): void D3DDevice_SetSurfaces(D3DDevice*, const D3DSURFACES*, DWORD Flags) (XDK 2.0.21256, 8267DE28,
// four calls in this game; the base's XDK has no such function): the depth buffer (+0) and the four targets (+4..+16) at
// once. Flags bit 0, while the device tiles (its flag 0x20): the tiling surfaces follow. The order gives the original's
// final state: the depth buffer and targets 1-3 first, then target 0, whose setter takes the surface info, the scissor
// and the viewport from target 0, or from the depth buffer when there is no target 0, and leaves them with neither.
void D3DDevice_SetSurfaces_hook(u32 device_va, u32 surfaces, u32 flags) {
  native::Device d = native::DeviceAt(device_va);
  const auto *s = GuestPtr<const be_u32>(surfaces);
  if (!d || !s)
    return;
  const u32 depth = s[0];
  const u32 targets[4] = {s[1], s[2], s[3], s[4]};
  NoteSurfaceHeader(depth);
  for (const u32 target : targets)
    NoteSurfaceHeader(target);
  if ((flags & 1) && (d.B(native::off::Flags) & 0x20)) {
    for (u32 i = 0; i < 4; ++i)
      d.SetW(native::off::TilingSurfaces + i * 4, targets[i]);
    d.SetW(native::off::TilingSurfaces + 16, depth);
    d.SetW(native::off::TilingSurfaces - 4, targets[0] ? targets[0] : depth);
  }
  native::SetDepthStencilSurface(d, depth);
  for (u32 i = 1; i < 4; ++i)
    native::SetRenderTarget(d, i, targets[i]);
  native::SetRenderTarget(d, 0, targets[0]);
}

// void D3D::SetSurfaceInfo(CDevice*, D3DSurface*) [0x82248F20]
void D3D_SetSurfaceInfo_hook(u32 device, u32 surface) {
  native::SetSurfaceInfo(native::DeviceOf(device), surface);
}

// void D3DDevice_SetPredication(D3DDevice*, DWORD PredicationMask) [0x821F9A48]
QUICK_HOOKS_REST void D3DDevice_SetPredication_hook(u32 device, u32 mask) {
  native::SetPredication(native::DeviceOf(device), mask);
}

// void D3DDevice_SetCommandBufferPredication(D3DDevice*, DWORD TilePredication,
//     DWORD RunPredication) [0x826411C0]
void D3DDevice_SetCommandBufferPredication_hook(u32 device, u32 tile_predication,
                                                u32 run_predication) {
  native::SetCommandBufferPredication(native::DeviceOf(device), tile_predication,
                                      run_predication);
}

// void D3DDevice_SetShaderGPRAllocation(D3DDevice*, DWORD Flags,
//     DWORD VertexShaderCount, DWORD PixelShaderCount) [0x821EFD38]
void D3DDevice_SetShaderGPRAllocation_hook(u32 device, u32 flags, u32 vertex_count,
                                           u32 pixel_count) {
  native::SetShaderGPRAllocation(native::DeviceOf(device), flags, vertex_count, pixel_count);
}

// void D3D::CleanupGprAllocationSetup(CDevice*) [0x82637208]
void D3D_CleanupGprAllocationSetup_hook(u32 device) {
  native::CleanupGprAllocationSetup(native::DeviceOf(device));
}

// void D3DDevice_SetScreenExtentQueryMode(D3DDevice*, D3DSCREENEXTENTQUERYMODE)
// [0x826414C0]
void D3DDevice_SetScreenExtentQueryMode_hook(u32 device, u32 mode) {
  native::SetScreenExtentQueryMode(native::DeviceOf(device), mode);
}

// void D3DDevice_UnsetAll(D3DDevice*) [0x82634C10]
void D3DDevice_UnsetAll_hook(u32 device) {
  native::UnsetAll(native::DeviceOf(device));
}

// void D3D::ResetAllState(CDevice*, BOOL) [0x82255C98]
void D3D_ResetAllState_hook(u32 device, u32 /*skip_packets*/) {
  native::ResetAllState(native::DeviceOf(device));
}

// void D3D::InvalidateConstants(D3DDevice*) [0x82634B90]
void D3D_InvalidateConstants_hook(u32 device) {
  native::InvalidateConstants(native::DeviceOf(device));
}

// void D3DDevice_BlockUntilIdle(D3DDevice*) [0x82640010] (IDA: the second
// D3D::InvalidateConstants): waits for the device's current fence (N&B calls
// it before releasing a device).
void D3DDevice_BlockUntilIdle_hook(u32 device) {
  native::InvalidateConstantsAndWait(native::DeviceOf(device));
}

} // namespace

// blur-nx (2026-11-10/11, port 76; its key 213: blur_renut_occlusion_queries): D3DQuery_GetData's answer. Renut runs no
// GPU packets, so the counts an occlusion query waits for never come: under Renut, Issue(END) leaves the sample blocks
// as they were (zeros, then whatever the memory held) and GetData said "not ready" to every query for ever, so whatever
// a game hides by a query was never drawn (Blur's light glows, the tail lights' red glow). AnswerOcclusionQuery, called
// before the game's own GetData runs, writes into every block of an issued occlusion query what the reference's GPU
// writes at the ZPASS event (the SDK's command_processor.cpp, ExecutePacketType3_EVENT_WRITE_ZPD): the block zeroed,
// Total_A and ZPass_A = 1000 samples passed (little-endian, as the GPU writes them), and clears the issue's fence word,
// which GetData compares with the GPU's read pointer: the counts are in.
// The query object as XDK 2.0.11164's GetData reads it (blur-nx, sub_8224CD70; D3DQuery_Issue is sub_8224CAE8, the two
// functions holding the 0xFFFFFEED sentinel): type 9 (occlusion) at +4, issued (bit 0x40) in the byte at +20, the fence
// at +24, up to 30 sample-block pointers from +28 and their number at +148, 64-byte blocks (END counts at +0, BEGIN at
// +32). A game at another XDK checks its own GetData against this before it registers it.
// Port 2021: XDK 2.0.5632's object marks an issued query elsewhere (occlusion_count_rule.h QueryForm): a game of that XDK
// registers RENUT_D3DQUERY_GETDATA_HOOK_5632 instead (Juiced 2: sub_82394C98).
// Not hooked in the base: Beautiful Katamari's XDK 2.0.5632 image links no D3DQuery_Issue / GetData (no instruction or
// data word of it holds 0xFFFFFEED). A game whose image has GetData adds RENUT_D3DQUERY_GETDATA_HOOK(sub_<address>) to
// the hook list below (or calls AnswerOcclusionQuery from a GetData hook of its own), and runs post-codegen again
// (tools/post_codegen.py: direct_calls.py --redo) so GetData's callers go through the hooked entry.
namespace renut::gpu::native {
namespace {
constexpr u32 kQueryFakeSamples = 1000;  // the SDK's query_occlusion_fake_sample_count
u32 QueryBe(const u8 *p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | u32(p[3]); }
void QueryLe(u8 *p, u32 v) {
  p[0] = u8(v);
  p[1] = u8(v >> 8);
  p[2] = u8(v >> 16);
  p[3] = u8(v >> 24);
}
}  // namespace

// blur-nx (2026-11-11, port 76; its key 213): a query block's physical address as the game's GetData forms it from a
// pointer at query +28: (p & 0x1FFFFFFF) + (((p >> 20) + 0x200) & 0x1000), read through the 0xC0000000 mapping. A
// pointer in the 0xE0000000 range (Blur's blocks: E6D8DFC0) is a page further on (the console's 4 KB offset of that
// range). Answers written at the pointer's own page were never read: GetData read the sentinel there and said not ready.
u32 QueryBlockPhysical(u32 p) { return (p & 0x1FFFFFFFu) + ((((p >> 20) + 0x200u) & 0x1000u)); }

// Port 395 (Gears-NX, StevensND/Gears-NX 1.0.0, 2026-11-20; renut_occlusion_real, off): real occlusion queries. A game
// that culls by occlusion queries (Gears' UE3 culls nearly everything it draws by them) read "1000 samples passed" for
// every one, so nothing behind a wall was ever culled. With this on (deko3d), the game's D3DQuery_Issue (a port's
// RENUT_D3DQUERY_ISSUE_HOOK) puts a samples-passed report of the GPU (DkCounter_SamplesPassed) into the render
// thread's stream at BEGIN and END, in order with the draws, into a ring of report pairs; AnswerOcclusionQuery (the
// port's RENUT_D3DQUERY_GETDATA_HOOK, blur_renut_occlusion_queries on) answers END minus BEGIN once the GPU has written
// both (each report's timestamp word, zeroed when its pair is handed out, no longer 0), and 1000 until then, as before:
// never a wait (UE3 spins on GetData until it is ready, so a query the GPU has not run yet reads visible instead of
// stalling the game on the GPU). Gears' console: 442,000 -> 317,000-335,000 draws a 10 s, GPU 28.5 -> 24.1 ms, render
// thread 23.2 -> 16.4 ms, 23 -> 26-27 fps; a picture change only in that culled primitives are not drawn, as on the 360.
// The query object's layout (the type at +4, the issued state, the fence, the blocks and their count) is the XDK's:
// this file's is Blur's XDK; Gears' 2.0.3529 had to change AnswerOcclusionQuery's offsets (its docs/gears-notes.md).
REXCVAR_DEFINE_BOOL(renut_occlusion_real, false, "Banjo/Renut",
                    "deko3d, with blur_renut_occlusion_queries and a port's D3DQuery_Issue and GetData hooks: occlusion "
                    "queries answered with the GPU's real count of samples passed when it is in by the time the game "
                    "asks (visible until then): primitives behind walls culled as on the 360 (Gears-NX: 23 -> 26-27 "
                    "fps). false: every query reads 1000 samples passed, as before")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// Port 1089 (clos2-nx's renut_occlusion_guest_samples in OcclusionSamples, BAO-NX's memo; 2026-12-26; reworked).
// (a) OcclusionSamples gave the host's samples where OcclusionLatest gave the guest's: with MSAA or a render scale the
// count was that many times too high, and a game that takes a ratio of it (a lens flare's strength) drew it wrong.
// (b) An answer read a pair's reports from CPU-uncached memory up to six times, and UE3 asks for each query about four
// times (115,000 answers for 28,071 pairs in one of BAO-NX's windows): a pair's answer is kept from its first, and a pair
// not in yet costs one read (its END report's timestamp).
REXCVAR_DEFINE_BOOL(renut_occlusion_guest_samples, true, "Renut",
                    "renut_occlusion_real: a query's count is given in the guest's samples (the host's divided by the "
                    "render scale squared and the extra MSAA samples), as on the 360 (clos2-nx). false: the host's, as "
                    "before")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(renut_occlusion_memo, true, "Renut",
                    "renut_occlusion_real: a query's answer is kept once the GPU's count is in, instead of read again "
                    "from uncached memory each time the game asks (the same answer; BAO-NX). false: read every time")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// Port 1090 (clos2-nx, 2026-12-26; its default there: on): a query whose count is not in yet is answered with the newest
// count of the same query object that is, not with "1000 samples passed": Castlevania's flares flashed through the walls
// for the frame or two the GPU is behind. OFF by default: it holds only where a query object always asks about the same
// thing. Unreal hands its query objects round a pool, so an older count there is another primitive's, and one seen now
// would stay culled for a frame.
REXCVAR_DEFINE_BOOL(renut_occlusion_last_known, false, "Renut",
                    "renut_occlusion_real: a query whose count is not in yet is answered with the last count the same "
                    "query object had, not as visible (clos2-nx: no light flashing through walls). Off by default: a "
                    "game that reuses its query objects for other things (Unreal's pool) would read another object's "
                    "count and hide something in view for a frame")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// Port 1091 (Enslaved-NX, 2026-12-26; reworked): the console's GetData lets the game wait for the GPU's count. Here a
// count not in yet reads visible, and in Enslaved's heavy views the counts always came after the question, so nothing was
// culled just where it matters. With a bound on the wait, and kicks that let the GPU work beside the CPU
// (renut_kick_draws, backend/queued.cpp), 1,760 -> 948 draws and 22.9 -> 27.9 fps on its console. Off by default: it is
// timing, and only a game whose reports are submitted by the time it asks gains; the wait stops itself where they are not
// (gpu/occlusion_count_rule.h OcclusionWaitBudget).
REXCVAR_DEFINE_INT32(renut_occlusion_wait_us, 0, "Renut",
                     "renut_occlusion_real: how long all of a frame's occlusion answers together may wait for the GPU's "
                     "counts, in microseconds (Enslaved-NX: 60000, with renut_kick_draws 300); past it a query reads "
                     "visible. 0: never wait. Off by default: timing, per game")
    .range(0, 100000)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
constexpr u32 kOcclusionPairs = 4096;  // ~100 queries a frame: a pair is handed out again ~40 frames later
// Port 550 (fnxf_xiii-2, renut_edram_stencil): report pairs of the renderer's own draws inside an open query, after the
// query pairs in the same pool (OcclusionExcludeBeginLocked); a query pair keeps up to kExclusionsPerPair of them.
constexpr u32 kExcludePairs = 1024, kExclusionsPerPair = 4;  // (port 1988: up to four a query, for as long as its answer is out)
std::unique_ptr<plume::RenderQueryPool> g_occlusion_pool;           // render thread
std::atomic<const volatile uint64_t *> g_occlusion_words{nullptr};  // its memory (CPU uncached), 2 words a report
std::atomic<bool> g_occlusion_pool_asked{false};
std::mutex g_occlusion_mutex;
struct OcclusionPair {
  u32 pair = 0;
  bool ended = false;
  // pgr3-nx (2026-12-01, OcclusionLatest): the ended pairs this query object had before, newest first. A game that
  // issues the same query every frame and reads it before issuing it again (PGR3's sun glare) would never find its
  // newest pair in: under Renut the render thread and the GPU run a frame or two behind the game.
  u32 older[3] = {};
  u32 older_count = 0;
  uint64_t begun_ns = 0;  // pgr3-nx: when the newest pair's BEGIN was issued (steady clock), for OcclusionLatest
  u32 serial = 0;  // port 1089: this BEGIN's number
};
std::unordered_map<u32, OcclusionPair> g_occlusion_queries;  // by query object; g_occlusion_mutex
u32 g_occlusion_next = 0;
std::atomic<uint64_t> g_occlusion_counts[4];  // answered with a count above 0, with 0, not in yet, without a pair
// pgr3-nx (2026-12-01): host samples per guest sample of each pair's draws (the render thread's
// g_occlusion_draw_ratio at its END; 0: no draw between, taken as 1).
std::atomic<float> g_occlusion_ratio[kOcclusionPairs];
std::atomic<uint64_t> g_occlusion_memo[kOcclusionPairs];  // port 1089: OcclusionMemo of the pair's last answered BEGIN
// Port 550: each query pair's exclusions (the renderer's own draws while it was open: the numbers of their exclusion pairs);
// g_occlusion_mutex. Render thread: the open pair and the exclusion pairs' ring.
struct OcclusionExclusions {
  u32 number[kExclusionsPerPair] = {};
  u32 count = 0;
};
OcclusionExclusions g_occlusion_excl[kOcclusionPairs];
u32 g_occlusion_open_pair = UINT32_MAX;
OcclusionOwnPairs<kExcludePairs> g_occlusion_excl_pairs;
int64_t g_occlusion_excl_pending = -1;  // the number of the exclusion pair begun and not ended (-1: none)
}  // namespace
bool g_occlusion_query_open = false;  // render thread: between a BEGIN and its END (draw.cpp keeps such draws)
float g_occlusion_draw_ratio = 0.0f;  // render thread: render/draw.cpp's draws inside a query (pgr3-nx, port 1250)

bool RealOcclusionOn() {
#if defined(PLUME_DEKO3D)
  static std::atomic<int8_t> on_slot{0};  // port 1178
  const bool on = ::rex::LatchedFlag(on_slot, [] {
    return REXCVAR_GET(renut_occlusion_real) && IsDeko3D() && banjo::renut_gpu::OcclusionQueriesOn();
  });
  return on;
#else
  return false;
#endif
}

namespace {
void OcclusionReportLocked(u32 index) {
#if defined(PLUME_DEKO3D)
  VideoState &s = State();
  // Through the record wrapper: with the deko3d command stage (port 251) the list is the stage's proxy (plume's own call
  // on it aborted deko3d at the first query in Gears-NX).
  if (s.command_list && g_occlusion_pool)
    banjo::renut_gpu::record::ReportCounter(s.command_list, g_occlusion_pool.get(), index, 2);  // DkCounter_SamplesPassed
#else
  (void)index;
#endif
}
}  // namespace

// D3DQuery_Issue(query, flags), on the game's thread, after the game's own: BEGIN (flags bit 2) hands the query a pair
// and queues its first report, END (bit 1) its second; the draws between went into the stream in between (the deferred
// Begin*Vertices ones are flushed first).
void NoteOcclusionIssue(u32 query, u32 flags) {
  if (!RealOcclusionOn())
    return;
  const u8 *q = GuestPtr<u8>(query);
  if (!q || QueryBe(q + 4) != 9 || !(flags & 3))
    return;
  const u32 device_va = QueryBe(q);
  if (IsRecordingCommandBuffer(device_va))
    return;
  const volatile uint64_t *words = g_occlusion_words.load(std::memory_order_acquire);
  if (!words) {
    if (!g_occlusion_pool_asked.exchange(true)) {
      render_thread::Queue([] {
        VideoState &s = State();
        g_occlusion_pool = s.device ? s.device->createQueryPool((kOcclusionPairs + kExcludePairs) * 2) : nullptr;
#if defined(PLUME_DEKO3D)
        if (g_occlusion_pool)
          g_occlusion_words.store(plume::Deko3DQueryPoolWords(g_occlusion_pool.get()), std::memory_order_release);
#endif
        RGPU_INFO("[renut] occlusion queries: a ring of {} report pairs {} (renut_occlusion_real)", kOcclusionPairs,
                  g_occlusion_pool ? "made" : "NOT made");
      });
    }
    return;
  }
  FlushDeferredVertices(device_va);
  u32 index;
  {
    std::lock_guard lock(g_occlusion_mutex);
    if (flags & 2) {  // BEGIN
      const u32 serial = g_occlusion_next++;
      const u32 pair = serial % kOcclusionPairs;
      auto *w = const_cast<uint64_t *>(words) + size_t(pair) * 4;  // both reports' value and timestamp words
      w[0] = w[1] = w[2] = w[3] = 0;
      OcclusionPair next{pair, false};
      next.serial = serial;  // port 1089
      next.begun_ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch()).count());
      // pgr3-nx (2026-12-01): the query's earlier pairs kept, newest first (OcclusionLatest); OcclusionSamples (Gears)
      // reads only the newest, as before.
      if (const auto it = g_occlusion_queries.find(query); it != g_occlusion_queries.end()) {
        const OcclusionPair &was = it->second;
        if (was.ended)
          next.older[next.older_count++] = was.pair;
        for (u32 i = 0; i < was.older_count && next.older_count < 3; ++i)
          next.older[next.older_count++] = was.older[i];
      }
      g_occlusion_queries[query] = next;
      g_occlusion_excl[pair].count = 0;  // port 550: the pair's exclusions start again
      index = pair * 2;
    } else {  // END
      const auto it = g_occlusion_queries.find(query);
      if (it == g_occlusion_queries.end() || it->second.ended)
        return;
      it->second.ended = true;
      index = it->second.pair * 2 + 1;
    }
  }
  const bool begin = (flags & 2) != 0;
  render_thread::Queue([index, begin] {
    OcclusionReportLocked(index);
    // pgr3-nx (2026-12-01): the units of the pair's count, from the targets its draws went to (draw.cpp).
    if (begin)
      g_occlusion_draw_ratio = 0.0f;
    else
      g_occlusion_ratio[index / 2].store(g_occlusion_draw_ratio, std::memory_order_release);
    g_occlusion_query_open = begin;
    SteadyOffLocked();  // port 1600
    g_occlusion_open_pair = begin ? index / 2 : UINT32_MAX;  // port 550: the pair the renderer's own draws are taken off
  });
}

// Port 550 (fnxf_xiii-2, renut_edram_stencil; gpu/occlusion_count_rule.h): the renderer's own samples inside a query
// pair (its exclusions' report pairs); false while any of them is not written yet, or for good when one has gone to a later draw.
bool PairOwnSamples(u32 pair, const volatile uint64_t *words, uint64_t &own) {
  own = 0;
  OcclusionExclusions excl;
  {
    std::lock_guard lock(g_occlusion_mutex);
    excl = g_occlusion_excl[pair % kOcclusionPairs];
  }
  for (u32 i = 0; i < excl.count && i < kExclusionsPerPair; ++i) {
    const volatile uint64_t *w = words + size_t(kOcclusionPairs + g_occlusion_excl_pairs.Place(excl.number[i])) * 4;
    if (!w[1] || !w[3])
      return false;
    std::atomic_thread_fence(std::memory_order_acquire);  // port 1089: the counts after the timestamps
    own += OcclusionOwnSamples(w[0], w[2]);
    if (!g_occlusion_excl_pairs.Held(excl.number[i])) [[unlikely]]
      return false;
  }
  return true;
}

// Port 550 (renut_edram_stencil, render/draw.cpp EdramStencilFromColourLocked): render thread, State().mutex held. The
// renderer's own draws between these two, while a game query is open, are kept out of its count: a pair of reports of
// their own around them, taken off the query's when it is answered. Nothing while no query is open.
void OcclusionExcludeBeginLocked() {
  g_occlusion_excl_pending = -1;
  if (!RealOcclusionOn() || !g_occlusion_query_open || g_occlusion_open_pair >= kOcclusionPairs)
    return;
  const volatile uint64_t *words = g_occlusion_words.load(std::memory_order_acquire);
  if (!words)
    return;
  const u32 number = g_occlusion_excl_pairs.Take(), e = g_occlusion_excl_pairs.Place(number);
  auto *w = const_cast<uint64_t *>(words) + size_t(kOcclusionPairs + e) * 4;
  w[0] = w[1] = w[2] = w[3] = 0;
  OcclusionReportLocked((kOcclusionPairs + e) * 2);
  g_occlusion_excl_pending = int64_t(number);
}

// Port 1988: the open query can have one more pair taken off it (or there is none that counts).
bool OcclusionExcludeRoomLocked() {
  if (!RealOcclusionOn() || !g_occlusion_query_open || g_occlusion_open_pair >= kOcclusionPairs)
    return true;
  std::lock_guard lock(g_occlusion_mutex);
  return g_occlusion_excl[g_occlusion_open_pair].count < kExclusionsPerPair;
}

void OcclusionExcludeEndLocked() {
  if (g_occlusion_excl_pending < 0)
    return;
  const u32 number = u32(g_occlusion_excl_pending);
  g_occlusion_excl_pending = -1;
  OcclusionReportLocked((kOcclusionPairs + g_occlusion_excl_pairs.Place(number)) * 2 + 1);
  if (g_occlusion_open_pair >= kOcclusionPairs)
    return;
  std::lock_guard lock(g_occlusion_mutex);
  OcclusionExclusions &x = g_occlusion_excl[g_occlusion_open_pair];
  if (x.count < kExclusionsPerPair) {
    x.number[x.count++] = number;
  } else {
    static std::atomic<bool> told{false};
    if (!told.exchange(true))
      RGPU_INFO("[renut] occlusion queries: more than {} renderer draws in one query: the rest counted as the game's "
                "(renut_edram_stencil)", kExclusionsPerPair);
  }
}

// pgr3-nx (2026-12-01, the user: "please fix the sun glare"; renut_occlusion_real): the newest of a query object's
// pairs (its last BEGIN / END, then up to three before it) that the GPU has written both reports of, its count in
// guest samples (divided by g_occlusion_ratio: the render scale squared and the host's samples per pixel over the
// guest's). Unlike OcclusionSamples (Gears: the newest pair or visible), a game reading a query each frame before it
// issues it again gets a count a frame or two old.
// The answer (d3d_native.h OcclusionAnswer): kOcclusionIn with the count; kOcclusionPending while the query was issued
// under a second ago and no pair is in (a GetData hook answers "not ready", S_FALSE, as the console's D3D does while its
// GPU has not written the counts); kOcclusionNever for a query never issued (the console's GetData then sums blocks
// holding no counts: S_OK, 0 samples; PGR3's glare issues a query only after a GetData that said S_OK, so answering
// S_FALSE there stopped every glare query for good: Ryujinx run ryuglare4); kOcclusionStale when it has been pending
// for a second (a GPU that writes no reports: the hook answers as without real queries); kOcclusionOff.
int OcclusionLatest(u32 query, u32 &samples) {
  if (!RealOcclusionOn())
    return kOcclusionOff;
  const volatile uint64_t *words = g_occlusion_words.load(std::memory_order_acquire);
  if (!words)
    return kOcclusionNever;  // the pool is being made: its first query is issued after this answer
  u32 pairs[4];
  u32 count = 0;
  bool known = false;
  uint64_t begun_ns = 0;
  {
    std::lock_guard lock(g_occlusion_mutex);
    const auto it = g_occlusion_queries.find(query);
    if (it != g_occlusion_queries.end()) {
      known = true;
      begun_ns = it->second.begun_ns;
      if (it->second.ended)
        pairs[count++] = it->second.pair;
      for (u32 i = 0; i < it->second.older_count; ++i)
        pairs[count++] = it->second.older[i];
    }
  }
  bool in = false;
  for (u32 i = 0; i < count && !in; ++i) {
    const volatile uint64_t *w = words + size_t(pairs[i]) * 4;
    if (!w[1] || !w[3])
      continue;
    const uint64_t a = w[0], b = w[2];
    if (b < a)
      continue;
    uint64_t own = 0;  // port 550: the renderer's own draws inside it
    if (!PairOwnSamples(pairs[i], words, own))
      continue;
    float ratio = g_occlusion_ratio[pairs[i]].load(std::memory_order_acquire);
    if (!(ratio > 0.0f))
      ratio = 1.0f;
    samples = u32(std::min(double(OcclusionGameSamples(a, b, own)) / double(ratio) + 0.5, double(0xFFFFFFFFu)));
    g_occlusion_counts[samples ? 0 : 1].fetch_add(1, std::memory_order_relaxed);
    in = true;
  }
  int answer = kOcclusionIn;
  if (!in) {
    const uint64_t now_ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                         std::chrono::steady_clock::now().time_since_epoch()).count());
    answer = !known ? kOcclusionNever : now_ns - begun_ns < 1'000'000'000ull ? kOcclusionPending : kOcclusionStale;
    g_occlusion_counts[answer == kOcclusionPending ? 2 : 3].fetch_add(1, std::memory_order_relaxed);
  }
  static std::atomic<uint32_t> calls{0};
  const uint32_t n = calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (n <= 4 || n % 2000 == 0)
    RGPU_INFO("[renut] occlusion queries (renut_occlusion_real, OcclusionLatest), so far: {} with the GPU's count ({} "
              "of them 0 samples), {} not in yet, {} never issued or stale; this one {:08X}: {}",
              g_occlusion_counts[0].load() + g_occlusion_counts[1].load(), g_occlusion_counts[1].load(),
              g_occlusion_counts[2].load(), g_occlusion_counts[3].load(), query,
              in ? fmt::format("{} samples", samples)
                 : std::string(answer == kOcclusionPending ? "not in yet"
                               : answer == kOcclusionNever ? "never issued" : "stale"));
  return answer;
}

// Port 1089: the count of a pair whose reports are both in (the renderer's own draws off, in the guest's samples); false
// while they are not, or when the counter went back. The END report's timestamp is read first: the reports lie in memory
// the CPU reads uncached, and most questions asked too early end there. The fence keeps the counts from being read ahead
// of the timestamps that say they are written.
bool OcclusionPairCount(const volatile uint64_t *words, u32 pair, u32 &samples, bool &in) {
  static const bool guest = REXCVAR_GET(renut_occlusion_guest_samples);
  const volatile uint64_t *w = words + size_t(pair) * 4;
  uint64_t own = 0;  // port 550: the renderer's own draws inside it
  in = w[3] && w[1] && PairOwnSamples(pair, words, own);
  if (!in)
    return false;
  std::atomic_thread_fence(std::memory_order_acquire);
  const uint64_t a = w[0], b = w[2];
  if (b < a)
    return false;
  samples = OcclusionGuestCount(OcclusionGameSamples(a, b, own),
                                guest ? g_occlusion_ratio[pair].load(std::memory_order_acquire) : 1.0f);
  return true;
}

// Port 1091 (renut_occlusion_wait_us): waits for a pair's two reports within the burst's budget. The game's thread that asks. The burst's first wait asks for a kick, as the reports may still sit in the open list.
void OcclusionWaitIn(const volatile uint64_t *w, u32 device_va) {
  static const int64_t budget_us = REXCVAR_GET(renut_occlusion_wait_us);
  if (!budget_us || (w[3] && w[1]))
    return;
  const auto now = [] {
    return int64_t(std::chrono::duration_cast<std::chrono::microseconds>(
                       std::chrono::steady_clock::now().time_since_epoch()).count());
  };
  thread_local OcclusionWaitBudget budget;
  thread_local uint64_t bursts = 0, waited_us = 0, late = 0;
  budget.budget_us = budget_us;
  const int64_t start = now();
  bool first = false;
  const int64_t may = budget.Ask(start, first);
  if (first && ++bursts % 600 == 0)
    RGPU_INFO("[renut] renut_occlusion_wait_us: {} bursts of answers so far, {:.2f} ms waited in each, {} waits in vain",
              bursts, double(waited_us) / 1000.0 / double(bursts), late);
  if (!may)
    return;
  if (first) {
    FlushDeferredVertices(device_va);
    banjo::renut_gpu::checks::QueueKickFlush();
  }
  bool in = false;
  int64_t us = 0;
  while (us < may) {
    std::this_thread::sleep_for(std::chrono::microseconds(50));
    us = now() - start;
    if (w[3] && w[1]) {
      in = true;
      break;
    }
  }
  budget.Waited(start + us, us, in);
  waited_us += uint64_t(us);
  late += in ? 0 : 1;
}

// The samples GetData reads for an issued query: the GPU's count once both reports are in, else the fallback.
u32 OcclusionSamples(u32 query, u32 fallback) {
  if (!RealOcclusionOn())
    return fallback;
  const volatile uint64_t *words = g_occlusion_words.load(std::memory_order_acquire);
  static const bool memo_on = REXCVAR_GET(renut_occlusion_memo);              // port 1089
  static const bool last_known = REXCVAR_GET(renut_occlusion_last_known);    // port 1090
  OcclusionPair q;
  bool have = false;
  {
    std::lock_guard lock(g_occlusion_mutex);
    const auto it = g_occlusion_queries.find(query);
    if (it != g_occlusion_queries.end() && it->second.ended) {
      q = it->second;
      have = true;
    }
  }
  u32 samples = fallback;
  if (!have || !words) {
    g_occlusion_counts[3].fetch_add(1, std::memory_order_relaxed);
  } else if (u32 kept = 0; memo_on && OcclusionMemoOf(g_occlusion_memo[q.pair].load(std::memory_order_relaxed), q.serial, kept)) {
    samples = kept;  // port 1089: answered before
    g_occlusion_counts[samples ? 0 : 1].fetch_add(1, std::memory_order_relaxed);
  } else {
    OcclusionWaitIn(words + size_t(q.pair) * 4, QueryBe(GuestPtr<const u8>(query)));  // port 1091 (0: no wait)
    bool in = false;
    if (OcclusionPairCount(words, q.pair, samples, in) && memo_on)
      g_occlusion_memo[q.pair].store(OcclusionMemo(q.serial, samples), std::memory_order_relaxed);
    if (in) {
      g_occlusion_counts[samples ? 0 : 1].fetch_add(1, std::memory_order_relaxed);
    } else {
      g_occlusion_counts[2].fetch_add(1, std::memory_order_relaxed);
      for (u32 i = 0; last_known && !in && i < q.older_count; ++i)  // port 1090: the newest that is in
        OcclusionPairCount(words, q.older[i], samples, in);
    }
  }
  static std::atomic<uint32_t> calls{0};
  if ((calls.fetch_add(1, std::memory_order_relaxed) + 1) % 5000 == 0)
    RGPU_INFO("[renut] occlusion queries (renut_occlusion_real), so far: {} answered with the GPU's count ({} of them 0 "
              "samples: culled), {} not in yet (visible), {} without a pair (visible)",
              g_occlusion_counts[0].load() + g_occlusion_counts[1].load(), g_occlusion_counts[1].load(),
              g_occlusion_counts[2].load(), g_occlusion_counts[3].load());
  return samples;
}

bool AnswerOcclusionQuery(u32 query, QueryForm form) {
  if (!banjo::renut_gpu::OcclusionQueriesOn())
    return false;
  u8 *q = GuestPtr<u8>(query);
  if (!q || QueryBe(q + 4) != 9 || !QueryIssued(q, form))
    return false;
  const u32 blocks = std::min<u32>(QueryBe(q + 148), 30);
  // Port 395 (Gears-NX): the GPU's count in the first block and 0 in the rest with renut_occlusion_real; off, 1000 in
  // every block, as before.
  const bool real = RealOcclusionOn();
  u32 samples = real ? OcclusionSamples(query, kQueryFakeSamples) : kQueryFakeSamples;
  bool answered = false;
  for (u32 i = 0; i < blocks; ++i) {
    const u32 pointer = QueryBe(q + 28 + 4 * i);
    if (!pointer)
      continue;
    // Every issued query, not only blocks holding the sentinel (under Renut they hold zeros or leftover memory): the
    // reference's answer for every query is 1000 passed.
    u8 *block = GuestPhysicalPtr<u8>(QueryBlockPhysical(pointer));
    std::memset(block, 0, 64);
    QueryLe(block + 0, samples);   // Total_A
    QueryLe(block + 16, samples);  // ZPass_A
    if (real)
      samples = 0;  // port 395: the later blocks add nothing (the count is the first block's)
    answered = true;
  }
  if (answered) {
    std::memset(q + 24, 0, 4);
    static uint32_t logged = 0;
    if (logged++ < 4)
      RGPU_INFO("[renut] occlusion query {:08X}: {} block(s) answered with {} samples passed, as the reference's GPU "
                "does (blur_renut_occlusion_queries)", query, blocks, kQueryFakeSamples);
  }
  return answered;
}

// Port 1092 (Street12-NX, 2026-12-26; hardened): the XDK's occlusion query batches (resource type 12,
// D3DDevice_CreateOcclusionQueryBatch). The object keeps the number of queries at +24, the records of a query at +28, their
// bytes together at +32 (32 a record), the records issued at +36 and the data at +40, which it fills with 0xFFFFFEED; the
// batch's GetData locks the data and waits until the last issued record no longer holds that, which only the GPU's ZPASS
// events write: under Renut it waited for ever, and FIFA Street's loading of a match hung with it. As
// AnswerOcclusionQuery, called before the game's own GetData: each issued record that still holds the sentinel is zeroed
// and gets Total_A (+0) and ZPass_A (+16), little-endian, as the reference's GPU answers one (1000 samples each). A game
// takes the difference of two records, so every query then reads 0 samples; renut_occlusion_query_batches = 2 counts up by
// 1000 a record instead (every query seen) for a game that hides what a batch says is covered. Guarded: the type, the
// stride a whole number of records and at most 64 KB, at most 65,536 records, the data all in guest memory.
REXCVAR_DEFINE_INT32(renut_occlusion_query_batches, 1, "Renut",
                     "Answers to the XDK's occlusion query batches in a port that hooks their GetData "
                     "(RENUT_D3D_OCCLUSION_BATCH_GETDATA; without them it waits for ever, Street12-NX): 1 the "
                     "reference GPU's (1000 samples in each record), 2 a count rising by 1000 a record (every query "
                     "seen). 0: none, as before")
    .range(0, 2)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
[[maybe_unused]] void AnswerOcclusionQueryBatch(u32 batch) {
  static const int mode = REXCVAR_GET(renut_occlusion_query_batches);
  const u8 *b = mode ? GuestPtr<const u8>(batch) : nullptr;
  if (!b || (QueryBe(b) & 0xF) != 12)
    return;
  const u32 stride = QueryBe(b + 32), issued = QueryBe(b + 36), data_va = QueryBe(b + 40);
  if (!data_va || !stride || stride % kOcclusionRecordBytes || stride > 0x10000 || !issued || issued > 0x10000)
    return;
  const uint64_t bytes = uint64_t(stride) * issued;
  u8 *data = GuestPtr<u8>(data_va);
  if (!data || bytes > 0x10000000u || uint64_t(data_va) + bytes > 0xFFFFFFFFull)
    return;
  const u32 answered = AnswerOcclusionRecords(data, u32(bytes / kOcclusionRecordBytes), kQueryFakeSamples, mode == 2);
  static uint32_t logged = 0;
  if (answered && logged++ < 4)
    RGPU_INFO("[renut] occlusion query batch {:08X}: {} record(s) answered (renut_occlusion_query_batches = {})", batch,
              answered, mode);
}
}  // namespace renut::gpu::native

// Port 1092: the batch's GetData at the game's own address (FIFA Street: 82703DA0 in its module, XDK 2.0.20764): the
// records answered, then the game's own. The batch comes first; the other registers go through as they are. The base
// registers none; two lines here, the second written out in full (the post-codegen tools find hooks by their text):
//   RENUT_D3D_OCCLUSION_BATCH_GETDATA(sub_XXXXXXXX)
//   BANJO_RENUT_HOOK(sub_XXXXXXXX, renut_batch_get_data_sub_XXXXXXXX);
#define RENUT_D3D_OCCLUSION_BATCH_GETDATA(subroutine)                                                             \
  REX_IMPORT(__imp__##subroutine, renut_batch_get_data_original_##subroutine, u32(u32, u32, u32, u32, u32, u32)); \
  static u32 renut_batch_get_data_##subroutine(u32 batch, u32 a, u32 b, u32 c, u32 d, u32 e) {                    \
    ::renut::gpu::native::AnswerOcclusionQueryBatch(batch);                                                       \
    return renut_batch_get_data_original_##subroutine(batch, a, b, c, d, e);                                      \
  }

// blur-nx (2026-11-10/11, port 76; its key 213): D3DQuery_GetData(query, data, size, flags) at the game's own address:
// the answer above, then the game's GetData (its __imp__), whose result the game gets. Under the emulated renderer the
// game's GetData alone (BANJO_RENUT_HOOK). One line in the hook list: RENUT_D3DQUERY_GETDATA_HOOK(sub_8224CD70);
// (blur-nx's address; the base registers none, see AnswerOcclusionQuery). Port 2021: _5632 for a game of XDK 2.0.5632, whose
// query object marks an issued query in another byte.
#define RENUT_D3DQUERY_GETDATA_FORM(subroutine, form)                                                             \
  REX_IMPORT(__imp__##subroutine, renut_query_get_data_original_##subroutine, u32(u32, u32, u32, u32));          \
  static u32 renut_query_get_data_##subroutine(u32 query, u32 data, u32 size, u32 flags) {                        \
    ::renut::gpu::native::AnswerOcclusionQuery(query, ::renut::gpu::QueryForm::form);                             \
    return renut_query_get_data_original_##subroutine(query, data, size, flags);                                  \
  }                                                                                                               \
  BANJO_RENUT_HOOK(subroutine, renut_query_get_data_##subroutine)
#define RENUT_D3DQUERY_GETDATA_HOOK(subroutine) RENUT_D3DQUERY_GETDATA_FORM(subroutine, kBitAt20)
#define RENUT_D3DQUERY_GETDATA_HOOK_5632(subroutine) RENUT_D3DQUERY_GETDATA_FORM(subroutine, kByteAt16)

// Port 395 (Gears-NX; renut_occlusion_real): a port's D3DQuery_Issue (the device at query +0, flags bit 2 BEGIN, bit 1
// END), the game's own first, then the query's report into the render thread's stream. One line in the hook list:
// RENUT_D3DQUERY_ISSUE_HOOK(sub_82242AC0); (Gears' address; the base registers none).
#define RENUT_D3DQUERY_ISSUE_HOOK(subroutine)                                                                     \
  REX_IMPORT(__imp__##subroutine, renut_query_issue_original_##subroutine, void(u32, u32));                       \
  static void renut_query_issue_##subroutine(u32 query, u32 flags) {                                              \
    renut_query_issue_original_##subroutine(query, flags);                                                        \
    ::renut::gpu::native::NoteOcclusionIssue(query, flags);                                                       \
  }                                                                                                               \
  BANJO_RENUT_HOOK(subroutine, renut_query_issue_##subroutine)

// Port 629 (nier-nx dc28b744, 2026-12-08; LoLrD/nier-nx): the XDK's D3DDevice_GpuLoadShaderConstantF4Pointer(device,
// pixel, start, count, constant buffer, offset in vectors) loads a shader's float constants from a constant buffer by a
// LOAD_ALU_CONSTANT packet the game's own code writes into its ring, past every SetShaderConstantF: Renut never saw them
// (NieR's sky, many of its materials and every effect pass drew with the constants before). At the game's own address the
// constants are copied from the buffer (its data address at +24, as a vertex buffer's) into the device's m_Constants and
// their groups marked in m_Pending, as SetVertexShaderConstantF / SetPixelShaderConstantF do. Hardened: at most 256
// registers, the device, the buffer and its data checked. renut_gpu_load_shader_constants = false: the game's own
// function, as before. One line in the hook list: RENUT_GPU_LOAD_SHADER_CONSTANTS_HOOK(sub_8260C7D0); (NieR's address;
// the base registers none: Katamari does not call it).
REXCVAR_DEFINE_BOOL(renut_gpu_load_shader_constants, true, "Renut",
                    "A port's D3DDevice_GpuLoadShaderConstantF4Pointer (RENUT_GPU_LOAD_SHADER_CONSTANTS_HOOK) copies "
                    "the constants into the device as SetShaderConstantF does (nier-nx). false: the game's own "
                    "function, whose ring packet Renut does not read")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
namespace renut::gpu::native {
bool GpuLoadShaderConstantsOn() {
  static std::atomic<int8_t> on_slot{0};  // port 1178
  const bool on = ::rex::LatchedFlag(on_slot, [] { return bool(REXCVAR_GET(renut_gpu_load_shader_constants)); });
  return on;
}
void GpuLoadShaderConstantF4Pointer(u32 device_va, u32 pixel, u32 start, u32 count, u32 buffer_va, u32 offset) {
  auto *device = GuestPtr<d3d::Device>(device_va);
  const auto *buffer = GuestPtr<const be_u32>(buffer_va);
  if (!device || !buffer || !count || start >= 256)
    return;
  count = std::min(count, 256u - start);
  const u32 data_va = u32(buffer[6]) + offset * 16;
  const auto *data = GuestPtr<const u8>(data_va);
  if (!data)
    return;
  auto *registers = pixel ? device->m_Constants.PixelShaderF : device->m_Constants.VertexShaderF;
  std::memcpy(registers[start], data, size_t(count) * 16);
  const uint64_t mask = d3d::FloatConstantGroups(start, count);
  device->m_Pending[pixel ? 1 : 0] = uint64_t(device->m_Pending[pixel ? 1 : 0]) | mask;
  static uint32_t logged = 0;
  if (logged++ < 4)
    RGPU_INFO("[renut] GpuLoadShaderConstantF4Pointer: {} constants {}-{} from {:08X} (renut_gpu_load_shader_constants)",
              pixel ? "pixel" : "vertex", start, start + count - 1, data_va);
}
}  // namespace renut::gpu::native
#define RENUT_GPU_LOAD_SHADER_CONSTANTS_HOOK(subroutine)                                                           \
  REX_IMPORT(__imp__##subroutine, renut_gpu_load_constants_original_##subroutine,                                 \
             void(u32, u32, u32, u32, u32, u32));                                                                \
  static void renut_gpu_load_constants_##subroutine(u32 device, u32 pixel, u32 start, u32 count, u32 buffer,        \
                                                    u32 offset) {                                                   \
    if (::renut::gpu::native::GpuLoadShaderConstantsOn()) {                                                         \
      ::renut::gpu::native::GpuLoadShaderConstantF4Pointer(device, pixel, start, count, buffer, offset);            \
      return;                                                                                                       \
    }                                                                                                               \
    renut_gpu_load_constants_original_##subroutine(device, pixel, start, count, buffer, offset);                    \
  }                                                                                                                 \
  BANJO_RENUT_HOOK(subroutine, renut_gpu_load_constants_##subroutine)

// Port 2022 (juiced2-nx, EN07Z, 2026-12-28): the XDK's D3DDevice_GpuBeginShaderConstantF4(device, pixel, start, count) opens a
// packet of 'count' float constants in the ring and hands the game a pointer into it: the constants the game then writes there
// reach the GPU alone, past every SetShaderConstantF, and Renut drew with the ones before (all of Juiced 2's vertex and pixel
// constants go this way). At the game's own address the pointer is to the registers in the device's m_Constants instead, and their
// groups are marked in m_Pending; the next draw reads them there, after the game's writes. A call that names no registers of the
// 256 goes to the game's own function (the peer handed the game a null pointer to write through). One line in the hook list:
// RENUT_GPU_BEGIN_SHADER_CONSTANTS_HOOK(sub_82397038); (Juiced 2's address, XDK 2.0.5632; the base registers none: Katamari does
// not call it).
REXCVAR_DEFINE_BOOL(renut_gpu_begin_shader_constants, true, "Renut",
                    "A port's D3DDevice_GpuBeginShaderConstantF4 (RENUT_GPU_BEGIN_SHADER_CONSTANTS_HOOK) hands the game the "
                    "device's own constants to write (juiced2-nx). false: the game's own function, whose ring packet Renut does "
                    "not read")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
namespace renut::gpu::native {
// Where the game writes the constants; 0: the game's own function is to answer.
u32 GpuBeginShaderConstantF4(u32 device_va, u32 pixel, u32 start, u32 count) {
  static std::atomic<int8_t> on_slot{0};
  if (!::rex::LatchedFlag(on_slot, [] { return bool(REXCVAR_GET(renut_gpu_begin_shader_constants)); }))
    return 0;
  auto *device = GuestPtr<d3d::Device>(device_va);
  if (!device || !d3d::GpuConstantsInRange(pixel, start, count)) [[unlikely]] {
    static uint32_t logged = 0;
    if (logged++ < 4)
      RGPU_WARN("[renut] GpuBeginShaderConstantF4: device {:08X}, stage {}, {} constants from {}: left to the game's own function",
                device_va, pixel, count, start);
    return 0;
  }
  const uint64_t mask = d3d::FloatConstantGroups(start, count), pending = device->m_Pending[pixel];
  if (mask & ~pending)
    device->m_Pending[pixel] = pending | mask;
  constexpr u32 kFirst[2] = {u32(offsetof(d3d::Device, m_Constants) + offsetof(d3d::Constants, VertexShaderF)),
                             u32(offsetof(d3d::Device, m_Constants) + offsetof(d3d::Constants, PixelShaderF))};
  return device_va + kFirst[pixel] + start * 16;
}
}  // namespace renut::gpu::native
#define RENUT_GPU_BEGIN_SHADER_CONSTANTS_HOOK(subroutine)                                                          \
  REX_IMPORT(__imp__##subroutine, renut_gpu_begin_constants_original_##subroutine, u32(u32, u32, u32, u32));       \
  static u32 renut_gpu_begin_constants_##subroutine(u32 device, u32 pixel, u32 start, u32 count) {                 \
    const u32 at = ::renut::gpu::native::GpuBeginShaderConstantF4(device, pixel, start, count);                    \
    return at ? at : renut_gpu_begin_constants_original_##subroutine(device, pixel, start, count);                 \
  }                                                                                                                 \
  BANJO_RENUT_HOOK(subroutine, renut_gpu_begin_constants_##subroutine)

// Port 1402-1404 (host code round, 2026-12-27): the hooks' short way (QuickHook, banjo_renut_select.h): a call for the drawing
// device while SetterHot::plain names it (d3d_native.h) is done here, in the hook itself, with the setter's own body for
// that device (d3d_native_setters.h): one test for everything the general way asks, then the words compared and, when one
// differs, written and marked. The arguments are read as HostToGuestFunction reads them for the hook's function (r3 on; a
// float from f1 on). Any other device, or any switch off its default: false, and the hook's function runs as before.
namespace banjo::renut_gpu {
namespace {
namespace setters = ::renut::gpu::native::setters;
}  // namespace
#define RENUT_QUICK_STATE(state)                                                                         \
  RENUT_QUICK_HOOK(SetRenderStateHook<state>,                                                            \
                   setters::kRenderStateFns<setters::PlainDevice>[state](d, ctx.r4.u32); return true;)
#define RENUT_QUICK_SAMPLER(state)                                                                       \
  RENUT_QUICK_HOOK(SetSamplerStateHook<state>,                                                           \
                   if (ctx.r4.u32 >= setters::kTextureSamplers) [[unlikely]] return false;               \
                   setters::kSamplerStateFns<setters::PlainDevice>[state](d, ctx.r4.u32, ctx.r5.u32);    \
                   return true;)
// The states games set draw by draw; the others are set seldom and stay on the general way alone.
RENUT_QUICK_STATE(10) RENUT_QUICK_STATE(11) RENUT_QUICK_STATE(12) RENUT_QUICK_STATE(13) RENUT_QUICK_STATE(14)
RENUT_QUICK_STATE(15) RENUT_QUICK_STATE(16) RENUT_QUICK_STATE(18) RENUT_QUICK_STATE(19) RENUT_QUICK_STATE(20)
RENUT_QUICK_STATE(21) RENUT_QUICK_STATE(22) RENUT_QUICK_STATE(23) RENUT_QUICK_STATE(24) RENUT_QUICK_STATE(25)
RENUT_QUICK_STATE(26) RENUT_QUICK_STATE(27) RENUT_QUICK_STATE(28) RENUT_QUICK_STATE(29) RENUT_QUICK_STATE(30)
RENUT_QUICK_STATE(31) RENUT_QUICK_STATE(32) RENUT_QUICK_STATE(33) RENUT_QUICK_STATE(34) RENUT_QUICK_STATE(35)
RENUT_QUICK_STATE(50) RENUT_QUICK_STATE(51) RENUT_QUICK_STATE(52) RENUT_QUICK_STATE(53) RENUT_QUICK_STATE(76)
RENUT_QUICK_STATE(96) RENUT_QUICK_STATE(97)
RENUT_QUICK_SAMPLER(0) RENUT_QUICK_SAMPLER(1) RENUT_QUICK_SAMPLER(2) RENUT_QUICK_SAMPLER(4) RENUT_QUICK_SAMPLER(5)
RENUT_QUICK_SAMPLER(6) RENUT_QUICK_SAMPLER(7) RENUT_QUICK_SAMPLER(8) RENUT_QUICK_SAMPLER(9) RENUT_QUICK_SAMPLER(13)
RENUT_QUICK_HOOK(D3DDevice_SetTexture_hook, return setters::PlainSetTexture(d, ctx.r4.u32, ctx.r5.u32);)
RENUT_QUICK_HOOK(D3DDevice_SetStreamSource_hook,
                 return setters::PlainSetStreamSource(d, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);)
RENUT_QUICK_HOOK(D3DDevice_SetIndices_hook, return setters::PlainSetIndices(d, ctx.r4.u32);)
RENUT_QUICK_HOOK(D3DDevice_SetVertexDeclaration_hook,
                 if (d.ChangeW(setters::kVertexDeclaration, ctx.r4.u32) && setters::AsksForRecords())  // port 1831
                   ::renut::gpu::ask_ahead::Declaration(ctx.r4.u32);
                 return true;)
RENUT_QUICK_HOOK(D3DDevice_SetPredication_hook, setters::SetPredication(d.id, d.base, ctx.r4.u32); return true;)
RENUT_QUICK_HOOK(D3DDevice_SetViewport_hook, if (!ctx.r4.u32) [[unlikely]] return false;
                 setters::SetViewportWords(d.id, d.base, d.Guest(ctx.r4.u32)); return true;)
RENUT_QUICK_HOOK(D3DDevice_SetScissorRect_hook, if (!ctx.r4.u32) [[unlikely]] return false;
                 const be_u32 *const r = d.Guest(ctx.r4.u32);
                 setters::SetScissorRect(d, i32(u32(r[0])), i32(u32(r[1])), i32(u32(r[2])), i32(u32(r[3]))); return true;)
RENUT_QUICK_HOOK(D3DDevice_SetRenderTarget_hook, NoteSurfaceHeader(ctx.r5.u32);
                 setters::SetRenderTarget(d.id, d.base, ctx.r4.u32, ctx.r5.u32); return true;)
RENUT_QUICK_HOOK(D3DDevice_SetDepthStencilSurface_hook, NoteSurfaceHeader(ctx.r4.u32);
                 setters::SetDepthStencilSurface(d.id, d.base, ctx.r4.u32); return true;)
RENUT_QUICK_HOOK(D3D_SetSurfaceInfo_hook, setters::SetSurfaceInfo(d.id, d.base, ctx.r4.u32); return true;)
}  // namespace banjo::renut_gpu

// Render states, by their index in N&B's table (off_82E506F0).
BANJO_RENUT_HOOK(sub_8267B270, SetRenderStateHook<10>); // D3DDevice_SetRenderState_ZEnable  // clos2-nx: Katamari sub_824DC2F8, render state 10 setter (state table 0x82CB57B0 + 12 * 10, default 0x1)
BANJO_RENUT_HOOK(sub_8267B2E0, SetRenderStateHook<11>); // D3DDevice_SetRenderState_ZFunc  // clos2-nx: Katamari sub_824DC368, render state 11 setter (state table 0x82CB57B0 + 12 * 11, default 0x3)
BANJO_RENUT_HOOK(sub_8267B2B0, SetRenderStateHook<12>); // D3DDevice_SetRenderState_ZWriteEnable  // clos2-nx: Katamari sub_824DC338, render state 12 setter (state table 0x82CB57B0 + 12 * 12, default 0x1)
BANJO_RENUT_HOOK(sub_8267AB78, SetRenderStateHook<13>); // D3DDevice_SetRenderState_FillMode  // clos2-nx: Katamari sub_824DBBD8, render state 13 setter (state table 0x82CB57B0 + 12 * 13, default 0x0)
BANJO_RENUT_HOOK(sub_8267AB48, SetRenderStateHook<14>); // D3DDevice_SetRenderState_CullMode  // clos2-nx: Katamari sub_824DBBA8, render state 14 setter (state table 0x82CB57B0 + 12 * 14, default 0x6)
BANJO_RENUT_HOOK(sub_8267ABE0, SetRenderStateHook<15>); // D3DDevice_SetRenderState_AlphaBlendEnable  // clos2-nx: Katamari sub_824DBC40, render state 15 setter (state table 0x82CB57B0 + 12 * 15, default 0x0)
BANJO_RENUT_HOOK(sub_8267AF70, SetRenderStateHook<16>); // D3DDevice_SetRenderState_SeparateAlphaBlendEnable  // clos2-nx: Katamari sub_824DBFD0, render state 16 setter (state table 0x82CB57B0 + 12 * 16, default 0x0)
BANJO_RENUT_HOOK(sub_8267B098, SetRenderStateHook<17>); // D3DDevice_SetRenderState_BlendFactor  // clos2-nx: Katamari sub_824DC100, render state 17 setter (state table 0x82CB57B0 + 12 * 17, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267AD00, SetRenderStateHook<18>); // D3DDevice_SetRenderState_SrcBlend  // clos2-nx: Katamari sub_824DBD60, render state 18 setter (state table 0x82CB57B0 + 12 * 18, default 0x1)
BANJO_RENUT_HOOK(sub_8267AD90, SetRenderStateHook<19>); // D3DDevice_SetRenderState_DestBlend  // clos2-nx: Katamari sub_824DBDF0, render state 19 setter (state table 0x82CB57B0 + 12 * 19, default 0x0)
BANJO_RENUT_HOOK(sub_8267AC70, SetRenderStateHook<20>); // D3DDevice_SetRenderState_BlendOp  // clos2-nx: Katamari sub_824DBCD0, render state 20 setter (state table 0x82CB57B0 + 12 * 20, default 0x0)
BANJO_RENUT_HOOK(sub_8267AE90, SetRenderStateHook<21>); // D3DDevice_SetRenderState_SrcBlendAlpha  // clos2-nx: Katamari sub_824DBEF0, render state 21 setter (state table 0x82CB57B0 + 12 * 21, default 0x1)
BANJO_RENUT_HOOK(sub_8267AF00, SetRenderStateHook<22>); // D3DDevice_SetRenderState_DestBlendAlpha  // clos2-nx: Katamari sub_824DBF60, render state 22 setter (state table 0x82CB57B0 + 12 * 22, default 0x0)
BANJO_RENUT_HOOK(sub_8267AE20, SetRenderStateHook<23>); // D3DDevice_SetRenderState_BlendOpAlpha  // clos2-nx: Katamari sub_824DBE80, render state 23 setter (state table 0x82CB57B0 + 12 * 23, default 0x0)
BANJO_RENUT_HOOK(sub_8267ABA8, SetRenderStateHook<24>); // D3DDevice_SetRenderState_AlphaTestEnable  // clos2-nx: Katamari sub_824DBC08, render state 24 setter (state table 0x82CB57B0 + 12 * 24, default 0x0)
BANJO_RENUT_HOOK(sub_8267B008, SetRenderStateHook<25>); // D3DDevice_SetRenderState_AlphaRef  // clos2-nx: Katamari sub_824DC068, render state 25 setter (state table 0x82CB57B0 + 12 * 25, default 0x0)
BANJO_RENUT_HOOK(sub_8267B068, SetRenderStateHook<26>); // D3DDevice_SetRenderState_AlphaFunc  // clos2-nx: Katamari sub_824DC0D0, render state 26 setter (state table 0x82CB57B0 + 12 * 26, default 0x7)
BANJO_RENUT_HOOK(sub_8267B318, SetRenderStateHook<27>); // D3DDevice_SetRenderState_StencilEnable  // clos2-nx: Katamari sub_824DC3A0, render state 27 setter (state table 0x82CB57B0 + 12 * 27, default 0x0)
BANJO_RENUT_HOOK(sub_8267B358, SetRenderStateHook<28>); // D3DDevice_SetRenderState_TwoSidedStencilMode  // clos2-nx: Katamari sub_824DC3E0, render state 28 setter (state table 0x82CB57B0 + 12 * 28, default 0x0)
BANJO_RENUT_HOOK(sub_8267B3C0, SetRenderStateHook<29>); // D3DDevice_SetRenderState_StencilFail  // clos2-nx: Katamari sub_824DC448, render state 29 setter (state table 0x82CB57B0 + 12 * 29, default 0x0)
BANJO_RENUT_HOOK(sub_8267B3F8, SetRenderStateHook<30>); // D3DDevice_SetRenderState_StencilZFail  // clos2-nx: Katamari sub_824DC480, render state 30 setter (state table 0x82CB57B0 + 12 * 30, default 0x0)
BANJO_RENUT_HOOK(sub_8267B430, SetRenderStateHook<31>); // D3DDevice_SetRenderState_StencilPass  // clos2-nx: Katamari sub_824DC4B8, render state 31 setter (state table 0x82CB57B0 + 12 * 31, default 0x0)
BANJO_RENUT_HOOK(sub_8267B390, SetRenderStateHook<32>); // D3DDevice_SetRenderState_StencilFunc  // clos2-nx: Katamari sub_824DC418, render state 32 setter (state table 0x82CB57B0 + 12 * 32, default 0x7)
BANJO_RENUT_HOOK(sub_8267B530, SetRenderStateHook<33>); // D3DDevice_SetRenderState_StencilRef  // clos2-nx: Katamari sub_824DC5B8, render state 33 setter (state table 0x82CB57B0 + 12 * 33, default 0x0)
BANJO_RENUT_HOOK(sub_8267B550, SetRenderStateHook<34>); // D3DDevice_SetRenderState_StencilMask  // clos2-nx: Katamari sub_824DC5D8, render state 34 setter (state table 0x82CB57B0 + 12 * 34, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B570, SetRenderStateHook<35>); // D3DDevice_SetRenderState_StencilWriteMask  // clos2-nx: Katamari sub_824DC5F8, render state 35 setter (state table 0x82CB57B0 + 12 * 35, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B490, SetRenderStateHook<36>); // D3DDevice_SetRenderState_CCWStencilFail  // clos2-nx: Katamari sub_824DC518, render state 36 setter (state table 0x82CB57B0 + 12 * 36, default 0x0)
BANJO_RENUT_HOOK(sub_8267B4C8, SetRenderStateHook<37>); // D3DDevice_SetRenderState_CCWStencilZFail  // clos2-nx: Katamari sub_824DC550, render state 37 setter (state table 0x82CB57B0 + 12 * 37, default 0x0)
BANJO_RENUT_HOOK(sub_8267B500, SetRenderStateHook<38>); // D3DDevice_SetRenderState_CCWStencilPass  // clos2-nx: Katamari sub_824DC588, render state 38 setter (state table 0x82CB57B0 + 12 * 38, default 0x0)
BANJO_RENUT_HOOK(sub_8267B460, SetRenderStateHook<39>); // D3DDevice_SetRenderState_CCWStencilFunc  // clos2-nx: Katamari sub_824DC4E8, render state 39 setter (state table 0x82CB57B0 + 12 * 39, default 0x7)
BANJO_RENUT_HOOK(sub_8267B590, SetRenderStateHook<40>); // D3DDevice_SetRenderState_CCWStencilRef  // clos2-nx: Katamari sub_824DC618, render state 40 setter (state table 0x82CB57B0 + 12 * 40, default 0x0)
BANJO_RENUT_HOOK(sub_8267B5B0, SetRenderStateHook<41>); // D3DDevice_SetRenderState_CCWStencilMask  // clos2-nx: Katamari sub_824DC638, render state 41 setter (state table 0x82CB57B0 + 12 * 41, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B5D0, SetRenderStateHook<42>); // D3DDevice_SetRenderState_CCWStencilWriteMask  // clos2-nx: Katamari sub_824DC658, render state 42 setter (state table 0x82CB57B0 + 12 * 42, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B5F0, SetRenderStateHook<43>); // D3DDevice_SetRenderState_ClipPlaneEnable  // clos2-nx: Katamari sub_824DC678, render state 43 setter (state table 0x82CB57B0 + 12 * 43, default 0x0)
BANJO_RENUT_HOOK(sub_8267B920, SetRenderStateHook<44>); // D3DDevice_SetRenderState_PointSize  // clos2-nx: Katamari sub_824DC9A0, render state 44 setter (state table 0x82CB57B0 + 12 * 44, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B978, SetRenderStateHook<45>); // D3DDevice_SetRenderState_PointSizeMin  // clos2-nx: Katamari sub_824DCA00, render state 45 setter (state table 0x82CB57B0 + 12 * 45, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B910, SetRenderStateHook<46>); // D3DDevice_SetRenderState_PointSpriteEnable  // clos2-nx: Katamari sub_824DC990, render state 46 setter (state table 0x82CB57B0 + 12 * 46, default 0x0)
BANJO_RENUT_HOOK(sub_8267B9C8, SetRenderStateHook<47>); // D3DDevice_SetRenderState_PointSizeMax  // clos2-nx: Katamari sub_824DCA58, render state 47 setter (state table 0x82CB57B0 + 12 * 47, default 0x42800000)
BANJO_RENUT_HOOK(sub_8267B7C0, SetRenderStateHook<48>); // D3DDevice_SetRenderState_MultiSampleAntiAlias  // clos2-nx: Katamari sub_824DC840, render state 48 setter (state table 0x82CB57B0 + 12 * 48, default 0x1)
BANJO_RENUT_HOOK(sub_8267B7F0, SetRenderStateHook<49>); // D3DDevice_SetRenderState_MultiSampleMask  // clos2-nx: Katamari sub_824DC870, render state 49 setter (state table 0x82CB57B0 + 12 * 49, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267D680, SetRenderStateHook<50>); // D3DDevice_SetRenderState_ScissorTestEnable  // clos2-nx: Katamari sub_824DE720, render state 50 setter (state table 0x82CB57B0 + 12 * 50, default 0x0)
BANJO_RENUT_HOOK(sub_8267B650, SetRenderStateHook<51>); // D3DDevice_SetRenderState_SlopeScaleDepthBias  // clos2-nx: Katamari sub_824DC6D0, render state 51 setter (state table 0x82CB57B0 + 12 * 51, default 0x0)
BANJO_RENUT_HOOK(sub_8267B718, SetRenderStateHook<52>); // D3DDevice_SetRenderState_DepthBias  // clos2-nx: Katamari sub_824DC798, render state 52 setter (state table 0x82CB57B0 + 12 * 52, default 0x0)
BANJO_RENUT_HOOK(sub_8267B810, SetRenderStateHook<53>); // D3DDevice_SetRenderState_ColorWriteEnable  // clos2-nx: Katamari sub_824DC890, render state 53 setter (state table 0x82CB57B0 + 12 * 53, default 0xF)
BANJO_RENUT_HOOK(sub_8267B850, SetRenderStateHook<54>); // D3DDevice_SetRenderState_ColorWriteEnable1  // clos2-nx: Katamari sub_824DC8D0, render state 54 setter (state table 0x82CB57B0 + 12 * 54, default 0xF)
BANJO_RENUT_HOOK(sub_8267B890, SetRenderStateHook<55>); // D3DDevice_SetRenderState_ColorWriteEnable2  // clos2-nx: Katamari sub_824DC910, render state 55 setter (state table 0x82CB57B0 + 12 * 55, default 0xF)
BANJO_RENUT_HOOK(sub_8267B8D0, SetRenderStateHook<56>); // D3DDevice_SetRenderState_ColorWriteEnable3  // clos2-nx: Katamari sub_824DC950, render state 56 setter (state table 0x82CB57B0 + 12 * 56, default 0xF)
BANJO_RENUT_HOOK(sub_8267C098, SetRenderStateHook<57>); // D3DDevice_SetRenderState_TessellationMode  // clos2-nx: Katamari sub_824DD190, render state 57 setter (state table 0x82CB57B0 + 12 * 57, default 0x1)
BANJO_RENUT_HOOK(sub_8267C028, SetRenderStateHook<58>); // D3DDevice_SetRenderState_MinTessellationLevel  // clos2-nx: Katamari sub_824DD120, render state 58 setter (state table 0x82CB57B0 + 12 * 58, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C060, SetRenderStateHook<59>); // D3DDevice_SetRenderState_MaxTessellationLevel  // clos2-nx: Katamari sub_824DD158, render state 59 setter (state table 0x82CB57B0 + 12 * 59, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267BA18, SetRenderStateHook<60>); // D3DDevice_SetRenderState_Wrap0  // clos2-nx: Katamari sub_824DCAB0, render state 60 setter (state table 0x82CB57B0 + 12 * 60, default 0x0)
BANJO_RENUT_HOOK(sub_8267BA38, SetRenderStateHook<61>); // D3DDevice_SetRenderState_Wrap1  // clos2-nx: Katamari sub_824DCAD0, render state 61 setter (state table 0x82CB57B0 + 12 * 61, default 0x0)
BANJO_RENUT_HOOK(sub_8267BA60, SetRenderStateHook<62>); // D3DDevice_SetRenderState_Wrap2  // clos2-nx: Katamari sub_824DCAF8, render state 62 setter (state table 0x82CB57B0 + 12 * 62, default 0x0)
BANJO_RENUT_HOOK(sub_8267BA88, SetRenderStateHook<63>); // D3DDevice_SetRenderState_Wrap3  // clos2-nx: Katamari sub_824DCB20, render state 63 setter (state table 0x82CB57B0 + 12 * 63, default 0x0)
BANJO_RENUT_HOOK(sub_8267BAB0, SetRenderStateHook<64>); // D3DDevice_SetRenderState_Wrap4  // clos2-nx: Katamari sub_824DCB48, render state 64 setter (state table 0x82CB57B0 + 12 * 64, default 0x0)
BANJO_RENUT_HOOK(sub_8267BAD8, SetRenderStateHook<65>); // D3DDevice_SetRenderState_Wrap5  // clos2-nx: Katamari sub_824DCB70, render state 65 setter (state table 0x82CB57B0 + 12 * 65, default 0x0)
BANJO_RENUT_HOOK(sub_8267BB00, SetRenderStateHook<66>); // D3DDevice_SetRenderState_Wrap6  // clos2-nx: Katamari sub_824DCB98, render state 66 setter (state table 0x82CB57B0 + 12 * 66, default 0x0)
BANJO_RENUT_HOOK(sub_8267BB28, SetRenderStateHook<67>); // D3DDevice_SetRenderState_Wrap7  // clos2-nx: Katamari sub_824DCBC0, render state 67 setter (state table 0x82CB57B0 + 12 * 67, default 0x0)
BANJO_RENUT_HOOK(sub_8267BB48, SetRenderStateHook<68>); // D3DDevice_SetRenderState_Wrap8  // clos2-nx: Katamari sub_824DCBE0, render state 68 setter (state table 0x82CB57B0 + 12 * 68, default 0x0)
BANJO_RENUT_HOOK(sub_8267BB68, SetRenderStateHook<69>); // D3DDevice_SetRenderState_Wrap9  // clos2-nx: Katamari sub_824DCC00, render state 69 setter (state table 0x82CB57B0 + 12 * 69, default 0x0)
BANJO_RENUT_HOOK(sub_8267BB90, SetRenderStateHook<70>); // D3DDevice_SetRenderState_Wrap10  // clos2-nx: Katamari sub_824DCC28, render state 70 setter (state table 0x82CB57B0 + 12 * 70, default 0x0)
BANJO_RENUT_HOOK(sub_8267BBB8, SetRenderStateHook<71>); // D3DDevice_SetRenderState_Wrap11  // clos2-nx: Katamari sub_824DCC50, render state 71 setter (state table 0x82CB57B0 + 12 * 71, default 0x0)
BANJO_RENUT_HOOK(sub_8267BBE0, SetRenderStateHook<72>); // D3DDevice_SetRenderState_Wrap12  // clos2-nx: Katamari sub_824DCC78, render state 72 setter (state table 0x82CB57B0 + 12 * 72, default 0x0)
BANJO_RENUT_HOOK(sub_8267BC08, SetRenderStateHook<73>); // D3DDevice_SetRenderState_Wrap13  // clos2-nx: Katamari sub_824DCCA0, render state 73 setter (state table 0x82CB57B0 + 12 * 73, default 0x0)
BANJO_RENUT_HOOK(sub_8267BC30, SetRenderStateHook<74>); // D3DDevice_SetRenderState_Wrap14  // clos2-nx: Katamari sub_824DCCC8, render state 74 setter (state table 0x82CB57B0 + 12 * 74, default 0x0)
BANJO_RENUT_HOOK(sub_8267BC58, SetRenderStateHook<75>); // D3DDevice_SetRenderState_Wrap15  // clos2-nx: Katamari sub_824DCCF0, render state 75 setter (state table 0x82CB57B0 + 12 * 75, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD78, SetRenderStateHook<76>); // D3DDevice_SetRenderState_ViewportEnable  // clos2-nx: Katamari sub_824DCE10, render state 76 setter (state table 0x82CB57B0 + 12 * 76, default 0x1)
BANJO_RENUT_HOOK(sub_8267BDC8, SetRenderStateHook<77>); // D3DDevice_SetRenderState_HighPrecisionBlendEnable  // clos2-nx: Katamari sub_824DCE60, render state 77 setter (state table 0x82CB57B0 + 12 * 77, default 0x0)
BANJO_RENUT_HOOK(sub_8267BE60, SetRenderStateHook<78>); // D3DDevice_SetRenderState_HighPrecisionBlendEnable1  // clos2-nx: Katamari sub_824DCF10, render state 78 setter (state table 0x82CB57B0 + 12 * 78, default 0x0)
BANJO_RENUT_HOOK(sub_8267BEF8, SetRenderStateHook<79>); // D3DDevice_SetRenderState_HighPrecisionBlendEnable2  // clos2-nx: Katamari sub_824DCFC0, render state 79 setter (state table 0x82CB57B0 + 12 * 79, default 0x0)
BANJO_RENUT_HOOK(sub_8267BF90, SetRenderStateHook<80>); // D3DDevice_SetRenderState_HighPrecisionBlendEnable3  // clos2-nx: Katamari sub_824DD070, render state 80 setter (state table 0x82CB57B0 + 12 * 80, default 0x0)
BANJO_RENUT_HOOK(sub_8267C0D0, SetRenderStateHook<81>); // D3DDevice_SetRenderState_HalfPixelOffset  // clos2-nx: Katamari sub_824DD1C8, render state 81 setter (state table 0x82CB57B0 + 12 * 81, default 0x0)
BANJO_RENUT_HOOK(sub_8267C108, SetRenderStateHook<82>); // D3DDevice_SetRenderState_PrimitiveResetEnable  // clos2-nx: Katamari sub_824DD200, render state 82 setter (state table 0x82CB57B0 + 12 * 82, default 0x0)
BANJO_RENUT_HOOK(sub_8267C138, SetRenderStateHook<83>); // D3DDevice_SetRenderState_PrimitiveResetIndex  // clos2-nx: Katamari sub_824DD230, render state 83 setter (state table 0x82CB57B0 + 12 * 83, default 0xFFFF)
BANJO_RENUT_HOOK(sub_8267C160, SetRenderStateHook<84>); // D3DDevice_SetRenderState_AlphaToMaskEnable  // clos2-nx: Katamari sub_824DD258, render state 84 setter (state table 0x82CB57B0 + 12 * 84, default 0x0)
BANJO_RENUT_HOOK(sub_8267C190, SetRenderStateHook<85>); // D3DDevice_SetRenderState_AlphaToMaskOffsets  // clos2-nx: Katamari sub_824DD288, render state 85 setter (state table 0x82CB57B0 + 12 * 85, default 0x87)
BANJO_RENUT_HOOK(sub_8267C1B8, SetRenderStateHook<86>); // D3DDevice_SetRenderState_GuardBand_X  // clos2-nx: Katamari sub_824DD2C0, render state 86 setter (state table 0x82CB57B0 + 12 * 86, default 0x40000000)
BANJO_RENUT_HOOK(sub_8267C1E8, SetRenderStateHook<87>); // D3DDevice_SetRenderState_GuardBand_Y  // clos2-nx: Katamari sub_824DD2F0, render state 87 setter (state table 0x82CB57B0 + 12 * 87, default 0x40000000)
BANJO_RENUT_HOOK(sub_8267C218, SetRenderStateHook<88>); // D3DDevice_SetRenderState_DiscardBand_X  // clos2-nx: Katamari sub_824DD320, render state 88 setter (state table 0x82CB57B0 + 12 * 88, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C240, SetRenderStateHook<89>); // D3DDevice_SetRenderState_DiscardBand_Y  // clos2-nx: Katamari sub_824DD348, render state 89 setter (state table 0x82CB57B0 + 12 * 89, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C308, SetRenderStateHook<90>); // D3DDevice_SetRenderState_HiStencilEnable  // clos2-nx: Katamari sub_824DD410, render state 90 setter (state table 0x82CB57B0 + 12 * 90, default 0x0)
BANJO_RENUT_HOOK(sub_8267C338, SetRenderStateHook<91>); // D3DDevice_SetRenderState_HiStencilWriteEnable  // clos2-nx: Katamari sub_824DD440, render state 91 setter (state table 0x82CB57B0 + 12 * 91, default 0x0)
BANJO_RENUT_HOOK(sub_8267C368, SetRenderStateHook<92>); // D3DDevice_SetRenderState_HiStencilFunc  // clos2-nx: Katamari sub_824DD470, render state 92 setter (state table 0x82CB57B0 + 12 * 92, default 0x0)
BANJO_RENUT_HOOK(sub_8267C398, SetRenderStateHook<93>); // D3DDevice_SetRenderState_HiStencilRef  // clos2-nx: Katamari sub_824DD4A0, render state 93 setter (state table 0x82CB57B0 + 12 * 93, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3B8, SetRenderStateHook<94>); // D3DDevice_SetRenderState_PresentInterval  // clos2-nx: Katamari sub_824DD4C0, render state 94 setter (state table 0x82CB57B0 + 12 * 94, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3C8, SetRenderStateHook<95>); // D3DDevice_SetRenderState_PresentImmediateThreshold  // clos2-nx: Katamari sub_824DD4D0, render state 95 setter (state table 0x82CB57B0 + 12 * 95, default 0x0)
BANJO_RENUT_HOOK(sub_8267C270, SetRenderStateHook<96>); // D3DDevice_SetRenderState_HiZEnable  // clos2-nx: Katamari sub_824DD378, render state 96 setter (state table 0x82CB57B0 + 12 * 96, default 0x2)
BANJO_RENUT_HOOK(sub_8267C2A0, SetRenderStateHook<97>); // D3DDevice_SetRenderState_HiZWriteEnable  // clos2-nx: Katamari sub_824DD3A8, render state 97 setter (state table 0x82CB57B0 + 12 * 97, default 0x2)
BANJO_RENUT_HOOK(sub_8267B198, SetRenderStateHook<98>); // D3DDevice_SetRenderState_LastPixel  // clos2-nx: Katamari sub_824DC220, render state 98 setter (state table 0x82CB57B0 + 12 * 98, default 0x1)
BANJO_RENUT_HOOK(sub_8267B1D0, SetRenderStateHook<99>); // D3DDevice_SetRenderState_LineWidth  // clos2-nx: Katamari sub_824DC258, render state 99 setter (state table 0x82CB57B0 + 12 * 99, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B240, SetRenderStateHook<100>); // D3DDevice_SetRenderState_Buffer2Frames  // clos2-nx: Katamari sub_824DC2C8, render state 100 setter (state table 0x82CB57B0 + 12 * 100, default 0x1)

// Sampler states, by their index in N&B's table (off_82E50BD0).
BANJO_RENUT_HOOK(sub_8267CB60, SetSamplerStateHook<0>); // D3DDevice_SetSamplerState_AddressU  // clos2-nx: Katamari sub_824DDC30, sampler state 0 setter (state table 0x82CB5C70 + 12 * 0, default 0x0)
BANJO_RENUT_HOOK(sub_8267CBB0, SetSamplerStateHook<1>); // D3DDevice_SetSamplerState_AddressV  // clos2-nx: Katamari sub_824DDC80, sampler state 1 setter (state table 0x82CB5C70 + 12 * 1, default 0x0)
BANJO_RENUT_HOOK(sub_8267CC00, SetSamplerStateHook<2>); // D3DDevice_SetSamplerState_AddressW  // clos2-nx: Katamari sub_824DDCD0, sampler state 2 setter (state table 0x82CB5C70 + 12 * 2, default 0x0)
BANJO_RENUT_HOOK(sub_8267CAF0, SetSamplerStateHook<3>); // D3DDevice_SetSamplerState_BorderColor  // clos2-nx: Katamari sub_824DDBC0, sampler state 3 setter (state table 0x82CB5C70 + 12 * 3, default 0x0)
BANJO_RENUT_HOOK(sub_8267C590, SetSamplerStateHook<4>); // D3DDevice_SetSamplerState_MagFilter  // clos2-nx: Katamari sub_824DD680, sampler state 4 setter (state table 0x82CB5C70 + 12 * 4, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3E8, SetSamplerStateHook<5>); // D3DDevice_SetSamplerState_MinFilter  // clos2-nx: Katamari sub_824DD4F0, sampler state 5 setter (state table 0x82CB5C70 + 12 * 5, default 0x0)
BANJO_RENUT_HOOK(sub_8267C730, SetSamplerStateHook<6>); // D3DDevice_SetSamplerState_MipFilter  // clos2-nx: Katamari sub_824DD810, sampler state 6 setter (state table 0x82CB5C70 + 12 * 6, default 0x2)
BANJO_RENUT_HOOK(sub_8267C950, SetSamplerStateHook<7>); // D3DDevice_SetSamplerState_MipMapLodBias  // clos2-nx: Katamari sub_824DDA20, sampler state 7 setter (state table 0x82CB5C70 + 12 * 7, default 0x0)
BANJO_RENUT_HOOK(sub_8267C9F0, SetSamplerStateHook<8>); // D3DDevice_SetSamplerState_MaxMipLevel  // clos2-nx: Katamari sub_824DDAC0, sampler state 8 setter (state table 0x82CB5C70 + 12 * 8, default 0x0)
BANJO_RENUT_HOOK(sub_8267C830, SetSamplerStateHook<9>); // D3DDevice_SetSamplerState_MaxAnisotropy  // clos2-nx: Katamari sub_824DD900, sampler state 9 setter (state table 0x82CB5C70 + 12 * 9, default 0x1)
BANJO_RENUT_HOOK(sub_8267C690, SetSamplerStateHook<10>); // D3DDevice_SetSamplerState_MagFilterZ  // clos2-nx: Katamari sub_824DD778, sampler state 10 setter (state table 0x82CB5C70 + 12 * 10, default 0x0)
BANJO_RENUT_HOOK(sub_8267C4E8, SetSamplerStateHook<11>); // D3DDevice_SetSamplerState_MinFilterZ  // clos2-nx: Katamari sub_824DD5E8, sampler state 11 setter (state table 0x82CB5C70 + 12 * 11, default 0x0)
BANJO_RENUT_HOOK(sub_8267C788, SetSamplerStateHook<12>); // D3DDevice_SetSamplerState_SeparateZFilterEnable  // clos2-nx: Katamari sub_824DD868, sampler state 12 setter (state table 0x82CB5C70 + 12 * 12, default 0x0)
BANJO_RENUT_HOOK(sub_8267CA70, SetSamplerStateHook<13>); // D3DDevice_SetSamplerState_MinMipLevel  // clos2-nx: Katamari sub_824DDB40, sampler state 13 setter (state table 0x82CB5C70 + 12 * 13, default 0xD)
BANJO_RENUT_HOOK(sub_8267CC50, SetSamplerStateHook<14>); // D3DDevice_SetSamplerState_TrilinearThreshold  // clos2-nx: Katamari sub_824DDD20, sampler state 14 setter (state table 0x82CB5C70 + 12 * 14, default 0x0)
BANJO_RENUT_HOOK(sub_8267C8A8, SetSamplerStateHook<15>); // D3DDevice_SetSamplerState_AnisotropyBias  // clos2-nx: Katamari sub_824DD978, sampler state 15 setter (state table 0x82CB5C70 + 12 * 15, default 0x0)
BANJO_RENUT_HOOK(sub_8267CCA8, SetSamplerStateHook<16>); // D3DDevice_SetSamplerState_HGradientExpBias  // clos2-nx: Katamari sub_824DDD78, sampler state 16 setter (state table 0x82CB5C70 + 12 * 16, default 0x0)
BANJO_RENUT_HOOK(sub_8267CD00, SetSamplerStateHook<17>); // D3DDevice_SetSamplerState_VGradientExpBias  // clos2-nx: Katamari sub_824DDDD0, sampler state 17 setter (state table 0x82CB5C70 + 12 * 17, default 0x0)
BANJO_RENUT_HOOK(sub_8267CD58, SetSamplerStateHook<18>); // D3DDevice_SetSamplerState_WhiteBorderColorW  // clos2-nx: Katamari sub_824DDE28, sampler state 18 setter (state table 0x82CB5C70 + 12 * 18, default 0x0)
BANJO_RENUT_HOOK(sub_8267CDB0, SetSamplerStateHook<19>); // D3DDevice_SetSamplerState_PointBorderEnable  // clos2-nx: Katamari sub_824DDE80, sampler state 19 setter (state table 0x82CB5C70 + 12 * 19, default 0x1)

BANJO_RENUT_HOOK(sub_8267A6D0, D3DDevice_SetTexture_hook); // D3DDevice_SetTexture  // clos2-nx: Katamari sub_824D2640, twin of Shadow's 82C2C4F8, 99 instructions, one match
BANJO_RENUT_UNHOOKED_HOOK(sub_824A3D40, D3DDevice_SetTexture_hook); // D3DDevice_SetTexture_Inline  // clos2-nx: not hooked (no second form found)
BANJO_RENUT_HOOK(sub_8267CF58, D3DDevice_SetStreamSource_hook); // D3DDevice_SetStreamSource  // clos2-nx: Katamari sub_824DDFE0, twin of Shadow's 82C231F0, 72 instructions, one match
BANJO_RENUT_HOOK(sub_8267D078, D3DDevice_SetIndices_hook); // D3DDevice_SetIndices  // clos2-nx: Katamari sub_824DE188, twin of Shadow's 82C23310, 36 instructions, one match
BANJO_RENUT_HOOK(sub_826823C8, D3DDevice_SetVertexDeclaration_hook); // D3DDevice_SetVertexDeclaration  // clos2-nx: Katamari sub_824D4B48, twin of Shadow's 82C25780, 5 instructions, one match
BANJO_RENUT_HOOK(sub_8267D690, D3DDevice_SetViewport_hook); // D3DDevice_SetViewport  // clos2-nx: Katamari sub_824DE730, twin of Shadow's 82C23978, 32 instructions, one match
BANJO_RENUT_HOOK(sub_8267D428, D3D_SetViewport_hook); // D3D_SetViewport  // clos2-nx: Katamari sub_824DE4B8, twin of Shadow's 82C23710, 150 instructions, one match
BANJO_RENUT_HOOK(sub_8267CE10, D3DDevice_SetScissorRect_hook); // D3DDevice_SetScissorRect  // clos2-nx: Katamari sub_824DDEE0, twin of Shadow's 82C230F8, 62 instructions, one match
BANJO_RENUT_HOOK(sub_8267A860, D3D_SetSurfaceClip_hook); // D3D_SetSurfaceClip  // clos2-nx: Katamari sub_824DB8C8, twin of Shadow's 82C20B48, 186 instructions, one match
BANJO_RENUT_HOOK(sub_8267D7C0, D3DDevice_SetRenderTarget_hook); // D3DDevice_SetRenderTarget  // clos2-nx: Katamari sub_824DE868, twin of Shadow's 82C23AA8, 228 instructions, one match
BANJO_RENUT_HOOK(sub_8267DB50, D3DDevice_SetDepthStencilSurface_hook); // D3DDevice_SetDepthStencilSurface  // clos2-nx: Katamari sub_824DEBD0, twin of Shadow's 82C23E38, 182 instructions, one match
BANJO_RENUT_HOOK(sub_8267D730, D3D_SetSurfaceInfo_hook); // D3D_SetSurfaceInfo  // clos2-nx: Katamari sub_824DE7D0, twin of Shadow's 82C23A18, 36 instructions, one match
BANJO_RENUT_HOOK(sub_82696B50, D3DDevice_SetPredication_hook); // D3DDevice_SetPredication  // clos2-nx: Katamari sub_824EFA58, twin of Shadow's 82C32E50, 92 instructions, one match
BANJO_RENUT_UNHOOKED_HOOK_SHARED(sub_826411C0, D3DDevice_SetCommandBufferPredication_hook); // D3DDevice_SetCommandBufferPredication  // clos2-nx: not hooked (unhooked in the base too)
BANJO_RENUT_HOOK(sub_82682550, D3DDevice_SetShaderGPRAllocation_hook); // D3DDevice_SetShaderGPRAllocation  // clos2-nx: Katamari sub_824D4CD8, twin of Shadow's 82C25908, 58 instructions, one match
BANJO_RENUT_HOOK(sub_82681A78, D3D_CleanupGprAllocationSetup_hook); // D3D_CleanupGprAllocationSetup  // clos2-nx: Katamari sub_824D3FE0, twin of Shadow's 82C24E70, 70 instructions, one match
BANJO_RENUT_HOOK(sub_8268D870, D3DDevice_SetScreenExtentQueryMode_hook); // D3DDevice_SetScreenExtentQueryMode  // clos2-nx: Katamari sub_824E67C8, twin of Shadow's 82C2D708, 28 instructions, one match
BANJO_RENUT_HOOK(sub_8267FEB8, D3DDevice_UnsetAll_hook); // D3DDevice_UnsetAll  // clos2-nx: Katamari sub_824D0488, twin of Shadow's 82C2CC70, 68 instructions, one match
BANJO_RENUT_HOOK(sub_8267D330, D3D_ResetAllState_hook); // D3D_ResetAllState  // clos2-nx: Katamari sub_824DE3C0, twin of Shadow's 82C23618, 61 instructions, one match
BANJO_RENUT_UNHOOKED_HOOK_SHARED(sub_82634B90, D3D_InvalidateConstants_hook); // D3D_InvalidateConstants  // clos2-nx: not hooked (unhooked in the base too)
BANJO_RENUT_HOOK(sub_8268C590, D3DDevice_BlockUntilIdle_hook); // D3DDevice_BlockUntilIdle  // clos2-nx: Katamari sub_824E0518, twin of Shadow's 82C27CA8, 30 instructions, one match
// Through a thunk (j_D3DDevice_SetRenderTarget 0x82636EC8).
BANJO_RENUT_HOOK(sub_8267E470, D3DDevice_SetRenderTarget_hook); // D3DDevice_SetRenderTarget_Thunk  // clos2-nx: Katamari sub_82636EC8, b 8267D7C0; the 10 calls from game code
BANJO_RENUT_HOOK(sub_8267D108, D3DDevice_GetRenderTarget_hook); // D3DDevice_GetRenderTarget  // clos2-nx: Katamari sub_82636ED0, the pointer at +12816 + 4 index, AddRef
BANJO_RENUT_HOOK(sub_8267D150, D3DDevice_GetDepthStencilSurface_hook); // D3DDevice_GetDepthStencilSurface  // clos2-nx: Katamari sub_82636F10, the pointer at +12832, AddRef
BANJO_RENUT_UNHOOKED_HOOK(sub_82636E40, D3DDevice_GetStreamSource_hook); // D3DDevice_GetStreamSource  // clos2-nx: not hooked (unhooked in the base too)
BANJO_RENUT_HOOK(sub_8267CF08, D3DDevice_GetViewport_hook); // D3DDevice_GetViewport  // clos2-nx: Katamari sub_82244B18, (device, viewport): the six words copied out
BANJO_RENUT_UNHOOKED_HOOK(sub_826370E8, D3DDevice_SetClipPlane_hook); // D3DDevice_SetClipPlane  // clos2-nx: not hooked (unhooked in the base too)
BANJO_RENUT_UNHOOKED_HOOK(sub_82637138, D3DDevice_SetVertexFetchConstant_hook); // D3DDevice_SetVertexFetchConstant  // clos2-nx: not hooked (unhooked in the base too)
BANJO_RENUT_HOOK(sub_82681DB0, D3DDevice_SetVertexShaderConstantB_hook); // D3DDevice_SetVertexShaderConstantB  // clos2-nx: Katamari sub_824D4470, twin of Shadow's 82C251A8, 23 instructions, one match
BANJO_RENUT_HOOK(sub_82681E10, D3DDevice_SetPixelShaderConstantB_hook); // D3DDevice_SetPixelShaderConstantB  // clos2-nx: Katamari sub_824D44D0, twin of Shadow's 82C25208, 23 instructions, one match
BANJO_RENUT_HOOK(sub_82681E70, D3DDevice_SetVertexShaderConstantI_hook); // D3DDevice_SetVertexShaderConstantI  // clos2-nx: Katamari sub_826374B0, the integers at the device, after the B form
BANJO_RENUT_HOOK(sub_82681EC8, D3DDevice_SetPixelShaderConstantI_hook); // D3DDevice_SetPixelShaderConstantI  // clos2-nx: Katamari sub_82637500, the pixel form
BANJO_RENUT_UNHOOKED_HOOK(sub_8263ED90, D3DDevice_EndIndexedVertices_hook); // D3DDevice_EndIndexedVertices  // clos2-nx: not hooked (unhooked in the base too)

// Render state getters, by their index in N&B's table (off_82E506F0, field 0).
BANJO_RENUT_HOOK(sub_8267B2A8, GetRenderStateHook<10>); // D3DDevice_GetRenderState_ZEnable  // clos2-nx: Katamari sub_824DC330, render state 10 getter (state table 0x82CB57B0 + 12 * 10, default 0x1)
BANJO_RENUT_HOOK(sub_8267B308, GetRenderStateHook<11>); // D3DDevice_GetRenderState_ZFunc  // clos2-nx: Katamari sub_824DC390, render state 11 getter (state table 0x82CB57B0 + 12 * 11, default 0x3)
BANJO_RENUT_HOOK(sub_8267B2D0, GetRenderStateHook<12>); // D3DDevice_GetRenderState_ZWriteEnable  // clos2-nx: Katamari sub_824DC358, render state 12 getter (state table 0x82CB57B0 + 12 * 12, default 0x1)
BANJO_RENUT_HOOK(sub_8267AB98, GetRenderStateHook<13>); // D3DDevice_GetRenderState_FillMode  // clos2-nx: Katamari sub_824DBBF8, render state 13 getter (state table 0x82CB57B0 + 12 * 13, default 0x0)
BANJO_RENUT_HOOK(sub_8267AB68, GetRenderStateHook<14>); // D3DDevice_GetRenderState_CullMode  // clos2-nx: Katamari sub_824DBBC8, render state 14 getter (state table 0x82CB57B0 + 12 * 14, default 0x6)
BANJO_RENUT_HOOK(sub_8267AC60, GetRenderStateHook<15>); // D3DDevice_GetRenderState_AlphaBlendEnable  // clos2-nx: Katamari sub_824DBCC0, render state 15 getter (state table 0x82CB57B0 + 12 * 15, default 0x0)
BANJO_RENUT_HOOK(sub_8267AFF8, GetRenderStateHook<16>); // D3DDevice_GetRenderState_SeparateAlphaBlendEnable  // clos2-nx: Katamari sub_824DC058, render state 16 getter (state table 0x82CB57B0 + 12 * 16, default 0x0)
BANJO_RENUT_HOOK(sub_8267B128, GetRenderStateHook<17>); // D3DDevice_GetRenderState_BlendFactor  // clos2-nx: Katamari sub_824DC1A0, render state 17 getter (state table 0x82CB57B0 + 12 * 17, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267AD80, GetRenderStateHook<18>); // D3DDevice_GetRenderState_SrcBlend  // clos2-nx: Katamari sub_824DBDE0, render state 18 getter (state table 0x82CB57B0 + 12 * 18, default 0x1)
BANJO_RENUT_HOOK(sub_8267AE10, GetRenderStateHook<19>); // D3DDevice_GetRenderState_DestBlend  // clos2-nx: Katamari sub_824DBE70, render state 19 getter (state table 0x82CB57B0 + 12 * 19, default 0x0)
BANJO_RENUT_HOOK(sub_8267ACF0, GetRenderStateHook<20>); // D3DDevice_GetRenderState_BlendOp  // clos2-nx: Katamari sub_824DBD50, render state 20 getter (state table 0x82CB57B0 + 12 * 20, default 0x0)
BANJO_RENUT_HOOK(sub_8267AEF0, GetRenderStateHook<21>); // D3DDevice_GetRenderState_SrcBlendAlpha  // clos2-nx: Katamari sub_824DBF50, render state 21 getter (state table 0x82CB57B0 + 12 * 21, default 0x1)
BANJO_RENUT_HOOK(sub_8267AF60, GetRenderStateHook<22>); // D3DDevice_GetRenderState_DestBlendAlpha  // clos2-nx: Katamari sub_824DBFC0, render state 22 getter (state table 0x82CB57B0 + 12 * 22, default 0x0)
BANJO_RENUT_HOOK(sub_8267AE80, GetRenderStateHook<23>); // D3DDevice_GetRenderState_BlendOpAlpha  // clos2-nx: Katamari sub_824DBEE0, render state 23 getter (state table 0x82CB57B0 + 12 * 23, default 0x0)
BANJO_RENUT_HOOK(sub_8267ABD0, GetRenderStateHook<24>); // D3DDevice_GetRenderState_AlphaTestEnable  // clos2-nx: Katamari sub_824DBC30, render state 24 getter (state table 0x82CB57B0 + 12 * 24, default 0x0)
BANJO_RENUT_HOOK(sub_8267B040, GetRenderStateHook<25>); // D3DDevice_GetRenderState_AlphaRef  // clos2-nx: Katamari sub_824DC0A0, render state 25 getter (state table 0x82CB57B0 + 12 * 25, default 0x0)
BANJO_RENUT_HOOK(sub_8267B088, GetRenderStateHook<26>); // D3DDevice_GetRenderState_AlphaFunc  // clos2-nx: Katamari sub_824DC0F0, render state 26 getter (state table 0x82CB57B0 + 12 * 26, default 0x7)
BANJO_RENUT_HOOK(sub_8267B350, GetRenderStateHook<27>); // D3DDevice_GetRenderState_StencilEnable  // clos2-nx: Katamari sub_824DC3D8, render state 27 getter (state table 0x82CB57B0 + 12 * 27, default 0x0)
BANJO_RENUT_HOOK(sub_8267B380, GetRenderStateHook<28>); // D3DDevice_GetRenderState_TwoSidedStencilMode  // clos2-nx: Katamari sub_824DC408, render state 28 getter (state table 0x82CB57B0 + 12 * 28, default 0x0)
BANJO_RENUT_HOOK(sub_8267B3E8, GetRenderStateHook<29>); // D3DDevice_GetRenderState_StencilFail  // clos2-nx: Katamari sub_824DC470, render state 29 getter (state table 0x82CB57B0 + 12 * 29, default 0x0)
BANJO_RENUT_HOOK(sub_8267B420, GetRenderStateHook<30>); // D3DDevice_GetRenderState_StencilZFail  // clos2-nx: Katamari sub_824DC4A8, render state 30 getter (state table 0x82CB57B0 + 12 * 30, default 0x0)
BANJO_RENUT_HOOK(sub_8267B450, GetRenderStateHook<31>); // D3DDevice_GetRenderState_StencilPass  // clos2-nx: Katamari sub_824DC4D8, render state 31 getter (state table 0x82CB57B0 + 12 * 31, default 0x0)
BANJO_RENUT_HOOK(sub_8267B3B0, GetRenderStateHook<32>); // D3DDevice_GetRenderState_StencilFunc  // clos2-nx: Katamari sub_824DC438, render state 32 getter (state table 0x82CB57B0 + 12 * 32, default 0x7)
BANJO_RENUT_HOOK(sub_8267B548, GetRenderStateHook<33>); // D3DDevice_GetRenderState_StencilRef  // clos2-nx: Katamari sub_824DC5D0, render state 33 getter (state table 0x82CB57B0 + 12 * 33, default 0x0)
BANJO_RENUT_HOOK(sub_8267B568, GetRenderStateHook<34>); // D3DDevice_GetRenderState_StencilMask  // clos2-nx: Katamari sub_824DC5F0, render state 34 getter (state table 0x82CB57B0 + 12 * 34, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B588, GetRenderStateHook<35>); // D3DDevice_GetRenderState_StencilWriteMask  // clos2-nx: Katamari sub_824DC610, render state 35 getter (state table 0x82CB57B0 + 12 * 35, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B4B8, GetRenderStateHook<36>); // D3DDevice_GetRenderState_CCWStencilFail  // clos2-nx: Katamari sub_824DC540, render state 36 getter (state table 0x82CB57B0 + 12 * 36, default 0x0)
BANJO_RENUT_HOOK(sub_8267B4F0, GetRenderStateHook<37>); // D3DDevice_GetRenderState_CCWStencilZFail  // clos2-nx: Katamari sub_824DC578, render state 37 getter (state table 0x82CB57B0 + 12 * 37, default 0x0)
BANJO_RENUT_HOOK(sub_8267B520, GetRenderStateHook<38>); // D3DDevice_GetRenderState_CCWStencilPass  // clos2-nx: Katamari sub_824DC5A8, render state 38 getter (state table 0x82CB57B0 + 12 * 38, default 0x0)
BANJO_RENUT_HOOK(sub_8267B480, GetRenderStateHook<39>); // D3DDevice_GetRenderState_CCWStencilFunc  // clos2-nx: Katamari sub_824DC508, render state 39 getter (state table 0x82CB57B0 + 12 * 39, default 0x7)
BANJO_RENUT_HOOK(sub_8267B5A8, GetRenderStateHook<40>); // D3DDevice_GetRenderState_CCWStencilRef  // clos2-nx: Katamari sub_824DC630, render state 40 getter (state table 0x82CB57B0 + 12 * 40, default 0x0)
BANJO_RENUT_HOOK(sub_8267B5C8, GetRenderStateHook<41>); // D3DDevice_GetRenderState_CCWStencilMask  // clos2-nx: Katamari sub_824DC650, render state 41 getter (state table 0x82CB57B0 + 12 * 41, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B5E8, GetRenderStateHook<42>); // D3DDevice_GetRenderState_CCWStencilWriteMask  // clos2-nx: Katamari sub_824DC670, render state 42 getter (state table 0x82CB57B0 + 12 * 42, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B638, GetRenderStateHook<43>); // D3DDevice_GetRenderState_ClipPlaneEnable  // clos2-nx: Katamari sub_824DC6B8, render state 43 getter (state table 0x82CB57B0 + 12 * 43, default 0x0)
BANJO_RENUT_HOOK(sub_8267B968, GetRenderStateHook<44>); // D3DDevice_GetRenderState_PointSize  // clos2-nx: Katamari sub_824DC9F0, render state 44 getter (state table 0x82CB57B0 + 12 * 44, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B9B8, GetRenderStateHook<45>); // D3DDevice_GetRenderState_PointSizeMin  // clos2-nx: Katamari sub_824DCA48, render state 45 getter (state table 0x82CB57B0 + 12 * 45, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B918, GetRenderStateHook<46>); // D3DDevice_GetRenderState_PointSpriteEnable  // clos2-nx: Katamari sub_824DC998, render state 46 getter (state table 0x82CB57B0 + 12 * 46, default 0x0)
BANJO_RENUT_HOOK(sub_8267BA08, GetRenderStateHook<47>); // D3DDevice_GetRenderState_PointSizeMax  // clos2-nx: Katamari sub_824DCAA0, render state 47 getter (state table 0x82CB57B0 + 12 * 47, default 0x42800000)
BANJO_RENUT_HOOK(sub_8267B7E0, GetRenderStateHook<48>); // D3DDevice_GetRenderState_MultiSampleAntiAlias  // clos2-nx: Katamari sub_824DC860, render state 48 getter (state table 0x82CB57B0 + 12 * 48, default 0x1)
BANJO_RENUT_HOOK(sub_8267B808, GetRenderStateHook<49>); // D3DDevice_GetRenderState_MultiSampleMask  // clos2-nx: Katamari sub_824DC888, render state 49 getter (state table 0x82CB57B0 + 12 * 49, default 0xFFFFFFFF)
BANJO_RENUT_HOOK(sub_8267B648, GetRenderStateHook<50>); // D3DDevice_GetRenderState_ScissorTestEnable  // clos2-nx: Katamari sub_824DC6C8, render state 50 getter (state table 0x82CB57B0 + 12 * 50, default 0x0)
BANJO_RENUT_HOOK(sub_8267B6F8, GetRenderStateHook<51>); // D3DDevice_GetRenderState_SlopeScaleDepthBias  // clos2-nx: Katamari sub_824DC778, render state 51 getter (state table 0x82CB57B0 + 12 * 51, default 0x0)
BANJO_RENUT_HOOK(sub_8267B7B0, GetRenderStateHook<52>); // D3DDevice_GetRenderState_DepthBias  // clos2-nx: Katamari sub_824DC830, render state 52 getter (state table 0x82CB57B0 + 12 * 52, default 0x0)
BANJO_RENUT_HOOK(sub_8267B848, GetRenderStateHook<53>); // D3DDevice_GetRenderState_ColorWriteEnable  // clos2-nx: Katamari sub_824DC8C8, render state 53 getter (state table 0x82CB57B0 + 12 * 53, default 0xF)
BANJO_RENUT_HOOK(sub_8267B888, GetRenderStateHook<54>); // D3DDevice_GetRenderState_ColorWriteEnable1  // clos2-nx: Katamari sub_824DC908, render state 54 getter (state table 0x82CB57B0 + 12 * 54, default 0xF)
BANJO_RENUT_HOOK(sub_8267B8C8, GetRenderStateHook<55>); // D3DDevice_GetRenderState_ColorWriteEnable2  // clos2-nx: Katamari sub_824DC948, render state 55 getter (state table 0x82CB57B0 + 12 * 55, default 0xF)
BANJO_RENUT_HOOK(sub_8267B908, GetRenderStateHook<56>); // D3DDevice_GetRenderState_ColorWriteEnable3  // clos2-nx: Katamari sub_824DC988, render state 56 getter (state table 0x82CB57B0 + 12 * 56, default 0xF)
BANJO_RENUT_HOOK(sub_8267C0C0, GetRenderStateHook<57>); // D3DDevice_GetRenderState_TessellationMode  // clos2-nx: Katamari sub_824DD1B8, render state 57 getter (state table 0x82CB57B0 + 12 * 57, default 0x1)
BANJO_RENUT_HOOK(sub_8267C050, GetRenderStateHook<58>); // D3DDevice_GetRenderState_MinTessellationLevel  // clos2-nx: Katamari sub_824DD148, render state 58 getter (state table 0x82CB57B0 + 12 * 58, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C088, GetRenderStateHook<59>); // D3DDevice_GetRenderState_MaxTessellationLevel  // clos2-nx: Katamari sub_824DD180, render state 59 getter (state table 0x82CB57B0 + 12 * 59, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267BC78, GetRenderStateHook<60>); // D3DDevice_GetRenderState_Wrap0  // clos2-nx: Katamari sub_824DCD10, render state 60 getter (state table 0x82CB57B0 + 12 * 60, default 0x0)
BANJO_RENUT_HOOK(sub_8267BC88, GetRenderStateHook<61>); // D3DDevice_GetRenderState_Wrap1  // clos2-nx: Katamari sub_824DCD20, render state 61 getter (state table 0x82CB57B0 + 12 * 61, default 0x0)
BANJO_RENUT_HOOK(sub_8267BC98, GetRenderStateHook<62>); // D3DDevice_GetRenderState_Wrap2  // clos2-nx: Katamari sub_824DCD30, render state 62 getter (state table 0x82CB57B0 + 12 * 62, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCA8, GetRenderStateHook<63>); // D3DDevice_GetRenderState_Wrap3  // clos2-nx: Katamari sub_824DCD40, render state 63 getter (state table 0x82CB57B0 + 12 * 63, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCB8, GetRenderStateHook<64>); // D3DDevice_GetRenderState_Wrap4  // clos2-nx: Katamari sub_824DCD50, render state 64 getter (state table 0x82CB57B0 + 12 * 64, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCC8, GetRenderStateHook<65>); // D3DDevice_GetRenderState_Wrap5  // clos2-nx: Katamari sub_824DCD60, render state 65 getter (state table 0x82CB57B0 + 12 * 65, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCD8, GetRenderStateHook<66>); // D3DDevice_GetRenderState_Wrap6  // clos2-nx: Katamari sub_824DCD70, render state 66 getter (state table 0x82CB57B0 + 12 * 66, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCE8, GetRenderStateHook<67>); // D3DDevice_GetRenderState_Wrap7  // clos2-nx: Katamari sub_824DCD80, render state 67 getter (state table 0x82CB57B0 + 12 * 67, default 0x0)
BANJO_RENUT_HOOK(sub_8267BCF8, GetRenderStateHook<68>); // D3DDevice_GetRenderState_Wrap8  // clos2-nx: Katamari sub_824DCD90, render state 68 getter (state table 0x82CB57B0 + 12 * 68, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD08, GetRenderStateHook<69>); // D3DDevice_GetRenderState_Wrap9  // clos2-nx: Katamari sub_824DCDA0, render state 69 getter (state table 0x82CB57B0 + 12 * 69, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD18, GetRenderStateHook<70>); // D3DDevice_GetRenderState_Wrap10  // clos2-nx: Katamari sub_824DCDB0, render state 70 getter (state table 0x82CB57B0 + 12 * 70, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD28, GetRenderStateHook<71>); // D3DDevice_GetRenderState_Wrap11  // clos2-nx: Katamari sub_824DCDC0, render state 71 getter (state table 0x82CB57B0 + 12 * 71, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD38, GetRenderStateHook<72>); // D3DDevice_GetRenderState_Wrap12  // clos2-nx: Katamari sub_824DCDD0, render state 72 getter (state table 0x82CB57B0 + 12 * 72, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD48, GetRenderStateHook<73>); // D3DDevice_GetRenderState_Wrap13  // clos2-nx: Katamari sub_824DCDE0, render state 73 getter (state table 0x82CB57B0 + 12 * 73, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD58, GetRenderStateHook<74>); // D3DDevice_GetRenderState_Wrap14  // clos2-nx: Katamari sub_824DCDF0, render state 74 getter (state table 0x82CB57B0 + 12 * 74, default 0x0)
BANJO_RENUT_HOOK(sub_8267BD68, GetRenderStateHook<75>); // D3DDevice_GetRenderState_Wrap15  // clos2-nx: Katamari sub_824DCE00, render state 75 getter (state table 0x82CB57B0 + 12 * 75, default 0x0)
BANJO_RENUT_HOOK(sub_8267BDB8, GetRenderStateHook<76>); // D3DDevice_GetRenderState_ViewportEnable  // clos2-nx: Katamari sub_824DCE50, render state 76 getter (state table 0x82CB57B0 + 12 * 76, default 0x1)
BANJO_RENUT_HOOK(sub_8267BE58, GetRenderStateHook<77>); // D3DDevice_GetRenderState_HighPrecisionBlendEnable  // clos2-nx: Katamari sub_824DCF08, render state 77 getter (state table 0x82CB57B0 + 12 * 77, default 0x0)
BANJO_RENUT_HOOK(sub_8267BEF0, GetRenderStateHook<78>); // D3DDevice_GetRenderState_HighPrecisionBlendEnable1  // clos2-nx: Katamari sub_824DCFB8, render state 78 getter (state table 0x82CB57B0 + 12 * 78, default 0x0)
BANJO_RENUT_HOOK(sub_8267BF88, GetRenderStateHook<79>); // D3DDevice_GetRenderState_HighPrecisionBlendEnable2  // clos2-nx: Katamari sub_824DD068, render state 79 getter (state table 0x82CB57B0 + 12 * 79, default 0x0)
BANJO_RENUT_HOOK(sub_8267C020, GetRenderStateHook<80>); // D3DDevice_GetRenderState_HighPrecisionBlendEnable3  // clos2-nx: Katamari sub_824DD118, render state 80 getter (state table 0x82CB57B0 + 12 * 80, default 0x0)
BANJO_RENUT_HOOK(sub_8267C0F8, GetRenderStateHook<81>); // D3DDevice_GetRenderState_HalfPixelOffset  // clos2-nx: Katamari sub_824DD1F0, render state 81 getter (state table 0x82CB57B0 + 12 * 81, default 0x0)
BANJO_RENUT_HOOK(sub_8267C128, GetRenderStateHook<82>); // D3DDevice_GetRenderState_PrimitiveResetEnable  // clos2-nx: Katamari sub_824DD220, render state 82 getter (state table 0x82CB57B0 + 12 * 82, default 0x0)
BANJO_RENUT_HOOK(sub_8267C158, GetRenderStateHook<83>); // D3DDevice_GetRenderState_PrimitiveResetIndex  // clos2-nx: Katamari sub_824DD250, render state 83 getter (state table 0x82CB57B0 + 12 * 83, default 0xFFFF)
BANJO_RENUT_HOOK(sub_8267C180, GetRenderStateHook<84>); // D3DDevice_GetRenderState_AlphaToMaskEnable  // clos2-nx: Katamari sub_824DD278, render state 84 getter (state table 0x82CB57B0 + 12 * 84, default 0x0)
BANJO_RENUT_HOOK(sub_8267C1B0, GetRenderStateHook<85>); // D3DDevice_GetRenderState_AlphaToMaskOffsets  // clos2-nx: Katamari sub_824DD2A8, render state 85 getter (state table 0x82CB57B0 + 12 * 85, default 0x87)
BANJO_RENUT_HOOK(sub_8267C1E0, GetRenderStateHook<86>); // D3DDevice_GetRenderState_GuardBand_X  // clos2-nx: Katamari sub_824DD2E8, render state 86 getter (state table 0x82CB57B0 + 12 * 86, default 0x40000000)
BANJO_RENUT_HOOK(sub_8267C210, GetRenderStateHook<87>); // D3DDevice_GetRenderState_GuardBand_Y  // clos2-nx: Katamari sub_824DD318, render state 87 getter (state table 0x82CB57B0 + 12 * 87, default 0x40000000)
BANJO_RENUT_HOOK(sub_8267C238, GetRenderStateHook<88>); // D3DDevice_GetRenderState_DiscardBand_X  // clos2-nx: Katamari sub_824DD340, render state 88 getter (state table 0x82CB57B0 + 12 * 88, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C268, GetRenderStateHook<89>); // D3DDevice_GetRenderState_DiscardBand_Y  // clos2-nx: Katamari sub_824DD370, render state 89 getter (state table 0x82CB57B0 + 12 * 89, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267C328, GetRenderStateHook<90>); // D3DDevice_GetRenderState_HiStencilEnable  // clos2-nx: Katamari sub_824DD430, render state 90 getter (state table 0x82CB57B0 + 12 * 90, default 0x0)
BANJO_RENUT_HOOK(sub_8267C358, GetRenderStateHook<91>); // D3DDevice_GetRenderState_HiStencilWriteEnable  // clos2-nx: Katamari sub_824DD460, render state 91 getter (state table 0x82CB57B0 + 12 * 91, default 0x0)
BANJO_RENUT_HOOK(sub_8267C388, GetRenderStateHook<92>); // D3DDevice_GetRenderState_HiStencilFunc  // clos2-nx: Katamari sub_824DD490, render state 92 getter (state table 0x82CB57B0 + 12 * 92, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3B0, GetRenderStateHook<93>); // D3DDevice_GetRenderState_HiStencilRef  // clos2-nx: Katamari sub_824DD4B8, render state 93 getter (state table 0x82CB57B0 + 12 * 93, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3C0, GetRenderStateHook<94>); // D3DDevice_GetRenderState_PresentInterval  // clos2-nx: Katamari sub_824DD4C8, render state 94 getter (state table 0x82CB57B0 + 12 * 94, default 0x0)
BANJO_RENUT_HOOK(sub_8267C3D8, GetRenderStateHook<95>); // D3DDevice_GetRenderState_PresentImmediateThreshold  // clos2-nx: Katamari sub_824DD4E0, render state 95 getter (state table 0x82CB57B0 + 12 * 95, default 0x0)
BANJO_RENUT_HOOK(sub_8267C290, GetRenderStateHook<96>); // D3DDevice_GetRenderState_HiZEnable  // clos2-nx: Katamari sub_824DD398, render state 96 getter (state table 0x82CB57B0 + 12 * 96, default 0x2)
BANJO_RENUT_HOOK(sub_8267C2F8, GetRenderStateHook<97>); // D3DDevice_GetRenderState_HiZWriteEnable  // clos2-nx: Katamari sub_824DD400, render state 97 getter (state table 0x82CB57B0 + 12 * 97, default 0x2)
BANJO_RENUT_HOOK(sub_8267B1C0, GetRenderStateHook<98>); // D3DDevice_GetRenderState_LastPixel  // clos2-nx: Katamari sub_824DC248, render state 98 getter (state table 0x82CB57B0 + 12 * 98, default 0x1)
BANJO_RENUT_HOOK(sub_8267B210, GetRenderStateHook<99>); // D3DDevice_GetRenderState_LineWidth  // clos2-nx: Katamari sub_824DC298, render state 99 getter (state table 0x82CB57B0 + 12 * 99, default 0x3F800000)
BANJO_RENUT_HOOK(sub_8267B260, GetRenderStateHook<100>); // D3DDevice_GetRenderState_Buffer2Frames  // clos2-nx: Katamari sub_824DC2E8, render state 100 getter (state table 0x82CB57B0 + 12 * 100, default 0x1)

// Sampler state getters (off_82E50BD0, field 0).
BANJO_RENUT_HOOK(sub_8267CB98, GetSamplerStateHook<0>); // D3DDevice_GetSamplerState_AddressU  // clos2-nx: Katamari sub_824DDC68, sampler state 0 getter (state table 0x82CB5C70 + 12 * 0, default 0x0)
BANJO_RENUT_HOOK(sub_8267CBE8, GetSamplerStateHook<1>); // D3DDevice_GetSamplerState_AddressV  // clos2-nx: Katamari sub_824DDCB8, sampler state 1 getter (state table 0x82CB5C70 + 12 * 1, default 0x0)
BANJO_RENUT_HOOK(sub_8267CC38, GetSamplerStateHook<2>); // D3DDevice_GetSamplerState_AddressW  // clos2-nx: Katamari sub_824DDD08, sampler state 2 getter (state table 0x82CB5C70 + 12 * 2, default 0x0)
BANJO_RENUT_HOOK(sub_8267CB38, GetSamplerStateHook<3>); // D3DDevice_GetSamplerState_BorderColor  // clos2-nx: Katamari sub_824DDC10, sampler state 3 getter (state table 0x82CB5C70 + 12 * 3, default 0x0)
BANJO_RENUT_HOOK(sub_8267C658, GetSamplerStateHook<4>); // D3DDevice_GetSamplerState_MagFilter  // clos2-nx: Katamari sub_824DD740, sampler state 4 getter (state table 0x82CB5C70 + 12 * 4, default 0x0)
BANJO_RENUT_HOOK(sub_8267C4B0, GetSamplerStateHook<5>); // D3DDevice_GetSamplerState_MinFilter  // clos2-nx: Katamari sub_824DD5B0, sampler state 5 getter (state table 0x82CB5C70 + 12 * 5, default 0x0)
BANJO_RENUT_HOOK(sub_8267C770, GetSamplerStateHook<6>); // D3DDevice_GetSamplerState_MipFilter  // clos2-nx: Katamari sub_824DD850, sampler state 6 getter (state table 0x82CB5C70 + 12 * 6, default 0x2)
BANJO_RENUT_HOOK(sub_8267C9B0, GetSamplerStateHook<7>); // D3DDevice_GetSamplerState_MipMapLodBias  // clos2-nx: Katamari sub_824DDA80, sampler state 7 getter (state table 0x82CB5C70 + 12 * 7, default 0x0)
BANJO_RENUT_HOOK(sub_8267CA60, GetSamplerStateHook<8>); // D3DDevice_GetSamplerState_MaxMipLevel  // clos2-nx: Katamari sub_824DDB30, sampler state 8 getter (state table 0x82CB5C70 + 12 * 8, default 0x0)
BANJO_RENUT_HOOK(sub_8267C898, GetSamplerStateHook<9>); // D3DDevice_GetSamplerState_MaxAnisotropy  // clos2-nx: Katamari sub_824DD968, sampler state 9 getter (state table 0x82CB5C70 + 12 * 9, default 0x1)
BANJO_RENUT_HOOK(sub_8267C720, GetSamplerStateHook<10>); // D3DDevice_GetSamplerState_MagFilterZ  // clos2-nx: Katamari sub_824DD800, sampler state 10 getter (state table 0x82CB5C70 + 12 * 10, default 0x0)
BANJO_RENUT_HOOK(sub_8267C580, GetSamplerStateHook<11>); // D3DDevice_GetSamplerState_MinFilterZ  // clos2-nx: Katamari sub_824DD670, sampler state 11 getter (state table 0x82CB5C70 + 12 * 11, default 0x0)
BANJO_RENUT_HOOK(sub_8267C820, GetSamplerStateHook<12>); // D3DDevice_GetSamplerState_SeparateZFilterEnable  // clos2-nx: Katamari sub_824DD8F0, sampler state 12 getter (state table 0x82CB5C70 + 12 * 12, default 0x0)
BANJO_RENUT_HOOK(sub_8267CAE0, GetSamplerStateHook<13>); // D3DDevice_GetSamplerState_MinMipLevel  // clos2-nx: Katamari sub_824DDBB0, sampler state 13 getter (state table 0x82CB5C70 + 12 * 13, default 0xD)
BANJO_RENUT_HOOK(sub_8267CC90, GetSamplerStateHook<14>); // D3DDevice_GetSamplerState_TrilinearThreshold  // clos2-nx: Katamari sub_824DDD60, sampler state 14 getter (state table 0x82CB5C70 + 12 * 14, default 0x0)
BANJO_RENUT_HOOK(sub_8267C908, GetSamplerStateHook<15>); // D3DDevice_GetSamplerState_AnisotropyBias  // clos2-nx: Katamari sub_824DD9D8, sampler state 15 getter (state table 0x82CB5C70 + 12 * 15, default 0x0)
BANJO_RENUT_HOOK(sub_8267CCE8, GetSamplerStateHook<16>); // D3DDevice_GetSamplerState_HGradientExpBias  // clos2-nx: Katamari sub_824DDDB8, sampler state 16 getter (state table 0x82CB5C70 + 12 * 16, default 0x0)
BANJO_RENUT_HOOK(sub_8267CD40, GetSamplerStateHook<17>); // D3DDevice_GetSamplerState_VGradientExpBias  // clos2-nx: Katamari sub_824DDE10, sampler state 17 getter (state table 0x82CB5C70 + 12 * 17, default 0x0)
BANJO_RENUT_HOOK(sub_8267CD98, GetSamplerStateHook<18>); // D3DDevice_GetSamplerState_WhiteBorderColorW  // clos2-nx: Katamari sub_824DDE68, sampler state 18 getter (state table 0x82CB5C70 + 12 * 18, default 0x0)
BANJO_RENUT_HOOK(sub_8267CDF8, GetSamplerStateHook<19>); // D3DDevice_GetSamplerState_PointBorderEnable  // clos2-nx: Katamari sub_824DDEC8, sampler state 19 getter (state table 0x82CB5C70 + 12 * 19, default 0x1)

// clos2-nx (2026-12-24): SetSurfaces, and the queries. The query object is the one the hooks above read (type +4, issued
// bit +20, fence +24, blocks from +28, their number at +148: 8268E330 and 8268E5E0), as in Blur and Dragon Age II.
BANJO_RENUT_HOOK(sub_8267DE28, D3DDevice_SetSurfaces_hook);  // D3DDevice_SetSurfaces
RENUT_D3DQUERY_GETDATA_HOOK(sub_8268E5E0);
RENUT_D3DQUERY_ISSUE_HOOK(sub_8268E330);
