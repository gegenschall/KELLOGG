#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/actor_pool.h"
#include "world/actors/bubbles.h"
#include "world/camera.h"
#include "world/kinematic_body.h"
#include "world/moving_platforms.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"
#include "world/world_input.h"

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
  SetTile(map, 2, 5, 0x14U);
  SetTile(map, 3, 5, 0x08U);
  SetTile(map, 4, 5, 0x09U);
  SetTile(map, 5, 5, 0x0AU);
  SetTile(map, 6, 5, 0x0BU);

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

  SetTile(map, 1, 2, assets::kTileMetaBit);
  SetTile(map, 2, 2, 0U);
  SetTile(map, 3, 2, assets::kTileMetaBit);
  SetTile(map, 4, 2, assets::kTileMetaBit);
  SetTile(map, 5, 2, 0U);
  REQUIRE(w1.ReadMeta5(map, 1, 2) == 22U);
}

TEST_CASE(
  "PlayerController FSM handles walk, sprint, variable jump, coyote, buffer"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  for (int x = 0; x < 30; ++x) {
    SetTile(map, x, 10, 0x14U);  // solid floor at y = 160
  }

  for (int y = 6; y < 10; ++y) {
    SetTile(map, 15, y, assets::kTileWallBit);
  }

  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 64, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};

  WorldInput walk_right;
  walk_right.right = true;
  WorldFeedback fb{};
  for (int i = 0; i < 20; ++i) {
    (void)
      StepPlayerController(player, walk_right, map, w1, std::nullopt, 0, fb);
  }

  REQUIRE(player.IsGrounded());
  REQUIRE(player.body.vx_fp == kPlayerNormalMaxVx);
  REQUIRE_FALSE(player.IsSprinting());

  WorldInput sprint_right = walk_right;
  sprint_right.special = true;
  for (int i = 0; i < 20; ++i) {
    (void)
      StepPlayerController(player, sprint_right, map, w1, std::nullopt, 0, fb);
  }

  REQUIRE(player.body.vx_fp == kTonySprintMaxVx);
  REQUIRE(player.IsSprinting());

  for (int i = 0; i < 60; ++i) {
    (void)
      StepPlayerController(player, sprint_right, map, w1, std::nullopt, 0, fb);
  }

  REQUIRE(player.PixelX() <= 230);
  REQUIRE(player.body.vx_fp == 0);

  // Jump liftoff, variable jump release clamp, and no mid-air double jump.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};

  WorldInput jump_press;
  jump_press.confirm = true;
  jump_press.confirm_pressed = true;
  fb = {};
  (void)StepPlayerController(player, jump_press, map, w1, std::nullopt, 0, fb);
  REQUIRE(fb.jumped);
  REQUIRE_FALSE(player.IsGrounded());
  REQUIRE(std::holds_alternative<AirborneMode>(player.mode));
  REQUIRE(player.body.vy_fp < kPlayerJumpReleaseClampVy);

  const WorldInput idle;
  (void)StepPlayerController(player, idle, map, w1, std::nullopt, 0, fb);
  REQUIRE(player.body.vy_fp >= kPlayerJumpReleaseClampVy);

  while (player.body.vy_fp <= 0) {
    (void)StepPlayerController(player, idle, map, w1, std::nullopt, 0, fb);
  }

  const auto* air = std::get_if<AirborneMode>(&player.mode);
  REQUIRE(air != nullptr);
  REQUIRE(air->air_frames >= 1);
  fb = {};
  (void)StepPlayerController(player, jump_press, map, w1, std::nullopt, 0, fb);
  REQUIRE_FALSE(fb.jumped);

  // Ground jump buffer triggers jump on landing.
  ResetPlayerAt(player, assets::CharacterId::kTony, 80, 152, kPlayerMaxHealth);
  player.body.vy_fp = FixedFromPx(2);
  WorldInput hold_jump;
  hold_jump.confirm = true;
  bool buffered_jumped = false;
  for (int i = 0; i < 10; ++i) {
    fb = {};
    (void)StepPlayerController(player, hold_jump, map, w1, std::nullopt, 0, fb);
    if (fb.jumped) {
      buffered_jumped = true;
      break;
    }
  }

  REQUIRE(buffered_jumped);

  // Coyote time: walk off ledge at tx = 30 (x = 480) and jump within 9 frames.
  ResetPlayerAt(player, assets::CharacterId::kTony, 486, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  for (int i = 0; i < 4; ++i) {
    (void)StepPlayerController(player, idle, map, w1, std::nullopt, 0, fb);
  }

  REQUIRE_FALSE(player.IsGrounded());
  fb = {};
  (void)StepPlayerController(player, jump_press, map, w1, std::nullopt, 0, fb);
  REQUIRE(fb.jumped);
}

