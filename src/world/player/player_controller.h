#ifndef KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_
#define KELLOGG_WORLD_PLAYER_PLAYER_CONTROLLER_H_

#include <optional>

#include "engine/input_state.h"
#include "world/kinematic_body.h"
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
  const engine::InputState& input
) noexcept;

}  // namespace kellogg::world

#endif
