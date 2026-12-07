#ifndef KELLOGG_ENGINE_VIEWPORT_H_
#define KELLOGG_ENGINE_VIEWPORT_H_

#include "engine/blitter.h"

namespace kellogg::engine {

struct AspectRatio {
  int width = 0;
  int height = 0;
};

// Standard 4:3 VGA CRT display aspect ratio used by Mode 13h (320x200),
// Mode 12h (640x480), and Mode X (320x480 / 360x480).
inline constexpr AspectRatio kCrtAspectRatio{4, 3};

[[nodiscard]] Rect FitViewport(
  AspectRatio aspect,
  int output_width,
  int output_height
) noexcept;

}  // namespace kellogg::engine

#endif
