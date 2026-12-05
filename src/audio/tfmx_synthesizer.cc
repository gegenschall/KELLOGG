#include "audio/tfmx_synthesizer.h"

#include <tfmxaudiodecoder.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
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
constexpr unsigned int kSfxChannelMask = 3U;
constexpr int kTfmxTickHz = 50;
constexpr int kFadeOutFrames = 256;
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

  tfmxdec_set_loop_mode(decoder.get(), loop ? 1 : 0);
  return decoder;
}

std::int16_t ClampS16(std::int32_t value) noexcept {
  constexpr std::int32_t kMinS16 = std::numeric_limits<std::int16_t>::min();
  constexpr std::int32_t kMaxS16 = std::numeric_limits<std::int16_t>::max();
  return static_cast<std::int16_t>(std::clamp(value, kMinS16, kMaxS16));
}

void ApplyLinearFadeOut(
  std::span<std::int16_t> stereo_samples,
  int& fade_frames_remaining
) noexcept {
  const std::size_t frames =
    stereo_samples.size() / static_cast<std::size_t>(kAudioChannels);
  for (std::size_t frame = 0; frame < frames; ++frame) {
    const std::int32_t gain_num =
      fade_frames_remaining > 0 ? fade_frames_remaining - 1 : 0;
    const std::size_t idx = frame * static_cast<std::size_t>(kAudioChannels);
    for (int ch = 0; ch < kAudioChannels; ++ch) {
      const std::int32_t scaled =
        (static_cast<std::int32_t>(
           stereo_samples[idx + static_cast<std::size_t>(ch)]
         ) *
          gain_num) /
        kFadeOutFrames;
      stereo_samples[idx + static_cast<std::size_t>(ch)] = ClampS16(scaled);
    }

    if (fade_frames_remaining > 0) {
      --fade_frames_remaining;
    }
  }
}

}  // namespace

struct TfmxSynthesizer::Impl {
  const int sample_rate;

  // Serializes game/control-thread calls that own the spare decoders so heavy
  // libtfmx reinit/init/destruction work never blocks the audio thread.
  mutable std::mutex control_mutex;
  DecoderHandle music_spare;
  DecoderHandle sfx_spare;
  int control_subsong_count = 0;
  std::vector<assets::TfmxSfxEntry> control_sfx_entries;

  // Held only for O(1) swaps and flag updates on the control side, and
  // acquired with try_to_lock on the real-time audio callback thread.
  mutable std::mutex audio_mutex;
  DecoderHandle music_dec;
  DecoderHandle sfx_dec;
  int subsong_count = 0;
  std::size_t sfx_count = 0;

  bool music_enabled = true;
  bool sfx_enabled = true;
  bool music_playing = false;
  bool music_loop = true;
  int current_subsong = -1;
  int music_fade_out_frames = 0;

  std::uint8_t active_sfx_priority = 0;
  std::optional<unsigned int> active_sfx_channel;
  int sfx_lock_frames_remaining = 0;
  int sfx_render_frames_remaining = 0;
  int sfx_fade_out_frames = 0;

  explicit Impl(int rate) : sample_rate(rate) {
    if (rate < kMinSampleRate || rate > kMaxSampleRate) {
      throw std::invalid_argument("TFMX sample rate out of range");
    }
  }

  void ReleaseSfxLockLocked() noexcept {
    sfx_lock_frames_remaining = 0;
    active_sfx_priority = 0;

    if (music_dec && active_sfx_channel.has_value()) {
      tfmxdec_mute_voice(music_dec.get(), false, *active_sfx_channel);
    }

    active_sfx_channel.reset();
  }
};

TfmxSynthesizer::TfmxSynthesizer(int sample_rate)
    : impl_(std::make_unique<Impl>(sample_rate)) {}

TfmxSynthesizer::~TfmxSynthesizer() = default;

void TfmxSynthesizer::LoadBank(const assets::TfmxBank& bank) {
  LoadMusicBank(bank);
  LoadSfxBank(bank);
}

