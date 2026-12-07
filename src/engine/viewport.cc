#include "engine/viewport.h"

#include <algorithm>
#include <cstdint>

#include "engine/blitter.h"

namespace kellogg::engine {
namespace {

constexpr int kCenterDivisor = 2;

}  // namespace

Rect FitViewport(
  AspectRatio aspect,
  int output_width,
  int output_height
) noexcept {
  if (
    aspect.width <= 0 || aspect.height <= 0 || output_width <= 0 ||
    output_height <= 0
  ) {
    return {};
  }

  const auto lw = static_cast<std::int64_t>(aspect.width);
  const auto lh = static_cast<std::int64_t>(aspect.height);
  const auto ow = static_cast<std::int64_t>(output_width);
  const auto oh = static_cast<std::int64_t>(output_height);

  int dst_w = output_width;
  int dst_h = output_height;
  if (ow * lh > oh * lw) {
    dst_w = static_cast<int>((oh * lw) / lh);
  } else {
    dst_h = static_cast<int>((ow * lh) / lw);
  }

  dst_w = std::max(1, dst_w);
  dst_h = std::max(1, dst_h);

  return {
    (output_width - dst_w) / kCenterDivisor,
    (output_height - dst_h) / kCenterDivisor,
    dst_w,
    dst_h,
  };
}

}  // namespace kellogg::engine
