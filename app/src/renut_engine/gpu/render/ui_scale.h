// banjo-nx (2026-10-21, internal resolution, the user's request): the 3D image at the internal resolution, the HUD at the
// display's (ui_scale.cpp).
#pragma once

#include <cstdint>

namespace renut::gpu {

struct HostSurface;
}  // namespace renut::gpu
namespace plume {
struct RenderRect;
struct RenderFramebuffer;
enum class RenderFormat;
}
namespace renut::gpu {

// Right after the frame's final composite into 'surface' (and SMAA): notes the composite (gameplay frames draw the 3D
// image at the internal resolution) and, when the surface is at another scale than the display's, scales its image into
// its UI target (surfaces.h, UiSurfaceLocked) and redirects the rest of the frame there. True when it recorded the pass:
// the caller binds its targets, pipeline, layout and viewport again.
// pgr4-nx (2026-12-11): source_slot, when given, is the image to scale instead of the surface's (FXAA's texture, at the
// surface's size, already in the shader-read layout).
// pgr4-nx (2026-12-11, renut_fxaa_fused): 'fxaa', FXAA folded into the bilinear upscale (one pass, no FXAA texture).
// pgr4-nx (2026-12-11, renut_smaa_fused): 'smaa_weights', SMAA's weights texture (SmaaRunLocked fused): its blend folded
// into the bilinear upscale.
bool UiScaleAfterCompositeLocked(HostSurface *surface, uint32_t source_slot = UINT32_MAX, bool fxaa = false,
                                 uint32_t smaa_weights = UINT32_MAX);
// pgr4-nx (2026-12-11): whether UiScaleAfterCompositeLocked would scale this surface now (its own tests), so FXAA can
// write the upscale's source instead of the surface.
bool UiScaleWillRunLocked(const HostSurface *surface);
// pgr4-nx (2026-12-11, renut_fxaa_copy 3): at the display's resolution, FXAA from the surface into its UI target and the
// frame redirected there, as after the upscale: no copy of the target first or back. True when it recorded the pass
// (the caller binds its state again); false and nothing recorded otherwise.
bool FxaaToUiLocked(HostSurface *surface);

// clos2-nx (2026-12-27, renut_split_composite; render/split_composite_rule.h): a composite that its stencil test keeps out of a
// part of the image, which the next draw fills with the opposite test. When an upscale would follow it, the anti-aliasing and the
// upscale wait for that draw: CompositeHookRunLocked (render/draw.cpp), called right after the composite, records nothing then, and
// the draw after the other half, or a resolve before it, runs them. A next draw that is not the other half runs
// them first, as without the hold. A clear between the two needs nothing: the frame is still in the scene's own target.
struct SplitComposite {
  const uint8_t *device_state = nullptr;  // the draw under way (render/draw.cpp DrawStateLocked)
  HostSurface *surface = nullptr;         // held: the composite's target
  uint64_t generation = 0, frame = 0;
  uint32_t depth_control = 0, ref_mask = 0, depth_va = 0;
  bool filled = false;  // the other half is drawn, or is the draw under way
  bool smaa_after = false, fxaa_after = false, taa_after = false;  // what CompositeHookRunLocked was asked for
};
extern SplitComposite g_split_composite;
bool SplitCompositeHoldLocked(HostSurface *surface, bool smaa_after, bool fxaa_after, bool taa_after);
bool CompositeHookRunLocked(HostSurface *target, bool smaa_after, bool fxaa_after, bool smaa_only, bool taa_after);  // render/draw.cpp
void SplitCompositeNextDrawSlow(const uint8_t *device_state);
void SplitCompositeFinishLocked();
[[gnu::always_inline]] inline void SplitCompositeNextDrawLocked(const uint8_t *device_state) {
  g_split_composite.device_state = device_state;
  if (g_split_composite.surface) [[unlikely]]
    SplitCompositeNextDrawSlow(device_state);
}
[[gnu::always_inline]] inline void SplitCompositeBeforeResolveLocked() {
  if (g_split_composite.surface) [[unlikely]]
    SplitCompositeFinishLocked();
}

// After that, the first draw of the frame that tests depth (or stencil) with the scene's depth target bound (the menus'
// 3D icons on their item bars, drawn after the composite): fills the UI depth target at the display's resolution from
// it (nearest texel; the stencil 0) and redirects the rest of the frame's lookups of it there. The UI depth target, or
// nullptr (no redirect this frame, a multisampled depth target, ...). The caller binds its state again.
HostSurface *UiDepthAfterCompositeLocked(HostSurface *depth);
// ssasr-nx (2026-12-01, ssasr_ui_depth_partial): the same pass in parts (ui_scale.cpp).
HostSurface *UiDepthPassLocked(HostSurface *depth, bool begin, const plume::RenderRect *rects, uint32_t rect_count);
// ssasr-nx (2026-12-01, ssasr_cascade_layers): the pass one to one into 'fb' from the float texture in 'source_slot'.
// Port 1767: or from a texture of source_w x source_h (0: the same size): the nearest texel.
bool UiDepthCopyLocked(plume::RenderFramebuffer *fb, plume::RenderFormat depth_format, uint32_t source_slot, uint32_t w,
                       uint32_t h, uint32_t source_w = 0, uint32_t source_h = 0);

// The size of the 3D picture, for the console's overlay (the Switch alone; nothing elsewhere).
void NoteOverlaySize(const HostSurface *surface) noexcept;
}  // namespace renut::gpu
