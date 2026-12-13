#ifndef KELLOGG_GAME_SCREENS_VICTORY_CREDITS_SCREEN_H_
#define KELLOGG_GAME_SCREENS_VICTORY_CREDITS_SCREEN_H_

#include <cstddef>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

// 5-page victory and full credits sequence (FUN_1008_108a) after W3L7.
class VictoryCreditsScreen final : public Screen {
 public:
  explicit VictoryCreditsScreen(ScreenContext ctx) noexcept;

  engine::RgbaPalette Enter();

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return GameScreen::kVictoryCredits;
  }

  [[nodiscard]] std::size_t Page() const noexcept {
    return page_;
  }

 private:
  ScreenContext ctx_;

  engine::RgbaPalette palette_{};
  std::size_t page_ = 0;
  int page_ticks_ = 0;
};

}  // namespace kellogg::game

#endif
