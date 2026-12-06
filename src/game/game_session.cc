#include "game/game_session.h"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/input_state.h"
#include "game/intro_screen.h"
#include "game/menu_screens.h"
#include "game/overworld_data.h"
#include "game/overworld_screen.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "presentation/large_font_renderer.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

constexpr int kMenuFadeFrames = 20;
constexpr int kOverworldFadeFrames = 35;
constexpr int kNoticeFadeFrames = 35;
constexpr std::string_view kTutorialLevelStem = "W1L0";

enum class Mode {
  kIntro,
  kMenu,
  kOverworld,
};

void ValidateAllGameLevelAssets(const assets::FloppyArchive& archive) {
  std::array<std::string_view, kOverworldLevelCount + 1U> stems{};
  stems[0] = kTutorialLevelStem;
  const auto nodes = AllOverworldNodes();
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    stems[i + 1U] = nodes[i].code;
  }

  assets::ValidateLevelAssets(archive, stems);
  (void)assets::LoadHudAssets(archive);
}

}  // namespace

struct GameSession::State {
  GameSessionConfig config;
  const GameStrings& strings;

  assets::IntroAssets intro_assets;
  assets::MenuAssets menu_assets;
  assets::OverworldAssets overworld_assets;
  presentation::SmallFontRenderer small_font;
  presentation::LargeFontRenderer large_font;

  AudioController audio;
  engine::Framebuffer framebuffer;
  ScreenNavigator navigator;
  HiscoreTable hiscores;
  RunState run_state;

  IntroSequence intro;
  MenuScreens menus;
  OverworldScreen overworld;

  Mode mode = Mode::kMenu;
  bool should_quit = false;

  State(
    const assets::FloppyArchive& archive,
    audio::TfmxSynthesizer& synthesizer,
    GameSessionConfig cfg
  )
      : config(std::move(cfg)),
        strings(Strings(config.locale)),
        intro_assets(assets::LoadIntroAssets(archive)),
        menu_assets(assets::LoadMenuAssets(archive)),
        overworld_assets(assets::LoadOverworldAssets(archive)),
        small_font(assets::LoadSmallFontAssets(archive)),
        large_font(assets::LoadLargeFontAssets(archive)),
        audio(archive, synthesizer),
        framebuffer(engine::kLogicalWidth, engine::kLogicalHeight),
        hiscores(
          config.hiscore_path.empty()
            ? HiscoreTable::Defaults()
            : HiscoreTable::LoadOrDefault(config.hiscore_path)
        ),
        run_state{.cheats = config.enable_cheats},
        intro(
          intro_assets,
          menu_assets,
          small_font,
          strings,
          config.boot,
          audio,
          navigator
        ),
        menus(
          menu_assets,
          small_font,
          large_font,
          strings,
          hiscores,
          audio,
          run_state
        ),
        overworld(overworld_assets, audio, run_state) {
    ValidateAllGameLevelAssets(archive);

    if (config.boot.disable_sound) {
      audio.SetMusicEnabled(false);
      audio.SetSfxEnabled(false);
    }

    if (config.boot.skip_intro) {
      const engine::RgbaPalette pal = menus.EnterMainMenu();
      mode = Mode::kMenu;
      navigator.SetImmediatePalette(pal);
    } else {
      mode = Mode::kIntro;
      intro.Start();
    }
  }

  template <typename EnterFn>
  void Go(Mode next, TransitionSpec spec, EnterFn&& enter) {
    navigator.TransitionTo(
      ActiveScreenPalette(),
      spec,
      [this, next, enter = std::forward<EnterFn>(enter)]() mutable {
        engine::RgbaPalette palette = enter();
        mode = next;
        return palette;
      }
    );
  }

  void GoToMainMenu(int fade_out_frames, bool allow_skip = false) {
    Go(
      Mode::kMenu,
      TransitionSpec::Fade(fade_out_frames, kMenuFadeFrames, allow_skip),
      [this]() { return menus.EnterMainMenu(); }
    );
  }

