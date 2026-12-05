#include "presentation/palette.h"

#include <cstddef>

#include "assets/pcc.h"
#include "engine/framebuffer.h"
#include "engine/palette_fader.h"

namespace kellogg::presentation {

engine::RgbaPalette ToRgbaPalette(const assets::Palette& palette) noexcept {
  engine::RgbaPalette out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = {palette[i].r, palette[i].g, palette[i].b, engine::kOpaqueAlpha};
  }

  return out;
}

engine::PaletteMask GameplayPlayfieldFadeMask() noexcept {
  engine::PaletteMask mask;
  for (std::size_t i = 0; i < kPlayfieldFadeEnd; ++i) {
    mask.set(i);
  }

  for (std::size_t i = kUnderwaterFadeStart; i < kUnderwaterFadeEnd; ++i) {
    mask.set(i);
  }

  return mask;
}

}  // namespace kellogg::presentation
