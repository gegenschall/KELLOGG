#include "assets/level_loader.h"

#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {
namespace {

constexpr std::array<WorldId, kWorldCount> kAllWorlds = {
  WorldId::kWorld1,
  WorldId::kWorld2,
  WorldId::kWorld3,
};

constexpr std::array<CharacterId, kCharacterCount> kAllCharacters = {
  CharacterId::kTony,
  CharacterId::kSmacks,
  CharacterId::kToucan,
  CharacterId::kCoco,
};

std::pair<TileMap, AreaData> LoadMapAndArea(
  const FloppyArchive& archive,
  std::string_view stem
) {
  const std::string map_name = std::string(stem) + ".MAP";
  const std::string area_name = std::string(stem) + ".ARE";
  TileMap map = DecodeAsset(archive, map_name, DecodeMap);
  AreaData area =
    DecodeAsset(archive, area_name, [&](std::span<const std::uint8_t> data) {
      return DecodeArea(data, map.width, map.height);
    });
  return {std::move(map), std::move(area)};
}

}  // namespace

LevelAssets LoadLevel(
  const FloppyArchive& archive,
  std::string_view stem,
  CharacterId character,
  std::optional<WorldId> world_override
) {
  const std::optional<WorldId> world =
    world_override.has_value() ? world_override : TryWorldFromStem(stem);
  if (!world.has_value()) {
    throw std::runtime_error(
      std::format("Cannot determine world from level stem '{}'", stem)
    );
  }

  auto [map, area] = LoadMapAndArea(archive, stem);

  LevelAssets out;
  out.world = *world;
  out.character = character;
  out.map = std::move(map);
  out.area = std::move(area);
  out.tiles = LoadTileBankForLevel(
    archive,
    out.world,
    out.character,
    LevelUsesBossSnake(stem)
  );
  out.character_sprites = LoadCharacterSprites(archive, out.character);
  out.cereal_sprites = DecodeAsset(
    archive,
    CharacterSpec(out.character).cereal_srb_file,
    DecodeSrb
  );
  out.palette = LoadWorldGameplayPalette(archive, out.world, out.character);
  return out;
}

void ReloadLevelCharacter(
  LevelAssets& level,
  const FloppyArchive& archive,
  CharacterId next_character
) {
  level.character = next_character;
  LoadTileBankCharacterCollectibles(
    level.tiles,
    archive,
    level.world,
    next_character
  );
  level.character_sprites = LoadCharacterSprites(archive, next_character);
  level.cereal_sprites = DecodeAsset(
    archive,
    CharacterSpec(next_character).cereal_srb_file,
    DecodeSrb
  );
  level.palette =
    LoadWorldGameplayPalette(archive, level.world, next_character);
}

void ValidateLevelAssets(
  const FloppyArchive& archive,
  std::span<const std::string_view> level_stems
) {
  for (const std::string_view stem : level_stems) {
    if (!TryWorldFromStem(stem).has_value()) {
      throw std::runtime_error(
        std::format("Cannot determine world from level stem '{}'", stem)
      );
    }

    (void)LoadMapAndArea(archive, stem);
  }

  for (const CharacterId character : kAllCharacters) {
    (void)LoadCharacterSprites(archive, character);
    (void)
      DecodeAsset(archive, CharacterSpec(character).cereal_srb_file, DecodeSrb);
    (void)DecodeAsset(
      archive,
      CharacterSpec(character).palette_file,
      DecodePccPalette6
    );
  }

  (void)DecodeAsset(archive, "ANTS.PCC", DecodePccPalette6);
  (void)DecodeAsset(archive, "CHOCOS.PCC", DecodePccPalette6);
  (void)DecodeAsset(archive, "GAMEBAR.PCC", DecodePccPalette6);

  for (const WorldId world : kAllWorlds) {
    const auto& spec = WorldSpec(world);
    TileBank bank;
    bank.SetWorldTiles(
      DecodeAsset(archive, spec.tileset_file, DecodeIco),
      DecodeAsset(archive, spec.animated_tileset_file, DecodeIco)
    );
    (void)DecodeAsset(archive, spec.palette_file, DecodePccPalette6);

    for (const CharacterId character : kAllCharacters) {
      LoadTileBankCharacterCollectibles(bank, archive, world, character);
    }
  }

  TileBank snake_bank;
  snake_bank.SetBossSnake(DecodeAsset(archive, "W2SNAKE.ICO", DecodeIco));
}

}  // namespace kellogg::assets
