#ifndef KELLOGG_ASSETS_ASSET_LOADERS_H_
#define KELLOGG_ASSETS_ASSET_LOADERS_H_

#include <exception>
#include <format>
#include <stdexcept>
#include <string_view>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"
#include "assets/tile_bank.h"

namespace kellogg::assets {

// Decodes a named member from the floppy archive, prefixing any thrown error
// with the asset filename for actionable diagnostics.
template <typename DecodeFn>
[[nodiscard]] auto DecodeAsset(
  const FloppyArchive& archive,
  std::string_view name,
  DecodeFn&& decode
) {
  try {
    return decode(archive.Require(name));
  } catch (const std::exception& error) {
    throw std::runtime_error(std::format("{}: {}", name, error.what()));
  }
}

[[nodiscard]] VgaPalette6 LoadWorldGameplayPalette6(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
);

[[nodiscard]] Palette LoadWorldGameplayPalette(
  const FloppyArchive& archive,
  WorldId world,
  CharacterId character
);

// Decodes and stitches KELL256A..D.PCC into a 320x480 image with KELL256A's
// palette.
[[nodiscard]] PccImage LoadTitleScreen(const FloppyArchive& archive);

[[nodiscard]] SmallFontAssets LoadSmallFontAssets(const FloppyArchive& archive);
[[nodiscard]] LargeFontAssets LoadLargeFontAssets(const FloppyArchive& archive);
[[nodiscard]] HudAssets LoadHudAssets(const FloppyArchive& archive);
[[nodiscard]] IntroAssets LoadIntroAssets(const FloppyArchive& archive);
[[nodiscard]] MenuAssets LoadMenuAssets(const FloppyArchive& archive);
[[nodiscard]] OverworldAssets LoadOverworldAssets(const FloppyArchive& archive);
[[nodiscard]] GameplaySpriteAssets LoadGameplaySpriteAssets(
  const FloppyArchive& archive
);
[[nodiscard]] SwitchBoothAssets LoadSwitchBoothAssets(
  const FloppyArchive& archive
);
[[nodiscard]] SpriteSheet LoadCharacterSprites(
  const FloppyArchive& archive,
  CharacterId character
);
[[nodiscard]] SpriteSheet LoadCharacterCerealSprites(
  const FloppyArchive& archive,
  CharacterId character
);
[[nodiscard]] TfmxBank LoadAudioBank(
  const FloppyArchive& archive,
  AudioBankId bank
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

}  // namespace kellogg::assets

#endif
