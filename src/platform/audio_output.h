#ifndef KELLOGG_PLATFORM_AUDIO_OUTPUT_H_
#define KELLOGG_PLATFORM_AUDIO_OUTPUT_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>

namespace kellogg::platform {

inline constexpr int kDefaultAudioSampleRate = 48000;

// Invoked on the SDL audio callback thread to fill interleaved 16-bit signed
// stereo PCM. Must be real-time safe and should not throw.
using AudioRenderCallback = std::function<void(std::span<std::int16_t>)>;

// Thin RAII wrapper around an SDL3 playback audio stream (16-bit signed
// stereo).
class AudioOutput {
 public:
  explicit AudioOutput(
    AudioRenderCallback callback,
    int sample_rate = kDefaultAudioSampleRate,
    bool start_paused = false
  );
  ~AudioOutput();

  AudioOutput(const AudioOutput&) = delete;
  AudioOutput& operator=(const AudioOutput&) = delete;
  AudioOutput(AudioOutput&&) = delete;
  AudioOutput& operator=(AudioOutput&&) = delete;

  void SetPaused(bool paused) noexcept;

  [[nodiscard]] bool IsOpen() const noexcept;
  [[nodiscard]] int SampleRate() const noexcept;
  [[nodiscard]] std::string_view LastError() const noexcept;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::platform

#endif
