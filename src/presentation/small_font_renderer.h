#ifndef KELLOGG_PRESENTATION_SMALL_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_SMALL_FONT_RENDERER_H_

#include <string_view>

#include "assets/asset_types.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Renders FON_1.PCC + FON_1B.PCC (8x7 glyphs, 9 px sheet stride, index 0 key).
inline constexpr int kSmallFontGlyphWidth = 8;
inline constexpr int kSmallFontGlyphHeight = 7;
inline constexpr int kSmallFontSheetStride = 9;
inline constexpr int kSmallFontDefaultAdvance = 9;

[[nodiscard]] int MeasureSmallFontWidth(
  std::string_view text,
  int advance = kSmallFontDefaultAdvance
) noexcept;

void DrawSmallText(
  engine::Blitter& blitter,
  const assets::SmallFontAssets& font,
  int x,
  int y,
  std::string_view text,
  int advance = kSmallFontDefaultAdvance
) noexcept;

void DrawSmallTextCentered(
  engine::Blitter& blitter,
  const assets::SmallFontAssets& font,
  int center_x,
  int y,
  std::string_view text,
  int advance = kSmallFontDefaultAdvance
) noexcept;

}  // namespace kellogg::presentation

#endif
