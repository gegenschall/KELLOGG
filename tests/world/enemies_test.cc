#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "engine/framebuffer.h"
#include "world/camera.h"
#include "world/combat.h"
#include "world/enemies/enemy_system.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/hostile_projectiles.h"
#include "world/kinematic_body.h"
#include "world/level_world.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/spawn_window.h"
#include "world/tile_collision.h"
#include "world/water_bubbles.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr std::uint16_t kFloorTile = 0x0014U;  // World 1 top-8px solid floor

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

void LayFlatFloor(assets::TileMap& map, int ty, int x_start, int x_end) {
  for (int tx = x_start; tx <= x_end; ++tx) {
    map.SetWord(tx, ty, kFloorTile);
  }
}

assets::AreaData MakeAreaWithEnemy(
  std::uint8_t type_id,
  int foot_x,
  int foot_y,
  std::uint16_t water_y = 0
) {
  assets::AreaData area{};
  area.water_y = water_y;
  area.entities.push_back(
    {
      .type_id = type_id,
      .x = static_cast<std::uint16_t>(foot_x - kEnemyAreaOffsetX),
      .y = static_cast<std::uint16_t>(foot_y - kEnemyAreaOffsetY),
    }
  );
  return area;
}

TEST_CASE("Combat primitives resolve milk kill, stomp priority, and contact") {
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 100, 140, kPlayerMaxHealth);
  player.mode = AirborneMode{};
  player.body.vy_fp = kFpOne;  // falling

  WorldFeedback fb{};
  const EnemyCombatProfile normal{
    .body_box = EnemyBodyBox(100, 160),
    .stomp_box = EnemyStompBox(100, 160),
    .source_x = 100,
    .contact_damage_hp = kEnemyContactDamageHp,
    .stompable = true,
    .vulnerable_to_milk = true,
  };

  // Falling player in stomp zone bounces upward and emits kEnemyDefeated.
  player.body.y_fp = FixedFromPx(136);
  REQUIRE(ResolvePlayerVsEnemy(player, normal, fb) == CombatOutcome::kStomped);
  REQUIRE(player.body.vy_fp == kPlayerJumpVy);
  REQUIRE(fb.Has(WorldEvent::kEnemyDefeated));
  REQUIRE(fb.score_delta == 0U);  // caller awards points on kill

  // Unstompable enemy damages even a falling player.
  fb = {};
  player.body.y_fp = FixedFromPx(150);
  player.body.vy_fp = kFpOne;
  EnemyCombatProfile unstompable = normal;
  unstompable.stompable = false;
  REQUIRE(
    ResolvePlayerVsEnemy(player, unstompable, fb) ==
    CombatOutcome::kDamagedPlayer
  );
  REQUIRE(player.health == kPlayerMaxHealth - kEnemyContactDamageHp);
  REQUIRE(fb.Has(WorldEvent::kPlayerHurt));

  // Milk invincibility instantly kills even unstompable enemies for +50 pts.
  fb = {};
  GrantMilkInvincibility(player);
  player.body.y_fp = FixedFromPx(150);
  REQUIRE(
    ResolvePlayerVsEnemy(player, unstompable, fb) ==
    CombatOutcome::kKilledByMilk
  );
  REQUIRE(fb.score_delta == kEnemyDefeatScorePoints);
  REQUIRE(fb.Has(WorldEvent::kEnemyDefeated));
}

