#ifndef KELLOGG_AUDIO_AUDIO_CATALOG_H_
#define KELLOGG_AUDIO_AUDIO_CATALOG_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "assets/asset_types.h"

namespace kellogg::audio {

enum class MusicTrack : std::uint8_t {
  // TITEL2
  kRauserLogo = 0,
  kFactor5Logo = 1,
  // TITEL
  kTitleMenu = 2,
  kOverworld = 3,
  kChocosDialog = 4,
  // ONGAME2
  kUrwald1 = 5,
  kUrwald2 = 6,
  kTonyFanfare = 7,
  kGameOver = 8,
  kNatur1 = 9,
  kNatur2 = 10,
  kBurg1 = 11,
  kBurg2 = 12,
  kEndgegner = 13,
  kEndgegner2 = 14,
  kScore = 15,
  kSmacksFanfare = 16,
  kCocoFanfare = 17,
  kToucanFanfare = 18,
};

// Embedded SFX descriptor indices in ONGAME2.TFX.
enum class SfxId : std::uint8_t {
  kJump = 0,
  kWingFlapSplash = 3,
  kSmacksBubble = 4,
  kSpringBounce = 5,
  kHit = 7,
  kCrumbleBlock = 8,
  kVitamin = 11,
  kKeyOrHeal = 12,
  kFlake = 13,
  kPlayerHurt = 14,
  kDoorWarp = 16,
};

inline constexpr std::size_t kMusicTrackCount = 19;
inline constexpr std::size_t kOngame2SfxCount = 18;

// 70 Hz fanfare countdowns from START.EXE FUN_1000_094f (1000:0a5f..0ad0)
// and level clear (1000:11bc..1253).
inline constexpr int kTonyFanfareFrames = 335;
inline constexpr int kSmacksFanfareFrames = 370;
inline constexpr int kToucanFanfareFrames = 335;
inline constexpr int kCocoFanfareFrames = 215;

struct MusicTrackSpec {
  assets::AudioBankId bank = assets::AudioBankId::kTitel;
  int subsong = 0;
  std::string_view label;
};

struct CharacterFanfareSpec {
  MusicTrack track = MusicTrack::kTonyFanfare;
  int duration_frames = kTonyFanfareFrames;
};

[[nodiscard]] const MusicTrackSpec& MusicSpec(MusicTrack track) noexcept;

[[nodiscard]] CharacterFanfareSpec CharacterFanfare(
  assets::CharacterId character
) noexcept;

[[nodiscard]] std::string_view SubsongLabel(
  assets::AudioBankId bank,
  std::size_t subsong
) noexcept;

[[nodiscard]] std::string_view SfxLabel(
  assets::AudioBankId bank,
  std::size_t sfx_index
) noexcept;

}  // namespace kellogg::audio

#endif