void TfmxSynthesizer::LoadMusicBank(const assets::TfmxBank& bank) {
  std::vector<std::uint8_t> music_tfhd = WrapMusicAsTfhd(bank);
  DecoderHandle new_active =
    CreateDecoder(music_tfhd, impl_->sample_rate, kMusicPanning, true);
  if (!new_active) {
    throw std::runtime_error("Failed to initialize TFMX music bank");
  }

  DecoderHandle new_spare =
    CreateDecoder(music_tfhd, impl_->sample_rate, kMusicPanning, true);
  if (!new_spare) {
    throw std::runtime_error("Failed to initialize TFMX spare music decoder");
  }

  const int new_subsong_count = tfmxdec_songs(new_active.get());

  std::scoped_lock control_lock(impl_->control_mutex);
  DecoderHandle old_active;
  {
    std::scoped_lock audio_lock(impl_->audio_mutex);
    old_active = std::move(impl_->music_dec);
    impl_->music_dec = std::move(new_active);
    impl_->subsong_count = new_subsong_count;
    impl_->music_playing = false;
    impl_->music_fade_out_frames = 0;
    impl_->current_subsong = -1;
  }

  impl_->music_spare = std::move(new_spare);
  impl_->control_subsong_count = new_subsong_count;
}

void TfmxSynthesizer::LoadSfxBank(const assets::TfmxBank& bank) {
  DecoderHandle new_active;
  DecoderHandle new_spare;
  std::vector<assets::TfmxSfxEntry> entries;

  if (!bank.sfx_entries.empty()) {
    std::vector<std::uint8_t> sfx_tfhd = BuildSfxModuleAsTfhd(bank);
    new_active =
      CreateDecoder(sfx_tfhd, impl_->sample_rate, kSfxPanning, false);
    if (new_active) {
      new_spare =
        CreateDecoder(sfx_tfhd, impl_->sample_rate, kSfxPanning, false);
    }

    if (new_active && new_spare) {
      const std::size_t count =
        std::min(bank.sfx_entries.size(), kMaxSyntheticSfxSlots);
      entries.assign(
        bank.sfx_entries.begin(),
        bank.sfx_entries.begin() + static_cast<std::ptrdiff_t>(count)
      );
    } else {
      new_active.reset();
      new_spare.reset();
    }
  }

  std::scoped_lock control_lock(impl_->control_mutex);
  DecoderHandle old_active;
  {
    std::scoped_lock audio_lock(impl_->audio_mutex);
    old_active = std::move(impl_->sfx_dec);
    impl_->sfx_dec = std::move(new_active);
    impl_->sfx_count = entries.size();
    impl_->sfx_render_frames_remaining = 0;
    impl_->sfx_fade_out_frames = 0;
    impl_->ReleaseSfxLockLocked();
  }

  impl_->sfx_spare = std::move(new_spare);
  impl_->control_sfx_entries = std::move(entries);
}

bool TfmxSynthesizer::PlaySubsong(int subsong, bool loop) {
  std::scoped_lock control_lock(impl_->control_mutex);
  if (
    !impl_->music_spare || subsong < 0 ||
    subsong >= impl_->control_subsong_count
  ) {
    return false;
  }

  DecoderHandle next = std::move(impl_->music_spare);
  tfmxdec_set_loop_mode(next.get(), loop ? 1 : 0);
  if (tfmxdec_reinit(next.get(), subsong) == 0) {
    impl_->music_spare = std::move(next);
    return false;
  }

  tfmxdec_set_loop_mode(next.get(), loop ? 1 : 0);

  {
    std::scoped_lock audio_lock(impl_->audio_mutex);
    if (impl_->sfx_lock_frames_remaining > 0 && impl_->active_sfx_channel) {
      tfmxdec_mute_voice(next.get(), true, *impl_->active_sfx_channel);
    }

    std::swap(impl_->music_dec, next);
    impl_->music_loop = loop;
    impl_->music_playing = true;
    impl_->music_fade_out_frames = 0;
    impl_->current_subsong = subsong;
  }

  impl_->music_spare = std::move(next);
  return true;
}

