#ifndef KELLOGG_ASSETS_ASSET_TYPES_H_
#define KELLOGG_ASSETS_ASSET_TYPES_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "assets/chocos_dialogs.h"
#include "assets/pcc.h"
#include "assets/srb.h"

namespace kellogg::assets {

inline constexpr std::size_t kCharacterCount = 4;
inline constexpr std::size_t kWorldCount = 3;
inline constexpr std::size_t kAudioBankCount = 3;
inline constexpr std::size_t kChocosFrameTileCount = 9;
inline constexpr std::size_t kChocosMouthFrameCount = 4;
inline constexpr std::size_t kChocosHandFrameCount = 2;
inline constexpr std::size_t kChocosEyeFrameCount = 3;
inline constexpr std::size_t kVitaminCount = 6;
inline constexpr int kCampaignLevelCount = 21;
inline constexpr int kTitleScreenWidth = 320;
inline constexpr int kTitleScreenHeight = 480;

inline constexpr std::uint8_t kKey1Bit = 0x01U;
inline constexpr std::uint8_t kKey2Bit = 0x02U;
inline constexpr std::uint8_t kKey3Bit = 0x04U;
inline constexpr std::uint8_t kAllKeysMask = kKey1Bit | kKey2Bit | kKey3Bit;

[[nodiscard]] constexpr std::uint8_t KeyBitForSlot(unsigned slot) noexcept {
  return static_cast<std::uint8_t>(1U << slot);
}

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

struct AudioBankSpec {
  std::string_view stem;
  std::string_view tfx_file;
  std::string_view sam_file;
};

struct SmallFontAssets {
  PccImage letters;
  PccImage symbols;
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

struct GameplaySpriteAssets {
  SpriteSheet doors_sprites;
  SpriteSheet vitamin_sprites;
  SpriteSheet keys_sprites;
  SpriteSheet flower_sprites;
  SpriteSheet cloud_sprites;
  SpriteSheet platform_sprites;
  SpriteSheet enemy_sprites;
};

struct SwitchBoothAssets {
  std::array<PccImage, kCharacterCount> switch_unlocked;
  std::array<PccImage, kCharacterCount> switch_locked;
};

struct ChocosDialogAssets {
  // 3x3 row-major 9-slice frame: FRA_{LO,O,RO,L,M,R,LU,U,RU}.PCC.
  std::array<PccImage, kChocosFrameTileCount> frame;
  PccImage portrait;                                   // CHOCOS.PCC (80x80)
  std::array<PccImage, kChocosMouthFrameCount> mouth;  // CHOCOS2..5.PCC
  std::array<PccImage, kChocosHandFrameCount> hand;    // CHOCOS6..7.PCC
  std::array<PccImage, kChocosEyeFrameCount> eyes;     // CHOCOS8..10.PCC
  ChocosDialogMap dialogs;                             // START.EXE Data6
};

struct TallyAssets {
  std::array<PccImage, kCharacterCount> item_icons;  // ITE0..3.PCC
  std::array<PccImage, kCharacterCount> face_icons;  // FAC0..3.PCC
  std::array<PccImage, kVitaminCount> vitamins;      // VIT1..6.PCC
};

[[nodiscard]] const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept;
[[nodiscard]] const WorldAssetSpec& WorldSpec(WorldId id) noexcept;
[[nodiscard]] const AudioBankSpec& AudioSpec(AudioBankId id) noexcept;
[[nodiscard]] std::string CharacterCerealTilesetFile(
  CharacterId character,
  WorldId world
);
[[nodiscard]] std::optional<WorldId> TryWorldFromStem(
  std::string_view stem
) noexcept;
[[nodiscard]] bool AsciiEqualsIgnoreCase(
  std::string_view a,
  std::string_view b
) noexcept;
[[nodiscard]] bool LevelUsesBossSnake(std::string_view stem) noexcept;

}  // namespace kellogg::assets

#endif
