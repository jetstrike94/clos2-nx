// clos2-nx (2026-12-22): Castlevania: Lords of Shadow 2's movies (RAD Bink 1, "BIKi", 1280x720) decoded by FFmpeg's binkvideo on the host in
// place of RAD's decoder in guest code. The form is dmc4-nx's dmc4_wmv_ffmpeg.cpp (vivapinata-nx's, banjo-nx's and
// culdcept-nx's before it); the place and the frame buffers' layout are blur-nx's and kameo-nx's (docs/media-compression.md,
// "RAD Bink 1"). The sound stays RAD's.
//
// sub_82C93270 decodes one frame's pictures into BINKFRAMEBUFFERS. Its one caller is BinkDoFrame, always
// with every plane asked for (flags 775):
//   r3 the frame buffers: +4 / +8 the Y plane's width and height, +12 / +16 the chroma planes', +20 FrameNum, then sets of 48
//      bytes from +24: Y, cR, cB, A, each {allocate, buffer, pitch};
//   r4 the block mask or 0 (read only by the copy into a buffer of the game's own), r5 its pitch;
//   r6 the pictures' data, r8 its end: RAD has swapped the packet's bytes in 32-bit words by now;
//   returns the share of blocks left alone, in percent, which is only kept as a statistic.
// It writes set FrameNum ^ 1 when that set has a Y buffer, else set FrameNum, and leaves FrameNum to its caller.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>
#include <rex/system/xmemory.h>
#include <fmt/format.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/cpu.h>
#include <libavutil/frame.h>
#include <libavutil/mem.h>
#include <libavutil/pixfmt.h>
}

REXCVAR_DEFINE_INT32(clos2_bink_ffmpeg, 0, "CLOS2/Media",
                     "The movies' pictures: 0 the game's Bink decoder (guest code), 1 FFmpeg's on the host, 2 both, each picture "
                     "compared ([bink] log lines; the game's is shown)")
    .range(0, 2);
REXCVAR_DEFINE_BOOL(clos2_bink_plain_c, false, "CLOS2/Media",
                    "A test: FFmpeg without its processor-specific code, to estimate on a PC what the Switch's build costs");

REX_EXTERN(__imp__sub_82C93270);

namespace {
using Clock = std::chrono::steady_clock;
double Ms(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }

uint32_t Ld32(const uint8_t *base, uint32_t va) {
  uint32_t v;
  std::memcpy(&v, base + va, 4);
  return __builtin_bswap32(v);
}

struct Movie {
  std::mutex mutex;
  AVCodecContext *avctx = nullptr;
  AVPacket *packet = nullptr;
  AVFrame *frame = nullptr;
  uint32_t buffers = 0, width = 0, height = 0;
  bool refused = false;
  uint64_t frames = 0, failed = 0, compared = 0, differ = 0, timed = 0;
  double ffmpeg_ms = 0.0, copy_ms = 0.0, guest_ms = 0.0, slowest_ms = 0.0;
  Clock::time_point since{};
} g_movie;  // the game plays one movie at a time; another one's buffers open the decoder again

void Close(Movie &m) {
  av_frame_free(&m.frame);
  av_packet_free(&m.packet);
  avcodec_free_context(&m.avctx);
}

bool Open(Movie &m, uint32_t buffers, uint32_t width, uint32_t height) {
  if (m.buffers == buffers && m.width == width && m.height == height) return !m.refused;
  Close(m);
  m.buffers = buffers;
  m.width = width;
  m.height = height;
  m.refused = true;
  if (REXCVAR_GET(clos2_bink_plain_c)) av_force_cpu_flags(0);
  const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_BINKVIDEO);
  m.avctx = codec ? avcodec_alloc_context3(codec) : nullptr;
  m.packet = av_packet_alloc();
  m.frame = av_frame_alloc();
  if (m.avctx && m.packet && m.frame) {
    m.avctx->width = m.avctx->coded_width = int(width);
    m.avctx->height = m.avctx->coded_height = int(height);
    m.avctx->codec_tag = MKTAG('B', 'I', 'K', 'i');
    m.avctx->thread_count = 1;
    m.avctx->extradata = static_cast<uint8_t *>(av_mallocz(4 + AV_INPUT_BUFFER_PADDING_SIZE));  // flags 0: no alpha
    m.avctx->extradata_size = 4;
    m.refused = !m.avctx->extradata || avcodec_open2(m.avctx, codec, nullptr) < 0;
  }
  if (m.refused) {
    Close(m);
    REXLOG_WARN("[bink] FFmpeg's decoder did not open for a {}x{} movie: the game's decoder plays it", width, height);
    return false;
  }
  REXLOG_INFO("[bink] FFmpeg's decoder for a {}x{} movie (clos2_bink_ffmpeg {}{})", width, height, REXCVAR_GET(clos2_bink_ffmpeg),
              REXCVAR_GET(clos2_bink_plain_c) ? ", plain C" : "");
  return true;
}

// The frame's data from guest memory, its 32-bit words swapped back to the file's order.
bool Decode(Movie &m, const uint8_t *base, uint32_t from, uint32_t to) {
  const uint32_t words = (to - from) / 4;
  av_frame_unref(m.frame);
  av_packet_unref(m.packet);
  if (av_new_packet(m.packet, int(words * 4)) < 0) return false;
  for (uint32_t i = 0; i < words; ++i) {
    const uint32_t v = Ld32(base, from + i * 4);
    std::memcpy(m.packet->data + i * 4, &v, 4);
  }
  return avcodec_send_packet(m.avctx, m.packet) >= 0 && avcodec_receive_frame(m.avctx, m.frame) >= 0 &&
         m.frame->format == AV_PIX_FMT_YUV420P;
}

