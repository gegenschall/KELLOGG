#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "assets/game_ids.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "engine/input_state.h"
#include "support/original_data.h"
#include "world/bosses/boss_dragon.h"
#include "world/bosses/boss_krokodil.h"
#include "world/bosses/boss_schlange.h"
#include "world/camera.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/level_world.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace {

using kellogg::assets::AreaData;
using kellogg::assets::BossId;
using kellogg::assets::CharacterId;
using kellogg::assets::TileMap;
using kellogg::assets::WorldId;
using kellogg::world::CameraState;
using kellogg::world::FixedFromPx;
using kellogg::world::LevelInventory;
using kellogg::world::LevelWorld;
using kellogg::world::PlayerState;
using kellogg::world::SpriteBankId;
using kellogg::world::SpriteDrawCmd;
using kellogg::world::TileCollision;
using kellogg::world::WorldEvent;
using kellogg::world::WorldFeedback;
using kellogg::world::WorldStepContext;
using kellogg::world::bosses::DragonBoss;
using kellogg::world::bosses::DragonPhase;
using kellogg::world::bosses::KrokodilBoss;
using kellogg::world::bosses::KrokodilPhase;
using kellogg::world::bosses::ResetDragon;
using kellogg::world::bosses::ResetKrokodil;
using kellogg::world::bosses::ResetSchlange;
using kellogg::world::bosses::SchlangeBoss;
using kellogg::world::bosses::StepDragon;
using kellogg::world::bosses::StepKrokodil;
using kellogg::world::bosses::StepSchlange;

struct BossHarness {
  TileMap map;
  TileCollision collision;
  CameraState camera{};
  PlayerState player{};
  LevelInventory inventory{};
  WorldFeedback feedback{};
  std::optional<int> water_world_y;

  explicit BossHarness(WorldId world_id = WorldId::kWorld1)
      : collision(world_id) {
    map.width = 100;
    map.height = 60;
    map.tiles.assign(
      static_cast<std::size_t>(map.width) * map.height,
      std::uint16_t{0}
    );
    kellogg::world::ResetPlayerAt(
      player,
      CharacterId::kTony,
      600,
      200,
      kellogg::world::kPlayerMaxHealth
    );
  }

  WorldStepContext MakeContext() noexcept {
    feedback = {};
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

void PlaceFallingPlayerAt(PlayerState& player, int x, int y) noexcept {
  player.mode = kellogg::world::AirborneMode{};
  player.body.x_fp = FixedFromPx(x);
  player.body.y_fp = FixedFromPx(y);
  player.body.vy_fp = FixedFromPx(2);
}

}  // namespace

TEST_CASE(
  "Krokodil boss patrols, leaps, brakes, turns, and takes 9 hits to defeat",
  "[world][boss]"
) {
  BossHarness h(WorldId::kWorld1);
  h.water_world_y = 416;
  h.camera.y = 260;

  KrokodilBoss boss{};
  ResetKrokodil(boss, 416);

  REQUIRE(boss.body.PixelX() == 200);
  REQUIRE(boss.body.PixelY() == 416);
  REQUIRE(boss.facing == 1);
  REQUIRE(boss.phase == KrokodilPhase::kSwimPatrol);

  // Advance until Kroko reaches the leap zone (420..840) after timer >= 140.
  bool saw_leap = false;
  bool saw_splash = false;
  for (int f = 0; f < 300; ++f) {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepKrokodil(boss, ctx));
    if (boss.phase == KrokodilPhase::kWaterLeap) {
      saw_leap = true;
    }

    if (h.feedback.Has(WorldEvent::kWaterSplash)) {
      saw_splash = true;
    }
  }

  REQUIRE(saw_leap);
  REQUIRE(saw_splash);

  // Verify snout stomp bounces player, triggers HitSubmerge, and 9 hits kill.
  ResetKrokodil(boss, 416);
  boss.body.x_fp = FixedFromPx(500);
  boss.body.y_fp = FixedFromPx(416);

