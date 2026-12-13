#ifndef KELLOGG_GAME_GAME_OVER_SCREEN_H_
#define KELLOGG_GAME_GAME_OVER_SCREEN_H_

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"

namespace kellogg::game {

// Game Over / Time Out screen (FUN_1008_2d34).
class GameOverScreen {
 public:
  GameOverScreen(
    const assets::MenuAssets& menu_assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings,
    AudioController& audio
  ) noexcept;

  engine::RgbaPalette Enter(bool timed_out);

  // Returns true once the player dismisses the Game Over screen.
  bool Tick(const engine::InputState& input) noexcept;
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] bool ShowingTimeOut() const noexcept {
    return showing_timeout_;
  }

 private:
  const assets::MenuAssets& menu_assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;

  engine::RgbaPalette palette_{};
  bool showing_timeout_ = false;
};

}  // namespace kellogg::game

#endif
