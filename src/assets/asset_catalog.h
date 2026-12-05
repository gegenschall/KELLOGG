#ifndef KELLOGG_ASSETS_ASSET_CATALOG_H_
#define KELLOGG_ASSETS_ASSET_CATALOG_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"

namespace kellogg::assets {

inline constexpr std::size_t kCharacterCount = 4;
inline constexpr std::size_t kWorldCount = 3;
inline constexpr std::size_t kAudioBankCount = 3;
inline constexpr int kTitleScreenWidth = 320;
inline constexpr int kTitleScreenHeight = 480;

enum class CharacterId : std::uint8_t {
  kTony = 0,
  kSmacks = 1,
  kToucan = 2,
  kCoco = 3,
};

enum class WorldId : std::uint8_t {
  kWorld1 = 1,
  kWorld2 = 2,
  kWorld3 = 3,
};

enum class AudioBankId : std::uint8_t {
  kTitel = 0,
  kTitel2 = 1,
  kOngame2 = 2,
};

struct CharacterAssetSpec {
  CharacterId id = CharacterId::kTony;
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view srb_file;
  std::string_view cereal_prefix;
};

struct WorldAssetSpec {
  WorldId id = WorldId::kWorld1;
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view tileset_file;
  std::string_view animated_tileset_file;
};

struct AudioBankSpec {
  AudioBankId id = AudioBankId::kTitel;
  std::string_view stem;
  std::string_view tfx_file;
  std::string_view sam_file;
};

struct SmallFontAssets {
  PccImage letters;
  PccImage symbols;
};

struct LargeFontAssets {
  PccImage sheet;
};

struct HudAssets {
  PccImage bar;         // GAMEBAR.PCC (320x25, bottom split-screen band)
  SpriteSheet sprites;  // GAMEBAR.SRB (digits, hearts, keys, sparkles)
};

struct IntroAssets {
  PccImage rauser1;
  PccImage rauser2;
  PccImage rauser3;
  PccImage factor5;
  PccImage kelloggs;
  PccImage title_screen;
};

struct MenuAssets {
  PccImage background;
  PccImage party1;
  PccImage party2;
};

struct OverworldAssets {
  PccImage background;
  PccImage node_active;
  PccImage stone_active;
  PccImage node_done;
  PccImage stone_done;
  std::array<PccImage, kCharacterCount> character_icons;
  PccImage world2_overlay;
  PccImage world3_overlay;
};

[[nodiscard]] const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept;
[[nodiscard]] const WorldAssetSpec& WorldSpec(WorldId id) noexcept;
[[nodiscard]] const AudioBankSpec& AudioSpec(AudioBankId id) noexcept;
[[nodiscard]] std::string CharacterCerealTilesetFile(
  CharacterId character,
  WorldId world
);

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
[[nodiscard]] SpriteSheet LoadCharacterSprites(
  const FloppyArchive& archive,
  CharacterId character
);
[[nodiscard]] TfmxBank LoadAudioBank(
  const FloppyArchive& archive,
  AudioBankId bank
);

}  // namespace kellogg::assets

#endif
