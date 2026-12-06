#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "world/camera.h"
#include "world/doors.h"
#include "world/entity_ids.h"
#include "world/interactables.h"
#include "world/kinematic_body.h"
#include "world/level_world.h"
#include "world/moving_platforms.h"
#include "world/player/player_controller.h"
#include "world/player/player_state.h"
#include "world/projectiles.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"
#include "world/world_input.h"
#include "world/world_step_context.h"

namespace kellogg::world {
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

struct TestWorldContext {
  CameraState camera{};
  LevelInventory inventory{};
  WorldFeedback feedback{};

  [[nodiscard]] WorldStepContext Bind(
    const assets::TileMap& map,
    const TileCollision& collision,
    PlayerState& player,
    std::optional<int> water_world_y = std::nullopt
  ) noexcept {
    return {
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = camera,
          .water_world_y = water_world_y,
        },
      .player = player,
      .inventory = inventory,
      .feedback = feedback,
    };
  }
};

TEST_CASE(
  "TileCollision evaluates per-world quadrants, slopes, spikes, and ReadMeta5"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  const TileCollision w2(assets::WorldId::kWorld2);
  const TileCollision w3(assets::WorldId::kWorld3);

  REQUIRE(w1.FlagsForTile(0x14U) == kSolidTopHalf);
  REQUIRE(w2.FlagsForTile(0x14U) == kSolidTopHalf);
  REQUIRE(w3.FlagsForTile(0x14U) == kSolidTopHalf);

  REQUIRE(w2.FlagsForTile(0x70U) == kSolidBottomHalf);
  REQUIRE(w2.FlagsForTile(0x106U) == kSolidFull);

  REQUIRE(w1.IsSpikeTile(0xB1U));
  REQUIRE_FALSE(w1.IsSpikeTile(0x3FU));
  REQUIRE(w2.IsSpikeTile(0x3FU));
  REQUIRE(w2.IsSpikeTile(0x67U));
  REQUIRE(w3.IsSpikeTile(0x156U));

  assets::TileMap map = MakeBlankMap(16, 16);
  map.SetWord(2, 5, 0x14U);
  map.SetWord(3, 5, 0x08U);
  map.SetWord(4, 5, 0x09U);
  map.SetWord(5, 5, 0x0AU);
  map.SetWord(6, 5, 0x0BU);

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

  map.SetWord(1, 2, assets::kTileMetaBit);
  map.SetWord(2, 2, 0U);
  map.SetWord(3, 2, assets::kTileMetaBit);
  map.SetWord(4, 2, assets::kTileMetaBit);
  map.SetWord(5, 2, 0U);
  REQUIRE(w1.ReadMeta5(map, 1, 2) == 22U);
}

