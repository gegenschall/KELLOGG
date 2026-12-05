#include "presentation/large_font_renderer.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "assets/asset_types.h"
#include "engine/blitter.h"
#include "presentation/surface_views.h"
#include "presentation/text_encoding.h"

namespace kellogg::presentation {
namespace {

constexpr int kCenterDivisor = 2;
constexpr std::string_view kFon2Chars =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:!?-        1234567890";

}  // namespace

LargeFontRenderer::LargeFontRenderer(assets::LargeFontAssets assets)
    : assets_(std::move(assets)) {}

int LargeFontRenderer::MeasureWidth(std::string_view text) const noexcept {
  return CountNormalizedChars(text) * kGlyphWidth;
}

void LargeFontRenderer::Draw(
  engine::Blitter& blitter,
  int x,
  int y,
  std::string_view text
) const noexcept {
  const engine::SurfaceView surface = AsSurface(assets_.sheet);
  int cursor_x = x;
  std::size_t pos = 0;
  while (pos < text.size()) {
    const std::uint8_t ch = NextNormalizedChar(text, pos);
    const std::size_t idx = kFon2Chars.find(static_cast<char>(ch));
    if (idx != std::string_view::npos) {
      const int col = static_cast<int>(idx) % kColumns;
      const int row = static_cast<int>(idx) / kColumns;
      const engine::Rect src_rect{
        .x = col * kGlyphWidth,
        .y = row * kGlyphHeight,
        .width = kGlyphWidth,
        .height = kGlyphHeight,
      };
      blitter.BlitOpaque(surface, src_rect, cursor_x, y);
    }

    cursor_x += kGlyphWidth;
  }
}

void LargeFontRenderer::DrawCentered(
  engine::Blitter& blitter,
  int center_x,
  int y,
  std::string_view text
) const noexcept {
  const int width = MeasureWidth(text);
  Draw(blitter, center_x - (width / kCenterDivisor), y, text);
}

}  // namespace kellogg::presentation
