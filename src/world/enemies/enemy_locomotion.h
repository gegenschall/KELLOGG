#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_LOCOMOTION_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_LOCOMOTION_H_

#include <cstdint>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/tile_collision.h"

namespace kellogg::world::enemies {

// Shared enemy physics constants from START.EXE Code3 (06-enemies-and-bosses).
inline constexpr std::int32_t kEnemyGravityFp = 0x00001800;    // 0.09375 px/f^2
inline constexpr std::int32_t kEnemyMaxFallVyFp = 0x00040000;  // 4.0 px/f
inline constexpr std::int32_t kEnemyWalkSpeedFp = 0x00010000;  // 1.0 px/f
inline constexpr std::int32_t kEnemyEdgeJumpVyFp = -0x00020000;  // -2.0 px/f
inline constexpr std::int32_t kEnemyHopVyFp = -0x00040000;       // -4.0 px/f
inline constexpr std::int32_t kEnemyDashSpeedFp = 0x00016DB6;    // 1.4286 px/f

inline constexpr int kEnemyHalfWidthPx = 10;
inline constexpr int kEnemyHeightPx = 34;  // Probes y-1, y-17, y-33 (0x6df5)

enum class LedgePolicy : std::uint8_t {
  kTurnAtLedge,
  kLeapAtLedge,
  kStopAtLedge,
};

struct GroundStepResult {
  bool on_ground = false;
  bool hit_wall = false;
  bool hit_ledge = false;
  bool hit_slope = false;
  bool started_leap = false;
};

// Steps a gravity-bound ground enemy: applies gravity/vertical floor & ceiling
// resolution (never triggering player bumpable blocks) and moves horizontally
// at `speed_fp * facing`, handling walls (0x4000), slopes, and ledges per
// `ledge_policy`.
[[nodiscard]] GroundStepResult StepGroundWalker(
  KinematicBody& body,
  int& facing,
  bool was_on_ground,
  std::int32_t speed_fp,
  LedgePolicy ledge_policy,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

// Steps purely vertical gravity + ceiling + floor landing (used by Hopping
// Ant). Returns true if grounded after the step.
[[nodiscard]] bool StepVerticalEnemyBody(
  KinematicBody& body,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

// Patrols horizontally at `speed_fp` within [home_x - half_range,
// home_x + half_range], reversing facing at patrol limits or solid walls.
void StepBoundedHorizontalPatrol(
  KinematicBody& body,
  int& facing,
  int home_x,
  int half_range_px,
  std::int32_t speed_fp,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

// Advances the Flying Ant sine phase (+32 & 0x3FF, matching Code3:0x695a) and
// returns the signed vertical bob offset in pixels (sin * 127 >> 5, ~±4 px).
[[nodiscard]] int AdvanceFlyingSineBob(int& sine_phase) noexcept;

// Returns true when the player is roughly on the same vertical band and within
// horizontal range of an enemy (used by Lobber, Shooters, and Charger).
[[nodiscard]] bool IsPlayerInAttackBand(
  int enemy_x,
  int enemy_y,
  int player_x,
  int player_y,
  int max_dx_px,
  int max_dy_px
) noexcept;

}  // namespace kellogg::world::enemies

#endif