TEST_CASE("SpawnWindow enforces camera hysteresis, respawn, and defeat state") {
  const CameraState cam{.x = 200, .y = 100};
  const Box spawn_rect = CameraSpawnRect(cam);
  const Box cull_rect = CameraCullRect(cam);

  REQUIRE(cull_rect.left == cam.x - kCameraCullMarginPx);
  REQUIRE(
    cull_rect.right == cam.x + engine::kLogicalWidth + kCameraCullMarginPx
  );
  REQUIRE(cull_rect.top == cam.y - kCameraCullMarginPx);
  REQUIRE(
    cull_rect.bottom == cam.y + engine::kPlayfieldHeight + kCameraCullMarginPx
  );
  REQUIRE(spawn_rect.left > cull_rect.left);
  REQUIRE(spawn_rect.right < cull_rect.right);

  SpawnWindow window;
  window.AddSlot(260, 180, kEntityWalkingAntR);
  window.AddSlot(900, 180, kEntityFlyingAntL);

  int spawned_count = 0;
  window.ActivateInRect(spawn_rect, [&](std::size_t, const SpawnSlot&) {
    ++spawned_count;
  });
  REQUIRE(spawned_count == 1);
  REQUIRE(window.CountInState(SpawnSlotState::kActive) == 1);
  REQUIRE(window.CountInState(SpawnSlotState::kDormant) == 1);

  // Repeated activation does not double-spawn.
  window.ActivateInRect(spawn_rect, [&](std::size_t, const SpawnSlot&) {
    ++spawned_count;
  });
  REQUIRE(spawned_count == 1);

  // Off-screen cull reverts active slot to dormant so it can respawn.
  window.MarkDespawnedOffscreen(0);
  REQUIRE(window.CountInState(SpawnSlotState::kDormant) == 2);

  window.ActivateInRect(spawn_rect, [&](std::size_t, const SpawnSlot&) {
    ++spawned_count;
  });
  REQUIRE(spawned_count == 2);

  // Defeated slot stays dead across re-entry and ResetActiveToDormant().
  window.MarkDefeated(0);
  window.ResetActiveToDormant();
  window.ActivateInRect(spawn_rect, [&](std::size_t, const SpawnSlot&) {
    ++spawned_count;
  });
  REQUIRE(spawned_count == 2);
  REQUIRE(window.CountInState(SpawnSlotState::kDefeated) == 1);

  // Full level respawn clears defeated slots too.
  window.ResetAllToDormant();
  REQUIRE(window.CountInState(SpawnSlotState::kDormant) == 2);
}

