#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "engine/input_state.h"
#include "support/original_data.h"
#include "world/camera.h"
#include "world/doors.h"
#include "world/entity_ids.h"
#include "world/interactables.h"
#include "world/kinematic_body.h"
#include "world/level_world.h"
#include "world/moving_platforms.h"
#include "world/player/player_controller.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/water_bubbles.h"
#include "world/world_context.h"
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

  REQUIRE(w1.SlopeAt(map, 3 * 16 + 0, 88).value().surface_y == 95);
  REQUIRE(w1.SlopeAt(map, 3 * 16 + 15, 88).value().surface_y == 88);
  REQUIRE(w1.SlopeAt(map, 4 * 16 + 0, 84).value().surface_y == 87);
  REQUIRE(w1.SlopeAt(map, 4 * 16 + 15, 84).value().surface_y == 80);
  REQUIRE(w1.SlopeAt(map, 5 * 16 + 0, 84).value().surface_y == 80);
  REQUIRE(w1.SlopeAt(map, 5 * 16 + 15, 84).value().surface_y == 87);
  REQUIRE(w1.SlopeAt(map, 6 * 16 + 0, 88).value().surface_y == 88);
  REQUIRE(w1.SlopeAt(map, 6 * 16 + 15, 88).value().surface_y == 95);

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

  engine::InputState walk_right;
  walk_right.right = true;
  TestWorldContext test_ctx;
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerController(ctx, walk_right);
  }

  REQUIRE(player.IsGrounded());
  REQUIRE(player.body.vx_fp == kPlayerNormalMaxVx);
  REQUIRE_FALSE(player.IsSprinting());

  engine::InputState sprint_right = walk_right;
  sprint_right.special = true;
  for (int i = 0; i < 20; ++i) {
    (void)StepPlayerController(ctx, sprint_right);
  }

  REQUIRE(player.body.vx_fp == kTonySprintMaxVx);
  REQUIRE(player.IsSprinting());

  for (int i = 0; i < 60; ++i) {
    (void)StepPlayerController(ctx, sprint_right);
  }

  REQUIRE(player.body.PixelX() <= 230);
  REQUIRE(player.body.vx_fp == 0);

  // Jump liftoff, variable jump release clamp, and no mid-air double jump.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};

  engine::InputState jump_press;
  jump_press.confirm = true;
  jump_press.confirm_pressed = true;
  test_ctx.feedback = {};
  (void)StepPlayerController(ctx, jump_press);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kJump));
  REQUIRE_FALSE(player.IsGrounded());
  REQUIRE(std::holds_alternative<AirborneMode>(player.mode));
  REQUIRE(player.body.vy_fp < kPlayerJumpReleaseClampVy);

  const engine::InputState idle;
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
  engine::InputState hold_jump;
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

  REQUIRE(player.body.PixelX() > 112);
  REQUIRE(player.body.PixelY() == 112);
  REQUIRE(player.IsGrounded());
  REQUIRE(player.SlopeState() == 0);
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
  const engine::InputState idle;
  TestWorldContext test_ctx;
  WorldStepContext smacks_ctx = test_ctx.Bind(map, w2, smacks, 120);
  (void)StepPlayerController(smacks_ctx, idle);
  REQUIRE(smacks.IsInWater());
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kWaterSplash));

  engine::InputState dive_and_bubble;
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
  REQUIRE(TraitsForCharacter(toucan.character).standing_height == 32);
  WorldStepContext toucan_ctx = test_ctx.Bind(map, w2, toucan, 220);
  for (int i = 0; i < 22; ++i) {
    (void)StepPlayerController(toucan_ctx, idle);
  }

  engine::InputState flap;
  flap.confirm = true;
  flap.confirm_pressed = true;
  test_ctx.feedback = {};
  (void)StepPlayerController(toucan_ctx, flap);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kWingFlap));
  REQUIRE(std::holds_alternative<GlidingMode>(toucan.mode));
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
  engine::InputState hold_up;
  hold_up.up = true;
  (void)StepPlayerController(coco_ctx, hold_up);
  REQUIRE(std::holds_alternative<HangingMode>(coco.mode));

  engine::InputState climb_up;
  climb_up.confirm = true;
  climb_up.confirm_pressed = true;
  (void)StepPlayerController(coco_ctx, climb_up);
  REQUIRE(std::holds_alternative<ClimbingMode>(coco.mode));
  for (int i = 0; i < 40; ++i) {
    (void)StepPlayerController(coco_ctx, idle);
  }

  REQUIRE_FALSE(std::holds_alternative<ClimbingMode>(coco.mode));
  REQUIRE_FALSE(std::holds_alternative<HangingMode>(coco.mode));
  REQUIRE(coco.IsGrounded());
}