TEST_CASE("PlayerController FSM handles Smacks, Toucan Sam, and Coco modes") {
  const TileCollision w2(assets::WorldId::kWorld2);
  assets::TileMap map = MakeBlankMap(30, 20);
  for (int x = 0; x < 30; ++x) {
    SetTile(map, x, 16, 0x14U);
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
  WorldFeedback fb{};
  (void)StepPlayerController(smacks, idle, map, w2, 120, 0, fb);
  REQUIRE(smacks.IsInWater());
  REQUIRE(fb.flapped_or_splashed);

  WorldInput dive_and_bubble;
  dive_and_bubble.down = true;
  dive_and_bubble.special = true;
  dive_and_bubble.special_pressed = true;
  const PlayerStepEvents bubble_ev =
    StepPlayerController(smacks, dive_and_bubble, map, w2, 120, 0, fb);
  REQUIRE(bubble_ev.spawn_bubble);
  REQUIRE(smacks.body.vy_fp > 0);

  // Toucan Sam enters GlidingMode after >= 20 fall frames.
  PlayerState toucan;
  ResetPlayerAt(toucan, assets::CharacterId::kToucan, 80, 40, kPlayerMaxHealth);
  REQUIRE(toucan.StandingHeight() == 32);
  for (int i = 0; i < 22; ++i) {
    (void)StepPlayerController(toucan, idle, map, w2, 220, 0, fb);
  }

  WorldInput flap;
  flap.confirm = true;
  flap.confirm_pressed = true;
  fb = {};
  (void)StepPlayerController(toucan, flap, map, w2, 220, 0, fb);
  REQUIRE(fb.flapped_or_splashed);
  REQUIRE(toucan.IsGliding());
  REQUIRE(toucan.body.vy_fp < 0);

  // Coco grabs climbable branch into HangingMode and climbs into GroundedMode.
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
  coco.body.vy_fp = -kFpOne;
  WorldInput hold_up;
  hold_up.up = true;
  (void)StepPlayerController(coco, hold_up, map, w2, std::nullopt, 0, fb);
  REQUIRE(coco.IsHanging());

  WorldInput climb_up;
  climb_up.confirm = true;
  climb_up.confirm_pressed = true;
  (void)StepPlayerController(coco, climb_up, map, w2, std::nullopt, 0, fb);
  REQUIRE(coco.IsClimbing());
  for (int i = 0; i < 40; ++i) {
    (void)StepPlayerController(coco, idle, map, w2, std::nullopt, 0, fb);
  }

  REQUIRE_FALSE(coco.IsClimbing());
  REQUIRE_FALSE(coco.IsHanging());
  REQUIRE(coco.IsGrounded());
}

TEST_CASE(
  "TileEffects, MovingPlatforms, ActorPool, Camera, and RenderQueue cooperate"
) {
  const TileCollision w1(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  assets::AreaData area;
  area.spawns[3] = {.raw_x = 128, .raw_y = 64};

  // Flake (151), circular platform (73), key 1 (166), locked door 1 (196),
  // spring flower (41), cereal box (102).
  area.entities.push_back({.type_id = 151, .x = 32, .y = 64});
  area.entities.push_back({.type_id = 73, .x = 160, .y = 120});
  area.entities.push_back({.type_id = 166, .x = 32, .y = 64});
  area.entities.push_back({.type_id = 196, .x = 96, .y = 64});
  area.entities.push_back({.type_id = 41, .x = 200, .y = 120});
  area.entities.push_back({.type_id = 102, .x = 260, .y = 120});

  SetTile(map, 9, 4, assets::kTileMetaBit);
  SetTile(map, 10, 4, assets::kTileMetaBit);
  SetTile(map, 12, 8, 16U);

  TileEffects tile_effects;
  MovingPlatforms platforms;
  ActorPool actors;
  tile_effects.PopulateFromArea(area, map);
  platforms.PopulateFromArea(area, map, w1);
  actors.PopulateFromArea(area, map, w1);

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
  const assets::GameplayAssets empty_assets{};
  const assets::SpriteSheet empty_cereal{};
  WorldFeedback fb{};

  tile_effects.Step(map, player, fb);
  actors.StepAll(
    map,
    w1,
    std::nullopt,
    player,
    platforms,
    tile_effects,
    empty_assets,
    empty_cereal,
    fb
  );
  REQUIRE(fb.flake_collected);
  REQUIRE(tile_effects.CollectedFlakes() == 1);
  REQUIRE((map.At(2, 4) & assets::kTileIndexMask) == 424U);
  REQUIRE((actors.KeysMask() & 0x01U) != 0U);

  // Key 1 unlocks Door 1 and returns teleport to spawn 3.
  ResetPlayerAt(player, assets::CharacterId::kTony, 104, 80, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  WorldInput press_alt;
  press_alt.special = true;
  press_alt.special_pressed = true;
  const DoorInteraction door_res =
    actors.TryInteractWithDoors(press_alt, player, area, fb);
  REQUIRE(door_res.kind == DoorInteractionKind::kTeleport);
  REQUIRE(door_res.target_x == area.spawns[3].WorldX());
  REQUIRE(door_res.target_y == area.spawns[3].WorldY());
  REQUIRE((actors.KeysMask() & 0x01U) == 0U);

  // Crumbling block animates to final slot.
  tile_effects.TriggerBlockAnimation(map, 12, 8, false, fb);
  REQUIRE(fb.crumble_block);
  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01ACU);
  for (int i = 0; i < 60; ++i) {
    tile_effects.Step(map, player, fb);
  }

  REQUIRE((map.At(12, 8) & assets::kTileIndexMask) == 0x01B1U);

  // Spring flower launches player with uninterruptible AirborneMode.
  ResetPlayerAt(player, assets::CharacterId::kTony, 210, 130, kPlayerMaxHealth);
  player.body.vy_fp = FixedFromPx(1);
  fb = {};
  actors.StepAll(
    map,
    w1,
    std::nullopt,
    player,
    platforms,
    tile_effects,
    empty_assets,
    empty_cereal,
    fb
  );
  REQUIRE(fb.spring_bounced);
  REQUIRE(player.body.vy_fp == kPlayerSpringVy);
  const auto* spring_air = std::get_if<AirborneMode>(&player.mode);
  REQUIRE(spring_air != nullptr);
  REQUIRE(spring_air->uninterruptible_spring);

  // Stomping cereal box spawns 5 bouncing flakes into ActorPool.
  const std::size_t before_box = actors.Actors().size();
  ResetPlayerAt(player, assets::CharacterId::kTony, 270, 130, kPlayerMaxHealth);
  player.body.vy_fp = FixedFromPx(2);
  fb = {};
  actors.StepAll(
    map,
    w1,
    std::nullopt,
    player,
    platforms,
    tile_effects,
    empty_assets,
    empty_cereal,
    fb
  );
  REQUIRE(fb.box_broken);
  REQUIRE(actors.Actors().size() == before_box + 5U);

  // Smacks bubbles enforce max 2 active and clear cleanly.
  fb = {};
  actors.SpawnBubble(player, fb);
  actors.SpawnBubble(player, fb);
  actors.SpawnBubble(player, fb);
  REQUIRE(actors.ActiveBubbleCount() == kMaxActiveBubbles);
  actors.ClearBubbles();
  REQUIRE(actors.ActiveBubbleCount() == 0U);

  // Camera snaps and clamps cleanly inside map bounds.
  CameraState cam;
  SnapCameraToPoint(cam, 200, 100, map);
  REQUIRE(cam.x == 40);
  REQUIRE(cam.y == 12);

  // RenderQueue preserves pushed layer metadata.
  assets::SpriteFrame dummy_frame{};
  RenderQueue queue;
  queue.Push(RenderLayer::kDoors, &dummy_frame, 10, 20);
  queue.Push(RenderLayer::kPlayer, &dummy_frame, 30, 40, true);
  REQUIRE(queue.Commands().size() == 2U);
  REQUIRE(queue.Commands()[0].layer == RenderLayer::kDoors);
  REQUIRE(queue.Commands()[1].layer == RenderLayer::kPlayer);
  REQUIRE(queue.Commands()[1].white_flash);
}

}  // namespace
}  // namespace kellogg::world
