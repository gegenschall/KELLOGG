#include "world/tile_collision.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/tile_bank.h"

namespace kellogg::world {
namespace {

struct TileRange {
  std::uint16_t first = 0;
  std::uint16_t last = 0;
};

constexpr int kTileLocalMask = assets::kTilePx - 1;
constexpr int kSlopeShift = 1;
constexpr int kMetaBitCount = 5;

// Hardcoded spike tile IDs (FUN_1010_444b).
constexpr std::uint16_t kWorld1Spike = 0x00B1U;
constexpr std::array<std::uint16_t, 3> kWorld2Spikes = {
  0x003FU,
  0x0067U,
  0x0068U,
};
constexpr std::uint16_t kWorld3Spike = 0x0156U;

// Shared top-half and slope tiles common to Worlds 1–3.
constexpr std::array<TileRange, 5> kCommonTopHalf = {{
  {kHiddenBlockFirst, kHiddenBlockLast},
  {kCrumbleBlockFirst, kCrumbleBlockLast},
  {0x1ABU, 0x1B0U},
  {0x1B2U, 0x1B7U},
  {0x1B9U, 0x1BEU},
}};
constexpr std::array<std::uint16_t, 2> kCommonSlopeUpLower = {0x008U, 0x00CU};
constexpr std::array<std::uint16_t, 2> kCommonSlopeUpUpper = {0x009U, 0x00DU};
constexpr std::array<std::uint16_t, 2> kCommonSlopeDownUpper = {0x00AU, 0x00EU};
constexpr std::array<std::uint16_t, 2> kCommonSlopeDownLower = {0x00BU, 0x00FU};

// World 1 (FUN_1010_06a0)
constexpr std::array<TileRange, 12> kWorld1TopHalf = {{
  {0x014U, 0x017U},
  {0x01CU, 0x027U},
  {0x02CU, 0x02FU},
  {0x034U, 0x037U},
  {0x04DU, 0x04EU},
  {0x054U, 0x055U},
  {0x05CU, 0x05DU},
  {0x067U, 0x068U},
  {0x070U, 0x072U},
  {0x091U, 0x098U},
  {0x09AU, 0x09FU},
  {0x100U, 0x101U},
}};
constexpr std::array<std::uint16_t, 1> kWorld1SlopeUpLower = {0x01AU};
constexpr std::array<std::uint16_t, 1> kWorld1SlopeUpUpper = {0x01BU};
constexpr std::array<std::uint16_t, 1> kWorld1SlopeDownUpper = {0x018U};
constexpr std::array<std::uint16_t, 1> kWorld1SlopeDownLower = {0x019U};

// World 2 (FUN_1010_0aa3)
constexpr std::array<TileRange, 6> kWorld2BottomHalf = {{
  {0x070U, 0x073U},
  {0x095U, 0x09EU},
  {0x11EU, 0x11FU},
  {0x1CCU, 0x1CCU},
  {0x1CFU, 0x1CFU},
  {0x1D5U, 0x1D5U},
}};
constexpr std::array<TileRange, 5> kWorld2TopHalf = {{
  {0x014U, 0x01FU},
  {0x028U, 0x02FU},
  {0x05CU, 0x05FU},
  {0x082U, 0x082U},
  {0x189U, 0x18FU},
}};
constexpr std::array<TileRange, 3> kWorld2FullSolid = {{
  {0x106U, 0x107U},
  {0x10EU, 0x10FU},
  {0x168U, 0x16BU},
}};
constexpr std::array<std::uint16_t, 9> kWorld2SlopeUpLower = {
  0x020U,
  0x034U,
  0x056U,
  0x058U,
  0x06DU,
  0x090U,
  0x091U,
  0x092U,
  0x10DU,
};
constexpr std::array<std::uint16_t, 7> kWorld2SlopeUpUpper = {
  0x021U,
  0x035U,
  0x057U,
  0x059U,
  0x080U,
  0x0A3U,
  0x120U,
};
constexpr std::array<std::uint16_t, 7> kWorld2SlopeDownUpper = {
  0x022U,
  0x036U,
  0x054U,
  0x05AU,
  0x07FU,
  0x0CCU,
  0x11DU,
};
constexpr std::array<std::uint16_t, 9> kWorld2SlopeDownLower = {
  0x023U,
  0x037U,
  0x055U,
  0x05BU,
  0x06AU,
  0x093U,
  0x094U,
  0x0B7U,
  0x108U,
};

// World 3 (FUN_1010_1198)
constexpr std::array<TileRange, 10> kWorld3TopHalf = {{
  {0x014U, 0x017U},
  {0x025U, 0x025U},
  {0x052U, 0x054U},
  {0x05CU, 0x05DU},
  {0x06AU, 0x06BU},
  {0x0E7U, 0x0E8U},
  {0x118U, 0x119U},
  {0x154U, 0x155U},
  {0x16AU, 0x16CU},
  {0x186U, 0x186U},
}};
constexpr std::array<std::uint16_t, 3> kWorld3SlopeUpLower = {
  0x01AU,
  0x111U,
  0x12CU,
};
constexpr std::array<std::uint16_t, 3> kWorld3SlopeUpUpper = {
  0x01BU,
  0x112U,
  0x12DU,
};
constexpr std::array<std::uint16_t, 3> kWorld3SlopeDownUpper = {
  0x018U,
  0x0E9U,
  0x168U,
};
constexpr std::array<std::uint16_t, 3> kWorld3SlopeDownLower = {
  0x019U,
  0x0EAU,
  0x169U,
};

void SetFlag(
  std::array<std::uint16_t, assets::TileBank::kSlotCount>& table,
  std::uint16_t id,
  std::uint16_t flag
) noexcept {
  if (id < table.size()) {
    table[id] = static_cast<std::uint16_t>(table[id] | flag);
  }
}

void FillRanges(
  std::array<std::uint16_t, assets::TileBank::kSlotCount>& table,
  std::span<const TileRange> ranges,
  std::uint16_t flag
) noexcept {
  for (const TileRange& r : ranges) {
    for (std::uint16_t id = r.first; id <= r.last; ++id) {
      SetFlag(table, id, flag);
    }
  }
}

void FillIndices(
  std::array<std::uint16_t, assets::TileBank::kSlotCount>& table,
  std::span<const std::uint16_t> indices,
  std::uint16_t flag
) noexcept {
  for (const std::uint16_t id : indices) {
    SetFlag(table, id, flag);
  }
}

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

TileCollision::TileCollision(assets::WorldId world) noexcept : world_(world) {
  FillRanges(flags_, kCommonTopHalf, kSolidTopHalf);
  FillIndices(flags_, kCommonSlopeUpLower, kSlopeUpLower);
  FillIndices(flags_, kCommonSlopeUpUpper, kSlopeUpUpper);
  FillIndices(flags_, kCommonSlopeDownUpper, kSlopeDownUpper);
  FillIndices(flags_, kCommonSlopeDownLower, kSlopeDownLower);

  switch (world_) {
    case assets::WorldId::kWorld1:
      FillRanges(flags_, kWorld1TopHalf, kSolidTopHalf);
      FillIndices(flags_, kWorld1SlopeUpLower, kSlopeUpLower);
      FillIndices(flags_, kWorld1SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags_, kWorld1SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags_, kWorld1SlopeDownLower, kSlopeDownLower);
      break;

    case assets::WorldId::kWorld2:
      FillRanges(flags_, kWorld2BottomHalf, kSolidBottomHalf);
      FillRanges(flags_, kWorld2TopHalf, kSolidTopHalf);
      FillRanges(flags_, kWorld2FullSolid, kSolidFull);
      FillIndices(flags_, kWorld2SlopeUpLower, kSlopeUpLower);
      FillIndices(flags_, kWorld2SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags_, kWorld2SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags_, kWorld2SlopeDownLower, kSlopeDownLower);
      break;

    case assets::WorldId::kWorld3:
      FillRanges(flags_, kWorld3TopHalf, kSolidTopHalf);
      FillIndices(flags_, kWorld3SlopeUpLower, kSlopeUpLower);
      FillIndices(flags_, kWorld3SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags_, kWorld3SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags_, kWorld3SlopeDownLower, kSlopeDownLower);
      break;
  }
}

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
  switch (world_) {
    case assets::WorldId::kWorld1:
      return tile_index == kWorld1Spike;
    case assets::WorldId::kWorld2:
      return tile_index == kWorld2Spikes[0] || tile_index == kWorld2Spikes[1] ||
             tile_index == kWorld2Spikes[2];
    case assets::WorldId::kWorld3:
      return tile_index == kWorld3Spike;
  }

  return false;
}

}  // namespace kellogg::world
