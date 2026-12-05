#ifndef KELLOGG_ENGINE_FRAMEBUFFER_H_
#define KELLOGG_ENGINE_FRAMEBUFFER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kellogg::engine {

inline constexpr int kLogicalWidth = 320;
inline constexpr int kLogicalHeight = 200;
inline constexpr int kPlayfieldHeight = 176;
inline constexpr std::size_t kIndexedPaletteSize = 256;
inline constexpr std::uint8_t kOpaqueAlpha = 255;

struct RgbaColor {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;
  std::uint8_t a = kOpaqueAlpha;

  bool operator==(const RgbaColor&) const = default;
};

using RgbaPalette = std::array<RgbaColor, kIndexedPaletteSize>;

class Framebuffer {
 public:
  explicit Framebuffer(int width = kLogicalWidth, int height = kLogicalHeight);

  [[nodiscard]] int Width() const noexcept {
    return width_;
  }

  [[nodiscard]] int Height() const noexcept {
    return height_;
  }

  [[nodiscard]] std::span<const std::uint8_t> Pixels() const noexcept {
    return pixels_;
  }

  [[nodiscard]] std::span<std::uint8_t> MutablePixels() noexcept {
    return pixels_;
  }

  void Resize(int width, int height);
  void Clear(std::uint8_t color) noexcept;

  // Resolves indexed pixels into packed 32-bit ABGR8888 (R in LSB, A in MSB),
  // matching SDL_PIXELFORMAT_ABGR8888 on any host endianness.
  void ResolveAbgr8888(
    const RgbaPalette& palette,
    std::span<std::uint32_t> dst
  ) const;

 private:
  int width_ = 0;
  int height_ = 0;
  std::vector<std::uint8_t> pixels_;
};

}  // namespace kellogg::engine

#endif
