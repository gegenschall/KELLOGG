#include "presentation/font_renderer.h"

#include <string_view>

#include "engine/blitter.h"

namespace kellogg::presentation {
namespace {

constexpr int kCenterDivisor = 2;

}  // namespace

void FontRenderer::DrawCentered(
  engine::Blitter& blitter,
  int center_x,
  int y,
  std::string_view text
) const noexcept {
  const int width = MeasureWidth(text);
  Draw(blitter, center_x - (width / kCenterDivisor), y, text);
}

}  // namespace kellogg::presentation
