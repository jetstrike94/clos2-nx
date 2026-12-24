// clos2-nx: hand-written natives of the library (natives/) for this game's own copies of the same functions.
// Written by tools/clos2_library_natives.py: do not edit; run it again. GPL-3.0; credits: pgr3-nx, pgr4-nx, blur-nx.
#pragma once
#include "cpu/hot/sdk/katamari_sdk_natives.h"  // SdkOn: the switches

// ---- natives/pgr4/sdk/pgr4_sdk_crt_natives.h
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>
#include "cpu/banjo_hot_common.h"
#ifndef PGR4_CRT_ON
#define PGR4_CRT_ON(k) true
#endif
namespace banjo::hand {
namespace clos2_pgr4crt {

enum CrtKey : uint32_t {
  kStrchr, kStrrchr, kStrncmp, kStrncpy, kWcsncpy, kStrncat, kWcslen, kStrnicmp, kStricmp, kCaseMap,
  kMemchr, kWcscmp, kWcsstr, kStrspn, kStrcspn, kWcscpy, kStrlen, kMbtowc, kStrstr, kStrnlen, kStrpbrk, kStrcmp, kMemcmp,
  kWcschr, kWcscspn, kWcsnlen, kFloorCeil, kCtlMap, kWctype, kWcaseMap, kLwr, kWdigit,
  kCtype, kFloatBits, kU64ToDouble, kRint, kFrexpLdexp, kStatus, kFrexp, kFpClass, kXtoa, kFpCtl, kMisc, kSecure
};

[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
// n >= 1 bytes from a on one side of the physical-address split of the PC build (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte? (64-bit, no wrap; an, bn >= 1)
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint64_t an, uint32_t b, uint64_t bn) {
  return uint64_t(a) < uint64_t(b) + bn && uint64_t(b) < uint64_t(a) + an;
}
[[gnu::always_inline]] inline double D(uint64_t bits) { return std::bit_cast<double>(bits); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
constexpr uint64_t kSign = 0x8000000000000000ull;

}  // namespace clos2_pgr4crt
namespace n_82958610 {  // strchr
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kStrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    uint32_t b;
    while ((b = clos2_pgr4crt::R8(base, p)) != 0) ++p;
    ctx.r3.u32 = p;
    ctx.r6.u64 = 0;
    return true;
  }
  for (;;) {
    const uint32_t b = clos2_pgr4crt::R8(base, p);
    if (b == 0) {
      ctx.r3.s64 = 0;
      ctx.r6.u64 = 0;
      return true;
    }
    if (int32_t(b) == c) {
      ctx.r3.u32 = p;
      ctx.r6.u64 = b;
      return true;
    }
    ++p;
  }
}
}  // namespace n_82958610
namespace n_82958D80 {  // strrchr
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kStrrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    while (clos2_pgr4crt::R8(base, p) != 0) ++p;
    ctx.r3.u32 = p;
    return true;
  }
  bool found = false;
  uint32_t last = 0;
  for (;; ++p) {
    const uint32_t b = clos2_pgr4crt::R8(base, p);
    if (int32_t(b) == c) {
      found = true;
      last = p;
    } else if (b == 0) {
      break;
    }
  }
  if (found)
    ctx.r3.u32 = last;  // mr r3,r9 copies the whole register; r9's upper half is r3's own
  else
    ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_82958D80
namespace n_82958410 {  // strncmp
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kStrncmp)) [[unlikely]] return false;
  if (ctx.r5.s32 <= 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int64_t ca = clos2_pgr4crt::R8(base, a + i), cb = clos2_pgr4crt::R8(base, b + i), d = ca - cb;
    if (i + 1u == n || ca == 0 || d != 0) {
      ctx.r3.s64 = d;
      return true;
    }
  }
}
}  // namespace n_82958410
namespace n_829601E0 {  // _stricmp
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kStricmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    uint64_t cb = clos2_pgr4crt::R8(base, b + i), ca = clos2_pgr4crt::R8(base, a + i);
    uint64_t d = ca - cb;
    if (cb == 0) {
      ctx.r3.u64 = d;
      return true;
    }
    if (d == 0) continue;
    if (cb >= 65 && cb <= 90) cb |= 32;
    if (ca >= 65 && ca <= 90) ca |= 32;
    d = ca - cb;
    if (d != 0) {
      ctx.r3.u64 = d;
      return true;
    }
  }
}
}  // namespace n_829601E0
namespace clos2_pgr4crt {
template <bool Cspn>
[[gnu::always_inline]] inline bool SpanSet(PPCContext& __restrict ctx, uint8_t* base, auto& s) {
  const uint32_t sp = ctx.r1.u32 - 32u, str = ctx.r3.u32, set = ctx.r4.u32;
  if (!Straight(sp, 32)) [[unlikely]] return false;
  uint8_t bits[32] = {};
  uint32_t nset = 0;
  for (;; ++nset) {
    const uint32_t c = R8(base, set + nset);
    if (c == 0) break;
    bits[c >> 3] |= uint8_t(1u << (c & 7));
  }
  if (Cspn) bits[0] |= 1;
  uint32_t i = 0;
  for (;; ++i) {
    const uint32_t c = R8(base, str + i);
    const bool in = (bits[c >> 3] & (1u << (c & 7))) != 0;
    if (Cspn ? in : !in) break;
  }
  // the walked bytes (i + 1) and the set string (nset + 1) must not be the stack words (the original reads them after
  // and while writing)
  if (Overlap(str, uint64_t(i) + 1u, sp, 32) || Overlap(set, uint64_t(nset) + 1u, sp, 32)) [[unlikely]] return false;
  if (!s.Note(sp, 32)) [[unlikely]] return true;
  if (nset != 0) ::banjo::hot::Card(base, sp, 32);  // the zero fill and the terminator bit are stack stores (no card); the set's characters' bit stores are carded
  std::memcpy(::banjo::hot::Raw(base, sp), bits, 32);
  ctx.r3.u64 = i;
  return true;
}
}  // namespace clos2_pgr4crt
namespace n_8295EB80 {  // wcslen
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kWcslen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  uint32_t len = 0;
  while (clos2_pgr4crt::R16(base, a + 2u * len) != 0) {
    ++len;
    if (len > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint64_t diff = 2ull * (uint64_t(len) + 1u);
  ctx.r3.s64 = int64_t(int32_t(uint32_t(diff)) >> 1) - 1;
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_8295EB80
namespace clos2_pgr4crt {
template <uint32_t Mask>
[[gnu::always_inline]] inline bool Ctype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t tbl = R32(base, 0x82A7F0E8u + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = R16(base, idx + tbl) & Mask;
  return true;
}
}  // namespace clos2_pgr4crt
}  // namespace banjo::hand
#define PGR4_CRT_CTYPE_NATIVE(ADDR, MASK)                                                                                 \
  namespace n_##ADDR {                                                                                                   \
  template <class S>                                                                                                      \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {          \
    if (!PGR4_CRT_ON(clos2_pgr4crt::kCtype)) [[unlikely]] return false;                                                         \
    return clos2_pgr4crt::Ctype<MASK>(ctx, base);                                                                               \
  }                                                                                                                       \
  }
#undef PGR4_CRT_CTYPE_NATIVE
namespace banjo::hand {
namespace n_82975728 {  // mbtowc of the C locale
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kMbtowc)) [[unlikely]] return false;
  if (ctx.r4.u32 == 0 || ctx.r5.u32 == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t b = clos2_pgr4crt::R8(base, ctx.r4.u32);
  const uint32_t dst = ctx.r3.u32;
  if (dst != 0) {
    if (!clos2_pgr4crt::Straight(dst, 2)) [[unlikely]] return false;
    if (!s.Note(dst, 2)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, 2);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    d[0] = 0;
    d[1] = uint8_t(b);
  }
  ctx.r3.s64 = b != 0 ? 1 : 0;
  return true;
}
}  // namespace n_82975728
namespace n_829637A0 {  // frexp exponent
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!clos2_pgr4crt::Straight(a, 8)) [[unlikely]] return false;
  const uint64_t x = clos2_pgr4crt::B(ctx.f1.f64);
  if (!s.Note(a, 8)) [[unlikely]] return true;
  clos2_pgr4crt::W64(base, a, x);
  ctx.r3.s64 = int16_t(int64_t((x >> 52) & 0x7FFu) - 1022);
  return true;
}
}  // namespace n_829637A0
namespace n_82964060 {  // status word to code
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kStatus)) [[unlikely]] return false;
  const uint32_t v = ctx.r3.u32;
  uint64_t r;
  if (v & 0x20u)
    r = 5;
  else if (v & 0x08u)
    r = 1;
  else if (v & 0x04u)
    r = 2;
  else if (v & 0x01u)
    r = 3;
  else
    r = (v << 1) & 4u;
  ctx.r3.u64 = r;
  return true;
}
}  // namespace n_82964060
namespace clos2_pgr4crt {
struct FramePlan {
  bool lr = false, nv = false, chain = false;
  uint32_t nvw = 1;     // non-volatile words stored just below the link register word (r31 at -16; r30, r31 at -24, -16)
  uint32_t size = 96;   // the frame (the back chain word is at r1 - size)
};
template <bool Nv, uint32_t NvWords = 1, uint32_t Size = 96>
[[gnu::always_inline]] inline FramePlan PlanFrame() {
  FramePlan p;
  p.nvw = NvWords;
  p.size = Size;
#ifdef REX_DEAD_LR_SAVE
  REX_DEAD_LR_SAVE(p.lr = true);
#else
  p.lr = true;
#endif
  if constexpr (Nv) {
#ifdef REX_DEAD_SAVE
    REX_DEAD_SAVE(p.nv = true);
#else
    p.nv = true;
#endif
  }
#ifdef REX_CHAIN_STORE
  REX_CHAIN_STORE(p.chain = true);
#else
  p.chain = true;
#endif
  return p;
}
template <class S>
[[gnu::always_inline]] inline bool FrameNote(const FramePlan& p, uint32_t r1, S& s) {
  return (!p.lr || s.Note(r1 - 8u, 4)) && (!p.nv || s.Note(r1 - 8u * (p.nvw + 1u), 8u * p.nvw)) &&
         (!p.chain || s.Note(r1 - p.size, 4));
}
[[gnu::always_inline]] inline void FrameWrite(const FramePlan& p, uint8_t* base, const PPCContext& ctx) {
  const uint32_t r1 = ctx.r1.u32;
  if (p.lr) W32(base, r1 - 8u, uint32_t(ctx.lr));
  if (p.nv)
    for (uint32_t k = 0; k < p.nvw; ++k) W64(base, r1 - 8u * (p.nvw + 1u) + 8u * k, 0);
  if (p.chain) W32(base, r1 - p.size, r1);
}
// Characters of W bytes (1 or 2, guest byte order for 2).
template <int W>
[[gnu::always_inline]] inline uint32_t RC(uint8_t* base, uint32_t a) {
  if constexpr (W == 1) return R8(base, a); else return R16(base, a);
}
constexpr uint32_t kLimit = 0x10000000u;  // string lengths the natives look at (longer: declined)
// The part a secure native shares: do the checks of its destination range, note and write the frame and the copy.
// dst/src/units: copy `units` characters from src to dst and store `term` zero characters after them (0 or 1).
template <int W, class S>
[[gnu::always_inline]] inline bool SecureWrite(PPCContext& __restrict ctx, uint8_t* base, S& s, const FramePlan& plan,
                                               uint32_t dst, uint32_t src, uint32_t units, uint32_t zeros, uint32_t reads = ~0u) {
  if (ctx.r1.u64 >> 32) [[unlikely]] return false;  // the frame's stwu / addi would drop r1's upper half (idea 41's r1l.u64 = ea)
  if (reads == ~0u) reads = units;                 // source characters the original reads (its terminator included)
  const uint32_t nb = (units + zeros) * W;  // bytes written at dst
  const uint32_t r1 = ctx.r1.u32;
  if (nb != 0 && !Straight(dst, nb)) [[unlikely]] return false;
  if (units != 0 && !Straight(src, units * W)) [[unlikely]] return false;
  if (!Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (nb != 0 && Overlap(dst, nb, r1 - 96u, 96)) [[unlikely]] return false;
  if (reads != 0 && nb != 0 && dst != src && Overlap(src, uint64_t(reads) * W, dst, nb)) [[unlikely]] return false;
  if (reads > units && !Straight(src, reads * W)) [[unlikely]] return false;
  if (!FrameNote(plan, r1, s)) [[unlikely]] return true;
  if (nb != 0 && !s.Note(dst, nb)) [[unlikely]] return true;
  FrameWrite(plan, base, ctx);
  if (nb != 0) {
    ::banjo::hot::Card(base, dst, nb);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    if (units != 0 && dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), units * W);
    if (zeros) std::memset(d + units * W, 0, zeros * W);
  }
  return true;
}
// Length of the string at a in characters (the terminator not counted), looking at no more than `max` characters;
// returns max + 1 when there is no terminator within them.
template <int W>
[[gnu::always_inline]] inline uint32_t Len(uint8_t* base, uint32_t a, uint32_t max) {
  uint32_t i = 0;
  while (i < max) {
    if (RC<W>(base, a + uint32_t(W) * i) == 0) return i;
    ++i;
  }
  return max + 1;
}
}  // namespace clos2_pgr4crt
namespace clos2_pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool CpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > kLimit) [[unlikely]] return false;
  const uint32_t t = Len<W>(base, src, size);  // terminator index (< size) or size + 1
  if (t >= size) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst, src, t + 1u, 0)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace clos2_pgr4crt
