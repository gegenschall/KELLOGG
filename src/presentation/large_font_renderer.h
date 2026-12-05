#ifndef KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_

#include <string_view>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "engine/blitter.h"

namespace kellogg::presentation {

// Renders FON_2.PCC (16x15 glyphs in a 20x3 grid, opaque blit).
class LargeFontRenderer {
 public:
  static constexpr int kGlyphWidth = 16;
  static constexpr int kGlyphHeight = 15;
  static constexpr int kColumns = 20;

  LargeFontRenderer() = default;
  explicit LargeFontRenderer(assets::LargeFontAssets assets);

  [[nodiscard]] const assets::Palette& Palette() const noexcept {
    return assets_.sheet.palette;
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

  void DrawCentered(
    engine::Blitter& blitter,
    int center_x,
    int y,
    std::string_view text
  ) const noexcept;

 private:
  assets::LargeFontAssets assets_;
};

}  // namespace kellogg::presentation

#endif
