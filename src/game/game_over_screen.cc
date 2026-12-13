#include "game/game_over_screen.h"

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

// Exact Game Over / Time Out layout from START.EXE FUN_1008_2d34.
constexpr int kTimeOutX = 124;   // 0x7c
constexpr int kGameOverX = 120;  // 0x78
constexpr int kGameOverY = 64;   // 0x40

}  // namespace

GameOverScreen::GameOverScreen(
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

engine::RgbaPalette GameOverScreen::Enter(bool timed_out) {
  showing_timeout_ = timed_out;
  audio_.PlayTrack(audio::MusicTrack::kGameOver, false);
  return palette_;
}

bool GameOverScreen::Tick(const engine::InputState& input) noexcept {
  if (input.confirm_pressed || input.back_pressed || input.any_key_pressed) {
    if (showing_timeout_) {
      showing_timeout_ = false;
      return false;
    }

    return true;
  }

  return false;
}

void GameOverScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, menu_assets_, false);

  if (showing_timeout_) {
    presentation::DrawSmallText(
      blitter,
      small_font_,
      kTimeOutX,
      kGameOverY,
      strings_.time_out_banner
    );
  } else {
    presentation::DrawSmallText(
      blitter,
      small_font_,
      kGameOverX,
      kGameOverY,
      strings_.game_over_banner
    );
  }
}

}  // namespace kellogg::game
