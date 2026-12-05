#ifndef KELLOGG_AUDIO_TFMX_SYNTHESIZER_H_
#define KELLOGG_AUDIO_TFMX_SYNTHESIZER_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "assets/tfmx.h"

namespace kellogg::audio {

inline constexpr int kDefaultSampleRate = 48000;
inline constexpr int kAudioChannels = 2;

// Thread-safe TFMX Pro music + Channel-3 SFX synthesizer backed by
// libtfmxaudiodecoder. Completely SDL-free.
class TfmxSynthesizer {
 public:
  explicit TfmxSynthesizer(int sample_rate = kDefaultSampleRate);
  ~TfmxSynthesizer();

  TfmxSynthesizer(const TfmxSynthesizer&) = delete;
  TfmxSynthesizer& operator=(const TfmxSynthesizer&) = delete;
  TfmxSynthesizer(TfmxSynthesizer&&) = delete;
  TfmxSynthesizer& operator=(TfmxSynthesizer&&) = delete;

  // Loads both music and SFX from `bank` (clears SFX if the bank has none).
  void LoadBank(const assets::TfmxBank& bank);
  // Loads only the music decoders from `bank`, preserving the active SFX bank.
  void LoadMusicBank(const assets::TfmxBank& bank);
  // Loads only the SFX decoders from `bank`, preserving the active music bank.
  void LoadSfxBank(const assets::TfmxBank& bank);

  bool PlaySubsong(int subsong, bool loop = true);
  void SetMusicLoop(bool loop) noexcept;
  void StopMusic() noexcept;

  bool TriggerSfx(std::size_t sfx_index);
  void StopSfx() noexcept;

  void SetMusicEnabled(bool enabled) noexcept;
  void SetSfxEnabled(bool enabled) noexcept;

  [[nodiscard]] int SampleRate() const noexcept;
  [[nodiscard]] int SubsongCount() const noexcept;
  [[nodiscard]] std::size_t SfxCount() const noexcept;
  [[nodiscard]] bool MusicEnabled() const noexcept;
  [[nodiscard]] bool SfxEnabled() const noexcept;
  [[nodiscard]] bool IsMusicPlaying() const noexcept;
  [[nodiscard]] bool IsSfxPlaying() const noexcept;
  [[nodiscard]] int CurrentSubsong() const noexcept;

  // Fills interleaved 16-bit signed stereo PCM (`frames * 2` samples).
  void RenderStereoS16(std::span<std::int16_t> interleaved_pcm) noexcept;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace kellogg::audio

#endif
