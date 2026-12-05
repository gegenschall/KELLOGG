#include "audio/tfmx_synthesizer.h"

#include <tfmxaudiodecoder.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "assets/tfmx.h"
#include "audio/tfmx_module_builder.h"

namespace kellogg::audio {
namespace {

constexpr int kMinSampleRate = 8000;
constexpr int kMaxSampleRate = 192000;
constexpr int kBitsPerSample = 16;
constexpr int kMusicPanning = 75;
constexpr int kSfxPanning = 50;
constexpr unsigned int kSfxVoiceChannel = 3U;
constexpr int kTfmxTickHz = 50;
constexpr std::size_t kMixChunkFrames = 512;
constexpr std::size_t kMixChunkSamples =
  kMixChunkFrames * static_cast<std::size_t>(kAudioChannels);

struct DecoderDeleter {
  void operator()(void* ptr) const noexcept {
    if (ptr != nullptr) {
      tfmxdec_delete(ptr);
    }
  }
};

using DecoderHandle = std::unique_ptr<void, DecoderDeleter>;

DecoderHandle CreateDecoder(
  std::span<std::uint8_t> tfhd,
  int sample_rate,
  int panning,
  bool loop
) {
  DecoderHandle decoder(tfmxdec_new());
  if (!decoder) {
    throw std::runtime_error("Failed to allocate TFMX decoder");
  }

  tfmxdec_mixer_init(
    decoder.get(),
    sample_rate,
    kBitsPerSample,
    kAudioChannels,
    0,
    panning
  );
  tfmxdec_set_loop_mode(decoder.get(), loop ? 1 : 0);

  if (
    tfmxdec_init(
      decoder.get(),
      tfhd.data(),
      static_cast<std::uint32_t>(tfhd.size()),
      0
    ) == 0
  ) {
    return nullptr;
  }

  return decoder;
}

std::int16_t ClampS16(std::int32_t value) noexcept {
  constexpr std::int32_t kMinS16 = std::numeric_limits<std::int16_t>::min();
  constexpr std::int32_t kMaxS16 = std::numeric_limits<std::int16_t>::max();
  return static_cast<std::int16_t>(std::clamp(value, kMinS16, kMaxS16));
}

}  // namespace

struct TfmxSynthesizer::Impl {
  const int sample_rate;
  mutable std::mutex mutex;

  DecoderHandle music_dec;
  DecoderHandle sfx_dec;
  int subsong_count = 0;
  std::vector<assets::TfmxSfxEntry> sfx_entries;

  bool music_enabled = true;
  bool sfx_enabled = true;
  bool music_playing = false;
  bool music_loop = true;
  int current_subsong = -1;

  std::uint8_t active_sfx_priority = 0;
  int sfx_lock_frames_remaining = 0;
  int sfx_render_frames_remaining = 0;

  explicit Impl(int rate) : sample_rate(rate) {
    if (rate < kMinSampleRate || rate > kMaxSampleRate) {
      throw std::invalid_argument("TFMX sample rate out of range");
    }
  }

