#include "platform/audio_output.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace kellogg::platform {
namespace {

constexpr int kStereoChannels = 2;
constexpr std::size_t kChunkSamples = 2048;

}  // namespace

struct AudioOutput::State {
  AudioRenderCallback callback;
  const int sample_rate;
  bool sdl_audio_initialized = false;
  SDL_AudioStream* stream = nullptr;
  std::string last_error;
  std::array<std::int16_t, kChunkSamples> scratch{};

  State(AudioRenderCallback cb, int rate, bool start_paused)
      : callback(std::move(cb)), sample_rate(rate) {
    if (!callback) {
      last_error = "Audio render callback is empty";
      return;
    }

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      last_error = SDL_GetError();
      return;
    }

    sdl_audio_initialized = true;

    const SDL_AudioSpec spec{
      .format = SDL_AUDIO_S16,
      .channels = kStereoChannels,
      .freq = sample_rate,
    };
    stream = SDL_OpenAudioDeviceStream(
      SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
      &spec,
      &AudioCallback,
      this
    );
    if (stream == nullptr) {
      last_error = SDL_GetError();
      return;
    }

    if (!start_paused && !SDL_ResumeAudioStreamDevice(stream)) {
      last_error = SDL_GetError();
      SDL_DestroyAudioStream(stream);
      stream = nullptr;
    }
  }

  ~State() {
    if (stream != nullptr) {
      SDL_DestroyAudioStream(stream);
      stream = nullptr;
    }

    if (sdl_audio_initialized) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
  }

  State(const State&) = delete;
  State& operator=(const State&) = delete;
  State(State&&) = delete;
  State& operator=(State&&) = delete;

  static void SDLCALL AudioCallback(
    void* userdata,
    SDL_AudioStream* audio_stream,
    int additional_amount,
    int /*total_amount*/
  ) noexcept {
    auto* self = static_cast<State*>(userdata);
    if (self == nullptr || additional_amount <= 0 || !self->callback) {
      return;
    }

    int remaining_bytes = additional_amount;
    const int frame_bytes =
      static_cast<int>(sizeof(std::int16_t)) * kStereoChannels;

    while (remaining_bytes >= frame_bytes) {
      const std::size_t max_bytes = self->scratch.size() * sizeof(std::int16_t);
      const std::size_t chunk_bytes =
        (std::min(static_cast<std::size_t>(remaining_bytes), max_bytes) /
          static_cast<std::size_t>(frame_bytes)) *
        static_cast<std::size_t>(frame_bytes);
      const std::size_t samples = chunk_bytes / sizeof(std::int16_t);
      const std::span<std::int16_t> slice(self->scratch.data(), samples);

      try {
        self->callback(slice);
      } catch (...) {
        std::fill(slice.begin(), slice.end(), std::int16_t{0});
      }

      (void)SDL_PutAudioStreamData(
        audio_stream,
        self->scratch.data(),
        static_cast<int>(chunk_bytes)
      );
      remaining_bytes -= static_cast<int>(chunk_bytes);
    }
  }
};

AudioOutput::AudioOutput(
  AudioRenderCallback callback,
  int sample_rate,
  bool start_paused
)
    : state_(
        std::make_unique<State>(std::move(callback), sample_rate, start_paused)
      ) {}

AudioOutput::~AudioOutput() = default;

void AudioOutput::SetPaused(bool paused) noexcept {
  if (!state_ || state_->stream == nullptr) {
    return;
  }

  if (paused) {
    (void)SDL_PauseAudioStreamDevice(state_->stream);
  } else {
    (void)SDL_ResumeAudioStreamDevice(state_->stream);
  }
}

bool AudioOutput::IsOpen() const noexcept {
  return state_ && state_->stream != nullptr;
}

int AudioOutput::SampleRate() const noexcept {
  return state_ ? state_->sample_rate : 0;
}

std::string_view AudioOutput::LastError() const noexcept {
  return state_ ? std::string_view(state_->last_error) : std::string_view{};
}

}  // namespace kellogg::platform
