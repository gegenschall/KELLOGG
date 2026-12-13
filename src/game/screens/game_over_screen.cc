#include "game/screens/game_over_screen.h"

#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

// Game Over / Time Out layout (FUN_1008_2d34).
constexpr int kTimeOutX = 124;   // 0x7c
constexpr int kGameOverX = 120;  // 0x78
constexpr int kGameOverY = 64;   // 0x40

}  // namespace

GameOverScreen::GameOverScreen(ScreenContext ctx) noexcept
    : ctx_(ctx),
      palette_(
        presentation::ToRgbaPalette(ctx.menu_assets.background.palette)
      ) {}

engine::RgbaPalette GameOverScreen::Enter(bool timed_out) {
  showing_timeout_ = timed_out;
  ctx_.audio.PlayTrack(audio::MusicTrack::kGameOver, false);
  return palette_;
}

ScreenCommand GameOverScreen::Tick(const engine::InputState& input) {
  if (input.confirm_pressed || input.back_pressed || input.any_key_pressed) {
    if (showing_timeout_) {
      showing_timeout_ = false;
      return screen_cmd::Stay{};
    }

    return screen_cmd::EndRun{.fade_out_frames = kOverworldFadeFrames};
  }

  return screen_cmd::Stay{};
}

void GameOverScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, false);

  if (showing_timeout_) {
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kTimeOutX,
      kGameOverY,
      ctx_.strings.time_out_banner
    );
  } else {
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kGameOverX,
      kGameOverY,
      ctx_.strings.game_over_banner
    );
  }
}

}  // namespace kellogg::game
