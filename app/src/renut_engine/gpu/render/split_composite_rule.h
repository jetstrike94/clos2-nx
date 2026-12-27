// clos2-nx (2026-12-27, renut_split_composite; the user: "the book becomes black when the switch is in docked mode"): a final
// composite drawn in two halves by the stencil. Lords of Shadow 2's menu book: the composite (2704783DB3104059) draws where
// stencil bit 7 is clear (EQUAL, ref 0, mask 0x80) and a plain copy right after it draws the pages, where the bit is set
// (NOTEQUAL, the same ref and mask). The upscale to the display's resolution came between the two: the copy then tested the UI
// depth target, whose stencil is 0 everywhere (render/ui_scale.cpp), and drew nothing. Tested: tools/tests/split_composite_rule_test.cpp.
#pragma once

#include <cstdint>

namespace banjo::renut_gpu {

// RB_DEPTHCONTROL: bit 0 the stencil test, bits 8-10 its function (0 never, 1 less, 2 equal, 3 less-equal, 4 greater, 5 not
// equal, 6 greater-equal, 7 always): 7 - f passes exactly where f does not. RB_STENCILREFMASK: the reference in bits 0-7, the
// read mask in bits 8-15 (bits 16-23, the write mask, do not matter to the test).
constexpr uint32_t StencilFunc(uint32_t depth_control) { return (depth_control >> 8) & 7u; }

// Whether a draw covers only the part of its target its stencil test lets through.
constexpr bool StencilHalf(uint32_t depth_control) {
  return (depth_control & 1u) && StencilFunc(depth_control) != 0 && StencilFunc(depth_control) != 7;
}

// Whether the second draw's stencil test passes exactly where the first's does not.
constexpr bool StencilOtherHalf(uint32_t first_control, uint32_t first_ref_mask, uint32_t second_control, uint32_t second_ref_mask) {
  return StencilHalf(first_control) && StencilHalf(second_control) &&
         StencilFunc(second_control) == 7u - StencilFunc(first_control) &&
         ((first_ref_mask ^ second_ref_mask) & 0xFFFFu) == 0;
}

}  // namespace banjo::renut_gpu
