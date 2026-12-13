#include "assets/asset_loaders.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_types.h"
#include "assets/chocos_dialogs.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {
namespace {

constexpr int kTitleQuadrantWidth = 160;
constexpr int kTitleQuadrantHeight = 240;

constexpr int kMinSmallFontHeight = 7;
constexpr int kMinLargeFontWidth = 320;
constexpr int kMinLargeFontHeight = 15;

struct TitleQuadrant {
  std::string_view file;
  int dst_x = 0;
  int dst_y = 0;
};

constexpr std::array<TitleQuadrant, 4> kTitleQuadrants = {{
  {.file = "KELL256A.PCC", .dst_x = 0, .dst_y = 0},
  {.file = "KELL256B.PCC", .dst_x = kTitleQuadrantWidth, .dst_y = 0},
  {.file = "KELL256C.PCC", .dst_x = 0, .dst_y = kTitleQuadrantHeight},
  {
    .file = "KELL256D.PCC",
    .dst_x = kTitleQuadrantWidth,
    .dst_y = kTitleQuadrantHeight,
  },
}};

constexpr auto kEnemySpriteFiles = std::to_array<std::string_view>({
  "A.SRB",
  "B.SRB",
  "C.SRB",
  "D.SRB",
  "E.SRB",
  "F.SRB",
  "G.SRB",
  "H.SRB",
  "I.SRB",
  "J.SRB",
  "K.SRB",
  "L.SRB",
  "N.SRB",
  "O.SRB",
});

SpriteSheet LoadEnemySprites(const FloppyArchive& archive) {
  std::vector<SpriteSheet> sheets;
  sheets.reserve(kEnemySpriteFiles.size());
  for (const std::string_view file : kEnemySpriteFiles) {
    sheets.push_back(DecodeAsset(archive, file, DecodeSrb));
  }

  return MergeSpriteSheets(sheets);
}

void CopyQuadrant(PccImage& dst, const PccImage& src, int dst_x, int dst_y) {
  if (
    dst_x < 0 || dst_y < 0 || dst_x + src.width > dst.width ||
    dst_y + src.height > dst.height
  ) {
    throw std::runtime_error("Title screen quadrant exceeds 320x480 bounds");
  }

  for (int row = 0; row < src.height; ++row) {
    const std::size_t src_off =
      static_cast<std::size_t>(row) * static_cast<std::size_t>(src.width);
    const std::size_t dst_off = static_cast<std::size_t>(dst_y + row) *
                                  static_cast<std::size_t>(dst.width) +
                                static_cast<std::size_t>(dst_x);
    std::copy_n(
      src.pixels.begin() + static_cast<std::ptrdiff_t>(src_off),
      src.width,
      dst.pixels.begin() + static_cast<std::ptrdiff_t>(dst_off)
    );
  }
}

}  // namespace

Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  const auto char_pal = DecodeAsset(
    archive,
    CharacterSpec(character).palette_file,
    DecodePccPalette6
  );
  const auto ants_pal = DecodeAsset(archive, "ANTS.PCC", DecodePccPalette6);
  const auto world_pal =
    DecodeAsset(archive, WorldSpec(world).palette_file, DecodePccPalette6);
  const auto chocos_pal = DecodeAsset(archive, "CHOCOS.PCC", DecodePccPalette6);
  const auto gamebar_pal =
    DecodeAsset(archive, "GAMEBAR.PCC", DecodePccPalette6);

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

PccImage LoadTitleScreen(const FloppyArchive& archive) {
  PccImage title;
  title.width = kTitleScreenWidth;
  title.height = kTitleScreenHeight;
  title.pixels.assign(
    static_cast<std::size_t>(kTitleScreenWidth) *
      static_cast<std::size_t>(kTitleScreenHeight),
    0
  );

  for (std::size_t i = 0; i < kTitleQuadrants.size(); ++i) {
    const auto& q = kTitleQuadrants[i];
    const PccImage part = DecodeAsset(archive, q.file, DecodePcc);
    if (i == 0) {
      title.palette6 = part.palette6;
      title.palette = part.palette;
    }

    CopyQuadrant(title, part, q.dst_x, q.dst_y);
  }

  return title;
}

