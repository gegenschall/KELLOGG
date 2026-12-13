#include "game/game_session.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/bonus_tally_screen.h"
#include "game/game_over_screen.h"
#include "game/game_strings.h"
#include "game/gameplay_screen.h"
#include "game/hiscore_entry_screen.h"
#include "game/hiscore_table.h"
#include "game/intro_screen.h"
#include "game/menu_screens.h"
#include "game/overworld_data.h"
#include "game/overworld_screen.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "game/victory_credits_screen.h"

namespace kellogg::game {
namespace {

constexpr int kMenuFadeFrames = 20;
constexpr int kOverworldFadeFrames = 35;
constexpr int kNoticeFadeFrames = 35;

enum class Mode {
  kIntro,
  kMenu,
  kOverworld,
  kGameplay,
  kBonusTally,
  kVictoryCredits,
  kGameOver,
  kHighScoreEntry,
};

void ValidateAllGameLevelAssets(const assets::FloppyArchive& archive) {
  std::array<
    std::string_view,
    static_cast<std::size_t>(assets::kCampaignLevelCount) + 1U>
    stems{};
  stems[0] = kTutorialLevelStem;
  const auto nodes = AllOverworldNodes();
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    stems[i + 1U] = nodes[i].code;
  }

  assets::ValidateLevelAssets(archive, stems);
}

}  // namespace

struct GameSession::State {
  GameSessionConfig config;
  const GameStrings& strings;

  assets::IntroAssets intro_assets;
  assets::MenuAssets menu_assets;
  assets::OverworldAssets overworld_assets;
  assets::HudAssets hud_assets;
  assets::GameplaySpriteAssets gameplay_sprites;
  assets::SwitchBoothAssets switch_booth_assets;
  assets::ChocosDialogAssets chocos_assets;
  assets::TallyAssets tally_assets;
  assets::SmallFontAssets small_font;
  assets::PccImage large_font_sheet;

  AudioController audio;
  engine::Framebuffer framebuffer;
  ScreenNavigator navigator;
  HiscoreTable hiscores;
  RunState run_state;

  IntroSequence intro;
  MenuScreens menus;
  OverworldScreen overworld;
  GameplayScreen gameplay;
  BonusTallyScreen bonus_tally;
  VictoryCreditsScreen victory_credits;
  GameOverScreen game_over;
  HiscoreEntryScreen hiscore_entry;

  Mode mode = Mode::kMenu;
  bool campaign_active = false;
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
        gameplay_sprites(assets::LoadGameplaySpriteAssets(archive)),
        switch_booth_assets(assets::LoadSwitchBoothAssets(archive)),
        chocos_assets(assets::LoadChocosDialogAssets(archive)),
        tally_assets(assets::LoadTallyAssets(archive)),
        small_font(assets::LoadSmallFontAssets(archive)),
        large_font_sheet(assets::LoadLargeFontSheet(archive)),
        audio(archive, synthesizer),
        framebuffer(engine::kLogicalWidth, engine::kLogicalHeight),
        hiscores(
          config.hiscore_path.empty()
            ? HiscoreTable{}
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
          large_font_sheet,
          strings,
          hiscores,
          audio,
          run_state
        ),
        overworld(overworld_assets, audio, run_state),
        gameplay(
          archive,
          menu_assets,
          hud_assets,
          gameplay_sprites,
          switch_booth_assets,
          chocos_assets,
          small_font,
          strings,
          audio,
          run_state
        ),
        bonus_tally(
          menu_assets,
          tally_assets,
          small_font,
          strings,
          audio,
          run_state
        ),
        victory_credits(menu_assets, small_font, strings, audio),
        game_over(menu_assets, small_font, strings, audio),
        hiscore_entry(
          menu_assets,
          small_font,
          strings,
          hiscores,
          config.hiscore_path,
          audio
        ) {
    ValidateAllGameLevelAssets(archive);

    if (config.boot.disable_sound) {
      synthesizer.SetMusicEnabled(false);
      synthesizer.SetSfxEnabled(false);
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
      [this, next, enter = std::forward<EnterFn>(enter)] mutable {
        engine::RgbaPalette palette = enter();
        mode = next;
        return palette;
      }
    );
  }

  void GoToMainMenu(int fade_out_frames, bool allow_skip = false) {
    campaign_active = false;
    Go(
      Mode::kMenu,
      TransitionSpec::Fade(fade_out_frames, kMenuFadeFrames, allow_skip),
      [this] { return menus.EnterMainMenu(); }
    );
  }

  void GoToHighScoreOrMainMenu(int fade_out_frames) {
    if (campaign_active && hiscores.Qualifies(run_state.score)) {
      campaign_active = false;
      const std::uint32_t final_score = run_state.score;
      const std::uint16_t final_items = run_state.total_items;
      const int final_level = run_state.level;
      Go(
        Mode::kHighScoreEntry,
        TransitionSpec::Fade(fade_out_frames, kMenuFadeFrames),
        [this, final_score, final_items, final_level] {
          return hiscore_entry.Enter(final_score, final_items, final_level);
        }
      );
      return;
    }

    GoToMainMenu(fade_out_frames);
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
      case Mode::kGameplay:
        return gameplay.ActivePalette();
      case Mode::kBonusTally:
        return bonus_tally.ActivePalette();
      case Mode::kVictoryCredits:
        return victory_credits.ActivePalette();
      case Mode::kGameOver:
        return game_over.ActivePalette();
      case Mode::kHighScoreEntry:
        return hiscore_entry.ActivePalette();
    }

