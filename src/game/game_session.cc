#include "game/game_session.h"

#include <memory>
#include <utility>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/input_state.h"
#include "game/intro_screen.h"
#include "game/level_preview_screen.h"
#include "game/menu_screens.h"
#include "game/overworld_screen.h"
#include "game/screen_navigator.h"
#include "presentation/large_font_renderer.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

constexpr int kMenuFadeFrames = 20;
constexpr int kOverworldFadeFrames = 35;
constexpr int kNoticeFadeFrames = 35;

enum class Mode {
  kIntro,
  kMenu,
  kOverworld,
  kLevelPreview,
};

}  // namespace

struct GameSession::State {
  GameSessionConfig config;
  const GameStrings& strings;

  assets::IntroAssets intro_assets;
  assets::MenuAssets menu_assets;
  assets::OverworldAssets overworld_assets;
  assets::HudAssets hud_assets;
  presentation::SmallFontRenderer small_font;
  presentation::LargeFontRenderer large_font;

  AudioController audio;
  engine::Framebuffer framebuffer;
  ScreenNavigator navigator;
  HiscoreTable hiscores;

  IntroSequence intro;
  MenuScreens menus;
  OverworldScreen overworld;
  LevelPreviewScreen level_preview;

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
        hud_assets(assets::LoadHudAssets(archive)),
        small_font(assets::LoadSmallFontAssets(archive)),
        large_font(assets::LoadLargeFontAssets(archive)),
        audio(archive, synthesizer),
        framebuffer(engine::kLogicalWidth, engine::kLogicalHeight),
        hiscores(
          config.hiscore_path.empty()
            ? HiscoreTable::Defaults()
            : HiscoreTable::LoadOrDefault(config.hiscore_path)
        ),
        intro(
          intro_assets,
          menu_assets,
          small_font,
          strings,
          config.boot,
          audio,
          navigator,
          framebuffer
        ),
        menus(
          menu_assets,
          small_font,
          large_font,
          strings,
          hiscores,
          audio,
          framebuffer
        ),
        overworld(overworld_assets, audio, framebuffer),
        level_preview(
          archive,
          hud_assets,
          small_font,
          strings,
          audio,
          framebuffer
        ) {
    if (config.boot.disable_sound) {
      audio.SetMusicEnabled(false);
      audio.SetSfxEnabled(false);
    }

    if (config.boot.skip_intro) {
      mode = Mode::kMenu;
      navigator.SetImmediatePalette(menus.EnterMainMenu(true));
    } else {
      mode = Mode::kIntro;
      intro.Start();
    }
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
      case Mode::kLevelPreview:
        return level_preview.ActivePalette();
    }

    return menus.ActivePalette();
  }

  void Tick(const InputState& input) {
    if (should_quit) {
      return;
    }

    if (mode == Mode::kIntro && input.back_pressed) {
      navigator.Cancel();
      mode = Mode::kMenu;
      navigator.SetImmediatePalette(menus.EnterMainMenu(true));
      return;
    }

    if (navigator.Step(input.confirm_pressed)) {
      return;
    }

    switch (mode) {
      case Mode::kIntro:
        if (intro.Tick(input)) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kNoticeFadeFrames, kMenuFadeFrames, true),
            [this]() {
              mode = Mode::kMenu;
              return menus.EnterMainMenu(true);
            }
          );
        }

        break;

      case Mode::kMenu: {
        const MenuAction action = menus.Tick(input);
        if (action == MenuAction::kStartGame) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
            [this]() {
              mode = Mode::kOverworld;
              overworld.ResetToStart();
              return overworld.Enter(false);
            }
          );
        } else if (action == MenuAction::kStartTutorial) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this]() {
              mode = Mode::kLevelPreview;
              return level_preview.Enter(
                kTutorialLevelNumber,
                assets::CharacterId::kTony,
                menus.StartingLives()
              );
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
        const OverworldAction action =
          overworld.Tick(input, menus.CheatModeEnabled());
        if (action == OverworldAction::kReturnToMenu) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kOverworldFadeFrames, kMenuFadeFrames),
            [this]() {
              mode = Mode::kMenu;
              return menus.EnterMainMenu(true);
            }
          );
        } else if (action == OverworldAction::kEnterLevel) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kOverworldFadeFrames, kMenuFadeFrames),
            [this]() {
              mode = Mode::kLevelPreview;
              return level_preview.Enter(
                overworld.CurrentLevel(),
                overworld.ActiveCharacter(),
                menus.StartingLives()
              );
            }
          );
        }

        break;
      }

      case Mode::kLevelPreview:
        if (level_preview.Tick(input)) {
          if (level_preview.LevelNumber() == kTutorialLevelNumber) {
            navigator.TransitionTo(
              ActiveScreenPalette(),
              TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
              [this]() {
                mode = Mode::kMenu;
                return menus.EnterMainMenu(true);
              }
            );
          } else {
            navigator.TransitionTo(
              ActiveScreenPalette(),
              TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
              [this]() {
                mode = Mode::kOverworld;
                return overworld.Enter(false);
              }
            );
          }
        }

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
      case Mode::kLevelPreview:
        return GameScreen::kLevelPreview;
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

int GameSession::CurrentOverworldLevel() const noexcept {
  return state_->overworld.CurrentLevel();
}

bool GameSession::CheatModeEnabled() const noexcept {
  return state_->menus.CheatModeEnabled();
}

int GameSession::StartingLives() const noexcept {
  return state_->menus.StartingLives();
}

const HiscoreTable& GameSession::HighScores() const noexcept {
  return state_->hiscores;
}

}  // namespace kellogg::game
