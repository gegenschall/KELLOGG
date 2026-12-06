#include "world/enemies/enemy_system.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include "assets/level.h"
#include "world/camera.h"
#include "world/combat.h"
#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_internal.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/projectiles.h"
#include "world/render_queue.h"
#include "world/spawn_window.h"
#include "world/world_step_context.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

[[nodiscard]] bool UsesSharedUnderwaterConversion(
  std::uint8_t type_id
) noexcept {
  // Matches START.EXE Code3:0x67f5: all enemies initialized via shared_init
  // (0x6689) check y >= water_y + 32 on frame 1 and convert to Snorkeling Ants.
  switch (type_id) {
    case kEntityWalkingAntR:
    case kEntityWalkingAntL:
    case kEntityLobbingAntR:
    case kEntityLobbingAntL:
    case kEntityFlyingAntR:
    case kEntityFlyingAntL:
    case kEntityPatrolShooterAntR:
    case kEntityPatrolShooterAntL:
    case kEntityStationaryShooterAntR:
    case kEntityStationaryShooterAntL:
    case kEntityEdgeJumpingAntR:
    case kEntityEdgeJumpingAntL:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] EnemyInstance MakeEnemyFromSlot(
  std::size_t slot_index,
  const SpawnSlot& slot,
  std::optional<int> water_world_y
) noexcept {
  EnemyInstance enemy{};
  enemy.spawn_slot = slot_index;
  enemy.body.x_fp = FixedFromPx(slot.spawn_x);
  enemy.body.y_fp = FixedFromPx(slot.spawn_y);
  enemy.home_x = slot.spawn_x;
  enemy.home_y = slot.spawn_y;

  const bool underwater =
    water_world_y.has_value() &&
    slot.spawn_y >= *water_world_y + kSnorkelingWaterDepthOffsetPx;

  // Initial facing matches START.EXE init stubs (06-enemies-and-bosses.md).
  switch (slot.type_id) {
    case kEntityWalkingAntL:
    case kEntityLobbingAntL:
    case kEntityArmoredAntL:
    case kEntityFlyingAntL:
    case kEntityEdgeJumpingAntL:
    case kEntityStationaryShooterAntL:
    case kEntityHoppingAntL:
      enemy.facing = -1;
      break;
    default:
      enemy.facing = 1;
      break;
  }

  if (underwater && UsesSharedUnderwaterConversion(slot.type_id)) {
    enemy.behavior = SnorkelingBehavior{};
    enemy.anim.Reset(enemies::kSnorkelClip);
    return enemy;
  }

  switch (slot.type_id) {
    case kEntityWalkingAntR:
    case kEntityWalkingAntL:
      enemy.behavior = WalkingBehavior{};
      enemy.anim.Reset(enemies::kWalkClip);
      break;

    case kEntityEdgeJumpingAntR:
    case kEntityEdgeJumpingAntL:
      enemy.behavior = EdgeJumpingBehavior{};
      enemy.anim.Reset(enemies::kWalkClip);
      break;

    case kEntityArmoredAntR:
    case kEntityArmoredAntL:
      enemy.behavior = ArmoredBehavior{};
      enemy.anim.Reset(enemies::kArmoredWalkClip);
      break;

    case kEntityFlyingAntR:
    case kEntityFlyingAntL:
      enemy.behavior = FlyingBehavior{};
      enemy.anim.Reset(enemies::kFlyingClip);
      break;

    case kEntityLobbingAntR:
    case kEntityLobbingAntL:
      enemy.behavior = LobbingBehavior{};
      enemy.anim.Reset(enemies::kLobberIdleClip);
      break;

    case kEntityPatrolShooterAntR:
    case kEntityPatrolShooterAntL:
      enemy.behavior = ShooterBehavior{.stationary = false};
      enemy.anim.Reset(enemies::kArmoredWalkClip);
      break;

    case kEntityStationaryShooterAntR:
    case kEntityStationaryShooterAntL:
      enemy.behavior = ShooterBehavior{.stationary = true};
      enemy.anim.Reset(enemies::kStationaryShooterIdleClip);
      break;

    case kEntityChargingAntR:
    case kEntityChargingAntL:
      enemy.behavior = ChargingBehavior{};
      enemy.anim.Reset(enemies::kChargerIdleClip);
      break;

    case kEntityHoppingAntR:
    case kEntityHoppingAntL:
      enemy.behavior = HoppingBehavior{};
      enemy.anim.Reset(enemies::kHopperIdleClip);
      break;

    default:
      enemy.behavior = WalkingBehavior{};
      enemy.anim.Reset(enemies::kWalkClip);
      break;
  }

  return enemy;
}

[[nodiscard]] bool IsEnemyStompable(const EnemyBehavior& behavior) noexcept {
  return !std::holds_alternative<SnorkelingBehavior>(behavior);
}

[[nodiscard]] bool IsEnemyCombatActive(const EnemyBehavior& behavior) noexcept {
  if (const auto* snorkel = std::get_if<SnorkelingBehavior>(&behavior)) {
    return !snorkel->trapped_in_bubble;
  }

  return true;
}

[[nodiscard]] bool IsEnemySpriteMirrorable(
  const EnemyBehavior& behavior
) noexcept {
  if (std::holds_alternative<HoppingBehavior>(behavior)) {
    return false;
  }

  if (const auto* charger = std::get_if<ChargingBehavior>(&behavior)) {
    return charger->phase == ChargePhase::kDashing;
  }

  return true;
}

}  // namespace

