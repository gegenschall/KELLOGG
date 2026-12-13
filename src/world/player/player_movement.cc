#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <variant>

#include "assets/ico.h"
#include "assets/level.h"
#include "engine/input_state.h"
#include "world/kinematic_body.h"
#include "world/player/player_controller.h"
#include "world/player/player_internal.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr int kJumpHeadroomMargin = 10;
constexpr std::int32_t kTonySprintAnimThreshold = 0x00028000;  // 2.5 px/f
constexpr int kGroundJumpBufferFrames = 14;
constexpr std::int32_t kDeathGravity = 0x00000800;  // 0.03125 px/f^2
constexpr std::int32_t kDeathMaxFallVy = 0x00030000;
constexpr std::int32_t kDeathSparkleGravity = 0x00000700;
constexpr std::int32_t kDeathSparkleMaxFallVy = 0x00020000;
constexpr int kHintProbeOffsetY = 48;

void TryJumpLiftoff(WorldStepContext& ctx) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  WorldFeedback& feedback = ctx.feedback;

  const int head_check_y =
    player.body.PixelY() -
    TraitsForCharacter(player.character).standing_height - kJumpHeadroomMargin;
  const bool blocked_above = collision.IsCeilingAt(
                               map,
                               player.body.PixelX() - kFootProbeHalfSpan,
                               head_check_y
                             ) ||
                             collision.IsCeilingAt(
                               map,
                               player.body.PixelX() + kFootProbeHalfSpan,
                               head_check_y
                             );
  if (blocked_above) {
    return;
  }

  const bool keep_sprint = player.IsSprinting();
  player.body.vy_fp = kPlayerJumpVy;
  player.jump_held_frames = detail::kCoyoteJumpBufferFrames;
  player.mode = AirborneMode{
    .jumped_since_grounded = true,
    .sprinting = keep_sprint,
    .uninterruptible_spring = false,
    .air_frames = 0,
  };
  feedback.Emit(WorldEvent::kJump);
}

void StepExitingDoorMode(
  ExitingDoorMode& exit_door,
  PlayerStepEvents& events
) noexcept {
  if (exit_door.timer > 0) {
    --exit_door.timer;
  }

  if (exit_door.timer <= 0) {
    events.exit_door_finished = true;
  }
}

void StepDyingMode(
  PlayerState& player,
  DyingMode& dying,
  PlayerStepEvents& events
) noexcept {
  player.body.vy_fp =
    std::min(player.body.vy_fp + kDeathGravity, kDeathMaxFallVy);
  player.body.x_fp += player.body.vx_fp;
  player.body.y_fp += player.body.vy_fp;

  if (dying.sparkle_active) {
    dying.sparkle_body.vy_fp = std::min(
      dying.sparkle_body.vy_fp + kDeathSparkleGravity,
      kDeathSparkleMaxFallVy
    );
    dying.sparkle_body.x_fp += dying.sparkle_body.vx_fp;
    dying.sparkle_body.y_fp += dying.sparkle_body.vy_fp;
  }

  if (dying.timer > 0) {
    --dying.timer;
  }

  if (dying.timer <= 0) {
    events.death_finished = true;
  }
}

void StepGroundedMode(
  WorldStepContext& ctx,
  const engine::InputState& input,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  auto* g = std::get_if<GroundedMode>(&player.mode);
  if (g == nullptr) {
    return;
  }

  player.hint_armed = true;

  g->ducking = input.down && !input.left && !input.right;
  if (g->ducking) {
    if (g->look_down_frames < kLookDownHoldFrames) {
      ++g->look_down_frames;
    }
  } else {
    g->look_down_frames = 0;
  }

  if (
    traits.can_climb && input.down && input.confirm_pressed &&
    collision.IsClimbableAt(map, player.body.PixelX(), player.body.PixelY() + 1)
  ) {
    player.mode = ClimbingMode{.timer = detail::kCocoClimbFrames, .dir = -1};
    return;
  }

  const bool want_sprint = traits.can_sprint && input.special;
  const std::int32_t max_vx =
    want_sprint ? kTonySprintMaxVx : kPlayerNormalMaxVx;
  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    !g->ducking && input.left,
    !g->ducking && input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    max_vx
  );

  g->sprinting =
    traits.can_sprint && std::abs(player.body.vx_fp) > kTonySprintAnimThreshold;
  if (player.body.vx_fp == 0 && !g->ducking) {
    ++g->idle_frames;
  } else {
    g->idle_frames = 0;
  }

  if (
    player.jump_held_frames > 0 &&
    player.jump_held_frames < kGroundJumpBufferFrames
  ) {
    TryJumpLiftoff(ctx);
  }

  detail::StepKinematicsAndWorld(ctx, input, events);
}

