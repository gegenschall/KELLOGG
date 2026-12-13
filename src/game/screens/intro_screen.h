#ifndef KELLOGG_GAME_SCREENS_INTRO_SCREEN_H_
#define KELLOGG_GAME_SCREENS_INTRO_SCREEN_H_

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "engine/palette_fader.h"
#include "game/screen_navigator.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

class IntroSequence final : public Screen {
 public:
  IntroSequence(
    ScreenContext ctx,
    const assets::IntroAssets& intro_assets,
    const BootOptions& boot,
    ScreenNavigator& navigator
  ) noexcept;

  void Start();

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return screen_;
  }

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return local_fader_.Current();
  }

 private:
  engine::RgbaPalette EnterRauser();
  engine::RgbaPalette EnterFactor5();
  engine::RgbaPalette EnterKelloggs();
  engine::RgbaPalette EnterTitle();
  engine::RgbaPalette EnterNotice();
  void AdvanceAfterKelloggs();

  void RenderRauser(engine::Framebuffer& framebuffer) const;
  void RenderFactor5(engine::Framebuffer& framebuffer) const;
  void RenderKelloggs(engine::Framebuffer& framebuffer) const;
  void RenderTitle(engine::Framebuffer& framebuffer) const;
  void RenderNotice(engine::Framebuffer& framebuffer) const;

  ScreenContext ctx_;
  const assets::IntroAssets& intro_assets_;
  const BootOptions& boot_;
  ScreenNavigator& navigator_;

  engine::PaletteFader local_fader_;
  GameScreen screen_ = GameScreen::kIntroRauser;
  int tick_ = 0;
  int phase_ = 0;
};

}  // namespace kellogg::game

#endif
