#ifndef KELLOGG_GAME_SCREENS_SCREEN_HELPERS_H_
#define KELLOGG_GAME_SCREENS_SCREEN_HELPERS_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "presentation/font_renderer.h"

namespace kellogg::game {

struct MenuAssets {
  assets::PccImage background;  // MENU.PCC
  assets::PccImage party1;      // PARTY1.PCC
  assets::PccImage party2;      // PARTY2.PCC
};

[[nodiscard]] MenuAssets LoadMenuAssets(const assets::FloppyArchive& archive);
[[nodiscard]] presentation::BitmapFont LoadSmallFont(
  const assets::FloppyArchive& archive
);
[[nodiscard]] presentation::BitmapFont LoadLargeFont(
  const assets::FloppyArchive& archive
);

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
inline constexpr int kCreditCenterX = 156;      // 0x9c in FUN_1008_1abe
inline constexpr int kHighscoreX = 29;          // 0x1d in FUN_1008_25bd / 2354
inline constexpr int kHighscoreHeaderY = 44;    // 0x2c
inline constexpr int kHighscoreRowStartY = 58;  // 0x3a
inline constexpr int kHighscoreRowStepY = 10;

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

void EnsureFramebufferSize(
  engine::Framebuffer& framebuffer,
  int width,
  int height
);

void DrawMenuBackdrop(
  engine::Blitter& blitter,
  const MenuAssets& menu_assets,
  bool with_party_characters
) noexcept;

// Draws positioned small-font lines with 8 px advance (matching FUN_1008_0a5b).
void DrawCompactLines(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  std::span<const PositionedLine> lines,
  int x = kCompactTextX
) noexcept;

// Draws centered FON_2 menu rows with authentic 30-frame blinking selection
// (matching FUN_1008_0794: selected item disappears for 14 frames, visible 16).
void DrawBlinkingMenu(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  std::span<const std::string_view> labels,
  std::span<const int> item_ys,
  int selected_index,
  int blink_tick
) noexcept;

// Draws the bottom-band 2-column rolling credits (matching FUN_1008_1e67),
// including the 20-frame blank pause between credit cards.
void DrawRollingCredits(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  const GameStrings& strings,
  int credit_tick
) noexcept;

// Draws the 8-row high score header and table (shared by FUN_1008_25bd and
// FUN_1008_2354).
void DrawHighscoreTable(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  const GameStrings& strings,
  const HiscoreTable& hiscores
);

}  // namespace kellogg::game

#endif