  [[nodiscard]] const engine::RgbaPalette&
  ActiveScreenPalette() const noexcept {
    switch (mode) {
      case Mode::kIntro:
        return intro.ActivePalette();
      case Mode::kMenu:
        return menus.ActivePalette();
      case Mode::kOverworld:
        return overworld.ActivePalette();
    }

    return menus.ActivePalette();
  }

  void Tick(const InputState& input) {
    if (should_quit) {
      return;
    }

    if (mode == Mode::kIntro && input.back_pressed) {
      navigator.Cancel();
      const engine::RgbaPalette pal = menus.EnterMainMenu();
      mode = Mode::kMenu;
      navigator.SetImmediatePalette(pal);
      return;
    }

    if (navigator.Step(input.confirm_pressed)) {
      return;
    }

    switch (mode) {
      case Mode::kIntro:
        if (intro.Tick(input)) {
          GoToMainMenu(kNoticeFadeFrames, true);
        }

        break;

      case Mode::kMenu: {
        const MenuAction action = menus.Tick(input);
        if (action == MenuAction::kStartGame) {
          Go(
            Mode::kOverworld,
            TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
            [this]() {
              run_state.ResetForNewGame();
              return overworld.Enter(false);
            }
          );
        } else if (action == MenuAction::kQuit) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kMenuFadeFrames, 0),
            [this]() {
              should_quit = true;
              return engine::RgbaPalette{};
            }
          );
        }

        break;
      }

      case Mode::kOverworld: {
        const OverworldAction action = overworld.Tick(input);
        if (action == OverworldAction::kReturnToMenu) {
          GoToMainMenu(kOverworldFadeFrames);
        }

        break;
      }
    }
  }

  void Render() {
    switch (mode) {
      case Mode::kIntro:
        intro.Render(framebuffer);
        break;
      case Mode::kMenu:
        menus.Render(framebuffer);
        break;
      case Mode::kOverworld:
        overworld.Render(framebuffer);
        break;
    }
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept {
    switch (mode) {
      case Mode::kIntro:
        return intro.CurrentScreen();
      case Mode::kMenu:
        return menus.CurrentScreen();
      case Mode::kOverworld:
        return GameScreen::kOverworld;
    }

    return GameScreen::kMainMenu;
  }
};

GameSession::GameSession(
  const assets::FloppyArchive& archive,
  audio::TfmxSynthesizer& synthesizer,
  GameSessionConfig config
)
    : state_(std::make_unique<State>(archive, synthesizer, std::move(config))) {
}

GameSession::~GameSession() = default;

void GameSession::Tick(const InputState& input) {
  state_->Tick(input);
}

void GameSession::Render() {
  state_->Render();
}

const engine::Framebuffer& GameSession::Framebuffer() const noexcept {
  return state_->framebuffer;
}

const engine::RgbaPalette& GameSession::Palette() const noexcept {
  return state_->navigator.IsTransitioning()
           ? state_->navigator.CurrentPalette()
           : state_->ActiveScreenPalette();
}

bool GameSession::ShouldQuit() const noexcept {
  return state_->should_quit;
}

GameScreen GameSession::Screen() const noexcept {
  return state_->CurrentScreen();
}

int GameSession::SelectedMenuItem() const noexcept {
  return state_->menus.SelectedMenuItem();
}

const RunState& GameSession::Run() const noexcept {
  return state_->run_state;
}

int GameSession::CurrentOverworldLevel() const noexcept {
  return state_->run_state.level;
}

bool GameSession::CheatModeEnabled() const noexcept {
  return state_->run_state.cheats;
}

int GameSession::StartingLives() const noexcept {
  return state_->run_state.starting_lives;
}

const HiscoreTable& GameSession::HighScores() const noexcept {
  return state_->hiscores;
}

}  // namespace kellogg::game
