#ifndef KELLOGG_GAME_INTRO_SCREEN_H_
#define KELLOGG_GAME_INTRO_SCREEN_H_

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/palette_fader.h"
#include "game/audio_controller.h"
#include "game/game_session.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/screen_navigator.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

class IntroSequence {
 public:
  IntroSequence(
    const assets::IntroAssets& intro_assets,
    const assets::MenuAssets& menu_assets,
    const presentation::SmallFontRenderer& small_font,
    const GameStrings& strings,
    const BootOptions& boot,
    AudioController& audio,
    ScreenNavigator& navigator
  ) noexcept;

  void Start();

  // Returns true when the intro finishes or is skipped via ESC.
  bool Tick(const InputState& input);

  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] GameScreen CurrentScreen() const noexcept {
    return screen_;
  }

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return local_fader_.Current();
  }

 private:
  engine::RgbaPalette EnterRauser();
  engine::RgbaPalette EnterFactor5();
  engine::RgbaPalette EnterKelloggs();
  engine::RgbaPalette EnterTitle();
  engine::RgbaPalette EnterNotice();

  void RenderRauser(engine::Framebuffer& framebuffer) const;
  void RenderFactor5(engine::Framebuffer& framebuffer) const;
  void RenderKelloggs(engine::Framebuffer& framebuffer) const;
  void RenderTitle(engine::Framebuffer& framebuffer) const;
  void RenderNotice(engine::Framebuffer& framebuffer) const;

  const assets::IntroAssets& intro_assets_;
  const assets::MenuAssets& menu_assets_;
  const presentation::SmallFontRenderer& small_font_;
  const GameStrings& strings_;
  const BootOptions& boot_;
  AudioController& audio_;
  ScreenNavigator& navigator_;

  engine::PaletteFader local_fader_;
  GameScreen screen_ = GameScreen::kIntroRauser;
  int tick_ = 0;
  int phase_ = 0;
};

}  // namespace kellogg::game

#endif