// FFmpeg's planes (Y, U, V) beside the set's (Y, cR, cB at +0, +12, +24).
template <typename F> bool EachPlane(const Movie &m, const uint8_t *base, uint32_t fb, uint32_t set, F &&f) {
  static constexpr uint32_t kPlane[3] = {0, 24, 12};
  for (int k = 0; k < 3; ++k) {
    const uint32_t buffer = Ld32(base, set + kPlane[k] + 4), pitch = Ld32(base, set + kPlane[k] + 8);
    const uint32_t w = std::min(Ld32(base, fb + (k ? 12 : 4)), uint32_t(m.frame->width) >> (k ? 1 : 0));
    const uint32_t h = std::min(Ld32(base, fb + (k ? 16 : 8)), uint32_t(m.frame->height) >> (k ? 1 : 0));
    if (!buffer || pitch < w) return false;
    f(buffer, pitch, w, h, m.frame->data[k], m.frame->linesize[k]);
  }
  return true;
}

void Report(Movie &m) {
  const auto now = Clock::now();
  if (m.since.time_since_epoch().count() == 0) m.since = now;
  if (!m.timed || now - m.since < std::chrono::seconds(10)) return;
  const double n = double(m.timed);
  REXLOG_INFO("[bink] {} frames in {:.1f} s ({}x{}): FFmpeg {:.2f} ms a frame (slowest {:.1f}), copying {:.2f}{}; so far {} frames, {} "
              "failed{}",
              m.timed, std::chrono::duration<double>(now - m.since).count(), m.width, m.height, m.ffmpeg_ms / n, m.slowest_ms,
              m.copy_ms / n, m.guest_ms > 0.0 ? fmt::format(", the game's decoder {:.2f}", m.guest_ms / n) : std::string(),
              m.frames, m.failed,
              m.compared ? fmt::format("; compared {}: {} pictures DIFFER", m.compared, m.differ) : std::string());
  m.ffmpeg_ms = m.copy_ms = m.guest_ms = m.slowest_ms = 0.0;
  m.timed = 0;
  m.since = now;
}
}  // namespace

REX_HOOK_RAW(sub_82C93270) {
  const int mode = REXCVAR_GET(clos2_bink_ffmpeg);
  const uint32_t fb = ctx.r3.u32, from = ctx.r6.u32, to = ctx.r8.u32;
  if (mode == 0 || !fb || from >= to || to - from > (16u << 20)) {
    __imp__sub_82C93270(ctx, base);
    return;
  }
  Movie &m = g_movie;
  std::lock_guard lock(m.mutex);
  if (!Open(m, fb, Ld32(base, fb + 4), Ld32(base, fb + 8))) {
    __imp__sub_82C93270(ctx, base);
    return;
  }
  const uint32_t num = Ld32(base, fb + 20), other = num ^ 1u;
  const uint32_t set = fb + 24 + 48 * (Ld32(base, fb + 24 + 48 * other + 4) ? other : num);
  const auto t0 = Clock::now();
  const bool ok = Decode(m, base, from, to);
  const double ms = Ms(t0);
  ++m.frames;
  ++m.timed;
  m.ffmpeg_ms += ms;
  m.slowest_ms = std::max(m.slowest_ms, ms);
  if (!ok && ++m.failed <= 8) REXLOG_WARN("[bink] FFmpeg gave no picture for frame {} ({} bytes)", m.frames, to - from);
  if (mode == 1 && ok) {
    const auto t1 = Clock::now();
    const bool whole = EachPlane(m, base, fb, set, [&](uint32_t at, uint32_t pitch, uint32_t w, uint32_t h, const uint8_t *src, int step) {
      for (uint32_t y = 0; y < h; ++y) std::memcpy(base + at + y * pitch, src + ptrdiff_t(y) * step, w);
      rex::memory::MarkStoreCardsAt(base, at, pitch * h);
    });
    m.copy_ms += Ms(t1);
    if (whole) {
      Report(m);
      ctx.r3.u64 = 0;
      return;
    }
  }
  const auto t2 = Clock::now();
  __imp__sub_82C93270(ctx, base);  // mode 2, or a frame FFmpeg did not give
  m.guest_ms += Ms(t2);
  if (mode == 2 && ok) {
    ++m.compared;
    uint64_t samples = 0;
    int worst = 0;
    EachPlane(m, base, fb, set, [&](uint32_t at, uint32_t pitch, uint32_t w, uint32_t h, const uint8_t *src, int step) {
      for (uint32_t y = 0; y < h; ++y) {
        const uint8_t *a = base + at + y * pitch, *b = src + ptrdiff_t(y) * step;
        if (!std::memcmp(a, b, w)) continue;
        for (uint32_t x = 0; x < w; ++x) {
          const int d = std::abs(int(a[x]) - int(b[x]));
          samples += d != 0;
          worst = std::max(worst, d);
        }
      }
    });
    if (samples && ++m.differ <= 8)
      REXLOG_WARN("[bink] frame {}: {} samples differ, the worst by {}", m.frames, samples, worst);
  }
  Report(m);
}
