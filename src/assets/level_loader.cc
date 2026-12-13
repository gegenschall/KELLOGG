#include "assets/level_loader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {
namespace {

constexpr std::string_view kBossSnakeStem = "W2L7";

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

std::string CharacterCerealTilesetFile(CharacterId character, WorldId world) {
  const auto& c = CharacterSpec(character);
  const auto& w = WorldSpec(world);
  return std::format("{}_W{}.ICO", c.cereal_prefix, std::to_underlying(w.id));
}

std::pair<TileMap, AreaData> LoadMapAndArea(
  const FloppyArchive& archive,
  std::string_view stem
) {
  const std::string map_name = std::string(stem) + ".MAP";
  const std::string area_name = std::string(stem) + ".ARE";
  TileMap map = archive.Decode(map_name, DecodeMap);
  AreaData area =
    archive.Decode(area_name, [&](std::span<const std::uint8_t> data) {
      return DecodeArea(data, map.width, map.height);
    });
  return {std::move(map), std::move(area)};
}

}  // namespace

std::optional<WorldId> TryWorldFromStem(std::string_view stem) noexcept {
  if (stem.size() < 2U) {
    return std::nullopt;
  }

  if (stem[0] != 'W' && stem[0] != 'w') {
    return std::nullopt;
  }

  switch (stem[1]) {
    case '1':
      return WorldId::kWorld1;
    case '2':
      return WorldId::kWorld2;
    case '3':
      return WorldId::kWorld3;
    default:
      return std::nullopt;
  }
}

bool LevelUsesBossSnake(std::string_view stem) noexcept {
  return std::ranges::equal(stem, kBossSnakeStem, [](char lhs, char rhs) {
    return std::toupper(static_cast<unsigned char>(lhs)) ==
           std::toupper(static_cast<unsigned char>(rhs));
  });
}

Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  const auto char_pal =
    archive.Decode(CharacterSpec(character).palette_file, DecodePccPalette6);
  const auto ants_pal = archive.Decode("ANTS.PCC", DecodePccPalette6);
  const auto world_pal =
    archive.Decode(WorldSpec(world).palette_file, DecodePccPalette6);
  const auto chocos_pal = archive.Decode("CHOCOS.PCC", DecodePccPalette6);
  const auto gamebar_pal = archive.Decode("GAMEBAR.PCC", DecodePccPalette6);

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
    archive.Decode(spec.tileset_file, DecodeIco),
    archive.Decode(spec.animated_tileset_file, DecodeIco)
  );
  LoadTileBankCharacterCollectibles(bank, archive, world, character);
  if (include_snake) {
    bank.SetBossSnake(archive.Decode("W2SNAKE.ICO", DecodeIco));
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
  bank.SetCharacterCollectibles(archive.Decode(file, DecodeIco));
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
    archive.Decode(CharacterSpec(out.character).srb_file, DecodeSrb);
  out.cereal_sprites =
    archive.Decode(CharacterSpec(out.character).cereal_srb_file, DecodeSrb);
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
    archive.Decode(CharacterSpec(next_character).srb_file, DecodeSrb);
  level.cereal_sprites =
    archive.Decode(CharacterSpec(next_character).cereal_srb_file, DecodeSrb);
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
    (void)archive.Decode(CharacterSpec(character).srb_file, DecodeSrb);
    (void)archive.Decode(CharacterSpec(character).cereal_srb_file, DecodeSrb);
    (void)
      archive.Decode(CharacterSpec(character).palette_file, DecodePccPalette6);
  }

  (void)archive.Decode("ANTS.PCC", DecodePccPalette6);
  (void)archive.Decode("CHOCOS.PCC", DecodePccPalette6);
  (void)archive.Decode("GAMEBAR.PCC", DecodePccPalette6);

  for (const WorldId world : kAllWorlds) {
    const auto& spec = WorldSpec(world);
    TileBank bank;
    bank.SetWorldTiles(
      archive.Decode(spec.tileset_file, DecodeIco),
      archive.Decode(spec.animated_tileset_file, DecodeIco)
    );
    (void)archive.Decode(spec.palette_file, DecodePccPalette6);

    for (const CharacterId character : kAllCharacters) {
      LoadTileBankCharacterCollectibles(bank, archive, world, character);
    }
  }

  TileBank snake_bank;
  snake_bank.SetBossSnake(archive.Decode("W2SNAKE.ICO", DecodeIco));
}

}  // namespace kellogg::assets