namespace clos2_pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool CatS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > kLimit) [[unlikely]] return false;
  const uint32_t e = Len<W>(base, dst, size);
  if (e >= size) [[unlikely]] return false;  // no terminator inside size
  const uint32_t t = Len<W>(base, src, size - e);
  if (t >= size - e) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst + uint32_t(W) * e, src, t + 1u, 0)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace clos2_pgr4crt
namespace clos2_pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (size > kLimit) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (dst == 0) {
    if (count != 0 || size != 0 || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
    if (!Straight(ctx.r1.u32 - 96u, 96)) [[unlikely]] return false;
    if (!FrameNote(plan, ctx.r1.u32, s)) [[unlikely]] return true;
    FrameWrite(plan, base, ctx);
    ctx.r3.u64 = 0;
    return true;
  }
  if (size == 0) [[unlikely]] return false;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else {
    if (src == 0) [[unlikely]] return false;
    if (ctx.r6.s32 == -1) {
      const uint32_t t = Len<W>(base, src, size);  // terminator index < size, or size + 1
      if (t < size) {
        units = reads = t + 1u;
        zeros = 0;
      } else {
        units = size - 1u;
        reads = size;  // the original copies size characters and overwrites the last
        result = 80;
      }
    } else {
      const uint32_t lim = count < size ? count : size;
      const uint32_t t = Len<W>(base, src, lim);   // terminator index < lim, or lim + 1
      const uint32_t n = t < lim ? t : lim;
      if (n >= size) [[unlikely]] return false;    // no room for the terminator
      units = n;
      reads = t < lim ? t + 1u : n;                // the terminator is copied (read) when it comes first
    }
  }
  if (!SecureWrite<W>(ctx, base, s, plan, dst, src, units, zeros, reads)) [[unlikely]] return false;
  ctx.r3.u64 = result;
  return true;
}
}  // namespace clos2_pgr4crt
namespace clos2_pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcatS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (dst == 0 || size == 0 || size > clos2_pgr4crt::kLimit) [[unlikely]] return false;
  if (count != 0 && src == 0) [[unlikely]] return false;
  const uint32_t e = Len<W>(base, dst, size);
  if (e >= size) [[unlikely]] return false;
  const uint32_t room = size - e;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else if (ctx.r6.s32 == -1) {
    const uint32_t t = Len<W>(base, src, room);
    if (t < room) {
      units = reads = t + 1u;
      zeros = 0;
    } else {
      units = room - 1u;
      reads = room;
      result = 80;
    }
  } else {
    const uint32_t lim = count < room ? count : room;
    const uint32_t t = Len<W>(base, src, lim);
    const uint32_t n = t < lim ? t : lim;
    if (n >= room) [[unlikely]] return false;
    units = n;
    reads = t < lim ? t + 1u : n;
  }
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst + uint32_t(W) * e, src, units, zeros, reads)) [[unlikely]] return false;
  ctx.r3.u64 = result;
  return true;
}
}  // namespace clos2_pgr4crt
namespace n_82BC4AE0 {  // memcmp
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kMemcmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32, n = ctx.r5.u32;
  uint32_t i = 0;
  if (n >= 8) {
    for (uint32_t blk = 0; blk < (n >> 3); ++blk, i += 8) {
      uint32_t k = 0;
      for (; k < 8; ++k)
        if (clos2_pgr4crt::R8(base, a + i + k) != clos2_pgr4crt::R8(base, b + i + k)) break;
      if (k < 8) {
        ctx.r3.s64 = clos2_pgr4crt::R8(base, a + i + k) < clos2_pgr4crt::R8(base, b + i + k) ? -1 : 1;
        return true;
      }
    }
  }
  for (uint32_t t = n < 8 ? n : (n & 7u); t != 0; --t, ++i) {
    const uint64_t ca = clos2_pgr4crt::R8(base, a + i), cb = clos2_pgr4crt::R8(base, b + i);
    if (ca != cb || t == 1) {
      ctx.r3.u64 = ca - cb;
      return true;
    }
  }
  ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_82BC4AE0
namespace clos2_pgr4crt {
template <bool Ceil>
[[gnu::always_inline]] inline bool FloorCeil(PPCContext& __restrict ctx) {
  const double x = ctx.f1.f64;
  double f0 = double(::rex::ppc::fctidz(x));
  ctx.fpscr.disableFlushMode();
  const uint64_t ax = B(x) & ~kSign;
  const double f12 = D(0x43ABC16D674EC800ull) - D(ax);
  const double f11 = D(ax ^ kSign);
  const double f10 = Ceil ? f0 - x : x - f0;
  const double f13 = Ceil ? f0 + 1.0 : f0 - 1.0;
  f0 = ::rex::ppc::GeZeroAnyMode(f10) ? f0 : f13;
  f0 = ::rex::ppc::GeZeroAnyMode(f12) ? f0 : x;
  ctx.f1.f64 = ::rex::ppc::GeZeroAnyMode(f11) ? x : f0;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  return true;
}
}  // namespace clos2_pgr4crt
namespace n_8295E328 {  // control word translation
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR4_CRT_ON(clos2_pgr4crt::kCtlMap)) [[unlikely]] return false;
  const uint32_t v = ctx.r3.u32;
  uint32_t r = 0;
  switch (v & 3u) {
    case 1: r = 768; break;
    case 2: r = 512; break;
    case 3: r = 256; break;
    default: break;
  }
  if (v & 0x08u) r |= 1;
  if (v & 0x20u) r |= 2;
  if (v & 0x40u) r |= 4;
  if (v & 0x10u) r |= 8;
  if (v & 0x80u) r |= 16;
  ctx.r3.u64 = r | 0x80000u;
  return true;
}
}  // namespace n_8295E328
namespace clos2_pgr4crt {
[[gnu::always_inline]] inline bool WCtype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t c = ctx.r3.u32 & 0xFFFFu;
  if (c >= 256u) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t tbl = R32(base, 0x82A7EE94u);
  ctx.r3.u64 = R16(base, tbl + 2u * c) & (ctx.r4.u32 & 0xFFFFu);
  return true;
}
}  // namespace clos2_pgr4crt
namespace clos2_pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool LwrInPlace(PPCContext& __restrict ctx, uint8_t* base, S& s, const FramePlan& plan,
                                              uint32_t str, uint32_t n) {
  const uint32_t r1 = ctx.r1.u32;
  if (!Straight(r1 - plan.size, plan.size) || !Straight(str, (n + 1u) * W)) [[unlikely]] return false;
  if (Overlap(str, uint64_t(n + 1u) * W, r1 - plan.size, plan.size)) [[unlikely]] return false;
  uint32_t first = ~0u, last = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t c = RC<W>(base, str + W * i);
    if (c >= 65u && c <= 90u) {
      if (first == ~0u) first = i;
      last = i;
    }
  }
  if (!FrameNote(plan, r1, s)) [[unlikely]] return true;
  if (first != ~0u && !s.Note(str + W * first, W * (last - first + 1u))) [[unlikely]] return true;
  FrameWrite(plan, base, ctx);
  if (first != ~0u) {
    ::banjo::hot::Card(base, str + W * first, W * (last - first + 1u));
    for (uint32_t i = first; i <= last; ++i) {
      const uint32_t c = RC<W>(base, str + W * i);
      if (c >= 65u && c <= 90u) {
        if constexpr (W == 1) *::banjo::hot::Raw(base, str + i) = uint8_t(c + 32u);
        else { uint8_t* d = ::banjo::hot::Raw(base, str + 2u * i); d[0] = 0; d[1] = uint8_t(c + 32u); }
      }
    }
  }
  return true;
}
template <int W, class S>
[[gnu::always_inline]] inline bool LwrS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t str = ctx.r3.u32, size = ctx.r4.u32;
  if (str == 0 || size == 0 || size > kLimit || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  const uint32_t n = Len<W>(base, str, size);  // terminator index (< size) or size + 1
  if (n >= size) [[unlikely]] return false;
  const auto plan = PlanFrame<true, 2, 112>();
  if (!LwrInPlace<W>(ctx, base, s, plan, str, n)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace clos2_pgr4crt
}  // namespace banjo::hand

// ---- natives/pgr3/sdk/pgr3_sdk_crt_natives.h
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>
#include "cpu/banjo_hot_common.h"
#ifndef PGR3_CRT_ON
#define PGR3_CRT_ON(k) true
#endif
#ifdef REX_DEAD_DEF
#define PGR3_DEAD_DEF(reg, statement) REX_DEAD_DEF(reg, statement)
#else
#define PGR3_DEAD_DEF(reg, statement) statement
#endif
namespace banjo::hand {
namespace clos2_pgr3crt {

enum CrtKey : uint32_t {
  kStrchr, kStrrchr, kStrncmp, kStrncpy, kWcsncpy, kWcsncmp, kStrncat, kWcslen, kStrnicmp, kStricmp, kCaseMap,
  kMemchr, kWcscmp, kWcsstr, kStrspn, kStrcspn, kWcscpy, kWcscat, kWcsncat, kStrlen, kTowlower, kMbtowc,
  kCtype, kFloatBits, kU64ToDouble, kRint, kFrexpLdexp, kStatus, kFrexp, kFpClass, kXtoa, kDiv, kFpCtl, kMisc, kSecure, kRintWrap
};

[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
// n >= 1 bytes from a on one side of the physical-address split of the PC build (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte? (64-bit, no wrap; an, bn >= 1)
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint64_t an, uint32_t b, uint64_t bn) {
  return uint64_t(a) < uint64_t(b) + bn && uint64_t(b) < uint64_t(a) + an;
}
[[gnu::always_inline]] inline double D(uint64_t bits) { return std::bit_cast<double>(bits); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
constexpr uint64_t kSign = 0x8000000000000000ull;

}  // namespace clos2_pgr3crt
namespace n_8295F340 {  // memchr
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR3_CRT_ON(clos2_pgr3crt::kMemchr)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  if (n > 0x7FFFFFFFu) [[unlikely]] return false;
  const int32_t c = ctx.r4.s32;
  const uint32_t p0 = ctx.r3.u32;
  uint32_t b = 0;
  uint32_t i = 0;
  bool hit = false;
  for (; i < n; ++i) {
    b = clos2_pgr3crt::R8(base, p0 + i);
    if (int32_t(b) == c) {
      hit = true;
      break;
    }
  }
  ctx.r5.s64 = ctx.r5.s64 - 1;
  ctx.r6.u64 = b;
  if (hit) {
    ctx.r3.u32 = p0 + i;
  } else {
    ctx.r3.s64 = 0;
  }
  return true;
}
}  // namespace n_8295F340
namespace clos2_pgr3crt {
template <bool Cspn>
[[gnu::always_inline]] inline bool SpanSet(PPCContext& __restrict ctx, uint8_t* base, auto& s) {
  const uint32_t sp = ctx.r1.u32 - 32u, str = ctx.r3.u32, set = ctx.r4.u32;
  if (!Straight(sp, 32)) [[unlikely]] return false;
  uint8_t bits[32] = {};
  uint32_t nset = 0;
  for (;; ++nset) {
    const uint32_t c = R8(base, set + nset);
    if (c == 0) break;
    bits[c >> 3] |= uint8_t(1u << (c & 7));
  }
  if (Cspn) bits[0] |= 1;
  uint32_t i = 0;
  for (;; ++i) {
    const uint32_t c = R8(base, str + i);
    const bool in = (bits[c >> 3] & (1u << (c & 7))) != 0;
    if (Cspn ? in : !in) break;
  }
  // the walked bytes (i + 1) and the set string (nset + 1) must not be the stack words (the original reads them after
  // and while writing)
  if (Overlap(str, uint64_t(i) + 1u, sp, 32) || Overlap(set, uint64_t(nset) + 1u, sp, 32)) [[unlikely]] return false;
  if (!s.Note(sp, 32)) [[unlikely]] return true;
  ::banjo::hot::Card(base, sp, 32);
  std::memcpy(::banjo::hot::Raw(base, sp), bits, 32);
  ctx.r3.u64 = i;
  return true;
}
}  // namespace clos2_pgr3crt
namespace clos2_pgr3crt {
template <uint32_t Mask>
[[gnu::always_inline]] inline bool Ctype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t tbl = R32(base, 0x82543058u + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = R16(base, idx + tbl) & Mask;
  return true;
}
}  // namespace clos2_pgr3crt
}  // namespace banjo::hand
#define PGR3_CRT_CTYPE_NATIVE(ADDR, MASK)                                                                                 \
  namespace n_##ADDR {                                                                                                   \
  template <class S>                                                                                                      \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {          \
    if (!PGR3_CRT_ON(clos2_pgr3crt::kCtype)) [[unlikely]] return false;                                                         \
    return clos2_pgr3crt::Ctype<MASK>(ctx, base);                                                                               \
  }                                                                                                                       \
  }
