#ifndef KELLOGG_ASSETS_TILE_BANK_H_
#define KELLOGG_ASSETS_TILE_BANK_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/ico.h"

namespace kellogg::assets {

// 500-slot runtime tile bank (Data6:0xb590):
//   0..399:   world terrain (W1..W3.ICO)
//   400..426: active character cereal collectibles
//             ({FROS,SMAC,LOOP,COCO}_W*.ICO)
//   427..447: animated blocks (W*ANI.ICO)
//   460..491: World 2 boss snake tiles (W2SNAKE.ICO)
class TileBank {
 public:
  static constexpr std::size_t kSlotCount = 500;
  static constexpr std::size_t kWorldBaseSlot = 0;
  static constexpr std::size_t kWorldSlotCount = 400;
  static constexpr std::size_t kCerealBaseSlot = 400;
  static constexpr std::size_t kCerealSlotCount = 27;
  static constexpr std::size_t kAnimatedBaseSlot = 427;
  static constexpr std::size_t kAnimatedSlotCount = 33;
  static constexpr std::size_t kSnakeBaseSlot = 460;
  static constexpr std::size_t kSnakeSlotCount = 32;

  void Clear() noexcept;

  // Replaces the entire bank with world terrain (0..399) and animated blocks
  // (427..459).
  void SetWorldTiles(const TileSet& world_tiles, const TileSet& animated_tiles);

  // Replaces slots 400..426 with the active character's cereal collectibles.
  void SetCharacterCollectibles(const TileSet& cereal_tiles);

  // Replaces slots 460..491 with World 2 boss snake tiles.
  void SetBossSnake(const TileSet& snake_tiles);

  // Copies a tileset into [base_slot, base_slot + capacity), clearing unused
  // slots in that range.
  void SetRange(
    const TileSet& tileset,
    std::size_t base_slot,
    std::size_t capacity
  );

  [[nodiscard]] const Tile* At(std::size_t slot) const noexcept {
    if (slot >= present_.size() || present_[slot] == 0U) {
      return nullptr;
    }

    return &tiles_[slot];
  }

  [[nodiscard]] bool HasSlot(std::size_t slot) const noexcept {
    return slot < present_.size() && present_[slot] != 0U;
  }

  [[nodiscard]] std::size_t Size() const noexcept {
    return kSlotCount;
  }

 private:
  void EnsureAllocated();
  void CopyRange(
    const TileSet& tileset,
    std::size_t base_slot,
    std::size_t capacity
  );
  void ClearRange(std::size_t base_slot, std::size_t count) noexcept;

  std::vector<Tile> tiles_;
  std::vector<std::uint8_t> present_;
};

}  // namespace kellogg::assets

#endif
