#include "presentation/tile_map_renderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "assets/ico.h"
#include "assets/level.h"
#include "assets/tile_bank.h"
#include "engine/blitter.h"
#include "presentation/palette.h"
#include "presentation/surface_views.h"
#include "presentation/water_line.h"

namespace kellogg::presentation {
namespace {

constexpr int kTileSize = static_cast<int>(assets::kTileWidth);
constexpr std::uint8_t kKeepAllBits = 0xFFU;

constexpr int FloorDiv(int value, int divisor) noexcept {
  const int q = value / divisor;
  return (value % divisor != 0 && value < 0) ? q - 1 : q;
}

}  // namespace

void DrawTileMap(
  engine::Blitter& blitter,
  const assets::TileMap& map,
  const assets::TileBank& bank,
  Camera camera,
  int water_y
) noexcept {
  const engine::Rect view = blitter.ClipRect();
  if (view.Empty()) {
    return;
  }

  blitter.FillRect(view, kBackgroundIndex);
  if (map.width == 0 || map.height == 0) {
    return;
  }

  // Screen position of world (0, 0) and of the water line.
  const int origin_x = view.x - camera.x;
  const int origin_y = view.y - camera.y;
  const WaterSplit split = SplitAtWaterLine(view, origin_y + water_y);
  engine::Blitter above = blitter.Clipped(split.above);
  engine::Blitter below = blitter.Clipped(split.below);

  const int tx0 = std::max(0, FloorDiv(camera.x, kTileSize));
  const int ty0 = std::max(0, FloorDiv(camera.y, kTileSize));
  const int tx1 = std::min(
    static_cast<int>(map.width),
    FloorDiv(camera.x + view.width - 1, kTileSize) + 1
  );
  const int ty1 = std::min(
    static_cast<int>(map.height),
    FloorDiv(camera.y + view.height - 1, kTileSize) + 1
  );

  for (int ty = ty0; ty < ty1; ++ty) {
    for (int tx = tx0; tx < tx1; ++tx) {
      const std::uint16_t word =
        map.At(static_cast<std::uint16_t>(tx), static_cast<std::uint16_t>(ty));
      const assets::Tile* tile =
        bank.At(static_cast<std::size_t>(word & assets::kTileIndexMask));
      if (tile == nullptr) {
        continue;
      }

      const engine::SurfaceView src = AsSurface(*tile);
      const int sx = origin_x + tx * kTileSize;
      const int sy = origin_y + ty * kTileSize;
      above
        .BlitOpaqueMasked(src, src.Bounds(), sx, sy, kAboveWaterIndexMask, 0);
      below.BlitOpaqueMasked(src, src.Bounds(), sx, sy, kKeepAllBits, 0);
    }
  }
}

}  // namespace kellogg::presentation