#undef PGR3_CRT_CTYPE_NATIVE
namespace banjo::hand {
namespace n_82963970 {  // round to nearest even
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR3_CRT_ON(clos2_pgr3crt::kRint)) [[unlikely]] return false;
  const double c = clos2_pgr3crt::D(0x4330000000000000ull);
  const double x = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  ctx.f4.u64 = 0;
  ctx.f5.f64 = c;
  PPCCRRegister cr0{};
  cr0.compare(x, 0.0);  // the original's own compare (the host's status flags stay the same)
  if (cr0.eq) return true;
  const double f6 = clos2_pgr3crt::D(clos2_pgr3crt::B(x) & ~clos2_pgr3crt::kSign);
  ctx.f6.f64 = f6;
  cr0.compare(f6, c);
  if (!cr0.lt) return true;
  volatile double mid;  // the two steps stay two steps (no (x + c) - c folding)
  cr0.compare(x, 0.0);
  if (cr0.lt) {
    mid = x - c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid + c;
  } else {
    mid = x + c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid - c;
  }
  return true;
}
}  // namespace n_82963970
namespace clos2_pgr3crt {
struct FramePlan {
  bool lr = false, nv = false, chain = false;
};
template <bool Nv>
[[gnu::always_inline]] inline FramePlan PlanFrame() {
  FramePlan p;
#ifdef REX_DEAD_LR_SAVE
  REX_DEAD_LR_SAVE(p.lr = true);
#else
  p.lr = true;
#endif
  if constexpr (Nv) {
#ifdef REX_DEAD_SAVE
    REX_DEAD_SAVE(p.nv = true);
#else
    p.nv = true;
#endif
  }
#ifdef REX_CHAIN_STORE
  REX_CHAIN_STORE(p.chain = true);
#else
  p.chain = true;
#endif
  return p;
}
template <class S>
[[gnu::always_inline]] inline bool FrameNote(const FramePlan& p, uint32_t r1, S& s) {
  return (!p.lr || s.Note(r1 - 8u, 4)) && (!p.nv || s.Note(r1 - 16u, 8)) && (!p.chain || s.Note(r1 - 96u, 4));
}
[[gnu::always_inline]] inline void FrameWrite(const FramePlan& p, uint8_t* base, const PPCContext& ctx) {
  const uint32_t r1 = ctx.r1.u32;
  if (p.lr) W32(base, r1 - 8u, uint32_t(ctx.lr));
  if (p.nv) W64(base, r1 - 16u, 0);
  if (p.chain) W32(base, r1 - 96u, r1);
}
// Characters of W bytes (1 or 2, guest byte order for 2).
template <int W>
[[gnu::always_inline]] inline uint32_t RC(uint8_t* base, uint32_t a) {
  if constexpr (W == 1) return R8(base, a); else return R16(base, a);
}
constexpr uint32_t kLimit = 0x10000000u;  // string lengths the natives look at (longer: declined)
// The part a secure native shares: do the checks of its destination range, note and write the frame and the copy.
// dst/src/units: copy `units` characters from src to dst and store `term` zero characters after them (0 or 1).
template <int W, class S>
[[gnu::always_inline]] inline bool SecureWrite(PPCContext& __restrict ctx, uint8_t* base, S& s, const FramePlan& plan,
                                               uint32_t dst, uint32_t src, uint32_t units, uint32_t zeros, uint32_t reads = ~0u) {
  if (reads == ~0u) reads = units;                 // source characters the original reads (its terminator included)
  const uint32_t nb = (units + zeros) * W;  // bytes written at dst
  const uint32_t r1 = ctx.r1.u32;
  if (nb != 0 && !Straight(dst, nb)) [[unlikely]] return false;
  if (units != 0 && !Straight(src, units * W)) [[unlikely]] return false;
  if (!Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (nb != 0 && Overlap(dst, nb, r1 - 96u, 96)) [[unlikely]] return false;
  if (reads != 0 && nb != 0 && dst != src && Overlap(src, uint64_t(reads) * W, dst, nb)) [[unlikely]] return false;
  if (reads > units && !Straight(src, reads * W)) [[unlikely]] return false;
  if (!FrameNote(plan, r1, s)) [[unlikely]] return true;
  if (nb != 0 && !s.Note(dst, nb)) [[unlikely]] return true;
  FrameWrite(plan, base, ctx);
  if (nb != 0) {
    ::banjo::hot::Card(base, dst, nb);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    if (units != 0 && dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), units * W);
    if (zeros) std::memset(d + units * W, 0, zeros * W);
  }
  return true;
}
// Length of the string at a in characters (the terminator not counted), looking at no more than `max` characters;
// returns max + 1 when there is no terminator within them.
template <int W>
[[gnu::always_inline]] inline uint32_t Len(uint8_t* base, uint32_t a, uint32_t max) {
  uint32_t i = 0;
  while (i < max) {
    if (RC<W>(base, a + uint32_t(W) * i) == 0) return i;
    ++i;
  }
  return max + 1;
}
}  // namespace clos2_pgr3crt
namespace clos2_pgr3crt {
template <int W, class S>
[[gnu::always_inline]] inline bool CatS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > kLimit) [[unlikely]] return false;
  const uint32_t e = Len<W>(base, dst, size);
  if (e >= size) [[unlikely]] return false;  // no terminator inside size
  const uint32_t t = Len<W>(base, src, size - e);
  if (t >= size - e) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst + uint32_t(W) * e, src, t + 1u, 0)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace clos2_pgr3crt
namespace clos2_pgr3crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (size > kLimit) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (dst == 0) {
    if (count != 0 || size != 0) [[unlikely]] return false;
    if (!Straight(ctx.r1.u32 - 96u, 96)) [[unlikely]] return false;
    if (!FrameNote(plan, ctx.r1.u32, s)) [[unlikely]] return true;
    FrameWrite(plan, base, ctx);
    ctx.r3.u64 = 0;
    return true;
  }
  if (size == 0) [[unlikely]] return false;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else {
    if (src == 0) [[unlikely]] return false;
    if (ctx.r6.s32 == -1) {
      const uint32_t t = Len<W>(base, src, size);  // terminator index < size, or size + 1
      if (t < size) {
        units = reads = t + 1u;
        zeros = 0;
      } else {
        units = size - 1u;
        reads = size;  // the original copies size characters and overwrites the last
        result = 80;
      }
    } else {
      const uint32_t lim = count < size ? count : size;
      const uint32_t t = Len<W>(base, src, lim);   // terminator index < lim, or lim + 1
      const uint32_t n = t < lim ? t : lim;
      if (n >= size) [[unlikely]] return false;    // no room for the terminator
      units = n;
      reads = t < lim ? t + 1u : n;                // the terminator is copied (read) when it comes first
    }
  }
  if (!SecureWrite<W>(ctx, base, s, plan, dst, src, units, zeros, reads)) [[unlikely]] return false;
  ctx.r3.u64 = result;
  return true;
}
}  // namespace clos2_pgr3crt
namespace n_8295BC30 {  // _fpclass
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false;
  if (!PGR3_CRT_ON(clos2_pgr3crt::kFpClass)) [[unlikely]] return false;
  const uint32_t r1 = ctx.r1.u32;
  if (!clos2_pgr3crt::Straight(r1 - 96u, 120)) [[unlikely]] return false;
  const uint64_t x = clos2_pgr3crt::B(ctx.f1.f64);
  const uint32_t hi16 = uint32_t(x >> 48), hi = uint32_t(x >> 32), lo = uint32_t(x);
  const uint32_t ex = hi16 & 0x7FF0u;
  const uint64_t sgn = (hi16 & 0x8000u) ? ~0ull : 0ull;  // subfic r11,r11,0 / subfe r11,r11,r11
  uint64_t r3;
  bool callee = false;
  if (ex == 0x7FF0u) {
    callee = true;
    if (hi == 0x7FF00000u && lo == 0)
      r3 = 512;
    else if (hi == 0xFFF00000u && lo == 0)
      r3 = 4;
    else
      r3 = ((((hi >> 16) & 0x7FF8u) == 0x7FF8u)) ? 2 : 1;  // 82484EB8 gives 3 (quiet) or 4 (signalling)
  } else if (ex == 0 && ((hi & 0xFFFFFu) != 0 || lo != 0)) {  // a denormal
    uint64_t r11 = sgn & 0xFFFFFFF0u;
    r11 = __builtin_rotateleft64(uint32_t(r11) | (r11 << 32), 0) & 0xFFFFFFFFFFFFFF9Full;
    r3 = r11 + 128;
  } else {
    PPCCRRegister cr6{};
    rex::ppc::CompareAnyMode(cr6, ctx.f1.f64, 0.0);
    if (cr6.eq) {  // +0 or -0
      r3 = (sgn & 0xFFFFFFE0u) + 64;
    } else {
      uint64_t r11 = sgn & 0xFFFFFFF8u;
      r11 = __builtin_rotateleft64(uint32_t(r11) | (r11 << 32), 0) & 0xFFFFFFFFFFFFFF0Full;
      r3 = r11 + 256;
    }
  }
  const auto plan = clos2_pgr3crt::PlanFrame<false>();
  if (!clos2_pgr3crt::FrameNote(plan, r1, s) || !s.Note(r1 + 16u, 8) || (callee && !s.Note(r1 - 80u, 8))) [[unlikely]] return true;
  clos2_pgr3crt::FrameWrite(plan, base, ctx);
  clos2_pgr3crt::W64(base, r1 + 16u, x);
  if (callee) clos2_pgr3crt::W64(base, r1 - 80u, x);
  ctx.r3.u64 = r3;
  return true;
}
}  // namespace n_8295BC30
}  // namespace banjo::hand

