#include "game/screen_helpers.h"

#include <cstddef>
#include <span>
#include <string_view>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "presentation/large_font_renderer.h"
#include "presentation/small_font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {

void EnsureFramebufferSize(
  engine::Framebuffer& framebuffer,
  int width,
  int height
) {
  if (framebuffer.Width() != width || framebuffer.Height() != height) {
    framebuffer.Resize(width, height);
  }
}

void DrawMenuBackdrop(
  engine::Blitter& blitter,
  const assets::MenuAssets& menu_assets,
  bool with_party_characters
) noexcept {
  blitter.BlitOpaque(presentation::AsSurface(menu_assets.background), 0, 0);

  if (with_party_characters) {
    blitter.BlitTransparent(
      presentation::AsSurface(menu_assets.party1),
      kParty1X,
      kParty1Y,
      kPartyTransparentKey
    );
    blitter.BlitTransparent(
      presentation::AsSurface(menu_assets.party2),
      kParty2X,
      kParty2Y,
      kPartyTransparentKey
    );
  }
}

void DrawCompactLines(
  engine::Blitter& blitter,
  const assets::SmallFontAssets& font,
  std::span<const PositionedLine> lines,
  int x
) noexcept {
  for (const PositionedLine& line : lines) {
    presentation::DrawSmallText(
      blitter,
      font,
      x,
      line.y,
      line.text,
      kCompactFontAdvance
    );
  }
}

void DrawBlinkingMenu(
  engine::Blitter& blitter,
  const assets::PccImage& font_sheet,
  std::span<const std::string_view> labels,
  std::span<const int> item_ys,
  int selected_index,
  int blink_tick
) noexcept {
  const std::size_t count =
    labels.size() < item_ys.size() ? labels.size() : item_ys.size();
  const bool hide_selected =
    (blink_tick % kBlinkPeriodFrames) < kBlinkHiddenFrames;

  for (std::size_t i = 0; i < count; ++i) {
    if (static_cast<int>(i) == selected_index && hide_selected) {
      continue;
    }

    presentation::DrawLargeTextCentered(
      blitter,
      font_sheet,
      kScreenCenterX,
      item_ys[i],
      labels[i]
    );
  }
}

void DrawRollingCredits(
  engine::Blitter& blitter,
  const assets::SmallFontAssets& font,
  const GameStrings& strings,
  int credit_tick
) noexcept {
  const int phase = credit_tick % kCreditCycleFrames;
  if (phase >= kCreditCycleFrames - kCreditBlankFrames) {
    return;
  }

  const std::size_t block_idx =
    static_cast<std::size_t>(credit_tick / kCreditCycleFrames) %
    strings.rolling_credits.size();
  for (const PositionedLine& line : strings.rolling_credits[block_idx]) {
    presentation::DrawSmallTextCentered(
      blitter,
      font,
      kCreditCenterX,
      line.y,
      line.text
    );
  }
}

}  // namespace kellogg::game