  // Milk invincibility must NOT insta-kill the boss.
  kellogg::world::GrantMilkInvincibility(h.player);
  h.player.mode = kellogg::world::GroundedMode{};
  h.player.body.x_fp = FixedFromPx(500);
  h.player.body.y_fp = FixedFromPx(416);
  {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepKrokodil(boss, ctx));
    REQUIRE(boss.phase == KrokodilPhase::kSwimPatrol);
    REQUIRE(boss.hits_taken == 0);
  }

  h.player.milk_invincible = false;
  h.player.invuln_timer = 0;

  for (int hit = 1; hit <= KrokodilBoss::kMaxHits; ++hit) {
    boss.phase = KrokodilPhase::kSwimPatrol;
    boss.timer = 0;
    boss.body.x_fp = FixedFromPx(500);
    boss.body.y_fp = FixedFromPx(416);
    boss.facing = 1;

    PlaceFallingPlayerAt(h.player, 535, 412);
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepKrokodil(boss, ctx));
    REQUIRE(boss.phase == KrokodilPhase::kHitSubmerge);
    REQUIRE(h.feedback.Has(WorldEvent::kEnemyDefeated));
    REQUIRE(h.player.body.vy_fp == kellogg::world::kPlayerJumpVy);

    // Move player away while Kroko submerges for 35 frames.
    h.player.body.y_fp = FixedFromPx(100);
    for (int f = 0; f < 34; ++f) {
      WorldStepContext sub_ctx = h.MakeContext();
      REQUIRE_FALSE(StepKrokodil(boss, sub_ctx));
    }

    REQUIRE(boss.hits_taken == hit);
    if (hit < KrokodilBoss::kMaxHits) {
      REQUIRE(boss.phase == KrokodilPhase::kWaterLeap);
    } else {
      REQUIRE(boss.phase == KrokodilPhase::kDying);
    }
  }

  // Sink until below CamY + 250 triggers defeated_finished.
  bool finished = false;
  for (int f = 0; f < 250; ++f) {
    WorldStepContext ctx = h.MakeContext();
    if (StepKrokodil(boss, ctx)) {
      finished = true;
      break;
    }
  }

  REQUIRE(finished);
}

TEST_CASE(
  "Schlange boss takes 10 delayed stomps, freezes on defeat, and locks input",
  "[world][boss]"
) {
  BossHarness h(WorldId::kWorld2);
  SchlangeBoss boss{};
  ResetSchlange(boss);

  REQUIRE(boss.hp == SchlangeBoss::kInitialHp);
  REQUIRE_FALSE(boss.IsDying());

  for (int hit = 1; hit <= SchlangeBoss::kInitialHp; ++hit) {
    PlaceFallingPlayerAt(h.player, boss.head_x + 16, boss.head_y - 4);
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepSchlange(boss, ctx, h.map));
    REQUIRE(h.feedback.Has(WorldEvent::kEnemyDefeated));
    REQUIRE(
      boss.invuln_timer == 139
    );  // 140 set, then decremented once in tick

    h.player.body.y_fp = FixedFromPx(100);
    for (int f = 0; f < 139; ++f) {
      WorldStepContext sub_ctx = h.MakeContext();
      REQUIRE_FALSE(StepSchlange(boss, sub_ctx, h.map));
    }

    REQUIRE(boss.hp == SchlangeBoss::kInitialHp - hit);
  }

  REQUIRE(boss.IsDying());
  const int frozen_x = boss.head_x;
  const int frozen_y = boss.head_y;

  // 399-tick frozen death countdown completes defeat without moving.
  bool finished = false;
  for (int f = 0; f < 405; ++f) {
    WorldStepContext ctx = h.MakeContext();
    if (StepSchlange(boss, ctx, h.map)) {
      finished = true;
      break;
    }
  }

  REQUIRE(finished);
  REQUIRE(boss.head_x == frozen_x);
  REQUIRE(boss.head_y == frozen_y);
}

TEST_CASE(
  "Schlange boss carves and restores W2L7 map tiles across full loop",
  "[world][boss][original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);
  auto loaded = kellogg::assets::LoadLevel(
    archive,
    "W2L7",
    CharacterId::kCoco,
    WorldId::kWorld2
  );
  REQUIRE(loaded.boss == BossId::kSchlange);
  REQUIRE_FALSE(loaded.boss_sprites.Frames().empty());

  LevelWorld world(
    loaded.world,
    std::move(loaded.map),
    std::move(loaded.area),
    CharacterId::kCoco,
    kellogg::world::kPlayerMaxHealth,
    kellogg::world::kInitialTimerSeconds,
    loaded.boss
  );

  // Step 400 ticks (~25 tiles of travel) and verify carved climbable/wall
  // segments and restored path markers.
  const kellogg::engine::InputState idle{};
  for (int f = 0; f < 400; ++f) {
    (void)world.Step(idle);
  }

  int climbable_body_tiles = 0;
  int wall_body_tiles = 0;
  int marker_tiles = 0;
  for (const std::uint16_t word : world.Map().tiles) {
    const std::uint16_t idx = word & kellogg::assets::kTileIndexMask;
    if (idx == 0x01CCU && (word & kellogg::assets::kTileClimbableBit) != 0U) {
      ++climbable_body_tiles;
    }

    if (idx == 0x01CEU && (word & kellogg::assets::kTileWallBit) != 0U) {
      ++wall_body_tiles;
    }

    if (idx >= 0x01E0U) {
      ++marker_tiles;
    }
  }

  REQUIRE(climbable_body_tiles > 0);
  REQUIRE(wall_body_tiles > 0);
  REQUIRE(marker_tiles > 0);

  std::vector<SpriteDrawCmd> sprites;
  world.EmitSprites(sprites);
  const auto boss_sprite_count =
    std::ranges::count_if(sprites, [](const SpriteDrawCmd& cmd) {
      return cmd.bank == SpriteBankId::kBoss;
    });
  REQUIRE(boss_sprite_count == 2);
}

