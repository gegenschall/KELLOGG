#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_internal.h"
#include "world/enemies/enemy_locomotion.h"
#include "world/enemies/enemy_types.h"
#include "world/world_step_context.h"

namespace kellogg::world::enemies {
namespace {

constexpr int kArmoredStunFrames = 140;  // 2.0 s at 70 Hz
constexpr int kChargerDashDurationFrames = 40;
constexpr int kChargerAttackDyPx = 32;
constexpr int kHopperWaitFrames = 140;  // 2.0 s at 70 Hz

}  // namespace

void StepWalkingAnt(
  EnemyInstance& enemy,
  WalkingBehavior& state,
  const WorldStepContext& ctx
) noexcept {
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
  enemy.anim.Play(kWalkClip);
  enemy.anim.Step();
}

void StepEdgeJumpingAnt(
  EnemyInstance& enemy,
  EdgeJumpingBehavior& state,
  const WorldStepContext& ctx
) noexcept {
  const GroundStepResult step = StepGroundWalker(
    enemy.body,
    enemy.facing,
    state.on_ground,
    kEnemyWalkSpeedFp,
    LedgePolicy::kLeapAtLedge,
    ctx.env.map,
    ctx.env.collision
  );
  state.on_ground = step.on_ground;

  if (step.started_leap) {
    state.leaping = true;
    enemy.anim.Reset(kEdgeJumpLeapClip);
  } else if (state.on_ground) {
    state.leaping = false;
    enemy.anim.Play(kWalkClip);
  } else if (!state.leaping) {
    enemy.anim.Play(kWalkClip);
  }

  enemy.anim.Step();
}

void StepArmoredAnt(
  EnemyInstance& enemy,
  ArmoredBehavior& state,
  const WorldStepContext& ctx
) noexcept {
  if (state.stun_timer > 0) {
    --state.stun_timer;
    enemy.body.vx_fp = 0;
    state.on_ground =
      StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
    if (state.stun_timer == 0) {
      enemy.anim.Reset(kArmoredWalkClip);
    } else {
      enemy.anim.Play(kArmoredStunnedClip);
      enemy.anim.Step();
    }

    return;
  }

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
  enemy.anim.Step();
}

bool HandleArmoredStomp(EnemyInstance& enemy, ArmoredBehavior& state) noexcept {
  if (state.stun_timer > 0) {
    return true;
  }

  state.stun_timer = kArmoredStunFrames;
  enemy.body.vx_fp = 0;
  enemy.anim.Reset(kArmoredStunnedClip);
  return false;
}

void StepChargingAnt(
  EnemyInstance& enemy,
  ChargingBehavior& state,
  const WorldStepContext& ctx
) noexcept {
  if (state.phase == ChargePhase::kWaiting) {
    enemy.body.vx_fp = 0;
    state.on_ground =
      StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
    enemy.anim.Play(kChargerIdleClip);
    enemy.anim.Step();

    if (
      ctx.player.IsActive() && ctx.player.IsGrounded() &&
      IsPlayerInAttackBand(
        enemy.body.PixelX(),
        enemy.body.PixelY(),
        ctx.player.body.PixelX(),
        ctx.player.body.PixelY(),
        kEnemyAttackTriggerRangePx,
        kChargerAttackDyPx
      )
    ) {
      enemy.facing = ctx.player.body.PixelX() >= enemy.body.PixelX() ? 1 : -1;
      state.phase = ChargePhase::kDashing;
      state.timer = 0;
      enemy.anim.Reset(kChargerDashClip);
    }

    return;
  }

  const GroundStepResult step = StepGroundWalker(
    enemy.body,
    enemy.facing,
    state.on_ground,
    kEnemyDashSpeedFp,
    LedgePolicy::kTurnAtLedge,
    ctx.env.map,
    ctx.env.collision
  );
  state.on_ground = step.on_ground;
  enemy.anim.Play(kChargerDashClip);
  enemy.anim.Step();

  ++state.timer;
  if (state.timer >= kChargerDashDurationFrames) {
    state.phase = ChargePhase::kWaiting;
    state.timer = 0;
    enemy.facing = 1;
    enemy.body.vx_fp = 0;
    enemy.anim.Reset(kChargerIdleClip);
  }
}

void StepHoppingAnt(
  EnemyInstance& enemy,
  HoppingBehavior& state,
  const WorldStepContext& ctx
) noexcept {
  enemy.body.vx_fp = 0;

  if (state.phase == HopPhase::kWaiting) {
    const bool grounded =
      StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
    enemy.anim.Play(kHopperIdleClip);
    enemy.anim.Step();

    if (!grounded) {
      return;
    }

    ++state.timer;
    if (state.timer >= kHopperWaitFrames) {
      state.phase = HopPhase::kAirborne;
      state.timer = 0;
      enemy.body.vy_fp = kEnemyHopVyFp;
      enemy.anim.Reset(kHopperJumpClip);
    }

    return;
  }

  const bool landed =
    StepVerticalEnemyBody(enemy.body, ctx.env.map, ctx.env.collision);
  enemy.anim.Play(kHopperJumpClip);
  enemy.anim.Step();

  if (landed) {
    state.phase = HopPhase::kWaiting;
    state.timer = 0;
    enemy.anim.Reset(kHopperIdleClip);
  }
}

}  // namespace kellogg::world::enemies
