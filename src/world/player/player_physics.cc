#include <algorithm>
#include <cstdint>
#include <optional>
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

namespace kellogg::world::detail {
namespace {

constexpr int kSlopeProbeSnapMargin = 10;
constexpr int kDownhillSlopeSnapPx = 2;
constexpr int kStandardDamageHp = 2;

void LandAtY(PlayerState& player, int world_y, int slope_state = 0) noexcept {
  player.body.y_fp = FixedFromPx(world_y);
  player.body.vy_fp = 0;
  player.hint_armed = true;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->riding_platform_id.reset();
    g->slope_state = slope_state;
    return;
  }

  GroundedMode next{};
  next.slope_state = slope_state;
  next.sprinting = player.IsSprinting();
  player.mode = next;
}

bool StepVerticalCollision(
  WorldStepContext& ctx,
  const engine::InputState& input,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  WorldFeedback& feedback = ctx.feedback;

  const CharacterTraits& traits = TraitsForCharacter(player.character);
  const std::int32_t prev_y_fp = player.body.y_fp;
  const std::int32_t next_y_fp = player.body.y_fp + player.body.vy_fp;
  const int next_x = player.body.PixelX();
  const int next_y = PxFromFixed(next_y_fp);

  if (player.body.vy_fp < 0) {
    if (
      traits.can_climb && input.up &&
      CanGrabClimbable(map, collision, next_x, next_y - traits.standing_height)
    ) {
      player.body.y_fp = next_y_fp;
      player.body.vx_fp = 0;
      player.body.vy_fp = 0;
      player.mode = HangingMode{};
      return true;
    }

    if (
      CheckCeilingCollision(
        map,
        collision,
        next_x,
        next_y,
        player.CurrentHeight(),
        true,
        events.head_bumped_tile
      )
    ) {
      player.body.vy_fp = 0;
    } else {
      player.body.y_fp = next_y_fp;
    }

    return false;
  }

  player.body.y_fp = next_y_fp;
  const int cur_y = player.body.PixelY();
  const int prev_y = PxFromFixed(prev_y_fp);
  const bool was_grounded = player.IsGrounded();

  if (player.IsFalling()) {
    const std::uint16_t foot_tile =
      collision.TileIndexAtPixel(map, next_x, cur_y);
    if (
      collision.IsSpikeTile(foot_tile) &&
      ApplyPlayerDamage(player, kStandardDamageHp, next_x, feedback)
    ) {
      return true;
    }
  }

  if (player.RidingPlatformId().has_value()) {
    return false;
  }

  const auto slope = ProbeSlope(map, collision, next_x, cur_y);
  if (
    slope.has_value() && cur_y >= slope->surface_y &&
    (was_grounded || prev_y <= slope->surface_y + kSlopeProbeSnapMargin)
  ) {
    LandAtY(player, slope->surface_y, slope->dir);
  } else if (
    ProbeSolidFloor(map, collision, next_x, cur_y, events.stood_on_tile)
  ) {
    const int snapped_y = cur_y & kSnapFloorMask;
    if (was_grounded || prev_y <= snapped_y + assets::kTileHalfPx) {
      LandAtY(player, snapped_y, 0);
    }
  } else {
    const auto below_slope =
      was_grounded
        ? ProbeSlope(map, collision, next_x, cur_y + assets::kTileHalfPx)
        : std::nullopt;
    if (
      below_slope.has_value() &&
      below_slope->surface_y <= cur_y + kSlopeProbeSnapMargin
    ) {
      LandAtY(player, below_slope->surface_y, below_slope->dir);
    } else if (was_grounded) {
      StartPlayerFall(player);
    }
  }

  return false;
}

void ResolveWaterInteraction(WorldStepContext& ctx, int water_y) noexcept {
  PlayerState& player = ctx.player;
  if (player.body.vy_fp < 0) {
    return;
  }

  WorldFeedback& feedback = ctx.feedback;
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  const int surface_y = water_y + traits.water_offset;
  if (player.body.PixelY() < surface_y) {
    return;
  }

  switch (traits.water_policy) {
    case WaterPolicy::kSwim:
      player.body.vy_fp = std::min(player.body.vy_fp, kSmacksDiveVy);
      player.mode = SwimmingMode{};
      feedback.Emit(WorldEvent::kWaterSplash);
      break;

    case WaterPolicy::kFloat:
      LandAtY(player, surface_y);
      break;

    case WaterPolicy::kDamage:
      // Matches START.EXE 1010:52ee..5309 -> 1010:56da: apply hurt damage if
      // vulnerable, then always launch with full jump impulse when still alive.
      ApplyPlayerDamage(
        player,
        kStandardDamageHp,
        player.body.PixelX() + player.facing,
        feedback
      );
      if (!player.IsDying()) {
        LaunchPlayerSpring(player, kPlayerJumpVy, false);
        feedback.Emit(WorldEvent::kJump);
      }

      break;
  }
}

}  // namespace

void StepKinematicsAndWorld(
  WorldStepContext& ctx,
  const engine::InputState& input,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  const std::int32_t prev_x_fp = player.body.x_fp;
  const std::int32_t prev_y_fp = player.body.y_fp;
  const int prev_slope = player.SlopeState();

  // Matches START.EXE 1010:6537: skip the bottom (y - 1) wall probe while
  // standing on a slope so walking up onto a 0x4000-walled hilltop tile does
  // not snag at the crest.
  MoveHorizontalWithWalls(
    player.body,
    kPlayerHalfWidth,
    player.CurrentHeight(),
    map,
    collision,
    prev_slope != 0
  );

  // Matches START.EXE 1010:6350: press feet down by 2 px when descending a
  // slope so the player stays glued onto lower slope / flat bottom tiles.
  const bool moving_downhill = (prev_slope > 0 && player.body.vx_fp < 0) ||
                               (prev_slope < 0 && player.body.vx_fp > 0);
  if (moving_downhill) {
    player.body.y_fp += FixedFromPx(kDownhillSlopeSnapPx);
  }

  if (std::holds_alternative<GlidingMode>(player.mode)) {
    player.body.vy_fp =
      std::min(player.body.vy_fp + kToucanGlideGravity, kToucanGlideMaxVy);
  } else if (auto* air = std::get_if<AirborneMode>(&player.mode)) {
    player.body.vy_fp =
      std::min(player.body.vy_fp + kPlayerGravity, kPlayerMaxFallVy);
    if (player.body.vy_fp > 0) {
      ++air->air_frames;
      air->uninterruptible_spring = false;
    }
  }

  if (StepVerticalCollision(ctx, input, events)) {
    return;
  }

  // Matches START.EXE 1010:64c0: if climbing a slope pushed the player's head
  // into a ceiling, revert the step and stop horizontal motion.
  if (player.SlopeState() != 0 && player.body.y_fp < prev_y_fp) {
    std::optional<TileCoord> slope_ceiling_tile;
    if (
      CheckCeilingCollision(
        map,
        collision,
        player.body.PixelX(),
        player.body.PixelY(),
        player.CurrentHeight(),
        false,
        slope_ceiling_tile
      )
    ) {
      player.body.x_fp = prev_x_fp;
      player.body.y_fp = prev_y_fp;
      player.body.vx_fp = 0;
    }
  }

  if (ctx.env.water_world_y.has_value()) {
    ResolveWaterInteraction(ctx, *ctx.env.water_world_y);
  }
}

}  // namespace kellogg::world::detail
