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

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kTileHalfPx = kTilePx / 2;
constexpr int kTileLocalMask = kTilePx - 1;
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

// World 1 (FUN_1010_06a0)
constexpr std::array<TileRange, 17> kWorld1TopHalf = {{
  {0x005U, 0x007U},
  {0x010U, 0x012U},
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
  {0x1ABU, 0x1B0U},
  {0x1B2U, 0x1B7U},
  {0x1B9U, 0x1BEU},
}};
constexpr std::array<std::uint16_t, 3> kWorld1SlopeUpLower = {
  0x008U,
  0x00CU,
  0x01AU,
};
constexpr std::array<std::uint16_t, 3> kWorld1SlopeUpUpper = {
  0x009U,
  0x00DU,
  0x01BU,
};
constexpr std::array<std::uint16_t, 3> kWorld1SlopeDownUpper = {
  0x00AU,
  0x00EU,
  0x018U,
};
constexpr std::array<std::uint16_t, 3> kWorld1SlopeDownLower = {
  0x00BU,
  0x00FU,
  0x019U,
};

// World 2 (FUN_1010_0aa3)
constexpr std::array<TileRange, 6> kWorld2BottomHalf = {{
  {0x070U, 0x073U},
  {0x095U, 0x09EU},
  {0x11EU, 0x11FU},
  {0x1CCU, 0x1CCU},
  {0x1CFU, 0x1CFU},
  {0x1D5U, 0x1D5U},
}};
constexpr std::array<TileRange, 10> kWorld2TopHalf = {{
  {0x005U, 0x007U},
  {0x010U, 0x012U},
  {0x014U, 0x01FU},
  {0x028U, 0x02FU},
  {0x05CU, 0x05FU},
  {0x082U, 0x082U},
  {0x189U, 0x18FU},
  {0x1ABU, 0x1B0U},
  {0x1B2U, 0x1B7U},
  {0x1B9U, 0x1BEU},
}};
constexpr std::array<TileRange, 3> kWorld2FullSolid = {{
  {0x106U, 0x107U},
  {0x10EU, 0x10FU},
  {0x168U, 0x16BU},
}};
constexpr std::array<std::uint16_t, 11> kWorld2SlopeUpLower = {
  0x008U,
  0x00CU,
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
constexpr std::array<std::uint16_t, 9> kWorld2SlopeUpUpper = {
  0x009U,
  0x00DU,
  0x021U,
  0x035U,
  0x057U,
  0x059U,
  0x080U,
  0x0A3U,
  0x120U,
};
constexpr std::array<std::uint16_t, 9> kWorld2SlopeDownUpper = {
  0x00AU,
  0x00EU,
  0x022U,
  0x036U,
  0x054U,
  0x05AU,
  0x07FU,
  0x0CCU,
  0x11DU,
};
constexpr std::array<std::uint16_t, 11> kWorld2SlopeDownLower = {
  0x00BU,
  0x00FU,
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
constexpr std::array<TileRange, 15> kWorld3TopHalf = {{
  {0x005U, 0x007U},
  {0x010U, 0x012U},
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
  {0x1ABU, 0x1B0U},
  {0x1B2U, 0x1B7U},
  {0x1B9U, 0x1BEU},
}};
constexpr std::array<std::uint16_t, 5> kWorld3SlopeUpLower = {
  0x008U,
  0x00CU,
  0x01AU,
  0x111U,
  0x12CU,
};
constexpr std::array<std::uint16_t, 5> kWorld3SlopeUpUpper = {
  0x009U,
  0x00DU,
  0x01BU,
  0x112U,
  0x12DU,
};
constexpr std::array<std::uint16_t, 5> kWorld3SlopeDownUpper = {
  0x00AU,
  0x00EU,
  0x018U,
  0x0E9U,
  0x168U,
};
constexpr std::array<std::uint16_t, 5> kWorld3SlopeDownLower = {
  0x00BU,
  0x00FU,
  0x019U,
  0x0EAU,
  0x169U,
};

void FillRanges(
  std::array<std::uint16_t, assets::TileBank::kSlotCount>& table,
  std::span<const TileRange> ranges,
  std::uint16_t flag
) noexcept {
  for (const TileRange& r : ranges) {
    for (std::uint16_t id = r.first; id <= r.last; ++id) {
      if (id < table.size()) {
        table[id] = static_cast<std::uint16_t>(table[id] | flag);
      }
    }
  }
}

void FillIndices(
  std::array<std::uint16_t, assets::TileBank::kSlotCount>& table,
  std::span<const std::uint16_t> indices,
  std::uint16_t flag
) noexcept {
  for (const std::uint16_t id : indices) {
    if (id < table.size()) {
      table[id] = static_cast<std::uint16_t>(table[id] | flag);
    }
  }
}

}  // namespace

TileCollision::TileCollision(assets::WorldId world) noexcept : world_(world) {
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
  if (
    tx < 0 || ty < 0 || tx >= static_cast<int>(map.width) ||
    ty >= static_cast<int>(map.height)
  ) {
    return 0U;
  }

  return map.At(static_cast<std::uint16_t>(tx), static_cast<std::uint16_t>(ty));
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
    RawWordAtTile(map, world_x / kTilePx, world_y / kTilePx) &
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
  if (local_y < kTileHalfPx) {
    bit = local_x < kTileHalfPx ? kQuadTopLeft : kQuadTopRight;
  } else {
    bit = local_x < kTileHalfPx ? kQuadBottomLeft : kQuadBottomRight;
  }

  return (quad_mask & bit) != 0U;
}

std::optional<int> TileCollision::SlopeSurfaceYAt(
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

  const int tile_top = (world_y / kTilePx) * kTilePx;
  const int local_x = world_x & kTileLocalMask;
  const int inv_x = kTileLocalMask - local_x;

  switch (slope) {
    case kSlopeUpLower:
      return tile_top + kTileHalfPx + (inv_x >> kSlopeShift);
    case kSlopeUpUpper:
      return tile_top + (inv_x >> kSlopeShift);
    case kSlopeDownUpper:
      return tile_top + (local_x >> kSlopeShift);
    case kSlopeDownLower:
      return tile_top + kTileHalfPx + (local_x >> kSlopeShift);
    default:
      return std::nullopt;
  }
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

  const int tx = world_x / kTilePx;
  if (tx >= static_cast<int>(map.width)) {
    return true;
  }

  return (RawWordAtTile(map, tx, world_y / kTilePx) & assets::kTileWallBit) !=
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

  if (world_x < 0) {
    return false;
  }

  return (RawWordAtTile(map, world_x / kTilePx, world_y / kTilePx) &
           assets::kTileCeilingBit) != 0U;
}

bool TileCollision::IsClimbableAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0 || world_y < 0) {
    return false;
  }

  return (RawWordAtTile(map, world_x / kTilePx, world_y / kTilePx) &
           assets::kTileClimbableBit) != 0U;
}

bool TileCollision::IsPlatformTurnaroundAt(
  const assets::TileMap& map,
  int world_x,
  int world_y
) const noexcept {
  if (world_x < 0 || world_y < 0) {
    return false;
  }

  return (RawWordAtTile(map, world_x / kTilePx, world_y / kTilePx) &
           assets::kTilePlatformTurnaroundBit) != 0U;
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
  return (RawWordAtTile(map, tx, ty) & assets::kTileMetaBit) != 0U;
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
