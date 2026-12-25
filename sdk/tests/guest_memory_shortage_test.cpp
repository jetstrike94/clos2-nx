// clos2-nx (2026-12-25): guest_memory_switch.cpp against a pretend kernel, on the PC: what happens when the kernel is out of
// blocks (0xCE01) or already has part of a range mapped (0xD401) when a chunk enters a view.
// Run: python sdk/tests/guest_memory_shortage_test.py (it cuts the file before the TLB test, which is ARM assembly).
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <mutex>

typedef uint32_t Result;
typedef uint32_t Handle;
typedef uint32_t u32;
typedef uint64_t u64;
typedef uint8_t u8;
struct VirtmemReservation { int x; };
struct MemoryInfo { u64 addr, size; u32 type, attr, perm, ipc, dev, pad; };
#define R_SUCCEEDED(r) ((r) == 0)
#define R_FAILED(r) ((r) != 0)
enum { Perm_R = 1, Perm_Rw = 3, MemType_Unmapped = 0, INVALID_HANDLE = 0, CUR_PROCESS_HANDLE = 0xFFFF8001 };

namespace fake {
std::map<u64, u64> pages;      // window page -> the shadow page behind it
std::map<u64, u64> views;      // what is mapped, by window page
int short_for = 0;             // the next n maps answer 0xCE01
int short_after = -1;          // after n good maps every map answers 0xCE01
u32 always = 0;                // every map answers this
int sleeps = 0, maps = 0;
void reset() { short_for = 0; short_after = -1; always = 0; sleeps = maps = 0; }
}  // namespace fake

static Handle envGetOwnProcessHandle() { return 7; }
static void virtmemLock() {}
static void virtmemUnlock() {}
static u64 g_next = 0x4000000000ull;
static void* virtmemFindAslr(size_t size, size_t) { u64 a = g_next; g_next += size + 0x1000000; return reinterpret_cast<void*>(a); }
static void* virtmemFindCodeMemory(size_t, size_t) { static int64_t x = 1; return reinterpret_cast<void*>(x); }
static VirtmemReservation* virtmemAddReservation(void*, size_t) { static VirtmemReservation r; return &r; }
static void virtmemRemoveReservation(VirtmemReservation*) {}
static Result svcMapProcessCodeMemory(Handle, u64, u64, u64) { return 0; }
static Result svcUnmapProcessCodeMemory(Handle, u64, u64, u64) { return 0; }
static Result svcSetProcessMemoryPermission(Handle, u64 a, u64, u32) { return fake::views.count(a) ? 0xD401 : 0; }
static void svcSleepThread(int64_t) { ++fake::sleeps; }
static Result svcQueryMemory(MemoryInfo* mi, u32*, u64 a) { mi->type = fake::views.count(a & ~0xFFFull) ? 0x5 : 0; return 0; }
static Result svcMapProcessMemory(void* dst, Handle, u64 src, u64 len) {
  ++fake::maps;
  if (fake::always) return fake::always;
  if (fake::short_for > 0) { --fake::short_for; return 0xCE01; }
  if (fake::short_after == 0) return 0xCE01;
  const u64 d = reinterpret_cast<u64>(dst);
  for (u64 p = 0; p < len; p += 0x1000) if (fake::views.count(d + p)) return 0xD401;  // all or nothing, as the kernel
  for (u64 p = 0; p < len; p += 0x1000) fake::views[d + p] = src + p;
  if (fake::short_after > 0) --fake::short_after;
  return 0;
}
static Result svcUnmapProcessMemory(void* dst, Handle, u64, u64 len) {
  const u64 d = reinterpret_cast<u64>(dst);
  for (u64 p = 0; p < len; p += 0x1000) if (!fake::views.count(d + p)) return 0xD401;
  for (u64 p = 0; p < len; p += 0x1000) fake::views.erase(d + p);
  return 0;
}
#ifdef _WIN32
#include <malloc.h>
static void* memalign(size_t a, size_t n) { return _aligned_malloc(n, a); }
#define free _aligned_free
#endif

#include "guest_memory_cut.inc"

static int failed = 0;
#define CHECK(x) do { if (!(x)) { ++failed; std::printf("  FAILED line %d: %s\n", __LINE__, #x); } } while (0)

