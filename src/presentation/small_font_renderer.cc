#include "presentation/small_font_renderer.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "presentation/surface_views.h"
#include "presentation/text_encoding.h"

namespace kellogg::presentation {
namespace {

constexpr std::uint8_t kTransparentKey = 0;
constexpr int kCenterDivisor = 2;

constexpr int kIndexAUmlaut = 26;
constexpr int kIndexOUmlaut = 27;
constexpr int kIndexUUmlaut = 28;
constexpr int kIndexSharpS = 29;
constexpr int kIndexSpace = 30;

constexpr std::string_view kFon1BChars = "1234567890;:!\"%/()=?,.-@#";

enum class SheetKind {
  kNone,
  kLetters,
  kSymbols,
};

struct GlyphRef {
  SheetKind sheet = SheetKind::kNone;
  int index = 0;
};

GlyphRef LookupGlyph(std::uint8_t ch) noexcept {
  if (
    ch >= static_cast<std::uint8_t>('A') && ch <= static_cast<std::uint8_t>('Z')
  ) {
    return {SheetKind::kLetters, static_cast<int>(ch - 'A')};
  }

  if (ch == kCp437LowerAUmlaut) {
    return {SheetKind::kLetters, kIndexAUmlaut};
  }

  if (ch == kCp437LowerOUmlaut) {
    return {SheetKind::kLetters, kIndexOUmlaut};
  }

  if (ch == kCp437LowerUUmlaut) {
    return {SheetKind::kLetters, kIndexUUmlaut};
  }

  if (ch == kCp437SharpS) {
    return {SheetKind::kLetters, kIndexSharpS};
  }

  if (ch == static_cast<std::uint8_t>(' ')) {
    return {SheetKind::kLetters, kIndexSpace};
  }

  const std::size_t sym = kFon1BChars.find(static_cast<char>(ch));
  if (sym != std::string_view::npos) {
    return {SheetKind::kSymbols, static_cast<int>(sym)};
  }

  return {};
}

}  // namespace

SmallFontRenderer::SmallFontRenderer(
  assets::SmallFontAssets assets,
  int advance
)
    : assets_(std::move(assets)), advance_(advance) {}

int SmallFontRenderer::MeasureWidth(std::string_view text) const noexcept {
  return CountNormalizedChars(text) * advance_;
}

void SmallFontRenderer::Draw(
  engine::Blitter& blitter,
  int x,
  int y,
  std::string_view text
) const noexcept {
  Draw(blitter, x, y, text, advance_);
}

void SmallFontRenderer::Draw(
  engine::Blitter& blitter,
  int x,
  int y,
  std::string_view text,
  int advance
) const noexcept {
  int cursor_x = x;
  std::size_t pos = 0;
  while (pos < text.size()) {
    const std::uint8_t ch = NextNormalizedChar(text, pos);
    const GlyphRef glyph = LookupGlyph(ch);
    if (glyph.sheet != SheetKind::kNone) {
      const assets::PccImage& sheet =
        glyph.sheet == SheetKind::kLetters ? assets_.letters : assets_.symbols;
      const engine::Rect src_rect{
        .x = glyph.index * kSheetStride,
        .y = 0,
        .width = kGlyphWidth,
        .height = kGlyphHeight,
      };
      blitter.BlitTransparent(
        AsSurface(sheet),
        src_rect,
        cursor_x,
        y,
        kTransparentKey
      );
    }

    cursor_x += advance;
  }
}

void SmallFontRenderer::DrawCentered(
  engine::Blitter& blitter,
  int center_x,
  int y,
  std::string_view text
) const noexcept {
  const int width = MeasureWidth(text);
  Draw(blitter, center_x - (width / kCenterDivisor), y, text);
}

}  // namespace kellogg::presentation
