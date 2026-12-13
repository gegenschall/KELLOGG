#include "game/victory_credits_screen.h"

#include "assets/asset_types.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

// Exact per-page input guard timing from START.EXE FUN_1008_108a.
constexpr int kVictoryPageGuardTicks = 35;  // 0x23

}  // namespace

VictoryCreditsScreen::VictoryCreditsScreen(
  const assets::MenuAssets& menu_assets,
  const assets::SmallFontAssets& small_font,
  const GameStrings& strings,
  AudioController& audio
) noexcept
    : menu_assets_(menu_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      palette_(presentation::ToRgbaPalette(menu_assets.background.palette)) {}

engine::RgbaPalette VictoryCreditsScreen::Enter() {
  page_ = 0;
  page_ticks_ = 0;
  audio_.PlayTrack(audio::MusicTrack::kOverworld, true);
  return palette_;
}

bool VictoryCreditsScreen::Tick(const engine::InputState& input) {
  if (page_ticks_ < kVictoryPageGuardTicks) {
    ++page_ticks_;
    return false;
  }

  if (input.left_pressed) {
    if (page_ > 0U) {
      --page_;
      page_ticks_ = 0;
    }

    return false;
  }

  if (input.confirm_pressed || input.right_pressed || input.any_key_pressed) {
    if (page_ + 1U < strings_.victory_credits_pages.size()) {
      ++page_;
      page_ticks_ = 0;
      return false;
    }

    audio_.Synthesizer().StopMusic();
    return true;
  }

  return false;
}

void VictoryCreditsScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, menu_assets_, false);

  for (const PositionedText& line : strings_.victory_credits_pages[page_]) {
    presentation::DrawSmallText(
      blitter,
      small_font_,
      line.x,
      line.y,
      line.text,
      kCompactFontAdvance
    );
  }
}

}  // namespace kellogg::game
