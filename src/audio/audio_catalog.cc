#include "audio/audio_catalog.h"

#include <array>
#include <cstddef>
#include <string_view>

#include "assets/asset_catalog.h"

namespace kellogg::audio {
namespace {

constexpr std::array<MusicTrackSpec, kMusicTrackCount> kMusicTracks = {{
  {MusicTrack::kRauserLogo, assets::AudioBankId::kTitel2, 0, "Rauser Logo"},
  {MusicTrack::kFactor5Logo, assets::AudioBankId::kTitel2, 1, "Factor 5 Logo"},
  {
    MusicTrack::kTitleMenu,
    assets::AudioBankId::kTitel,
    0,
    "Title / Main Menu",
  },
  {
    MusicTrack::kOverworld,
    assets::AudioBankId::kTitel,
    1,
    "Overworld / Switch / Credits",
  },
  {
    MusicTrack::kChocosDialog,
    assets::AudioBankId::kTitel,
    2,
    "Chocos Dialog / High Score",
  },
  {
    MusicTrack::kUrwald1,
    assets::AudioBankId::kOngame2,
    0,
    "URWALD 1 (Jungle 1/3/5)",
  },
  {
    MusicTrack::kUrwald2,
    assets::AudioBankId::kOngame2,
    1,
    "URWALD 2 (Jungle 2/4/6)",
  },
  {
    MusicTrack::kTonyFanfare,
    assets::AudioBankId::kOngame2,
    2,
    "TONY (Fanfare)",
  },
  {MusicTrack::kGameOver, assets::AudioBankId::kOngame2, 3, "GAME OVER"},
  {
    MusicTrack::kNatur1,
    assets::AudioBankId::kOngame2,
    4,
    "NATUR1 (Nature 0/2/4/6)",
  },
  {
    MusicTrack::kNatur2,
    assets::AudioBankId::kOngame2,
    5,
    "NATUR2 (Nature 1/3/5)",
  },
  {
    MusicTrack::kBurg1,
    assets::AudioBankId::kOngame2,
    6,
    "BURG1 (Castle 1/3/5)",
  },
  {
    MusicTrack::kBurg2,
    assets::AudioBankId::kOngame2,
    7,
    "BURG2 (Castle 2/4/6)",
  },
  {
    MusicTrack::kEndgegner,
    assets::AudioBankId::kOngame2,
    8,
    "ENDGEGNER (Boss 1 & 2)",
  },
  {
    MusicTrack::kEndgegner2,
    assets::AudioBankId::kOngame2,
    9,
    "ENDGEGNER 2 (Final Boss)",
  },
  {
    MusicTrack::kScore,
    assets::AudioBankId::kOngame2,
    10,
    "SCORE (Bonus Tally)",
  },
  {
    MusicTrack::kSmacksFanfare,
    assets::AudioBankId::kOngame2,
    11,
    "SMACKS (Fanfare)",
  },
  {
    MusicTrack::kCocoFanfare,
    assets::AudioBankId::kOngame2,
    12,
    "TOUCAN-SAM (Coco Fanfare)",
  },
  {
    MusicTrack::kToucanFanfare,
    assets::AudioBankId::kOngame2,
    13,
    "COCO (Toucan Fanfare)",
  },
}};

constexpr std::array<std::string_view, kOngame2SfxCount> kOngame2SfxLabels = {
  "Player Jump",
  "Sound Test #1",
  "Sound Test #2",
  "Wing Flap / Splash",
  "Smacks Bubble",
  "Spring Flower Bounce",
  "Sound Test #6",
  "Stomp / Box / Boss Hit",
  "Crumbling Block",
  "Sound Test #9",
  "Sound Test #10",
  "Vitamin Pickup",
  "Key / Heal / 1-UP",
  "Flake / Tally Tick",
  "Player Hurt",
  "Unused #15",
  "Door Open / Warp",
  "Unused #17",
};

}  // namespace

const MusicTrackSpec& MusicSpec(MusicTrack track) noexcept {
  const auto index = static_cast<std::size_t>(track);
  return kMusicTracks[index < kMusicTracks.size() ? index : 0U];
}

std::string_view SubsongLabel(
  assets::AudioBankId bank,
  std::size_t subsong
) noexcept {
  for (const auto& track : kMusicTracks) {
    if (
      track.bank == bank && static_cast<std::size_t>(track.subsong) == subsong
    ) {
      return track.label;
    }
  }

  return "—";
}

std::string_view SfxLabel(
  assets::AudioBankId bank,
  std::size_t sfx_index
) noexcept {
  if (
    bank == assets::AudioBankId::kOngame2 &&
    sfx_index < kOngame2SfxLabels.size()
  ) {
    return kOngame2SfxLabels[sfx_index];
  }

  return "—";
}

}  // namespace kellogg::audio
