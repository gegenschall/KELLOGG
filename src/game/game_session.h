#ifndef KELLOGG_GAME_GAME_SESSION_H_
#define KELLOGG_GAME_GAME_SESSION_H_

#include <filesystem>
#include <memory>

#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/run_state.h"
#include "game/screen_types.h"

namespace kellogg::game {

#ifdef NDEBUG
inline constexpr bool kDefaultCheatMode = false;
#else
inline constexpr bool kDefaultCheatMode = true;
#endif

struct GameSessionConfig {
  BootOptions boot;
  Locale locale = Locale::kGerman;
  std::filesystem::path hiscore_path;
  bool enable_cheats = kDefaultCheatMode;
};

// SDL-free 70 Hz game state machine covering the intro sequence, Main Menu,
// High Scores, Manual, Options, hidden Sound Test, Overworld Map (KARTE),
// playable 70 Hz gameplay, post-level bonus/boss tallies, victory credits,
// game over, and high score name entry.
class GameSession {
 public:
  GameSession(
    const assets::FloppyArchive& archive,
    audio::TfmxSynthesizer& synthesizer,
    GameSessionConfig config = {}
  );
  ~GameSession();

  GameSession(const GameSession&) = delete;
  GameSession& operator=(const GameSession&) = delete;
  GameSession(GameSession&&) = delete;
  GameSession& operator=(GameSession&&) = delete;

  // Advances simulation state by one 70 Hz tick without rendering.
  void Tick(const engine::InputState& input);

  // Renders the active screen into Framebuffer(). Call once per present.
  void Render();

  [[nodiscard]] const engine::Framebuffer& Framebuffer() const noexcept;
  [[nodiscard]] const engine::RgbaPalette& Palette() const noexcept;
  [[nodiscard]] bool ShouldQuit() const noexcept;

  [[nodiscard]] GameScreen Screen() const noexcept;
  [[nodiscard]] int SelectedMenuItem() const noexcept;
  [[nodiscard]] const RunState& Run() const noexcept;
  [[nodiscard]] const HiscoreTable& Hiscores() const noexcept;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::game

#endif