TEST_CASE(
  "HostileProjectilePool and WaterBubblePool handle shots, arcs, and bubbles"
) {
  const TileCollision collision(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  LayFlatFloor(map, 10, 0, 39);  // floor at y = 160
  map.SetWord(18, 9, assets::kTileWallBit);

  CameraState cam{.x = 0, .y = 0};
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 40, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  LevelInventory inv{};
  WorldFeedback fb{};
  HostileProjectilePool hostile;
  WaterBubblePool bubbles;

  // Horizontal shot moves at +2 px/f and despawns on wall contact.
  hostile.SpawnHorizontalShot(240, 150, 1);
  REQUIRE(hostile.Items().size() == 1);

  WorldStepContext ctx{
    .env =
      {
        .map = map,
        .collision = collision,
        .camera = cam,
        .water_world_y = std::nullopt,
      },
    .player = player,
    .inventory = inv,
    .feedback = fb,
  };
  for (int i = 0; i < 30; ++i) {
    hostile.Step(ctx);
  }

  REQUIRE(hostile.Items().size() == 0);

  // Horizontal shot is stompable by a falling player.
  hostile.SpawnHorizontalShot(120, 140, -1);
  player.body.x_fp = FixedFromPx(118);
  player.body.y_fp = FixedFromPx(138);
  player.body.vy_fp = kFpOne;
  player.mode = AirborneMode{};
  fb = {};
  hostile.Step(ctx);
  REQUIRE(hostile.Items().size() == 0);
  REQUIRE(player.body.vy_fp == kPlayerJumpVy);
  REQUIRE(fb.Has(WorldEvent::kEnemyDefeated));

  // Bouncing arc projectile bounces off floors and decays until despawn.
  player.body.x_fp = FixedFromPx(20);
  player.body.y_fp = FixedFromPx(160);
  player.mode = GroundedMode{};
  hostile.SpawnArcProjectile(64, 152, 1);
  REQUIRE(hostile.Items().size() == 1);

  int ticks = 0;
  while (hostile.Items().size() > 0 && ticks < 200) {
    hostile.Step(ctx);
    ++ticks;
  }

  REQUIRE(hostile.Items().size() == 0);
  REQUIRE(ticks > 15);
  REQUIRE(ticks < 200);

  // ConsumeOverlapping consumes only overlapping bubbles.
  ResetPlayerAt(
    player,
    assets::CharacterId::kSmacks,
    100,
    140,
    kPlayerMaxHealth
  );
  bubbles.Spawn(player, fb);
  REQUIRE(bubbles.Items().size() == 1);
  REQUIRE_FALSE(bubbles.ConsumeOverlapping({300, 300, 320, 320}));
  REQUIRE(bubbles.Items().size() == 1);
  REQUIRE(bubbles.ConsumeOverlapping({90, 110, 110, 130}));
  REQUIRE(bubbles.Items().size() == 0);
}

TEST_CASE("Walking, Edge-Jumping, and Armored Ants behave per spec") {
  const TileCollision collision(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  LayFlatFloor(map, 10, 4, 10);  // platform x = 64..175, floor at y = 160
  map.SetWord(4, 9, assets::kTileWallBit);  // wall at x = 64..79

  CameraState cam{.x = 0, .y = 0};
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 10, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  LevelInventory inv{};
  WorldFeedback fb{};
  HostileProjectilePool hostile;
  WaterBubblePool bubbles;

  // 1. Walking Ant turns at ledge instead of falling off.
  {
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 150, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);
    REQUIRE(enemies.ActiveEnemies().size() == 1);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 40; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(enemies.ActiveEnemies().size() == 1);
    REQUIRE(enemies.ActiveEnemies()[0].facing == -1);
    REQUIRE(enemies.ActiveEnemies()[0].body.PixelY() == 160);
  }

  // 2. Edge-Jumping Ant leaps forward at ledge with vy = -2.0 px/f.
  {
    EnemySystem enemies;
    enemies.PopulateFromArea(
      MakeAreaWithEnemy(kEntityEdgeJumpingAntR, 156, 160)
    );
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    bool leaped = false;
    for (int i = 0; i < 30; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      if (enemies.ActiveEnemies()[0].body.vy_fp < 0) {
        leaped = true;
        break;
      }
    }

    REQUIRE(leaped);
    REQUIRE(enemies.ActiveEnemies()[0].facing == 1);
  }

  // 3. Armored Ant: 1st stomp stuns for 140 frames, 2nd stomp kills (+50 pts).
  {
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityArmoredAntR, 120, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };

    // Stomp #1: stuns Armored Ant without killing or awarding +50 pts.
    player.body.x_fp = FixedFromPx(121);
    player.body.y_fp = FixedFromPx(136);
    player.body.vy_fp = kFpOne;
    player.mode = AirborneMode{};
    fb = {};
    enemies.Step(ctx, hostile, bubbles);

    REQUIRE(enemies.ActiveEnemies().size() == 1);
    const auto* armored =
      std::get_if<ArmoredBehavior>(&enemies.ActiveEnemies()[0].behavior);
    REQUIRE(armored != nullptr);
    REQUIRE(armored->stun_timer == 140);
    REQUIRE(fb.Has(WorldEvent::kEnemyDefeated));
    REQUIRE(fb.score_delta == 0U);

    // Side contact while stunned is harmless (Code3:0x700b).
    const int hp_before = player.health;
    player.body.x_fp = FixedFromPx(121);
    player.body.y_fp = FixedFromPx(160);
    player.body.vy_fp = 0;
    player.mode = GroundedMode{};
    fb = {};
    enemies.Step(ctx, hostile, bubbles);
    REQUIRE(player.health == hp_before);
    REQUIRE_FALSE(fb.Has(WorldEvent::kPlayerHurt));

    // Stomp #2 while stunned: kills Armored Ant (+50 pts) with J.SRB tumble +
    // spinning helmet debris (Code3:0x7023 -> 0x9d3c).
    player.body.x_fp = FixedFromPx(121);
    player.body.y_fp = FixedFromPx(136);
    player.body.vy_fp = kFpOne;
    player.mode = AirborneMode{};
    fb = {};
    enemies.Step(ctx, hostile, bubbles);

    REQUIRE(enemies.ActiveEnemies().size() == 0);
    REQUIRE(enemies.Debris().size() == 2);
    REQUIRE(fb.score_delta == kEnemyDefeatScorePoints);
    REQUIRE(enemies.Spawns().CountInState(SpawnSlotState::kDefeated) == 1);
    std::vector<SpriteDrawCmd> armored_q;
    enemies.EmitSprites(armored_q);
    const bool has_j_tumble = std::any_of(
      armored_q.begin(),
      armored_q.end(),
      [](const SpriteDrawCmd& cmd) {
        return cmd.layer == RenderLayer::kActors && cmd.sprite_id == 0x0088U;
      }
    );
    const bool has_helmet = std::any_of(
      armored_q.begin(),
      armored_q.end(),
      [](const SpriteDrawCmd& cmd) {
        return cmd.layer == RenderLayer::kPlayer && cmd.sprite_id == 0x008CU;
      }
    );
    REQUIRE(has_j_tumble);
    REQUIRE(has_helmet);
  }
}

