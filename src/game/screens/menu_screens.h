#ifndef KELLOGG_GAME_SCREENS_MENU_SCREENS_H_
#define KELLOGG_GAME_SCREENS_MENU_SCREENS_H_

#include <cstddef>
#include <string>
#include <string_view>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/hiscore_table.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "presentation/font_renderer.h"

namespace kellogg::game {

// Manages the Main Menu, High Scores, Manual (Anleitung), Options, and hidden
// Sound Test screens.
class MenuScreens final : public Screen {
 public:
  MenuScreens(
    ScreenContext ctx,
    const presentation::BitmapFont& large_font,
    const HiscoreTable& hiscores
  ) noexcept;

  engine::RgbaPalette EnterMainMenu();

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return screen_;
  }

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] int SelectedMenuItem() const noexcept {
    return selected_menu_;
  }

 private:
  void EnterManual();
  void EnterOptions();
  void EnterSoundTest();

  void RenderMainMenu(engine::Framebuffer& framebuffer) const;
  void RenderHighScores(engine::Framebuffer& framebuffer) const;
  void RenderManual(engine::Framebuffer& framebuffer) const;
  void RenderOptions(engine::Framebuffer& framebuffer) const;
  void RenderSoundTest(engine::Framebuffer& framebuffer) const;

  void HandleCheatChar(char ch);
  ScreenCommand TickMainMenu(const engine::InputState& input);
  ScreenCommand TickHighScores(const engine::InputState& input);
  ScreenCommand TickManual(const engine::InputState& input);
  ScreenCommand TickOptions(const engine::InputState& input);
  ScreenCommand TickSoundTest(const engine::InputState& input);

  void AdvanceMenuTicks() noexcept;

  ScreenContext ctx_;
  const presentation::BitmapFont& large_font_;
  const HiscoreTable& hiscores_;

  engine::RgbaPalette palette_{};
  GameScreen screen_ = GameScreen::kMainMenu;
  int selected_menu_ = 3;
  int blink_tick_ = 0;
  int credit_tick_ = 0;
  std::string cheat_buffer_;
  std::string_view banner_text_;
  int banner_ticks_remaining_ = 0;

  int selected_option_ = 2;
  std::size_t manual_page_ = 0;
  int sound_test_cursor_ = 2;
  int sound_test_track_ = 0;
  int sound_test_sfx_ = 0;
};

}  // namespace kellogg::game

#endif
