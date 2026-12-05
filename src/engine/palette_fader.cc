#include "engine/palette_fader.h"

#include <cstddef>
#include <cstdint>

#include "engine/framebuffer.h"

namespace kellogg::engine {
namespace {

constexpr std::size_t kPlayfieldBandEnd = 64;
constexpr std::size_t kUnderwaterBandStart = 128;
constexpr std::size_t kUnderwaterBandEnd = 192;

std::uint8_t
LerpChannel(std::uint8_t from, std::uint8_t to, int step, int total) noexcept {
  const int start = static_cast<int>(from);
  const int end = static_cast<int>(to);
  return static_cast<std::uint8_t>(start + ((end - start) * step) / total);
}

}  // namespace

void PaletteFader::SetImmediate(const RgbaPalette& palette) noexcept {
  start_ = palette;
  target_ = palette;
  current_ = palette;
  total_frames_ = 0;
  remaining_frames_ = 0;
}

void PaletteFader::StartFadeTo(
  const RgbaPalette& target,
  int duration_frames
) noexcept {
  if (duration_frames <= 0) {
    SetImmediate(target);
    return;
  }

  start_ = current_;
  target_ = target;
  total_frames_ = duration_frames;
  remaining_frames_ = duration_frames;
}

void PaletteFader::StartFadeOut(int duration_frames, bool fade_all) noexcept {
  RgbaPalette target = current_;
  for (std::size_t i = 0; i < kIndexedPaletteSize; ++i) {
    const bool in_playfield =
      (i < kPlayfieldBandEnd) ||
      (i >= kUnderwaterBandStart && i < kUnderwaterBandEnd);
    if (fade_all || in_playfield) {
      target[i] = {0, 0, 0, kOpaqueAlpha};
    }
  }

  StartFadeTo(target, duration_frames);
}

bool PaletteFader::Step() noexcept {
  if (remaining_frames_ <= 0) {
    return false;
  }

  --remaining_frames_;
  const int elapsed = total_frames_ - remaining_frames_;
  for (std::size_t i = 0; i < kIndexedPaletteSize; ++i) {
    current_[i] = {
      LerpChannel(start_[i].r, target_[i].r, elapsed, total_frames_),
      LerpChannel(start_[i].g, target_[i].g, elapsed, total_frames_),
      LerpChannel(start_[i].b, target_[i].b, elapsed, total_frames_),
      kOpaqueAlpha,
    };
  }

  return true;
}

}  // namespace kellogg::engine
