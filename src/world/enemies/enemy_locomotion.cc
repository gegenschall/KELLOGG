#include "world/enemies/enemy_locomotion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/tile_collision.h"

namespace kellogg::world::enemies {
namespace {

constexpr int kLedgeProbeAheadPx = 8;
constexpr int kSlopeProbeAheadPx = 4;
constexpr int kSlopeProbeAbovePx = 4;
constexpr int kEnemyCeilingProbePx = 25;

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

}  // namespace

bool StepVerticalEnemyBody(
  KinematicBody& body,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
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

  // Matches START.EXE Code3:0x682c..0x685f: if feet ever touch a slope tile,
  // hop upward so ground enemies never get trapped on sloped surfaces.
  if (collision.SlopeAt(map, cur_x, cur_y).has_value()) {
    body.vy_fp = kEnemyEdgeJumpVyFp;
    grounded = false;
  }

  // Matches START.EXE Code3:0x6c02..0x6d03: probe wall (x +/- 10), single-point
  // ledge floor at exact feet Y (x +/- 8, y), and uphill slope above feet
  // (x +/- 4, y - 4) before stepping.
  const int wall_probe_x = cur_x + dir * kEnemyHalfWidthPx;
  if (CheckWallCollision(map, collision, wall_probe_x, cur_y, kEnemyHeightPx)) {
    result.hit_wall = true;
    if (ledge_policy != LedgePolicy::kStopAtLedge) {
      facing = -dir;
    } else {
      blocked = true;
    }
  } else if (grounded) {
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

  // Vertical resolution (Code3:0x6867..0x692e).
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

  const int move_dir = facing < 0 ? -1 : 1;
  const std::int32_t vx_fp = move_dir * speed_fp;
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
