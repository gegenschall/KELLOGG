#ifndef KELLOGG_PRESENTATION_SPRITE_RENDERER_H_
#define KELLOGG_PRESENTATION_SPRITE_RENDERER_H_

#include "assets/srb.h"
#include "engine/blitter.h"
#include "presentation/water_line.h"

namespace kellogg::presentation {

struct SpriteDrawParams {
  // First screen row drawn with the underwater palette (see water_line.h).
  int water_screen_y = kNoWaterLine;
  // Entity draw_flags == 1: every opaque pixel drawn as palette index 127.
  bool white_flash = false;
};

// Draws `frame` with its hotspot (origin_x/origin_y) at (x, y), clipped to the
// blitter's clip rectangle.
void DrawSprite(
  engine::Blitter& blitter,
  const assets::SpriteFrame& frame,
  int x,
  int y,
  const SpriteDrawParams& params = {}
) noexcept;

}  // namespace kellogg::presentation

#endif