    return menus.ActivePalette();
  }

  void Tick(const engine::InputState& input) {
    if (should_quit) {
      return;
    }

    if (mode == Mode::kIntro && input.back_pressed) {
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
            [this] {
              run_state.ResetForNewGame();
              campaign_active = true;
              return overworld.Enter(false);
            }
          );
        } else if (action == MenuAction::kStartTutorial) {
          Go(
            Mode::kGameplay,
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this] {
              run_state.ResetForNewGame();
              campaign_active = false;
              return gameplay.Enter(kTutorialLevelNumber);
            }
          );
        } else if (action == MenuAction::kQuit) {
          navigator.TransitionTo(
            ActiveScreenPalette(),
            TransitionSpec::Fade(kMenuFadeFrames, 0),
            [this] {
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
          GoToHighScoreOrMainMenu(kOverworldFadeFrames);
        } else if (action == OverworldAction::kStartLevel) {
          Go(
            Mode::kGameplay,
            TransitionSpec::Fade(kOverworldFadeFrames, kMenuFadeFrames),
            [this] {
              run_state.UnlockForLevel(run_state.level);
              return gameplay.Enter(run_state.level);
            }
          );
        }

        break;
      }

      case Mode::kGameplay: {
        const GameplayStepResult res = gameplay.Tick(input);
        if (res.action == GameplayAction::kCompletedLevel) {
          const int cleared_level = gameplay.LevelNumber();
          if (cleared_level == kTutorialLevelNumber) {
            run_state.ResetForNewGame();
            GoToMainMenu(kMenuFadeFrames);
          } else {
            const BonusTallyParams tally_params{
              .level_number = cleared_level,
              .collected_flakes = static_cast<int>(run_state.flakes),
              .total_collectibles = res.total_collectibles,
              .collected_vitamins_mask = res.collected_vitamins_mask,
              .total_vitamins = res.total_vitamins,
            };
            Go(
              Mode::kBonusTally,
              TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
              [this, tally_params] { return bonus_tally.Enter(tally_params); }
            );
          }
        } else if (res.action == GameplayAction::kSecretWarp) {
          const int target_level =
            std::clamp(res.warp_level, 1, assets::kCampaignLevelCount);
          Go(
            Mode::kGameplay,
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this, target_level] {
              campaign_active = true;
              run_state.level = target_level;
              run_state.UnlockForLevel(run_state.level);
              return gameplay.Enter(run_state.level);
            }
          );
        } else if (res.action == GameplayAction::kCheatWarp) {
          const int target_level = std::clamp(
            res.warp_level,
            kTutorialLevelNumber,
            assets::kCampaignLevelCount
          );
          Go(
            Mode::kGameplay,
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this, target_level] {
              if (target_level != kTutorialLevelNumber) {
                campaign_active = true;
                run_state.level = target_level;
                run_state.UnlockForLevel(run_state.level);
              } else {
                campaign_active = false;
              }

              return gameplay.Enter(target_level);
            }
          );
        } else if (res.action == GameplayAction::kGameOver) {
          const bool timed_out = res.timed_out;
          Go(
            Mode::kGameOver,
            TransitionSpec::Fade(kOverworldFadeFrames, kMenuFadeFrames),
            [this, timed_out] { return game_over.Enter(timed_out); }
          );
        } else if (res.action == GameplayAction::kExitToMenu) {
          GoToMainMenu(kMenuFadeFrames);
        } else if (res.action == GameplayAction::kExitToOverworld) {
          Go(
            Mode::kOverworld,
            TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
            [this] { return overworld.Enter(false); }
          );
        }

        break;
      }

      case Mode::kBonusTally: {
        if (bonus_tally.Tick(input)) {
          if (bonus_tally.ClearedLevel() >= assets::kCampaignLevelCount) {
            mode = Mode::kVictoryCredits;
            navigator.SetImmediatePalette(victory_credits.Enter());
          } else {
            Go(
              Mode::kOverworld,
              TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
              [this] {
                if (run_state.level < assets::kCampaignLevelCount) {
                  ++run_state.level;
                }

                run_state.UnlockForLevel(run_state.level);
                return overworld.Enter(true);
              }
            );
          }
        }

        break;
      }

      case Mode::kVictoryCredits: {
        if (victory_credits.Tick(input)) {
          GoToHighScoreOrMainMenu(kMenuFadeFrames);
        }

        break;
      }

      case Mode::kGameOver: {
        if (game_over.Tick(input)) {
          GoToHighScoreOrMainMenu(kOverworldFadeFrames);
        }

        break;
      }

      case Mode::kHighScoreEntry: {
        if (hiscore_entry.Tick(input)) {
          GoToMainMenu(kMenuFadeFrames);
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
      case Mode::kGameplay:
        gameplay.Render(framebuffer);
        break;
      case Mode::kBonusTally:
        bonus_tally.Render(framebuffer);
        break;
      case Mode::kVictoryCredits:
        victory_credits.Render(framebuffer);
        break;
      case Mode::kGameOver:
        game_over.Render(framebuffer);
        break;
      case Mode::kHighScoreEntry:
        hiscore_entry.Render(framebuffer);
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
      case Mode::kGameplay:
        return GameScreen::kGameplay;
      case Mode::kBonusTally:
        return bonus_tally.IsBossTally() ? GameScreen::kBossTally
                                         : GameScreen::kBonusTally;
      case Mode::kVictoryCredits:
        return GameScreen::kVictoryCredits;
      case Mode::kGameOver:
        return GameScreen::kGameOver;
      case Mode::kHighScoreEntry:
        return GameScreen::kHighScoreEntry;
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

void GameSession::Tick(const engine::InputState& input) {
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

const HiscoreTable& GameSession::Hiscores() const noexcept {
  return state_->hiscores;
}

}  // namespace kellogg::game
