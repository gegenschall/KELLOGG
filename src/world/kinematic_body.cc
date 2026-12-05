#include "world/kinematic_body.h"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/tile_collision.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kTileHalfPx = kTilePx / 2;
constexpr int kWallProbeBottomOffset = 1;
constexpr int kWallProbeMidOffset = 17;
constexpr int kWallProbeTopOffset = 33;
constexpr int kWallTopProbeMinHeight = 32;

}  // namespace

Box SpriteWorldBox(
  const assets::SpriteFrame* frame,
  int x,
  int y,
  int fallback_w,
  int fallback_h
) noexcept {
  if (frame == nullptr) {
    return {x, y, x + fallback_w, y + fallback_h};
  }

  const int left = x - static_cast<int>(frame->origin_x);
  const int top = y - static_cast<int>(frame->origin_y);
  return {
    .left = left,
    .top = top,
    .right = left + static_cast<int>(frame->width),
    .bottom = top + static_cast<int>(frame->height),
  };
}

void AccelerateHorizontal(
  std::int32_t& vx_fp,
  int& facing,
  bool move_left,
  bool move_right,
  std::int32_t accel,
  std::int32_t decel,
  std::int32_t max_vx
) noexcept {
  if (move_left && !move_right) {
    facing = -1;
    if (vx_fp > -max_vx) {
      vx_fp = std::max(vx_fp - accel, -max_vx);
    } else {
      vx_fp = std::min(vx_fp + decel, -max_vx);
    }
  } else if (move_right && !move_left) {
    facing = 1;
    if (vx_fp < max_vx) {
      vx_fp = std::min(vx_fp + accel, max_vx);
    } else {
      vx_fp = std::max(vx_fp - decel, max_vx);
    }
  } else if (vx_fp > 0) {
    vx_fp = std::max(0, vx_fp - decel);
  } else if (vx_fp < 0) {
    vx_fp = std::min(0, vx_fp + decel);
  }
}

bool CheckWallCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height
) noexcept {
  if (collision.IsWallAt(map, x, y - kWallProbeBottomOffset)) {
    return true;
  }

  if (collision.IsWallAt(map, x, y - kWallProbeMidOffset)) {
    return true;
  }

  if (
    height > kWallTopProbeMinHeight &&
    collision.IsWallAt(map, x, y - kWallProbeTopOffset)
  ) {
    return true;
  }

  return false;
}

bool CheckCeilingCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height,
  std::optional<TileCoord>& bumped_tile
) noexcept {
  const int head_y = y - height;
  for (const int probe_x : {x - kFootProbeHalfSpan, x + kFootProbeHalfSpan}) {
    if (collision.IsCeilingAt(map, probe_x, head_y)) {
      if (probe_x >= 0 && head_y >= 0) {
        bumped_tile = TileCoord{probe_x / kTilePx, head_y / kTilePx};
      }

      return true;
    }

    const std::uint16_t tile_id =
      collision.TileIndexAtPixel(map, probe_x, head_y);
    if (
      TileCollision::IsHintBlockTile(tile_id) ||
      TileCollision::IsHiddenBlockTile(tile_id)
    ) {
      if (probe_x >= 0 && head_y >= 0) {
        bumped_tile = TileCoord{probe_x / kTilePx, head_y / kTilePx};
      }

      return true;
    }
  }

  return false;
}

std::optional<int> ProbeSlopeY(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y
) noexcept {
  if (const auto s = collision.SlopeSurfaceYAt(map, x, y); s.has_value()) {
    return s;
  }

  if (
    const auto s = collision.SlopeSurfaceYAt(map, x, y + kTileHalfPx);
    s.has_value()
  ) {
    return s;
  }

  if (
    const auto s = collision.SlopeSurfaceYAt(map, x, y - kTileHalfPx);
    s.has_value()
  ) {
    return s;
  }

  return std::nullopt;
}

bool ProbeSolidFloor(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  std::optional<TileCoord>& stood_tile
) noexcept {
  for (const int probe_x : {x - kFootProbeHalfSpan, x + kFootProbeHalfSpan}) {
    if (collision.IsSolidFloorAt(map, probe_x, y)) {
      if (probe_x >= 0 && y >= 0) {
        stood_tile = TileCoord{probe_x / kTilePx, y / kTilePx};
      }

      return true;
    }
  }

  return false;
}

bool CanGrabClimbable(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int head_y
) noexcept {
  return collision.IsClimbableAt(map, x, head_y) ||
         collision.IsClimbableAt(map, x, head_y + kTileHalfPx);
}

bool MoveHorizontalWithWalls(
  KinematicBody& body,
  int half_width,
  int height,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (body.vx_fp == 0) {
    return false;
  }

  const std::int32_t next_x_fp = body.x_fp + body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int probe_x = next_x + (body.vx_fp > 0 ? half_width : -half_width);
  if (!CheckWallCollision(map, collision, probe_x, body.PixelY(), height)) {
    body.x_fp = next_x_fp;
    return false;
  }

  body.vx_fp = 0;
  return true;
}

void StepBouncingBody(
  KinematicBody& body,
  std::int32_t gravity_fp,
  std::int32_t max_vy_fp,
  std::int32_t min_bounce_vy_fp,
  int bounce_divisor,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  body.vy_fp = std::min(body.vy_fp + gravity_fp, max_vy_fp);

  const std::int32_t next_x_fp = body.x_fp + body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int cur_y = body.PixelY();
  if (collision.IsWallAt(map, next_x, cur_y)) {
    body.vx_fp = -body.vx_fp;
  } else {
    body.x_fp = next_x_fp;
  }

  const std::int32_t next_y_fp = body.y_fp + body.vy_fp;
  const int next_y = PxFromFixed(next_y_fp);
  const int cur_x = body.PixelX();
  if (body.vy_fp > 0 && collision.IsSolidFloorAt(map, cur_x, next_y)) {
    if (body.vy_fp > min_bounce_vy_fp) {
      body.vy_fp = -(body.vy_fp / bounce_divisor);
      body.vx_fp /= bounce_divisor;
    } else {
      body.vy_fp = 0;
      body.vx_fp = 0;
    }
  } else {
    body.y_fp = next_y_fp;
  }
}

}  // namespace kellogg::world
