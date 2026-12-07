#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_internal.h"
#include "world/enemies/enemy_locomotion.h"
#include "world/enemies/enemy_types.h"
#include "world/hostile_projectiles.h"
#include "world/world_step_context.h"

namespace kellogg::world::enemies {
namespace {

constexpr int kRangedAttackDyPx = 32;

// Lobbing / Throwing Ant timing (Code3:0x6ac9..0x6bab).
constexpr int kLobberFireFrame = 21;
constexpr int kLobberThrowAnimFrame = 50;
constexpr int kLobberResetFrame = 110;
constexpr int kLobberSpawnOffsetX = 16;
constexpr int kLobberSpawnOffsetY = 34;

// Patrolling & Stationary Shooter Ant timing (Code3:0x69dd..0x6ac8).
constexpr int kShooterFireFrame = 14;
constexpr int kShooterRecoilFrame = 70;
constexpr int kShooterResumeFrame = 180;
constexpr int kShooterSpawnOffsetX = 16;
constexpr int kShooterSpawnOffsetY = 25;

}  // namespace

void StepLobbingAnt(
  EnemyInstance& enemy,
  LobbingBehavior& state,
  const WorldStepContext& ctx,
  HostileProjectilePool& projectiles
) {
  enemy.body.vx_fp = 0;
  (void)StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);

  if (state.phase == LobPhase::kIdle) {
    enemy.anim.Play(kLobberIdleClip);
    enemy.anim.Step();

    if (
      ctx.player.IsActive() && IsPlayerInAttackBand(
                                 enemy.body.PixelX(),
                                 enemy.body.PixelY(),
                                 ctx.player.body.PixelX(),
                                 ctx.player.body.PixelY(),
                                 kEnemyAttackTriggerRangePx,
                                 kRangedAttackDyPx
                               )
    ) {
      enemy.facing = ctx.player.body.PixelX() >= enemy.body.PixelX() ? 1 : -1;
      state.phase = LobPhase::kWindup;
      state.timer = 0;
      enemy.anim.Reset(kLobberWindupClip);
    }

    return;
  }

  ++state.timer;

  if (state.phase == LobPhase::kWindup) {
    enemy.anim.Play(kLobberWindupClip);
    enemy.anim.Step();

    if (state.timer == kLobberFireFrame) {
      projectiles.SpawnArcProjectile(
        enemy.body.PixelX() + enemy.facing * kLobberSpawnOffsetX,
        enemy.body.PixelY() - kLobberSpawnOffsetY,
        enemy.facing
      );
    }

    if (state.timer >= kLobberThrowAnimFrame) {
      state.phase = LobPhase::kThrowCooldown;
      enemy.anim.Reset(kLobberThrowClip);
    }

    return;
  }

  enemy.anim.Play(kLobberThrowClip);
  enemy.anim.Step();

  if (state.timer >= kLobberResetFrame) {
    state.phase = LobPhase::kIdle;
    state.timer = 0;
    enemy.anim.Reset(kLobberIdleClip);
  }
}

void StepShooterAnt(
  EnemyInstance& enemy,
  ShooterBehavior& state,
  const WorldStepContext& ctx,
  HostileProjectilePool& projectiles
) {
  if (state.phase == ShooterPhase::kPatrol) {
    if (state.stationary) {
      enemy.body.vx_fp = 0;
      state.on_ground =
        StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
      enemy.anim.Play(kStationaryShooterIdleClip);
    } else {
      const GroundStepResult step = StepGroundWalker(
        enemy.body,
        enemy.facing,
        state.on_ground,
        kEnemyWalkSpeedFp,
        LedgePolicy::kTurnAtLedge,
        ctx.env.map,
        ctx.env.collision
      );
      state.on_ground = step.on_ground;
      enemy.anim.Play(kArmoredWalkClip);
    }

    enemy.anim.Step();

    if (
      ctx.player.IsActive() && IsPlayerInAttackBand(
                                 enemy.body.PixelX(),
                                 enemy.body.PixelY(),
                                 ctx.player.body.PixelX(),
                                 ctx.player.body.PixelY(),
                                 kEnemyAttackTriggerRangePx,
                                 kRangedAttackDyPx
                               )
    ) {
      enemy.facing = ctx.player.body.PixelX() >= enemy.body.PixelX() ? 1 : -1;
      state.phase = ShooterPhase::kAim;
      state.timer = 0;
      enemy.body.vx_fp = 0;
      enemy.anim.Reset(kShooterAimClip);
    }

    return;
  }

  enemy.body.vx_fp = 0;
  state.on_ground =
    StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
  ++state.timer;

  if (state.phase == ShooterPhase::kAim) {
    enemy.anim.Play(kShooterAimClip);
    enemy.anim.Step();

    if (state.timer == kShooterFireFrame) {
      projectiles.SpawnHorizontalShot(
        enemy.body.PixelX() + enemy.facing * kShooterSpawnOffsetX,
        enemy.body.PixelY() - kShooterSpawnOffsetY,
        enemy.facing
      );
    }

    if (state.timer >= kShooterRecoilFrame) {
      state.phase = ShooterPhase::kRecoil;
      enemy.anim.Reset(kShooterRecoilClip);
    }

    return;
  }

  enemy.anim.Play(kShooterRecoilClip);
  enemy.anim.Step();

  if (state.timer >= kShooterResumeFrame) {
    state.phase = ShooterPhase::kPatrol;
    state.timer = 0;
    enemy.anim.Reset(
      state.stationary ? kStationaryShooterIdleClip : kArmoredWalkClip
    );
  }
}

}  // namespace kellogg::world::enemies
