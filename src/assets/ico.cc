#include "assets/ico.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace kellogg::assets {
namespace {

constexpr std::size_t kPlaneMask = 3;
constexpr std::size_t kPlaneStride = 4;
constexpr unsigned kPlaneShift = 2;

}  // namespace

std::vector<Tile> DecodeIco(std::span<const std::uint8_t> data) {
  if (data.empty() || (data.size() % kTilePixelCount) != 0U) {
    throw std::runtime_error(
      "ICO data size must be a positive multiple of 256"
    );
  }

  const std::size_t tile_count = data.size() / kTilePixelCount;
  std::vector<Tile> tiles(tile_count);

  for (std::size_t t = 0; t < tile_count; ++t) {
    const auto raw = data.subspan(t * kTilePixelCount, kTilePixelCount);
    Tile& tile = tiles[t];
    for (std::size_t y = 0; y < kTileHeight; ++y) {
      const std::size_t row_offset = y * kTileWidth;
      for (std::size_t x = 0; x < kTileWidth; ++x) {
        const std::size_t planar_offset =
          row_offset + (x & kPlaneMask) * kPlaneStride + (x >> kPlaneShift);
        tile.pixels[row_offset + x] = raw[planar_offset];
      }
    }
  }

  return tiles;
}

}  // namespace kellogg::assets