void StepAirborneMode(
  WorldStepContext& ctx,
  const engine::InputState& input,
  bool jump_down,
  bool jump_pressed,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  auto* air = std::get_if<AirborneMode>(&player.mode);
  if (air == nullptr) {
    return;
  }

  const bool want_sprint = traits.can_sprint && input.special && air->sprinting;
  const std::int32_t max_vx =
    want_sprint ? kTonySprintMaxVx : kPlayerNormalMaxVx;
  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    input.left,
    input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    max_vx
  );

  air->sprinting =
    traits.can_sprint && std::abs(player.body.vx_fp) > kTonySprintAnimThreshold;
  const bool can_coyote =
    !air->jumped_since_grounded && player.body.vy_fp >= 0 &&
    air->air_frames > 0 && air->air_frames <= detail::kCoyoteFrames &&
    player.jump_held_frames > 0 &&
    player.jump_held_frames < detail::kCoyoteJumpBufferFrames;
  if (can_coyote) {
    TryJumpLiftoff(ctx);
    air = std::get_if<AirborneMode>(&player.mode);
  }

  if (
    air != nullptr && !air->uninterruptible_spring && !jump_down &&
    player.body.vy_fp < kPlayerJumpReleaseClampVy
  ) {
    player.body.vy_fp = kPlayerJumpReleaseClampVy;
  }

  detail::TryStartToucanFlight(ctx, jump_pressed);

  detail::StepKinematicsAndWorld(ctx, input, events);
}

void StepGlidingMode(
  WorldStepContext& ctx,
  const engine::InputState& input,
  bool jump_pressed,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    input.left,
    input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    kPlayerNormalMaxVx
  );

  detail::StepToucanGlideControl(ctx, input, jump_pressed);

  detail::StepKinematicsAndWorld(ctx, input, events);
}

void ProbeHintBlock(WorldStepContext& ctx, PlayerStepEvents& events) noexcept {
  PlayerState& player = ctx.player;
  const bool rising = (std::holds_alternative<AirborneMode>(player.mode) ||
                        std::holds_alternative<GlidingMode>(player.mode)) &&
                      player.body.vy_fp < 0;
  if (!player.hint_armed || !rising) {
    return;
  }

  const int probe_x = player.body.PixelX();
  const int probe_y = player.body.PixelY() - kHintProbeOffsetY;
  if (probe_x < 0 || probe_y < 0) {
    return;
  }

  const std::uint16_t tile_id =
    ctx.env.collision.TileIndexAtPixel(ctx.env.map, probe_x, probe_y);
  if (!TileCollision::IsHintBlockTile(tile_id)) {
    return;
  }

  player.hint_armed = false;
  const int tx = probe_x / assets::kTilePx;
  const int ty = probe_y / assets::kTilePx;
  const std::uint8_t trigger_id =
    ctx.env.collision.ReadMeta5(ctx.env.map, tx, ty);
  if (trigger_id != 0U) {
    events.hint_trigger_id = trigger_id;
  }
}

}  // namespace

PlayerStepEvents StepPlayerController(
  WorldStepContext& ctx,
  const engine::InputState& input
) noexcept {
  PlayerState& player = ctx.player;
  PlayerStepEvents events{};
  ++player.anim_tick;

  if (auto* exit_door = std::get_if<ExitingDoorMode>(&player.mode)) {
    StepExitingDoorMode(*exit_door, events);
    return events;
  }

  if (auto* dying = std::get_if<DyingMode>(&player.mode)) {
    StepDyingMode(player, *dying, events);
    return events;
  }

  // Matches START.EXE 1010:50d0 -> 1010:88a2: probe '?' hint block before
  // advancing movement while armed and rising.
  ProbeHintBlock(ctx, events);

  if (player.invuln_timer > 0) {
    --player.invuln_timer;
    if (player.invuln_timer == 0) {
      player.milk_invincible = false;
    }
  }

  const bool jump_down = input.confirm || input.up;
  const bool jump_pressed = input.confirm_pressed || input.up_pressed;
  if (jump_down) {
    ++player.jump_held_frames;
  } else {
    player.jump_held_frames = 0;
  }

  // Visit a stack copy of the active mode tag so mode transitions inside any
  // handler never invalidate a variant reference.
  const MoveMode active_mode = player.mode;
  std::visit(
    Overloaded{
      [&](const ExitingDoorMode&) noexcept {},
      [&](const DyingMode&) noexcept {},
      [&](const ClimbingMode&) noexcept { detail::StepClimbingMode(ctx); },
      [&](const HangingMode&) noexcept { detail::StepHangingMode(ctx, input); },
      [&](const SwimmingMode&) noexcept {
        if (ctx.env.water_world_y.has_value()) {
          detail::StepSwimmingMode(
            ctx,
            input,
            *ctx.env.water_world_y,
            jump_down,
            events
          );
          return;
        }

        player.mode = AirborneMode{};
        StepAirborneMode(ctx, input, jump_down, jump_pressed, events);
      },
      [&](const GroundedMode&) noexcept {
        StepGroundedMode(ctx, input, events);
      },
      [&](const AirborneMode&) noexcept {
        StepAirborneMode(ctx, input, jump_down, jump_pressed, events);
      },
      [&](const GlidingMode&) noexcept {
        StepGlidingMode(ctx, input, jump_pressed, events);
      },
    },
    active_mode
  );

  return events;
}

}  // namespace kellogg::world
