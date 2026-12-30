/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2022 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <charconv>
#include <string>
#include <string_view>
#include <rex/cvar.h>
#line 12  // PGO: the recorded line (tools/pgo_keep_lines.py)
#include <rex/kernel/xam/private.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>
#include <rex/hook.h>
#include <rex/types.h>
#include <fmt/format.h>
#line 17  // PGO: the recorded line (tools/pgo_keep_lines.py)
#include <rex/system/kernel_state.h>
#include <rex/system/xtypes.h>
#if defined(__SWITCH__)
extern "C" {
#include <switch/services/applet.h>
}
#endif

// clos2-nx (2026-12-30; the user: "by 900p i meant 1600 x 900"): Lords of Shadow 2 reads its picture's width from a setting of its engine
// ("VideoWidth", 1024 in the shipped game) right after its first question for the video mode; the engine's own width is 1280.
REXCVAR_DEFINE_STRING(xam_video_mode_words, "", "Kernel",
                      "Words of the game's memory changed when it asks for the video mode, before it sets its picture up: "
                      "\"address:old=new\", the address in hexadecimal, the values in decimal, separated by ','. A word that "
                      "does not hold the old value stays as it is. \"82D7F164:1024=1280\" draws Lords of Shadow 2 at "
                      "1280x720 in place of 1024x720. Empty: none")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(xam_video_mode_words_docked, false, "Kernel",
                    "xam_video_mode_words only when the game is started with the Switch in its dock (the size stays until the game is started "
                    "again). On the PC: as off")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
// The list in effect: asked once, at the game's first question for the video mode.
const std::string& VideoModeWords() {
  static const std::string list = [] {
#if defined(__SWITCH__)
    if (REXCVAR_GET(xam_video_mode_words_docked) && appletGetOperationMode() != AppletOperationMode_Console) return std::string();
#endif
    return std::string(REXCVAR_GET(xam_video_mode_words));
  }();
  return list;
}
}  // namespace
#line 19  // PGO: the recorded line (tools/pgo_keep_lines.py)

namespace rex {
namespace kernel {
namespace xam {
using namespace rex::system;

namespace {
void ChangeVideoModeWords() {
  const std::string& list = VideoModeWords();
  const char* p = list.data();
  const char* const end = p + list.size();
  while (p < end) {
    uint32_t at = 0, from = 0, to = 0;
    const auto a = std::from_chars(p, end, at, 16);
    if (a.ec != std::errc{} || a.ptr == end || *a.ptr != ':') break;
    const auto f = std::from_chars(a.ptr + 1, end, from);
    if (f.ec != std::errc{} || f.ptr == end || *f.ptr != '=') break;
    const auto t = std::from_chars(f.ptr + 1, end, to);
    if (t.ec != std::errc{}) break;
    auto* word = REX_KERNEL_MEMORY()->TranslateVirtual<rex::be<uint32_t>*>(at);
    const uint32_t is = *word;
    if (is == from) *word = to;
    REXKRNL_INFO("xam_video_mode_words: {:08X} holds {}{}", at, is,
                 is == from ? fmt::format(", now {}", to) : fmt::format(", not {}: left", from));
    p = t.ptr;
    while (p < end && (*p == ',' || *p == ' ')) ++p;
  }
}
}  // namespace

#line 25  // PGO: the recorded line (tools/pgo_keep_lines.py)
void XGetVideoMode_entry(ppc_ptr_t<X_VIDEO_MODE> video_mode) {
  // TODO(benvanik): actually check to see if these are the same.
  xboxkrnl::VdQueryVideoMode(std::move(video_mode));
  ChangeVideoModeWords();
#line 28  // PGO: the recorded line (tools/pgo_keep_lines.py)
}

u32 XGetVideoCapabilities_entry() {
  return 0;
}

}  // namespace xam
}  // namespace kernel
}  // namespace rex

// Asked by the game's check function (tools/checks_left_out.py): true for "... <= GPU_EDRAM_TILES" and "... <= GPU_HIERARCHICAL_Z_TILES" while
// xam_video_mode_words is set. A wider picture needs more than the 360 had; the renderer keeps every target in an image of its own.
bool rex_check_left_out(uint32_t message) {
  static const bool on = !VideoModeWords().empty();
  if (!on || !message) return false;
  const std::string_view text = REX_KERNEL_MEMORY()->TranslateVirtual<const char*>(message);
  if (!text.ends_with("<= GPU_EDRAM_TILES") && !text.ends_with("<= GPU_HIERARCHICAL_Z_TILES")) return false;
  static int told = 0;
  if (told < 8) {
    ++told;
    REXKRNL_INFO("xam_video_mode_words: the game's check \"{}\" does not hold, left out", text);
  }
  return true;
}

#line 38  // PGO: the recorded line (tools/pgo_keep_lines.py)
REX_EXPORT(__imp__XGetVideoMode, rex::kernel::xam::XGetVideoMode_entry)
REX_EXPORT(__imp__XGetVideoCapabilities, rex::kernel::xam::XGetVideoCapabilities_entry)

REX_EXPORT_STUB(__imp__XGetVideoFlags);
REX_EXPORT_STUB(__imp__XGetVideoStandard);
REX_EXPORT_STUB(__imp__XamLoadExtraAVCodecs2);
REX_EXPORT_STUB(__imp__XamUnloadExtraAVCodecs2);
