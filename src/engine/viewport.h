#ifndef KELLOGG_ENGINE_VIEWPORT_H_
#define KELLOGG_ENGINE_VIEWPORT_H_

namespace kellogg::engine {

enum class ScaleMode {
  kFit,
  kInteger,
};

struct AspectRatio {
  int width = 0;
  int height = 0;
};

// Standard 4:3 VGA CRT display aspect ratio used by Mode 13h (320x200),
// Mode 12h (640x480), and Mode X (320x480 / 360x480).
inline constexpr AspectRatio kCrtAspectRatio{4, 3};

struct ViewportRect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;

  bool operator==(const ViewportRect&) const = default;
};

[[nodiscard]] ViewportRect FitViewport(
  int logical_width,
  int logical_height,
  int output_width,
  int output_height,
  ScaleMode mode = ScaleMode::kFit
) noexcept;

[[nodiscard]] ViewportRect FitAspectViewport(
  AspectRatio aspect,
  int output_width,
  int output_height
) noexcept;

}  // namespace kellogg::engine

#endif