TEST_CASE(
  "PlayerController FSM handles walk, sprint, variable jump, coyote, buffer"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  for (int x = 0; x < 30; ++x) {
    map.SetWord(x, 10, 0x14U);  // solid floor at y = 160
  }

  for (int y = 6; y < 10; ++y) {
    map.SetWord(15, y, assets::kTileWallBit);
  }

  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 64, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};

  WorldInput walk_right;
  walk_right.right = true;
  TestWorldContext test_ctx;
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerController(ctx, walk_right);
  }

  REQUIRE(player.IsGrounded());
  REQUIRE(player.body.vx_fp == kPlayerNormalMaxVx);
  REQUIRE_FALSE(player.IsSprinting());

  WorldInput sprint_right = walk_right;
  sprint_right.special = true;
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerController(ctx, sprint_right);
  }

  REQUIRE(player.body.vx_fp == kTonySprintMaxVx);
  REQUIRE(player.IsSprinting());

  for (int i = 0; i < 60; ++i) {
    (void)StepPlayerController(ctx, sprint_right);
  }

  REQUIRE(player.PixelX() <= 230);
  REQUIRE(player.body.vx_fp == 0);

  // Jump liftoff, variable jump release clamp, and no mid-air double jump.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};

  WorldInput jump_press;
  jump_press.confirm = true;
  jump_press.confirm_pressed = true;
  test_ctx.feedback = {};
  (void)StepPlayerController(ctx, jump_press);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kJump));
  REQUIRE_FALSE(player.IsGrounded());
  REQUIRE(std::holds_alternative<AirborneMode>(player.mode));
  REQUIRE(player.body.vy_fp < kPlayerJumpReleaseClampVy);

  const WorldInput idle;
  (void)StepPlayerController(ctx, idle);
  REQUIRE(player.body.vy_fp >= kPlayerJumpReleaseClampVy);

  while (player.body.vy_fp <= 0) {
    (void)StepPlayerController(ctx, idle);
  }

  const auto* air = std::get_if<AirborneMode>(&player.mode);
  REQUIRE(air != nullptr);
  REQUIRE(air->air_frames >= 1);
  test_ctx.feedback = {};
  (void)StepPlayerController(ctx, jump_press);
  REQUIRE_FALSE(test_ctx.feedback.Has(WorldEvent::kJump));

  // Ground jump buffer triggers jump on landing.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 152, kPlayerMaxHealth);
  player.body.vy_fp = FixedFromPx(2);
  WorldInput hold_jump;
  hold_jump.confirm = true;
  bool buffered_jumped = false;
  for (int i = 0; i < 10; ++i) {
    test_ctx.feedback = {};
    (void)StepPlayerController(ctx, hold_jump);
    if (test_ctx.feedback.Has(WorldEvent::kJump)) {
      buffered_jumped = true;
      break;
    }
  }

  REQUIRE(buffered_jumped);

  // Coyote time: walk off ledge at tx = 30 (x = 480) and jump within 9 frames.
  ResetPlayerAt(player, assets::CharacterId::kTony, 486, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  for (int i = 0; i < 4; ++i) {
    (void)StepPlayerController(ctx, idle);
  }

  REQUIRE_FALSE(player.IsGrounded());
  test_ctx.feedback = {};
  (void)StepPlayerController(ctx, jump_press);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kJump));

  // Walking up a 1:2 '/' hill onto a 0x4000-walled flat hilltop (like W1L1)
  // must clear the crest cleanly without snagging on the bottom wall probe.
  assets::TileMap hill = MakeBlankMap(20, 12);
  for (int x = 0; x < 4; ++x) {
    hill.SetWord(x, 8, 0x14U);  // flat approach at y = 128
  }

  hill.SetWord(4, 7, 0x08U);  // '/' lower half (y = 127..120)
  hill.SetWord(5, 7, 0x09U);  // '/' upper half (y = 119..112)
  for (int x = 6; x < 12; ++x) {
    hill.SetWord(
      x,
      7,
      static_cast<std::uint16_t>(
        0x16U | assets::kTileWallBit | assets::kTileCeilingBit
      )
    );
  }

  ResetPlayerAt(player, assets::CharacterId::kTony, 40, 128, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  WorldStepContext hill_ctx = test_ctx.Bind(hill, w1, player);
  for (int i = 0; i < 80; ++i) {
    (void)StepPlayerController(hill_ctx, walk_right);
  }

  REQUIRE(player.PixelX() > 112);
  REQUIRE(player.PixelY() == 112);
  REQUIRE(player.IsGrounded());
  REQUIRE_FALSE(player.IsOnSlope());
}