  void ReleaseSfxLockLocked() noexcept {
    sfx_lock_frames_remaining = 0;
    active_sfx_priority = 0;

    if (music_dec) {
      tfmxdec_mute_voice(music_dec.get(), false, kSfxVoiceChannel);
    }
  }
};

TfmxSynthesizer::TfmxSynthesizer(int sample_rate)
    : impl_(std::make_unique<Impl>(sample_rate)) {}

TfmxSynthesizer::~TfmxSynthesizer() = default;

void TfmxSynthesizer::LoadBank(const assets::TfmxBank& bank) {
  std::vector<std::uint8_t> music_tfhd = WrapMusicAsTfhd(bank);
  DecoderHandle new_music =
    CreateDecoder(music_tfhd, impl_->sample_rate, kMusicPanning, true);
  if (!new_music) {
    throw std::runtime_error("Failed to initialize TFMX music bank");
  }

  DecoderHandle new_sfx;
  std::vector<assets::TfmxSfxEntry> entries;

  if (!bank.sfx_entries.empty()) {
    std::vector<std::uint8_t> sfx_tfhd = BuildSfxModuleAsTfhd(bank);
    new_sfx = CreateDecoder(sfx_tfhd, impl_->sample_rate, kSfxPanning, false);
    if (new_sfx) {
      const std::size_t count =
        std::min(bank.sfx_entries.size(), kMaxSyntheticSfxSlots);
      entries.assign(
        bank.sfx_entries.begin(),
        bank.sfx_entries.begin() + static_cast<std::ptrdiff_t>(count)
      );
    }
  }

  std::scoped_lock lock(impl_->mutex);
  impl_->music_dec = std::move(new_music);
  impl_->sfx_dec = std::move(new_sfx);
  impl_->subsong_count = tfmxdec_songs(impl_->music_dec.get());
  impl_->sfx_entries = std::move(entries);
  impl_->music_playing = false;
  impl_->current_subsong = -1;
  impl_->sfx_lock_frames_remaining = 0;
  impl_->sfx_render_frames_remaining = 0;
  impl_->active_sfx_priority = 0;
}

bool TfmxSynthesizer::PlaySubsong(int subsong, bool loop) {
  std::scoped_lock lock(impl_->mutex);
  if (!impl_->music_dec || subsong < 0 || subsong >= impl_->subsong_count) {
    return false;
  }

  tfmxdec_set_loop_mode(impl_->music_dec.get(), loop ? 1 : 0);

  if (tfmxdec_reinit(impl_->music_dec.get(), subsong) == 0) {
    return false;
  }

  impl_->music_loop = loop;
  impl_->music_playing = true;
  impl_->current_subsong = subsong;
  tfmxdec_mute_voice(
    impl_->music_dec.get(),
    impl_->sfx_lock_frames_remaining > 0,
    kSfxVoiceChannel
  );

  return true;
}

void TfmxSynthesizer::SetMusicLoop(bool loop) noexcept {
  std::scoped_lock lock(impl_->mutex);
  impl_->music_loop = loop;

  if (impl_->music_dec) {
    tfmxdec_set_loop_mode(impl_->music_dec.get(), loop ? 1 : 0);
  }
}

void TfmxSynthesizer::StopMusic() noexcept {
  std::scoped_lock lock(impl_->mutex);
  impl_->music_playing = false;
  impl_->current_subsong = -1;
}

bool TfmxSynthesizer::TriggerSfx(std::size_t sfx_index) {
  std::scoped_lock lock(impl_->mutex);
  if (
    !impl_->sfx_enabled || !impl_->sfx_dec ||
    sfx_index >= impl_->sfx_entries.size()
  ) {
    return false;
  }

  const assets::TfmxSfxEntry& entry = impl_->sfx_entries[sfx_index];
  if (
    impl_->sfx_lock_frames_remaining > 0 &&
    entry.priority < impl_->active_sfx_priority
  ) {
    return false;
  }

  if (tfmxdec_reinit(impl_->sfx_dec.get(), static_cast<int>(sfx_index)) == 0) {
    return false;
  }

  const int lock_frames =
    (static_cast<int>(entry.duration) * impl_->sample_rate) / kTfmxTickHz;
  impl_->active_sfx_priority = entry.priority;
  impl_->sfx_lock_frames_remaining = std::max(1, lock_frames);
  impl_->sfx_render_frames_remaining =
    std::max(impl_->sfx_lock_frames_remaining, impl_->sample_rate);

  if (impl_->music_dec) {
    tfmxdec_mute_voice(impl_->music_dec.get(), true, kSfxVoiceChannel);
  }

  return true;
}

void TfmxSynthesizer::StopSfx() noexcept {
  std::scoped_lock lock(impl_->mutex);
  impl_->sfx_render_frames_remaining = 0;
  impl_->ReleaseSfxLockLocked();
}

void TfmxSynthesizer::SetMusicEnabled(bool enabled) noexcept {
  std::scoped_lock lock(impl_->mutex);
  impl_->music_enabled = enabled;
}

void TfmxSynthesizer::SetSfxEnabled(bool enabled) noexcept {
  std::scoped_lock lock(impl_->mutex);
  impl_->sfx_enabled = enabled;

  if (!enabled) {
    impl_->sfx_render_frames_remaining = 0;
    impl_->ReleaseSfxLockLocked();
  }
}

int TfmxSynthesizer::SampleRate() const noexcept {
  return impl_->sample_rate;
}

int TfmxSynthesizer::SubsongCount() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->subsong_count;
}

