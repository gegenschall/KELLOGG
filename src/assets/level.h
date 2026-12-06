#ifndef KELLOGG_ASSETS_LEVEL_H_
#define KELLOGG_ASSETS_LEVEL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kellogg::assets {

inline constexpr std::uint16_t kTileIndexMask = 0x01FFU;
inline constexpr std::uint16_t kTileFlagMask = 0xFE00U;
inline constexpr std::uint16_t kTileMetaBit = 0x0200U;
inline constexpr std::uint16_t kTilePlatformTurnaroundBit = 0x0800U;
inline constexpr std::uint16_t kTileCeilingBit = 0x1000U;
inline constexpr std::uint16_t kTileClimbableBit = 0x2000U;
inline constexpr std::uint16_t kTileWallBit = 0x4000U;

inline constexpr std::size_t kAreaSpawnCount = 32;
inline constexpr std::uint16_t kSpawnOffsetX = 32;
inline constexpr std::uint16_t kSpawnOffsetY = 48;

struct TileMap {
  std::uint16_t width = 0;
  std::uint16_t height = 0;
  std::vector<std::uint16_t> tiles;

  [[nodiscard]] bool InBounds(int x, int y) const noexcept {
    return x >= 0 && y >= 0 && x < static_cast<int>(width) &&
           y < static_cast<int>(height);
  }

  [[nodiscard]] std::uint16_t At(
    std::uint16_t x,
    std::uint16_t y
  ) const noexcept {
    return tiles[static_cast<std::size_t>(y) * width + x];
  }

  [[nodiscard]] std::uint16_t TryAt(int x, int y) const noexcept {
    if (!InBounds(x, y)) {
      return 0U;
    }

    return At(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y));
  }

  void SetWord(int x, int y, std::uint16_t word) noexcept {
    if (!InBounds(x, y)) {
      return;
    }

    tiles[static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)] =
      word;
  }

  // Updates the lower 9-bit tile slot while preserving map flag bits (0xFE00).
  void SetTileIndex(int x, int y, std::uint16_t slot) noexcept {
    if (!InBounds(x, y)) {
      return;
    }

    const std::size_t idx =
      static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
    tiles[idx] = static_cast<std::uint16_t>(
      (tiles[idx] & kTileFlagMask) | (slot & kTileIndexMask)
    );
  }
};

struct AreaSpawn {
  std::uint16_t raw_x = 0;
  std::uint16_t raw_y = 0;

  [[nodiscard]] std::uint16_t WorldX() const noexcept {
    return static_cast<std::uint16_t>(raw_x + kSpawnOffsetX);
  }

  [[nodiscard]] std::uint16_t WorldY() const noexcept {
    return static_cast<std::uint16_t>(raw_y + kSpawnOffsetY);
  }
};

struct AreaEntity {
  std::uint8_t type_id = 0;
  std::uint16_t x = 0;
  std::uint16_t y = 0;
};

struct AreaData {
  std::uint16_t grid_width = 0;
  std::uint16_t grid_height = 0;
  std::uint16_t water_y = 0;
  std::uint16_t vitamin_count = 0;
  std::uint16_t collectible_count = 0;
  std::array<AreaSpawn, kAreaSpawnCount> spawns{};
  std::vector<AreaEntity> entities;

  // World-space Y row where underwater tint begins, or std::nullopt when the
  // level has no water (water_y == 0).
  [[nodiscard]] std::optional<int> WaterLine() const noexcept {
    if (water_y == 0U) {
      return std::nullopt;
    }

    return static_cast<int>(water_y);
  }
};

[[nodiscard]] TileMap DecodeMap(std::span<const std::uint8_t> data);

[[nodiscard]] AreaData DecodeArea(
  std::span<const std::uint8_t> data,
  std::uint16_t map_width,
  std::uint16_t map_height
);

}  // namespace kellogg::assets

#endif
