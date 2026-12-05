#ifndef KELLOGG_GAME_MENU_SCREENS_H_
#define KELLOGG_GAME_MENU_SCREENS_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "assets/asset_catalog.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_session.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/input_state.h"
#include "presentation/large_font_renderer.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

enum class MenuAction : std::uint8_t {
  kNone,
  kStartGame,
  kStartTutorial,
  kQuit,
};

// Manages the Main Menu, High Scores, Manual (Anleitung), Options, and hidden
// Sound Test screens.
class MenuScreens {
 public:
  static constexpr int kDefaultStartingLives = 3;
  static constexpr int kCheatStartingLives = 6;

  MenuScreens(
    const assets::MenuAssets& menu_assets,
    const presentation::SmallFontRenderer& small_font,
    const presentation::LargeFontRenderer& large_font,
    const GameStrings& strings,
    const HiscoreTable& hiscores,
    AudioController& audio,
    engine::Framebuffer& framebuffer
  ) noexcept;

  engine::RgbaPalette EnterMainMenu(bool reset_cursor = true);
  MenuAction Tick(const InputState& input);

  [[nodiscard]] GameScreen CurrentScreen() const noexcept {
    return screen_;
  }

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] int SelectedMenuItem() const noexcept {
    return selected_menu_;
  }

  [[nodiscard]] bool CheatModeEnabled() const noexcept {
    return cheat_mode_;
  }

  [[nodiscard]] int StartingLives() const noexcept {
    return starting_lives_;
  }

 private:
  void EnterHighScores();
  void EnterManual();
  void EnterOptions();
  void EnterSoundTest();

  void RenderMainMenu();
  void RenderHighScores();
  void RenderManual();
  void RenderOptions();
  void RenderSoundTest();

  void HandleCheatChar(char ch);
  MenuAction TickMainMenu(const InputState& input);
  MenuAction TickHighScores(const InputState& input);
  MenuAction TickManual(const InputState& input);
  MenuAction TickOptions(const InputState& input);
  MenuAction TickSoundTest(const InputState& input);

  void AdvanceMenuTicks() noexcept;

  const assets::MenuAssets& menu_assets_;
  const presentation::SmallFontRenderer& small_font_;
  const presentation::LargeFontRenderer& large_font_;
  const GameStrings& strings_;
  const HiscoreTable& hiscores_;
  AudioController& audio_;
  engine::Framebuffer& framebuffer_;

  engine::RgbaPalette palette_{};
  GameScreen screen_ = GameScreen::kMainMenu;
  int selected_menu_ = 3;
  int blink_tick_ = 0;
  int credit_tick_ = 0;
  std::string cheat_buffer_;
  bool cheat_mode_ = false;
  int starting_lives_ = kDefaultStartingLives;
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
