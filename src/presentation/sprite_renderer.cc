#include "presentation/sprite_renderer.h"

#include "assets/srb.h"
#include "engine/blitter.h"
#include "presentation/palette.h"
#include "presentation/surface_views.h"
#include "presentation/water_line.h"

namespace kellogg::presentation {

void DrawSprite(
  engine::Blitter& blitter,
  const assets::SpriteFrame& frame,
  int x,
  int y,
  const SpriteDrawParams& params
) noexcept {
  const engine::SurfaceView src = AsSurface(frame);
  const int left = x - static_cast<int>(frame.origin_x);
  const int top = y - static_cast<int>(frame.origin_y);

  if (params.white_flash) {
    blitter.BlitSilhouette(
      src,
      src.Bounds(),
      left,
      top,
      assets::kTransparentPixel,
      kWhiteFlashIndex
    );
    return;
  }

  const WaterSplit split =
    SplitAtWaterLine(blitter.ClipRect(), params.water_screen_y);
  blitter.Clipped(split.above)
    .BlitMasked(
      src,
      src.Bounds(),
      left,
      top,
      assets::kTransparentPixel,
      kAboveWaterIndexMask,
      0
    );
  blitter.Clipped(split.below)
    .BlitMasked(
      src,
      src.Bounds(),
      left,
      top,
      assets::kTransparentPixel,
      kAboveWaterIndexMask,
      kUnderwaterIndexBit
    );
}

}  // namespace kellogg::presentation
