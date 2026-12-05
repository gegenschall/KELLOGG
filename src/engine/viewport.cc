#include "engine/viewport.h"

#include <algorithm>
#include <cstdint>

namespace kellogg::engine {
namespace {

constexpr int kCenterDivisor = 2;

}  // namespace

ViewportRect FitViewport(
  int logical_width,
  int logical_height,
  int output_width,
  int output_height,
  ScaleMode mode
) noexcept {
  if (
    logical_width <= 0 || logical_height <= 0 || output_width <= 0 ||
    output_height <= 0
  ) {
    return {};
  }

  if (mode == ScaleMode::kInteger) {
    const int scale =
      std::min(output_width / logical_width, output_height / logical_height);
    if (scale >= 1) {
      const int dst_w = logical_width * scale;
      const int dst_h = logical_height * scale;
      return {
        (output_width - dst_w) / kCenterDivisor,
        (output_height - dst_h) / kCenterDivisor,
        dst_w,
        dst_h,
      };
    }
  }

  const auto lw = static_cast<std::int64_t>(logical_width);
  const auto lh = static_cast<std::int64_t>(logical_height);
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

ViewportRect FitAspectViewport(
  AspectRatio aspect,
  int output_width,
  int output_height
) noexcept {
  return FitViewport(
    aspect.width,
    aspect.height,
    output_width,
    output_height,
    ScaleMode::kFit
  );
}

}  // namespace kellogg::engine