// ---- natives/pgr3/sdk/pgr3_sdk_math_natives.h
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>
#include "cpu/banjo_hot_common.h"
#ifndef PGR3M_ON
#define PGR3M_ON(k) true
#endif
#ifndef REX_FNEG_FUSED
#define REX_FNEG_FUSED(x) (-(x))
#endif
namespace banjo::hand {
namespace clos2_pgr3m {

enum Key : uint32_t { kSin, kCos, kAtan, kAtan2, kExp, kFpclass, kAsinAcos, kTan, kLog, kFmod, kModf, kPow, kDynCast };

constexpr uint64_t kSign = 0x8000000000000000ull;
constexpr uint64_t kQNanIndefinite = 0xFFF8000000000000ull;  // the word at 0x82543028
constexpr uint64_t kPosInf = 0x7FF0000000000000ull;          // the word at 0x82543020
constexpr uint64_t kOne = 0x3FF0000000000000ull;             // 0x82001268
constexpr uint64_t kHalf = 0x3FE0000000000000ull;            // 0x8200C0B0
// The sign-extended 64-bit register images the originals build with lis / addi.
constexpr uint64_t kLis8200 = 0xFFFFFFFF82000000ull;  // lis r,-32256
constexpr uint64_t kLis8254 = 0xFFFFFFFF82540000ull;  // lis r,-32172

[[gnu::always_inline]] inline double D(uint64_t b) { return std::bit_cast<double>(b); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
// The result of a separate guest multiply stays a rounded product (no fusion with a following add or subtract).
[[gnu::always_inline]] inline double K(double t) {
#if defined(__aarch64__) || defined(_M_ARM64)
  __asm__("" : "+w"(t));
#elif defined(__x86_64__) || defined(__i386__)
  __asm__("" : "+x"(t));
#endif
  return t;
}
// lfs at byte offset off of a table of big-endian doubles held as bit patterns (the image is big-endian: the word at
// offset 0 is the HIGH half of entry 0), converted to double as the original does (double(float)).
[[gnu::always_inline]] inline double Fw(const uint64_t* t, uint32_t off) {
  const uint32_t w = uint32_t(t[off >> 3] >> ((off & 4u) ? 0 : 32));
  return double(std::bit_cast<float>(w));
}
// lfd at byte offset off.
[[gnu::always_inline]] inline double Td(const uint64_t* t, uint32_t off) { return D(t[off >> 3]); }
[[gnu::always_inline]] inline double Neg(double d) { return D(B(d) ^ kSign); }   // fneg: the bits' sign flipped
[[gnu::always_inline]] inline double Abs(double d) { return D(B(d) & ~kSign); }  // fabs
[[gnu::always_inline]] inline bool IsNan(double d) { return d != d; }
[[gnu::always_inline]] inline bool Ge0(double d) { return ::rex::ppc::GeZeroAnyMode(d); }  // fsel's test
// An int64 result register (fctid / fctidz) as the register's double image, and back.
[[gnu::always_inline]] inline double I2D(int64_t v) { return D(uint64_t(v)); }
[[gnu::always_inline]] inline double FromInt(double regimage) { return double(int64_t(B(regimage))); }  // fcfid

// Stack words (and the other guest words the natives store).
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W16(uint8_t* base, uint32_t a, uint16_t v) {
  v = __builtin_bswap16(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 2);
}
[[gnu::always_inline]] inline uint64_t R64(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// n >= 1 bytes from a on one side of the PC build's physical-address split (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The image's constant tables as big-endian bit patterns, entry i = the doubleword at table + 8 i.
// 0x82542890: sin / cos. Floats at +24 {0.0, 1.0}, +32 {-1.0, 0.5}.
constexpr uint64_t kSinTbl[16] = {
    0x3FF921FB54442D18ull, 0x3FD45F306DC9C883ull, 0x41AA39DE00000000ull, 0x000000003F800000ull,
    0xBF8000003F000000ull, 0x400921FB54400000ull, 0x3DE0B4611A600000ull, 0xBFC5555555555555ull,
    0x3F811111111110B0ull, 0xBF2A01A01A013E1Aull, 0x3EC71DE3A524F063ull, 0xBE5AE6454B5DC0ABull,
    0x3DE6123C686AD430ull, 0xBD6AE420DC08499Cull, 0x3CE880FF6993DF95ull, 0x0000000000000000ull,
};
// 0x82542910: atan / atan2. +168 and +176 are floats {0.0, 0.5} and {1.0, 0.0}.
constexpr uint64_t kAtanTbl[28] = {
    0x3E46A09E667F3BCDull, 0x3FF921FB54442D18ull, 0x400921FB54442D18ull, 0x3FD126145E9ECD56ull,
    0x3FE76CF5D0B09955ull, 0x3FFBB67AE8584CAAull, 0x7FD0000000000000ull, 0xC02B60A651061CE2ull,
    0xC034817FB9E2BCCBull, 0xC020FD3F5C8D6A63ull, 0xBFEACD7AD9B187BDull, 0x4044887CBCC495A9ull,
    0x40558A12040B6DA5ull, 0x404DCA0A320DA3D7ull, 0x402E0C49E14AC710ull, 0x3FF0000000000000ull,
    0x0000000000000000ull, 0x3FE0C152382D7366ull, 0x3FF921FB54442D18ull, 0x3FF0C152382D7366ull,
    0x0010000000000000ull, 0x000000003F000000ull, 0x3F80000000000000ull, 0x4415AF1D78B58C40ull,
    0x3FF921FB54400000ull, 0x3DD0B4611A600000ull, 0x8247BE9800000000ull, 0x0000000000000000ull,
};

}  // namespace clos2_pgr3m
namespace clos2_pgr3m {
// The C runtime's floating-point environment helper sub_82485030(r3 = 248, r4 = 0xFFFFFFFFC007FEFF) that every matherr-style
// wrapper (asin / acos, tan, log, fmod, modf, pow) calls first and last: mffs, a read-modify-write of the low word through
// the stack at r1 - 8 / r1 - 4, mtfsf. The first call clears the rounding bits (to-nearest for the whole computation), the
// second puts the old ones back. A native takes only the case the host is already in round-to-nearest (loadFromHost() == 0,
// the game never leaves it): then both calls store zeros, leave r3 = 248, r5 = 0, r6 = 0, and mtfsf changes nothing. The
// loadFromHost / storeFromGuest calls are the original's own, in its order, so the context's csr word ends as the original's.
constexpr uint64_t kFpcMask = 0xFFFFFFFFC007FEFFull;  // r4 = lis -16377 | 65279
[[gnu::always_inline]] inline bool FpcEnter(PPCContext& ctx) {
  if (ctx.fpscr.loadFromHost() != 0) return false;
  ctx.fpscr.storeFromGuest(0);
  return true;
}
[[gnu::always_inline]] inline void FpcLeave(PPCContext& ctx) {
  (void)ctx.fpscr.loadFromHost();
  ctx.fpscr.storeFromGuest(0);
}
// sub_82486E80: round to nearest even by the 2^52 trick (the C runtime's nearbyint); f4 = 0.0 and f5 = 2^52 are written
// always, f6 = |x| when x != 0, f1 when x is rounded.
struct NearOut {
  double f1, f4, f5, f6;
  bool wrote_f6;
};
[[gnu::always_inline]] inline NearOut Nearbyint(double f1) {
  NearOut o;
  o.f4 = 0.0;
  o.f5 = D(0x4330000000000000ull);
  o.f6 = 0.0;
  o.wrote_f6 = false;
  o.f1 = f1;
  if (f1 == o.f4) return o;
  o.f6 = Abs(f1);
  o.wrote_f6 = true;
  if (!(o.f6 < o.f5)) return o;
  if (!(f1 < o.f4)) {
    o.f4 = f1 + o.f5;
    o.f1 = o.f4 - o.f5;
  } else {
    o.f4 = f1 - o.f5;
    o.f1 = o.f4 + o.f5;
  }
  return o;
}
}  // namespace clos2_pgr3m
}  // namespace banjo::hand
#define PGR3M_ST64(a, v) do { if (!s.Note((a), 8)) [[unlikely]] return true; ::banjo::hand::clos2_pgr3m::W64(base, (a), (v)); } while (0)
#define PGR3M_ST32(a, v) do { if (!s.Note((a), 4)) [[unlikely]] return true; ::banjo::hand::clos2_pgr3m::W32(base, (a), (v)); } while (0)
#define PGR3M_ST16(a, v) do { if (!s.Note((a), 2)) [[unlikely]] return true; ::banjo::hand::clos2_pgr3m::W16(base, (a), (v)); } while (0)
namespace banjo::hand {
namespace n_8295B480 {  // pow's integer classifier
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(1u)) [[unlikely]] return false;
  using namespace clos2_pgr3m;
  if (!PGR3M_ON(kFpclass)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 + 16u;
  if (!Straight(slot, 8)) [[unlikely]] return false;
  const uint64_t xb = B(x);
  uint64_t r3;
  bool wrote_f13 = false;
  double f13 = 0.0;
  if ((uint32_t(xb >> 48) & 0x7FF0u) == 0 && ((uint32_t(xb >> 32) & 0xFFFFFu) != 0 || uint32_t(xb) != 0)) {
    r3 = 0;  // a nonzero denormal
  } else {
    ctx.fpscr.disableFlushMode();
    double f0 = double(::rex::ppc::fctid(x));
    if (!(f0 == x)) {
      r3 = 0;
    } else {
      f0 = x * D(kHalf);
      f13 = double(::rex::ppc::fctid(f0));
      wrote_f13 = true;
      r3 = (f13 == f0) ? 2 : 1;
    }
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, xb);
  if (wrote_f13) ctx.f13.f64 = f13;
  ctx.r3.u64 = r3;
  return true;
}
}  // namespace n_8295B480
namespace clos2_pgr3m {
// The polynomial block shared by both (0x8247A0E8.. / 0x8247A214..): f13 = the reduced argument, r10 the quadrant index;
// returns f0 = f13 + f13 * f0 * P / Q (negated when r10 > 1, signed 32-bit) and the registers f10-f12 as the original leaves them.
struct AtanOut {
  double f0, f10, f11, f12;
};
[[gnu::always_inline]] inline AtanOut AtanTail(double f13, uint64_t r10) {
  AtanOut o;
  double f0 = K(f13 * f13);
  double f11 = Td(kAtanTbl, 112);
  double f12 = Td(kAtanTbl, 80);
  const bool gt = int32_t(uint32_t(r10)) > 1;
  double f10 = f11 + f0;
  f11 = Td(kAtanTbl, 72);
  f11 = std::fma(f12, f0, f11);
  f12 = Td(kAtanTbl, 104);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAtanTbl, 64);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAtanTbl, 96);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAtanTbl, 56);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAtanTbl, 88);
  f12 = std::fma(f10, f0, f12);
  f0 = f11 * f0;
  f0 = f0 * f13;
  f0 = f0 / f12;
  f0 = f0 + f13;
  if (gt) f0 = Neg(f0);
  o.f0 = f0;
  o.f10 = f10;
  o.f11 = f11;
  o.f12 = f12;
  return o;
}
}  // namespace clos2_pgr3m
}  // namespace banjo::hand

