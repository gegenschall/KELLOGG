#ifndef KELLOGG_WORLD_KINEMATIC_BODY_H_
#define KELLOGG_WORLD_KINEMATIC_BODY_H_

#include <cstdint>
#include <optional>

#include "assets/level.h"
#include "world/tile_collision.h"

namespace kellogg::world {

// Fixed-point 16.16 representation used across all 70 Hz kinematics.
inline constexpr int kFpShift = 16;
inline constexpr std::int32_t kFpOne = 1 << kFpShift;
inline constexpr int kSnapFloorMask = ~7;
inline constexpr int kFootProbeHalfSpan = 5;

[[nodiscard]] constexpr std::int32_t FixedFromPx(int px) noexcept {
  return static_cast<std::int32_t>(
    static_cast<std::int64_t>(px) * static_cast<std::int64_t>(kFpOne)
  );
}

[[nodiscard]] constexpr int PxFromFixed(std::int32_t fp) noexcept {
  return fp >> kFpShift;
}

struct TileCoord {
  int tx = 0;
  int ty = 0;
};

struct Box {
  int left = 0;
  int top = 0;
  int right = 0;
  int bottom = 0;

  [[nodiscard]] constexpr int CenterX() const noexcept {
    return (left + right) / 2;
  }

  [[nodiscard]] constexpr int CenterY() const noexcept {
    return (top + bottom) / 2;
  }
};

[[nodiscard]] constexpr bool BoxesOverlap(const Box& a, const Box& b) noexcept {
  return a.left < b.right && a.right > b.left && a.top < b.bottom &&
         a.bottom > b.top;
}

// Reusable 16.16 fixed-point kinematic body shared by player, bouncing flakes,
// and future enemies/projectiles.
struct KinematicBody {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t vx_fp = 0;
  std::int32_t vy_fp = 0;

  [[nodiscard]] int PixelX() const noexcept {
    return PxFromFixed(x_fp);
  }

  [[nodiscard]] int PixelY() const noexcept {
    return PxFromFixed(y_fp);
  }

  [[nodiscard]] Box Hitbox(int half_width, int height) const noexcept {
    const int px = PixelX();
    const int py = PixelY();
    return {
      .left = px - half_width,
      .top = py - height,
      .right = px + half_width,
      .bottom = py,
    };
  }
};

// Accelerates `vx_fp` toward +/- `max_vx` when a direction is active, or
// decelerates toward zero otherwise.
void AccelerateHorizontal(
  std::int32_t& vx_fp,
  int& facing,
  bool move_left,
  bool move_right,
  std::int32_t accel,
  std::int32_t decel,
  std::int32_t max_vx
) noexcept;

// Wall side probes at y-1, y-17, and y-33 (when height > 32) matching
// 1010:6537. When standing on a slope, START.EXE skips the bottom y-1 probe so
// the player walks smoothly onto adjacent flat hilltop tiles flagged 0x4000.
[[nodiscard]] bool CheckWallCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height,
  bool skip_bottom_probe = false
) noexcept;

// Checks ceiling collision at (x +/- foot_span, y - height). Set
// `check_bumpable_blocks` to true only for the player so future hopping
// enemies do not trigger hidden or '?' hint blocks.
[[nodiscard]] bool CheckCeilingCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height,
  bool check_bumpable_blocks,
  std::optional<TileCoord>& bumped_tile
) noexcept;

[[nodiscard]] std::optional<SlopeHit> ProbeSlope(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y
) noexcept;

[[nodiscard]] bool ProbeSolidFloor(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  std::optional<TileCoord>& stood_tile
) noexcept;

[[nodiscard]] bool CanGrabClimbable(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int head_y
) noexcept;

// Moves `body` horizontally by `body.vx_fp`, zeroing `vx_fp` on wall contact.
// Returns true if blocked by a wall.
bool MoveHorizontalWithWalls(
  KinematicBody& body,
  int half_width,
  int height,
  const assets::TileMap& map,
  const TileCollision& collision,
  bool skip_bottom_probe = false
) noexcept;

// Steps a lightweight bouncing point body (bouncing flakes, arcing projectiles)
// under gravity with wall reversal and floor bounce damping.
void StepBouncingBody(
  KinematicBody& body,
  std::int32_t gravity_fp,
  std::int32_t max_vy_fp,
  std::int32_t min_bounce_vy_fp,
  int bounce_divisor,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

}  // namespace kellogg::world

#endif