void TfmxSynthesizer::SetMusicLoop(bool loop) noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  impl_->music_loop = loop;

  if (impl_->music_dec) {
    tfmxdec_set_loop_mode(impl_->music_dec.get(), loop ? 1 : 0);
  }
}

void TfmxSynthesizer::StopMusic() noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  if (impl_->music_enabled && impl_->music_playing && impl_->music_dec) {
    impl_->music_fade_out_frames = kFadeOutFrames;
  }

  impl_->music_playing = false;
  impl_->current_subsong = -1;
}

bool TfmxSynthesizer::TriggerSfx(std::size_t sfx_index) {
  std::scoped_lock control_lock(impl_->control_mutex);
  if (!impl_->sfx_spare || sfx_index >= impl_->control_sfx_entries.size()) {
    return false;
  }

  const assets::TfmxSfxEntry entry = impl_->control_sfx_entries[sfx_index];
  {
    std::scoped_lock audio_lock(impl_->audio_mutex);
    if (
      !impl_->sfx_enabled || !impl_->sfx_dec ||
      (impl_->sfx_lock_frames_remaining > 0 &&
        entry.priority < impl_->active_sfx_priority)
    ) {
      return false;
    }
  }

  DecoderHandle next = std::move(impl_->sfx_spare);
  if (tfmxdec_reinit(next.get(), static_cast<int>(sfx_index)) == 0) {
    impl_->sfx_spare = std::move(next);
    return false;
  }

  const std::int64_t lock_frames_64 =
    (static_cast<std::int64_t>(entry.duration) *
      static_cast<std::int64_t>(impl_->sample_rate)) /
    kTfmxTickHz;
  const int lock_frames = static_cast<int>(
    std::clamp<std::int64_t>(lock_frames_64, 1, std::numeric_limits<int>::max())
  );
  const unsigned int sfx_channel =
    static_cast<unsigned int>(entry.channel) & kSfxChannelMask;

  bool accepted = false;
  {
    std::scoped_lock audio_lock(impl_->audio_mutex);
    if (
      impl_->sfx_enabled && impl_->sfx_dec &&
      (impl_->sfx_lock_frames_remaining == 0 ||
        entry.priority >= impl_->active_sfx_priority)
    ) {
      if (
        impl_->music_dec && impl_->active_sfx_channel.has_value() &&
        *impl_->active_sfx_channel != sfx_channel
      ) {
        tfmxdec_mute_voice(
          impl_->music_dec.get(),
          false,
          *impl_->active_sfx_channel
        );
      }

      std::swap(impl_->sfx_dec, next);
      impl_->active_sfx_priority = entry.priority;
      impl_->active_sfx_channel = sfx_channel;
      impl_->sfx_lock_frames_remaining = lock_frames;
      impl_->sfx_render_frames_remaining =
        std::max(lock_frames, impl_->sample_rate);
      impl_->sfx_fade_out_frames = 0;

      if (impl_->music_dec) {
        tfmxdec_mute_voice(impl_->music_dec.get(), true, sfx_channel);
      }

      accepted = true;
    }
  }

  impl_->sfx_spare = std::move(next);
  return accepted;
}

void TfmxSynthesizer::StopSfx() noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  if (
    impl_->sfx_enabled && impl_->sfx_render_frames_remaining > 0 &&
    impl_->sfx_dec
  ) {
    impl_->sfx_fade_out_frames =
      std::min(impl_->sfx_render_frames_remaining, kFadeOutFrames);
  }

  impl_->sfx_render_frames_remaining = 0;
  impl_->ReleaseSfxLockLocked();
}

void TfmxSynthesizer::SetMusicEnabled(bool enabled) noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  if (
    !enabled && impl_->music_enabled && impl_->music_playing && impl_->music_dec
  ) {
    impl_->music_fade_out_frames = kFadeOutFrames;
  } else if (enabled) {
    impl_->music_fade_out_frames = 0;
  }

  impl_->music_enabled = enabled;
}