// ---- natives/pgr4/sdk/pgr4_sdk_d3d_natives.h
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>
#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse4.1.h>
#include "cpu/banjo_hot_common.h"
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1A00)
#define PGR4_D3D_ON_826E1A00 0
#else
#define PGR4_D3D_ON_826E1A00 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1970)
#define PGR4_D3D_ON_826E1970 0
#else
#define PGR4_D3D_ON_826E1970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1E18)
#define PGR4_D3D_ON_826E1E18 0
#else
#define PGR4_D3D_ON_826E1E18 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E38D0)
#define PGR4_D3D_ON_826E38D0 0
#else
#define PGR4_D3D_ON_826E38D0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E39D0)
#define PGR4_D3D_ON_826E39D0 0
#else
#define PGR4_D3D_ON_826E39D0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1AA0)
#define PGR4_D3D_ON_826E1AA0 0
#else
#define PGR4_D3D_ON_826E1AA0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1B60)
#define PGR4_D3D_ON_826E1B60 0
#else
#define PGR4_D3D_ON_826E1B60 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1CC8)
#define PGR4_D3D_ON_826E1CC8 0
#else
#define PGR4_D3D_ON_826E1CC8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E3970)
#define PGR4_D3D_ON_826E3970 0
#else
#define PGR4_D3D_ON_826E3970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E2590)
#define PGR4_D3D_ON_826E2590 0
#else
#define PGR4_D3D_ON_826E2590 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E26A8)
#define PGR4_D3D_ON_826E26A8 0
#else
#define PGR4_D3D_ON_826E26A8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E2140)
#define PGR4_D3D_ON_826E2140 0
#else
#define PGR4_D3D_ON_826E2140 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E17F0)
#define PGR4_D3D_ON_826E17F0 0
#else
#define PGR4_D3D_ON_826E17F0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1910)
#define PGR4_D3D_ON_826E1910 0
#else
#define PGR4_D3D_ON_826E1910 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1850)
#define PGR4_D3D_ON_826E1850 0
#else
#define PGR4_D3D_ON_826E1850 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E18B0)
#define PGR4_D3D_ON_826E18B0 0
#else
#define PGR4_D3D_ON_826E18B0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4970)
#define PGR4_D3D_ON_826A4970 0
#else
#define PGR4_D3D_ON_826A4970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4A70)
#define PGR4_D3D_ON_826A4A70 0
#else
#define PGR4_D3D_ON_826A4A70 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2310)
#define PGR4_D3D_ON_826B2310 0
#else
#define PGR4_D3D_ON_826B2310 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2634)
#define PGR4_D3D_ON_826B2634 0
#else
#define PGR4_D3D_ON_826B2634 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2B00)
#define PGR4_D3D_ON_826B2B00 0
#else
#define PGR4_D3D_ON_826B2B00 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2E90)
#define PGR4_D3D_ON_826B2E90 0
#else
#define PGR4_D3D_ON_826B2E90 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4430)
#define PGR4_D3D_ON_826A4430 0
#else
#define PGR4_D3D_ON_826A4430 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826DFD48)
#define PGR4_D3D_ON_826DFD48 0
#else
#define PGR4_D3D_ON_826DFD48 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826EF1D8)
#define PGR4_D3D_ON_826EF1D8 0
#else
#define PGR4_D3D_ON_826EF1D8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B33B0)
#define PGR4_D3D_ON_826B33B0 0
#else
#define PGR4_D3D_ON_826B33B0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2048)
#define PGR4_D3D_ON_826B2048 0
#else
#define PGR4_D3D_ON_826B2048 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826BECD8)
#define PGR4_D3D_ON_826BECD8 0
#else
#define PGR4_D3D_ON_826BECD8 1
#endif
#if defined(__aarch64__)
#define PGR4_D3D_FENCE(x) __asm__ volatile("" : "+w"(x))
#else
#define PGR4_D3D_FENCE(x) __asm__ volatile("" : "+x"(x))
#endif
namespace banjo::hand {
namespace clos2_pgr4_sdk_d3d {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using V = simde__m128;

[[gnu::always_inline]] inline u32 Ld32(u8* base, u32 a) {
  u32 v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline u32 Ld16(u8* base, u32 a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline u32 Ld8(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
// The stores (the caller has called s.Note): St* without the store card (stack), Sc* with it.
[[gnu::always_inline]] inline void St32(u8* base, u32 a, u32 v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
// The store card of one store: the page of its FIRST byte only (the original's REX_CARD(ea): a store running into the next page marks only the first).
[[gnu::always_inline]] inline void Card1(u8* base, u32 a) { ::banjo::hot::Card(base, a, 1); }
[[gnu::always_inline]] inline void Sc32(u8* base, u32 a, u32 v) {
  St32(base, a, v);
  Card1(base, a);
}
[[gnu::always_inline]] inline void St16(u8* base, u32 a, u32 v) {
  const uint16_t w = __builtin_bswap16(uint16_t(v));
  std::memcpy(::banjo::hot::Raw(base, a), &w, 2);
}
[[gnu::always_inline]] inline void St8(u8* base, u32 a, u32 v) { *::banjo::hot::Raw(base, a) = u8(v); }

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// [a, a + an) and [b, b + bn) share a byte (both Straight).
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }

// The vectors: a PPC vector register in the host's lane order (PPC word i = host lane 3 - i, as the generated code's
// REX_BSWAP128 loads put it). Words below are in PPC order (word 0 = the first in memory).
[[gnu::always_inline]] inline V Vw(u32 w0, u32 w1, u32 w2, u32 w3) {
  return simde_mm_castsi128_ps(simde_mm_set_epi32(int(w0), int(w1), int(w2), int(w3)));
}
[[gnu::always_inline]] inline V Vk(u32 w) { return simde_mm_castsi128_ps(simde_mm_set1_epi32(int(w))); }
template <int I>
[[gnu::always_inline]] inline u32 Wd(V v) {  // PPC word I
  return u32(simde_mm_cvtsi128_si32(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55)));
}
// 16 bytes at a as a vector (what lvx + lvsl + vperm give for any byte alignment).
[[gnu::always_inline]] inline V LdV(u8* base, u32 a) { return Vw(Ld32(base, a), Ld32(base, a + 4), Ld32(base, a + 8), Ld32(base, a + 12)); }
// A NaN among float words: declined by the arithmetic natives (which of two NaN payloads a multiply returns follows the host
// instruction's operand order, which a compiler may swap).
[[gnu::always_inline]] inline bool IsNan(u32 w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }
// The words a stvewx run stores: word i of the (already rotated) result to (a + 4 i) & ~3. Note, store, card.
template <class S>
[[gnu::always_inline]] inline bool PutWords(u8* base, S& s, u32 a, const u32* w, int n) {
  const u32 e = a & ~3u;
  if (!s.Note(e, 4u * n)) [[unlikely]] return false;
  for (int i = 0; i < n; i++) St32(base, e + 4u * i, w[i]);
  ::banjo::hot::Card(base, e, 4u * n);
  return true;
}
// stfs of a double register: the original's own conversion.
[[gnu::always_inline]] inline u32 Stfs(double d) { return std::bit_cast<u32>(float(d)); }

}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
// The normalisers' core. v11 = the vector, DP = the dot-product mask the original uses (0xEF: three lanes, 0xFF: all). Zero if
// eps >= length squared in every lane, else v11 * (rsqrt estimate refined by one Newton step), the original's operation order.
template <int DP>
[[gnu::always_inline]] inline V Normalise(PPCContext& ctx, u32 epsBits, V v11) {
  ctx.fpscr.enableFlushMode();
  PGR4_D3D_FENCE(v11);
  V v12 = simde_mm_dp_ps(v11, v11, DP);
  const V eps = Vk(epsBits);
  PGR4_D3D_FENCE(v12);
  if (simde_mm_movemask_ps(simde_mm_cmpge_ps(eps, v12)) == 0xF) return simde_mm_setzero_ps();
  V v13 = REX_VCFSX_N(simde_mm_set1_epi32(1), 1);
  V v0 = REX_VRSQRTEFP(v12);
  const V v10 = simde_mm_mul_ps(v0, v0);
  v12 = simde_mm_mul_ps(v12, v13);
  v13 = REX_VNMSUBFP(v12, v10, v13);
  v0 = REX_VMADDFP(v0, v13, v0);
  return simde_mm_mul_ps(v11, v0);
}
[[gnu::always_inline]] inline u32 Eps(u8* base) { return rex::ppc::QuietSingleBits(REX_RO_CFG_U32(0x820010AC, 0x800000u, Ld32(base, 0x820010ACu))); }
}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
[[gnu::always_inline]] inline bool AnyNan16(u8* base, u32 m, u32* w) {
  u32 acc = 0;
  for (int i = 0; i < 16; i++) { w[i] = Ld32(base, m + 4u * i); acc |= u32(IsNan(w[i])); }
  return acc != 0;
}
[[gnu::always_inline]] inline V Row(const u32* w, int i) { return Vw(w[4 * i], w[4 * i + 1], w[4 * i + 2], w[4 * i + 3]); }
}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
// The byte span an element loop touches: n elements of sz bytes from a with a signed stride (mod 2^32 as the original's 64-bit
// adds used through .u32). false: wraps, or not one stretch of memory, or overlaps [r1 - 32, r1 + 16).
[[gnu::always_inline]] inline bool LoopSpan(u32 a, u32 stride, u32 n, u32 sz, u32 r1, u32* lo = nullptr, u64* len = nullptr) {
  const int64_t last = int64_t(a) + int64_t(n - 1u) * int64_t(int32_t(stride));
  if (last < 0 || last > int64_t(0xFFFFFFFFll - sz)) return false;
  const u32 l = u32(last < int64_t(a) ? last : int64_t(a));
  const u64 h = uint64_t((last < int64_t(a) ? int64_t(a) : last)) + sz;
  if (!Straight(l, h - l)) return false;
  if (r1 >= 32u && Overlap(l, h - l, r1 - 32u, 48u)) return false;
  if (lo) *lo = l;
  if (len) *len = h - l;
  return true;
}
[[gnu::always_inline]] inline u32 HalfToFloatBits(u32 h) {
  return (h & 0x7C00u) == 0 ? ((h & 0x8000u) << 16) : (((h & 0x8000u) << 16) | (((h & 0x7C00u) + 0x1C000u) << 13) | ((h & 0x03FFu) << 13));
}
// The float (its bits after the original's lfs / stfs round trip, which makes a signalling NaN quiet) as a half.
[[gnu::always_inline]] inline u32 FloatBitsToHalf(u32 w) {
  const u32 q = rex::ppc::QuietSingleBits(w);
  const float a = std::bit_cast<float>(q & 0x7FFFFFFFu);
  const u32 e = (a != a || a > 65504.0f) ? 0xFFu : ((q & 0x7F800000u) >> 23);
  const u32 m = e != 0xFFu ? ((q & 0x7FE000u) >> 13) : 0u;
  u32 h = e != 0xFFu ? (e > 0x70u ? (((e - 0x70u) << 10) + m) : (0x71u - e > 31u ? 0u : ((0x400u + m) >> (0x71u - e)))) : 0x7FFFu;
  h = (h | ((q & 0x80000000u) >> 16)) & 0xFFFFu;
  return h;
}
}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
// A dcbzl: the line holding ea, zeroed, its page's store card marked (REX_DCBZ128 is the original's own macro).
template <class S>
[[gnu::always_inline]] inline bool Dcbz(u8* base, S& s, u32 ea) {
  ea &= ~127u;
  if (!s.Note(ea, 128)) [[unlikely]] return false;
  REX_DCBZ128(ea);
  ::banjo::hot::Card(base, ea, 128);
  return true;
}
}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
// The chunk copiers' common part: a plain copy of n bytes (n a multiple of 128) to a 16-byte aligned (ZL: 128-byte aligned, the
// variants that dcbzl the destination ahead of their stores, every zeroed line being overwritten before the end) destination from
// src (SRC16: the aligned-down quadwords, as lvx reads them; otherwise the bytes at src), no overlap.
template <bool ZL, bool SRC16, class S>
[[gnu::always_inline]] inline bool ChunkCopy(PPCContext& ctx, u8* base, S& s) {
  using namespace clos2_pgr4_sdk_d3d;
  const u32 dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  if (n == 0 || (n & 127u) || n > (1u << 24) || (dst & (ZL ? 127u : 15u))) [[unlikely]] return false;
  const u32 s0 = SRC16 ? (src & ~15u) : src;
  if (!Straight(dst, n) || !Straight(s0, u64(n) + 16u) || Overlap(dst, n, s0, u64(n) + 16u)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, s0), n);
  ::banjo::hot::Card(base, dst, n);
  return true;
}
}  // namespace clos2_pgr4_sdk_d3d
namespace clos2_pgr4_sdk_d3d {
// clos2-nx: the block copies' save slots (r1 - 48: v65, v64, r30, r31; VEC false: r30, r31 alone), for the guard's comparison only.
template <bool VEC, class S>
[[gnu::always_inline]] inline void ChunkFrame(PPCContext& ctx, u8* base, S& s) {
  if constexpr (kGuarded || !std::is_same_v<S, ::banjo::hot::Fast>) {
    const u32 n = VEC ? 48u : 16u, at = ctx.r1.u32 - n;
    if (!Straight(at, n) || !s.Note(at, n)) [[unlikely]] return;
    u8* d = ::banjo::hot::Raw(base, at);
    if constexpr (VEC) {
      for (int i = 0; i < 16; i++) {
        d[i] = ctx.v65.u8[15 - i];
        d[16 + i] = ctx.v64.u8[15 - i];
      }
    }
    const u64 r30 = __builtin_bswap64(ctx.r30.u64), r31 = __builtin_bswap64(ctx.r31.u64);
    std::memcpy(d + n - 16u, &r30, 8);
    std::memcpy(d + n - 8u, &r31, 8);
    ::banjo::hot::Card(base, at, n);
  }
}
}  // namespace clos2_pgr4_sdk_d3d
namespace n_826A49B0 {  // 128-byte chunk copy, aligned source
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR4_D3D_ON_826B2310) [[unlikely]] return false;
  return clos2_pgr4_sdk_d3d::ChunkCopy<false, true>(ctx, base, s);
}
}  // namespace n_826A49B0
namespace n_826A4CD4 {  // 128-byte chunk copy, any source
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR4_D3D_ON_826B2634) [[unlikely]] return false;
  if (!clos2_pgr4_sdk_d3d::ChunkCopy<false, false>(ctx, base, s)) [[unlikely]] return false;
  clos2_pgr4_sdk_d3d::ChunkFrame<true>(ctx, base, s);
  return true;
}
}  // namespace n_826A4CD4
namespace n_826A51A0 {  // 128-byte chunk copy, aligned source, dcbz of the destination
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR4_D3D_ON_826B2B00) [[unlikely]] return false;
  if (!clos2_pgr4_sdk_d3d::ChunkCopy<true, true>(ctx, base, s)) [[unlikely]] return false;
  clos2_pgr4_sdk_d3d::ChunkFrame<false>(ctx, base, s);
  return true;
}
}  // namespace n_826A51A0
namespace n_826A5530 {  // 128-byte chunk copy, any source, dcbz of the destination
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR4_D3D_ON_826B2E90) [[unlikely]] return false;
  if (!clos2_pgr4_sdk_d3d::ChunkCopy<true, false>(ctx, base, s)) [[unlikely]] return false;
  clos2_pgr4_sdk_d3d::ChunkFrame<true>(ctx, base, s);
  return true;
}
}  // namespace n_826A5530
namespace clos2_pgr4_sdk_d3d {
// The thread's last-error store: the word at 336(r13) zero -> *(*(r13 + 256) + 352) = r3 (the original stores with its card).
template <class S>
[[gnu::always_inline]] inline bool SetLastError(PPCContext& ctx, u8* base, S& s) {
  const u32 r13 = ctx.r13.u32;
  if (!Straight(r13 + 256u, 4) || !Straight(r13 + 336u, 4) || r13 > 0xFFFFFE00u) [[unlikely]] return false;
  if (Ld32(base, r13 + 336u) != 0) return true;
  const u32 t = Ld32(base, r13 + 256u) + 352u;
  if (!Straight(t, 4)) [[unlikely]] return false;
  if (!s.Note(t, 4)) [[unlikely]] return true;
  Sc32(base, t, ctx.r3.u32);
  return true;
}
}  // namespace clos2_pgr4_sdk_d3d
namespace n_826A41E0 {  // SetLastError
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR4_D3D_ON_826B33B0) [[unlikely]] return false;
  return clos2_pgr4_sdk_d3d::SetLastError(ctx, base, s);
}
}  // namespace n_826A41E0
}  // namespace banjo::hand

