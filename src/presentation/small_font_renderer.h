#ifndef KELLOGG_PRESENTATION_SMALL_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_SMALL_FONT_RENDERER_H_

#include <string_view>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Renders FON_1.PCC + FON_1B.PCC (8x7 glyphs, 9 px sheet stride, index 0 key).
class SmallFontRenderer {
 public:
  static constexpr int kGlyphWidth = 8;
  static constexpr int kGlyphHeight = 7;
  static constexpr int kSheetStride = 9;
  static constexpr int kDefaultAdvance = 9;

  SmallFontRenderer() = default;
  explicit SmallFontRenderer(
    assets::SmallFontAssets assets,
    int advance = kDefaultAdvance
  );

  [[nodiscard]] const assets::Palette& Palette() const noexcept {
    return assets_.letters.palette;
  }

  [[nodiscard]] int Advance() const noexcept {
    return advance_;
  }

  void SetAdvance(int advance) noexcept {
    advance_ = advance;
  }

  [[nodiscard]] int GlyphHeight() const noexcept {
    return kGlyphHeight;
  }

  [[nodiscard]] int MeasureWidth(std::string_view text) const noexcept;

  void Draw(
    engine::Blitter& blitter,
    int x,
    int y,
    std::string_view text
  ) const noexcept;

  void Draw(
    engine::Blitter& blitter,
    int x,
    int y,
    std::string_view text,
    int advance
  ) const noexcept;

  void DrawCentered(
    engine::Blitter& blitter,
    int center_x,
    int y,
    std::string_view text
  ) const noexcept;

 private:
  assets::SmallFontAssets assets_;
  int advance_ = kDefaultAdvance;
};

}  // namespace kellogg::presentation

#endif
