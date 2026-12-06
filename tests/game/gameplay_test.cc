#include <catch2/catch_test_macros.hpp>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/gameplay_screen.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"
#include "support/original_data.h"

namespace kellogg::game {
namespace {

TEST_CASE(
  "GameplayScreen runs W1L0 and W1L1 with movement, pause, cheat swap, timer",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const assets::HudAssets hud = assets::LoadHudAssets(archive);
  const assets::GameplaySpriteAssets gameplay_sprites =
    assets::LoadGameplaySpriteAssets(archive);
  const assets::SwitchBoothAssets switch_booth_assets =
    assets::LoadSwitchBoothAssets(archive);
  const presentation::SmallFontRenderer font(
    assets::LoadSmallFontAssets(archive)
  );
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  RunState run_state;
  run_state.cheats = true;

  GameplayScreen screen(
    archive,
    hud,
    gameplay_sprites,
    switch_booth_assets,
    font,
    Strings(Locale::kGerman),
    audio,
    run_state
  );

  (void)screen.Enter(1);
  REQUIRE(screen.LevelNumber() == 1);
  REQUIRE(screen.ActiveCharacter() == assets::CharacterId::kTony);
  REQUIRE(screen.TimerSeconds() == 599);

  const int start_x = screen.PlayerX();

  // Walk right for 70 ticks (1 second): player moves right and timer
  // decrements.
  InputState walk_right;
  walk_right.right = true;
  for (int i = 0; i < 70; ++i) {
    const GameplayStepResult res = screen.Tick(walk_right);
    REQUIRE(res.action == GameplayAction::kNone);
  }

  REQUIRE(screen.PlayerX() > start_x);
  REQUIRE(screen.TimerSeconds() == 598);

  // Render() populates the 320x200 framebuffer independently of Tick().
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  screen.Render(fb);
  REQUIRE(fb.Width() == engine::kLogicalWidth);
  REQUIRE(fb.Height() == engine::kLogicalHeight);

  // Pause toggle freezes timer and movement.
  InputState toggle_pause;
  toggle_pause.pause_pressed = true;
  (void)screen.Tick(toggle_pause);
  REQUIRE(screen.IsPaused());

  const int paused_x = screen.PlayerX();
  for (int i = 0; i < 75; ++i) {
    (void)screen.Tick(walk_right);
  }

  REQUIRE(screen.PlayerX() == paused_x);
  REQUIRE(screen.TimerSeconds() == 598);

  // Unpause and test cheat character switch ('2' -> Smacks).
  (void)screen.Tick(toggle_pause);
  REQUIRE_FALSE(screen.IsPaused());

  InputState swap_smacks;
  swap_smacks.digit_pressed = '2';
  (void)screen.Tick(swap_smacks);
  REQUIRE(screen.ActiveCharacter() == assets::CharacterId::kSmacks);
  REQUIRE(run_state.character == assets::CharacterId::kSmacks);
}

}  // namespace
}  // namespace kellogg::game