// ---- natives/pgr3/sdk/pgr3_sdk_d3d_natives.h
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823C7E70)
#define PGR3_D3D_ON_823C7E70 0
#else
#define PGR3_D3D_ON_823C7E70 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823C7F30)
#define PGR3_D3D_ON_823C7F30 0
#else
#define PGR3_D3D_ON_823C7F30 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1870)
#define PGR3_D3D_ON_823E1870 0
#else
#define PGR3_D3D_ON_823E1870 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1920)
#define PGR3_D3D_ON_823E1920 0
#else
#define PGR3_D3D_ON_823E1920 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1FB0)
#define PGR3_D3D_ON_823E1FB0 0
#else
#define PGR3_D3D_ON_823E1FB0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2048)
#define PGR3_D3D_ON_823E2048 0
#else
#define PGR3_D3D_ON_823E2048 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E20E8)
#define PGR3_D3D_ON_823E20E8 0
#else
#define PGR3_D3D_ON_823E20E8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E22C8)
#define PGR3_D3D_ON_823E22C8 0
#else
#define PGR3_D3D_ON_823E22C8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2418)
#define PGR3_D3D_ON_823E2418 0
#else
#define PGR3_D3D_ON_823E2418 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E27B8)
#define PGR3_D3D_ON_823E27B8 0
#else
#define PGR3_D3D_ON_823E27B8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2910)
#define PGR3_D3D_ON_823E2910 0
#else
#define PGR3_D3D_ON_823E2910 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E38A0)
#define PGR3_D3D_ON_823E38A0 0
#else
#define PGR3_D3D_ON_823E38A0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3A00)
#define PGR3_D3D_ON_823E3A00 0
#else
#define PGR3_D3D_ON_823E3A00 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3AB8)
#define PGR3_D3D_ON_823E3AB8 0
#else
#define PGR3_D3D_ON_823E3AB8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3B30)
#define PGR3_D3D_ON_823E3B30 0
#else
#define PGR3_D3D_ON_823E3B30 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3C10)
#define PGR3_D3D_ON_823E3C10 0
#else
#define PGR3_D3D_ON_823E3C10 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E69A0)
#define PGR3_D3D_ON_823E69A0 0
#else
#define PGR3_D3D_ON_823E69A0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E6A38)
#define PGR3_D3D_ON_823E6A38 0
#else
#define PGR3_D3D_ON_823E6A38 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E8AA8)
#define PGR3_D3D_ON_823E8AA8 0
#else
#define PGR3_D3D_ON_823E8AA8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E9A68)
#define PGR3_D3D_ON_823E9A68 0
#else
#define PGR3_D3D_ON_823E9A68 1
#endif
namespace banjo::hand {
namespace clos2_pgr3d {

// [a, a + n) is one stretch of host memory (no 4 GB wrap, does not cross the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte (32-bit address space, no wrap: the caller has checked Straight)?
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) {
  return uint64_t(a) < uint64_t(b) + bn && uint64_t(b) < uint64_t(a) + an;
}
[[gnu::always_inline]] inline uint32_t Ld32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint32_t Ld16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t Ld8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// The stores. St*: no store card (the stack); Sc*: with the card (the originals' REX_STORE_*_C). The caller has called s.Note.
[[gnu::always_inline]] inline void St32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void Sc32(uint8_t* base, uint32_t a, uint32_t v) {
  St32(base, a, v);
  ::banjo::hot::Card(base, a, 4);
}
[[gnu::always_inline]] inline void St16(uint8_t* base, uint32_t a, uint32_t v) {
  const uint16_t w = __builtin_bswap16(uint16_t(v));
  std::memcpy(::banjo::hot::Raw(base, a), &w, 2);
}
[[gnu::always_inline]] inline void Sc16(uint8_t* base, uint32_t a, uint32_t v) {
  St16(base, a, v);
  ::banjo::hot::Card(base, a, 2);
}
[[gnu::always_inline]] inline void St8(uint8_t* base, uint32_t a, uint32_t v) { *::banjo::hot::Raw(base, a) = uint8_t(v); }
[[gnu::always_inline]] inline void Sc8(uint8_t* base, uint32_t a, uint32_t v) {
  St8(base, a, v);
  ::banjo::hot::Card(base, a, 1);
}

// ---- vector helpers: a PPC vector register in the host's lane order (PPC word i = host lane 3 - i, as the generated code's
// REX_BSWAP128 loads put it). Word order below is PPC order: w0 is the first word in memory.
using V = simde__m128;
[[gnu::always_inline]] inline V Vw(uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3) {
  return simde_mm_castsi128_ps(simde_mm_set_epi32(int(w0), int(w1), int(w2), int(w3)));
}
[[gnu::always_inline]] inline V Vf(uint32_t w) { return simde_mm_castsi128_ps(simde_mm_set1_epi32(int(w))); }
template <int I>
[[gnu::always_inline]] inline V Splat(V v) {  // vspltw
  return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55));
}
template <int I>
[[gnu::always_inline]] inline uint32_t Wd(V v) {  // PPC word I
  return uint32_t(simde_mm_cvtsi128_si32(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55)));
}
// 16 bytes at addr as a vector (what lvx + lvsl + vperm give; any byte alignment).
[[gnu::always_inline]] inline V LdV(uint8_t* base, uint32_t a) {
  return Vw(Ld32(base, a), Ld32(base, a + 4), Ld32(base, a + 8), Ld32(base, a + 12));
}
[[gnu::always_inline]] inline V Zero() { return simde_mm_setzero_ps(); }
// A NaN among float words: declined by the FP natives (which payload a two-NaN operation returns depends on the host instruction's
// operand order, which the compiler may commute: the native and the original need not agree).
[[gnu::always_inline]] inline bool IsNan(uint32_t w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }
// The aligned 16-byte blocks that unaligned loads of [a, a + last] touch (lvx at a, a + 16, ... a + last): [lo, lo + n). false: wraps
// the 4-GB space or is not one host stretch.
[[gnu::always_inline]] inline bool BlockRange(uint32_t a, uint32_t last, uint32_t& lo, uint32_t& n) {
  if (uint64_t(a) + last > 0xFFFFFFFFull) return false;
  lo = a & ~15u;
  n = ((a + last) | 15u) - lo + 1u;
  return Straight(lo, n);
}
// Stack words of the D3DX-style leaves: the caller's frame slot 20(r1) and the red zone [sp - 16, sp) (a vector spilled and
// reloaded through it): all of [sp - 16, sp + 24) is declined to alias anything else.
struct Stk {
  uint32_t sp, slot, rz;
  bool Ok() const { return !(sp & 15u) && sp >= 16u && sp <= 0xFFFFFFE0u && Straight(rz, 40); }
  bool Clear(uint32_t a, uint32_t n) const { return !Overlap(rz, 40, a, n); }
};
[[gnu::always_inline]] inline Stk MakeStk(uint32_t sp) { return Stk{sp, sp + 20u, sp - 16u}; }


}  // namespace clos2_pgr3d
namespace clos2_pgr3d {
template <class S>
[[gnu::always_inline]] inline bool StoreFrame(uint8_t* base, S& s, const Stk& k, uint32_t out) {
  if (!s.Note(k.slot, 4)) return false;
  St32(base, k.slot, out);
  return true;
}
}  // namespace clos2_pgr3d
namespace clos2_pgr3d {
// The normalisers' shared core. v11 = the vector, mask = 0xEF (three components) or 0xFF (four): length squared by the dot product; if
// FLT_MIN (the word at 0x820010B4, 0x00800000) is >= it in every lane the result is zero, else v11 * (reciprocal-root estimate refined by
// one Newton step, the original's operation order). Writes the red zone as the original does (four stfs of the epsilon, then the
// vector when the root path ran) and returns the result vector (zero, or v11 times the refined root).
template <int MASK, class S>
[[gnu::always_inline]] inline bool NormScale(PPCContext& ctx, uint8_t* base, S& s, const Stk& k, V v11, V& res, bool& stopped) {
  ctx.fpscr.enableFlushMode();
  V v12 = simde_mm_dp_ps(v11, v11, MASK);
  const V v10 = Vf(0x00800000u);
  uint32_t rz[4] = {0x00800000u, 0x00800000u, 0x00800000u, 0x00800000u};
  if (simde_mm_movemask_ps(simde_mm_cmpge_ps(v10, v12)) == 0xF) {
    res = Zero();
  } else {
    V v13 = simde_mm_castsi128_ps(simde_mm_set1_epi32(1));
    V v0 = REX_VRSQRTEFP(v12);
    v13 = REX_VCFSX_N(simde_mm_castps_si128(v13), 1);
    const V t10 = simde_mm_mul_ps(v0, v0);
    const V t12 = simde_mm_mul_ps(v12, v13);
    v13 = REX_VNMSUBFP(t12, t10, v13);
    v0 = REX_VMADDFP(v0, v13, v0);
    rz[0] = Wd<0>(v0); rz[1] = Wd<1>(v0); rz[2] = Wd<2>(v0); rz[3] = Wd<3>(v0);
    res = simde_mm_mul_ps(v11, v0);
  }
  if (!s.Note(k.rz, 16)) { stopped = true; return false; }
  for (int i = 0; i < 4; i++) St32(base, k.rz + 4u * i, rz[i]);
  return true;
}
}  // namespace clos2_pgr3d
namespace clos2_pgr3d {
// Checks shared by the transform / multiply leaves: out (r3, 4-aligned, `outBytes`), the input blocks, the frame words.
[[gnu::always_inline]] inline bool Prep(const Stk& k, uint32_t out, uint32_t outBytes, uint32_t in1, uint32_t last1, uint32_t in2, uint32_t last2) {
  uint32_t lo, n;
  if ((out & 3u) || !k.Ok() || !Straight(out, outBytes)) return false;
  if (!k.Clear(out, outBytes)) return false;
  if (!BlockRange(in1, last1, lo, n) || !k.Clear(lo, n)) return false;
  if (last2 && (!BlockRange(in2, last2, lo, n) || !k.Clear(lo, n))) return false;
  return true;
}
[[gnu::always_inline]] inline bool Prep1(const Stk& k, uint32_t out, uint32_t outBytes, uint32_t in1, uint32_t last1) {
  return Prep(k, out, outBytes, in1, last1, 0, 0);
}
// All the 16 words of a matrix at a, in PPC order (row i = words 4 i .. 4 i + 3).
[[gnu::always_inline]] inline void LdM(uint8_t* base, uint32_t a, uint32_t w[16]) {
  for (int i = 0; i < 16; i++) w[i] = Ld32(base, a + 4u * i);
}
[[gnu::always_inline]] inline V RowV(const uint32_t w[16], int i) { return Vw(w[4 * i], w[4 * i + 1], w[4 * i + 2], w[4 * i + 3]); }
[[gnu::always_inline]] inline V ColV(const uint32_t w[16], int j) { return Vw(w[j], w[4 + j], w[8 + j], w[12 + j]); }
[[gnu::always_inline]] inline bool AnyNan(const uint32_t* w, int n) {
  for (int i = 0; i < n; i++)
    if (IsNan(w[i])) return true;
  return false;
}
}  // namespace clos2_pgr3d
namespace clos2_pgr3d {
template <class S>
[[gnu::always_inline]] inline bool ChunkCopy(PPCContext& ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  const uint32_t chunks = n >> 7, bytes = chunks << 7;
  if (chunks) {
    if ((dst & 15u) || !Straight(dst, bytes) || !Straight(src, bytes) || Overlap(dst, bytes, src, bytes)) return false;
    if (!s.Note(dst, bytes)) return true;
    ::banjo::hot::Card(base, dst, bytes);
    std::memmove(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), bytes);
    ctx.r3.u64 += bytes;
    ctx.r4.u64 += bytes;
    ctx.r5.u64 -= bytes;
  }
  ctx.r6.u64 = 16; ctx.r7.u64 = 32; ctx.r8.u64 = 48; ctx.r9.u64 = 63; ctx.r10.u64 = 1024;
  return true;
}
}  // namespace clos2_pgr3d
namespace n_826A5A50 {  // 128-byte chunk copy, unaligned source
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR3_D3D_ON_823C7E70) [[unlikely]] return false;
  return clos2_pgr3d::ChunkCopy(ctx, base, s);
}
}  // namespace n_826A5A50
namespace n_8297CFB8 {  // descriptor byte swap
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(5u)) [[unlikely]] return false;
  if (!PGR3_D3D_ON_823E9A68) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, i = ctx.r4.u32;
  if (!clos2_pgr3d::Straight(o, 32) || !clos2_pgr3d::Straight(i, 32)) [[unlikely]] return false;
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 0));
    if (!s.Note(o + 0, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 0, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 4));
    if (!s.Note(o + 4, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 4, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 8));
    if (!s.Note(o + 8, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 8, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 12));
    if (!s.Note(o + 12, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 12, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 16));
    if (!s.Note(o + 16, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 16, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 20));
    if (!s.Note(o + 20, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 20, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 24));
    if (!s.Note(o + 24, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 24, v); }
  { const uint32_t v = __builtin_bswap32(clos2_pgr3d::Ld32(base, i + 28));
    if (!s.Note(o + 28, 4)) [[unlikely]] return true;
    clos2_pgr3d::Sc32(base, o + 28, v); }
  return true;
}
}  // namespace n_8297CFB8
}  // namespace banjo::hand

