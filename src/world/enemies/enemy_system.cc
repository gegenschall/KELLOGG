#include "world/enemies/enemy_system.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <variant>
#include <vector>

#include "assets/level.h"
#include "world/camera.h"
#include "world/combat.h"
#include "world/enemies/enemy_factory.h"
#include "world/enemies/enemy_internal.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/hostile_projectiles.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/spawn_window.h"
#include "world/water_bubbles.h"
#include "world/world_step_context.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

[[nodiscard]] enemies::BehaviorStepOutcome StepEnemyBehavior(
  EnemyInstance& enemy,
  WorldStepContext& ctx,
  HostileProjectilePool& hostile_projectiles,
  WaterBubblePool& bubbles
) {
  return std::visit(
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
        return enemies::StepSnorkelingAnt(enemy, s, ctx, bubbles);
      },
      [&](LobbingBehavior& s) {
        enemies::StepLobbingAnt(enemy, s, ctx, hostile_projectiles);
        return enemies::BehaviorStepOutcome::kAlive;
      },
      [&](ShooterBehavior& s) {
        enemies::StepShooterAnt(enemy, s, ctx, hostile_projectiles);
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
}

// Resolves player stomp / milk / contact damage against one active enemy.
// Returns true if the enemy was defeated and should be removed.
[[nodiscard]] bool ResolveEnemyCombat(
  EnemyInstance& enemy,
  const enemies::EnemyTraits& traits,
  WorldStepContext& ctx
) noexcept {
  if (!traits.combat_active) {
    return false;
  }

  const int ex = enemy.body.PixelX();
  const int ey = enemy.body.PixelY();
  const EnemyCombatProfile profile{
    .body_box = EnemyBodyBox(ex, ey),
    .stomp_box = EnemyStompBox(ex, ey),
    .source_x = ex,
    .contact_damage_hp = traits.contact_harmful ? kEnemyContactDamageHp : 0,
    .stompable = traits.stompable,
    .vulnerable_to_milk = true,
  };
  const CombatOutcome combat =
    ResolvePlayerVsEnemy(ctx.player, profile, ctx.feedback);

  if (combat == CombatOutcome::kKilledByMilk) {
    return true;
  }

  if (combat != CombatOutcome::kStomped) {
    return false;
  }

  if (
    auto* armored = std::get_if<ArmoredBehavior>(&enemy.behavior);
    armored != nullptr && !enemies::HandleArmoredStomp(enemy, *armored)
  ) {
    return false;
  }

  AwardEnemyDefeatScore(ctx.feedback);
  return true;
}

}  // namespace

void EnemySystem::PopulateFromArea(const assets::AreaData& area) {
  active_.clear();
  debris_.Clear();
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
      active_.push_back(
        enemies::MakeEnemyFromSlot(slot_index, slot, water_world_y)
      );
    }
  );
}

void EnemySystem::Step(
  WorldStepContext& ctx,
  HostileProjectilePool& hostile_projectiles,
  WaterBubblePool& bubbles
) {
  const Box cull_rect = CameraCullRect(ctx.env.camera);

  std::erase_if(active_, [&](EnemyInstance& enemy) -> bool {
    const enemies::BehaviorStepOutcome step_outcome =
      StepEnemyBehavior(enemy, ctx, hostile_projectiles, bubbles);
    if (step_outcome == enemies::BehaviorStepOutcome::kDefeated) {
      debris_.SpawnForDefeatedEnemy(enemy);
      spawns_.MarkDefeated(enemy.spawn_slot);
      return true;
    }

    const enemies::EnemyTraits traits =
      enemies::DescribeEnemyTraits(enemy.behavior);
    if (ResolveEnemyCombat(enemy, traits, ctx)) {
      debris_.SpawnForDefeatedEnemy(enemy);
      spawns_.MarkDefeated(enemy.spawn_slot);
      return true;
    }

    if (!PointInBox(enemy.body.PixelX(), enemy.body.PixelY(), cull_rect)) {
      spawns_.MarkDespawnedOffscreen(enemy.spawn_slot);
      return true;
    }

    return false;
  });

  debris_.Step(ctx.env.camera);
}

void EnemySystem::OnTeleport() noexcept {
  active_.clear();
  debris_.Clear();
  spawns_.ResetActiveToDormant();
}

void EnemySystem::ResetAll() noexcept {
  active_.clear();
  debris_.Clear();
  spawns_.ResetAllToDormant();
}

std::size_t EnemySystem::TrappedBubbleCount() const noexcept {
  return static_cast<std::size_t>(
    std::ranges::count_if(active_, [](const EnemyInstance& enemy) noexcept {
      const auto* snorkel = std::get_if<SnorkelingBehavior>(&enemy.behavior);
      return snorkel != nullptr && snorkel->trapped_in_bubble;
    })
  );
}

void EnemySystem::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const EnemyInstance& enemy : active_) {
    if (
      const auto* snorkel = std::get_if<SnorkelingBehavior>(&enemy.behavior)
    ) {
      enemies::EmitSnorkelingSprites(enemy, *snorkel, queue);
      continue;
    }

    const enemies::EnemyTraits traits =
      enemies::DescribeEnemyTraits(enemy.behavior);
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kEnemies,
        .sprite_id =
          enemy.anim.CurrentSpriteId(enemy.facing, traits.sprite_mirrorable),
        .world_x = enemy.body.PixelX(),
        .world_y = enemy.body.PixelY(),
      }
    );
  }

  debris_.EmitSprites(queue);
}

}  // namespace kellogg::world
