#ifndef KELLOGG_ENGINE_PALETTE_FADER_H_
#define KELLOGG_ENGINE_PALETTE_FADER_H_

#include "engine/framebuffer.h"

namespace kellogg::engine {

class PaletteFader {
 public:
  void SetImmediate(const RgbaPalette& palette) noexcept;

  void StartFadeTo(const RgbaPalette& target, int duration_frames) noexcept;

  // Fades to black: when fade_all is false, preserves HUD/Chocos bands
  // (64..127 and 192..255), matching FUN_1000_25b2(0, N).
  void StartFadeOut(int duration_frames, bool fade_all = true) noexcept;

  // Advances by one 70 Hz tick. Returns true while active or on completion.
  bool Step() noexcept;

  [[nodiscard]] bool Active() const noexcept {
    return remaining_frames_ > 0;
  }

  [[nodiscard]] const RgbaPalette& Current() const noexcept {
    return current_;
  }

 private:
  RgbaPalette start_{};
  RgbaPalette target_{};
  RgbaPalette current_{};
  int total_frames_ = 0;
  int remaining_frames_ = 0;
};

}  // namespace kellogg::engine

#endif
