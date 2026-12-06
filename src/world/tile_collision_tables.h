#ifndef KELLOGG_WORLD_TILE_COLLISION_TABLES_H_
#define KELLOGG_WORLD_TILE_COLLISION_TABLES_H_

#include <array>
#include <cstdint>
#include <span>

#include "assets/asset_types.h"
#include "assets/tile_bank.h"

namespace kellogg::world::detail {

using TileFlagTable = std::array<std::uint16_t, assets::TileBank::kSlotCount>;

// Builds the 500-entry per-world TileProp flag & slope lookup table.
[[nodiscard]] TileFlagTable BuildTileFlagTable(assets::WorldId world) noexcept;

// Returns the hardcoded deadly spike tile indices for a world (FUN_1010_444b).
[[nodiscard]] std::span<const std::uint16_t> SpikeTilesForWorld(
  assets::WorldId world
) noexcept;

}  // namespace kellogg::world::detail

#endif
