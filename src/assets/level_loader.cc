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

Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  const auto char_pal =
    LoadPccPalette6(archive, CharacterSpec(character).palette_file);
  const auto ants_pal = LoadPccPalette6(archive, "ANTS.PCC");
  const auto world_pal =
    LoadPccPalette6(archive, WorldSpec(world).palette_file);
  const auto chocos_pal = LoadPccPalette6(archive, "CHOCOS.PCC");
  const auto gamebar_pal = LoadPccPalette6(archive, "GAMEBAR.PCC");

  return Vga6PaletteToRgb8(BuildGameplayPalette6(
    {
      .character = char_pal,
      .ants = ants_pal,
      .world = world_pal,
      .chocos = chocos_pal,
      .gamebar = gamebar_pal,
    }
  ));
}

TileBank LoadTileBankForLevel(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character,
  bool include_snake
) {
  const auto& spec = WorldSpec(world);
  TileBank bank;
  bank.SetWorldTiles(
    LoadIco(archive, spec.tileset_file),
    LoadIco(archive, spec.animated_tileset_file)
  );
  LoadTileBankCharacterCollectibles(bank, archive, world, character);
  if (include_snake) {
    bank.SetBossSnake(LoadIco(archive, "W2SNAKE.ICO"));
  }

  return bank;
}

void LoadTileBankCharacterCollectibles(
  TileBank& bank,
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  const std::string file = CharacterCerealTilesetFile(character, world);
  bank.SetCharacterCollectibles(LoadIco(archive, file));
}

LevelAssets LoadLevel(
  const FloppyArchive& archive,
  std::string_view stem,
  CharacterId character,
  std::optional<WorldId> world_override
) {
  const std::optional<WorldId> world =
    world_override.or_else([stem] { return TryWorldFromStem(stem); });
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
  out.character_sprites =
    LoadSrb(archive, CharacterSpec(out.character).srb_file);
  out.cereal_sprites =
    LoadSrb(archive, CharacterSpec(out.character).cereal_srb_file);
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
  level.character_sprites =
    LoadSrb(archive, CharacterSpec(next_character).srb_file);
  level.cereal_sprites =
    LoadSrb(archive, CharacterSpec(next_character).cereal_srb_file);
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
    (void)LoadSrb(archive, CharacterSpec(character).srb_file);
    (void)LoadSrb(archive, CharacterSpec(character).cereal_srb_file);
    (void)LoadPccPalette6(archive, CharacterSpec(character).palette_file);
  }

  (void)LoadPccPalette6(archive, "ANTS.PCC");
  (void)LoadPccPalette6(archive, "CHOCOS.PCC");
  (void)LoadPccPalette6(archive, "GAMEBAR.PCC");

  for (const WorldId world : kAllWorlds) {
    const auto& spec = WorldSpec(world);
    TileBank bank;
    bank.SetWorldTiles(
      LoadIco(archive, spec.tileset_file),
      LoadIco(archive, spec.animated_tileset_file)
    );
    (void)LoadPccPalette6(archive, spec.palette_file);

    for (const CharacterId character : kAllCharacters) {
      LoadTileBankCharacterCollectibles(bank, archive, world, character);
    }
  }

  TileBank snake_bank;
  snake_bank.SetBossSnake(LoadIco(archive, "W2SNAKE.ICO"));
}

}  // namespace kellogg::assets
