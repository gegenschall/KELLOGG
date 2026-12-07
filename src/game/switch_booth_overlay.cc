#include "game/switch_booth_overlay.h"

#include <array>
#include <cstddef>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {
namespace {

constexpr std::array<assets::CharacterId, assets::kCharacterCount>
  kSwitchDisplayOrder = {
    assets::CharacterId::kTony,
    assets::CharacterId::kSmacks,
    assets::CharacterId::kCoco,
    assets::CharacterId::kToucan,
};
constexpr std::array<int, assets::kCharacterCount> kSwitchPortraitX = {
  40,
  100,
  160,
  220,
};
constexpr int kSwitchPortraitY = 70;
constexpr int kSwitchPromptY = 40;
constexpr int kSwitchHighlightPad = 3;
constexpr int kSwitchBorderThickness = 2;
constexpr int kHighlightPadSides = 2;
constexpr std::uint8_t kSwitchHighlightColor = 255;

void DrawOutlineRect(
  engine::Blitter& blitter,
  engine::Rect rect,
  int thickness,
  std::uint8_t color
) noexcept {
  blitter.FillRect({rect.x, rect.y, rect.width, thickness}, color);
  blitter.FillRect(
    {rect.x, rect.y + rect.height - thickness, rect.width, thickness},
    color
  );
  blitter.FillRect({rect.x, rect.y, thickness, rect.height}, color);
  blitter.FillRect(
    {rect.x + rect.width - thickness, rect.y, thickness, rect.height},
    color
  );
}

}  // namespace

SwitchBoothOverlay::SwitchBoothOverlay(
  const assets::SwitchBoothAssets& assets,
  const assets::SmallFontAssets& small_font,
  const GameStrings& strings
) noexcept
    : assets_(assets),
      small_font_(small_font),
      strings_(strings),
      palette_(presentation::ToRgbaPalette(assets.switch_unlocked[0].palette)) {
}

void SwitchBoothOverlay::Open(assets::CharacterId current) noexcept {
  open_ = true;
  cursor_ = 0;

  for (std::size_t i = 0; i < kSwitchDisplayOrder.size(); ++i) {
    if (kSwitchDisplayOrder[i] == current) {
      cursor_ = static_cast<int>(i);
      break;
    }
  }
}

SwitchBoothStepResult SwitchBoothOverlay::Tick(
  const engine::InputState& input,
  const RunState& run_state
) noexcept {
  if (!open_) {
    return {};
  }

  const int count = static_cast<int>(kSwitchDisplayOrder.size());
  if (input.left_pressed) {
    cursor_ = WrapIndex(cursor_, -1, count);
  } else if (input.right_pressed) {
    cursor_ = WrapIndex(cursor_, 1, count);
  } else if (input.back_pressed) {
    open_ = false;
    return {.action = SwitchBoothAction::kClosed};
  } else if (input.confirm_pressed || input.special_pressed) {
    const assets::CharacterId chosen =
      kSwitchDisplayOrder[static_cast<std::size_t>(cursor_)];
    if (run_state.IsCharacterUnlocked(chosen)) {
      open_ = false;
      return {
        .action = SwitchBoothAction::kSelectedCharacter,
        .selected_character = chosen,
      };
    }
  }

  return {};
}

void SwitchBoothOverlay::Render(
  engine::Blitter& blitter,
  const RunState& run_state
) const noexcept {
  presentation::DrawSmallTextCentered(
    blitter,
    small_font_,
    kScreenCenterX,
    kSwitchPromptY,
    strings_.switch_character_prompt
  );

  for (std::size_t i = 0; i < assets::kCharacterCount; ++i) {
    const assets::CharacterId cid = kSwitchDisplayOrder[i];
    const bool unlocked = run_state.IsCharacterUnlocked(cid);
    const assets::PccImage& portrait =
      unlocked ? assets_.switch_unlocked[i] : assets_.switch_locked[i];
    const int px = kSwitchPortraitX[i];
    const int py = kSwitchPortraitY;

    if (static_cast<int>(i) == cursor_) {
      const engine::Rect border{
        px - kSwitchHighlightPad,
        py - kSwitchHighlightPad,
        portrait.width + kSwitchHighlightPad * kHighlightPadSides,
        portrait.height + kSwitchHighlightPad * kHighlightPadSides,
      };
      DrawOutlineRect(
        blitter,
        border,
        kSwitchBorderThickness,
        kSwitchHighlightColor
      );
    }

    blitter.BlitOpaque(presentation::AsSurface(portrait), px, py);
  }
}

}  // namespace kellogg::game
