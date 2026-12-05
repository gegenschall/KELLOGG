#ifndef KELLOGG_GAME_GAME_SESSION_H_
#define KELLOGG_GAME_GAME_SESSION_H_

#include <cstdint>
#include <filesystem>
#include <memory>

#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/input_state.h"

namespace kellogg::game {

enum class GameScreen : std::uint8_t {
  kIntroRauser,
  kIntroFactor5,
  kIntroKelloggs,
  kIntroTitle,
  kIntroNotice,
  kMainMenu,
  kHighScores,
  kManual,
  kOptions,
  kSoundTest,
  kOverworld,
  kLevelPreview,
};

struct BootOptions {
  bool skip_intro = false;     // -I
  bool skip_rauser = false;    // -R
  bool skip_title = false;     // -T
  bool disable_sound = false;  // -S
};

struct GameSessionConfig {
  BootOptions boot;
  Locale locale = Locale::kGerman;
  std::filesystem::path hiscore_path;
};

// SDL-free 70 Hz game state machine covering the intro sequence, Main Menu,
// High Scores, Manual, Options, hidden Sound Test, Overworld Map (KARTE),
// and level preview.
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

  void Tick(const InputState& input);

  [[nodiscard]] const engine::Framebuffer& Framebuffer() const noexcept;
  [[nodiscard]] const engine::RgbaPalette& Palette() const noexcept;
  [[nodiscard]] bool ShouldQuit() const noexcept;

  [[nodiscard]] GameScreen Screen() const noexcept;
  [[nodiscard]] int SelectedMenuItem() const noexcept;
  [[nodiscard]] int CurrentOverworldLevel() const noexcept;
  [[nodiscard]] bool CheatModeEnabled() const noexcept;
  [[nodiscard]] int StartingLives() const noexcept;
  [[nodiscard]] const HiscoreTable& HighScores() const noexcept;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::game

#endif
