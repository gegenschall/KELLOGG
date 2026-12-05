#ifndef KELLOGG_ASSETS_TILE_BANK_H_
#define KELLOGG_ASSETS_TILE_BANK_H_

#include <array>
#include <cstddef>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"

namespace kellogg::assets {

// 500-slot runtime tile bank (Data6:0xb590):
//   0..399:   world terrain (W1..W3.ICO)
//   400..426: active character cereal collectibles
//   ({FROS,SMAC,LOOP,COCO}_W*.ICO) 427..447: animated blocks (W*ANI.ICO)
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

  [[nodiscard]] static TileBank LoadForLevel(
    const FloppyArchive& archive,
    WorldId world,
    CharacterId character,
    bool include_snake = false
  );

  void LoadWorld(const FloppyArchive& archive, WorldId world);

  // Reloads only slots 400..426 when switching characters mid-level.
  void LoadCharacterCollectibles(
    const FloppyArchive& archive,
    WorldId world,
    CharacterId character
  );

  void LoadBossSnake(const FloppyArchive& archive);

  [[nodiscard]] const Tile* At(std::size_t slot) const noexcept {
    if (slot >= kSlotCount || !present_[slot]) {
      return nullptr;
    }

    return &tiles_[slot];
  }

  [[nodiscard]] bool HasSlot(std::size_t slot) const noexcept {
    return slot < kSlotCount && present_[slot];
  }

  [[nodiscard]] std::size_t Size() const noexcept {
    return kSlotCount;
  }

 private:
  void CopyRange(
    const TileSet& tileset,
    std::size_t base_slot,
    std::size_t capacity
  );
  void ClearRange(std::size_t base_slot, std::size_t count) noexcept;

  std::array<Tile, kSlotCount> tiles_{};
  std::array<bool, kSlotCount> present_{};
};

}  // namespace kellogg::assets

#endif
