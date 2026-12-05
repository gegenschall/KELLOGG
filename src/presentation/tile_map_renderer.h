#ifndef KELLOGG_PRESENTATION_TILE_MAP_RENDERER_H_
#define KELLOGG_PRESENTATION_TILE_MAP_RENDERER_H_

#include <optional>

#include "assets/level.h"
#include "assets/tile_bank.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

struct Camera {
  int x = 0;  // World-space pixel shown at the viewport's left edge.
  int y = 0;  // World-space pixel shown at the viewport's top edge.
};

// Draws the single background tile layer into the blitter's clip rectangle,
// which acts as the viewport. When `water_world_y` is present, world rows at
// or below it keep the underwater bit (tile indices 128..255); all other rows
// are masked to 0..127.
void DrawTileMap(
  engine::Blitter& blitter,
  const assets::TileMap& map,
  const assets::TileBank& bank,
  Camera camera,
  std::optional<int> water_world_y
) noexcept;

}  // namespace kellogg::presentation

#endif
