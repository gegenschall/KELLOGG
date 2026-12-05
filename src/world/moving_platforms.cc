#include "world/moving_platforms.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <variant>

#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kHalfDivisor = 2;

constexpr std::uint8_t kEntityPlatformFirst = 71;
constexpr std::uint8_t kEntityPlatformLast = 82;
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
    const int tx = ex / kTilePx;
    const int ty = ey / kTilePx;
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

void MovingPlatforms::StepAndCarry(
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerState& player
) noexcept {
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

  if (!riding_platform_.has_value()) {
    return;
  }

  const MovingPlatform& plat = platforms_[*riding_platform_];
  player.body.x_fp += plat.dx_fp;
  player.body.y_fp += plat.dy_fp;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->on_platform = true;
  } else {
    player.mode = GroundedMode{.on_platform = true};
  }
}

void MovingPlatforms::ResolveRiding(
  PlayerState& player,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsActive() || player.IsInWater()) {
    riding_platform_.reset();
    if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
      g->on_platform = false;
    }

    return;
  }

  if (riding_platform_.has_value()) {
    if (!player.IsOnPlatform() || player.body.vy_fp < 0) {
      riding_platform_.reset();
      player.platform_regrab_cooldown = kPlatformRegrabCooldownFrames;
      return;
    }

    const MovingPlatform& plat = platforms_[*riding_platform_];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int plat_w = PlatformWidthForStyle(plat.style);
    const int px = player.PixelX();

    if (
      px + kPlayerHalfWidth < plat_x || px - kPlayerHalfWidth > plat_x + plat_w
    ) {
      riding_platform_.reset();
      const bool sprinting = player.IsSprinting();
      player.mode = AirborneMode{
        .jumped_since_grounded = false,
        .sprinting = sprinting,
      };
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
      px + kPlayerHalfWidth >= plat_x &&
      px - kPlayerHalfWidth <= plat_x + plat_w &&
      py >= plat_y - kPlatformLandTolerancePx &&
      py <= plat_y + kPlatformLandTolerancePx
    ) {
      if (plat.spiked) {
        if (player.invuln_timer == 0) {
          ApplyPlayerDamage(
            player,
            kSpikedPlatformDamageHp,
            plat_x + plat_w / kHalfDivisor
          );
          feedback.player_hurt = true;
        }

        return;
      }

      plat.started = true;
      riding_platform_ = i;
      player.body.y_fp = FixedFromPx(plat_y);
      player.body.vy_fp = 0;
      const bool sprinting = player.IsSprinting();
      player.mode = GroundedMode{
        .on_platform = true,
        .sprinting = sprinting,
      };
      return;
    }
  }
}

void MovingPlatforms::EmitSprites(
  RenderQueue& queue,
  const assets::SpriteSheet& platform_sprites
) const {
  for (const MovingPlatform& plat : platforms_) {
    const auto sid = static_cast<std::uint16_t>(
      kSpritePlatformBase + plat.style +
      (plat.spiked ? kSpritePlatformSpikedOffset : 0U)
    );
    queue.Push(
      RenderLayer::kActors,
      platform_sprites,
      sid,
      PxFromFixed(plat.x_fp),
      PxFromFixed(plat.y_fp)
    );
  }
}

}  // namespace kellogg::world
