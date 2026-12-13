#ifndef KELLOGG_ASSETS_PCC_H_
#define KELLOGG_ASSETS_PCC_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kellogg::assets {

inline constexpr std::size_t kPaletteSize = 256;

struct RgbColor {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;

  bool operator==(const RgbColor&) const = default;
};

struct VgaColor6 {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;

  bool operator==(const VgaColor6&) const = default;
};

using Palette = std::array<RgbColor, kPaletteSize>;
using VgaPalette6 = std::array<VgaColor6, kPaletteSize>;

struct PccImage {
  int width = 0;
  int height = 0;
  std::vector<std::uint8_t> pixels;
  VgaPalette6 palette6{};
  Palette palette{};
};

[[nodiscard]] RgbColor Vga6ToRgb8(VgaColor6 color) noexcept;
[[nodiscard]] Palette Vga6PaletteToRgb8(const VgaPalette6& palette6) noexcept;

[[nodiscard]] PccImage DecodePcc(std::span<const std::uint8_t> data);

// Extracts only the trailing 256-color 6-bit VGA palette from a PCX v5 / PCC
// file without RLE-decoding the pixel stream.
[[nodiscard]] VgaPalette6 DecodePccPalette6(std::span<const std::uint8_t> data);

inline constexpr std::size_t kPccQuadrantCount = 4;

// Stitches 4 equal-sized PCC quadrants (top-left, top-right, bottom-left,
// bottom-right) into one 2x2 image using quadrant 0's palette.
[[nodiscard]] PccImage StitchPccQuadrants(
  std::span<const PccImage, kPccQuadrantCount> quadrants
);

struct GameplayPaletteSources {
  const VgaPalette6& character;
  const VgaPalette6& ants;
  const VgaPalette6& world;
  const VgaPalette6& chocos;
  const VgaPalette6& gamebar;
};

[[nodiscard]] VgaPalette6 BuildGameplayPalette6(
  const GameplayPaletteSources& sources
) noexcept;

}  // namespace kellogg::assets

#endif
