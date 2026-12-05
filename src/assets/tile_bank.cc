#include "assets/tile_bank.h"

#include <cstddef>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"

namespace kellogg::assets {

TileBank TileBank::LoadForLevel(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character,
  bool include_snake
) {
  TileBank bank;
  bank.LoadWorld(archive, world);
  bank.LoadCharacterCollectibles(archive, world, character);
  if (include_snake) {
    bank.LoadBossSnake(archive);
  }

  return bank;
}

void TileBank::LoadWorld(const FloppyArchive& archive, WorldId world) {
  present_.fill(false);
  const auto& spec = WorldSpec(world);
  CopyRange(DecodeIco(archive.Require(spec.tileset_file)), kWorldBaseSlot);
  CopyRange(
    DecodeIco(archive.Require(spec.animated_tileset_file)),
    kAnimatedBaseSlot
  );
}

void TileBank::LoadCharacterCollectibles(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  ClearRange(kCerealBaseSlot, kCerealSlotCount);
  const auto file = CharacterCerealTilesetFile(character, world);
  CopyRange(DecodeIco(archive.Require(file)), kCerealBaseSlot);
}

void TileBank::LoadBossSnake(const FloppyArchive& archive) {
  ClearRange(kSnakeBaseSlot, kSnakeSlotCount);
  CopyRange(DecodeIco(archive.Require("W2SNAKE.ICO")), kSnakeBaseSlot);
}

void TileBank::CopyRange(
  const TileSet& tileset,
  std::size_t base_slot
) noexcept {
  for (std::size_t i = 0; i < tileset.tiles.size(); ++i) {
    const std::size_t slot = base_slot + i;
    if (slot >= kSlotCount) {
      break;
    }

    tiles_[slot] = tileset.tiles[i];
    present_[slot] = true;
  }
}

void TileBank::ClearRange(std::size_t base_slot, std::size_t count) noexcept {
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t slot = base_slot + i;
    if (slot >= kSlotCount) {
      break;
    }

    present_[slot] = false;
  }
}

}  // namespace kellogg::assets
