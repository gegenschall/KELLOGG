#ifndef KELLOGG_PRESENTATION_SURFACE_VIEWS_H_
#define KELLOGG_PRESENTATION_SURFACE_VIEWS_H_

#include "assets/ico.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Adapters exposing decoded asset pixel data as engine blit sources.

[[nodiscard]] inline engine::SurfaceView AsSurface(
  const assets::PccImage& image
) noexcept {
  return {image.pixels, image.width, image.height};
}

[[nodiscard]] inline engine::SurfaceView AsSurface(
  const assets::SpriteFrame& frame
) noexcept {
  return {frame.pixels, frame.width, frame.height};
}

[[nodiscard]] inline engine::SurfaceView AsSurface(
  const assets::Tile& tile
) noexcept {
  return {
    tile.pixels,
    static_cast<int>(assets::kTileWidth),
    static_cast<int>(assets::kTileHeight),
  };
}

}  // namespace kellogg::presentation

#endif