// The exception handler's loop: the same access again until the page is there. 0 = it got there, 1 = ended with a message,
// 2 = still faulting after 1,000 tries (the black screen).
static int Access(u64 a, u32* why) {
  for (int i = 0; i < 1000; ++i) {
    if (fake::views.count(a & ~0xFFFull)) return 0;
#ifdef OLD_CODE
    if (RexGmFaultIn(a)) continue;
#else
    if (RexGmFaultInResult(a, why)) continue;
    if (*why) return 1;
#endif
    size_t len = 0x1000; RexGmAccess acc = REX_GM_NONE;
    if (!RexGmQueryProtect(reinterpret_cast<u8*>(a), &len, &acc) || acc != REX_GM_WRITE) return 3;
    // "accessible": the SDK's handler answers "handled" and the access is made again
  }
  return 2;
}

int main() {
  constexpr size_t kView = 0x20000000;
  u8* base = RexGmInit(0x40000000);
  RexGmAddView(base, 0, kView);
  RexGmAddView(base + kView, 0, kView);  // the same memory a second time
  const auto at = [&](size_t off) { return reinterpret_cast<u64>(base) + off; };
  const auto fresh = [&](size_t off) { fake::reset(); RexGmCommit(off, 0x400000, REX_GM_WRITE); };
  u32 why = 0;
  const auto step = [&](const char* s) { std::printf("%s\n", s); };

  step("1 nothing wrong: one map, no wait");
  fresh(0); CHECK(Access(at(0x1234), &why) == 0); CHECK(fake::maps == 1 && fake::sleeps == 0); CHECK(fake::views.size() == 1024);

  step("2 out of blocks for a moment: it waits, then plays");
  fresh(0x400000); fake::short_for = 7; { const int r = Access(at(0x400010), &why); std::printf("  result %d, waits %d\n", r, fake::sleeps); CHECK(r == 0); CHECK(fake::sleeps == 7); }

  step("3 out of blocks for good: it ends with the reason, no endless faults");
  fresh(0x800000); fake::always = 0xCE01; { const int r = Access(at(0x800010), &why); std::printf("  result %d, reason 0x%X, waits %d\n", r, why, fake::sleeps); CHECK(r == 1); CHECK(why == 0xCE01); CHECK(fake::sleeps == 50); }
  fake::reset(); { const int r = Access(at(0x800010), &why); std::printf("  the blocks are back: result %d\n", r); CHECK(r == 0); }

  step("4 part of the range is mapped already (0xD401, port 56's case): the rest goes in page by page");
  fresh(0xC00000); fake::views[at(0xC05000)] = 1; fake::views[at(0xC06000)] = 1;
  { const int r = Access(at(0xC00010), &why); std::printf("  result %d, maps %d\n", r, fake::maps); CHECK(r == 0); CHECK(fake::sleeps == 0); }
  { size_t n = 0; for (size_t p = 0; p < 0x400000; p += 0x1000) n += fake::views.count(at(0xC00000 + p)); CHECK(n == 1024); }

  step("5 the same, and the blocks run out for good while it goes page by page");
  fresh(0x1000000); fake::views[at(0x1005000)] = 1; fake::short_after = 100;
  { const int r = Access(at(0x1300000), &why); std::printf("  result %d, reason 0x%X, waits %d\n", r, why, fake::sleeps); CHECK(r == 1); CHECK(why == 0xCE01); }

  step("6 recorded as mapped, the kernel has lost the page: mapped again, with the right memory behind it");
  fresh(0); const u64 behind = fake::views[at(0x3000)]; fake::views.erase(at(0x3000));
  { const int r = Access(at(0x3FFC), &why); std::printf("  result %d\n", r); CHECK(r == 0); CHECK(fake::views[at(0x3000)] == behind); }

  step("7 the second view, and a watched page stays unmapped");
  fresh(0); CHECK(Access(at(kView + 0x1234), &why) == 0); CHECK(fake::views[at(kView + 0x3000)] == behind);
  CHECK(RexGmProtect(base + 0x7000, 0x1000, REX_GM_READ, nullptr)); CHECK(!fake::views.count(at(0x7000)));
  CHECK(!RexGmFaultIn(at(0x7008))); CHECK(!fake::views.count(at(0x7000)));
  CHECK(RexGmProtect(base + 0x7000, 0x1000, REX_GM_WRITE, nullptr)); CHECK(fake::views.count(at(0x7000)) == 1);

  step("8 a watched page inside a chunk that enters during a shortage: only that page stays out");
  fresh(0x1400000); RexGmProtect(base + 0x1409000, 0x1000, REX_GM_READ, nullptr); fake::short_for = 3;
  { const int r = Access(at(0x1400010), &why); CHECK(r == 0); CHECK(!fake::views.count(at(0x1409000))); CHECK(fake::views.count(at(0x140A000))); CHECK(fake::sleeps == 3); }

  std::printf(failed ? "%d checks FAILED\n" : "all checks passed\n", failed);
  return failed != 0;
}
