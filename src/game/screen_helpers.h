#ifndef KELLOGG_GAME_SCREEN_HELPERS_H_
#define KELLOGG_GAME_SCREEN_HELPERS_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "assets/asset_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "presentation/large_font_renderer.h"
#include "presentation/small_font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {

inline constexpr int kScreenCenterX = engine::kLogicalWidth / 2;
inline constexpr int kParty1X = 30;
inline constexpr int kParty1Y = 80;
inline constexpr int kParty2X = 220;
inline constexpr int kParty2Y = 83;
inline constexpr std::uint8_t kPartyTransparentKey = 31;
inline constexpr int kCompactTextX = 30;
inline constexpr int kCompactFontAdvance = 8;
inline constexpr int kBlinkPeriodFrames = 30;
inline constexpr int kBlinkHiddenFrames = 14;
inline constexpr int kCreditCycleFrames = 140;
inline constexpr int kCreditBlankFrames = 20;
inline constexpr int kCreditCenterX = 156;  // 0x9c in FUN_1008_1abe

[[nodiscard]] constexpr int WrapIndex(
  int current,
  int delta,
  int count
) noexcept {
  if (count <= 0) {
    return 0;
  }

  return ((current + delta) % count + count) % count;
}

[[nodiscard]] inline engine::RgbaPalette MakeSolidPalette(
  engine::RgbaColor color
) noexcept {
  engine::RgbaPalette pal{};
  pal.fill(color);
  return pal;
}

inline void EnsureFramebufferSize(
  engine::Framebuffer& framebuffer,
  int width,
  int height
) {
  if (framebuffer.Width() != width || framebuffer.Height() != height) {
    framebuffer.Resize(width, height);
  }
}

inline void DrawMenuBackdrop(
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

// Draws positioned small-font lines with 8 px advance (matching FUN_1008_0a5b).
inline void DrawCompactLines(
  engine::Blitter& blitter,
  const presentation::SmallFontRenderer& font,
  std::span<const PositionedLine> lines,
  int x = kCompactTextX
) noexcept {
  presentation::SmallFontRenderer compact = font;
  compact.SetAdvance(kCompactFontAdvance);

  for (const PositionedLine& line : lines) {
    compact.Draw(blitter, x, line.y, line.text);
  }
}

// Draws centered FON_2 menu rows with authentic 30-frame blinking selection
// (matching FUN_1008_0794: selected item disappears for 14 frames, visible 16).
inline void DrawBlinkingMenu(
  engine::Blitter& blitter,
  const presentation::LargeFontRenderer& font,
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

    font.DrawCentered(blitter, kScreenCenterX, item_ys[i], labels[i]);
  }
}

// Draws the bottom-band 2-column rolling credits (matching FUN_1008_1e67),
// including the 20-frame blank pause between credit cards.
inline void DrawRollingCredits(
  engine::Blitter& blitter,
  const presentation::SmallFontRenderer& font,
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
  const CreditBlock& block = strings.rolling_credits[block_idx];

  for (const PositionedLine& line : block.lines) {
    font.DrawCentered(blitter, kCreditCenterX, line.y, line.text);
  }
}

}  // namespace kellogg::game

#endif