TEST_CASE(
  "Flying and Snorkeling Ants patrol, bob, resist stomp, and bubble-pop"
) {
  const TileCollision collision(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  CameraState cam{.x = 0, .y = 0};
  LevelInventory inv{};
  WorldFeedback fb{};
  HostileProjectilePool hostile;
  WaterBubblePool bubbles;

  // 1. Flying Ant patrols ±128 px and bobs vertically.
  {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityFlyingAntR, 160, 100));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    int min_y = 100;
    int max_y = 100;
    for (int i = 0; i < 140; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      const int y = enemies.ActiveEnemies()[0].body.PixelY();
      min_y = std::min(min_y, y);
      max_y = std::max(max_y, y);
    }

    REQUIRE(max_y > min_y);
    REQUIRE(enemies.ActiveEnemies()[0].facing == -1);
  }

  // 2. Underwater Type 11 auto-converts to Snorkeling Ant (unstompable,
  //    defeated by Smacks' bubble rising to water_y + 32 for +50 pts).
  {
    const int water_y = 100;
    PlayerState smacks;
    ResetPlayerAt(
      smacks,
      assets::CharacterId::kSmacks,
      160,
      138,
      kPlayerMaxHealth
    );
    smacks.mode = AirborneMode{};
    smacks.body.vy_fp = kFpOne;

    EnemySystem enemies;
    enemies.PopulateFromArea(
      MakeAreaWithEnemy(kEntityFlyingAntR, 160, 160, water_y)
    );
    enemies.SyncSpawnWindow(cam, water_y);
    REQUIRE(enemies.ActiveEnemies().size() == 1);
    REQUIRE(
      std::holds_alternative<SnorkelingBehavior>(
        enemies.ActiveEnemies()[0].behavior
      )
    );

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = water_y,
        },
      .player = smacks,
      .inventory = inv,
      .feedback = fb,
    };

    // Falling onto Snorkeling Ant does NOT stomp it; touching body hurts
    // Smacks.
    smacks.body.y_fp = FixedFromPx(150);
    enemies.Step(ctx, hostile, bubbles);
    REQUIRE(enemies.ActiveEnemies().size() == 1);
    REQUIRE(smacks.health == kPlayerMaxHealth - kEnemyContactDamageHp);

    // Move Smacks away and spawn a bubble right onto the Snorkeling Ant.
    smacks.body.x_fp = FixedFromPx(161);
    smacks.body.y_fp = FixedFromPx(165);
    bubbles.Spawn(smacks, fb, enemies.TrappedBubbleCount());
    REQUIRE(bubbles.Items().size() == 1);

    fb = {};
    smacks.body.x_fp = FixedFromPx(20);
    enemies.Step(ctx, hostile, bubbles);
    bubbles.Step(ctx.env.water_world_y);
    REQUIRE(enemies.TrappedBubbleCount() == 1);
    REQUIRE(bubbles.Items().size() == 0);

    // Trapped ant counts toward Smacks' shared 2-bubble cap (only 1 more free
    // bubble can spawn while the ant is floating in a bubble).
    bubbles.Spawn(smacks, fb, enemies.TrappedBubbleCount());
    bubbles.Spawn(smacks, fb, enemies.TrappedBubbleCount());
    REQUIRE(bubbles.Items().size() == 1);
    bubbles.Clear();

    for (int i = 0; i < 60 && enemies.ActiveEnemies().size() > 0; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      bubbles.Step(ctx.env.water_world_y);
    }

    REQUIRE(enemies.ActiveEnemies().size() == 0);
    REQUIRE(enemies.TrappedBubbleCount() == 0);
    REQUIRE(fb.score_delta == kEnemyDefeatScorePoints);
    REQUIRE(fb.Has(WorldEvent::kEnemyDefeated));
  }
}