SmallFontAssets LoadSmallFontAssets(const FloppyArchive& archive) {
  SmallFontAssets assets_out{
    .letters = DecodeAsset(archive, "FON_1.PCC", DecodePcc),
    .symbols = DecodeAsset(archive, "FON_1B.PCC", DecodePcc),
  };
  if (
    assets_out.letters.height < kMinSmallFontHeight ||
    assets_out.symbols.height < kMinSmallFontHeight
  ) {
    throw std::runtime_error("Unexpected FON_1 / FON_1B dimensions");
  }

  return assets_out;
}

PccImage LoadLargeFontSheet(const FloppyArchive& archive) {
  PccImage sheet = DecodeAsset(archive, "FON_2.PCC", DecodePcc);
  if (sheet.width < kMinLargeFontWidth || sheet.height < kMinLargeFontHeight) {
    throw std::runtime_error("Unexpected FON_2 dimensions");
  }

  return sheet;
}

HudAssets LoadHudAssets(const FloppyArchive& archive) {
  return {
    .bar = DecodeAsset(archive, "GAMEBAR.PCC", DecodePcc),
    .sprites = DecodeAsset(archive, "GAMEBAR.SRB", DecodeSrb),
  };
}

IntroAssets LoadIntroAssets(const FloppyArchive& archive) {
  return {
    .rauser1 = DecodeAsset(archive, "RAUSER1.PCC", DecodePcc),
    .rauser2 = DecodeAsset(archive, "RAUSER2.PCC", DecodePcc),
    .rauser3 = DecodeAsset(archive, "RAUSER3.PCC", DecodePcc),
    .factor5 = DecodeAsset(archive, "FACTOR5.PCC", DecodePcc),
    .kelloggs = DecodeAsset(archive, "KELLOGGS.PCC", DecodePcc),
    .title_screen = LoadTitleScreen(archive),
  };
}

MenuAssets LoadMenuAssets(const FloppyArchive& archive) {
  return {
    .background = DecodeAsset(archive, "MENU.PCC", DecodePcc),
    .party1 = DecodeAsset(archive, "PARTY1.PCC", DecodePcc),
    .party2 = DecodeAsset(archive, "PARTY2.PCC", DecodePcc),
  };
}

OverworldAssets LoadOverworldAssets(const FloppyArchive& archive) {
  return {
    .background = DecodeAsset(archive, "KARTE.PCC", DecodePcc),
    .node_active = DecodeAsset(archive, "KARTE0.PCC", DecodePcc),
    .stone_active = DecodeAsset(archive, "KARTE1.PCC", DecodePcc),
    .node_done = DecodeAsset(archive, "KARTE2.PCC", DecodePcc),
    .stone_done = DecodeAsset(archive, "KARTE3.PCC", DecodePcc),
    .character_icons =
      {
        DecodeAsset(archive, "KARTE4.PCC", DecodePcc),
        DecodeAsset(archive, "KARTE5.PCC", DecodePcc),
        DecodeAsset(archive, "KARTE6.PCC", DecodePcc),
        DecodeAsset(archive, "KARTE7.PCC", DecodePcc),
      },
    .world2_overlay = DecodeAsset(archive, "KARTE8.PCC", DecodePcc),
    .world3_overlay = DecodeAsset(archive, "KARTE9.PCC", DecodePcc),
  };
}

GameplaySpriteAssets LoadGameplaySpriteAssets(const FloppyArchive& archive) {
  return {
    .doors_sprites = DecodeAsset(archive, "DOORS.SRB", DecodeSrb),
    .vitamin_sprites = DecodeAsset(archive, "VITAMIN.SRB", DecodeSrb),
    .keys_sprites = DecodeAsset(archive, "KEYS.SRB", DecodeSrb),
    .flower_sprites = DecodeAsset(archive, "BLUME.SRB", DecodeSrb),
    .cloud_sprites = DecodeAsset(archive, "WOLKE.SRB", DecodeSrb),
    .platform_sprites = DecodeAsset(archive, "PLATFW1.SRB", DecodeSrb),
    .enemy_sprites = LoadEnemySprites(archive),
  };
}