TEST_CASE("PlayerController FSM handles Smacks, Toucan Sam, and Coco modes") {
  const TileCollision w2(assets::WorldId::kWorld2);
  assets::TileMap map = MakeBlankMap(30, 20);
  for (int x = 0; x < 30; ++x) {
    map.SetWord(x, 16, 0x14U);
  }

  // Smacks enters SwimmingMode, dives, spawns bubble.
  PlayerState smacks;
  ResetPlayerAt(
    smacks,
    assets::CharacterId::kSmacks,
    80,
    145,
    kPlayerMaxHealth
  );
  const WorldInput idle;
  TestWorldContext test_ctx;
  WorldStepContext smacks_ctx = test_ctx.Bind(map, w2, smacks, 120);
  (void)StepPlayerController(smacks_ctx, idle);
  REQUIRE(smacks.IsInWater());
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kWaterSplash));

  WorldInput dive_and_bubble;
  dive_and_bubble.down = true;
  dive_and_bubble.special = true;
  dive_and_bubble.special_pressed = true;
  const PlayerStepEvents bubble_ev =
    StepPlayerController(smacks_ctx, dive_and_bubble);
  REQUIRE(bubble_ev.spawn_bubble);
  REQUIRE(smacks.body.vy_fp > 0);

  // Toucan Sam enters GlidingMode after >= 20 fall frames.
  PlayerState toucan;
  ResetPlayerAt(toucan, assets::CharacterId::kToucan, 80, 40, kPlayerMaxHealth);
  REQUIRE(toucan.StandingHeight() == 32);
  WorldStepContext toucan_ctx = test_ctx.Bind(map, w2, toucan, 220);
  for (int i = 0; i < 22; ++i) {
    (void)StepPlayerController(toucan_ctx, idle);
  }

  WorldInput flap;
  flap.confirm = true;
  flap.confirm_pressed = true;
  test_ctx.feedback = {};
  (void)StepPlayerController(toucan_ctx, flap);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kWingFlap));
  REQUIRE(toucan.IsGliding());
  REQUIRE(toucan.body.vy_fp < 0);

  // Coco grabs climbable branch into HangingMode and climbs into GroundedMode.
  for (int x = 4; x < 12; ++x) {
    map.SetWord(
      x,
      6,
      static_cast<std::uint16_t>(0x70U | assets::kTileClimbableBit)
    );
  }

  PlayerState coco;
  ResetPlayerAt(coco, assets::CharacterId::kCoco, 96, 142, kPlayerMaxHealth);
  coco.body.vy_fp = -kFpOne;
  WorldStepContext coco_ctx = test_ctx.Bind(map, w2, coco);
  WorldInput hold_up;
  hold_up.up = true;
  (void)StepPlayerController(coco_ctx, hold_up);
  REQUIRE(coco.IsHanging());

  WorldInput climb_up;
  climb_up.confirm = true;
  climb_up.confirm_pressed = true;
  (void)StepPlayerController(coco_ctx, climb_up);
  REQUIRE(coco.IsClimbing());
  for (int i = 0; i < 40; ++i) {
    (void)StepPlayerController(coco_ctx, idle);
  }

  REQUIRE_FALSE(coco.IsClimbing());
  REQUIRE_FALSE(coco.IsHanging());
  REQUIRE(coco.IsGrounded());
}