void EnemySystem::PopulateFromArea(const assets::AreaData& area) {
  active_.clear();
  spawns_.PopulateFromArea(
    area,
    IsEnemyEntityType,
    kEnemyAreaOffsetX,
    kEnemyAreaOffsetY
  );
}

void EnemySystem::SyncSpawnWindow(
  const CameraState& camera,
  std::optional<int> water_world_y
) {
  const Box spawn_rect = CameraSpawnRect(camera);
  spawns_.ActivateInRect(
    spawn_rect,
    [&](std::size_t slot_index, const SpawnSlot& slot) {
      active_.push_back(MakeEnemyFromSlot(slot_index, slot, water_world_y));
    }
  );
}

void EnemySystem::Step(WorldStepContext& ctx, ProjectilePool& projectiles) {
  const Box cull_rect = CameraCullRect(ctx.env.camera);

  std::erase_if(active_, [&](EnemyInstance& enemy) -> bool {
    const enemies::BehaviorStepOutcome step_outcome = std::visit(
      Overloaded{
        [&](WalkingBehavior& s) noexcept {
          enemies::StepWalkingAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](EdgeJumpingBehavior& s) noexcept {
          enemies::StepEdgeJumpingAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](ArmoredBehavior& s) noexcept {
          enemies::StepArmoredAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](FlyingBehavior& s) noexcept {
          enemies::StepFlyingAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](SnorkelingBehavior& s) noexcept {
          return enemies::StepSnorkelingAnt(enemy, s, ctx, projectiles);
        },
        [&](LobbingBehavior& s) {
          enemies::StepLobbingAnt(enemy, s, ctx, projectiles);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](ShooterBehavior& s) {
          enemies::StepShooterAnt(enemy, s, ctx, projectiles);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](ChargingBehavior& s) noexcept {
          enemies::StepChargingAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
        [&](HoppingBehavior& s) noexcept {
          enemies::StepHoppingAnt(enemy, s, ctx);
          return enemies::BehaviorStepOutcome::kAlive;
        },
      },
      enemy.behavior
    );

    if (step_outcome == enemies::BehaviorStepOutcome::kDefeated) {
      spawns_.MarkDefeated(enemy.spawn_slot);
      return true;
    }

    const int ex = enemy.body.PixelX();
    const int ey = enemy.body.PixelY();

    if (IsEnemyCombatActive(enemy.behavior)) {
      const EnemyCombatProfile profile{
        .body_box = EnemyBodyBox(ex, ey),
        .stomp_box = EnemyStompBox(ex, ey),
        .source_x = ex,
        .contact_damage_hp = kEnemyContactDamageHp,
        .stompable = IsEnemyStompable(enemy.behavior),
        .vulnerable_to_milk = true,
      };
      const CombatOutcome combat =
        ResolvePlayerVsEnemy(ctx.player, profile, ctx.feedback);

      if (combat == CombatOutcome::kKilledByMilk) {
        spawns_.MarkDefeated(enemy.spawn_slot);
        return true;
      }

      if (combat == CombatOutcome::kStomped) {
        if (auto* armored = std::get_if<ArmoredBehavior>(&enemy.behavior)) {
          if (enemies::HandleArmoredStomp(enemy, *armored)) {
            AwardEnemyDefeatScore(ctx.feedback);
            spawns_.MarkDefeated(enemy.spawn_slot);
            return true;
          }
        } else {
          AwardEnemyDefeatScore(ctx.feedback);
          spawns_.MarkDefeated(enemy.spawn_slot);
          return true;
        }
      }
    }

    if (!PointInBox(ex, ey, cull_rect)) {
      spawns_.MarkDespawnedOffscreen(enemy.spawn_slot);
      return true;
    }

    return false;
  });
}

void EnemySystem::OnTeleport() noexcept {
  active_.clear();
  spawns_.ResetActiveToDormant();
}

void EnemySystem::ResetAll() noexcept {
  active_.clear();
  spawns_.ResetAllToDormant();
}

void EnemySystem::EmitSprites(RenderQueue& queue) const {
  for (const EnemyInstance& enemy : active_) {
    if (
      const auto* snorkel = std::get_if<SnorkelingBehavior>(&enemy.behavior)
    ) {
      enemies::EmitSnorkelingSprites(enemy, *snorkel, queue);
      continue;
    }

    const bool mirrorable = IsEnemySpriteMirrorable(enemy.behavior);
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kEnemies,
      enemy.anim.CurrentSpriteId(enemy.facing, mirrorable),
      enemy.body.PixelX(),
      enemy.body.PixelY()
    );
  }
}

}  // namespace kellogg::world