void TfmxSynthesizer::SetSfxEnabled(bool enabled) noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  if (
    !enabled && impl_->sfx_enabled && impl_->sfx_render_frames_remaining > 0 &&
    impl_->sfx_dec
  ) {
    impl_->sfx_fade_out_frames =
      std::min(impl_->sfx_render_frames_remaining, kFadeOutFrames);
  } else if (enabled) {
    impl_->sfx_fade_out_frames = 0;
  }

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
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->subsong_count;
}

std::size_t TfmxSynthesizer::SfxCount() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->sfx_count;
}

bool TfmxSynthesizer::MusicEnabled() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->music_enabled;
}

bool TfmxSynthesizer::SfxEnabled() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->sfx_enabled;
}

bool TfmxSynthesizer::IsMusicPlaying() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->music_playing;
}

bool TfmxSynthesizer::IsSfxPlaying() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
  return impl_->sfx_render_frames_remaining > 0;
}

int TfmxSynthesizer::CurrentSubsong() const noexcept {
  std::scoped_lock lock(impl_->audio_mutex);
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

  std::unique_lock lock(impl_->audio_mutex, std::try_to_lock);
  if (!lock.owns_lock()) {
    return;
  }

  std::array<std::int16_t, kMixChunkSamples> sfx_chunk{};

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
    const std::span<std::int16_t> dst_span(dst, chunk_samples);

    if (impl_->music_enabled && impl_->music_playing && impl_->music_dec) {
      tfmxdec_buffer_fill(impl_->music_dec.get(), dst, chunk_bytes);

      if (!impl_->music_loop && tfmxdec_song_end(impl_->music_dec.get()) != 0) {
        impl_->music_playing = false;
        impl_->current_subsong = -1;
      }
    } else if (impl_->music_fade_out_frames > 0 && impl_->music_dec) {
      tfmxdec_buffer_fill(impl_->music_dec.get(), dst, chunk_bytes);
      ApplyLinearFadeOut(dst_span, impl_->music_fade_out_frames);
    }

    if (
      impl_->sfx_enabled && impl_->sfx_render_frames_remaining > 0 &&
      impl_->sfx_dec
    ) {
      tfmxdec_buffer_fill(impl_->sfx_dec.get(), sfx_chunk.data(), chunk_bytes);
      const std::span<std::int16_t> sfx_span(sfx_chunk.data(), chunk_samples);

      // Apply a linear fade-out over the final kFadeOutFrames of the SFX budget
      // so the voice never cuts abruptly when the budget expires.
      if (impl_->sfx_render_frames_remaining <= kFadeOutFrames + chunk_frames) {
        for (int frame = 0; frame < chunk_frames; ++frame) {
          const int rem = impl_->sfx_render_frames_remaining - frame;
          if (rem <= kFadeOutFrames) {
            const std::int32_t gain_num = rem > 0 ? rem - 1 : 0;
            const std::size_t idx = static_cast<std::size_t>(frame) *
                                    static_cast<std::size_t>(kAudioChannels);
            for (int ch = 0; ch < kAudioChannels; ++ch) {
              const std::int32_t scaled =
                (static_cast<std::int32_t>(
                   sfx_span[idx + static_cast<std::size_t>(ch)]
                 ) *
                  gain_num) /
                kFadeOutFrames;
              sfx_span[idx + static_cast<std::size_t>(ch)] = ClampS16(scaled);
            }
          }
        }
      }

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
    } else if (impl_->sfx_fade_out_frames > 0 && impl_->sfx_dec) {
      tfmxdec_buffer_fill(impl_->sfx_dec.get(), sfx_chunk.data(), chunk_bytes);
      const std::span<std::int16_t> sfx_span(sfx_chunk.data(), chunk_samples);
      ApplyLinearFadeOut(sfx_span, impl_->sfx_fade_out_frames);

      for (std::size_t i = 0; i < chunk_samples; ++i) {
        const std::int32_t mixed = static_cast<std::int32_t>(dst[i]) +
                                   static_cast<std::int32_t>(sfx_chunk[i]);
        dst[i] = ClampS16(mixed);
      }
    }

    offset += chunk_samples;
  }
}

}  // namespace kellogg::audio
