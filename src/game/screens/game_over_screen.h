#ifndef KELLOGG_GAME_SCREENS_GAME_OVER_SCREEN_H_
#define KELLOGG_GAME_SCREENS_GAME_OVER_SCREEN_H_

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

// Game Over / Time Out screen (FUN_1008_2d34).
class GameOverScreen final : public Screen {
 public:
  explicit GameOverScreen(ScreenContext ctx) noexcept;

  engine::RgbaPalette Enter(bool timed_out);

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return GameScreen::kGameOver;
  }

  [[nodiscard]] bool ShowingTimeOut() const noexcept {
    return showing_timeout_;
  }

 private:
  ScreenContext ctx_;

  engine::RgbaPalette palette_{};
  bool showing_timeout_ = false;
};

}  // namespace kellogg::game

#endif
