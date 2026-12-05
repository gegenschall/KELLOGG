#ifndef KELLOGG_ENGINE_BLITTER_H_
#define KELLOGG_ENGINE_BLITTER_H_

#include <cstdint>
#include <span>

#include "engine/framebuffer.h"

namespace kellogg::engine {

struct Rect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;

  [[nodiscard]] constexpr bool Empty() const noexcept {
    return width <= 0 || height <= 0;
  }

  bool operator==(const Rect&) const = default;
};

[[nodiscard]] Rect Intersect(Rect a, Rect b) noexcept;

// Non-owning view of an 8-bit indexed pixel surface.
struct SurfaceView {
  std::span<const std::uint8_t> pixels;
  int width = 0;
  int height = 0;

  [[nodiscard]] constexpr Rect Bounds() const noexcept {
    return {0, 0, width, height};
  }
};

// Clipped 8-bit indexed blitting onto a Framebuffer. All operations are
// clipped against ClipRect(), which is always contained in the target.
// Holds a non-owning pointer to `target`; do not store across
// `Framebuffer::Resize()`.
class Blitter {
 public:
  explicit Blitter(Framebuffer& target) noexcept;
  Blitter(Framebuffer& target, Rect clip_rect) noexcept;

  [[nodiscard]] Rect ClipRect() const noexcept {
    return clip_;
  }

  // Returns a blitter on the same target clipped to ClipRect() ∩ rect.
  [[nodiscard]] Blitter Clipped(Rect rect) const noexcept;

  void Plot(int x, int y, std::uint8_t color) noexcept;

  void FillRect(Rect rect, std::uint8_t color) noexcept;

  void BlitOpaque(SurfaceView src, int dst_x, int dst_y) noexcept;

  void
  BlitOpaque(SurfaceView src, Rect src_rect, int dst_x, int dst_y) noexcept;

  // Writes every pixel transformed as `(px & and_mask) | or_mask`.
  void BlitOpaqueMasked(
    SurfaceView src,
    Rect src_rect,
    int dst_x,
    int dst_y,
    std::uint8_t and_mask,
    std::uint8_t or_mask
  ) noexcept;

  void BlitTransparent(
    SurfaceView src,
    int dst_x,
    int dst_y,
    std::uint8_t transparent_key
  ) noexcept;

  void BlitTransparent(
    SurfaceView src,
    Rect src_rect,
    int dst_x,
    int dst_y,
    std::uint8_t transparent_key
  ) noexcept;

  // Writes non-key pixels transformed as `(px & and_mask) | or_mask`.
  void BlitMasked(
    SurfaceView src,
    Rect src_rect,
    int dst_x,
    int dst_y,
    std::uint8_t transparent_key,
    std::uint8_t and_mask,
    std::uint8_t or_mask
  ) noexcept;

  // Writes non-key pixels as a solid `fill_color` silhouette.
  void BlitSilhouette(
    SurfaceView src,
    Rect src_rect,
    int dst_x,
    int dst_y,
    std::uint8_t transparent_key,
    std::uint8_t fill_color
  ) noexcept;

 private:
  template <typename PixelOp>
  void ForEachClippedRow(
    SurfaceView src,
    Rect src_rect,
    int dst_x,
    int dst_y,
    PixelOp&& op
  ) noexcept;

  Framebuffer* target_ = nullptr;
  Rect clip_{};
};

}  // namespace kellogg::engine

#endif
