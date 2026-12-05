#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/gameplay_screen.h"
#include "game/input_state.h"
#include "game/level_objects.h"
#include "game/player_physics.h"
#include "game/run_state.h"
#include "game/tile_collision.h"
#include "presentation/small_font_renderer.h"
#include "support/original_data.h"

namespace kellogg::game {
namespace {

assets::TileMap MakeBlankMap(std::uint16_t width, std::uint16_t height) {
  assets::TileMap map;
  map.width = width;
  map.height = height;
  map.tiles.assign(
    static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
    0U
  );
  return map;
}

void SetTile(
  assets::TileMap& map,
  int tx,
  int ty,
  std::uint16_t word
) noexcept {
  map.tiles
    [static_cast<std::size_t>(ty) * map.width + static_cast<std::size_t>(tx)] =
    word;
}

TEST_CASE(
  "TileCollision evaluates per-world quadrants, slopes, spikes, and ReadMeta5"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  const TileCollision w2(assets::WorldId::kWorld2);
  const TileCollision w3(assets::WorldId::kWorld3);

  // Tile 0x14 is top-half solid (0x0C) across all worlds.
  REQUIRE(w1.FlagsForTile(0x14U) == kSolidTopHalf);
  REQUIRE(w2.FlagsForTile(0x14U) == kSolidTopHalf);
  REQUIRE(w3.FlagsForTile(0x14U) == kSolidTopHalf);

  // World 2 has bottom-half (0x03) and full-solid (0x0F) tiles.
  REQUIRE(w2.FlagsForTile(0x70U) == kSolidBottomHalf);
  REQUIRE(w2.FlagsForTile(0x106U) == kSolidFull);

  // Spikes per world.
  REQUIRE(w1.IsSpikeTile(0xB1U));
  REQUIRE_FALSE(w1.IsSpikeTile(0x3FU));
  REQUIRE(w2.IsSpikeTile(0x3FU));
  REQUIRE(w2.IsSpikeTile(0x67U));
  REQUIRE(w3.IsSpikeTile(0x156U));

  // Quadrant and slope geometry tests.
  assets::TileMap map = MakeBlankMap(16, 16);
  SetTile(map, 2, 5, 0x14U);  // top-half solid at y = 80..87
  SetTile(map, 3, 5, 0x08U);  // '/' lower slope (0x10): y_surf 95 -> 88
  SetTile(map, 4, 5, 0x09U);  // '/' upper slope (0x50): y_surf 87 -> 80
  SetTile(map, 5, 5, 0x0AU);  // '\' upper slope (0x70): y_surf 80 -> 87
  SetTile(map, 6, 5, 0x0BU);  // '\' lower slope (0x30): y_surf 88 -> 95

  REQUIRE(w1.IsSolidFloorAt(map, 34, 80));
  REQUIRE(w1.IsSolidFloorAt(map, 34, 87));
  REQUIRE_FALSE(w1.IsSolidFloorAt(map, 34, 88));

  REQUIRE(w1.SlopeSurfaceYAt(map, 3 * 16 + 0, 88) == 95);
  REQUIRE(w1.SlopeSurfaceYAt(map, 3 * 16 + 15, 88) == 88);
  REQUIRE(w1.SlopeSurfaceYAt(map, 4 * 16 + 0, 84) == 87);
  REQUIRE(w1.SlopeSurfaceYAt(map, 4 * 16 + 15, 84) == 80);
  REQUIRE(w1.SlopeSurfaceYAt(map, 5 * 16 + 0, 84) == 80);
  REQUIRE(w1.SlopeSurfaceYAt(map, 5 * 16 + 15, 84) == 87);
  REQUIRE(w1.SlopeSurfaceYAt(map, 6 * 16 + 0, 88) == 88);
  REQUIRE(w1.SlopeSurfaceYAt(map, 6 * 16 + 15, 88) == 95);

  // 5-bit MSB-first metadata decoder: 10110 = 22.
  SetTile(map, 1, 2, assets::kTileMetaBit);
  SetTile(map, 2, 2, 0U);
  SetTile(map, 3, 2, assets::kTileMetaBit);
  SetTile(map, 4, 2, assets::kTileMetaBit);
  SetTile(map, 5, 2, 0U);
  REQUIRE(w1.ReadMeta5(map, 1, 2) == 22U);
}

TEST_CASE(
  "PlayerPhysics walk, Tony sprint, variable jump, coyote, buffer, and walls"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  for (int x = 0; x < 30; ++x) {
    SetTile(map, x, 10, 0x14U);  // solid floor at y = 160
  }

  // Wall at tx = 15.
  for (int y = 6; y < 10; ++y) {
    SetTile(map, 15, y, assets::kTileWallBit);
  }

  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 64, 160, kPlayerMaxHealth);
  player.grounded = true;

