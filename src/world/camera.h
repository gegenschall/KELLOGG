#ifndef KELLOGG_WORLD_CAMERA_H_
#define KELLOGG_WORLD_CAMERA_H_

#include "assets/level.h"
#include "engine/framebuffer.h"
#include "world/kinematic_body.h"

namespace kellogg::world {

inline constexpr int kPlayfieldWidth = engine::kLogicalWidth;
inline constexpr int kPlayfieldHeight = engine::kPlayfieldHeight;

// Camera culling and spawn hysteresis margins matching START.EXE
// (Code3:0xb676..0xb6b6 culls outside [CamX-128..CamX+448,
// CamY-128..CamY+304]).
inline constexpr int kCameraCullMarginPx = 128;
inline constexpr int kCameraSpawnMarginPx = 64;
static_assert(kCameraSpawnMarginPx < kCameraCullMarginPx);

struct CameraState {
  int x = 0;
  int y = 0;
  int look_down_offset = 0;
};

[[nodiscard]] constexpr Box CameraCullRect(const CameraState& camera) noexcept {
  return {
    .left = camera.x - kCameraCullMarginPx,
    .top = camera.y - kCameraCullMarginPx,
    .right = camera.x + kPlayfieldWidth + kCameraCullMarginPx,
    .bottom = camera.y + kPlayfieldHeight + kCameraCullMarginPx,
  };
}

[[nodiscard]] constexpr Box CameraSpawnRect(
  const CameraState& camera
) noexcept {
  return {
    .left = camera.x - kCameraSpawnMarginPx,
    .top = camera.y - kCameraSpawnMarginPx,
    .right = camera.x + kPlayfieldWidth + kCameraSpawnMarginPx,
    .bottom = camera.y + kPlayfieldHeight + kCameraSpawnMarginPx,
  };
}

[[nodiscard]] constexpr bool PointInBox(int x, int y, const Box& box) noexcept {
  return x >= box.left && x <= box.right && y >= box.top && y <= box.bottom;
}

void SnapCameraToPoint(
  CameraState& camera,
  int target_x,
  int target_y,
  const assets::TileMap& map
) noexcept;

void UpdateCamera(
  CameraState& camera,
  int target_x,
  int target_y,
  bool want_look_down,
  bool locked,
  const assets::TileMap& map
) noexcept;

}  // namespace kellogg::world

#endif
