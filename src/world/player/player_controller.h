#ifndef KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_
#define KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_

#include <optional>

#include "world/kinematic_body.h"
#include "world/world_input.h"
#include "world/world_step_context.h"

namespace kellogg::world {

struct PlayerStepEvents {
  bool spawn_bubble = false;
  bool death_finished = false;
  bool exit_door_finished = false;
  std::optional<TileCoord> head_bumped_tile;
  std::optional<TileCoord> stood_on_tile;
};

PlayerStepEvents StepPlayerController(
  WorldStepContext& ctx,
  const WorldInput& input
) noexcept;

}  // namespace kellogg::world

#endif
