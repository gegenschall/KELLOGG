#include "assets/level_loader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {
namespace {

constexpr std::string_view kBossKrokodilStem = "W1L7";
constexpr std::string_view kBossSnakeStem = "W2L7";
constexpr std::string_view kBossDragonStem = "W3L7";

constexpr std::array<BossId, kWorldCount> kAllBosses = {
  BossId::kKrokodil,
  BossId::kSchlange,
  BossId::kDragon,
};

[[nodiscard]] bool EqualsAsciiIgnoreCase(
  std::string_view lhs,
  std::string_view rhs
) noexcept {
  return std::ranges::equal(lhs, rhs, [](char a, char b) noexcept {
    return std::toupper(static_cast<unsigned char>(a)) ==
           std::toupper(static_cast<unsigned char>(b));
  });
}

constexpr std::array<CharacterAssetSpec, kCharacterCount> kCharacterSpecs = {{
  {
    .display_name = "Tony",
    .palette_file = "TONY.PCC",
    .srb_file = "TONY.SRB",
    .cereal_prefix = "FROS",
    .cereal_srb_file = "FROSTIES.SRB",
  },
  {
    .display_name = "Smacks",
    .palette_file = "SMACKS.PCC",
    .srb_file = "SMACKS.SRB",
    .cereal_prefix = "SMAC",
    .cereal_srb_file = "SMACKIES.SRB",
  },
  {
    .display_name = "Toucan Sam",
    .palette_file = "TOUCAN.PCC",
    .srb_file = "TOUCAN.SRB",
    .cereal_prefix = "LOOP",
    .cereal_srb_file = "LOOPS.SRB",
  },
  {
    .display_name = "Coco",
    .palette_file = "COCO.PCC",
    .srb_file = "COCO.SRB",
    .cereal_prefix = "COCO",
    .cereal_srb_file = "COCOPOPS.SRB",
  },
}};

constexpr std::array<WorldAssetSpec, kWorldCount> kWorldSpecs = {{
  {
    .id = WorldId::kWorld1,
    .display_name = "World 1 (Nature)",
    .palette_file = "W1.PCC",
    .tileset_file = "W1.ICO",
    .animated_tileset_file = "W1ANI.ICO",
  },
  {
    .id = WorldId::kWorld2,
    .display_name = "World 2 (Jungle)",
    .palette_file = "W2.PCC",
    .tileset_file = "W2.ICO",
    .animated_tileset_file = "W2ANI.ICO",
  },
  {
    .id = WorldId::kWorld3,
    .display_name = "World 3 (Castle)",
    .palette_file = "W3.PCC",
    .tileset_file = "W3.ICO",
    .animated_tileset_file = "W3ANI.ICO",
  },
}};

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

const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  if (index < kCharacterSpecs.size()) {
    return kCharacterSpecs[index];
  }

  return kCharacterSpecs[0];
}

const WorldAssetSpec& WorldSpec(WorldId id) noexcept {
  const auto raw = static_cast<std::size_t>(id);
  if (raw >= 1U && raw <= kWorldSpecs.size()) {
    return kWorldSpecs[raw - 1U];
  }

  return kWorldSpecs[0];
}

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

BossId BossForLevelStem(std::string_view stem) noexcept {
  if (EqualsAsciiIgnoreCase(stem, kBossKrokodilStem)) {
    return BossId::kKrokodil;
  }

  if (EqualsAsciiIgnoreCase(stem, kBossSnakeStem)) {
    return BossId::kSchlange;
  }

  if (EqualsAsciiIgnoreCase(stem, kBossDragonStem)) {
    return BossId::kDragon;
  }

  return BossId::kNone;
}

std::string_view BossSrbFile(BossId boss) noexcept {
  switch (boss) {
    case BossId::kKrokodil:
      return "KROKO.SRB";
    case BossId::kSchlange:
      return "BOSSNAKE.SRB";
    case BossId::kDragon:
      return "DRAGON.SRB";
    case BossId::kNone:
      return "";
  }

  return "";
}

bool LevelUsesBossSnake(std::string_view stem) noexcept {
  return BossForLevelStem(stem) == BossId::kSchlange;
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
  out.boss = BossForLevelStem(stem);
  out.map = std::move(map);
  out.area = std::move(area);
  out.tiles = LoadTileBankForLevel(
    archive,
    out.world,
    out.character,
    out.boss == BossId::kSchlange
  );
  out.character_sprites =
    archive.Decode(CharacterSpec(out.character).srb_file, DecodeSrb);
  out.cereal_sprites =
    archive.Decode(CharacterSpec(out.character).cereal_srb_file, DecodeSrb);
  if (out.boss != BossId::kNone) {
    out.boss_sprites = archive.Decode(BossSrbFile(out.boss), DecodeSrb);
  }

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

  for (const BossId boss : kAllBosses) {
    (void)archive.Decode(BossSrbFile(boss), DecodeSrb);
  }
}

}  // namespace kellogg::assets
