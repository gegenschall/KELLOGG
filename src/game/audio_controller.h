#ifndef KELLOGG_GAME_AUDIO_CONTROLLER_H_
#define KELLOGG_GAME_AUDIO_CONTROLLER_H_

#include <array>
#include <cstddef>
#include <optional>

#include "assets/floppy_archive.h"
#include "assets/tfmx.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"

namespace kellogg::game {

// Preloads all decoded TFMX banks at startup and drives a TfmxSynthesizer using
// typed MusicTrack and SfxId identifiers without reloading banks during SFX.
class AudioController {
 public:
  AudioController(
    const assets::FloppyArchive& archive,
    audio::TfmxSynthesizer& synthesizer
  );

  void EnsureBankLoaded(audio::AudioBankId bank_id);
  void PlayTrack(audio::MusicTrack track, bool loop = true);
  void PlayBankSubsong(
    audio::AudioBankId bank_id,
    int subsong,
    bool loop = true
  );

  void TriggerSfx(audio::SfxId sfx);

  [[nodiscard]] audio::TfmxSynthesizer& Synthesizer() noexcept {
    return synthesizer_;
  }

  [[nodiscard]] const audio::TfmxSynthesizer& Synthesizer() const noexcept {
    return synthesizer_;
  }

 private:
  audio::TfmxSynthesizer& synthesizer_;
  std::array<assets::TfmxBank, audio::kAudioBankCount> banks_;
  std::optional<audio::AudioBankId> loaded_music_bank_;
};

}  // namespace kellogg::game

#endif
