#ifndef KELLOGG_PRESENTATION_PALETTE_H_
#define KELLOGG_PRESENTATION_PALETTE_H_

#include <cstdint>

#include "assets/pcc.h"
#include "engine/framebuffer.h"

namespace kellogg::presentation {

// Gameplay palette layout (see docs/03-graphics-and-rendering.md §4):
// indices 0..127 are normal colors, 128..255 their underwater variants.
inline constexpr std::uint8_t kAboveWaterIndexMask = 0x7FU;
inline constexpr std::uint8_t kUnderwaterIndexBit = 0x80U;
inline constexpr std::uint8_t kWhiteFlashIndex = 127U;
inline constexpr std::uint8_t kBackgroundIndex = 0U;

[[nodiscard]] engine::RgbaPalette ToRgbaPalette(
  const assets::Palette& palette
) noexcept;

}  // namespace kellogg::presentation

#endif
