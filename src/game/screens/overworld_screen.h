#ifndef KELLOGG_GAME_SCREENS_OVERWORLD_SCREEN_H_
#define KELLOGG_GAME_SCREENS_OVERWORLD_SCREEN_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

class OverworldScreen final : public Screen {
 public:
  OverworldScreen(
    ScreenContext ctx,
    const assets::OverworldAssets& assets
  ) noexcept;

  engine::RgbaPalette Enter(bool animate_walk);

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return GameScreen::kOverworld;
  }

 private:
  ScreenContext ctx_;
  const assets::OverworldAssets& assets_;

  engine::RgbaPalette palette_{};
  std::uint32_t tick_ = 0;
  int walk_step_ = 0;
  int walk_timer_ = 0;
  bool walking_ = false;
};

}  // namespace kellogg::game

#endif
