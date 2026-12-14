#include "world/bosses/boss_krokodil.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "world/bosses/boss_animations.h"
#include "world/combat.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {
namespace {

constexpr int kSpawnX = 200;
constexpr int kDefaultWaterY = 416;

constexpr std::int32_t kSwimAccelFp = 0x00000800;  // 0.03125 px/f^2
constexpr std::int32_t kSwimMaxVxFp = 0x00010000;  // 1.0 px/f
constexpr std::int32_t kWaterSettleDecelFp = 0x00000800;
constexpr std::int32_t kLeapInitVyFp = -0x00030000;     // -3.0 px/f
constexpr std::int32_t kLeapGravityFp = 0x00001000;     // +0.0625 px/f^2
constexpr std::int32_t kLeapMaxFallVyFp = 0x00028000;   // +2.5 px/f
constexpr std::int32_t kHitInitVyFp = 0x00020000;       // +2.0 px/f
constexpr std::int32_t kHitDecelFp = 0x00002000;        // 0.125 px/f^2
constexpr std::int32_t kDeathGravityFp = 0x00000400;    // +0.015625 px/f^2
constexpr std::int32_t kDeathMaxFallVyFp = 0x00020000;  // +2.0 px/f

constexpr int kLeapMinTimer = 140;
constexpr int kLeapMinX = 420;
constexpr int kLeapMaxX = 840;
constexpr int kBrakeMinTimer = 210;
constexpr int kBrakeLeftX = 320;
constexpr int kBrakeRightX = 940;
constexpr int kBrakeHoldFrames = 70;
constexpr int kTurnPlayerMinX = 295;
constexpr int kTurnPlayerMaxX = 965;
constexpr int kTurnDurationFrames = 30;
constexpr int kLeapSecondSplashFrame = 70;
constexpr int kLeapDurationFrames = 100;
constexpr int kHitDurationFrames = 35;
constexpr int kHitFlashMask = 4;
constexpr int kDeathSinkBelowCamY = 250;

constexpr int kSnoutNearOffset = 20;
constexpr int kSnoutFarOffset = 50;
constexpr int kSnoutTopOffset = 8;
constexpr int kBodyHalfWidth = 50;
constexpr int kBodyDepth = 10;

[[nodiscard]] constexpr std::int32_t StepTowardZero(
  std::int32_t value,
  std::int32_t step
) noexcept {
  if (value > 0) {
    return std::max(0, value - step);
  }

  return std::min(0, value + step);
}

void EnterPhase(KrokodilBoss& boss, KrokodilPhase next) noexcept {
  boss.phase = next;
  boss.timer = 0;
}

// Dampens residual vertical velocity and floats toward water surface at 1 px/f.
void SettleOnWaterSurface(KrokodilBoss& boss, int target_water_y) noexcept {
  if (boss.body.vy_fp != 0) {
    boss.body.vy_fp = StepTowardZero(boss.body.vy_fp, kWaterSettleDecelFp);
    boss.body.y_fp += boss.body.vy_fp;
  }

  const int cur_y = boss.body.PixelY();
  const int step =
    (cur_y < target_water_y) ? 1 : (cur_y > target_water_y ? -1 : 0);
  boss.body.y_fp = FixedFromPx(cur_y + step);
}

void StepDying(KrokodilBoss& boss, const WorldStepContext& ctx) noexcept {
  boss.white_flash = !boss.white_flash;
  const std::int32_t prev_vy = boss.body.vy_fp;
  boss.body.vy_fp =
    std::min(boss.body.vy_fp + kDeathGravityFp, kDeathMaxFallVyFp);
  boss.body.y_fp += prev_vy;

  if (boss.body.PixelY() > ctx.env.camera.y + kDeathSinkBelowCamY) {
    boss.defeated_finished = true;
  }
}

void StepBrake(
  KrokodilBoss& boss,
  const WorldStepContext& ctx,
  int target_water_y
) noexcept {
  if (boss.timer == 1) {
    boss.anim.Reset(kKrokoBrakeClip);
  }

  if (boss.body.vx_fp != 0) {
    boss.body.vx_fp = StepTowardZero(boss.body.vx_fp, kSwimAccelFp);
    boss.body.x_fp += boss.body.vx_fp;
  }

  SettleOnWaterSurface(boss, target_water_y);

  const std::int32_t px_fp = ctx.player.body.x_fp;
  if (
    boss.timer >= kBrakeHoldFrames && px_fp >= FixedFromPx(kTurnPlayerMinX) &&
    px_fp <= FixedFromPx(kTurnPlayerMaxX)
  ) {
    EnterPhase(boss, KrokodilPhase::kTurn);
  }
}

void StepSwimPatrol(
  KrokodilBoss& boss,
  const WorldStepContext& ctx,
  int target_water_y
) noexcept {
  if (boss.timer == 1) {
    boss.anim.Reset(kKrokoSwimClip);
  }

  boss.body.vx_fp = std::clamp(
    boss.body.vx_fp + (boss.facing * kSwimAccelFp),
    -kSwimMaxVxFp,
    kSwimMaxVxFp
  );
  boss.body.x_fp += boss.body.vx_fp;
  SettleOnWaterSurface(boss, target_water_y);

  // Leap check runs before brake check (START.EXE Code3:0x91e7).
  if (
    boss.timer >= kLeapMinTimer && boss.body.x_fp >= FixedFromPx(kLeapMinX) &&
    boss.body.x_fp <= FixedFromPx(kLeapMaxX)
  ) {
    EnterPhase(boss, KrokodilPhase::kWaterLeap);
    return;
  }

  if (boss.timer >= kBrakeMinTimer) {
    const bool at_edge = boss.facing == 1
                           ? boss.body.x_fp >= FixedFromPx(kBrakeRightX)
                           : boss.body.x_fp <= FixedFromPx(kBrakeLeftX);
    const bool passed_player = boss.facing == 1
                                 ? boss.body.x_fp > ctx.player.body.x_fp
                                 : boss.body.x_fp < ctx.player.body.x_fp;
    if (at_edge || passed_player) {
      EnterPhase(boss, KrokodilPhase::kBrake);
    }
  }
}

void StepTurn(KrokodilBoss& boss) noexcept {
  if (boss.timer == 1) {
    boss.anim.Reset(kKrokoTurnClip);
    return;
  }

  if (boss.timer == kTurnDurationFrames) {
    boss.facing = -boss.facing;
    EnterPhase(boss, KrokodilPhase::kSwimPatrol);
  }
}

void StepWaterLeap(KrokodilBoss& boss, WorldStepContext& ctx) noexcept {
  if (boss.timer == kLeapSecondSplashFrame) {
    ctx.feedback.Emit(WorldEvent::kWaterSplash);
  }

  if (boss.timer == 1) {
    ctx.feedback.Emit(WorldEvent::kWaterSplash);
    boss.anim.Reset(kKrokoLeapClip);
    boss.body.vy_fp = kLeapInitVyFp;
    return;
  }

  boss.body.vy_fp =
    std::min(boss.body.vy_fp + kLeapGravityFp, kLeapMaxFallVyFp);
  boss.body.y_fp += boss.body.vy_fp;
  boss.body.x_fp += boss.body.vx_fp;

  if (boss.timer == kLeapDurationFrames) {
    EnterPhase(boss, KrokodilPhase::kSwimPatrol);
  }
}

void StepHitSubmerge(KrokodilBoss& boss) noexcept {
  if (boss.timer == 1) {
    boss.body.vy_fp = kHitInitVyFp;
    boss.anim.Reset(kKrokoBrakeClip);
  }

  boss.white_flash = (boss.timer & kHitFlashMask) != 0;
  boss.body.vy_fp = std::max(0, boss.body.vy_fp - kHitDecelFp);
  boss.body.y_fp += boss.body.vy_fp;

  if (boss.timer == kHitDurationFrames) {
    ++boss.hits_taken;
    if (boss.hits_taken >= KrokodilBoss::kMaxHits) {
      EnterPhase(boss, KrokodilPhase::kDying);
      boss.body.vy_fp = 0;
    } else {
      EnterPhase(boss, KrokodilPhase::kWaterLeap);
    }
  }
}

void ResolveCombat(KrokodilBoss& boss, WorldStepContext& ctx) noexcept {
  if (
    boss.phase != KrokodilPhase::kBrake &&
    boss.phase != KrokodilPhase::kSwimPatrol
  ) {
    return;
  }

  const int kx = boss.body.PixelX();
  const int ky = boss.body.PixelY();
  const Box snout_box{
    .left = boss.facing == 1 ? kx + kSnoutNearOffset : kx - kSnoutFarOffset,
    .top = ky - kSnoutTopOffset,
    .right = boss.facing == 1 ? kx + kSnoutFarOffset : kx - kSnoutNearOffset,
    .bottom = ky,
  };

  if (
    TryResolveBossStomp(
      ctx.player,
      snout_box,
      /*inclusive_bounds=*/true,
      ctx.feedback
    )
  ) {
    EnterPhase(boss, KrokodilPhase::kHitSubmerge);
    return;
  }

  const Box body_box{
    .left = kx - kBodyHalfWidth,
    .top = ky,
    .right = kx + kBodyHalfWidth,
    .bottom = ky + kBodyDepth,
  };
  TryApplyBossContactDamage(ctx.player, body_box, kx, ctx.feedback);
}

}  // namespace

