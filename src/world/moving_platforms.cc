#include "world/moving_platforms.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr std::uint16_t kSpritePlatformBase = 0x012CU;
constexpr std::uint16_t kSpritePlatformSpikedOffset = 3U;

constexpr std::uint8_t kPlatformPathCount = 4U;
constexpr std::uint8_t kPlatformPathH = 0U;
constexpr std::uint8_t kPlatformPathV = 1U;
constexpr std::uint8_t kPlatformPathSmallCircle = 2U;
constexpr std::int32_t kPlatformLinearSpeed = 0x00028000;  // 2.5 px/f
constexpr int kPlatformPauseFrames = 70;
constexpr int kPlatformAngleStep = 4;
constexpr int kPlatformAngleMask = 2047;
constexpr int kPlatformHalfTurnAngle = 1024;
constexpr double kPlatformAnglePeriod = 2048.0;
constexpr double kTwoPiMultiplier = 2.0;
constexpr double kSmallCircleRadius = 64.0;
constexpr double kLargeCircleRadius = 96.0;
constexpr int kPlatformWideWidth = 48;
constexpr int kPlatformNarrowWidth = 32;
constexpr int kPlatformLandTolerancePx = 8;
constexpr int kPlatformRegrabCooldownFrames = 20;
constexpr int kSpikedPlatformDamageHp = 1;

int PlatformWidthForStyle(std::uint8_t style) noexcept {
  return style == 0 ? kPlatformWideWidth : kPlatformNarrowWidth;
}

bool OverlapsPlatformX(int px, int plat_x, int plat_w) noexcept {
  return px + kPlayerHalfWidth >= plat_x &&
         px - kPlayerHalfWidth <= plat_x + plat_w;
}

std::pair<std::int32_t, std::int32_t> CircularPlatformPosition(
  const MovingPlatform& plat,
  int global_angle
) noexcept {
  const int signed_angle = plat.wait_or_ccw ? (-global_angle) : global_angle;
  const int phase_angle =
    (signed_angle + (plat.phase_or_reverse ? kPlatformHalfTurnAngle : 0)) &
    kPlatformAngleMask;
  const double rad = (static_cast<double>(phase_angle) / kPlatformAnglePeriod) *
                     (kTwoPiMultiplier * std::numbers::pi);
  const double radius = plat.path == kPlatformPathSmallCircle
                          ? kSmallCircleRadius
                          : kLargeCircleRadius;
  const double nx = static_cast<double>(plat.anchor_x) + std::cos(rad) * radius;
  const double ny = static_cast<double>(plat.anchor_y) + std::sin(rad) * radius;
  return {
    static_cast<std::int32_t>(nx * static_cast<double>(kFpOne)),
    static_cast<std::int32_t>(ny * static_cast<double>(kFpOne)),
  };
}

}  // namespace

void MovingPlatforms::PopulateFromArea(
  const assets::AreaData& area,
  const assets::TileMap& map,
  const TileCollision& collision
) {
  *this = MovingPlatforms{};

  for (const assets::AreaEntity& ent : area.entities) {
    if (
      ent.type_id < kEntityPlatformFirst || ent.type_id > kEntityPlatformLast
    ) {
      continue;
    }

    const int ex = static_cast<int>(ent.x);
    const int ey = static_cast<int>(ent.y);
    const int tx = ex / assets::kTilePx;
    const int ty = ey / assets::kTilePx;
    const auto idx =
      static_cast<std::uint8_t>(ent.type_id - kEntityPlatformFirst);

    MovingPlatform plat{};
    plat.anchor_x = ex;
    plat.anchor_y = ey;
    plat.style = static_cast<std::uint8_t>(idx / kPlatformPathCount);
    plat.path = static_cast<std::uint8_t>(idx % kPlatformPathCount);
    plat.wait_or_ccw = collision.ReadMetaBit(map, tx, ty);
    plat.phase_or_reverse = collision.ReadMetaBit(map, tx + 1, ty);
    plat.spiked = collision.ReadMetaBit(map, tx + 2, ty);
    plat.started = !plat.wait_or_ccw || plat.path >= kPlatformPathSmallCircle;
    plat.dir = plat.phase_or_reverse ? -1 : 1;

    if (plat.path >= kPlatformPathSmallCircle) {
      const auto [cx_fp, cy_fp] =
        CircularPlatformPosition(plat, platform_angle_);
      plat.x_fp = cx_fp;
      plat.y_fp = cy_fp;
    } else {
      plat.x_fp = FixedFromPx(ex);
      plat.y_fp = FixedFromPx(ey);
    }

    platforms_.push_back(plat);
  }
}