TEST_CASE(
  "TileEffects, MovingPlatforms, Doors, Interactables, Projectiles cooperate"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  assets::AreaData area;
  area.spawns[3] = {.raw_x = 128, .raw_y = 64};

  area.entities.push_back({.type_id = kEntityFlake0, .x = 32, .y = 64});
  area.entities.push_back(
    {.type_id = static_cast<std::uint8_t>(kEntityPlatformFirst + 2U),
      .x = 160,
      .y = 120}
  );
  area.entities.push_back({.type_id = kEntityKey1, .x = 32, .y = 64});
  area.entities.push_back(
    {.type_id = kEntityLockedDoorFirst, .x = 96, .y = 64}
  );
  area.entities.push_back({.type_id = kEntitySpringFlower, .x = 200, .y = 120});
  area.entities.push_back({.type_id = kEntityCerealBox, .x = 260, .y = 120});

  map.SetWord(9, 4, assets::kTileMetaBit);
  map.SetWord(10, 4, assets::kTileMetaBit);
  map.SetWord(12, 8, 16U);

  TileEffects tile_effects;
  MovingPlatforms platforms;
  DoorSystem doors;
  LevelInteractables interactables;
  ProjectilePool projectiles;

  tile_effects.PopulateFromArea(area, map);
  platforms.PopulateFromArea(area, map, w1);
  doors.PopulateFromArea(area, map, w1);
  interactables.PopulateFromArea(area);

  // Flake stamped on Populate (slot 400).
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 400U);

  // Circular platform starts on its circumference (anchor_x + 64, anchor_y).
  REQUIRE(platforms.Platforms().size() == 1U);
  REQUIRE(PxFromFixed(platforms.Platforms()[0].x_fp) == 160 + 64);
  REQUIRE(PxFromFixed(platforms.Platforms()[0].y_fp) == 120);

  // Flake & key pickup.
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 40, 80, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  TestWorldContext test_ctx;
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);

  tile_effects.Step(ctx, map);
  interactables.Step(ctx, projectiles);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kFlakeCollected));
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kKeyPickup));
  REQUIRE(test_ctx.inventory.collected_flakes == 1);
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 424U);
  REQUIRE((test_ctx.inventory.keys_mask & assets::kKey1Bit) != 0U);

  // Key 1 unlocks Door 1 and returns teleport to spawn 3.
  ResetPlayerAt(player, assets::CharacterId::kTony, 104, 80, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  WorldInput press_alt;
  press_alt.special = true;
  press_alt.special_pressed = true;
  test_ctx.feedback = {};
  const DoorInteraction door_res = doors.TryInteract(ctx, press_alt, area);
  REQUIRE(door_res.kind == DoorInteractionKind::kTeleport);
  REQUIRE(door_res.target_x == area.spawns[3].WorldX());
  REQUIRE(door_res.target_y == area.spawns[3].WorldY());
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kDoorActivated));
  REQUIRE((test_ctx.inventory.keys_mask & assets::kKey1Bit) == 0U);

  // Crumbling block animates to final slot.
  test_ctx.feedback = {};
  tile_effects.TriggerBlockAnimation(map, 12, 8, false, test_ctx.feedback);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kCrumbleBlock));
  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01ACU);
  for (int i = 0; i < 60; ++i) {
    tile_effects.Step(ctx, map);
  }

  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01B1U);

  // Spring flower launches player with uninterruptible AirborneMode and
  // automatically dismounts any active platform ride.
  ResetPlayerAt(player, assets::CharacterId::kTony, 210, 130, kPlayerMaxHealth);
  player.mode = GroundedMode{.riding_platform_id = 0U};
  player.body.vy_fp = FixedFromPx(1);
  test_ctx.feedback = {};
  interactables.Step(ctx, projectiles);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kSpringBounce));
  REQUIRE(player.body.vy_fp == kPlayerSpringVy);
  REQUIRE_FALSE(player.IsOnPlatform());
  const auto* spring_air = std::get_if<AirborneMode>(&player.mode);
  REQUIRE(spring_air != nullptr);
  REQUIRE(spring_air->uninterruptible_spring);

  // Grounded player cannot stomp a cereal box; falling airborne player breaks
  // it, rebounds via BouncePlayerStomp, and spawns 5 bouncing flakes.
  ResetPlayerAt(player, assets::CharacterId::kTony, 270, 130, kPlayerMaxHealth);
  player.mode = GroundedMode{.riding_platform_id = 0U};
  player.body.vy_fp = FixedFromPx(2);
  REQUIRE_FALSE(player.IsFalling());
  test_ctx.feedback = {};
  interactables.Step(ctx, projectiles);
  REQUIRE_FALSE(test_ctx.feedback.Has(WorldEvent::kBoxBroken));

  player.mode = AirborneMode{};
  REQUIRE(player.IsFalling());
  interactables.Step(ctx, projectiles);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kBoxBroken));
  REQUIRE(player.body.vy_fp == kPlayerStompReboundVy);
  REQUIRE_FALSE(player.IsOnPlatform());
  REQUIRE(projectiles.BouncingFlakeCount() == 5U);

  // Milk invincibility stays solid (no hurt blink) until timer expires.
  GrantMilkInvincibility(player);
  REQUIRE(player.IsMilkInvincible());
  player.invuln_timer = 2;
  REQUIRE(player.IsVisible());
  player.milk_invincible = false;
  REQUIRE_FALSE(player.IsMilkInvincible());
  REQUIRE_FALSE(player.IsVisible());

  // Bouncing flakes are erased once collected (no tombstone accumulation).
  for (int x = 0; x < 40; ++x) {
    map.SetWord(x, 12, 0x14U);
  }

  for (int i = 0; i < 72; ++i) {
    projectiles.Step(ctx);
  }

  const auto& first_flake = projectiles.BouncingFlakes().front();
  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    first_flake.body.PixelX(),
    first_flake.body.PixelY() + 10,
    kPlayerMaxHealth
  );
  const std::size_t before_collect = projectiles.BouncingFlakeCount();
  const int flakes_before = test_ctx.inventory.collected_flakes;
  projectiles.Step(ctx);
  REQUIRE(test_ctx.inventory.collected_flakes > flakes_before);
  REQUIRE(projectiles.BouncingFlakeCount() < before_collect);

  // Smacks bubbles enforce max 2 active and clear cleanly.
  test_ctx.feedback = {};
  projectiles.SpawnBubble(player, test_ctx.feedback);
  projectiles.SpawnBubble(player, test_ctx.feedback);
  projectiles.SpawnBubble(player, test_ctx.feedback);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kBubbleSpawned));
  REQUIRE(projectiles.ActiveBubbleCount() == kMaxActiveBubbles);
  projectiles.ClearBubbles();
  REQUIRE(projectiles.ActiveBubbleCount() == 0U);

  // Camera snaps and clamps cleanly inside map bounds.
  CameraState cam;
  SnapCameraToPoint(cam, 200, 100, map);
  REQUIRE(cam.x == 40);
  REQUIRE(cam.y == 12);

  // RenderQueue preserves pushed layer and sprite bank metadata.
  RenderQueue queue;
  queue.Push(RenderLayer::kDoors, SpriteBankId::kDoors, 0x03A7U, 10, 20);
  queue.Push(
    RenderLayer::kPlayer,
    SpriteBankId::kCharacter,
    0x0001U,
    30,
    40,
    true
  );
  REQUIRE(queue.Commands().size() == 2U);
  REQUIRE(queue.Commands()[0].layer == RenderLayer::kDoors);
  REQUIRE(queue.Commands()[0].bank == SpriteBankId::kDoors);
  REQUIRE(queue.Commands()[1].layer == RenderLayer::kPlayer);
  REQUIRE(queue.Commands()[1].bank == SpriteBankId::kCharacter);
  REQUIRE(queue.Commands()[1].white_flash);
}

