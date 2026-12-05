#ifndef KELLOGG_PRESENTATION_PALETTE_H_
#define KELLOGG_PRESENTATION_PALETTE_H_

#include <cstddef>
#include <cstdint>

#include "assets/pcc.h"
#include "engine/framebuffer.h"
#include "engine/palette_fader.h"

namespace kellogg::presentation {

// Gameplay palette layout (see docs/03-graphics-and-rendering.md §4):
// indices 0..127 are normal colors, 128..255 their underwater variants.
// Bands 0..63 and 128..191 are the playfield; 64..127 and 192..255 hold the
// HUD/Chocos bands preserved by partial fade-outs (FUN_1000_25b2(0, N)).
inline constexpr std::uint8_t kAboveWaterIndexMask = 0x7FU;
inline constexpr std::uint8_t kKeepAllIndexBits = 0xFFU;
inline constexpr std::uint8_t kUnderwaterIndexBit = 0x80U;
inline constexpr std::uint8_t kWhiteFlashIndex = 127U;
inline constexpr std::uint8_t kBackgroundIndex = 0U;
inline constexpr std::size_t kPlayfieldFadeEnd = 64U;
inline constexpr std::size_t kUnderwaterFadeStart = 128U;
inline constexpr std::size_t kUnderwaterFadeEnd = 192U;

// Palette-index bitmask applied when blitting tiles: strips bit 7 above water
// and preserves all 8 bits below water.
[[nodiscard]] constexpr std::uint8_t TileIndexMask(bool underwater) noexcept {
  return underwater ? kKeepAllIndexBits : kAboveWaterIndexMask;
}

[[nodiscard]] engine::RgbaPalette ToRgbaPalette(
  const assets::Palette& palette
) noexcept;

// Mask with bits set for the gameplay playfield bands (0..63 and 128..191),
// preserving HUD/Chocos entries during partial fade-outs.
[[nodiscard]] engine::PaletteMask GameplayPlayfieldFadeMask() noexcept;

}  // namespace kellogg::presentation

#endif
