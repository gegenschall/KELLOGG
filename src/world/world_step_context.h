#ifndef KELLOGG_WORLD_WORLD_STEP_CONTEXT_H_
#define KELLOGG_WORLD_WORLD_STEP_CONTEXT_H_

#include <optional>

#include "assets/level.h"
#include "world/camera.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"

namespace kellogg::world {

// Read-only per-tick level environment passed to world subsystems.
struct WorldEnv {
  const assets::TileMap& map;
  const TileCollision& collision;
  const CameraState& camera;
  std::optional<int> water_world_y;
};

// Non-owning per-tick simulation context shared by world subsystems.
// Subsystems that mutate the tilemap (such as TileEffects) accept a mutable
// assets::TileMap& explicitly alongside this context instead of casting away
// const on env.map.
struct WorldStepContext {
  WorldEnv env;
  PlayerState& player;
  LevelInventory& inventory;
  WorldFeedback& feedback;
};

}  // namespace kellogg::world

#endif
