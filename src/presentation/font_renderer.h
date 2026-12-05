#ifndef KELLOGG_PRESENTATION_FONT_RENDERER_H_
#define KELLOGG_PRESENTATION_FONT_RENDERER_H_

#include <string_view>

#include "engine/blitter.h"

namespace kellogg::presentation {

class FontRenderer {
 public:
  virtual ~FontRenderer() = default;

  [[nodiscard]] virtual int GlyphHeight() const noexcept = 0;
  [[nodiscard]] virtual int MeasureWidth(
    std::string_view text
  ) const noexcept = 0;

  virtual void Draw(
    engine::Blitter& blitter,
    int x,
    int y,
    std::string_view text
  ) const noexcept = 0;

  void DrawCentered(
    engine::Blitter& blitter,
    int center_x,
    int y,
    std::string_view text
  ) const noexcept;

 protected:
  FontRenderer() = default;
  FontRenderer(const FontRenderer&) = default;
  FontRenderer& operator=(const FontRenderer&) = default;
  FontRenderer(FontRenderer&&) = default;
  FontRenderer& operator=(FontRenderer&&) = default;
};

}  // namespace kellogg::presentation

#endif