TEST_CASE("Tony standing jump height and water damage bounce match START.EXE") {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(20, 20);
  for (int x = 0; x < 20; ++x) {
    map.SetWord(x, 12, 0x05U);
  }

  // Standing full jump on flat ground: 83.25 px apex (START.EXE 1010:56da).
  PlayerState tony;
  ResetPlayerAt(tony, assets::CharacterId::kTony, 80, 192, kPlayerMaxHealth);
  tony.mode = GroundedMode{};
  TestWorldContext test_ctx;
  WorldStepContext ground_ctx = test_ctx.Bind(map, w1, tony);

  engine::InputState hold_jump;
  hold_jump.confirm = true;
  hold_jump.confirm_pressed = true;
  std::int32_t min_y_fp = tony.body.y_fp;
  for (int i = 0; i < 60; ++i) {
    (void)StepPlayerController(ground_ctx, hold_jump);
    hold_jump.confirm_pressed = false;
    min_y_fp = std::min(min_y_fp, tony.body.y_fp);
  }

  // 83.25 px = 0x00534000 in 16.16 fixed point.
  REQUIRE(FixedFromPx(192) - min_y_fp == 0x00534000);

  // Water bounce: triggers at water_y + 20, applies 2 HP damage, and launches
  // with full jump impulse on the first hit (clearing a ledge 32 px above).
  assets::TileMap open_map = MakeBlankMap(20, 20);
  const int water_y = 200;
  ResetPlayerAt(
    tony,
    assets::CharacterId::kTony,
    80,
    water_y + 18,
    kPlayerMaxHealth
  );
  tony.body.vy_fp = kPlayerMaxFallVy;
  test_ctx.feedback = {};
  WorldStepContext water_ctx = test_ctx.Bind(open_map, w1, tony, water_y);

  const engine::InputState idle;
  (void)StepPlayerController(water_ctx, idle);
  REQUIRE(tony.health == kPlayerMaxHealth - 2);
  REQUIRE(tony.body.vy_fp == kPlayerJumpVy);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kPlayerHurt));
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kJump));

  // Holding jump rises 83.25 px from water_y + 22 -> well above water_y - 32.
  engine::InputState water_jump;
  water_jump.confirm = true;
  std::int32_t water_min_y_fp = tony.body.y_fp;
  for (int i = 0; i < 45; ++i) {
    (void)StepPlayerController(water_ctx, water_jump);
    water_min_y_fp = std::min(water_min_y_fp, tony.body.y_fp);
  }

  REQUIRE(PxFromFixed(water_min_y_fp) < water_y - 32);

  // Fatal water hit enters DyingMode without launching.
  ResetPlayerAt(tony, assets::CharacterId::kTony, 80, water_y + 18, 2);
  tony.health = 2;
  tony.body.vy_fp = kPlayerMaxFallVy;
  test_ctx.feedback = {};
  (void)StepPlayerController(water_ctx, idle);
  REQUIRE(tony.IsDying());
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kPlayerHurt));
  REQUIRE_FALSE(test_ctx.feedback.Has(WorldEvent::kJump));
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
  WaterBubblePool bubbles;

  tile_effects.PopulateFromArea(area, map);
  platforms.PopulateFromArea(area, map, w1);
  doors.PopulateFromArea(area, map, w1);
  interactables.PopulateFromArea(area);

  // Flake stamped on Populate (slot 400).
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 400U);

  // Circular platform snaps anchor to 16-px tile boundary (160, 112) and starts
  // on its circumference at angle 0 (sin=0, cos=+127 -> y + 63.5).
  REQUIRE(platforms.Platforms().size() == 1U);
  REQUIRE(PxFromFixed(platforms.Platforms()[0].x_fp) == 160);
  REQUIRE(PxFromFixed(platforms.Platforms()[0].y_fp) == 112 + 63);

  // Flake & key pickup.
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 40, 80, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  TestWorldContext test_ctx;
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);

  tile_effects.Step(ctx, map);
  interactables.Step(ctx);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kFlakeCollected));
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kKeyPickup));
  REQUIRE(test_ctx.inventory.collected_flakes == 1);
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 424U);
  REQUIRE((test_ctx.inventory.keys_mask & assets::kKey1Bit) != 0U);

  // Key 1 unlocks Door 1 and returns teleport to spawn 3.
  ResetPlayerAt(player, assets::CharacterId::kTony, 104, 80, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  engine::InputState press_alt;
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
  interactables.Step(ctx);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kSpringBounce));
  REQUIRE(player.body.vy_fp == kPlayerSpringVy);
  REQUIRE_FALSE(player.RidingPlatformId().has_value());
  const auto* spring_air = std::get_if<AirborneMode>(&player.mode);
  REQUIRE(spring_air != nullptr);
  REQUIRE(spring_air->uninterruptible_spring);

  // Grounded player cannot stomp a cereal box; falling airborne player breaks
  // it, rebounds via LaunchPlayerSpring, and spawns 5 bouncing flakes.
  ResetPlayerAt(player, assets::CharacterId::kTony, 270, 130, kPlayerMaxHealth);
  player.mode = GroundedMode{.riding_platform_id = 0U};
  player.body.vy_fp = FixedFromPx(2);
  REQUIRE_FALSE(player.IsFalling());
  test_ctx.feedback = {};
  interactables.Step(ctx);
  REQUIRE_FALSE(test_ctx.feedback.Has(WorldEvent::kBoxBroken));

  player.mode = AirborneMode{};
  REQUIRE(player.IsFalling());
  interactables.Step(ctx);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kBoxBroken));
  REQUIRE(player.body.vy_fp == kPlayerStompReboundVy);
  REQUIRE_FALSE(player.RidingPlatformId().has_value());
  REQUIRE(interactables.BouncingFlakes().size() == 5U);

  // Both Milk invincibility and hurt invulnerability blink on (timer & 2) != 0
  // matching START.EXE 1010:5ae4..5afe.
  GrantMilkInvincibility(player);
  REQUIRE(player.IsMilkInvincible());
  player.invuln_timer = 2;
  REQUIRE_FALSE(player.IsVisible());
  player.invuln_timer = 4;
  REQUIRE(player.IsVisible());
  player.milk_invincible = false;
  REQUIRE_FALSE(player.IsMilkInvincible());
  player.invuln_timer = 2;
  REQUIRE_FALSE(player.IsVisible());

  // Bouncing flakes are erased once collected (no tombstone accumulation).
  for (int x = 0; x < 40; ++x) {
    map.SetWord(x, 12, 0x14U);
  }

  for (int i = 0; i < 72; ++i) {
    interactables.Step(ctx);
  }

  const auto& first_flake = interactables.BouncingFlakes().front();
  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    first_flake.body.PixelX(),
    first_flake.body.PixelY() + 10,
    kPlayerMaxHealth
  );
  const std::size_t before_collect = interactables.BouncingFlakes().size();
  const int flakes_before = test_ctx.inventory.collected_flakes;
  interactables.Step(ctx);
  REQUIRE(test_ctx.inventory.collected_flakes > flakes_before);
  REQUIRE(interactables.BouncingFlakes().size() < before_collect);

  // Smacks bubbles enforce max 2 active and clear cleanly.
  test_ctx.feedback = {};
  bubbles.Spawn(player, test_ctx.feedback);
  bubbles.Spawn(player, test_ctx.feedback);
  bubbles.Spawn(player, test_ctx.feedback);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kBubbleSpawned));
  REQUIRE(bubbles.Items().size() == kMaxActiveBubbles);
  bubbles.Clear();
  REQUIRE(bubbles.Items().empty());

  // Camera snaps and clamps cleanly inside map bounds.
  CameraState cam;
  SnapCameraToPoint(cam, 200, 100, map);
  REQUIRE(cam.x == 40);
  REQUIRE(cam.y == 12);

  // SpriteDrawCmd preserves pushed layer and sprite bank metadata.
  std::vector<SpriteDrawCmd> queue;
  queue.push_back(
    {
      .layer = RenderLayer::kDoors,
      .bank = SpriteBankId::kDoors,
      .sprite_id = 0x03A7U,
      .world_x = 10,
      .world_y = 20,
    }
  );
  queue.push_back(
    {
      .layer = RenderLayer::kPlayer,
      .bank = SpriteBankId::kCharacter,
      .sprite_id = 0x0001U,
      .world_x = 30,
      .world_y = 40,
      .white_flash = true,
    }
  );
  REQUIRE(queue.size() == 2U);
  REQUIRE(queue[0].layer == RenderLayer::kDoors);
  REQUIRE(queue[0].bank == SpriteBankId::kDoors);
  REQUIRE(queue[1].layer == RenderLayer::kPlayer);
  REQUIRE(queue[1].bank == SpriteBankId::kCharacter);
  REQUIRE(queue[1].white_flash);
}

