#include "game/screens/screen_helpers.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "presentation/font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {

MenuAssets LoadMenuAssets(const assets::FloppyArchive& archive) {
  return {
    .background = archive.Decode("MENU.PCC", assets::DecodePcc),
    .party1 = archive.Decode("PARTY1.PCC", assets::DecodePcc),
    .party2 = archive.Decode("PARTY2.PCC", assets::DecodePcc),
  };
}

presentation::BitmapFont LoadSmallFont(const assets::FloppyArchive& archive) {
  return presentation::MakeSmallFont(
    archive.Decode("FON_1.PCC", assets::DecodePcc),
    archive.Decode("FON_1B.PCC", assets::DecodePcc)
  );
}

presentation::BitmapFont LoadLargeFont(const assets::FloppyArchive& archive) {
  return presentation::MakeLargeFont(
    archive.Decode("FON_2.PCC", assets::DecodePcc)
  );
}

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
  const MenuAssets& menu_assets,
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
  const presentation::BitmapFont& font,
  std::span<const PositionedLine> lines,
  int x
) noexcept {
  for (const PositionedLine& line : lines) {
    presentation::DrawText(
      blitter,
      font,
      x,
      line.y,
      line.text,
      {.advance = kCompactFontAdvance}
    );
  }
}

void DrawBlinkingMenu(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  std::span<const std::string_view> labels,
  std::span<const int> item_ys,
  int selected_index,
  int blink_tick
) noexcept {
  const std::size_t count = std::min(labels.size(), item_ys.size());
  const bool hide_selected =
    (blink_tick % kBlinkPeriodFrames) < kBlinkHiddenFrames;

  for (std::size_t i = 0; i < count; ++i) {
    if (static_cast<int>(i) == selected_index && hide_selected) {
      continue;
    }

    presentation::DrawText(
      blitter,
      font,
      kScreenCenterX,
      item_ys[i],
      labels[i],
      {.align = presentation::TextAlign::kCenter}
    );
  }
}

void DrawRollingCredits(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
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
    presentation::DrawText(
      blitter,
      font,
      kCreditCenterX,
      line.y,
      line.text,
      {.align = presentation::TextAlign::kCenter}
    );
  }
}

void DrawHighscoreTable(
  engine::Blitter& blitter,
  const presentation::BitmapFont& font,
  const GameStrings& strings,
  const HiscoreTable& hiscores
) {
  presentation::DrawText(
    blitter,
    font,
    kHighscoreX,
    kHighscoreHeaderY,
    strings.highscores_header
  );

  const auto& entries = hiscores.Entries();
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const HiscoreEntry& e = entries[i];
    const std::string line = std::format(
      "{}. {:<8}{:7}{:7}{:4}",
      i + 1U,
      e.name,
      e.score,
      e.total_items,
      e.level_reached
    );
    presentation::DrawText(
      blitter,
      font,
      kHighscoreX,
      kHighscoreRowStartY + static_cast<int>(i) * kHighscoreRowStepY,
      line
    );
  }
}

}  // namespace kellogg::game