// ---- natives/blur/blur_hand_natives_jq012.h
namespace banjo::hand {
namespace clos2_blur_jq012 {

// Big-endian guest words through a host pointer (any alignment).
[[gnu::always_inline]] inline uint32_t Ld32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint64_t Ld64(const uint8_t* p) {
  uint64_t v;
  std::memcpy(&v, p, 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline void St32(uint8_t* p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline void St64(uint8_t* p, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(p, &v, 8);
}
[[gnu::always_inline]] inline double D64(uint64_t b) {
  double d;
  std::memcpy(&d, &b, 8);
  return d;
}
[[gnu::always_inline]] inline uint64_t U64(double d) {
  uint64_t b;
  std::memcpy(&b, &d, 8);
  return b;
}
[[gnu::always_inline]] inline float F32(uint32_t b) {
  float f;
  std::memcpy(&f, &b, 4);
  return f;
}
[[gnu::always_inline]] inline uint32_t U32(float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return b;
}

// The host's flush-mode switch is an `msr fpcr` without memory operand: the compiler may move arithmetic held in
// registers across it. Fence orders the loads after it; Pin ties a register value to the place where it stands.
// (The same two as Katamari's natives: the base-update branch of banjo_hand_natives.h.)
[[gnu::always_inline]] inline void Fence() { __asm__ __volatile__("" ::: "memory"); }
template <class T>
[[gnu::always_inline]] inline void Pin(T& x) {
#if defined(__aarch64__)
  __asm__ __volatile__("" : "+w"(x));
#elif defined(__x86_64__) || defined(_M_X64)
  __asm__ __volatile__("" : "+x"(x));
#endif
}

// The byte ranges [a, a + an) and [b, b + bn) share a byte (neither wraps 4 GB: the caller has checked Straight).
[[gnu::always_inline]] inline bool Hit(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) {
  return uint32_t(a - b) < bn || uint32_t(b - a) < an;
}

// lvx128: the aligned 16 bytes at ea (rounded down), byte-reversed per word as the generated code does.
[[gnu::always_inline]] inline simde__m128i LdV(uint8_t* base, uint32_t ea) {
  return REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu)));
}
// lvlx128 (the generated statement): the bytes from ea to the end of its 16-byte block, left-justified, rest zero.
[[gnu::always_inline]] inline simde__m128i LvlxV(uint8_t* base, uint32_t ea) {
  return REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu)), &VectorMaskL[(ea & 0xFu) * 16]);
}

// ---------------------------------------------------------------------------------------------------------------------
// The game's sine, sub_82954478 (see the block of n_82954478 below): the constants and the arithmetic.
// ---------------------------------------------------------------------------------------------------------------------
struct SinK {
  double c8, c16, c40, c48, c56, c64, c72, c80, c88, c96, c104, c112;  // doubles at 0x82C40200 + offset
  double flo, fhi;                                                     // the floats at +32 and +28, widened
  double one;                                                          // 0x82005090
  double big;                                                          // 0x82C40908
};
[[gnu::always_inline]] inline SinK LoadSinK(uint8_t* base) {
  const uint8_t* t = ::banjo::hot::Raw(base, 0x82CCD520u);
  SinK k;
  k.c8 = D64(Ld64(t + 8));
  k.c16 = D64(Ld64(t + 16));
  k.c40 = D64(Ld64(t + 40));
  k.c48 = D64(Ld64(t + 48));
  k.c56 = D64(Ld64(t + 56));
  k.c64 = D64(Ld64(t + 64));
  k.c72 = D64(Ld64(t + 72));
  k.c80 = D64(Ld64(t + 80));
  k.c88 = D64(Ld64(t + 88));
  k.c96 = D64(Ld64(t + 96));
  k.c104 = D64(Ld64(t + 104));
  k.c112 = D64(Ld64(t + 112));
  k.flo = double(F32(Ld32(t + 32)));
  k.fhi = double(F32(Ld32(t + 28)));
  k.one = D64(Ld64(::banjo::hot::Raw(base, 0x8200DF80u)));
  k.big = D64(Ld64(::banjo::hot::Raw(base, 0x82CCDC50u)));
  return k;
}

