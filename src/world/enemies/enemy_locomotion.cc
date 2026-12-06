#include "world/enemies/enemy_locomotion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/tile_collision.h"

namespace kellogg::world::enemies {
namespace {

constexpr int kLedgeProbeAheadPx = 8;
constexpr int kLedgeProbeDepthPx = 4;
constexpr int kSlopeProbeLookaheadPx = 8;

constexpr int kFlyingSinePhaseStep = 32;
constexpr int kFlyingSinePeriod = 1024;
constexpr int kFlyingSineMask = kFlyingSinePeriod - 1;
constexpr double kSineAmplitude8Bit = 127.0;
constexpr int kFlyingSineRightShift = 5;
constexpr double kTwoPi = 2.0 * std::numbers::pi;

[[nodiscard]] bool HasFloorAt(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y
) noexcept {
  std::optional<TileCoord> ignored_tile;
  return ProbeSolidFloor(map, collision, x, y, ignored_tile) ||
         collision.SlopeAt(map, x, y).has_value();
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
    std::optional<TileCoord> ignored_tile;
    if (
      CheckCeilingCollision(
        map,
        collision,
        cur_x,
        next_y,
        kEnemyHeightPx,
        /*check_bumpable_blocks=*/false,
        ignored_tile
      )
    ) {
      body.vy_fp = 0;
    } else {
      body.y_fp = next_y_fp;
    }

    return false;
  }

  std::optional<TileCoord> ignored_tile;
  if (ProbeSolidFloor(map, collision, cur_x, next_y, ignored_tile)) {
    const int snapped_y = next_y & kSnapFloorMask;
    body.y_fp = FixedFromPx(snapped_y);
    body.vy_fp = 0;
    return true;
  }

  if (
    const auto slope = collision.SlopeAt(map, cur_x, next_y);
    slope.has_value() && next_y >= slope->surface_y
  ) {
    body.y_fp = FixedFromPx(slope->surface_y);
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
  body.vx_fp = dir * speed_fp;

  // Check wall ahead before committing horizontal move.
  const std::int32_t next_x_fp = body.x_fp + body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int cur_y = body.PixelY();
  const int wall_probe_x = next_x + dir * kEnemyHalfWidthPx;

  if (CheckWallCollision(map, collision, wall_probe_x, cur_y, kEnemyHeightPx)) {
    result.hit_wall = true;
    body.vx_fp = 0;
    if (ledge_policy != LedgePolicy::kStopAtLedge) {
      facing = -dir;
    }
  } else if (
    was_on_ground &&
    collision.SlopeAt(map, next_x + dir * kSlopeProbeLookaheadPx, cur_y)
      .has_value()
  ) {
    // Regular walkers turn around at slopes (06-enemies-and-bosses.md).
    result.hit_slope = true;
    body.vx_fp = 0;
    if (ledge_policy != LedgePolicy::kStopAtLedge) {
      facing = -dir;
    }
  } else if (
    was_on_ground && !HasFloorAt(
                       map,
                       collision,
                       next_x + dir * kLedgeProbeAheadPx,
                       cur_y + kLedgeProbeDepthPx
                     )
  ) {
    result.hit_ledge = true;
    if (ledge_policy == LedgePolicy::kLeapAtLedge) {
      body.x_fp = next_x_fp;
      body.vy_fp = kEnemyEdgeJumpVyFp;
      result.started_leap = true;
    } else if (ledge_policy == LedgePolicy::kTurnAtLedge) {
      body.vx_fp = 0;
      facing = -dir;
    } else {
      body.vx_fp = 0;
    }
  } else {
    body.x_fp = next_x_fp;
  }

  result.on_ground = StepVerticalEnemyBody(body, map, collision);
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
