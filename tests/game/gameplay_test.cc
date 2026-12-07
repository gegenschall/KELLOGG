#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/level_loader.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/gameplay_screen.h"
#include "game/run_state.h"
#include "support/original_data.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/level_world.h"
#include "world/render_queue.h"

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
  const assets::SmallFontAssets font = assets::LoadSmallFontAssets(archive);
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
  REQUIRE(screen.World() != nullptr);
  REQUIRE(screen.World()->Player().character == assets::CharacterId::kTony);
  REQUIRE(screen.World()->TimerSeconds() == 599);

  const int start_x = screen.World()->Player().body.PixelX();

  // Walk right for 70 ticks (1 second): player moves right and timer
  // decrements.
  engine::InputState walk_right;
  walk_right.right = true;
  for (int i = 0; i < 70; ++i) {
    const GameplayStepResult res = screen.Tick(walk_right);
    REQUIRE(res.action == GameplayAction::kNone);
  }

  REQUIRE(screen.World()->Player().body.PixelX() > start_x);
  REQUIRE(screen.World()->TimerSeconds() == 598);

  // Render() populates the 320x200 framebuffer independently of Tick().
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  screen.Render(fb);
  REQUIRE(fb.Width() == engine::kLogicalWidth);
  REQUIRE(fb.Height() == engine::kLogicalHeight);

  // Pause toggle freezes timer and movement.
  engine::InputState toggle_pause;
  toggle_pause.pause_pressed = true;
  (void)screen.Tick(toggle_pause);
  REQUIRE(screen.IsPaused());

  const int paused_x = screen.World()->Player().body.PixelX();
  for (int i = 0; i < 75; ++i) {
    (void)screen.Tick(walk_right);
  }

  REQUIRE(screen.World()->Player().body.PixelX() == paused_x);
  REQUIRE(screen.World()->TimerSeconds() == 598);

  // Unpause and test cheat character switch ('2' -> Smacks).
  (void)screen.Tick(toggle_pause);
  REQUIRE_FALSE(screen.IsPaused());

  engine::InputState swap_smacks;
  swap_smacks.digit_pressed = '2';
  (void)screen.Tick(swap_smacks);
  REQUIRE(screen.World()->Player().character == assets::CharacterId::kSmacks);
  REQUIRE(run_state.character == assets::CharacterId::kSmacks);
}

TEST_CASE(
  "Real campaign levels spawn enemies with valid enemy sprite frames",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const assets::GameplaySpriteAssets sprites =
    assets::LoadGameplaySpriteAssets(archive);

  // Check W1L1 (20 enemies), W1L2 (46 enemies incl. underwater), W3L5 (98).
  constexpr std::array<std::string_view, 3> kStems = {"W1L1", "W1L2", "W3L5"};
  for (const std::string_view stem : kStems) {
    assets::LevelAssets level =
      assets::LoadLevel(archive, stem, assets::CharacterId::kTony);
    world::LevelWorld world(
      level.world,
      std::move(level.map),
      std::move(level.area),
      assets::CharacterId::kTony,
      world::kPlayerMaxHealth
    );

    REQUIRE_FALSE(world.Enemies().Spawns().Slots().empty());

    // Step 120 ticks and verify every emitted enemy sprite resolves cleanly.
    const engine::InputState idle{};
    for (int t = 0; t < 120; ++t) {
      (void)world.Step(idle);
      std::vector<world::SpriteDrawCmd> queue;
      world.EmitSprites(queue);
      for (const world::SpriteDrawCmd& cmd : queue) {
        if (cmd.bank == world::SpriteBankId::kEnemies) {
          REQUIRE(sprites.enemy_sprites.Find(cmd.sprite_id) != nullptr);
        }
      }
    }
  }

  // Verify all enemy death-tumble & helmet debris sprite frames resolve.
  constexpr std::array<std::uint16_t, 9> kDeathSpriteIds = {
    0x0088U,
    0x0089U,
    0x008AU,
    0x008BU,
    0x008CU,
    0x008DU,
    0x008EU,
    0x00CEU,
    0x007FU,
  };
  for (const std::uint16_t death_sid : kDeathSpriteIds) {
    REQUIRE(sprites.enemy_sprites.Find(death_sid) != nullptr);
  }

  // Verify W1L2 underwater ants convert to SnorkelingBehavior, and ground ants
  // respect exact START.EXE W1L2 patrol/slope/ledge boundaries.
  assets::LevelAssets w1l2 =
    assets::LoadLevel(archive, "W1L2", assets::CharacterId::kSmacks);
  world::LevelWorld w1l2_world(
    w1l2.world,
    std::move(w1l2.map),
    std::move(w1l2.area),
    assets::CharacterId::kSmacks,
    world::kPlayerMaxHealth
  );

  // Place player safely in the lower pit (950, 448) below W1L2 Edge-Jumper
  // (754, 384) and step 260 ticks: must turn at uphill slope 2019 (x=724) and
  // leap off right ledge 4027 (x=920), matching live START.EXE traces.
  w1l2_world.TeleportPlayer(950, 448);
  int jumper_min_x = 10000;
  int jumper_max_x = 0;
  bool jumper_leaped = false;
  for (int i = 0; i < 260; ++i) {
    (void)w1l2_world.Step({});
    for (
      const world::EnemyInstance& enemy : w1l2_world.Enemies().ActiveEnemies()
    ) {
      if (
        const auto* ej =
          std::get_if<world::EdgeJumpingBehavior>(&enemy.behavior)
      ) {
        if (enemy.home_x == 754) {
          jumper_min_x = std::min(jumper_min_x, enemy.body.PixelX());
          jumper_max_x = std::max(jumper_max_x, enemy.body.PixelX());
          if (ej->leaping) {
            jumper_leaped = true;
          }
        }
      }
    }
  }

  REQUIRE(jumper_min_x == 723);
  REQUIRE(jumper_max_x >= 920);
  REQUIRE(jumper_leaped);

  w1l2_world.TeleportPlayer(720, 480);  // near underwater ants in W1L2
  bool found_snorkel = false;
  for (
    const world::EnemyInstance& enemy : w1l2_world.Enemies().ActiveEnemies()
  ) {
    if (std::holds_alternative<world::SnorkelingBehavior>(enemy.behavior)) {
      found_snorkel = true;
      break;
    }
  }

  REQUIRE(found_snorkel);
}

}  // namespace
}  // namespace kellogg::game
