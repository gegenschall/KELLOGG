#ifndef KELLOGG_GAME_AUDIO_CONTROLLER_H_
#define KELLOGG_GAME_AUDIO_CONTROLLER_H_

#include <array>
#include <cstddef>
#include <optional>

#include "assets/asset_catalog.h"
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

  void EnsureBankLoaded(assets::AudioBankId bank_id);
  void PlayTrack(audio::MusicTrack track, bool loop = true);
  void PlayBankSubsong(
    assets::AudioBankId bank_id,
    int subsong,
    bool loop = true
  );
  void StopMusic() noexcept;

  void TriggerSfx(std::size_t sfx_index);
  void TriggerSfx(audio::SfxId sfx);

  void SetMusicEnabled(bool enabled) noexcept;
  void SetSfxEnabled(bool enabled) noexcept;
  [[nodiscard]] bool MusicEnabled() const noexcept;
  [[nodiscard]] bool SfxEnabled() const noexcept;

 private:
  audio::TfmxSynthesizer& synthesizer_;
  std::array<assets::TfmxBank, assets::kAudioBankCount> banks_;
  std::optional<assets::AudioBankId> loaded_music_bank_;
};

}  // namespace kellogg::game

#endif
