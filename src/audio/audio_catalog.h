#ifndef KELLOGG_AUDIO_AUDIO_CATALOG_H_
#define KELLOGG_AUDIO_AUDIO_CATALOG_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "assets/asset_catalog.h"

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
  kSoundTest1 = 1,
  kSoundTest2 = 2,
  kWingFlapSplash = 3,
  kSmacksBubble = 4,
  kSpringBounce = 5,
  kSoundTest6 = 6,
  kHit = 7,
  kCrumbleBlock = 8,
  kSoundTest9 = 9,
  kSoundTest10 = 10,
  kVitamin = 11,
  kKeyOrHeal = 12,
  kFlake = 13,
  kPlayerHurt = 14,
  kUnused15 = 15,
  kDoorWarp = 16,
  kUnused17 = 17,
};

inline constexpr std::size_t kMusicTrackCount = 19;
inline constexpr std::size_t kOngame2SfxCount = 18;

struct MusicTrackSpec {
  MusicTrack id = MusicTrack::kTitleMenu;
  assets::AudioBankId bank = assets::AudioBankId::kTitel;
  int subsong = 0;
  std::string_view label;
};

[[nodiscard]] const MusicTrackSpec& MusicSpec(MusicTrack track) noexcept;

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
