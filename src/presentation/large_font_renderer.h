#ifndef KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_

#include <string_view>

#include "assets/pcc.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Renders FON_2.PCC (16x15 glyphs in a 20x3 grid, opaque blit).
inline constexpr int kLargeFontGlyphWidth = 16;
inline constexpr int kLargeFontGlyphHeight = 15;
inline constexpr int kLargeFontColumns = 20;

[[nodiscard]] int MeasureLargeFontWidth(std::string_view text) noexcept;

void DrawLargeText(
  engine::Blitter& blitter,
  const assets::PccImage& sheet,
  int x,
  int y,
  std::string_view text
) noexcept;

void DrawLargeTextCentered(
  engine::Blitter& blitter,
  const assets::PccImage& sheet,
  int center_x,
  int y,
  std::string_view text
) noexcept;

}  // namespace kellogg::presentation

#endif