  // Normal walk accelerates to 1.5 px/f (0x18000).
  InputState walk_right;
  walk_right.right = true;
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerPhysics(player, walk_right, map, w1, std::nullopt, 0);
  }

  REQUIRE(player.grounded);
  REQUIRE(player.vx_fp == kPlayerNormalMaxVx);
  REQUIRE_FALSE(player.sprinting);

  // Tony ALT sprint accelerates to 3.0 px/f (0x30000) and activates sprint
  // flag.
  InputState sprint_right = walk_right;
  sprint_right.special = true;
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerPhysics(player, sprint_right, map, w1, std::nullopt, 0);
  }

  REQUIRE(player.vx_fp == kTonySprintMaxVx);
  REQUIRE(player.sprinting);

  // Stop at wall (tx = 15 -> x = 240, half-width 10 -> x <= 230).
  for (int i = 0; i < 60; ++i) {
    (void)StepPlayerPhysics(player, sprint_right, map, w1, std::nullopt, 0);
  }

  REQUIRE(player.PixelX() <= 230);
  REQUIRE(player.vx_fp == 0);

  // Jump liftoff, variable jump release clamp, and no mid-air double jump.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 160, kPlayerMaxHealth);
  player.grounded = true;

  InputState jump_press;
  jump_press.confirm = true;
  jump_press.confirm_pressed = true;
  const PlayerStepEvents ev =
    StepPlayerPhysics(player, jump_press, map, w1, std::nullopt, 0);
  REQUIRE(ev.jumped);
  REQUIRE_FALSE(player.grounded);
  REQUIRE(player.vy_fp < kPlayerJumpReleaseClampVy);

  // Releasing jump immediately clamps upward vy to -2.0 px/f (+ gravity).
  const InputState idle;
  (void)StepPlayerPhysics(player, idle, map, w1, std::nullopt, 0);
  REQUIRE(player.vy_fp >= kPlayerJumpReleaseClampVy);

  // Reaching the apex and pressing jump must NOT trigger a mid-air double jump.
  while (player.vy_fp <= 0) {
    (void)StepPlayerPhysics(player, idle, map, w1, std::nullopt, 0);
  }

  REQUIRE(player.air_frames >= 1);
  const PlayerStepEvents midair_ev =
    StepPlayerPhysics(player, jump_press, map, w1, std::nullopt, 0);
  REQUIRE_FALSE(midair_ev.jumped);

  // Ground jump buffer: holding jump for a few frames before touching ground
  // triggers a jump automatically on the frame after landing.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 152, kPlayerMaxHealth);
  player.vy_fp = FixedFromPx(2);
  InputState hold_jump;
  hold_jump.confirm = true;
  bool buffered_jumped = false;
  for (int i = 0; i < 10; ++i) {
    const PlayerStepEvents step_ev =
      StepPlayerPhysics(player, hold_jump, map, w1, std::nullopt, 0);
    if (step_ev.jumped) {
      buffered_jumped = true;
      break;
    }
  }

  REQUIRE(buffered_jumped);

  // Coyote time: walk off ledge at tx = 30 (x = 480) and jump within 9 frames.
  ResetPlayerAt(player, assets::CharacterId::kTony, 486, 160, kPlayerMaxHealth);
  player.grounded = true;
  for (int i = 0; i < 4; ++i) {
    (void)StepPlayerPhysics(player, idle, map, w1, std::nullopt, 0);
  }

  REQUIRE_FALSE(player.grounded);
  REQUIRE(player.air_frames > 0);
  REQUIRE(player.air_frames <= 9);
  const PlayerStepEvents coyote_ev =
    StepPlayerPhysics(player, jump_press, map, w1, std::nullopt, 0);
  REQUIRE(coyote_ev.jumped);
}

