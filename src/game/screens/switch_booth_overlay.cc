#include "game/screens/switch_booth_overlay.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "game/screens/screen_helpers.h"
#include "presentation/font_renderer.h"
#include "presentation/palette.h"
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
  const assets::FloppyArchive& archive,
  const presentation::BitmapFont& small_font,
  const GameStrings& strings
)
    : assets_{
        .switch_unlocked =
          {
            archive.Decode("WECH_1.PCC", assets::DecodePcc),
            archive.Decode("WECH_2.PCC", assets::DecodePcc),
            archive.Decode("WECH_3.PCC", assets::DecodePcc),
            archive.Decode("WECH_4.PCC", assets::DecodePcc),
          },
        .switch_locked =
          {
            archive.Decode("WECH_5.PCC", assets::DecodePcc),
            archive.Decode("WECH_6.PCC", assets::DecodePcc),
            archive.Decode("WECH_7.PCC", assets::DecodePcc),
            archive.Decode("WECH_8.PCC", assets::DecodePcc),
          },
      },
      small_font_(small_font),
      strings_(strings),
      palette_(
        presentation::ToRgbaPalette(assets_.switch_unlocked[0].palette)
      ) {}

void SwitchBoothOverlay::Open(assets::CharacterId current) noexcept {
  open_ = true;
  const auto it = std::ranges::find(kSwitchDisplayOrder, current);
  cursor_ = it != kSwitchDisplayOrder.end()
              ? static_cast<int>(std::distance(kSwitchDisplayOrder.begin(), it))
              : 0;
}

std::optional<assets::CharacterId> SwitchBoothOverlay::Tick(
  const engine::InputState& input,
  const RunState& run_state
) noexcept {
  if (!open_) {
    return std::nullopt;
  }

  const int count = static_cast<int>(kSwitchDisplayOrder.size());
  if (input.left_pressed) {
    cursor_ = WrapIndex(cursor_, -1, count);
  } else if (input.right_pressed) {
    cursor_ = WrapIndex(cursor_, 1, count);
  } else if (input.back_pressed) {
    open_ = false;
  } else if (input.confirm_pressed || input.special_pressed) {
    const assets::CharacterId chosen =
      kSwitchDisplayOrder[static_cast<std::size_t>(cursor_)];
    if (run_state.IsCharacterUnlocked(chosen)) {
      open_ = false;
      return chosen;
    }
  }

  return std::nullopt;
}

void SwitchBoothOverlay::Render(
  engine::Blitter& blitter,
  const RunState& run_state
) const noexcept {
  presentation::DrawText(
    blitter,
    small_font_,
    kScreenCenterX,
    kSwitchPromptY,
    strings_.switch_character_prompt,
    {.align = presentation::TextAlign::kCenter}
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
