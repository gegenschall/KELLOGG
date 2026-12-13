#include "game/screens/hiscore_entry_screen.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <utility>

#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/hiscore_table.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

// High score name editor layout (FUN_1008_2354 / 215d / 20c1).
constexpr int kHiscoreNameX = 56;  // 0x38
constexpr std::string_view kHiscoreCursorGlyph = "@";

[[nodiscard]] bool IsAllowedNameChar(char ch) noexcept {
  return (ch >= 'A' && ch <= 'Z') || ch == ' ' || ch == ',' || ch == '.' ||
         ch == '-';
}

}  // namespace

HiscoreEntryScreen::HiscoreEntryScreen(
  ScreenContext ctx,
  HiscoreTable& hiscores,
  std::filesystem::path hiscore_path
) noexcept
    : ctx_(ctx),
      hiscores_(hiscores),
      hiscore_path_(std::move(hiscore_path)),
      palette_(
        presentation::ToRgbaPalette(ctx.menu_assets.background.palette)
      ) {}

engine::RgbaPalette HiscoreEntryScreen::Enter(
  std::uint32_t score,
  std::uint16_t total_items,
  int level_reached
) {
  const auto clamped_level = static_cast<std::uint8_t>(
    std::clamp(level_reached, 1, static_cast<int>(kMaxRecordedLevel))
  );
  rank_ = hiscores_.Insert("", score, total_items, clamped_level);
  name_.clear();
  editing_ = rank_ < kHiscoreEntryCount;
  blink_tick_ = 0;
  credit_tick_ = 0;

  ctx_.audio.PlayTrack(audio::MusicTrack::kChocosDialog, true);
  return palette_;
}

ScreenCommand HiscoreEntryScreen::Tick(const engine::InputState& input) {
  const int credit_period =
    kCreditCycleFrames * static_cast<int>(ctx_.strings.rolling_credits.size());
  credit_tick_ = (credit_tick_ + 1) % credit_period;

  if (!editing_) {
    if (input.confirm_pressed || input.back_pressed || input.any_key_pressed) {
      return screen_cmd::GoToMainMenu{.fade_out_frames = kMenuFadeFrames};
    }

    return screen_cmd::Stay{};
  }

  blink_tick_ = (blink_tick_ + 1) % kBlinkPeriodFrames;

  bool changed = false;
  for (std::uint8_t i = 0; i < input.typed_count; ++i) {
    const char ch = input.typed_chars[i];
    if (IsAllowedNameChar(ch) && name_.size() < kHiscoreMaxNameLen) {
      name_.push_back(ch);
      changed = true;
    }
  }

  if (input.backspace_pressed && !name_.empty()) {
    name_.pop_back();
    changed = true;
  }

  if (changed) {
    hiscores_.SetEntryName(rank_, name_);
    blink_tick_ = 0;
  }

  if (input.enter_pressed || input.back_pressed) {
    hiscores_.SetEntryName(rank_, name_);
    editing_ = false;
    if (!hiscore_path_.empty()) {
      (void)hiscores_.SaveToFile(hiscore_path_);
    }
  }

  return screen_cmd::Stay{};
}

void HiscoreEntryScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, false);
  DrawHighscoreTable(blitter, ctx_.small_font, ctx_.strings, hiscores_);

  if (
    editing_ && rank_ < kHiscoreEntryCount &&
    name_.size() < kHiscoreMaxNameLen && blink_tick_ < kBlinkHiddenFrames
  ) {
    const int cursor_x =
      kHiscoreNameX +
      static_cast<int>(name_.size()) * presentation::kSmallFontDefaultAdvance;
    const int cursor_y =
      kHighscoreRowStartY + static_cast<int>(rank_) * kHighscoreRowStepY;
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      cursor_x,
      cursor_y,
      kHiscoreCursorGlyph
    );
  }

  DrawRollingCredits(blitter, ctx_.small_font, ctx_.strings, credit_tick_);
}

}  // namespace kellogg::game