TEST_CASE("PlayerPhysics Smacks swimming, Toucan flight, and Coco climbing") {
  const TileCollision w2(assets::WorldId::kWorld2);
  assets::TileMap map = MakeBlankMap(30, 20);
  for (int x = 0; x < 30; ++x) {
    SetTile(map, x, 16, 0x14U);
  }

  // Smacks enters water at water_y = 120 (surface_y = 142), dives, fires
  // bubble.
  PlayerState smacks;
  ResetPlayerAt(
    smacks,
    assets::CharacterId::kSmacks,
    80,
    145,
    kPlayerMaxHealth
  );
  const InputState idle;
  const PlayerStepEvents splash =
    StepPlayerPhysics(smacks, idle, map, w2, 120, 0);
  REQUIRE(smacks.in_water);
  REQUIRE(splash.flapped_or_splashed);

  InputState dive_and_bubble;
  dive_and_bubble.down = true;
  dive_and_bubble.special = true;
  dive_and_bubble.special_pressed = true;
  const PlayerStepEvents bubble_ev =
    StepPlayerPhysics(smacks, dive_and_bubble, map, w2, 120, 0);
  REQUIRE(bubble_ev.spawn_bubble);
  REQUIRE(smacks.vy_fp > 0);

  // Toucan Sam floats safely on water and flies after >= 20 fall frames.
  PlayerState toucan;
  ResetPlayerAt(toucan, assets::CharacterId::kToucan, 80, 40, kPlayerMaxHealth);
  REQUIRE(toucan.StandingHeight() == 32);
  for (int i = 0; i < 22; ++i) {
    (void)StepPlayerPhysics(toucan, idle, map, w2, 220, 0);
  }

  REQUIRE(toucan.air_frames >= 20);
  InputState flap;
  flap.confirm = true;
  flap.confirm_pressed = true;
  const PlayerStepEvents flap_ev =
    StepPlayerPhysics(toucan, flap, map, w2, 220, 0);
  REQUIRE(flap_ev.flapped_or_splashed);
  REQUIRE(toucan.gliding);
  REQUIRE(toucan.vy_fp < 0);

  // Coco grabs a 0x2000 climbable branch while rising with Up held.
  for (int x = 4; x < 12; ++x) {
    SetTile(
      map,
      x,
      6,
      static_cast<std::uint16_t>(0x70U | assets::kTileClimbableBit)
    );
  }

  PlayerState coco;
  ResetPlayerAt(coco, assets::CharacterId::kCoco, 96, 142, kPlayerMaxHealth);
  coco.vy_fp = -kFpOne;
  InputState hold_up;
  hold_up.up = true;
  (void)StepPlayerPhysics(coco, hold_up, map, w2, std::nullopt, 0);
  REQUIRE(coco.hanging);

  // Pressing Space while hanging starts the 35-frame climb onto the ledge.
  InputState climb_up;
  climb_up.confirm = true;
  climb_up.confirm_pressed = true;
  (void)StepPlayerPhysics(coco, climb_up, map, w2, std::nullopt, 0);
  REQUIRE(coco.climb_timer > 0);
  for (int i = 0; i < 40; ++i) {
    (void)StepPlayerPhysics(coco, idle, map, w2, std::nullopt, 0);
  }

  REQUIRE(coco.climb_timer == 0);
  REQUIRE_FALSE(coco.hanging);
  REQUIRE(coco.grounded);
}