std::size_t TfmxSynthesizer::SfxCount() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->sfx_entries.size();
}

bool TfmxSynthesizer::MusicEnabled() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->music_enabled;
}

bool TfmxSynthesizer::SfxEnabled() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->sfx_enabled;
}

bool TfmxSynthesizer::IsMusicPlaying() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->music_playing;
}

bool TfmxSynthesizer::IsSfxPlaying() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->sfx_render_frames_remaining > 0;
}

int TfmxSynthesizer::CurrentSubsong() const noexcept {
  std::scoped_lock lock(impl_->mutex);
  return impl_->current_subsong;
}

void TfmxSynthesizer::RenderStereoS16(
  std::span<std::int16_t> interleaved_pcm
) noexcept {
  std::fill(interleaved_pcm.begin(), interleaved_pcm.end(), std::int16_t{0});

  const std::size_t total_samples =
    (interleaved_pcm.size() / static_cast<std::size_t>(kAudioChannels)) *
    static_cast<std::size_t>(kAudioChannels);
  if (total_samples == 0U) {
    return;
  }

  std::array<std::int16_t, kMixChunkSamples> sfx_chunk{};
  std::scoped_lock lock(impl_->mutex);

  std::size_t offset = 0;
  while (offset < total_samples) {
    const std::size_t chunk_samples =
      std::min(total_samples - offset, kMixChunkSamples);
    const auto chunk_bytes =
      static_cast<std::uint32_t>(chunk_samples * sizeof(std::int16_t));
    const int chunk_frames = static_cast<int>(
      chunk_samples / static_cast<std::size_t>(kAudioChannels)
    );
    std::int16_t* dst = interleaved_pcm.data() + offset;

    if (impl_->music_enabled && impl_->music_playing && impl_->music_dec) {
      tfmxdec_buffer_fill(impl_->music_dec.get(), dst, chunk_bytes);

      if (!impl_->music_loop && tfmxdec_song_end(impl_->music_dec.get()) != 0) {
        impl_->music_playing = false;
        impl_->current_subsong = -1;
      }
    }

    if (
      impl_->sfx_enabled && impl_->sfx_render_frames_remaining > 0 &&
      impl_->sfx_dec
    ) {
      tfmxdec_buffer_fill(impl_->sfx_dec.get(), sfx_chunk.data(), chunk_bytes);

      for (std::size_t i = 0; i < chunk_samples; ++i) {
        const std::int32_t mixed = static_cast<std::int32_t>(dst[i]) +
                                   static_cast<std::int32_t>(sfx_chunk[i]);
        dst[i] = ClampS16(mixed);
      }

      if (impl_->sfx_lock_frames_remaining > 0) {
        impl_->sfx_lock_frames_remaining =
          std::max(0, impl_->sfx_lock_frames_remaining - chunk_frames);
        if (impl_->sfx_lock_frames_remaining == 0) {
          impl_->ReleaseSfxLockLocked();
        }
      }

      impl_->sfx_render_frames_remaining =
        std::max(0, impl_->sfx_render_frames_remaining - chunk_frames);
      if (
        impl_->sfx_render_frames_remaining == 0 ||
        tfmxdec_song_end(impl_->sfx_dec.get()) != 0
      ) {
        impl_->sfx_render_frames_remaining = 0;
        impl_->ReleaseSfxLockLocked();
      }
    }

    offset += chunk_samples;
  }
}

}  // namespace kellogg::audio
