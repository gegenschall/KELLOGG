#include "world/hostile_projectiles.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/anim_sequence.h"
#include "world/camera.h"
#include "world/combat.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

// Enemy Horizontal Shot (Code3:0x781d, F.SRB 0x0094 right / 0x00C6 left).
constexpr std::uint16_t kSpriteHorizontalShotBase = 0x0094U;
constexpr std::int32_t kHorizontalShotSpeedFp = 0x00020000;  // 2.0 px/f
constexpr int kHorizontalShotBodyHalfW = 10;
constexpr int kHorizontalShotBodyHalfH = 4;
constexpr int kHorizontalShotStompHalfW = 30;
constexpr int kHorizontalShotStompHeight = 8;

// Enemy Bouncing Arc Projectile (Code3:0x78e4, G.SRB 0x0095 right / 0x00C7
// left).
constexpr std::uint16_t kSpriteArcShotBase = 0x0095U;
constexpr std::int32_t kArcShotInitVxFp = 0x00030000;       // 3.0 px/f
constexpr std::int32_t kArcShotInitVyFp = -0x00030000;      // -3.0 px/f
constexpr std::int32_t kArcShotGravityFp = 0x00003000;      // 0.1875 px/f^2
constexpr std::int32_t kArcShotMaxVyFp = 0x00040000;        // 4.0 px/f
constexpr std::int32_t kArcShotBounceLossFp = 0x00010000;   // 1.0 px/f
constexpr std::int32_t kArcShotMinBounceVyFp = 0x00008000;  // 0.5 px/f
constexpr std::int32_t kArcShotFloorLiftFp = 0x00040000;    // 4.0 px
constexpr int kArcShotBodyHalfSize = 8;

[[nodiscard]] bool StepHorizontalShot(
  HostileProjectile& proj,
  WorldStepContext& ctx,
  const Box& cull_rect
) noexcept {
  proj.body.x_fp += proj.body.vx_fp;
  const int px = proj.body.PixelX();
  const int py = proj.body.PixelY();
  if (
    !PointInBox(px, py, cull_rect) ||
    ctx.env.collision.IsWallAt(ctx.env.map, px, py)
  ) {
    return true;
  }

  const Box body_box{
    .left = px - kHorizontalShotBodyHalfW,
    .top = py - kHorizontalShotBodyHalfH,
    .right = px + kHorizontalShotBodyHalfW,
    .bottom = py + kHorizontalShotBodyHalfH,
  };
  const Box stomp_box{
    .left = px - kHorizontalShotStompHalfW,
    .top = py - kHorizontalShotStompHeight,
    .right = px + kHorizontalShotStompHalfW,
    .bottom = py,
  };
  const CombatOutcome outcome = ResolvePlayerVsProjectile(
    ctx.player,
    body_box,
    stomp_box,
    px,
    /*stompable=*/true,
    ctx.feedback
  );
  return outcome == CombatOutcome::kStomped ||
         outcome == CombatOutcome::kDamagedPlayer;
}

[[nodiscard]] bool StepArcProjectile(
  HostileProjectile& proj,
  WorldStepContext& ctx,
  const Box& cull_rect
) noexcept {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;

  proj.body.vy_fp =
    std::min(proj.body.vy_fp + kArcShotGravityFp, kArcShotMaxVyFp);
  const std::int32_t next_x_fp = proj.body.x_fp + proj.body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int cur_y = proj.body.PixelY();
  if (collision.IsWallAt(map, next_x, cur_y)) {
    return true;
  }

  proj.body.x_fp = next_x_fp;

  const std::int32_t next_y_fp = proj.body.y_fp + proj.body.vy_fp;
  const int next_y = PxFromFixed(next_y_fp);
  const int cur_x = proj.body.PixelX();
  if (proj.body.vy_fp > 0 && collision.IsSolidFloorAt(map, cur_x, next_y)) {
    const std::int32_t next_bounce_vy = proj.body.vy_fp - kArcShotBounceLossFp;
    if (next_bounce_vy < kArcShotMinBounceVyFp) {
      return true;
    }

    proj.body.y_fp = next_y_fp - kArcShotFloorLiftFp;
    proj.body.vy_fp = -next_bounce_vy;
  } else {
    proj.body.y_fp = next_y_fp;
  }

  const int px = proj.body.PixelX();
  const int py = proj.body.PixelY();
  if (!PointInBox(px, py, cull_rect)) {
    return true;
  }

  const Box body_box{
    .left = px - kArcShotBodyHalfSize,
    .top = py - kArcShotBodyHalfSize,
    .right = px + kArcShotBodyHalfSize,
    .bottom = py + kArcShotBodyHalfSize,
  };
  const CombatOutcome outcome = ResolvePlayerVsProjectile(
    ctx.player,
    body_box,
    Box{},
    px,
    /*stompable=*/false,
    ctx.feedback
  );
  return outcome == CombatOutcome::kDamagedPlayer;
}

}  // namespace

void HostileProjectilePool::SpawnHorizontalShot(
  int world_x,
  int world_y,
  int facing
) {
  const int dir = facing < 0 ? -1 : 1;
  projectiles_.push_back(
    {
      .kind = HostileProjectileKind::kHorizontalShot,
      .body =
        {
          .x_fp = FixedFromPx(world_x),
          .y_fp = FixedFromPx(world_y),
          .vx_fp = dir * kHorizontalShotSpeedFp,
          .vy_fp = 0,
        },
      .facing = dir,
    }
  );
}

void HostileProjectilePool::SpawnArcProjectile(
  int world_x,
  int world_y,
  int facing
) {
  const int dir = facing < 0 ? -1 : 1;
  projectiles_.push_back(
    {
      .kind = HostileProjectileKind::kBouncingArc,
      .body =
        {
          .x_fp = FixedFromPx(world_x),
          .y_fp = FixedFromPx(world_y),
          .vx_fp = dir * kArcShotInitVxFp,
          .vy_fp = kArcShotInitVyFp,
        },
      .facing = dir,
    }
  );
}

void HostileProjectilePool::Step(WorldStepContext& ctx) noexcept {
  const Box cull_rect = CameraCullRect(ctx.env.camera);
  std::erase_if(projectiles_, [&](HostileProjectile& proj) noexcept {
    if (proj.kind == HostileProjectileKind::kHorizontalShot) {
      return StepHorizontalShot(proj, ctx, cull_rect);
    }

    return StepArcProjectile(proj, ctx, cull_rect);
  });
}

void HostileProjectilePool::EmitSprites(
  std::vector<SpriteDrawCmd>& queue
) const {
  for (const HostileProjectile& proj : projectiles_) {
    const std::uint16_t base =
      proj.kind == HostileProjectileKind::kHorizontalShot
        ? kSpriteHorizontalShotBase
        : kSpriteArcShotBase;
    const std::uint16_t sid = ApplyFacingMirror(base, proj.facing, true);
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kEnemies,
        .sprite_id = sid,
        .world_x = proj.body.PixelX(),
        .world_y = proj.body.PixelY(),
      }
    );
  }
}

}  // namespace kellogg::world