void ResetKrokodil(
  KrokodilBoss& boss,
  std::optional<int> base_water_y
) noexcept {
  boss = {};
  boss.base_water_y = base_water_y.value_or(kDefaultWaterY);
  boss.body.x_fp = FixedFromPx(kSpawnX);
  boss.body.y_fp = FixedFromPx(boss.base_water_y);
  boss.facing = 1;
  boss.phase = KrokodilPhase::kSwimPatrol;
  boss.anim.Reset(kKrokoSwimClip);
}

bool StepKrokodil(KrokodilBoss& boss, WorldStepContext& ctx) noexcept {
  if (boss.defeated_finished) {
    return true;
  }

  if (boss.phase == KrokodilPhase::kDying) {
    StepDying(boss, ctx);
    return boss.defeated_finished;
  }

  boss.anim.Step();
  ResolveCombat(boss, ctx);

  ++boss.timer;
  boss.white_flash = false;
  const int target_water_y = ctx.env.water_world_y.value_or(boss.base_water_y);

  switch (boss.phase) {
    case KrokodilPhase::kBrake:
      StepBrake(boss, ctx, target_water_y);
      break;
    case KrokodilPhase::kSwimPatrol:
      StepSwimPatrol(boss, ctx, target_water_y);
      break;
    case KrokodilPhase::kTurn:
      StepTurn(boss);
      break;
    case KrokodilPhase::kWaterLeap:
      StepWaterLeap(boss, ctx);
      break;
    case KrokodilPhase::kHitSubmerge:
      StepHitSubmerge(boss);
      break;
    case KrokodilPhase::kDying:
      break;
  }

  return boss.defeated_finished;
}

void EmitKrokodilSprites(
  const KrokodilBoss& boss,
  std::vector<SpriteDrawCmd>& queue
) {
  queue.push_back(
    {
      .layer = RenderLayer::kActors,
      .bank = SpriteBankId::kBoss,
      .sprite_id = boss.anim.CurrentSpriteId(boss.facing, /*mirrorable=*/true),
      .world_x = boss.body.PixelX(),
      .world_y = boss.body.PixelY(),
      .white_flash = boss.white_flash,
    }
  );
}

}  // namespace kellogg::world::bosses
