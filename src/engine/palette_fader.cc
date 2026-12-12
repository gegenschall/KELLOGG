#include "engine/palette_fader.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "engine/framebuffer.h"

namespace kellogg::engine {
namespace {

std::uint8_t LerpChannel(
  std::uint8_t from,
  std::uint8_t to,
  double t
) noexcept {
  return static_cast<std::uint8_t>(std::lround(
    std::lerp(static_cast<double>(from), static_cast<double>(to), t)
  ));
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

void PaletteFader::StartFadeOut(int duration_frames) noexcept {
  PaletteMask all;
  all.set();
  StartFadeOut(duration_frames, all);
}

void PaletteFader::StartFadeOut(
  int duration_frames,
  const PaletteMask& fade_mask
) noexcept {
  RgbaPalette target = current_;
  for (std::size_t i = 0; i < kIndexedPaletteSize; ++i) {
    if (fade_mask.test(i)) {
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
  const double t = static_cast<double>(total_frames_ - remaining_frames_) /
                   static_cast<double>(total_frames_);
  for (std::size_t i = 0; i < kIndexedPaletteSize; ++i) {
    current_[i] = {
      LerpChannel(start_[i].r, target_[i].r, t),
      LerpChannel(start_[i].g, target_[i].g, t),
      LerpChannel(start_[i].b, target_[i].b, t),
      kOpaqueAlpha,
    };
  }

  return true;
}

void PaletteFader::Finish() noexcept {
  if (remaining_frames_ <= 0) {
    return;
  }

  current_ = target_;
  remaining_frames_ = 0;
}

}  // namespace kellogg::engine