SwitchBoothAssets LoadSwitchBoothAssets(const FloppyArchive& archive) {
  return {
    .switch_unlocked =
      {
        DecodeAsset(archive, "WECH_1.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_2.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_3.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_4.PCC", DecodePcc),
      },
    .switch_locked =
      {
        DecodeAsset(archive, "WECH_5.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_6.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_7.PCC", DecodePcc),
        DecodeAsset(archive, "WECH_8.PCC", DecodePcc),
      },
  };
}

ChocosDialogAssets LoadChocosDialogAssets(const FloppyArchive& archive) {
  return {
    .frame =
      {
        DecodeAsset(archive, "FRA_LO.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_O.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_RO.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_L.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_M.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_R.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_LU.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_U.PCC", DecodePcc),
        DecodeAsset(archive, "FRA_RU.PCC", DecodePcc),
      },
    .portrait = DecodeAsset(archive, "CHOCOS.PCC", DecodePcc),
    .mouth =
      {
        DecodeAsset(archive, "CHOCOS2.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS3.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS4.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS5.PCC", DecodePcc),
      },
    .hand =
      {
        DecodeAsset(archive, "CHOCOS6.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS7.PCC", DecodePcc),
      },
    .eyes =
      {
        DecodeAsset(archive, "CHOCOS8.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS9.PCC", DecodePcc),
        DecodeAsset(archive, "CHOCOS10.PCC", DecodePcc),
      },
    .dialogs =
      DecodeAsset(archive, "START.EXE", DecodeChocosDialogsFromStartExe),
  };
}

TallyAssets LoadTallyAssets(const FloppyArchive& archive) {
  return {
    .item_icons =
      {
        DecodeAsset(archive, "ITE0.PCC", DecodePcc),
        DecodeAsset(archive, "ITE1.PCC", DecodePcc),
        DecodeAsset(archive, "ITE2.PCC", DecodePcc),
        DecodeAsset(archive, "ITE3.PCC", DecodePcc),
      },
    .face_icons =
      {
        DecodeAsset(archive, "FAC0.PCC", DecodePcc),
        DecodeAsset(archive, "FAC1.PCC", DecodePcc),
        DecodeAsset(archive, "FAC2.PCC", DecodePcc),
        DecodeAsset(archive, "FAC3.PCC", DecodePcc),
      },
    .vitamins =
      {
        DecodeAsset(archive, "VIT1.PCC", DecodePcc),
        DecodeAsset(archive, "VIT2.PCC", DecodePcc),
        DecodeAsset(archive, "VIT3.PCC", DecodePcc),
        DecodeAsset(archive, "VIT4.PCC", DecodePcc),
        DecodeAsset(archive, "VIT5.PCC", DecodePcc),
        DecodeAsset(archive, "VIT6.PCC", DecodePcc),
      },
  };
}

SpriteSheet LoadCharacterSprites(
  const FloppyArchive& archive,
  CharacterId character
) {
  return DecodeAsset(archive, CharacterSpec(character).srb_file, DecodeSrb);
}

TfmxBank LoadAudioBank(const FloppyArchive& archive, AudioBankId bank) {
  const auto& spec = AudioSpec(bank);
  try {
    return DecodeTfmx(
      archive.Require(spec.tfx_file),
      archive.Require(spec.sam_file)
    );
  } catch (const std::exception& error) {
    throw std::runtime_error(
      std::format("{}/{}: {}", spec.tfx_file, spec.sam_file, error.what())
    );
  }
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
    DecodeAsset(archive, spec.tileset_file, DecodeIco),
    DecodeAsset(archive, spec.animated_tileset_file, DecodeIco)
  );
  LoadTileBankCharacterCollectibles(bank, archive, world, character);
  if (include_snake) {
    bank.SetBossSnake(DecodeAsset(archive, "W2SNAKE.ICO", DecodeIco));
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
  bank.SetCharacterCollectibles(DecodeAsset(archive, file, DecodeIco));
}

}  // namespace kellogg::assets
