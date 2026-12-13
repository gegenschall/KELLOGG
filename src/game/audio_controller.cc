#include "game/audio_controller.h"

#include <cstddef>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"

namespace kellogg::game {

AudioController::AudioController(
  const assets::FloppyArchive& archive,
  audio::TfmxSynthesizer& synthesizer
)
    : synthesizer_(synthesizer),
      banks_{
        assets::LoadAudioBank(archive, assets::AudioBankId::kTitel),
        assets::LoadAudioBank(archive, assets::AudioBankId::kTitel2),
        assets::LoadAudioBank(archive, assets::AudioBankId::kOngame2),
      } {
  synthesizer_.LoadSfxBank(
    banks_[static_cast<std::size_t>(assets::AudioBankId::kOngame2)]
  );
}

void AudioController::EnsureBankLoaded(assets::AudioBankId bank_id) {
  if (loaded_music_bank_ == bank_id) {
    return;
  }

  const auto idx = static_cast<std::size_t>(bank_id);
  synthesizer_.LoadMusicBank(banks_[idx]);
  loaded_music_bank_ = bank_id;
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
  const bool same_bank = (loaded_music_bank_ == bank_id);
  EnsureBankLoaded(bank_id);

  if (
    loop && same_bank && synthesizer_.IsMusicPlaying() &&
    synthesizer_.CurrentSubsong() == subsong
  ) {
    synthesizer_.SetMusicLoop(true);
    return;
  }

  synthesizer_.PlaySubsong(subsong, loop);
}

void AudioController::TriggerSfx(audio::SfxId sfx) {
  synthesizer_.TriggerSfx(static_cast<std::size_t>(sfx));
}

}  // namespace kellogg::game
