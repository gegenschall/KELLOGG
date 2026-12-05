#include "engine/framebuffer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace kellogg::engine {
namespace {

constexpr int kMaxDimension = 4096;
constexpr unsigned kGreenShift = 8U;
constexpr unsigned kBlueShift = 16U;
constexpr unsigned kAlphaShift = 24U;

std::uint32_t PackAbgr8888(RgbaColor color) noexcept {
  return static_cast<std::uint32_t>(color.r) |
         (static_cast<std::uint32_t>(color.g) << kGreenShift) |
         (static_cast<std::uint32_t>(color.b) << kBlueShift) |
         (static_cast<std::uint32_t>(color.a) << kAlphaShift);
}

}  // namespace

Framebuffer::Framebuffer(int width, int height) {
  Resize(width, height);
}

void Framebuffer::Resize(int width, int height) {
  if (
    width <= 0 || height <= 0 || width > kMaxDimension || height > kMaxDimension
  ) {
    throw std::invalid_argument("Framebuffer dimensions out of range");
  }

  width_ = width;
  height_ = height;
  pixels_.assign(
    static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
    0
  );
}

void Framebuffer::Clear(std::uint8_t color) noexcept {
  std::fill(pixels_.begin(), pixels_.end(), color);
}

void Framebuffer::ResolveAbgr8888(
  const RgbaPalette& palette,
  std::span<std::uint32_t> dst
) const {
  if (dst.size() < pixels_.size()) {
    throw std::invalid_argument("Destination RGBA buffer too small");
  }

  std::array<std::uint32_t, kIndexedPaletteSize> packed{};
  for (std::size_t i = 0; i < kIndexedPaletteSize; ++i) {
    packed[i] = PackAbgr8888(palette[i]);
  }

  for (std::size_t i = 0; i < pixels_.size(); ++i) {
    dst[i] = packed[pixels_[i]];
  }
}

}  // namespace kellogg::engine
