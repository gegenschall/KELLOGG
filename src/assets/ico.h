#ifndef KELLOGG_ASSETS_ICO_H_
#define KELLOGG_ASSETS_ICO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kellogg::assets {

inline constexpr std::size_t kTileWidth = 16;
inline constexpr std::size_t kTileHeight = 16;
inline constexpr int kTilePx = static_cast<int>(kTileWidth);
inline constexpr int kTileHalfPx = kTilePx / 2;
inline constexpr std::size_t kTilePixelCount = kTileWidth * kTileHeight;

struct Tile {
  std::array<std::uint8_t, kTilePixelCount> pixels{};
};

struct TileSet {
  std::vector<Tile> tiles;
};

[[nodiscard]] TileSet DecodeIco(std::span<const std::uint8_t> data);

}  // namespace kellogg::assets

#endif
