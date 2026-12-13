#include "game/screens/victory_credits_screen.h"

#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/font_renderer.h"
#include "presentation/palette.h"

namespace kellogg::game {
namespace {

// Victory credits timing (FUN_1008_108a).
constexpr int kVictoryPageGuardTicks = 35;  // 0x23

}  // namespace

VictoryCreditsScreen::VictoryCreditsScreen(ScreenContext ctx) noexcept
    : ctx_(ctx),
      palette_(
        presentation::ToRgbaPalette(ctx.menu_assets.background.palette)
      ) {}

engine::RgbaPalette VictoryCreditsScreen::Enter() {
  page_ = 0;
  page_ticks_ = 0;
  ctx_.audio.PlayTrack(audio::MusicTrack::kOverworld, true);
  return palette_;
}

ScreenCommand VictoryCreditsScreen::Tick(const engine::InputState& input) {
  if (page_ticks_ < kVictoryPageGuardTicks) {
    ++page_ticks_;
    return screen_cmd::Stay{};
  }

  if (input.left_pressed) {
    if (page_ > 0U) {
      --page_;
      page_ticks_ = 0;
    }

    return screen_cmd::Stay{};
  }

  if (input.confirm_pressed || input.right_pressed || input.any_key_pressed) {
    if (page_ + 1U < ctx_.strings.victory_credits_pages.size()) {
      ++page_;
      page_ticks_ = 0;
      return screen_cmd::Stay{};
    }

    ctx_.audio.Synthesizer().StopMusic();
    return screen_cmd::EndRun{.fade_out_frames = kMenuFadeFrames};
  }

  return screen_cmd::Stay{};
}

void VictoryCreditsScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, false);

  for (const PositionedText& line : ctx_.strings.victory_credits_pages[page_]) {
    presentation::DrawText(
      blitter,
      ctx_.small_font,
      line.x,
      line.y,
      line.text,
      {.advance = kCompactFontAdvance}
    );
  }
}

}  // namespace kellogg::game
