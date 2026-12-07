#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_INTERNAL_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_INTERNAL_H_

#include <cstdint>
#include <vector>

#include "world/enemies/enemy_types.h"
#include "world/hostile_projectiles.h"
#include "world/render_queue.h"
#include "world/water_bubbles.h"
#include "world/world_step_context.h"

namespace kellogg::world::enemies {

// Result of stepping an individual enemy behavior for one 70 Hz tick.
enum class BehaviorStepOutcome : std::uint8_t {
  kAlive,
  kDefeated,  // e.g., trapped Snorkeling Ant popped at water surface
};

// Ground walker & jumper family (enemy_walkers.cc).
void StepWalkingAnt(
  EnemyInstance& enemy,
  WalkingBehavior& state,
  const WorldStepContext& ctx
) noexcept;

void StepEdgeJumpingAnt(
  EnemyInstance& enemy,
  EdgeJumpingBehavior& state,
  const WorldStepContext& ctx
) noexcept;

void StepArmoredAnt(
  EnemyInstance& enemy,
  ArmoredBehavior& state,
  const WorldStepContext& ctx
) noexcept;

// Returns true if the stomp killed the Armored Ant (2nd hit); false if it only
// entered its 140-frame stun state (1st hit).
[[nodiscard]] bool HandleArmoredStomp(
  EnemyInstance& enemy,
  ArmoredBehavior& state
) noexcept;

void StepChargingAnt(
  EnemyInstance& enemy,
  ChargingBehavior& state,
  const WorldStepContext& ctx
) noexcept;

void StepHoppingAnt(
  EnemyInstance& enemy,
  HoppingBehavior& state,
  const WorldStepContext& ctx
) noexcept;

// Aerial & underwater family (enemy_aerial.cc).
void StepFlyingAnt(
  EnemyInstance& enemy,
  FlyingBehavior& state,
  const WorldStepContext& ctx
) noexcept;

[[nodiscard]] BehaviorStepOutcome StepSnorkelingAnt(
  EnemyInstance& enemy,
  SnorkelingBehavior& state,
  WorldStepContext& ctx,
  WaterBubblePool& bubbles
) noexcept;

void EmitSnorkelingSprites(
  const EnemyInstance& enemy,
  const SnorkelingBehavior& state,
  std::vector<SpriteDrawCmd>& queue
);

// Ranged attacker family (enemy_shooters.cc).
void StepLobbingAnt(
  EnemyInstance& enemy,
  LobbingBehavior& state,
  const WorldStepContext& ctx,
  HostileProjectilePool& projectiles
);

void StepShooterAnt(
  EnemyInstance& enemy,
  ShooterBehavior& state,
  const WorldStepContext& ctx,
  HostileProjectilePool& projectiles
);

}  // namespace kellogg::world::enemies

#endif
