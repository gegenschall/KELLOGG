#include "world/enemies/enemy_locomotion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/tile_collision.h"

namespace kellogg::world::enemies {
namespace {

constexpr int kLedgeProbeAheadPx = 8;
constexpr int kSlopeProbeAheadPx = 4;
constexpr int kSlopeProbeAbovePx = 4;
constexpr int kEnemyCeilingProbePx = 25;
constexpr int kEnemySlopeFollowMarginPx = 10;
constexpr int kEnemySlopeFlatTransitionPx = 2;

constexpr int kFlyingSinePhaseStep = 32;
constexpr int kFlyingSinePeriod = 1024;
constexpr int kFlyingSineMask = kFlyingSinePeriod - 1;
constexpr double kSineAmplitude8Bit = 127.0;
constexpr int kFlyingSineRightShift = 5;
constexpr double kTwoPi = 2.0 * std::numbers::pi;

// Matches START.EXE Code3:0x6d04..0x6d73: 3-point floor check at x, x-5, x+5.
[[nodiscard]] bool HasEnemyFloor3Point(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y
) noexcept {
  return collision.IsSolidFloorAt(map, x, y) ||
         collision.IsSolidFloorAt(map, x - kFootProbeHalfSpan, y) ||
         collision.IsSolidFloorAt(map, x + kFootProbeHalfSpan, y);
}

// Resolves vertical snapping for an enemy already traversing a slope after
// advancing horizontally to `next_x`. Returns true if it stays grounded on a
// slope or transitions cleanly onto adjacent flat ground.
[[nodiscard]] bool FollowSlopeOrFlatGround(
  KinematicBody& body,
  int next_x,
  int cur_y,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (
    const auto slope = ProbeSlope(map, collision, next_x, cur_y);
    slope.has_value() &&
    std::abs(slope->surface_y - cur_y) <= kEnemySlopeFollowMarginPx
  ) {
    body.y_fp = FixedFromPx(slope->surface_y);
    body.vy_fp = 0;
    return true;
  }

  if (
    const auto below_slope =
      ProbeSlope(map, collision, next_x, cur_y + assets::kTileHalfPx);
    below_slope.has_value() &&
    below_slope->surface_y <= cur_y + kEnemySlopeFollowMarginPx
  ) {
    body.y_fp = FixedFromPx(below_slope->surface_y);
    body.vy_fp = 0;
    return true;
  }

  if (HasEnemyFloor3Point(map, collision, next_x, cur_y)) {
    body.y_fp = FixedFromPx(cur_y & kSnapFloorMask);
    body.vy_fp = 0;
    return true;
  }

  const int transition_y = cur_y + kEnemySlopeFlatTransitionPx;
  if (HasEnemyFloor3Point(map, collision, next_x, transition_y)) {
    body.y_fp = FixedFromPx(transition_y & kSnapFloorMask);
    body.vy_fp = 0;
    return true;
  }

  body.vy_fp = 0;
  return false;
}

}  // namespace

bool StepVerticalEnemyBody(
  KinematicBody& body,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  const int prev_y = body.PixelY();
  body.vy_fp = std::min(body.vy_fp + kEnemyGravityFp, kEnemyMaxFallVyFp);

  const std::int32_t next_y_fp = body.y_fp + body.vy_fp;
  const int cur_x = body.PixelX();
  const int next_y = PxFromFixed(next_y_fp);

  if (body.vy_fp < 0) {
    body.y_fp = next_y_fp;
    if (collision.IsSolidFloorAt(map, cur_x, next_y - kEnemyCeilingProbePx)) {
      body.vy_fp = 0;
    }

    return false;
  }

  // Land smoothly on slopes instead of falling through them or pogo-bouncing.
  if (
    const auto slope = ProbeSlope(map, collision, cur_x, next_y);
    slope.has_value() && next_y >= slope->surface_y &&
    prev_y <= slope->surface_y + kEnemySlopeFollowMarginPx
  ) {
    body.y_fp = FixedFromPx(slope->surface_y);
    body.vy_fp = 0;
    return true;
  }

  if (HasEnemyFloor3Point(map, collision, cur_x, next_y)) {
    const int snapped_y = next_y & kSnapFloorMask;
    body.y_fp = FixedFromPx(snapped_y);
    body.vy_fp = 0;
    return true;
  }

  body.y_fp = next_y_fp;
  return false;
}

GroundStepResult StepGroundWalker(
  KinematicBody& body,
  int& facing,
  bool was_on_ground,
  std::int32_t speed_fp,
  LedgePolicy ledge_policy,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  GroundStepResult result{};
  const int dir = facing < 0 ? -1 : 1;
  const int cur_x = body.PixelX();
  const int cur_y = body.PixelY();
  bool grounded = was_on_ground;
  bool blocked = false;

  const auto cur_slope =
    grounded ? ProbeSlope(map, collision, cur_x, cur_y) : std::nullopt;
  const bool on_slope =
    cur_slope.has_value() &&
    std::abs(cur_y - cur_slope->surface_y) <= kEnemySlopeFollowMarginPx;
  const bool on_flat_floor =
    grounded && !on_slope && HasEnemyFloor3Point(map, collision, cur_x, cur_y);

  // On slopes, skip the bottom y-1 wall probe (matching player hilltop logic)
  // so traversing a slope over a 0x4000 crest does not snag on the hilltop.
  // On flat ground, probe wall (x +/- 10), single-point ledge floor (x +/- 8,
  // y), and uphill slope above feet (x +/- 4, y - 4) per START.EXE 0x6c02.
  const int wall_probe_x = cur_x + dir * kEnemyHalfWidthPx;
  if (
    CheckWallCollision(
      map,
      collision,
      wall_probe_x,
      cur_y,
      kEnemyHeightPx,
      /*skip_bottom_probe=*/on_slope
    )
  ) {
    result.hit_wall = true;
    if (ledge_policy != LedgePolicy::kStopAtLedge) {
      facing = -dir;
    } else {
      blocked = true;
    }
  } else if (on_flat_floor) {
    if (!collision
          .IsSolidFloorAt(map, cur_x + dir * kLedgeProbeAheadPx, cur_y)) {
      result.hit_ledge = true;
      if (ledge_policy == LedgePolicy::kLeapAtLedge) {
        body.vy_fp = kEnemyEdgeJumpVyFp;
        grounded = false;
        result.started_leap = true;
      } else if (ledge_policy == LedgePolicy::kTurnAtLedge) {
        facing = -dir;
      } else {
        blocked = true;
      }
    } else if (
      collision
        .SlopeAt(
          map,
          cur_x + dir * kSlopeProbeAheadPx,
          cur_y - kSlopeProbeAbovePx
        )
        .has_value()
    ) {
      result.hit_slope = true;
      if (ledge_policy != LedgePolicy::kStopAtLedge) {
        facing = -dir;
      } else {
        blocked = true;
      }
    }
  }

  const int move_dir = facing < 0 ? -1 : 1;
  const std::int32_t vx_fp = blocked ? 0 : move_dir * speed_fp;

  // When already traversing a slope, advance horizontally first and smoothly
  // follow the slope surface (or transition onto adjacent flat ground).
  if (grounded && on_slope) {
    const int next_wall_x = cur_x + move_dir * kEnemyHalfWidthPx;
    if (
      !blocked && !(result.hit_wall && CheckWallCollision(
                                         map,
                                         collision,
                                         next_wall_x,
                                         cur_y,
                                         kEnemyHeightPx,
                                         /*skip_bottom_probe=*/true
                                       ))
    ) {
      body.vx_fp = vx_fp;
      body.x_fp += vx_fp;
    } else {
      body.vx_fp = 0;
    }

    result.on_ground =
      FollowSlopeOrFlatGround(body, body.PixelX(), cur_y, map, collision);
    return result;
  }

  // Flat-ground and airborne vertical resolution (Code3:0x6867..0x692e).
  if (grounded) {
    if (HasEnemyFloor3Point(map, collision, cur_x, cur_y)) {
      body.y_fp = FixedFromPx(cur_y & kSnapFloorMask);
      body.vy_fp = 0;
      result.on_ground = true;
    } else {
      body.vy_fp = 0;
      result.on_ground = false;
    }
  } else {
    result.on_ground = StepVerticalEnemyBody(body, map, collision);
  }

  // Horizontal advance (Code3:0x6d80) in the resolved facing direction.
  if (blocked) {
    body.vx_fp = 0;
    return result;
  }

  const int next_wall_x = cur_x + move_dir * kEnemyHalfWidthPx;
  if (
    result.hit_wall && CheckWallCollision(
                         map,
                         collision,
                         next_wall_x,
                         body.PixelY(),
                         kEnemyHeightPx
                       )
  ) {
    body.vx_fp = 0;
    return result;
  }

  body.vx_fp = vx_fp;
  body.x_fp += vx_fp;
  return result;
}

void StepBoundedHorizontalPatrol(
  KinematicBody& body,
  int& facing,
  int home_x,
  int half_range_px,
  std::int32_t speed_fp,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  const int dir = facing < 0 ? -1 : 1;
  body.vx_fp = dir * speed_fp;

  const std::int32_t next_x_fp = body.x_fp + body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int cur_y = body.PixelY();
  const int wall_probe_x = next_x + dir * kEnemyHalfWidthPx;

  const bool hit_wall =
    CheckWallCollision(map, collision, wall_probe_x, cur_y, kEnemyHeightPx);
  const bool past_right = dir > 0 && next_x >= home_x + half_range_px;
  const bool past_left = dir < 0 && next_x <= home_x - half_range_px;

  if (hit_wall || past_right || past_left) {
    facing = -dir;
    body.vx_fp = facing * speed_fp;
    return;
  }

  body.x_fp = next_x_fp;
}

int AdvanceFlyingSineBob(int& sine_phase) noexcept {
  sine_phase = (sine_phase + kFlyingSinePhaseStep) & kFlyingSineMask;
  const double radians =
    (static_cast<double>(sine_phase) / static_cast<double>(kFlyingSinePeriod)) *
    kTwoPi;
  const int sample =
    static_cast<int>(std::lround(std::sin(radians) * kSineAmplitude8Bit));
  return sample >> kFlyingSineRightShift;
}

bool IsPlayerInAttackBand(
  int enemy_x,
  int enemy_y,
  int player_x,
  int player_y,
  int max_dx_px,
  int max_dy_px
) noexcept {
  return std::abs(player_x - enemy_x) <= max_dx_px &&
         std::abs(player_y - enemy_y) <= max_dy_px;
}

}  // namespace kellogg::world::enemies