TEST_CASE(
  "LevelWorld drives 4-phase tick, timer timeout, pit death, and door exit"
) {
  assets::TileMap map = MakeBlankMap(40, 20);
  for (int x = 0; x < 30; ++x) {
    map.SetWord(x, 10, 0x14U);  // solid floor at y = 160
  }

  assets::AreaData area;
  // AreaSpawn adds kSpawnOffsetX (32) and kSpawnOffsetY (48) -> world (80,
  // 144).
  area.spawns[0] = {.raw_x = 48, .raw_y = 96};
  area.entities.push_back({.type_id = kEntityExitDoor, .x = 64, .y = 120});

  LevelWorld world(
    assets::WorldId::kWorld1,
    map,
    area,
    assets::CharacterId::kTony,
    kPlayerMaxHealth,
    /*initial_timer_seconds=*/1
  );
  REQUIRE(world.TimerSeconds() == 1);
  REQUIRE_FALSE(world.TimedOut());

  // Standing still for 70 ticks decrements timer to 0 and triggers timeout
  // death.
  const WorldInput idle;
  bool hurt_on_timeout = false;
  for (int i = 0; i < 70; ++i) {
    const WorldStepResult step = world.Step(idle);
    if (step.feedback.Has(WorldEvent::kPlayerHurt)) {
      hurt_on_timeout = true;
    }
  }

  REQUIRE(world.TimerSeconds() == 0);
  REQUIRE(world.TimedOut());
  REQUIRE(hurt_on_timeout);
  REQUIRE(world.Player().IsDying());

  // RespawnAtStart resets timer, clears TimedOut, and restores player health.
  world.RespawnAtStart(kPlayerMinRespawnHealth);
  REQUIRE(world.TimerSeconds() == 1);
  REQUIRE_FALSE(world.TimedOut());
  REQUIRE(world.Player().IsActive());
  REQUIRE(world.Player().health == kPlayerMinRespawnHealth);

  // Settle onto floor, then activate exit door -> ExitingDoorMode completes.
  for (int i = 0; i < 20; ++i) {
    (void)world.Step(idle);
  }

  REQUIRE(world.Player().IsGrounded());
  WorldInput enter_door;
  enter_door.special = true;
  enter_door.special_pressed = true;
  const WorldStepResult door_step = world.Step(enter_door);
  REQUIRE(door_step.door.kind == DoorInteractionKind::kExitDoor);
  REQUIRE(world.Player().IsExitingDoor());

  bool completed = false;
  for (int i = 0; i < kPlayerExitDoorFrames + 2; ++i) {
    if (world.Step(idle).exit_door_finished) {
      completed = true;
      break;
    }
  }

  REQUIRE(completed);

  // Falling off the bottom of a floorless map triggers pit death and hurt
  // event.
  LevelWorld pit_world(
    assets::WorldId::kWorld1,
    MakeBlankMap(40, 20),
    area,
    assets::CharacterId::kTony,
    kPlayerMaxHealth
  );
  bool pit_hurt = false;
  for (int i = 0; i < 120; ++i) {
    const WorldStepResult pit_step = pit_world.Step(idle);
    if (pit_step.feedback.Has(WorldEvent::kPlayerHurt)) {
      pit_hurt = true;
      break;
    }
  }

  REQUIRE(pit_world.Player().IsDying());
  REQUIRE(pit_hurt);

  // EmitSprites emits descriptors for doors and player without SpriteSheets.
  RenderQueue queue;
  world.EmitSprites(queue);
  REQUIRE_FALSE(queue.Commands().empty());
}

}  // namespace
}  // namespace kellogg::world