TEST_CASE("DoorSystem emits switch booth closed by default and opens on use") {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  assets::AreaData area;
  area.spawns[0] = {.raw_x = 16, .raw_y = 64};

  // Place one door of each type at distinct X positions.
  area.entities.push_back({.type_id = kEntityExitDoor, .x = 32, .y = 64});
  area.entities.push_back(
    {.type_id = kEntityLockedDoorFirst, .x = 96, .y = 64}
  );
  area.entities.push_back(
    {.type_id = static_cast<std::uint8_t>(kEntityLockedDoorFirst + 1U),
      .x = 160,
      .y = 64}
  );
  area.entities.push_back(
    {.type_id = kEntityLockedDoorLast, .x = 224, .y = 64}
  );
  area.entities.push_back({.type_id = kEntitySwitchDoor, .x = 288, .y = 64});
  area.entities.push_back({.type_id = kEntityUnlockedDoor, .x = 352, .y = 64});

  DoorSystem doors;
  doors.PopulateFromArea(area, map, w1);

  // Initially, only the switch booth (199) emits a sprite (0x03A8 closed).
  // All other door types rely on closed tilemap art (START.EXE: 0xFFFF).
  std::vector<SpriteDrawCmd> queue;
  doors.EmitSprites(queue);
  REQUIRE(queue.size() == 1U);
  REQUIRE(queue[0].sprite_id == 0x03A8U);
  REQUIRE(queue[0].world_x == 288);

  PlayerState player;
  TestWorldContext test_ctx;
  test_ctx.inventory.keys_mask = assets::kAllKeysMask;
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);

  engine::InputState press_special;
  press_special.special = true;
  press_special.special_pressed = true;

  auto interact_at = [&](int x) {
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      x + 8,
      80,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    return doors.TryInteract(ctx, press_special, area);
  };

  REQUIRE(interact_at(32).kind == DoorInteractionKind::kExitDoor);
  REQUIRE(interact_at(96).kind == DoorInteractionKind::kTeleport);
  REQUIRE(interact_at(160).kind == DoorInteractionKind::kTeleport);
  REQUIRE(interact_at(224).kind == DoorInteractionKind::kTeleport);
  REQUIRE(interact_at(288).kind == DoorInteractionKind::kSwitchBooth);
  REQUIRE(interact_at(352).kind == DoorInteractionKind::kTeleport);

  // After activation: exit door still emits nothing; locked doors emit
  // 0x03A4..0x03A6; switch booth emits 0x03A3; unlocked door emits 0x03A7.
  queue.clear();
  doors.EmitSprites(queue);
  REQUIRE(queue.size() == 5U);
  REQUIRE(queue[0].sprite_id == 0x03A4U);
  REQUIRE(queue[1].sprite_id == 0x03A5U);
  REQUIRE(queue[2].sprite_id == 0x03A6U);
  REQUIRE(queue[3].sprite_id == 0x03A3U);
  REQUIRE(queue[4].sprite_id == 0x03A7U);

  // CloseAll resets all doors back to closed idle sprites.
  doors.CloseAll();
  queue.clear();
  doors.EmitSprites(queue);
  REQUIRE(queue.size() == 1U);
  REQUIRE(queue[0].sprite_id == 0x03A8U);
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
  const engine::InputState idle;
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

  // Death arc spawns floating sparkle (0x14/0x15) alongside unmirrored death
  // frames 0x11 -> 0x12 -> 0x13 (START.EXE 1010:4e8c, 1010:6053).
  std::vector<SpriteDrawCmd> death_queue;
  world.EmitSprites(death_queue);
  const auto has_sprite = [&](std::uint16_t sid) {
    return std::ranges::any_of(death_queue, [&](const SpriteDrawCmd& cmd) {
      return cmd.bank == SpriteBankId::kCharacter && cmd.sprite_id == sid;
    });
  };
  REQUIRE(has_sprite(0x0011U));
  REQUIRE((has_sprite(0x0014U) || has_sprite(0x0015U)));

  for (int i = 0; i < 25; ++i) {
    (void)world.Step(idle);
  }

  death_queue.clear();
  world.EmitSprites(death_queue);
  REQUIRE(has_sprite(0x0012U));
  REQUIRE((has_sprite(0x0014U) || has_sprite(0x0015U)));

  for (int i = 0; i < 65; ++i) {
    (void)world.Step(idle);
  }

  death_queue.clear();
  world.EmitSprites(death_queue);
  REQUIRE(has_sprite(0x0013U));

  // RespawnAtStart resets timer, clears TimedOut, restores player health, and
  // clears per-level inventory (flakes, keys, vitamins).
  world.GrantAllKeys();
  REQUIRE(world.Inventory().keys_mask == assets::kAllKeysMask);
  world.RespawnAtStart(kPlayerMinRespawnHealth);
  REQUIRE(world.TimerSeconds() == 1);
  REQUIRE_FALSE(world.TimedOut());
  REQUIRE(world.Player().IsActive());
  REQUIRE(world.Player().health == kPlayerMinRespawnHealth);
  REQUIRE(world.Inventory().keys_mask == 0U);
  REQUIRE(world.Inventory().collected_flakes == 0);

  world.RestoreFullHealth();
  REQUIRE(world.Player().health == kPlayerMaxHealth);

  // Settle onto floor, then activate exit door -> ExitingDoorMode completes.
  for (int i = 0; i < 20; ++i) {
    (void)world.Step(idle);
  }

  REQUIRE(world.Player().IsGrounded());
  engine::InputState enter_door;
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
  std::vector<SpriteDrawCmd> queue;
  world.EmitSprites(queue);
  REQUIRE_FALSE(queue.empty());

  // Sinusoidal water_wave oscillates across [-4..+3] over 256 ticks and moves
  // Smacks' buoyant surface height with the wave.
  assets::AreaData wet_area = area;
  wet_area.water_y = 120U;
  wet_area.spawns[0] = {.raw_x = 48, .raw_y = 100};
  LevelWorld wet_world(
    assets::WorldId::kWorld1,
    MakeBlankMap(40, 20),
    wet_area,
    assets::CharacterId::kSmacks,
    kPlayerMaxHealth
  );
  int min_wave = 0;
  int max_wave = 0;
  int min_smacks_y = 1000;
  int max_smacks_y = 0;
  for (int i = 0; i < 260; ++i) {
    (void)wet_world.Step(idle);
    min_wave = std::min(min_wave, wet_world.WaterWaveOffset());
    max_wave = std::max(max_wave, wet_world.WaterWaveOffset());
    if (wet_world.Player().IsInWater() && i >= 40) {
      const int sy = wet_world.Player().body.PixelY();
      min_smacks_y = std::min(min_smacks_y, sy);
      max_smacks_y = std::max(max_smacks_y, sy);
    }
  }

  REQUIRE(min_wave == -4);
  REQUIRE(max_wave == 3);
  REQUIRE(max_smacks_y - min_smacks_y >= 5);
}

