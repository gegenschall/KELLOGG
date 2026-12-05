#include "assets/asset_catalog.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"

namespace kellogg::assets {
namespace {

constexpr int kTitleQuadrantWidth = 160;
constexpr int kTitleQuadrantHeight = 240;

constexpr int kMinSmallFontHeight = 7;
constexpr int kMinLargeFontWidth = 320;
constexpr int kMinLargeFontHeight = 15;

constexpr std::array<CharacterAssetSpec, kCharacterCount> kCharacterSpecs = {{
  {
    .id = CharacterId::kTony,
    .display_name = "Tony",
    .palette_file = "TONY.PCC",
    .srb_file = "TONY.SRB",
    .cereal_prefix = "FROS",
  },
  {
    .id = CharacterId::kSmacks,
    .display_name = "Smacks",
    .palette_file = "SMACKS.PCC",
    .srb_file = "SMACKS.SRB",
    .cereal_prefix = "SMAC",
  },
  {
    .id = CharacterId::kToucan,
    .display_name = "Toucan Sam",
    .palette_file = "TOUCAN.PCC",
    .srb_file = "TOUCAN.SRB",
    .cereal_prefix = "LOOP",
  },
  {
    .id = CharacterId::kCoco,
    .display_name = "Coco",
    .palette_file = "COCO.PCC",
    .srb_file = "COCO.SRB",
    .cereal_prefix = "COCO",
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

constexpr std::array<AudioBankSpec, kAudioBankCount> kAudioBankSpecs = {{
  {
    .id = AudioBankId::kTitel,
    .stem = "TITEL",
    .tfx_file = "TITEL.TFX",
    .sam_file = "TITEL.SAM",
  },
  {
    .id = AudioBankId::kTitel2,
    .stem = "TITEL2",
    .tfx_file = "TITEL2.TFX",
    .sam_file = "TITEL2.SAM",
  },
  {
    .id = AudioBankId::kOngame2,
    .stem = "ONGAME2",
    .tfx_file = "ONGAME2.TFX",
    .sam_file = "ONGAME2.SAM",
  },
}};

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

const AudioBankSpec& AudioSpec(AudioBankId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  if (index < kAudioBankSpecs.size()) {
    return kAudioBankSpecs[index];
  }

  return kAudioBankSpecs[0];
}

std::string CharacterCerealTilesetFile(CharacterId character, WorldId world) {
  const auto& c = CharacterSpec(character);
  const auto& w = WorldSpec(world);
  return std::string(c.cereal_prefix) + "_W" +
         std::to_string(static_cast<unsigned>(w.id)) + ".ICO";
}

VgaPalette6 LoadWorldGameplayPalette6(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  const auto char_pcc =
    DecodePcc(archive.Require(CharacterSpec(character).palette_file));
  const auto ants_pcc = DecodePcc(archive.Require("ANTS.PCC"));
  const auto world_pcc =
    DecodePcc(archive.Require(WorldSpec(world).palette_file));
  const auto chocos_pcc = DecodePcc(archive.Require("CHOCOS.PCC"));
  const auto gamebar_pcc = DecodePcc(archive.Require("GAMEBAR.PCC"));

  return BuildGameplayPalette6(
    {
      .character = char_pcc.palette6,
      .ants = ants_pcc.palette6,
      .world = world_pcc.palette6,
      .chocos = chocos_pcc.palette6,
      .gamebar = gamebar_pcc.palette6,
    }
  );
}

Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
) {
  return Vga6PaletteToRgb8(
    LoadWorldGameplayPalette6(archive, world, character)
  );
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
    const PccImage part = DecodePcc(archive.Require(q.file));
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
    .letters = DecodePcc(archive.Require("FON_1.PCC")),
    .symbols = DecodePcc(archive.Require("FON_1B.PCC")),
  };
  if (
    assets_out.letters.height < kMinSmallFontHeight ||
    assets_out.symbols.height < kMinSmallFontHeight
  ) {
    throw std::runtime_error("Unexpected FON_1 / FON_1B dimensions");
  }

  return assets_out;
}

LargeFontAssets LoadLargeFontAssets(const FloppyArchive& archive) {
  LargeFontAssets assets_out{
    .sheet = DecodePcc(archive.Require("FON_2.PCC")),
  };
  if (
    assets_out.sheet.width < kMinLargeFontWidth ||
    assets_out.sheet.height < kMinLargeFontHeight
  ) {
    throw std::runtime_error("Unexpected FON_2 dimensions");
  }

  return assets_out;
}

HudAssets LoadHudAssets(const FloppyArchive& archive) {
  return {
    .bar = DecodePcc(archive.Require("GAMEBAR.PCC")),
    .sprites = DecodeSrb(archive.Require("GAMEBAR.SRB")),
  };
}

IntroAssets LoadIntroAssets(const FloppyArchive& archive) {
  return {
    .rauser1 = DecodePcc(archive.Require("RAUSER1.PCC")),
    .rauser2 = DecodePcc(archive.Require("RAUSER2.PCC")),
    .rauser3 = DecodePcc(archive.Require("RAUSER3.PCC")),
    .factor5 = DecodePcc(archive.Require("FACTOR5.PCC")),
    .kelloggs = DecodePcc(archive.Require("KELLOGGS.PCC")),
    .title_screen = LoadTitleScreen(archive),
  };
}

MenuAssets LoadMenuAssets(const FloppyArchive& archive) {
  return {
    .background = DecodePcc(archive.Require("MENU.PCC")),
    .party1 = DecodePcc(archive.Require("PARTY1.PCC")),
    .party2 = DecodePcc(archive.Require("PARTY2.PCC")),
  };
}

OverworldAssets LoadOverworldAssets(const FloppyArchive& archive) {
  return {
    .background = DecodePcc(archive.Require("KARTE.PCC")),
    .node_active = DecodePcc(archive.Require("KARTE0.PCC")),
    .stone_active = DecodePcc(archive.Require("KARTE1.PCC")),
    .node_done = DecodePcc(archive.Require("KARTE2.PCC")),
    .stone_done = DecodePcc(archive.Require("KARTE3.PCC")),
    .character_icons =
      {
        DecodePcc(archive.Require("KARTE4.PCC")),
        DecodePcc(archive.Require("KARTE5.PCC")),
        DecodePcc(archive.Require("KARTE6.PCC")),
        DecodePcc(archive.Require("KARTE7.PCC")),
      },
    .world2_overlay = DecodePcc(archive.Require("KARTE8.PCC")),
    .world3_overlay = DecodePcc(archive.Require("KARTE9.PCC")),
  };
}

SpriteSheet LoadCharacterSprites(
  const FloppyArchive& archive,
  CharacterId character
) {
  return DecodeSrb(archive.Require(CharacterSpec(character).srb_file));
}

TfmxBank LoadAudioBank(const FloppyArchive& archive, AudioBankId bank) {
  const auto& spec = AudioSpec(bank);
  return DecodeTfmx(
    archive.Require(spec.tfx_file),
    archive.Require(spec.sam_file)
  );
}

}  // namespace kellogg::assets
