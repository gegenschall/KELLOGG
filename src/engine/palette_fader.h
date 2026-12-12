#ifndef KELLOGG_ENGINE_PALETTE_FADER_H_
#define KELLOGG_ENGINE_PALETTE_FADER_H_

#include <bitset>

#include "engine/framebuffer.h"

namespace kellogg::engine {

using PaletteMask = std::bitset<kIndexedPaletteSize>;

class PaletteFader {
 public:
  void SetImmediate(const RgbaPalette& palette) noexcept;

  void StartFadeTo(const RgbaPalette& target, int duration_frames) noexcept;

  // Fades every palette entry to black.
  void StartFadeOut(int duration_frames) noexcept;

  // Fades only palette entries whose bit is set in `fade_mask` to black,
  // preserving all other indices.
  void StartFadeOut(int duration_frames, const PaletteMask& fade_mask) noexcept;

  // Advances by one 70 Hz tick. Returns true while active or on completion.
  bool Step() noexcept;

  // Completes any active fade immediately by snapping to the target palette.
  void Finish() noexcept;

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