void MovingPlatforms::StepAndCarry(WorldStepContext& ctx) noexcept {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  PlayerState& player = ctx.player;

  platform_angle_ = (platform_angle_ + kPlatformAngleStep) & kPlatformAngleMask;

  for (MovingPlatform& plat : platforms_) {
    const std::int32_t old_x_fp = plat.x_fp;
    const std::int32_t old_y_fp = plat.y_fp;

    if (!plat.started) {
      plat.dx_fp = 0;
      plat.dy_fp = 0;
      continue;
    }

    if (plat.path == kPlatformPathH || plat.path == kPlatformPathV) {
      if (plat.pause_timer > 0) {
        --plat.pause_timer;
      } else {
        const std::int32_t step = plat.dir * kPlatformLinearSpeed;
        if (plat.path == kPlatformPathH) {
          plat.x_fp += step;
        } else {
          plat.y_fp += step;
        }

        const int px = PxFromFixed(plat.x_fp);
        const int py = PxFromFixed(plat.y_fp);
        if (collision.IsPlatformTurnaroundAt(map, px, py)) {
          plat.dir = -plat.dir;
          plat.pause_timer = kPlatformPauseFrames;
        }
      }
    } else {
      const auto [nx_fp, ny_fp] =
        CircularPlatformPosition(plat, platform_angle_);
      plat.x_fp = nx_fp;
      plat.y_fp = ny_fp;
    }

    plat.dx_fp = plat.x_fp - old_x_fp;
    plat.dy_fp = plat.y_fp - old_y_fp;
  }

  const std::optional<std::size_t> riding_id = player.RidingPlatformId();
  if (!riding_id.has_value() || *riding_id >= platforms_.size()) {
    return;
  }

  const MovingPlatform& plat = platforms_[*riding_id];
  player.body.x_fp += plat.dx_fp;
  player.body.y_fp += plat.dy_fp;
}

void MovingPlatforms::ResolveRiding(WorldStepContext& ctx) noexcept {
  PlayerState& player = ctx.player;
  WorldFeedback& feedback = ctx.feedback;

  if (!player.IsActive() || player.IsInWater()) {
    return;
  }

  if (
    const std::optional<std::size_t> riding_id = player.RidingPlatformId();
    riding_id.has_value() && *riding_id < platforms_.size()
  ) {
    if (player.body.vy_fp < 0) {
      StartPlayerFall(player);
      player.platform_regrab_cooldown = kPlatformRegrabCooldownFrames;
      return;
    }

    const MovingPlatform& plat = platforms_[*riding_id];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int plat_w = PlatformWidthForStyle(plat.style);

    if (!OverlapsPlatformX(player.PixelX(), plat_x, plat_w)) {
      StartPlayerFall(player);
      return;
    }

    player.body.y_fp = FixedFromPx(plat_y);
    player.body.vy_fp = 0;
    return;
  }

  if (player.body.vy_fp < 0 || player.platform_regrab_cooldown > 0) {
    return;
  }

  const int px = player.PixelX();
  const int py = player.PixelY();
  for (std::size_t i = 0; i < platforms_.size(); ++i) {
    MovingPlatform& plat = platforms_[i];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int plat_w = PlatformWidthForStyle(plat.style);

    if (
      OverlapsPlatformX(px, plat_x, plat_w) &&
      py >= plat_y - kPlatformLandTolerancePx &&
      py <= plat_y + kPlatformLandTolerancePx
    ) {
      if (plat.spiked) {
        (void)ApplyPlayerDamage(
          player,
          kSpikedPlatformDamageHp,
          plat_x + (plat_w / 2),
          feedback
        );
        return;
      }

      plat.started = true;
      player.body.y_fp = FixedFromPx(plat_y);
      player.body.vy_fp = 0;
      const bool sprinting = player.IsSprinting();
      player.mode = GroundedMode{
        .riding_platform_id = i,
        .sprinting = sprinting,
      };
      return;
    }
  }
}

void MovingPlatforms::EmitSprites(RenderQueue& queue) const {
  for (const MovingPlatform& plat : platforms_) {
    const auto sid = static_cast<std::uint16_t>(
      kSpritePlatformBase + plat.style +
      (plat.spiked ? kSpritePlatformSpikedOffset : 0U)
    );
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kPlatform,
      sid,
      PxFromFixed(plat.x_fp),
      PxFromFixed(plat.y_fp)
    );
  }
}

}  // namespace kellogg::world
