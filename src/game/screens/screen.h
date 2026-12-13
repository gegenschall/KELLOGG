#ifndef KELLOGG_GAME_SCREENS_SCREEN_H_
#define KELLOGG_GAME_SCREENS_SCREEN_H_

#include <optional>
#include <variant>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "game/screen_types.h"
#include "game/screens/screen_helpers.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

// Shared non-owning services and UI assets passed to every screen.
struct ScreenContext {
  const MenuAssets& menu_assets;
  const presentation::SmallFont& small_font;
  const GameStrings& strings;
  AudioController& audio;
  RunState& run_state;
};

namespace screen_cmd {

struct Stay {};

struct GoToMainMenu {
  int fade_out_frames = kMenuFadeFrames;
  bool allow_skip = false;
  bool reset_run = false;
};

struct EndRun {
  int fade_out_frames = kMenuFadeFrames;
};

struct StartCampaign {};

struct StartTutorial {};

struct EnterOverworld {
  bool animate_walk = false;
  bool advance_level = false;
};

struct EnterGameplay {
  int level = 1;
  int fade_out_frames = kMenuFadeFrames;
  std::optional<bool> set_campaign_active = std::nullopt;
  bool update_run_level = true;
};

struct EnterBonusTally {
  BonusTallyParams params;
};

struct EnterVictoryCredits {};

struct EnterGameOver {
  bool timed_out = false;
};

struct QuitGame {};

}  // namespace screen_cmd

using ScreenCommand = std::variant<
  screen_cmd::Stay,
  screen_cmd::GoToMainMenu,
  screen_cmd::EndRun,
  screen_cmd::StartCampaign,
  screen_cmd::StartTutorial,
  screen_cmd::EnterOverworld,
  screen_cmd::EnterGameplay,
  screen_cmd::EnterBonusTally,
  screen_cmd::EnterVictoryCredits,
  screen_cmd::EnterGameOver,
  screen_cmd::QuitGame>;

[[nodiscard]] constexpr bool IsStay(const ScreenCommand& cmd) noexcept {
  return std::holds_alternative<screen_cmd::Stay>(cmd);
}

// Common interface implemented by every top-level game screen owned by
// GameSession. Screen-specific entry parameters remain strongly typed via each
// concrete screen's Enter(...) method.
class Screen {
 public:
  Screen() = default;
  virtual ~Screen() = default;

  Screen(const Screen&) = delete;
  Screen& operator=(const Screen&) = delete;
  Screen(Screen&&) = delete;
  Screen& operator=(Screen&&) = delete;

  [[nodiscard]] virtual ScreenCommand Tick(const engine::InputState& input) = 0;
  virtual void Render(engine::Framebuffer& framebuffer) const = 0;

  [[nodiscard]] virtual const engine::RgbaPalette&
  ActivePalette() const noexcept = 0;
  [[nodiscard]] virtual GameScreen CurrentScreen() const noexcept = 0;
};

}  // namespace kellogg::game

#endif
