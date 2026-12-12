#include "presentation/large_font_renderer.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "assets/pcc.h"
#include "assets/text_encoding.h"
#include "engine/blitter.h"
#include "presentation/surface_views.h"

namespace kellogg::presentation {
namespace {

constexpr int kCenterDivisor = 2;
constexpr std::string_view kFon2Chars =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:!?-        1234567890";

}  // namespace

int MeasureLargeFontWidth(std::string_view text) noexcept {
  return assets::CountNormalizedChars(text) * kLargeFontGlyphWidth;
}

void DrawLargeText(
  engine::Blitter& blitter,
  const assets::PccImage& sheet,
  int x,
  int y,
  std::string_view text
) noexcept {
  const engine::SurfaceView surface = AsSurface(sheet);
  int cursor_x = x;
  std::size_t pos = 0;
  while (pos < text.size()) {
    const std::uint8_t ch = assets::NextNormalizedChar(text, pos);
    const std::size_t idx = kFon2Chars.find(static_cast<char>(ch));
    if (idx != std::string_view::npos) {
      const int col = static_cast<int>(idx) % kLargeFontColumns;
      const int row = static_cast<int>(idx) / kLargeFontColumns;
      const engine::Rect src_rect{
        .x = col * kLargeFontGlyphWidth,
        .y = row * kLargeFontGlyphHeight,
        .width = kLargeFontGlyphWidth,
        .height = kLargeFontGlyphHeight,
      };
      blitter.BlitOpaque(surface, src_rect, cursor_x, y);
    }

    cursor_x += kLargeFontGlyphWidth;
  }
}

void DrawLargeTextCentered(
  engine::Blitter& blitter,
  const assets::PccImage& sheet,
  int center_x,
  int y,
  std::string_view text
) noexcept {
  const int width = MeasureLargeFontWidth(text);
  DrawLargeText(blitter, sheet, center_x - (width / kCenterDivisor), y, text);
}

}  // namespace kellogg::presentation
