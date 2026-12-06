#include "world/projectiles.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "assets/level.h"
#include "world/anim_sequence.h"
#include "world/camera.h"
#include "world/combat.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

// Decoded bubble loop Data6:0x6544 (SMACKS.SRB, 4 frames, period 8 ticks).
constexpr std::uint32_t kBubbleAnimPeriod = 8U;
constexpr std::array<std::uint16_t, 4> kBubbleFrames = {
  0x001DU,
  0x001EU,
  0x001FU,
  0x001EU,
};
constexpr AnimClip kBubbleClip{
  .period_ticks = kBubbleAnimPeriod,
  .frames = kBubbleFrames,
  .mode = AnimMode::kLoop,
};

constexpr std::int32_t kBubbleInitVx = 0x00028000;  // 2.5 px/f
constexpr std::int32_t kBubbleDecelX = 0x00000800;
constexpr std::int32_t kBubbleRiseVy = -0x00010000;  // -1.0 px/f
constexpr int kBubbleMaxAgeFrames = 180;
constexpr int kBubbleSpawnHeightOffset = 20;
constexpr int kBubbleHitHalfSizePx = 10;

// Decoded bouncing cereal flake loop Data6:0x651c (8 frames, period 8 ticks).
constexpr std::uint32_t kBouncingFlakeAnimPeriod = 8U;
constexpr std::array<std::uint16_t, 8> kBouncingFlakeFrames = {
  0x0190U,
  0x0191U,
  0x0192U,
  0x0193U,
  0x0194U,
  0x0195U,
  0x0196U,
  0x0197U,
};
constexpr AnimClip kBouncingFlakeClip{
  .period_ticks = kBouncingFlakeAnimPeriod,
  .frames = kBouncingFlakeFrames,
  .mode = AnimMode::kLoop,
};

constexpr std::int32_t kBouncingFlakeGravity = 0x00003000;
constexpr std::int32_t kBouncingFlakeMaxVy = 0x00040000;
constexpr std::int32_t kBouncingFlakeMinBounceVy = 0x00010000;
constexpr int kBouncingFlakeBounceDivisor = 2;
constexpr int kBouncingFlakeCollectDelay = 70;
constexpr int kBouncingFlakeHalfSize = 8;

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

struct FlakeVelocity {
  std::int32_t vx_fp;
  std::int32_t vy_fp;
};

constexpr std::array<FlakeVelocity, 5> kBoxShatterVelocities = {{
  {-2 * kFpOne, -3 * kFpOne},
  {2 * kFpOne, -3 * kFpOne},
  {-1 * kFpOne, -2 * kFpOne},
  {1 * kFpOne, -2 * kFpOne},
  {0, -2 * kFpOne},
}};

