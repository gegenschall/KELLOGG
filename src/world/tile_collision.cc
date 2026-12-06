#include "world/tile_collision.h"

#include <cstdint>
#include <optional>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "world/tile_collision_tables.h"

namespace kellogg::world {
namespace {

constexpr int kTileLocalMask = assets::kTilePx - 1;
constexpr int kSlopeShift = 1;
constexpr int kMetaBitCount = 5;

bool HasFlagBitAtPixel(
  const assets::TileMap& map,
  int world_x,
  int world_y,
  std::uint16_t bit
) noexcept {
  if (world_x < 0 || world_y < 0) {
    return false;
  }

  return (map.TryAt(world_x / assets::kTilePx, world_y / assets::kTilePx) &
           bit) != 0U;
}

}  // namespace

TileCollision::TileCollision(assets::WorldId world) noexcept
    : world_(world), flags_(detail::BuildTileFlagTable(world)) {}

std::uint16_t TileCollision::FlagsForTile(
  std::uint16_t tile_index
) const noexcept {
  if (tile_index >= flags_.size()) {
    return 0U;
  }

  return flags_[tile_index];
}

std::uint16_t TileCollision::RawWordAtTile(
  const assets::TileMap& map,
  int tx,
  int ty
) const noexcept {
  return map.TryAt(tx, ty);
}

std::uint16_t TileCollision::TileIndexAtPixel(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0 || world_y < 0) {
    return 0U;
  }

  return static_cast<std::uint16_t>(
    map.TryAt(world_x / assets::kTilePx, world_y / assets::kTilePx) &
    assets::kTileIndexMask
  );
}

std::uint16_t TileCollision::FlagsAtPixel(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  return FlagsForTile(TileIndexAtPixel(map, world_x, world_y));
}

bool TileCollision::IsSolidFloorAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0 || world_y < 0) {
    return false;
  }

  const std::uint16_t tile_flags = FlagsAtPixel(map, world_x, world_y);
  const std::uint16_t quad_mask = tile_flags & kTileQuadMask;
  if (quad_mask == 0U) {
    return false;
  }

  const int local_x = world_x & kTileLocalMask;
  const int local_y = world_y & kTileLocalMask;
  std::uint16_t bit = 0U;
  if (local_y < assets::kTileHalfPx) {
    bit = local_x < assets::kTileHalfPx ? kQuadTopLeft : kQuadTopRight;
  } else {
    bit = local_x < assets::kTileHalfPx ? kQuadBottomLeft : kQuadBottomRight;
  }

  return (quad_mask & bit) != 0U;
}

std::optional<SlopeHit> TileCollision::SlopeAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0 || world_y < 0) {
    return std::nullopt;
  }

  const std::uint16_t slope =
    FlagsAtPixel(map, world_x, world_y) & kTileSlopeMask;
  if (slope == 0U) {
    return std::nullopt;
  }

  const int tile_top = (world_y / assets::kTilePx) * assets::kTilePx;
  const int local_x = world_x & kTileLocalMask;
  const int inv_x = kTileLocalMask - local_x;

  switch (slope) {
    case kSlopeUpLower:
      return SlopeHit{
        .surface_y = tile_top + assets::kTileHalfPx + (inv_x >> kSlopeShift),
        .dir = 1,
      };
    case kSlopeUpUpper:
      return SlopeHit{
        .surface_y = tile_top + (inv_x >> kSlopeShift),
        .dir = 1,
      };
    case kSlopeDownUpper:
      return SlopeHit{
        .surface_y = tile_top + (local_x >> kSlopeShift),
        .dir = -1,
      };
    case kSlopeDownLower:
      return SlopeHit{
        .surface_y = tile_top + assets::kTileHalfPx + (local_x >> kSlopeShift),
        .dir = -1,
      };
    default:
      return std::nullopt;
  }
}

std::optional<int> TileCollision::SlopeSurfaceYAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  const auto hit = SlopeAt(map, world_x, world_y);
  return hit.has_value() ? std::optional<int>{hit->surface_y} : std::nullopt;
}

bool TileCollision::IsWallAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0) {
    return true;
  }

  if (world_y < 0) {
    return false;
  }

  const int tx = world_x / assets::kTilePx;
  if (tx >= static_cast<int>(map.width)) {
    return true;
  }

  return (map.TryAt(tx, world_y / assets::kTilePx) & assets::kTileWallBit) !=
         0U;
}

bool TileCollision::IsCeilingAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_y < 0) {
    return true;
  }

  return HasFlagBitAtPixel(map, world_x, world_y, assets::kTileCeilingBit);
}

bool TileCollision::IsClimbableAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  return HasFlagBitAtPixel(map, world_x, world_y, assets::kTileClimbableBit);
}

bool TileCollision::IsPlatformTurnaroundAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  return HasFlagBitAtPixel(
    map,
    world_x,
    world_y,
    assets::kTilePlatformTurnaroundBit
  );
}

std::uint8_t TileCollision::ReadMeta5(
  const assets::TileMap& map,
  int tx,
  int ty
) const noexcept {
  std::uint8_t value = 0U;
  for (int i = 0; i < kMetaBitCount; ++i) {
    value = static_cast<std::uint8_t>(value << 1U);
    if (ReadMetaBit(map, tx + i, ty)) {
      value = static_cast<std::uint8_t>(value | 1U);
    }
  }

  return value;
}

bool TileCollision::ReadMetaBit(
  const assets::TileMap& map,
  int tx,
  int ty
) const noexcept {
  return (map.TryAt(tx, ty) & assets::kTileMetaBit) != 0U;
}

bool TileCollision::IsSpikeTile(std::uint16_t tile_index) const noexcept {
  for (const std::uint16_t spike_id : detail::SpikeTilesForWorld(world_)) {
    if (tile_index == spike_id) {
      return true;
    }
  }

  return false;
}

}  // namespace kellogg::world