TEST_CASE(
  "MovingPlatforms match START.EXE type specs, turnarounds, and riding"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 30);

  // Horizontal platform (tid 75 -> sprite 0x12C, width 48) spawning on a
  // 2-tile turnaround band at x = 6..7, y = 10, with right stop at x = 14..15.
  map.SetWord(6, 10, assets::kTilePlatformTurnaroundBit);
  map.SetWord(7, 10, assets::kTilePlatformTurnaroundBit);
  map.SetWord(14, 10, assets::kTilePlatformTurnaroundBit);
  map.SetWord(15, 10, assets::kTilePlatformTurnaroundBit);

  // Vertical elevator (tid 72 -> sprite 0x12D, width 32) spawning on bottom
  // turnaround band at x = 20, y = 20..21 with top stop at y = 12..13.
  map.SetWord(20, 12, assets::kTilePlatformTurnaroundBit);
  map.SetWord(20, 13, assets::kTilePlatformTurnaroundBit);
  map.SetWord(20, 20, assets::kTilePlatformTurnaroundBit);
  map.SetWord(20, 21, assets::kTilePlatformTurnaroundBit);

  // Auto-start spiked vertical platform (tid 80 -> sprite 0x12E+3 = 0x131,
  // width 48) with bit 9 at (tx, ty) and (tx+2, ty).
  map.SetWord(26, 15, assets::kTileMetaBit);
  map.SetWord(28, 15, assets::kTileMetaBit);
  map.SetWord(26, 10, assets::kTilePlatformTurnaroundBit);
  map.SetWord(26, 11, assets::kTilePlatformTurnaroundBit);
  map.SetWord(26, 19, assets::kTilePlatformTurnaroundBit);
  map.SetWord(26, 20, assets::kTilePlatformTurnaroundBit);

  assets::AreaData area;
  area.entities.push_back({.type_id = 75, .x = 7 * 16, .y = 10 * 16});
  area.entities.push_back({.type_id = 72, .x = 20 * 16, .y = 20 * 16});
  area.entities.push_back({.type_id = 80, .x = 26 * 16, .y = 15 * 16});

  MovingPlatforms platforms;
  platforms.PopulateFromArea(area, map, w1);
  REQUIRE(platforms.Platforms().size() == 3U);

  // Verify exact START.EXE sprite IDs, widths, and wait flags.
  REQUIRE(platforms.Platforms()[0].sprite_id == 0x012CU);
  REQUIRE(platforms.Platforms()[0].width == 48);
  REQUIRE(platforms.Platforms()[0].waiting);

  REQUIRE(platforms.Platforms()[1].sprite_id == 0x012DU);
  REQUIRE(platforms.Platforms()[1].width == 32);
  REQUIRE(platforms.Platforms()[1].waiting);

  REQUIRE(platforms.Platforms()[2].sprite_id == 0x0131U);
  REQUIRE(platforms.Platforms()[2].width == 48);
  REQUIRE(platforms.Platforms()[2].spiked);
  REQUIRE_FALSE(platforms.Platforms()[2].waiting);

  // Waiting platforms remain stationary while player is elsewhere; auto-start
  // platform moves immediately.
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 16, 16, kPlayerMaxHealth);
  TestWorldContext test_ctx;
  test_ctx.camera = {.x = 128, .y = 128};
  WorldStepContext ctx = test_ctx.Bind(map, w1, player);
  for (int t = 0; t < 10; ++t) {
    platforms.StepAndCarry(ctx);
  }

  REQUIRE(PxFromFixed(platforms.Platforms()[0].x_fp) == 7 * 16);
  REQUIRE(PxFromFixed(platforms.Platforms()[1].y_fp) == 20 * 16);
  REQUIRE(PxFromFixed(platforms.Platforms()[2].y_fp) < 15 * 16);

  // Land player on horizontal waiting platform -> wakes it and carries player
  // right to the right stop, pauses 70 ticks, then reverses back left.
  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    7 * 16 + 20,
    10 * 16 + 4,
    kPlayerMaxHealth
  );
  player.body.vy_fp = FixedFromPx(1);
  platforms.ResolveRiding(ctx);
  REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{0U});
  REQUIRE_FALSE(platforms.Platforms()[0].waiting);

  int max_x = PxFromFixed(platforms.Platforms()[0].x_fp);
  int min_x = max_x;
  bool reached_right_pause = false;
  for (int t = 0; t < 260; ++t) {
    platforms.StepAndCarry(ctx);
    platforms.ResolveRiding(ctx);
    const int px = PxFromFixed(platforms.Platforms()[0].x_fp);
    max_x = std::max(max_x, px);
    min_x = std::min(min_x, px);
    if (platforms.Platforms()[0].pause_timer == 70 && px > 10 * 16) {
      reached_right_pause = true;
    }
  }

  REQUIRE(reached_right_pause);
  REQUIRE(max_x == 12 * 16);
  REQUIRE(min_x == 7 * 16);
  REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{0U});

  // Dismounting platform 0 arms per-platform cooldown on 0 only, allowing
  // immediate landing on elevator 1.
  LaunchPlayerSpring(player, kPlayerJumpVy, false);
  platforms.ResolveRiding(ctx);
  REQUIRE(platforms.Platforms()[0].regrab_cooldown == 20);
  REQUIRE(platforms.Platforms()[1].regrab_cooldown == 0);

  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    20 * 16 + 16,
    20 * 16 + 2,
    kPlayerMaxHealth
  );
  player.body.vy_fp = FixedFromPx(1);
  platforms.ResolveRiding(ctx);
  REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{1U});

  int min_y = PxFromFixed(platforms.Platforms()[1].y_fp);
  for (int t = 0; t < 160; ++t) {
    platforms.StepAndCarry(ctx);
    platforms.ResolveRiding(ctx);
    min_y = std::min(min_y, PxFromFixed(platforms.Platforms()[1].y_fp));
  }

  // Elevator stops flush at top stop row 13 (y = 208).
  REQUIRE(min_y == 13 * 16);

  // Spiked platform deals 1 HP damage and bounces player upward.
  const int spiked_x = PxFromFixed(platforms.Platforms()[2].x_fp);
  const int spiked_y = PxFromFixed(platforms.Platforms()[2].y_fp);
  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    spiked_x + 20,
    spiked_y + 2,
    kPlayerMaxHealth
  );
  player.body.vy_fp = FixedFromPx(1);
  test_ctx.feedback = {};
  platforms.ResolveRiding(ctx);
  REQUIRE(test_ctx.feedback.Has(WorldEvent::kPlayerHurt));
  REQUIRE(player.health == kPlayerMaxHealth - 1);
  REQUIRE(player.body.vy_fp == kPlayerJumpVy);
  REQUIRE_FALSE(player.RidingPlatformId().has_value());

  // Platform submerged below water_y + 16 cannot be ridden.
  ResetPlayerAt(
    player,
    assets::CharacterId::kTony,
    20 * 16 + 16,
    PxFromFixed(platforms.Platforms()[1].y_fp) + 2,
    kPlayerMaxHealth
  );
  player.body.vy_fp = FixedFromPx(1);
  const int shallow_water = PxFromFixed(platforms.Platforms()[1].y_fp) - 32;
  WorldStepContext water_ctx = test_ctx.Bind(map, w1, player, shallow_water);
  platforms.ResolveRiding(water_ctx);
  REQUIRE_FALSE(player.RidingPlatformId().has_value());

  // Moving camera far away resets non-ridden active platforms to spawn.
  test_ctx.camera = {.x = 2000, .y = 2000};
  platforms.StepAndCarry(ctx);
  REQUIRE(platforms.Platforms()[0].waiting);
  REQUIRE(PxFromFixed(platforms.Platforms()[0].x_fp) == 7 * 16);
  REQUIRE(platforms.Platforms()[1].waiting);
  REQUIRE(PxFromFixed(platforms.Platforms()[1].y_fp) == 20 * 16);
}