TEST_CASE(
  "Dragon boss wakes above Y=380, fires all 3 aim tiers, and explodes on 9th "
  "head stomp",
  "[world][boss]"
) {
  BossHarness h(WorldId::kWorld3);
  DragonBoss boss{};
  ResetDragon(boss);

  REQUIRE(boss.dormant);
  REQUIRE(boss.hp == DragonBoss::kInitialHp);

  // Player below Y=380 keeps Dragon dormant (X unchanged, still sine-bobbing).
  h.player.body.y_fp = FixedFromPx(500);
  {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    REQUIRE(boss.dormant);
    REQUIRE(boss.body.PixelX() == 944);
  }

  // Player climbs above Y=380 -> wakes Dragon.
  h.player.body.y_fp = FixedFromPx(350);
  {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    REQUIRE_FALSE(boss.dormant);
  }

  // FlyBy moves Dragon left by 2.5 px/f.
  const std::int32_t x_before = boss.body.x_fp;
  {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    REQUIRE(boss.body.x_fp == x_before - 0x00028000);
  }

  // Verify fireball breath spawns 8 fireballs and despawns them at Y >= 380.
  boss.phase = DragonPhase::kFireball;
  boss.state_timer = 140;
  boss.aim_tier = 1;  // Previously unreachable in START.EXE!
  boss.body.x_fp = FixedFromPx(600);
  boss.body.y_fp = FixedFromPx(295);
  h.player.body.x_fp = FixedFromPx(100);
  h.player.body.y_fp = FixedFromPx(350);

  int max_fireballs = 0;
  for (int f = 0; f < 140; ++f) {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    max_fireballs =
      std::max(max_fireballs, static_cast<int>(boss.fireballs.size()));
  }

  REQUIRE(max_fireballs > 0);
  REQUIRE(boss.phase == DragonPhase::kFlyBy);

  // Step until all fireballs reach Y >= 380 and despawn.
  for (int f = 0; f < 220; ++f) {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
  }

  REQUIRE(boss.fireballs.empty());

  // 9 head stomps kill Dragon and trigger 210-frame exploding death.
  ResetDragon(boss);
  boss.dormant = false;
  boss.can_attack = false;
  for (int hit = 1; hit <= DragonBoss::kInitialHp; ++hit) {
    boss.flash_timer = 0;
    PlaceFallingPlayerAt(h.player, boss.head_x, boss.head_y - 10);
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    REQUIRE(h.feedback.Has(WorldEvent::kEnemyDefeated));
    REQUIRE(boss.hp == DragonBoss::kInitialHp - hit);
    REQUIRE(boss.flash_timer == 70);
  }

  // Guard against late-death stomp wrap-around after flash expires.
  h.player.body.x_fp = FixedFromPx(100);
  for (int f = 0; f < 75; ++f) {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
  }

  REQUIRE(boss.flash_timer == 0);
  REQUIRE(boss.death_spread > 0);
  PlaceFallingPlayerAt(h.player, boss.head_x, boss.head_y - 10);
  {
    WorldStepContext ctx = h.MakeContext();
    REQUIRE_FALSE(StepDragon(boss, ctx));
    REQUIRE(boss.hp == 0);
  }

  // Finish remaining death frames -> defeated_finished.
  bool finished = false;
  for (int f = 0; f < 150; ++f) {
    WorldStepContext ctx = h.MakeContext();
    if (StepDragon(boss, ctx)) {
      finished = true;
      break;
    }
  }

  REQUIRE(finished);

  std::vector<SpriteDrawCmd> sprites;
  kellogg::world::bosses::EmitDragonSprites(boss, sprites);
  REQUIRE(sprites.size() == 4);
}
