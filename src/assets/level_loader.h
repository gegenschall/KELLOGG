#ifndef KELLOGG_ASSETS_LEVEL_LOADER_H_
#define KELLOGG_ASSETS_LEVEL_LOADER_H_

#include <optional>
#include <span>
#include <string_view>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {

struct CharacterAssetSpec {
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view srb_file;
  std::string_view cereal_prefix;
  std::string_view cereal_srb_file;
};

struct WorldAssetSpec {
  WorldId id = WorldId::kWorld1;
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view tileset_file;
  std::string_view animated_tileset_file;
};

[[nodiscard]] const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept;
[[nodiscard]] const WorldAssetSpec& WorldSpec(WorldId id) noexcept;

struct LevelAssets {
  WorldId world = WorldId::kWorld1;
  CharacterId character = CharacterId::kTony;
  BossId boss = BossId::kNone;
  TileMap map;
  AreaData area;
  TileBank tiles;
  SpriteSheet character_sprites;
  SpriteSheet cereal_sprites;
  SpriteSheet boss_sprites;
  Palette palette{};
};

[[nodiscard]] std::optional<WorldId> TryWorldFromStem(
  std::string_view stem
) noexcept;
[[nodiscard]] BossId BossForLevelStem(std::string_view stem) noexcept;
[[nodiscard]] std::string_view BossSrbFile(BossId boss) noexcept;
[[nodiscard]] bool LevelUsesBossSnake(std::string_view stem) noexcept;

[[nodiscard]] Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
);

[[nodiscard]] TileBank LoadTileBankForLevel(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character,
  bool include_snake = false
);

// Reloads only slots 400..426 when switching characters mid-level.
void LoadTileBankCharacterCollectibles(
  TileBank& bank,
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
);

// Loads a level's MAP, ARE, runtime TileBank (including W2SNAKE.ICO when
// LevelUsesBossSnake(stem) is true), character sprites, and gameplay palette.
// If world_override is empty, the world is derived from `stem` (e.g. "W2L7").
[[nodiscard]] LevelAssets LoadLevel(
  const FloppyArchive& archive,
  std::string_view stem,
  CharacterId character,
  std::optional<WorldId> world_override = std::nullopt
);

// Reloads the character-dependent subset of `level` (collectible tiles
// 400..426, character sprites, cereal sprites, and gameplay palette) when
// switching characters mid-level.
void ReloadLevelCharacter(
  LevelAssets& level,
  const FloppyArchive& archive,
  CharacterId next_character
);

// Validates that every listed level stem (MAP + ARE) plus all shared world
// tilesets, character sprites, cereal tilesets, boss-snake tiles, and gameplay
// palettes decode cleanly from the archive. Call once at boot so mid-game
// transitions never fail on corrupt data.
void ValidateLevelAssets(
  const FloppyArchive& archive,
  std::span<const std::string_view> level_stems
);

}  // namespace kellogg::assets

#endif