[[nodiscard]] bool StepHostileProjectile(
  HostileProjectile& proj,
  WorldStepContext& ctx,
  const Box& cull_rect
) noexcept {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;

  if (proj.kind == HostileProjectileKind::kHorizontalShot) {
    proj.body.x_fp += proj.body.vx_fp;
    const int px = proj.body.PixelX();
    const int py = proj.body.PixelY();
    if (!PointInBox(px, py, cull_rect) || collision.IsWallAt(map, px, py)) {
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

  // Bouncing Arc Projectile (Code3:0x78e4).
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

void ProjectilePool::SpawnBubble(
  const PlayerState& player,
  WorldFeedback& feedback
) {
  if (bubbles_.size() >= kMaxActiveBubbles) {
    return;
  }

  bubbles_.push_back(
    {
      .body =
        {
          .x_fp = player.body.x_fp,
          .y_fp = FixedFromPx(player.PixelY() - kBubbleSpawnHeightOffset),
          .vx_fp = player.facing * kBubbleInitVx,
          .vy_fp = kBubbleRiseVy,
        },
      .age = 0,
    }
  );
  feedback.Emit(WorldEvent::kBubbleSpawned);
}

void ProjectilePool::SpawnBoxFlakes(int center_x, int center_y) {
  for (const FlakeVelocity& vel : kBoxShatterVelocities) {
    bouncing_flakes_.push_back(
      {
        .body =
          {
            .x_fp = FixedFromPx(center_x),
            .y_fp = FixedFromPx(center_y),
            .vx_fp = vel.vx_fp,
            .vy_fp = vel.vy_fp,
          },
        .age = 0,
      }
    );
  }
}

void ProjectilePool::SpawnEnemyHorizontalShot(
  int world_x,
  int world_y,
  int facing
) {
  const int dir = facing < 0 ? -1 : 1;
  hostile_.push_back(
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

void ProjectilePool::SpawnEnemyArcProjectile(
  int world_x,
  int world_y,
  int facing
) {
  const int dir = facing < 0 ? -1 : 1;
  hostile_.push_back(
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

bool ProjectilePool::ConsumeBubbleOverlapping(const Box& target_box) noexcept {
  for (auto it = bubbles_.begin(); it != bubbles_.end(); ++it) {
    const int bx = it->body.PixelX();
    const int by = it->body.PixelY();
    const Box bbox{
      .left = bx - kBubbleHitHalfSizePx,
      .top = by - kBubbleHitHalfSizePx,
      .right = bx + kBubbleHitHalfSizePx,
      .bottom = by + kBubbleHitHalfSizePx,
    };
    if (BoxesOverlap(bbox, target_box)) {
      bubbles_.erase(it);
      return true;
    }
  }

  return false;
}

void ProjectilePool::Step(WorldStepContext& ctx) noexcept {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  const std::optional<int> water_world_y = ctx.env.water_world_y;
  PlayerState& player = ctx.player;
  LevelInventory& inventory = ctx.inventory;
  WorldFeedback& feedback = ctx.feedback;

  std::erase_if(bubbles_, [&](WaterBubble& bubble) noexcept {
    ++bubble.age;
    bubble.body.x_fp += bubble.body.vx_fp;
    bubble.body.y_fp += kBubbleRiseVy;
    bubble.body.vx_fp = ApproachZero(bubble.body.vx_fp, kBubbleDecelX);

    const int by = bubble.body.PixelY();
    return bubble.age >= kBubbleMaxAgeFrames ||
           (water_world_y.has_value() && by <= *water_world_y);
  });

  std::erase_if(bouncing_flakes_, [&](BouncingFlake& flake) noexcept {
    ++flake.age;
    StepBouncingBody(
      flake.body,
      kBouncingFlakeGravity,
      kBouncingFlakeMaxVy,
      kBouncingFlakeMinBounceVy,
      kBouncingFlakeBounceDivisor,
      map,
      collision
    );

    if (!player.IsActive() || flake.age < kBouncingFlakeCollectDelay) {
      return false;
    }

    const int fx = flake.body.PixelX();
    const int fy = flake.body.PixelY();
    const Box fbox{
      fx - kBouncingFlakeHalfSize,
      fy - kBouncingFlakeHalfSize,
      fx + kBouncingFlakeHalfSize,
      fy + kBouncingFlakeHalfSize,
    };
    if (!BoxesOverlap(player.Hitbox(), fbox)) {
      return false;
    }

    const int heal_hp = inventory.CollectFlake(feedback);
    if (heal_hp > 0) {
      HealPlayer(player, heal_hp);
    }

    return true;
  });

  const Box cull_rect = CameraCullRect(ctx.env.camera);
  std::erase_if(hostile_, [&](HostileProjectile& proj) noexcept {
    return StepHostileProjectile(proj, ctx, cull_rect);
  });
}

void ProjectilePool::EmitSprites(RenderQueue& queue) const {
  for (const WaterBubble& bubble : bubbles_) {
    const std::uint16_t sid = kBubbleClip.SpriteIdAtTick(
      static_cast<std::uint32_t>(bubble.age),
      /*facing=*/1,
      false
    );
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kCharacter,
      sid,
      bubble.body.PixelX(),
      bubble.body.PixelY()
    );
  }

  for (const BouncingFlake& flake : bouncing_flakes_) {
    const std::uint16_t sid = kBouncingFlakeClip.SpriteIdAtTick(
      static_cast<std::uint32_t>(flake.age),
      /*facing=*/1,
      false
    );
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kCereal,
      sid,
      flake.body.PixelX(),
      flake.body.PixelY()
    );
  }

  for (const HostileProjectile& proj : hostile_) {
    const std::uint16_t base =
      proj.kind == HostileProjectileKind::kHorizontalShot
        ? kSpriteHorizontalShotBase
        : kSpriteArcShotBase;
    const std::uint16_t sid = ApplyFacingMirror(base, proj.facing, true);
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kEnemies,
      sid,
      proj.body.PixelX(),
      proj.body.PixelY()
    );
  }
}

}  // namespace kellogg::world
