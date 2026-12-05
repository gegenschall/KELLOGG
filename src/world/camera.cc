#include "world/camera.h"

#include <algorithm>

#include "assets/ico.h"
#include "assets/level.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kHalfDivisor = 2;
constexpr int kLookDownMaxPanPx = 32;
constexpr int kLookDownPanStepPx = 2;
constexpr int kCameraDeadzoneLeft = 129;
constexpr int kCameraDeadzoneRight = 191;
constexpr int kCameraDeadzoneTop = 89;
constexpr int kCameraDeadzoneBottom = 151;
constexpr int kCameraMaxStepPx = 4;

int ClampAxis(int value, int max_value) noexcept {
  return std::clamp(value, 0, std::max(0, max_value));
}

}  // namespace

void SnapCameraToPoint(
  CameraState& camera,
  int target_x,
  int target_y,
  const assets::TileMap& map
) noexcept {
  const int max_cam_x = static_cast<int>(map.width) * kTilePx - kPlayfieldWidth;
  const int max_cam_y =
    static_cast<int>(map.height) * kTilePx - kPlayfieldHeight;
  camera.x = ClampAxis(target_x - (kPlayfieldWidth / kHalfDivisor), max_cam_x);
  camera.y = ClampAxis(target_y - (kPlayfieldHeight / kHalfDivisor), max_cam_y);
  camera.look_down_offset = 0;
}

void UpdateCamera(
  CameraState& camera,
  int target_x,
  int target_y,
  bool want_look_down,
  bool locked,
  const assets::TileMap& map
) noexcept {
  if (locked) {
    return;
  }

  const int target_look_down = want_look_down ? kLookDownMaxPanPx : 0;
  if (camera.look_down_offset < target_look_down) {
    camera.look_down_offset =
      std::min(camera.look_down_offset + kLookDownPanStepPx, target_look_down);
  } else if (camera.look_down_offset > target_look_down) {
    camera.look_down_offset =
      std::max(camera.look_down_offset - kLookDownPanStepPx, target_look_down);
  }

  const int screen_x = target_x - camera.x;
  const int screen_y = target_y - (camera.y - camera.look_down_offset);

  int dx = 0;
  if (screen_x < kCameraDeadzoneLeft) {
    dx = screen_x - kCameraDeadzoneLeft;
  } else if (screen_x > kCameraDeadzoneRight) {
    dx = screen_x - kCameraDeadzoneRight;
  }

  int dy = 0;
  if (screen_y < kCameraDeadzoneTop) {
    dy = screen_y - kCameraDeadzoneTop;
  } else if (screen_y > kCameraDeadzoneBottom) {
    dy = screen_y - kCameraDeadzoneBottom;
  }

  dx = std::clamp(dx, -kCameraMaxStepPx, kCameraMaxStepPx);
  dy = std::clamp(dy, -kCameraMaxStepPx, kCameraMaxStepPx);

  const int max_cam_x = static_cast<int>(map.width) * kTilePx - kPlayfieldWidth;
  const int max_cam_y =
    static_cast<int>(map.height) * kTilePx - kPlayfieldHeight;

  camera.x = ClampAxis(camera.x + dx, max_cam_x);
  camera.y = ClampAxis(camera.y + dy, max_cam_y);
}

}  // namespace kellogg::world
