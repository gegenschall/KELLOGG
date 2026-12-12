#include "assets/tile_bank.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

#include "assets/ico.h"

namespace kellogg::assets {

void TileBank::SetWorldTiles(
  std::span<const Tile> world_tiles,
  std::span<const Tile> animated_tiles
) {
  std::ranges::fill(present_, std::uint8_t{0});
  CopyRange(world_tiles, kWorldBaseSlot, kWorldSlotCount);
  CopyRange(animated_tiles, kAnimatedBaseSlot, kAnimatedSlotCount);
}

void TileBank::SetCharacterCollectibles(std::span<const Tile> cereal_tiles) {
  SetRange(cereal_tiles, kCerealBaseSlot, kCerealSlotCount);
}

void TileBank::SetBossSnake(std::span<const Tile> snake_tiles) {
  SetRange(snake_tiles, kSnakeBaseSlot, kSnakeSlotCount);
}

void TileBank::SetRange(
  std::span<const Tile> tiles,
  std::size_t base_slot,
  std::size_t capacity
) {
  ClearRange(base_slot, capacity);
  CopyRange(tiles, base_slot, capacity);
}

void TileBank::EnsureAllocated() {
  if (tiles_.size() < kSlotCount) {
    tiles_.resize(kSlotCount);
  }

  if (present_.size() < kSlotCount) {
    present_.resize(kSlotCount, std::uint8_t{0});
  }
}

void TileBank::CopyRange(
  std::span<const Tile> tiles,
  std::size_t base_slot,
  std::size_t capacity
) {
  if (tiles.size() > capacity || base_slot > kSlotCount - tiles.size()) {
    throw std::runtime_error("ICO tileset exceeds tile bank range capacity");
  }

  if (tiles.empty()) {
    return;
  }

  EnsureAllocated();
  std::ranges::copy(
    tiles,
    tiles_.begin() + static_cast<std::ptrdiff_t>(base_slot)
  );
  std::fill_n(
    present_.begin() + static_cast<std::ptrdiff_t>(base_slot),
    tiles.size(),
    std::uint8_t{1}
  );
}

void TileBank::ClearRange(std::size_t base_slot, std::size_t count) noexcept {
  if (base_slot >= present_.size()) {
    return;
  }

  const std::size_t clear_count = std::min(count, present_.size() - base_slot);
  std::fill_n(
    present_.begin() + static_cast<std::ptrdiff_t>(base_slot),
    clear_count,
    std::uint8_t{0}
  );
}

}  // namespace kellogg::assets