TEST_CASE(
  "MovingPlatforms respect wall/ceiling carry, flush floor step-off, and map "
  "bounds"
) {
  const TileCollision w1(assets::WorldId::kWorld1);

  // 1) Horizontal carry respects 0x4000 walls; flush floor step-off stays
  // grounded without a 1-frame AirborneMode flicker.
  {
    assets::TileMap map = MakeBlankMap(20, 15);
    map.SetWord(6, 10, assets::kTilePlatformTurnaroundBit);
    map.SetWord(7, 10, assets::kTilePlatformTurnaroundBit);
    map.SetWord(12, 10, assets::kTilePlatformTurnaroundBit);
    map.SetWord(13, 10, assets::kTilePlatformTurnaroundBit);
    map.SetWord(10, 8, assets::kTileWallBit);
    map.SetWord(10, 9, assets::kTileWallBit);
    map.SetWord(6, 10, 0x14U | assets::kTilePlatformTurnaroundBit);

    assets::AreaData area;
    area.entities.push_back({.type_id = 75, .x = 7 * 16, .y = 10 * 16});

    MovingPlatforms platforms;
    platforms.PopulateFromArea(area, map, w1);

    PlayerState player;
    TestWorldContext test_ctx;
    WorldStepContext ctx = test_ctx.Bind(map, w1, player);

    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      7 * 16 + 10,
      10 * 16,
      kPlayerMaxHealth
    );
    player.body.vy_fp = 0;
    platforms.ResolveRiding(ctx);
    REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{0U});

    player.body.x_fp = FixedFromPx(7 * 16 - 4);  // now over solid tile (6, 10)
    platforms.ResolveRiding(ctx);
    REQUIRE(player.IsGrounded());
    REQUIRE_FALSE(player.RidingPlatformId().has_value());
    REQUIRE(player.body.PixelY() == 10 * 16);

    // Re-board near the wall at x = 10*16 (160) and step right: carry must not
    // push player's right edge (px + 10) past the wall at x = 160.
    platforms.ResetAll();
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10 * 16 - kPlayerHalfWidth - 1,
      10 * 16,
      kPlayerMaxHealth
    );
    player.body.vy_fp = 0;
    platforms.ResolveRiding(ctx);
    REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{0U});

    for (int t = 0; t < 10; ++t) {
      platforms.StepAndCarry(ctx);
    }

    REQUIRE(player.body.PixelX() + kPlayerHalfWidth < 10 * 16);
  }

  // 2) Upward vertical carry respects 0x1000 ceilings and dismounts rather than
  // clipping the player's head through solid ceilings.
  {
    assets::TileMap map = MakeBlankMap(20, 15);
    map.SetWord(6, 10, assets::kTilePlatformTurnaroundBit);
    map.SetWord(6, 11, assets::kTilePlatformTurnaroundBit);
    map.SetWord(6, 4, assets::kTilePlatformTurnaroundBit);
    map.SetWord(6, 5, assets::kTilePlatformTurnaroundBit);
    map.SetWord(6, 7, assets::kTileCeilingBit);
    map.SetWord(7, 7, assets::kTileCeilingBit);

    assets::AreaData area;
    area.entities.push_back({.type_id = 72, .x = 6 * 16, .y = 10 * 16});

    MovingPlatforms platforms;
    platforms.PopulateFromArea(area, map, w1);

    PlayerState player;
    TestWorldContext test_ctx;
    WorldStepContext ctx = test_ctx.Bind(map, w1, player);
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      6 * 16 + 16,
      10 * 16,
      kPlayerMaxHealth
    );
    player.body.vy_fp = 0;
    platforms.ResolveRiding(ctx);
    REQUIRE(player.RidingPlatformId() == std::optional<std::size_t>{0U});

    platforms.StepAndCarry(ctx);
    REQUIRE_FALSE(player.RidingPlatformId().has_value());
    REQUIRE(player.body.PixelY() == 10 * 16);
  }

  // 3) Linear platform on a map with no turnaround markers resets at map edge
  // instead of running away out of bounds.
  {
    assets::TileMap map = MakeBlankMap(10, 10);
    map.SetWord(4, 5, assets::kTileMetaBit);  // auto-start
    assets::AreaData area;
    area.entities.push_back({.type_id = 75, .x = 4 * 16, .y = 5 * 16});

    MovingPlatforms platforms;
    platforms.PopulateFromArea(area, map, w1);

    PlayerState player;
    ResetPlayerAt(player, assets::CharacterId::kTony, 16, 16, kPlayerMaxHealth);
    TestWorldContext test_ctx;
    WorldStepContext ctx = test_ctx.Bind(map, w1, player);
    for (int t = 0; t < 120; ++t) {
      platforms.StepAndCarry(ctx);
      const int px = PxFromFixed(platforms.Platforms()[0].x_fp);
      REQUIRE(px >= 0);
      REQUIRE(px < 10 * 16);
    }
  }
}

