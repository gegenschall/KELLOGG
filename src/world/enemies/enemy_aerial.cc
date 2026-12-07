#include <cstdint>
#include <vector>

#include "world/combat.h"
#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_internal.h"
#include "world/enemies/enemy_locomotion.h"
#include "world/enemies/enemy_types.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/water_bubbles.h"
#include "world/world_step_context.h"

namespace kellogg::world::enemies {
namespace {

constexpr std::int32_t kTrappedBubbleRiseVyFp = -0x00010000;  // -1.0 px/f
constexpr int kSnorkelBubbleCaptureHalfW = 10;
constexpr int kSnorkelBubbleCaptureHeight = 32;
constexpr int kBubbleOverlayCenterOffsetY = 16;

}  // namespace

void StepFlyingAnt(
  EnemyInstance& enemy,
  FlyingBehavior& state,
  const WorldStepContext& ctx
) noexcept {
  StepBoundedHorizontalPatrol(
    enemy.body,
    enemy.facing,
    enemy.home_x,
    kEnemyPatrolHalfRangePx,
    kEnemyWalkSpeedFp,
    ctx.env.map,
    ctx.env.collision
  );

  // Remove previous bob offset, advance sine phase, apply new offset.
  enemy.body.y_fp -= FixedFromPx(state.last_bob_offset_px);
  state.last_bob_offset_px = AdvanceFlyingSineBob(state.sine_phase);
  enemy.body.y_fp += FixedFromPx(state.last_bob_offset_px);

  enemy.anim.Play(kFlyingClip);
  enemy.anim.Step();
}

BehaviorStepOutcome StepSnorkelingAnt(
  EnemyInstance& enemy,
  SnorkelingBehavior& state,
  WorldStepContext& ctx,
  WaterBubblePool& bubbles
) noexcept {
  if (state.trapped_in_bubble) {
    ++state.bubble_age;
    enemy.body.vx_fp = 0;
    enemy.body.vy_fp = kTrappedBubbleRiseVyFp;
    enemy.body.y_fp += enemy.body.vy_fp;
    enemy.anim.Play(kSnorkelClip);
    enemy.anim.Step();

    const int pop_y =
      ctx.env.water_world_y.has_value()
        ? (*ctx.env.water_world_y + kSnorkelingWaterDepthOffsetPx)
        : 0;
    if (enemy.body.PixelY() <= pop_y) {
      AwardEnemyDefeatScore(ctx.feedback);
      return BehaviorStepOutcome::kDefeated;
    }

    return BehaviorStepOutcome::kAlive;
  }

  StepBoundedHorizontalPatrol(
    enemy.body,
    enemy.facing,
    enemy.home_x,
    kEnemyPatrolHalfRangePx,
    kEnemyWalkSpeedFp,
    ctx.env.map,
    ctx.env.collision
  );
  enemy.anim.Play(kSnorkelClip);
  enemy.anim.Step();

  // Check capture by Smacks' underwater bubbles (±10 px around ant).
  const int ex = enemy.body.PixelX();
  const int ey = enemy.body.PixelY();
  const Box capture_box{
    .left = ex - kSnorkelBubbleCaptureHalfW,
    .top = ey - kSnorkelBubbleCaptureHeight,
    .right = ex + kSnorkelBubbleCaptureHalfW,
    .bottom = ey,
  };
  if (bubbles.ConsumeOverlapping(capture_box)) {
    state.trapped_in_bubble = true;
    state.bubble_age = 0;
    enemy.body.vx_fp = 0;
    enemy.body.vy_fp = kTrappedBubbleRiseVyFp;
  }

  return BehaviorStepOutcome::kAlive;
}

void EmitSnorkelingSprites(
  const EnemyInstance& enemy,
  const SnorkelingBehavior& state,
  std::vector<SpriteDrawCmd>& queue
) {
  const int px = enemy.body.PixelX();
  const int py = enemy.body.PixelY();
  queue.push_back(
    {
      .layer = RenderLayer::kActors,
      .bank = SpriteBankId::kEnemies,
      .sprite_id =
        enemy.anim.CurrentSpriteId(enemy.facing, /*mirrorable=*/true),
      .world_x = px,
      .world_y = py,
    }
  );

  if (state.trapped_in_bubble) {
    const std::uint16_t bubble_sid = kWaterBubbleClip.SpriteIdAtTick(
      static_cast<std::uint32_t>(state.bubble_age),
      /*facing=*/1,
      /*mirrorable=*/false
    );
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kCharacter,
        .sprite_id = bubble_sid,
        .world_x = px,
        .world_y = py - kBubbleOverlayCenterOffsetY,
      }
    );
  }
}

}  // namespace kellogg::world::enemies
