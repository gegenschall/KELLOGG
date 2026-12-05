#ifndef KELLOGG_ENGINE_VIEWPORT_H_
#define KELLOGG_ENGINE_VIEWPORT_H_

namespace kellogg::engine {

enum class ScaleMode {
  kFit,
  kInteger,
};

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

}  // namespace kellogg::engine

#endif