// The sine's arithmetic, operation for operation as the generated code has it (double precision, the fused
// multiply-adds only where the original has fmadd / fnmsub). abs_bits / trunc_bits are the two doublewords the
// original leaves on the stack at r1 - 24 and r1 - 32. Exact in either flush mode as long as no operation sees or
// makes a denormal double: the caller guarantees |x| is zero, a normal double, or a widened single (>= 2^-149).
[[gnu::always_inline]] inline double SinEval(const SinK& k, double x, uint64_t& abs_bits, uint64_t& trunc_bits) {
  abs_bits = U64(x) & 0x7FFFFFFFFFFFFFFFull;
  const double f0 = D64(abs_bits);
  const double scaled = k.c8 * f0;
  const int64_t rounded = ::rex::ppc::fctid(scaled);
  const double f12 = ::rex::ppc::GeZeroAnyMode(x) ? k.fhi : k.flo;
  const double n = double(rounded);
  const double r1 = -std::fma(k.c40, n, -f0);
  const int64_t z = ::rex::ppc::fctidz(n);
  trunc_bits = uint64_t(z);
  const bool odd = (z & 1) != 0;                            // clrldi r8,r9,63; cmpdi cr6,r8,0
  const double f9 = -std::fma(k.c48, n, -r1);
  const double sq = f9 * f9;
  double p = std::fma(k.c112, sq, k.c104);
  p = std::fma(p, sq, k.c96);
  p = std::fma(p, sq, k.c88);
  p = std::fma(p, sq, k.c80);
  p = std::fma(p, sq, k.c72);
  p = std::fma(p, sq, k.c64);
  p = std::fma(p, sq, k.c56);
  p = std::fma(p, sq, k.one);
  double v = p * f9;
  if (odd) v = -v;
  v = v * f12;
  if (abs_bits == 0) return x;
  const double diff = f0 - k.c16;
  return ::rex::ppc::GeZeroAnyMode(diff) ? k.big : v;
}

}  // namespace clos2_blur_jq012
namespace n_829579A8 {  // sine
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) { if (!SdkOn(1u)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if (!detail::Straight(sp - 32u, 32) || uint32_t(sp - 0x82000000u) < 0x01000020u) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();  // the original's lfs f12 switch: the arithmetic below runs with the mode off
  clos2_blur_jq012::Fence();
  const clos2_blur_jq012::SinK k = clos2_blur_jq012::LoadSinK(base);
  uint64_t abs_bits, trunc_bits;
  double result = clos2_blur_jq012::SinEval(k, x, abs_bits, trunc_bits);
  clos2_blur_jq012::Pin(result);  // finished before any later flush-mode switch
#if defined(REX_NV_SAVES_ELIDE)
  constexpr uint32_t kBytes = 16;
#else
  constexpr uint32_t kBytes = 32;
#endif
  if (!s.Note(sp - 32u, kBytes)) [[unlikely]] return true;  // the guard's logged form's run is over
  ::banjo::hot::Card(base, sp - 32u, kBytes);
  uint8_t* d = ::banjo::hot::Raw(base, sp - 32u);
  clos2_blur_jq012::St64(d, trunc_bits);
  clos2_blur_jq012::St64(d + 8, abs_bits);
#if !defined(REX_NV_SAVES_ELIDE)
  clos2_blur_jq012::St64(d + 16, ctx.f30.u64);
  clos2_blur_jq012::St64(d + 24, ctx.f31.u64);
#endif
  ctx.f1.f64 = result;
  return true;
}
}  // namespace n_829579A8
}  // namespace banjo::hand

// ---- natives/blur/blur_hand_natives_batch2.h
namespace banjo::hand {
namespace clos2_blur_b2 {

[[gnu::always_inline]] inline uint32_t Ld32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint64_t Ld64(const uint8_t* p) {
  uint64_t v;
  std::memcpy(&v, p, 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline void St32(uint8_t* p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline void St64(uint8_t* p, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(p, &v, 8);
}
[[gnu::always_inline]] inline double D64(uint64_t b) {
  double d;
  std::memcpy(&d, &b, 8);
  return d;
}
[[gnu::always_inline]] inline uint64_t U64(double d) {
  uint64_t b;
  std::memcpy(&b, &d, 8);
  return b;
}
[[gnu::always_inline]] inline float F32(uint32_t b) {
  float f;
  std::memcpy(&f, &b, 4);
  return f;
}
[[gnu::always_inline]] inline uint32_t U32(float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return b;
}

// The flush-mode switch is an `msr fpcr` with no memory operand: Fence orders loads after it, Pin ties a register
// value to its place (as Katamari's natives and blur_hand_natives_jq012.h do).
[[gnu::always_inline]] inline void Fence() { __asm__ __volatile__("" ::: "memory"); }
template <class T>
[[gnu::always_inline]] inline void Pin(T& x) {
#if defined(__aarch64__)
  __asm__ __volatile__("" : "+w"(x));
#elif defined(__x86_64__) || defined(_M_X64)
  __asm__ __volatile__("" : "+x"(x));
#endif
}

// [a, a + an) and [b, b + bn) share a byte (neither wraps 4 GB: the caller has checked Straight).
[[gnu::always_inline]] inline bool Hit(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) {
  return uint32_t(a - b) < bn || uint32_t(b - a) < an;
}
// The aligned 16-byte block holding ea is one stretch of host memory.
[[gnu::always_inline]] inline bool Blk(uint32_t ea) { return ::banjo::hand::detail::Straight(ea & ~15u, 16); }

using V = simde__m128i;
using F = simde__m128;
[[gnu::always_inline]] inline F ToF(V v) { return simde_mm_castsi128_ps(v); }
[[gnu::always_inline]] inline V ToI(F v) { return simde_mm_castps_si128(v); }
[[gnu::always_inline]] inline V Splat0(V v) { return simde_mm_shuffle_epi32(v, 0xFF); }  // vspltw128 ...,0
// lvx128: the aligned 16 bytes at ea (rounded down), byte-reversed as the generated code does.
[[gnu::always_inline]] inline V LdV(uint8_t* base, uint32_t ea) {
  return REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu)));
}
[[gnu::always_inline]] inline void StV(uint8_t* base, uint32_t ea, V v) {
  simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu), REX_BSWAP128(v));
}
// lvlx128 (the generated statement).
[[gnu::always_inline]] inline V LvlxV(uint8_t* base, uint32_t ea) {
  return REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu)), &VectorMaskL[(ea & 0xFu) * 16]);
}
// The eight dcbz of the audio kernels: 32 zero bytes at (dst + 128 k) & ~31, k = 0..7.
[[gnu::always_inline]] inline uint32_t Zone(uint32_t dst, uint32_t k) { return (dst + 128u * k) & ~31u; }

}  // namespace clos2_blur_b2
namespace n_8295E0E0 {  // exp
struct Memo {
  uint64_t x, result, mem;
  bool valid;
};
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(1u)) [[unlikely]] return false;
  using namespace clos2_blur_b2;
  const uint32_t sp = ctx.r1.u32;
  if (!detail::Straight(sp - 16u, 8) || uint32_t(sp - 0x82000000u) < 0x01000010u) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  Memo* slot = nullptr;
  if constexpr (false) {  // blur-nx (2026-11-13, #43)
    thread_local Memo memo[64];
    const uint64_t xb = U64(x);
    slot = &memo[(xb ^ (xb >> 23) ^ (xb >> 41)) & 63u];
    if (slot->valid && slot->x == xb) {
      
      if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
      ::banjo::hot::Card(base, sp - 16u, 8);
      St64(::banjo::hot::Raw(base, sp - 16u), slot->mem);
      ctx.f1.u64 = slot->result;
      // blur-nx (2026-11-16, the 15 ms batch's PC guard run): the original sets the flush mode off on every call, so a
      // hit does too (it returned with the mode a vector caller had left on: fpscr.csr 0x9fc0 against 0x1f80).
      ctx.fpscr.disableFlushMode();
      return true;
    }
    
  }
  ctx.fpscr.disableFlushMode();
  Fence();
  const uint8_t* t = ::banjo::hot::Raw(base, 0x82CCDB30u);
  const double c0 = D64(Ld64(t)), c8 = D64(Ld64(t + 8)), c16 = D64(Ld64(t + 16)), c32 = D64(Ld64(t + 32));
  const double c40 = D64(Ld64(t + 40)), c48 = D64(Ld64(t + 48)), c56 = D64(Ld64(t + 56)), c64 = D64(Ld64(t + 64));
  const double c72 = D64(Ld64(t + 72)), c80 = D64(Ld64(t + 80)), c88 = D64(Ld64(t + 88)), c96 = D64(Ld64(t + 96));
  const double f104 = double(F32(Ld32(t + 104))), f108 = double(F32(Ld32(t + 108)));
  const double scaled = c32 * x;
  const double n = double(::rex::ppc::fctid(scaled));
  double f13 = -std::fma(c40, n, -x);
  const int64_t whole = ::rex::ppc::fctiwz(n);
  const uint32_t r10 = uint32_t(uint64_t(whole)) + 1u;
  f13 = -std::fma(c48, n, -f13);
  double f12 = f13 * f13;
  double f11 = std::fma(c72, f12, c64);
  const double f10 = std::fma(c96, f12, c88);
  f11 = std::fma(f11, f12, c56);
  f12 = std::fma(f10, f12, c80);
  f13 = f11 * f13;
  f12 = f12 - f13;
  f13 = f13 / f12;
  double f0 = f13 + f108;
  uint64_t mem = uint64_t(whole);                        // what is at r1 - 16 at the end
  if (r10 != 0) {
    uint64_t b = U64(f0);
    const uint32_t hi = uint32_t(b >> 48);
    const uint32_t keep = hi & 32783u;
    const int32_t e = int32_t((hi >> 4) & 0x7FFu) - 1022;
    uint32_t r = uint32_t(e) + r10;                      // add r10,r9,r10 (only the low word is used below)
    r += 1022u;
    r <<= 4;
    r |= keep;
    b = (b & 0x0000FFFFFFFFFFFFull) | (uint64_t(uint16_t(r)) << 48);
    f0 = D64(b);
    mem = b;
  }
  const double f11b = x - c0;
  const double f10b = c8 - x;
  f0 = ::rex::ppc::GeZeroAnyMode(f11b) ? c16 : f0;
  double result = ::rex::ppc::GeZeroAnyMode(f10b) ? f104 : f0;
  Pin(result);
  if (slot) {  // blur-nx (2026-11-13, #43)
    slot->x = U64(x);
    slot->result = U64(result);
    slot->mem = mem;
    slot->valid = true;
  }
  if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, sp - 16u, 8);
  St64(::banjo::hot::Raw(base, sp - 16u), mem);
  ctx.f1.f64 = result;
  return true;
}
}  // namespace n_8295E0E0
}  // namespace banjo::hand