TEST_CASE(
  "Lobbing, Shooter, Charging, and Hopping Ants execute attack patterns"
) {
  const TileCollision collision(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(40, 20);
  LayFlatFloor(map, 10, 0, 39);
  CameraState cam{.x = 0, .y = 0};
  LevelInventory inv{};
  WorldFeedback fb{};

  // 1. Lobbing Ant fires arcing projectile on frame 21 of windup.
  {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      180,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityLobbingAntR, 120, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 23; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(hostile.Items().size() == 1);
    REQUIRE(hostile.Items()[0].kind == HostileProjectileKind::kBouncingArc);
    // Exact START.EXE Code3:0x6b62 spawn offset: (x + facing*16, y - 34).
    REQUIRE(hostile.Items()[0].body.PixelX() == 136);
    REQUIRE(hostile.Items()[0].body.PixelY() == 126);
    const auto* lob =
      std::get_if<LobbingBehavior>(&enemies.ActiveEnemies()[0].behavior);
    REQUIRE(lob != nullptr);
    REQUIRE(lob->phase == LobPhase::kWindup);  // stays windup until frame 50

    for (int i = 0; i < 30; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(lob->phase == LobPhase::kThrowCooldown);
  }

  // 2. Stationary Shooter Ant fires horizontal shot on frame 14 of aim.
  {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      180,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(
      MakeAreaWithEnemy(kEntityStationaryShooterAntL, 120, 160)
    );
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 16; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(hostile.Items().size() == 1);
    REQUIRE(hostile.Items()[0].kind == HostileProjectileKind::kHorizontalShot);
    REQUIRE(hostile.Items()[0].facing == 1);
    // Exact START.EXE Code3:0x6a6d spawn offset: (x + facing*16, y - 25).
    REQUIRE(hostile.Items()[0].body.PixelY() == 135);
  }

  // 3. Charging Ant dashes toward grounded player within ±100 px for 40 frames.
  {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      190,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityChargingAntL, 120, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    enemies.Step(ctx, hostile, bubbles);  // triggers dash
    for (int i = 0; i < 10; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(enemies.ActiveEnemies()[0].body.PixelX() > 130);
    const auto* charger =
      std::get_if<ChargingBehavior>(&enemies.ActiveEnemies()[0].behavior);
    REQUIRE(charger != nullptr);
    REQUIRE(charger->phase == ChargePhase::kDashing);
  }

  // 4. Hopping Ant waits 140 frames then hops upward with vy = -4.0 px/f.
  {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityHoppingAntR, 120, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 139; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(enemies.ActiveEnemies()[0].body.PixelY() == 160);

    enemies.Step(ctx, hostile, bubbles);  // frame 140 launches hop
    enemies.Step(ctx, hostile, bubbles);  // moves upward
    REQUIRE(enemies.ActiveEnemies()[0].body.PixelY() < 160);
    const auto* hopper =
      std::get_if<HoppingBehavior>(&enemies.ActiveEnemies()[0].behavior);
    REQUIRE(hopper != nullptr);
    REQUIRE(hopper->phase == HopPhase::kAirborne);
  }
}

TEST_CASE(
  "LevelWorld streams enemies in/out and resets them on RespawnAtStart"
) {
  assets::TileMap map = MakeBlankMap(80, 20);
  LayFlatFloor(map, 10, 0, 79);

  assets::AreaData area{};
  area.spawns[0] = {.raw_x = 32, .raw_y = 112};  // player starts at (64, 160)
  // Near enemy (inside initial camera spawn window) and far enemy (outside).
  area.entities.push_back(
    {
      .type_id = kEntityWalkingAntR,
      .x = static_cast<std::uint16_t>(200 - kEnemyAreaOffsetX),
      .y = static_cast<std::uint16_t>(160 - kEnemyAreaOffsetY),
    }
  );
  area.entities.push_back(
    {
      .type_id = kEntityFlyingAntL,
      .x = static_cast<std::uint16_t>(900 - kEnemyAreaOffsetX),
      .y = static_cast<std::uint16_t>(120 - kEnemyAreaOffsetY),
    }
  );

  LevelWorld world(
    assets::WorldId::kWorld1,
    std::move(map),
    std::move(area),
    assets::CharacterId::kTony,
    kPlayerMaxHealth
  );

  REQUIRE(world.Enemies().ActiveEnemies().size() == 1);

  // Teleporting near the far enemy despawns the near one and spawns the far
  // one.
  world.TeleportPlayer(850, 160);
  REQUIRE(world.Enemies().ActiveEnemies().size() == 1);
  REQUIRE(world.Enemies().ActiveEnemies()[0].home_x == 900);

  // RespawnAtStart brings back the near enemy.
  world.RespawnAtStart(kPlayerMaxHealth);
  REQUIRE(world.Enemies().ActiveEnemies().size() == 1);
  REQUIRE(world.Enemies().ActiveEnemies()[0].home_x == 200);
}

TEST_CASE(
  "Ground enemies turn at uphill slopes, ledges, bumps, and escape slopes"
) {
  const TileCollision collision(assets::WorldId::kWorld1);
  const CameraState cam{.x = 0, .y = 0};
  LevelInventory inv{};
  WorldFeedback fb{};

  // Uphill slope tile at row ty-1 (World 1 tile 0x0019 = kSlopeDownLower,
  // matching W1L2 tx=44, ty=23 next to Edge-Jumper at y=384).
  constexpr std::uint16_t kUphillSlopeTile = 0x0019U;
  constexpr std::uint16_t kDownhillSlopeTile = 0x000AU;

  SECTION("Walker turns at uphill slope above feet instead of walking inside") {
    assets::TileMap map = MakeBlankMap(30, 20);
    LayFlatFloor(map, 10, 0, 29);         // flat floor at y = 160 (ty = 10)
    map.SetWord(6, 9, kUphillSlopeTile);  // slope sits at tx=6 (x=96..111), y-4

    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntL, 140, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    int min_x = 140;
    for (int i = 0; i < 60; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      min_x = std::min(min_x, enemies.ActiveEnemies()[0].body.PixelX());
    }

    // Must turn at x = 115 (115 - 4 = 111 inside tx=6) and never enter tx=6.
    REQUIRE(min_x >= 115);
    REQUIRE(enemies.ActiveEnemies()[0].facing == 1);
  }

  SECTION("Walker treats downhill slope at feet Y as ledge and turns") {
    assets::TileMap map = MakeBlankMap(30, 20);
    LayFlatFloor(map, 10, 2, 10);
    map.SetWord(11, 10, kDownhillSlopeTile);  // slope at tx=11 (x=176..191)

    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 150, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    int max_x = 150;
    for (int i = 0; i < 60; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      max_x = std::max(max_x, enemies.ActiveEnemies()[0].body.PixelX());
    }

    // Turns at x = 168 (168 + 8 = 176 enters slope tile 11) and stays on flat.
    REQUIRE(max_x <= 168);
    REQUIRE(enemies.ActiveEnemies()[0].facing == -1);
  }

  SECTION("Enemy on a slope follows the surface smoothly onto flat ground") {
    assets::TileMap map = MakeBlankMap(30, 20);
    // 2-tile downhill slope (tx=8..9, y=160->176) meeting flat floor at y=176.
    constexpr std::uint16_t kSlopeDownUpperTile = 0x000AU;
    constexpr std::uint16_t kSlopeDownLowerTile = 0x000BU;
    map.SetWord(8, 10, kSlopeDownUpperTile);
    map.SetWord(9, 10, kSlopeDownLowerTile);
    LayFlatFloor(map, 11, 10, 20);  // flat floor at y = 176

    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 132, 162));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 40; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      // Never pogo-bounces upward while walking smoothly down the slope.
      REQUIRE(enemies.ActiveEnemies()[0].body.vy_fp == 0);
    }

    REQUIRE(enemies.ActiveEnemies()[0].body.PixelX() > 160);
    REQUIRE(enemies.ActiveEnemies()[0].body.PixelY() == 176);
  }

  SECTION("Airborne enemy lands smoothly on a slope without bouncing") {
    assets::TileMap map = MakeBlankMap(30, 20);
    constexpr std::uint16_t kSlopeDownUpperTile = 0x000AU;
    constexpr std::uint16_t kSlopeDownLowerTile = 0x000BU;
    map.SetWord(8, 10, kSlopeDownUpperTile);
    map.SetWord(9, 10, kSlopeDownLowerTile);
    LayFlatFloor(map, 11, 10, 20);  // flat floor at y = 176

    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    // Drop enemy from 12 px above slope tile tx=8 (surface_y at x=132 is 162).
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 132, 150));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 60; ++i) {
      enemies.Step(ctx, hostile, bubbles);
      REQUIRE(enemies.ActiveEnemies()[0].body.vy_fp >= 0);
    }

    REQUIRE(enemies.ActiveEnemies()[0].body.PixelX() > 160);
    REQUIRE(enemies.ActiveEnemies()[0].body.PixelY() == 176);
  }

  SECTION("Walker reverses cleanly at 1-tile bump without stalling") {
    assets::TileMap map = MakeBlankMap(30, 20);
    LayFlatFloor(map, 10, 2, 15);
    map.SetWord(10, 9, assets::kTileWallBit | kFloorTile);  // 1-tile bump

    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      10,
      160,
      kPlayerMaxHealth
    );
    player.mode = GroundedMode{};
    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 130, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    for (int i = 0; i < 40; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(enemies.ActiveEnemies()[0].facing == -1);
    REQUIRE(enemies.ActiveEnemies()[0].body.PixelX() < 150);
  }
}

