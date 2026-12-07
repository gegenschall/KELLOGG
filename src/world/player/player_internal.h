#ifndef KELLOGG_WORLD_PLAYER_PLAYER_INTERNAL_H_
#define KELLOGG_WORLD_PLAYER_PLAYER_INTERNAL_H_

#include <cstdint>

#include "engine/input_state.h"
#include "world/player/player_controller.h"
#include "world/world_step_context.h"

namespace kellogg::world::detail {

inline constexpr int kCoyoteFrames = 9;
inline constexpr int kCoyoteJumpBufferFrames = 20;
inline constexpr int kCocoClimbFrames = 35;

inline constexpr std::int32_t kSmacksDiveVy = 0x0000A000;        // +0.625 px/f
inline constexpr std::int32_t kToucanGlideGravity = 0x00000400;  // 0.015625
inline constexpr std::int32_t kToucanGlideMaxVy = 0x00010000;    // +1.0 px/f

// Horizontal/vertical world kinematics, slope/spike collision, and water entry
// implemented in player_physics.cc.
void StepKinematicsAndWorld(
  WorldStepContext& ctx,
  const engine::InputState& input,
  PlayerStepEvents& events
) noexcept;

// Character-specific movement modes implemented in player_abilities.cc.
void StepClimbingMode(WorldStepContext& ctx) noexcept;

void StepHangingMode(
  WorldStepContext& ctx,
  const engine::InputState& input
) noexcept;

void StepSwimmingMode(
  WorldStepContext& ctx,
  const engine::InputState& input,
  int water_y,
  bool jump_down,
  PlayerStepEvents& events
) noexcept;

void TryStartToucanFlight(WorldStepContext& ctx, bool jump_pressed) noexcept;

void StepToucanGlideControl(
  WorldStepContext& ctx,
  const engine::InputState& input,
  bool jump_pressed
) noexcept;

}  // namespace kellogg::world::detail

#endif