TEST_CASE(
  "All 104 linear platforms across all 22 levels oscillate cleanly",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  constexpr std::array<std::string_view, 22> kLevelStems = {
    "W1L0",
    "W1L1",
    "W1L2",
    "W1L3",
    "W1L4",
    "W1L5",
    "W1L6",
    "W1L7",
    "W2L1",
    "W2L2",
    "W2L3",
    "W2L4",
    "W2L5",
    "W2L6",
    "W2L7",
    "W3L1",
    "W3L2",
    "W3L3",
    "W3L4",
    "W3L5",
    "W3L6",
    "W3L7",
  };

  int total_linear = 0;
  for (const std::string_view stem : kLevelStems) {
    const std::optional<assets::WorldId> world_opt =
      assets::TryWorldFromStem(stem);
    REQUIRE(world_opt.has_value());
    const TileCollision collision(*world_opt);
    const assets::TileMap map =
      assets::DecodeMap(archive.Require(std::string(stem) + ".MAP"));
    const assets::AreaData area = assets::DecodeArea(
      archive.Require(std::string(stem) + ".ARE"),
      map.width,
      map.height
    );

    MovingPlatforms platforms;
    platforms.PopulateFromArea(area, map, collision);

    for (std::size_t i = 0; i < platforms.Platforms().size(); ++i) {
      const MovingPlatform& initial = platforms.Platforms()[i];
      if (
        initial.path != PlatformPath::kHorizontal &&
        initial.path != PlatformPath::kVertical
      ) {
        continue;
      }

      ++total_linear;
      platforms.ResetAll();

      PlayerState player;
      TestWorldContext test_ctx;
      test_ctx.camera = {
        .x = PxFromFixed(initial.x_fp) - 160,
        .y = PxFromFixed(initial.y_fp) - 88,
      };
      WorldStepContext ctx = test_ctx.Bind(map, collision, player);

      // Wake this platform by landing the player on it, then detach so it
      // oscillates freely while the camera follows it.
      ResetPlayerAt(
        player,
        assets::CharacterId::kTony,
        PxFromFixed(initial.x_fp) + 8,
        PxFromFixed(initial.y_fp) + 2,
        kPlayerMaxHealth
      );
      player.body.vy_fp = FixedFromPx(1);
      platforms.ResolveRiding(ctx);
      ResetPlayerAt(player, assets::CharacterId::kTony, 0, 0, kPlayerMaxHealth);

      std::set<int> stops;
      for (int t = 0; t < 1200; ++t) {
        const MovingPlatform& cur = platforms.Platforms()[i];
        test_ctx.camera = {
          .x = PxFromFixed(cur.x_fp) - 160,
          .y = PxFromFixed(cur.y_fp) - 88,
        };
        platforms.StepAndCarry(ctx);
        const int px = PxFromFixed(cur.x_fp);
        const int py = PxFromFixed(cur.y_fp);
        REQUIRE(px >= 0);
        REQUIRE(px < static_cast<int>(map.width) * assets::kTilePx);
        REQUIRE(py >= 0);
        REQUIRE(py < static_cast<int>(map.height) * assets::kTilePx);
        if (cur.pause_timer == 70) {
          stops.insert(cur.path == PlatformPath::kHorizontal ? px : py);
        }
      }

      REQUIRE(stops.size() >= 2U);
    }
  }

  REQUIRE(total_linear == 104);
}

