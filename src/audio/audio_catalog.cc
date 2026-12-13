#include "audio/audio_catalog.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "assets/asset_types.h"

namespace kellogg::audio {
namespace {

constexpr std::array<MusicTrackSpec, kMusicTrackCount> kMusicTracks = {{
  {assets::AudioBankId::kTitel2, 0, "Rauser Logo"},
  {assets::AudioBankId::kTitel2, 1, "Factor 5 Logo"},
  {assets::AudioBankId::kTitel, 0, "Title / Main Menu"},
  {assets::AudioBankId::kTitel, 1, "Overworld / Switch / Credits"},
  {assets::AudioBankId::kTitel, 2, "Chocos Dialog / High Score"},
  {assets::AudioBankId::kOngame2, 0, "URWALD 1 (Jungle 1/3/5)"},
  {assets::AudioBankId::kOngame2, 1, "URWALD 2 (Jungle 2/4/6)"},
  {assets::AudioBankId::kOngame2, 2, "TONY (Fanfare)"},
  {assets::AudioBankId::kOngame2, 3, "GAME OVER"},
  {assets::AudioBankId::kOngame2, 4, "NATUR1 (Nature 0/2/4/6)"},
  {assets::AudioBankId::kOngame2, 5, "NATUR2 (Nature 1/3/5)"},
  {assets::AudioBankId::kOngame2, 6, "BURG1 (Castle 1/3/5)"},
  {assets::AudioBankId::kOngame2, 7, "BURG2 (Castle 2/4/6)"},
  {assets::AudioBankId::kOngame2, 8, "ENDGEGNER (Boss 1 & 2)"},
  {assets::AudioBankId::kOngame2, 9, "ENDGEGNER 2 (Final Boss)"},
  {assets::AudioBankId::kOngame2, 10, "SCORE (Bonus Tally)"},
  {assets::AudioBankId::kOngame2, 11, "SMACKS (Fanfare)"},
  {assets::AudioBankId::kOngame2, 12, "TOUCAN-SAM (Coco Fanfare)"},
  {assets::AudioBankId::kOngame2, 13, "COCO (Toucan Fanfare)"},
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

CharacterFanfareSpec CharacterFanfare(assets::CharacterId character) noexcept {
  switch (character) {
    case assets::CharacterId::kTony:
      return {.track = MusicTrack::kTonyFanfare,
        .duration_frames = kTonyFanfareFrames};
    case assets::CharacterId::kSmacks:
      return {.track = MusicTrack::kSmacksFanfare,
        .duration_frames = kSmacksFanfareFrames};
    case assets::CharacterId::kToucan:
      // Preserves START.EXE FUN_1000_094f quirk: Toucan (b564==2) plays
      // ONGAME2 subsong 13 (labeled COCO in the Sound Test).
      return {.track = MusicTrack::kToucanFanfare,
        .duration_frames = kToucanFanfareFrames};
    case assets::CharacterId::kCoco:
      // Preserves START.EXE FUN_1000_094f quirk: Coco (b564==3) plays
      // ONGAME2 subsong 12 (labeled TOUCAN-SAM in the Sound Test).
      return {.track = MusicTrack::kCocoFanfare,
        .duration_frames = kCocoFanfareFrames};
  }

  return {.track = MusicTrack::kTonyFanfare,
    .duration_frames = kTonyFanfareFrames};
}

std::string_view SubsongLabel(
  assets::AudioBankId bank,
  std::size_t subsong
) noexcept {
  const auto it =
    std::ranges::find_if(kMusicTracks, [&](const MusicTrackSpec& track) {
      return track.bank == bank &&
             static_cast<std::size_t>(track.subsong) == subsong;
    });
  return it != kMusicTracks.end() ? it->label : "—";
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
