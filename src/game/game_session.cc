#include "game/game_session.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <variant>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "game/screen_types.h"
#include "game/screens/bonus_tally_screen.h"
#include "game/screens/game_over_screen.h"
#include "game/screens/gameplay_screen.h"
#include "game/screens/hiscore_entry_screen.h"
#include "game/screens/intro_screen.h"
#include "game/screens/menu_screens.h"
#include "game/screens/overworld_screen.h"
#include "game/screens/screen.h"
#include "game/screens/victory_credits_screen.h"

namespace kellogg::game {
namespace {

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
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
  ScreenContext screen_ctx;

  IntroSequence intro;
  MenuScreens menus;
  OverworldScreen overworld;
  GameplayScreen gameplay;
  BonusTallyScreen bonus_tally;
  VictoryCreditsScreen victory_credits;
  GameOverScreen game_over;
  HiscoreEntryScreen hiscore_entry;

  game::Screen* active_screen = nullptr;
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
        screen_ctx{
          .menu_assets = menu_assets,
          .small_font = small_font,
          .strings = strings,
          .audio = audio,
          .run_state = run_state,
        },
        intro(screen_ctx, intro_assets, config.boot, navigator),
        menus(screen_ctx, large_font_sheet, hiscores),
        overworld(screen_ctx, overworld_assets),
        gameplay(
          screen_ctx,
          archive,
          {
            .hud = hud_assets,
            .sprites = gameplay_sprites,
            .switch_booth = switch_booth_assets,
            .chocos = chocos_assets,
          }
        ),
        bonus_tally(screen_ctx, tally_assets),
        victory_credits(screen_ctx),
        game_over(screen_ctx),
        hiscore_entry(screen_ctx, hiscores, config.hiscore_path) {
    ValidateAllGameLevelAssets(archive);

    if (config.boot.disable_sound) {
      synthesizer.SetMusicEnabled(false);
      synthesizer.SetSfxEnabled(false);
    }

    if (config.boot.skip_intro) {
      const engine::RgbaPalette pal = menus.EnterMainMenu();
      active_screen = &menus;
      navigator.SetImmediatePalette(pal);
    } else {
      active_screen = &intro;
      intro.Start();
    }
  }

  template <typename EnterFn>
  void Go(game::Screen& next, TransitionSpec spec, EnterFn&& enter) {
    navigator.TransitionTo(
      active_screen->ActivePalette(),
      spec,
      [this, &next, enter = std::forward<EnterFn>(enter)] mutable {
        engine::RgbaPalette palette = enter();
        active_screen = &next;
        return palette;
      }
    );
  }

  void GoToMainMenu(int fade_out_frames, bool allow_skip = false) {
    campaign_active = false;
    Go(
      menus,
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
        hiscore_entry,
        TransitionSpec::Fade(fade_out_frames, kMenuFadeFrames),
        [this, final_score, final_items, final_level] {
          return hiscore_entry.Enter(final_score, final_items, final_level);
        }
      );
      return;
    }

    GoToMainMenu(fade_out_frames);
  }

  void HandleCommand(const ScreenCommand& cmd) {
    std::visit(
      Overloaded{
        [](const screen_cmd::Stay&) {},
        [this](const screen_cmd::GoToMainMenu& req) {
          if (req.reset_run) {
            run_state.ResetForNewGame();
          }

          GoToMainMenu(req.fade_out_frames, req.allow_skip);
        },
        [this](const screen_cmd::EndRun& req) {
          GoToHighScoreOrMainMenu(req.fade_out_frames);
        },
        [this](const screen_cmd::StartCampaign&) {
          Go(
            overworld,
            TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
            [this] {
              run_state.ResetForNewGame();
              campaign_active = true;
              return overworld.Enter(false);
            }
          );
        },
        [this](const screen_cmd::StartTutorial&) {
          Go(
            gameplay,
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this] {
              run_state.ResetForNewGame();
              campaign_active = false;
              return gameplay.Enter(kTutorialLevelNumber);
            }
          );
        },
        [this](const screen_cmd::EnterOverworld& req) {
          Go(
            overworld,
            TransitionSpec::Fade(kMenuFadeFrames, kOverworldFadeFrames),
            [this, req] {
              if (
                req.advance_level &&
                run_state.level < assets::kCampaignLevelCount
              ) {
                ++run_state.level;
              }

              if (req.advance_level) {
                run_state.UnlockForLevel(run_state.level);
              }

              return overworld.Enter(req.animate_walk);
            }
          );
        },
        [this](const screen_cmd::EnterGameplay& req) {
          Go(
            gameplay,
            TransitionSpec::Fade(req.fade_out_frames, kMenuFadeFrames),
            [this, req] {
              if (req.set_campaign_active.has_value()) {
                campaign_active = *req.set_campaign_active;
              }

              if (req.update_run_level) {
                run_state.level = req.level;
                run_state.UnlockForLevel(run_state.level);
              }

              return gameplay.Enter(req.level);
            }
          );
        },
        [this](const screen_cmd::EnterBonusTally& req) {
          Go(
            bonus_tally,
            TransitionSpec::Fade(kMenuFadeFrames, kMenuFadeFrames),
            [this, params = req.params] { return bonus_tally.Enter(params); }
          );
        },
        [this](const screen_cmd::EnterVictoryCredits&) {
          active_screen = &victory_credits;
          navigator.SetImmediatePalette(victory_credits.Enter());
        },
        [this](const screen_cmd::EnterGameOver& req) {
          Go(
            game_over,
            TransitionSpec::Fade(kOverworldFadeFrames, kMenuFadeFrames),
            [this, timed_out = req.timed_out] {
              return game_over.Enter(timed_out);
            }
          );
        },
        [this](const screen_cmd::QuitGame&) {
          navigator.TransitionTo(
            active_screen->ActivePalette(),
            TransitionSpec::Fade(kMenuFadeFrames, 0),
            [this] {
              should_quit = true;
              return engine::RgbaPalette{};
            }
          );
        },
      },
      cmd
    );
  }

  void Tick(const engine::InputState& input) {
    if (should_quit) {
      return;
    }

    if (active_screen == &intro && input.back_pressed) {
      const engine::RgbaPalette pal = menus.EnterMainMenu();
      active_screen = &menus;
      navigator.SetImmediatePalette(pal);
      return;
    }

    if (navigator.Step(input.confirm_pressed)) {
      return;
    }

    HandleCommand(active_screen->Tick(input));
  }

  void Render() {
    active_screen->Render(framebuffer);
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
           : state_->active_screen->ActivePalette();
}

bool GameSession::ShouldQuit() const noexcept {
  return state_->should_quit;
}

GameScreen GameSession::Screen() const noexcept {
  return state_->active_screen->CurrentScreen();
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
