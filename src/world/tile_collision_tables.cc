#include "world/tile_collision_tables.h"

#include <array>
#include <cstdint>
#include <span>

#include "assets/asset_types.h"
#include "world/tile_collision.h"

namespace kellogg::world::detail {
namespace {

struct TileRange {
  std::uint16_t first = 0;
  std::uint16_t last = 0;
};

// Hardcoded spike tile IDs (FUN_1010_444b).
constexpr std::array<std::uint16_t, 1> kWorld1Spikes = {0x00B1U};
constexpr std::array<std::uint16_t, 3> kWorld2Spikes = {
  0x003FU,
  0x0067U,
  0x0068U,
};
constexpr std::array<std::uint16_t, 1> kWorld3Spikes = {0x0156U};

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
  TileFlagTable& table,
  std::uint16_t id,
  std::uint16_t flag
) noexcept {
  if (id < table.size()) {
    table[id] = static_cast<std::uint16_t>(table[id] | flag);
  }
}

void FillRanges(
  TileFlagTable& table,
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
  TileFlagTable& table,
  std::span<const std::uint16_t> indices,
  std::uint16_t flag
) noexcept {
  for (const std::uint16_t id : indices) {
    SetFlag(table, id, flag);
  }
}

}  // namespace

TileFlagTable BuildTileFlagTable(assets::WorldId world) noexcept {
  TileFlagTable flags{};
  FillRanges(flags, kCommonTopHalf, kSolidTopHalf);
  FillIndices(flags, kCommonSlopeUpLower, kSlopeUpLower);
  FillIndices(flags, kCommonSlopeUpUpper, kSlopeUpUpper);
  FillIndices(flags, kCommonSlopeDownUpper, kSlopeDownUpper);
  FillIndices(flags, kCommonSlopeDownLower, kSlopeDownLower);

  switch (world) {
    case assets::WorldId::kWorld1:
      FillRanges(flags, kWorld1TopHalf, kSolidTopHalf);
      FillIndices(flags, kWorld1SlopeUpLower, kSlopeUpLower);
      FillIndices(flags, kWorld1SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags, kWorld1SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags, kWorld1SlopeDownLower, kSlopeDownLower);
      break;

    case assets::WorldId::kWorld2:
      FillRanges(flags, kWorld2BottomHalf, kSolidBottomHalf);
      FillRanges(flags, kWorld2TopHalf, kSolidTopHalf);
      FillRanges(flags, kWorld2FullSolid, kSolidFull);
      FillIndices(flags, kWorld2SlopeUpLower, kSlopeUpLower);
      FillIndices(flags, kWorld2SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags, kWorld2SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags, kWorld2SlopeDownLower, kSlopeDownLower);
      break;

    case assets::WorldId::kWorld3:
      FillRanges(flags, kWorld3TopHalf, kSolidTopHalf);
      FillIndices(flags, kWorld3SlopeUpLower, kSlopeUpLower);
      FillIndices(flags, kWorld3SlopeUpUpper, kSlopeUpUpper);
      FillIndices(flags, kWorld3SlopeDownUpper, kSlopeDownUpper);
      FillIndices(flags, kWorld3SlopeDownLower, kSlopeDownLower);
      break;
  }

  return flags;
}

std::span<const std::uint16_t> SpikeTilesForWorld(
  assets::WorldId world
) noexcept {
  switch (world) {
    case assets::WorldId::kWorld1:
      return kWorld1Spikes;
    case assets::WorldId::kWorld2:
      return kWorld2Spikes;
    case assets::WorldId::kWorld3:
      return kWorld3Spikes;
  }

  return {};
}

}  // namespace kellogg::world::detail
