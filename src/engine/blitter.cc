#include "engine/blitter.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "engine/framebuffer.h"

namespace kellogg::engine {
namespace {

bool IsSurfaceValid(SurfaceView src) noexcept {
  return src.width > 0 && src.height > 0 &&
         src.pixels.size() >= static_cast<std::size_t>(src.width) *
                                static_cast<std::size_t>(src.height);
}

}  // namespace

Rect Intersect(Rect a, Rect b) noexcept {
  const int x0 = std::max(a.x, b.x);
  const int y0 = std::max(a.y, b.y);
  const int x1 = std::min(a.x + a.width, b.x + b.width);
  const int y1 = std::min(a.y + a.height, b.y + b.height);
  return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

Blitter::Blitter(Framebuffer& target) noexcept
    : target_(&target), clip_{0, 0, target.Width(), target.Height()} {}

Blitter::Blitter(Framebuffer& target, Rect clip_rect) noexcept
    : target_(&target),
      clip_(Intersect(clip_rect, {0, 0, target.Width(), target.Height()})) {}

Blitter Blitter::Clipped(Rect rect) const noexcept {
  return {*target_, Intersect(clip_, rect)};
}

// Clips `src_rect` placed at (dst_x, dst_y) against the source bounds and the
// clip rectangle, then calls `op(src_row, dst_row, width)` once per visible
// row with spans covering exactly the visible pixels.
template <typename PixelOp>
void Blitter::ForEachClippedRow(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y,
  PixelOp&& op
) noexcept {
  if (!IsSurfaceValid(src) || clip_.Empty()) {
    return;
  }

  // Clamp to the source surface, shifting the destination accordingly.
  const Rect src_clamped = Intersect(src_rect, src.Bounds());
  if (src_clamped.Empty()) {
    return;
  }

  const int dx = dst_x + (src_clamped.x - src_rect.x);
  const int dy = dst_y + (src_clamped.y - src_rect.y);

  const Rect dst =
    Intersect({dx, dy, src_clamped.width, src_clamped.height}, clip_);
  if (dst.Empty()) {
    return;
  }

  const int src_x0 = src_clamped.x + (dst.x - dx);
  const int src_y0 = src_clamped.y + (dst.y - dy);

  const std::span<std::uint8_t> pixels = target_->MutablePixels();
  const auto fb_w = static_cast<std::size_t>(target_->Width());
  const auto src_w = static_cast<std::size_t>(src.width);
  const auto width = static_cast<std::size_t>(dst.width);

  for (int row = 0; row < dst.height; ++row) {
    const std::size_t src_off = static_cast<std::size_t>(src_y0 + row) * src_w +
                                static_cast<std::size_t>(src_x0);
    const std::size_t dst_off = static_cast<std::size_t>(dst.y + row) * fb_w +
                                static_cast<std::size_t>(dst.x);
    op(src.pixels.subspan(src_off, width), pixels.subspan(dst_off, width));
  }
}

void Blitter::Plot(int x, int y, std::uint8_t color) noexcept {
  FillRect({x, y, 1, 1}, color);
}

void Blitter::FillRect(Rect rect, std::uint8_t color) noexcept {
  const Rect dst = Intersect(rect, clip_);
  if (dst.Empty()) {
    return;
  }

  const std::span<std::uint8_t> pixels = target_->MutablePixels();
  const auto fb_w = static_cast<std::size_t>(target_->Width());
  for (int row = dst.y; row < dst.y + dst.height; ++row) {
    const std::size_t base =
      static_cast<std::size_t>(row) * fb_w + static_cast<std::size_t>(dst.x);
    std::ranges::fill(
      pixels.subspan(base, static_cast<std::size_t>(dst.width)),
      color
    );
  }
}

void Blitter::BlitOpaque(SurfaceView src, int dst_x, int dst_y) noexcept {
  BlitOpaque(src, src.Bounds(), dst_x, dst_y);
}

void Blitter::BlitOpaque(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y
) noexcept {
  ForEachClippedRow(
    src,
    src_rect,
    dst_x,
    dst_y,
    [](std::span<const std::uint8_t> s, std::span<std::uint8_t> d) {
      std::ranges::copy(s, d.begin());
    }
  );
}

void Blitter::BlitOpaqueMasked(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y,
  std::uint8_t and_mask,
  std::uint8_t or_mask
) noexcept {
  ForEachClippedRow(
    src,
    src_rect,
    dst_x,
    dst_y,
    [and_mask,
      or_mask](std::span<const std::uint8_t> s, std::span<std::uint8_t> d) {
      for (std::size_t i = 0; i < s.size(); ++i) {
        d[i] = static_cast<std::uint8_t>((s[i] & and_mask) | or_mask);
      }
    }
  );
}

void Blitter::BlitTransparent(
  SurfaceView src,
  int dst_x,
  int dst_y,
  std::uint8_t transparent_key
) noexcept {
  BlitTransparent(src, src.Bounds(), dst_x, dst_y, transparent_key);
}

void Blitter::BlitTransparent(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y,
  std::uint8_t transparent_key
) noexcept {
  ForEachClippedRow(
    src,
    src_rect,
    dst_x,
    dst_y,
    [transparent_key](
      std::span<const std::uint8_t> s,
      std::span<std::uint8_t> d
    ) {
      for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != transparent_key) {
          d[i] = s[i];
        }
      }
    }
  );
}

void Blitter::BlitMasked(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y,
  std::uint8_t transparent_key,
  std::uint8_t and_mask,
  std::uint8_t or_mask
) noexcept {
  ForEachClippedRow(
    src,
    src_rect,
    dst_x,
    dst_y,
    [transparent_key,
      and_mask,
      or_mask](std::span<const std::uint8_t> s, std::span<std::uint8_t> d) {
      for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != transparent_key) {
          d[i] = static_cast<std::uint8_t>((s[i] & and_mask) | or_mask);
        }
      }
    }
  );
}

void Blitter::BlitSilhouette(
  SurfaceView src,
  Rect src_rect,
  int dst_x,
  int dst_y,
  std::uint8_t transparent_key,
  std::uint8_t fill_color
) noexcept {
  ForEachClippedRow(
    src,
    src_rect,
    dst_x,
    dst_y,
    [transparent_key,
      fill_color](std::span<const std::uint8_t> s, std::span<std::uint8_t> d) {
      for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != transparent_key) {
          d[i] = fill_color;
        }
      }
    }
  );
}

}  // namespace kellogg::engine
