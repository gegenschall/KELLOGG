#ifndef KELLOGG_PRESENTATION_TILE_MAP_RENDERER_H_
#define KELLOGG_PRESENTATION_TILE_MAP_RENDERER_H_

#include "assets/level.h"
#include "assets/tile_bank.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

struct Camera {
  int x = 0;  // World-space pixel shown at the viewport's left edge.
  int y = 0;  // World-space pixel shown at the viewport's top edge.
};

// Draws the single background tile layer into the blitter's clip rectangle,
// which acts as the viewport. World rows at or below `water_y` keep the
// underwater bit (tile indices 128..255); rows above are masked to 0..127.
void DrawTileMap(
  engine::Blitter& blitter,
  const assets::TileMap& map,
  const assets::TileBank& bank,
  Camera camera,
  int water_y
) noexcept;

}  // namespace kellogg::presentation

#endif
