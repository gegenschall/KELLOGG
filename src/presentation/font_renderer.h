#ifndef KELLOGG_PRESENTATION_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_FONT_RENDERER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "assets/pcc.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Small font (FON_1.PCC + FON_1B.PCC): 8x7 glyphs, 9 px sheet stride, key 0.
inline constexpr int kSmallFontGlyphWidth = 8;
inline constexpr int kSmallFontGlyphHeight = 7;
inline constexpr int kSmallFontSheetStride = 9;
inline constexpr int kSmallFontDefaultAdvance = 9;

// Large font (FON_2.PCC): 16x15 glyphs in a 20x3 grid, opaque blit.
inline constexpr int kLargeFontGlyphWidth = 16;
inline constexpr int kLargeFontGlyphHeight = 15;
inline constexpr int kLargeFontColumns = 20;

inline constexpr std::size_t kBitmapFontMaxSheets = 2;
inline constexpr std::size_t kBitmapFontGlyphTableSize = 256;

struct BitmapGlyph {
  int x = 0;
  int y = 0;
  std::uint8_t sheet_index = 0;
  bool valid = false;
};

struct BitmapFont {
  std::array<assets::PccImage, kBitmapFontMaxSheets> sheets{};
  std::array<BitmapGlyph, kBitmapFontGlyphTableSize> glyphs{};
  int glyph_width = 0;
  int glyph_height = 0;
  int default_advance = 0;
  std::optional<std::uint8_t> transparent_key = std::nullopt;

  [[nodiscard]] const assets::Palette& Palette() const noexcept {
    return sheets[0].palette;
  }
};

[[nodiscard]] BitmapFont MakeSmallFont(
  assets::PccImage letters,
  assets::PccImage symbols
) noexcept;

[[nodiscard]] BitmapFont MakeLargeFont(assets::PccImage sheet) noexcept;

enum class TextAlign {
  kLeft,
  kCenter,
};

struct TextDrawOptions {
  TextAlign align = TextAlign::kLeft;
  std::optional<int> advance = std::nullopt;
};

[[nodiscard]] int MeasureTextWidth(
  const BitmapFont& font,
  std::string_view text,
  std::optional<int> advance = std::nullopt
) noexcept;

void DrawText(
  engine::Blitter& blitter,
  const BitmapFont& font,
  int x,
  int y,
  std::string_view text,
  TextDrawOptions options = {}
) noexcept;

}  // namespace kellogg::presentation

#endif
