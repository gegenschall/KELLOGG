#include "game/audio_controller.h"

#include <cstddef>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"

namespace kellogg::game {

AudioController::AudioController(
  const assets::FloppyArchive& archive,
  audio::TfmxSynthesizer& synthesizer
) noexcept
    : archive_(archive), synthesizer_(synthesizer) {}

void AudioController::EnsureBankLoaded(assets::AudioBankId bank_id) {
  if (loaded_bank_ == bank_id) {
    return;
  }

  const auto idx = static_cast<std::size_t>(bank_id);
  if (!banks_[idx].has_value()) {
    banks_[idx] = assets::LoadAudioBank(archive_, bank_id);
  }

  synthesizer_.LoadBank(*banks_[idx]);
  loaded_bank_ = bank_id;
}

void AudioController::PlayTrack(audio::MusicTrack track, bool loop) {
  const auto& spec = audio::MusicSpec(track);
  PlayBankSubsong(spec.bank, spec.subsong, loop);
}

void AudioController::PlayBankSubsong(
  assets::AudioBankId bank_id,
  int subsong,
  bool loop
) {
  const bool same_bank = (loaded_bank_ == bank_id);
  EnsureBankLoaded(bank_id);

  if (
    same_bank && synthesizer_.IsMusicPlaying() &&
    synthesizer_.CurrentSubsong() == subsong
  ) {
    synthesizer_.SetMusicLoop(loop);
    return;
  }

  synthesizer_.PlaySubsong(subsong, loop);
}

void AudioController::StopMusic() noexcept {
  synthesizer_.StopMusic();
}

void AudioController::TriggerSfx(std::size_t sfx_index) {
  EnsureBankLoaded(assets::AudioBankId::kOngame2);
  synthesizer_.TriggerSfx(sfx_index);
}

void AudioController::TriggerSfx(audio::SfxId sfx) {
  TriggerSfx(static_cast<std::size_t>(sfx));
}

void AudioController::SetMusicEnabled(bool enabled) noexcept {
  synthesizer_.SetMusicEnabled(enabled);
}

void AudioController::SetSfxEnabled(bool enabled) noexcept {
  synthesizer_.SetSfxEnabled(enabled);
}

bool AudioController::MusicEnabled() const noexcept {
  return synthesizer_.MusicEnabled();
}

bool AudioController::SfxEnabled() const noexcept {
  return synthesizer_.SfxEnabled();
}

}  // namespace kellogg::game
