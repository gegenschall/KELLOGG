#ifndef KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_
#define KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_

#include <optional>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

struct PlayerStepEvents {
  bool spawn_bubble = false;
  bool death_finished = false;
  bool exit_door_finished = false;
  std::optional<TileCoord> head_bumped_tile;
  std::optional<TileCoord> stood_on_tile;
};

PlayerStepEvents StepPlayerController(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  WorldFeedback& feedback
) noexcept;

}  // namespace kellogg::world

#endif
