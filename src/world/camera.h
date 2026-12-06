#ifndef KELLOGG_WORLD_CAMERA_H_
#define KELLOGG_WORLD_CAMERA_H_

#include "assets/level.h"
#include "engine/framebuffer.h"

namespace kellogg::world {

inline constexpr int kPlayfieldWidth = engine::kLogicalWidth;
inline constexpr int kPlayfieldHeight = engine::kPlayfieldHeight;

struct CameraState {
  int x = 0;
  int y = 0;
  int look_down_offset = 0;
};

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
