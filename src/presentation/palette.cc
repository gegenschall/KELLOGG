#include "presentation/palette.h"

#include <cstddef>

#include "assets/pcc.h"
#include "engine/framebuffer.h"

namespace kellogg::presentation {

engine::RgbaPalette ToRgbaPalette(const assets::Palette& palette) noexcept {
  engine::RgbaPalette out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out[i] = {palette[i].r, palette[i].g, palette[i].b, engine::kOpaqueAlpha};
  }

  return out;
}

}  // namespace kellogg::presentation
