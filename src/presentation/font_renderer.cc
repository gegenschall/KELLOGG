#include "presentation/font_renderer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "assets/pcc.h"
#include "assets/text_encoding.h"
#include "engine/blitter.h"
#include "presentation/surface_views.h"

namespace kellogg::presentation {
namespace {

constexpr std::uint8_t kSmallFontTransparentKey = 0;
constexpr std::uint8_t kLettersSheetIndex = 0;
constexpr std::uint8_t kSymbolsSheetIndex = 1;
constexpr int kCenterDivisor = 2;

constexpr int kIndexAUmlaut = 26;
constexpr int kIndexOUmlaut = 27;
constexpr int kIndexUUmlaut = 28;
constexpr int kIndexSharpS = 29;
constexpr int kIndexSpace = 30;

constexpr std::string_view kFon1BChars = "1234567890;:!\"%/()=?,.-@#";
constexpr std::string_view kFon2Chars =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,:!?-        1234567890";

void SetStripGlyph(
  BitmapFont& font,
  std::uint8_t code,
  std::uint8_t sheet_index,
  int index
) noexcept {
  font.glyphs[code] = BitmapGlyph{
    .x = index * kSmallFontSheetStride,
    .y = 0,
    .sheet_index = sheet_index,
    .valid = true,
  };
}

}  // namespace

BitmapFont MakeSmallFont(
  assets::PccImage letters,
  assets::PccImage symbols
) noexcept {
  BitmapFont font;
  font.sheets[kLettersSheetIndex] = std::move(letters);
  font.sheets[kSymbolsSheetIndex] = std::move(symbols);
  font.glyph_width = kSmallFontGlyphWidth;
  font.glyph_height = kSmallFontGlyphHeight;
  font.default_advance = kSmallFontDefaultAdvance;
  font.transparent_key = kSmallFontTransparentKey;

  for (
    std::uint8_t ch = static_cast<std::uint8_t>('A');
    ch <= static_cast<std::uint8_t>('Z');
    ++ch
  ) {
    SetStripGlyph(font, ch, kLettersSheetIndex, static_cast<int>(ch - 'A'));
  }

  SetStripGlyph(
    font,
    assets::kCp437LowerAUmlaut,
    kLettersSheetIndex,
    kIndexAUmlaut
  );
  SetStripGlyph(
    font,
    assets::kCp437LowerOUmlaut,
    kLettersSheetIndex,
    kIndexOUmlaut
  );
  SetStripGlyph(
    font,
    assets::kCp437LowerUUmlaut,
    kLettersSheetIndex,
    kIndexUUmlaut
  );
  SetStripGlyph(font, assets::kCp437SharpS, kLettersSheetIndex, kIndexSharpS);
  SetStripGlyph(
    font,
    static_cast<std::uint8_t>(' '),
    kLettersSheetIndex,
    kIndexSpace
  );

  for (std::size_t i = 0; i < kFon1BChars.size(); ++i) {
    const auto code = static_cast<std::uint8_t>(kFon1BChars[i]);
    SetStripGlyph(font, code, kSymbolsSheetIndex, static_cast<int>(i));
  }

  return font;
}

BitmapFont MakeLargeFont(assets::PccImage sheet) noexcept {
  BitmapFont font;
  font.sheets[0] = std::move(sheet);
  font.glyph_width = kLargeFontGlyphWidth;
  font.glyph_height = kLargeFontGlyphHeight;
  font.default_advance = kLargeFontGlyphWidth;
  font.transparent_key = std::nullopt;

  for (std::size_t i = 0; i < kFon2Chars.size(); ++i) {
    const auto code = static_cast<std::uint8_t>(kFon2Chars[i]);
    if (font.glyphs[code].valid) {
      continue;
    }

    const int col = static_cast<int>(i) % kLargeFontColumns;
    const int row = static_cast<int>(i) / kLargeFontColumns;
    font.glyphs[code] = BitmapGlyph{
      .x = col * kLargeFontGlyphWidth,
      .y = row * kLargeFontGlyphHeight,
      .sheet_index = 0,
      .valid = true,
    };
  }

  return font;
}

int MeasureTextWidth(
  const BitmapFont& font,
  std::string_view text,
  std::optional<int> advance
) noexcept {
  return assets::CountNormalizedChars(text) *
         advance.value_or(font.default_advance);
}

void DrawText(
  engine::Blitter& blitter,
  const BitmapFont& font,
  int x,
  int y,
  std::string_view text,
  TextDrawOptions options
) noexcept {
  const int step_x = options.advance.value_or(font.default_advance);
  int cursor_x = x;
  if (options.align == TextAlign::kCenter) {
    cursor_x -= MeasureTextWidth(font, text, step_x) / kCenterDivisor;
  }

  std::size_t pos = 0;
  while (pos < text.size()) {
    const std::uint8_t ch = assets::NextNormalizedChar(text, pos);
    const BitmapGlyph& glyph = font.glyphs[ch];
    if (glyph.valid && glyph.sheet_index < font.sheets.size()) {
      const engine::SurfaceView surface =
        AsSurface(font.sheets[glyph.sheet_index]);
      const engine::Rect src_rect{
        .x = glyph.x,
        .y = glyph.y,
        .width = font.glyph_width,
        .height = font.glyph_height,
      };
      if (font.transparent_key.has_value()) {
        blitter.BlitTransparent(
          surface,
          src_rect,
          cursor_x,
          y,
          *font.transparent_key
        );
      } else {
        blitter.BlitOpaque(surface, src_rect, cursor_x, y);
      }
    }

    cursor_x += step_x;
  }
}

}  // namespace kellogg::presentation
