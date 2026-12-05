#ifndef KELLOGG_WORLD_TILE_COLLISION_H_
#define KELLOGG_WORLD_TILE_COLLISION_H_

#include <array>
#include <cstdint>
#include <optional>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/tile_bank.h"

namespace kellogg::world {

// TileProp.flags bitfield (Data6:0xb58c, FUN_1010_4b4f / 1010:61d9..629f).
inline constexpr std::uint16_t kTileQuadMask = 0x000FU;
inline constexpr std::uint16_t kQuadTopLeft = 0x0008U;
inline constexpr std::uint16_t kQuadTopRight = 0x0004U;
inline constexpr std::uint16_t kQuadBottomLeft = 0x0001U;
inline constexpr std::uint16_t kQuadBottomRight = 0x0002U;
inline constexpr std::uint16_t kSolidTopHalf = 0x000CU;
inline constexpr std::uint16_t kSolidBottomHalf = 0x0003U;
inline constexpr std::uint16_t kSolidFull = 0x000FU;

inline constexpr std::uint16_t kTileSlopeMask = 0x0070U;
inline constexpr std::uint16_t kSlopeUpLower = 0x0010U;    // '/' lower half
inline constexpr std::uint16_t kSlopeUpUpper = 0x0050U;    // '/' upper half
inline constexpr std::uint16_t kSlopeDownUpper = 0x0070U;  // '\' upper half
inline constexpr std::uint16_t kSlopeDownLower = 0x0030U;  // '\' lower half

inline constexpr std::uint16_t kHintBlockTileId = 0x0069U;
inline constexpr std::uint16_t kHiddenBlockFirst = 5U;
inline constexpr std::uint16_t kHiddenBlockLast = 7U;
inline constexpr std::uint16_t kCrumbleBlockFirst = 16U;
inline constexpr std::uint16_t kCrumbleBlockLast = 18U;

struct SlopeHit {
  int surface_y = 0;
  int dir = 0;  // +1 = '/' slope, -1 = '\' slope
};

// Per-world 500-entry tile collision & slope property table.
class TileCollision {
 public:
  explicit TileCollision(assets::WorldId world) noexcept;

  [[nodiscard]] assets::WorldId World() const noexcept {
    return world_;
  }

  [[nodiscard]] std::uint16_t FlagsForTile(
    std::uint16_t tile_index
  ) const noexcept;

  [[nodiscard]] std::uint16_t RawWordAtTile(
    const assets::TileMap& map,
    int tx,
    int ty
  ) const noexcept;

  [[nodiscard]] std::uint16_t TileIndexAtPixel(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  [[nodiscard]] std::uint16_t FlagsAtPixel(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  // Tests 8x8 sub-tile quadrant solidity at a world pixel (FUN_1010_4b4f).
  [[nodiscard]] bool IsSolidFloorAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  // Returns exact surface Y and slope direction (+1 '/', -1 '\') if the tile
  // at (world_x, world_y) is a 1:2 slope; otherwise std::nullopt.
  [[nodiscard]] std::optional<SlopeHit> SlopeAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  // Returns exact surface Y in world pixels if the tile at (world_x, world_y)
  // is a 1:2 slope; otherwise std::nullopt.
  [[nodiscard]] std::optional<int> SlopeSurfaceYAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  // Map-word flag queries (bits 9..14).
  [[nodiscard]] bool IsWallAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  [[nodiscard]] bool IsCeilingAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  [[nodiscard]] bool IsClimbableAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  [[nodiscard]] bool IsPlatformTurnaroundAt(
    const assets::TileMap& map,
    int world_x,
    int world_y
  ) const noexcept;

  // Reads a 5-bit MSB-first metadata value from bit 9 (0x0200) across tiles
  // (tx..tx+4, ty) — used by doors, secret warps, and '?' hint blocks.
  [[nodiscard]] std::uint8_t ReadMeta5(
    const assets::TileMap& map,
    int tx,
    int ty
  ) const noexcept;

  [[nodiscard]] bool ReadMetaBit(
    const assets::TileMap& map,
    int tx,
    int ty
  ) const noexcept;

  // Hardcoded per-world deadly spike tiles (FUN_1010_444b).
  [[nodiscard]] bool IsSpikeTile(std::uint16_t tile_index) const noexcept;

  [[nodiscard]] static bool IsHiddenBlockTile(
    std::uint16_t tile_index
  ) noexcept {
    return tile_index >= kHiddenBlockFirst && tile_index <= kHiddenBlockLast;
  }

  [[nodiscard]] static bool IsCrumbleBlockTile(
    std::uint16_t tile_index
  ) noexcept {
    return tile_index >= kCrumbleBlockFirst && tile_index <= kCrumbleBlockLast;
  }

  [[nodiscard]] static bool IsHintBlockTile(std::uint16_t tile_index) noexcept {
    return tile_index == kHintBlockTileId;
  }

 private:
  assets::WorldId world_ = assets::WorldId::kWorld1;
  std::array<std::uint16_t, assets::TileBank::kSlotCount> flags_{};
};

}  // namespace kellogg::world

#endif
