#ifndef KELLOGG_PRESENTATION_WATER_LINE_H_
#define KELLOGG_PRESENTATION_WATER_LINE_H_

#include <algorithm>
#include <limits>

#include "engine/blitter.h"

namespace kellogg::presentation {

// Screen-space row at which the underwater palette tint begins. Rows at or
// below the water line use palette indices with bit 7 set (128..255).
inline constexpr int kNoWaterLine = std::numeric_limits<int>::max();
inline constexpr int kFullyUnderwater = std::numeric_limits<int>::min();

struct WaterSplit {
  engine::Rect above;
  engine::Rect below;
};

// Splits `region` into the rows above and at/below `water_screen_y`, emulating
// the original mid-frame VGA DAC PEL-mask raster split.
[[nodiscard]] constexpr WaterSplit SplitAtWaterLine(
  engine::Rect region,
  int water_screen_y
) noexcept {
  const int bottom = region.y + region.height;
  const int split_y = std::clamp(water_screen_y, region.y, bottom);
  return {
    .above = {region.x, region.y, region.width, split_y - region.y},
    .below = {region.x, split_y, region.width, bottom - split_y},
  };
}

}  // namespace kellogg::presentation

#endif