TEST_CASE(
  "Chocos '?' hint block is pass-through, fires once per jump, and re-arms on "
  "landing"
) {
  assets::TileMap map = MakeBlankMap(20, 15);
  // Flat solid floor on row 10 (y = 160).
  for (std::uint16_t tx = 0; tx < map.width; ++tx) {
    map.SetWord(tx, 10, 0x14U);
  }

  // Place '?' hint block (0x69) at (tx=5, ty=6, y=96..111) with 5-bit MSB-first
  // trigger ID = 0b01011 = 11 across tiles (5..9, 6).
  map.SetWord(5, 6, kHintBlockTileId);
  map.SetWord(6, 6, assets::kTileMetaBit);
  map.SetWord(8, 6, assets::kTileMetaBit);
  map.SetWord(9, 6, assets::kTileMetaBit);

  assets::AreaData area;
  area.spawns[0] = {.raw_x = 5 * 16 - 32 + 8, .raw_y = 10 * 16 - 48};

  LevelWorld world(
    assets::WorldId::kWorld1,
    std::move(map),
    std::move(area),
    assets::CharacterId::kTony,
    kPlayerMaxHealth
  );

  // Settle on floor first.
  for (int i = 0; i < 5; ++i) {
    (void)world.Step({});
  }

  REQUIRE(world.Player().IsGrounded());

  // Jump straight up through the '?' tile: must fire trigger_id == 11 exactly
  // once during the jump and NOT bonk the player's upward velocity.
  engine::InputState jump{};
  jump.confirm = true;
  jump.confirm_pressed = true;
  int fire_count = 0;
  std::optional<std::uint8_t> observed_id;
  int min_y = world.Player().body.PixelY();
  for (int i = 0; i < 40; ++i) {
    const WorldStepResult res =
      world.Step(i == 0 ? jump : engine::InputState{.confirm = true});
    min_y = std::min(min_y, world.Player().body.PixelY());
    if (res.hint_trigger_id.has_value()) {
      ++fire_count;
      observed_id = res.hint_trigger_id;
      // Player must still be rising (pass-through, not ceiling-stopped).
      REQUIRE(world.Player().body.vy_fp < 0);
    }
  }

  REQUIRE(fire_count == 1);
  REQUIRE(observed_id == std::optional<std::uint8_t>{11U});
  // Peak must rise well above the '?' tile bottom (y=112 -> feet < 152).
  REQUIRE(min_y < 140);

  // Let player land so hint_armed re-arms.
  for (int i = 0; i < 60 && !world.Player().IsGrounded(); ++i) {
    (void)world.Step({});
  }

  REQUIRE(world.Player().IsGrounded());

  // Jumping a second time re-triggers the same '?' tile.
  int second_fires = 0;
  for (int i = 0; i < 30; ++i) {
    const WorldStepResult res =
      world.Step(i == 0 ? jump : engine::InputState{.confirm = true});
    if (res.hint_trigger_id.has_value()) {
      ++second_fires;
      REQUIRE(*res.hint_trigger_id == 11U);
    }
  }

  REQUIRE(second_fires == 1);
}

}  // namespace
}  // namespace kellogg::world
