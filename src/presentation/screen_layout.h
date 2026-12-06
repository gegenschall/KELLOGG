#ifndef KELLOGG_PRESENTATION_SCREEN_LAYOUT_H_
#define KELLOGG_PRESENTATION_SCREEN_LAYOUT_H_

#include "engine/blitter.h"
#include "engine/framebuffer.h"

namespace kellogg::presentation {

// In-game split screen: 320x176 scrolling playfield above a 320x24 HUD band.
inline constexpr int kScreenWidth = engine::kLogicalWidth;
inline constexpr int kScreenHeight = engine::kLogicalHeight;
inline constexpr int kPlayfieldHeight = engine::kPlayfieldHeight;
inline constexpr int kHudHeight = kScreenHeight - kPlayfieldHeight;

inline constexpr engine::Rect kPlayfieldRect{
  .x = 0,
  .y = 0,
  .width = kScreenWidth,
  .height = kPlayfieldHeight,
};

inline constexpr engine::Rect kHudRect{
  .x = 0,
  .y = kPlayfieldHeight,
  .width = kScreenWidth,
  .height = kHudHeight,
};

}  // namespace kellogg::presentation

#endif
