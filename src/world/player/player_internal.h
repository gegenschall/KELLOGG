#ifndef KELLOGG_WORLD_PLAYER_PLAYER_INTERNAL_H_
#define KELLOGG_WORLD_PLAYER_PLAYER_INTERNAL_H_

#include <cstdint>

#include "assets/level.h"
#include "world/player/player_controller.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world::detail {

inline constexpr int kCoyoteFrames = 9;
inline constexpr int kCoyoteJumpBufferFrames = 20;
inline constexpr int kCocoClimbFrames = 35;

inline constexpr std::int32_t kSmacksDiveVy = 0x0000A000;        // +0.625 px/f
inline constexpr std::int32_t kToucanGlideGravity = 0x00000400;  // 0.015625
inline constexpr std::int32_t kToucanGlideMaxVy = 0x00010000;    // +1.0 px/f

// Character-specific movement modes implemented in player_abilities.cc.
void StepClimbingMode(
  PlayerState& player,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

void StepHangingMode(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

void StepSwimmingMode(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  int water_y,
  bool jump_down,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept;

void TryStartToucanFlight(
  PlayerState& player,
  bool jump_pressed,
  WorldFeedback& feedback
) noexcept;

void StepToucanGlideControl(
  PlayerState& player,
  const WorldInput& input,
  bool jump_pressed,
  WorldFeedback& feedback
) noexcept;

}  // namespace kellogg::world::detail

#endif