TEST_CASE(
  "LevelObjects handles flakes, blocks, platforms, clouds, springs, and doors"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(30, 20);
  assets::AreaData area;
  area.spawns[3] = {.raw_x = 128, .raw_y = 64};

  // Place a flake (tid 151) at tile (2, 4), a circular platform (tid 73) at
  // (160, 120), a locked door 1 (tid 196) at tile (6, 4) with spawn_target = 3,
  // a key 1 (tid 166) at (32, 64), and a spring flower (tid 41) at (200, 120).
  area.entities.push_back({.type_id = 151, .x = 32, .y = 64});
  area.entities.push_back({.type_id = 73, .x = 160, .y = 120});
  area.entities.push_back({.type_id = 166, .x = 32, .y = 64});
  area.entities.push_back({.type_id = 196, .x = 96, .y = 64});
  area.entities.push_back({.type_id = 41, .x = 200, .y = 120});

  // Encode spawn_target = 3 (binary 00011) at door tile row (6..10, 4).
  SetTile(map, 9, 4, assets::kTileMetaBit);
  SetTile(map, 10, 4, assets::kTileMetaBit);

  // Place a crumbling block (tid 16) at tile (12, 8).
  SetTile(map, 12, 8, 16U);

  LevelObjects objects;
  objects.Populate(area, map, w1);

  // Flake tile is stamped immediately on Populate (slot 400).
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 400U);

  // Circular platform starts on its orbital circumference (anchor_x + 64,
  // anchor_y), avoiding a tick-1 jump from the center.
  REQUIRE(objects.MovingPlatforms().size() == 1U);
  REQUIRE(PxFromFixed(objects.MovingPlatforms()[0].x_fp) == 160 + 64);
  REQUIRE(PxFromFixed(objects.MovingPlatforms()[0].y_fp) == 120);

  // Collecting the flake updates RunState::flakes and replaces tile with slot
  // 424.
  RunState run_state;
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 40, 80, kPlayerMaxHealth);
  player.grounded = true;
  ObjectStepFeedback feedback{};
  objects.UpdateFlakeTiles(map, player, run_state, feedback);
  REQUIRE(feedback.flake_collected);
  REQUIRE(objects.CollectedFlakes() == 1);
  REQUIRE(run_state.flakes == 1U);
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 424U);

  // Collecting Key 1 enables opening Locked Door 1, consuming the key and
  // returning a teleport to spawn 3.
  const assets::GameplayAssets empty_assets{};
  const assets::SpriteSheet empty_cereal{};
  objects
    .UpdatePickups(player, empty_assets, empty_cereal, run_state, feedback);
  REQUIRE((objects.KeysMask() & 0x01U) != 0U);

  ResetPlayerAt(player, assets::CharacterId::kTony, 104, 80, kPlayerMaxHealth);
  player.grounded = true;
  InputState press_alt;
  press_alt.special = true;
  press_alt.special_pressed = true;
  const DoorInteraction door_res =
    objects.TryInteractWithDoor(press_alt, player, area, feedback);
  REQUIRE(door_res.kind == DoorInteractionKind::kTeleport);
  REQUIRE(door_res.target_x == area.spawns[3].WorldX());
  REQUIRE(door_res.target_y == area.spawns[3].WorldY());
  REQUIRE((objects.KeysMask() & 0x01U) == 0U);

  // Crumbling block steps through W*ANI.ICO frames when stood on.
  objects.TriggerBlockAnimation(map, 12, 8, false, feedback);
  REQUIRE(feedback.crumble_block);
  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01ACU);
  for (int i = 0; i < 60; ++i) {
    objects.UpdateAnimatedBlocks(map);
  }

  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01B1U);

  // Spring flower launches player upward with uninterruptible impulse.
  ResetPlayerAt(player, assets::CharacterId::kTony, 210, 130, kPlayerMaxHealth);
  player.vy_fp = FixedFromPx(1);
  objects.UpdateSpringsAndClouds(player, empty_assets, feedback);
  REQUIRE(feedback.spring_bounced);
  REQUIRE(player.vy_fp == kPlayerSpringVy);
  REQUIRE(player.uninterruptible_spring);
}

TEST_CASE(
  "GameplayScreen runs W1L0 and W1L1 with movement, pause, cheat swap, timer",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const assets::HudAssets hud = assets::LoadHudAssets(archive);
  const assets::GameplayAssets gameplay_assets =
    assets::LoadGameplayAssets(archive);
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
    gameplay_assets,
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
