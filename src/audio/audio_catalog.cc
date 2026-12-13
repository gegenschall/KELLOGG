#include "audio/audio_catalog.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <format>
#include <stdexcept>
#include <string_view>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/tfmx.h"

namespace kellogg::audio {
namespace {

constexpr std::array<AudioBankSpec, kAudioBankCount> kAudioBankSpecs = {{
  {
    .stem = "TITEL",
    .tfx_file = "TITEL.TFX",
    .sam_file = "TITEL.SAM",
  },
  {
    .stem = "TITEL2",
    .tfx_file = "TITEL2.TFX",
    .sam_file = "TITEL2.SAM",
  },
  {
    .stem = "ONGAME2",
    .tfx_file = "ONGAME2.TFX",
    .sam_file = "ONGAME2.SAM",
  },
}};

constexpr std::array<MusicTrackSpec, kMusicTrackCount> kMusicTracks = {{
  {AudioBankId::kTitel2, 0, "Rauser Logo"},
  {AudioBankId::kTitel2, 1, "Factor 5 Logo"},
  {AudioBankId::kTitel, 0, "Title / Main Menu"},
  {AudioBankId::kTitel, 1, "Overworld / Switch / Credits"},
  {AudioBankId::kTitel, 2, "Chocos Dialog / High Score"},
  {AudioBankId::kOngame2, 0, "URWALD 1 (Jungle 1/3/5)"},
  {AudioBankId::kOngame2, 1, "URWALD 2 (Jungle 2/4/6)"},
  {AudioBankId::kOngame2, 2, "TONY (Fanfare)"},
  {AudioBankId::kOngame2, 3, "GAME OVER"},
  {AudioBankId::kOngame2, 4, "NATUR1 (Nature 0/2/4/6)"},
  {AudioBankId::kOngame2, 5, "NATUR2 (Nature 1/3/5)"},
  {AudioBankId::kOngame2, 6, "BURG1 (Castle 1/3/5)"},
  {AudioBankId::kOngame2, 7, "BURG2 (Castle 2/4/6)"},
  {AudioBankId::kOngame2, 8, "ENDGEGNER (Boss 1 & 2)"},
  {AudioBankId::kOngame2, 9, "ENDGEGNER 2 (Final Boss)"},
  {AudioBankId::kOngame2, 10, "SCORE (Bonus Tally)"},
  {AudioBankId::kOngame2, 11, "SMACKS (Fanfare)"},
  {AudioBankId::kOngame2, 12, "TOUCAN-SAM (Coco Fanfare)"},
  {AudioBankId::kOngame2, 13, "COCO (Toucan Fanfare)"},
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

const AudioBankSpec& AudioSpec(AudioBankId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  if (index < kAudioBankSpecs.size()) {
    return kAudioBankSpecs[index];
  }

  return kAudioBankSpecs[0];
}

assets::TfmxBank LoadAudioBank(
  const assets::FloppyArchive& archive,
  AudioBankId bank
) {
  const auto& spec = AudioSpec(bank);
  try {
    return assets::DecodeTfmx(
      archive.Require(spec.tfx_file),
      archive.Require(spec.sam_file)
    );
  } catch (const std::exception& error) {
    throw std::runtime_error(
      std::format("{}/{}: {}", spec.tfx_file, spec.sam_file, error.what())
    );
  }
}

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

std::string_view SubsongLabel(AudioBankId bank, std::size_t subsong) noexcept {
  const auto it =
    std::ranges::find_if(kMusicTracks, [&](const MusicTrackSpec& track) {
      return track.bank == bank &&
             static_cast<std::size_t>(track.subsong) == subsong;
    });
  return it != kMusicTracks.end() ? it->label : "—";
}

std::string_view SfxLabel(AudioBankId bank, std::size_t sfx_index) noexcept {
  if (bank == AudioBankId::kOngame2 && sfx_index < kOngame2SfxLabels.size()) {
    return kOngame2SfxLabels[sfx_index];
  }

  return "—";
}

}  // namespace kellogg::audio
