#ifndef KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_LARGE_FONT_RENDERER_H_

#include <string_view>

#include "assets/asset_catalog.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "presentation/font_renderer.h"

namespace kellogg::presentation {

// Renders FON_2.PCC (16x15 glyphs in a 20x3 grid, opaque blit).
class LargeFontRenderer final : public FontRenderer {
 public:
  static constexpr int kGlyphWidth = 16;
  static constexpr int kGlyphHeight = 15;
  static constexpr int kColumns = 20;

  LargeFontRenderer() = default;
  explicit LargeFontRenderer(assets::LargeFontAssets assets);

  [[nodiscard]] const assets::Palette& Palette() const noexcept {
    return assets_.sheet.palette;
  }

  [[nodiscard]] int GlyphHeight() const noexcept override {
    return kGlyphHeight;
  }

  [[nodiscard]] int MeasureWidth(std::string_view text) const noexcept override;

  void Draw(
    engine::Blitter& blitter,
    int x,
    int y,
    std::string_view text
  ) const noexcept override;

 private:
  assets::LargeFontAssets assets_;
};

}  // namespace kellogg::presentation

#endif