TEST_CASE("Defeated enemies spawn tumbling body and flying helmet debris") {
  const TileCollision collision(assets::WorldId::kWorld1);
  assets::TileMap map = MakeBlankMap(30, 20);
  LayFlatFloor(map, 10, 0, 29);  // floor at y = 160
  const CameraState cam{.x = 0, .y = 0};
  LevelInventory inv{};
  WorldFeedback fb{};

  SECTION("Stomp-killed Walking Ant spawns K.SRB tumble + L.SRB helmet") {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      160,
      138,
      kPlayerMaxHealth
    );
    player.mode = AirborneMode{};
    player.body.vy_fp = kFpOne;

    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityWalkingAntR, 160, 160));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    enemies.Step(ctx, hostile, bubbles);

    REQUIRE(enemies.ActiveEnemies().size() == 0);
    REQUIRE(enemies.Debris().size() == 2);

    std::vector<SpriteDrawCmd> queue;
    enemies.EmitSprites(queue);
    REQUIRE(queue.size() == 2);

    const bool has_body_k =
      std::any_of(queue.begin(), queue.end(), [](const SpriteDrawCmd& cmd) {
        return cmd.layer == RenderLayer::kActors && cmd.sprite_id == 0x008AU;
      });
    const bool has_helmet_l =
      std::any_of(queue.begin(), queue.end(), [](const SpriteDrawCmd& cmd) {
        return cmd.layer == RenderLayer::kPlayer && cmd.sprite_id == 0x008CU;
      });
    REQUIRE(has_body_k);
    REQUIRE(has_helmet_l);

    // After 16 ticks, body holds 0x008B and helmet spins to 0x008D.
    for (int i = 0; i < 16; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    queue.clear();
    enemies.EmitSprites(queue);
    const bool has_body_frame2 =
      std::any_of(queue.begin(), queue.end(), [](const SpriteDrawCmd& cmd) {
        return cmd.sprite_id == 0x008BU;
      });
    const bool has_helmet_frame2 =
      std::any_of(queue.begin(), queue.end(), [](const SpriteDrawCmd& cmd) {
        return cmd.sprite_id == 0x008DU;
      });
    REQUIRE(has_body_frame2);
    REQUIRE(has_helmet_frame2);

    // Both tumble off-screen and despawn once y - cam.y >= 220.
    for (int i = 0; i < 250; ++i) {
      enemies.Step(ctx, hostile, bubbles);
    }

    REQUIRE(enemies.Debris().size() == 0);
  }

  SECTION("Flying Ant spawns C.SRB 0x00CE tumble without helmet debris") {
    PlayerState player;
    ResetPlayerAt(
      player,
      assets::CharacterId::kTony,
      160,
      98,
      kPlayerMaxHealth
    );
    player.mode = AirborneMode{};
    player.body.vy_fp = kFpOne;

    HostileProjectilePool hostile;
    WaterBubblePool bubbles;
    EnemySystem enemies;
    enemies.PopulateFromArea(MakeAreaWithEnemy(kEntityFlyingAntR, 160, 120));
    enemies.SyncSpawnWindow(cam, std::nullopt);

    WorldStepContext ctx{
      .env =
        {
          .map = map,
          .collision = collision,
          .camera = cam,
          .water_world_y = std::nullopt,
        },
      .player = player,
      .inventory = inv,
      .feedback = fb,
    };
    enemies.Step(ctx, hostile, bubbles);

    REQUIRE(enemies.ActiveEnemies().size() == 0);
    REQUIRE(enemies.Debris().size() == 1);

    std::vector<SpriteDrawCmd> queue;
    enemies.EmitSprites(queue);
    REQUIRE(queue.size() == 1);
    REQUIRE(queue[0].layer == RenderLayer::kActors);
    REQUIRE(queue[0].sprite_id == 0x00CEU);

    enemies.OnTeleport();
    REQUIRE(enemies.Debris().size() == 0);
  }
}

}  // namespace
}  // namespace kellogg::world
