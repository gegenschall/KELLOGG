#include "audio/tfmx_synthesizer.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_module_builder.h"

namespace kellogg::audio {
namespace {

const assets::FloppyArchive& OriginalArchive() {
  static const assets::FloppyArchive archive =
    assets::FloppyArchive::LoadFromFile(
      std::filesystem::path(KELLOGG_ORIGINAL_DIR) / "PCKELL.SET"
    );
  return archive;
}

int PeakAmplitude(std::span<const std::int16_t> pcm) {
  int peak = 0;
  for (const std::int16_t sample : pcm) {
    const int magnitude = std::abs(static_cast<int>(sample));
    if (magnitude > peak) {
      peak = magnitude;
    }
  }
  return peak;
}

TEST_CASE("TfmxSynthesizer plays all subsongs across TITEL2, TITEL, ONGAME2") {
  const auto& archive = OriginalArchive();
  TfmxSynthesizer synth(kDefaultSampleRate);

  struct BankExpectation {
    assets::AudioBankId id;
    int expected_subsongs;
  };

  constexpr std::array<BankExpectation, 3> kBanks = {{
    {assets::AudioBankId::kTitel2, 2},
    {assets::AudioBankId::kTitel, 3},
    {assets::AudioBankId::kOngame2, 14},
  }};

  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );

  for (const auto& entry : kBanks) {
    synth.LoadBank(assets::LoadAudioBank(archive, entry.id));
    REQUIRE(synth.SubsongCount() == entry.expected_subsongs);

    for (int subsong = 0; subsong < entry.expected_subsongs; ++subsong) {
      REQUIRE(synth.PlaySubsong(subsong, true));
      REQUIRE(synth.IsMusicPlaying());
      REQUIRE(synth.CurrentSubsong() == subsong);

      synth.RenderStereoS16(pcm);
      REQUIRE(PeakAmplitude(pcm) > 1000);
    }
  }

  synth.SetMusicEnabled(false);
  synth.RenderStereoS16(pcm);
  REQUIRE(PeakAmplitude(pcm) == 0);
}

TEST_CASE("TfmxSynthesizer triggers all 18 ONGAME2 SFX and respects mute") {
  const auto& archive = OriginalArchive();
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadBank(assets::LoadAudioBank(archive, assets::AudioBankId::kOngame2));
  REQUIRE(synth.SfxCount() == 18);

  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );

  for (std::size_t sfx = 0; sfx < synth.SfxCount(); ++sfx) {
    synth.StopSfx();
    REQUIRE(synth.TriggerSfx(sfx));
    REQUIRE(synth.IsSfxPlaying());

    synth.RenderStereoS16(pcm);
    REQUIRE(PeakAmplitude(pcm) > 1000);
  }

  synth.StopSfx();
  synth.SetSfxEnabled(false);
  REQUIRE_FALSE(synth.TriggerSfx(0));
  synth.RenderStereoS16(pcm);
  REQUIRE(PeakAmplitude(pcm) == 0);
}

TEST_CASE("AudioCatalog and TFHD module builder expose valid metadata") {
  const auto& urwald2 = MusicSpec(MusicTrack::kUrwald2);
  REQUIRE(urwald2.bank == assets::AudioBankId::kOngame2);
  REQUIRE(urwald2.subsong == 1);
  REQUIRE(SubsongLabel(assets::AudioBankId::kOngame2, 1) == urwald2.label);
  REQUIRE(
    SfxLabel(
      assets::AudioBankId::kOngame2,
      static_cast<std::size_t>(SfxId::kJump)
    ) == "Player Jump"
  );

  const auto bank =
    assets::LoadAudioBank(OriginalArchive(), assets::AudioBankId::kOngame2);
  const auto music_tfhd = WrapMusicAsTfhd(bank);
  REQUIRE(
    music_tfhd.size() >= 18U + bank.song_data.size() + bank.sample_data.size()
  );
  REQUIRE(music_tfhd[0] == 'T');
  REQUIRE(music_tfhd[1] == 'F');
  REQUIRE(music_tfhd[2] == 'H');
  REQUIRE(music_tfhd[3] == 'D');

  const auto sfx_tfhd = BuildSfxModuleAsTfhd(bank);
  REQUIRE(sfx_tfhd.size() > music_tfhd.size());
}

TEST_CASE(
  "TfmxSynthesizer stops after single pass when loop is disabled live"
) {
  const auto bank =
    assets::LoadAudioBank(OriginalArchive(), assets::AudioBankId::kTitel2);
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadBank(bank);

  REQUIRE(synth.PlaySubsong(0, true));
  synth.SetMusicLoop(false);

  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );
  for (int sec = 0; sec < 15 && synth.IsMusicPlaying(); ++sec) {
    synth.RenderStereoS16(pcm);
  }

  REQUIRE_FALSE(synth.IsMusicPlaying());
}

TEST_CASE(
  "One-shot jingles with pattCmd_Stop sustain past pattern end and decay"
) {
  const auto bank =
    assets::LoadAudioBank(OriginalArchive(), assets::AudioBankId::kTitel2);
  TfmxSynthesizer synth(kDefaultSampleRate);
  synth.LoadBank(bank);

  REQUIRE(synth.PlaySubsong(1, false));
  std::vector<std::int16_t> pcm(
    static_cast<std::size_t>(kDefaultSampleRate * kAudioChannels)
  );

  // Seconds 1..5 must remain active and audible (Factor 5 logo swoosh).
  int peak_at_4s = 0;
  for (int sec = 1; sec <= 5; ++sec) {
    synth.RenderStereoS16(pcm);
    REQUIRE(synth.IsMusicPlaying());
    if (sec == 4) {
      peak_at_4s = PeakAmplitude(pcm);
    }
  }

  REQUIRE(peak_at_4s > 2000);

  // Subsequent seconds decay smoothly to silence and stop cleanly.
  int last_peak = peak_at_4s;
  for (int sec = 6; sec <= 12 && synth.IsMusicPlaying(); ++sec) {
    synth.RenderStereoS16(pcm);
    last_peak = PeakAmplitude(pcm);
  }

  REQUIRE_FALSE(synth.IsMusicPlaying());
  REQUIRE(last_peak == 0);
}

}  // namespace
}  // namespace kellogg::audio
