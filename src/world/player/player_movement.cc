#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <variant>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/player/player_controller.h"
#include "world/player/player_internal.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr int kJumpHeadroomMargin = 10;
constexpr std::int32_t kTonySprintAnimThreshold = 0x00028000;  // 2.5 px/f
constexpr int kGroundJumpBufferFrames = 14;
constexpr std::int32_t kDeathGravity = 0x00000800;  // 0.03125 px/f^2
constexpr int kSlopeProbeSnapMargin = 10;
constexpr int kDownhillSlopeSnapPx = 2;
constexpr int kStandardDamageHp = 2;

void LandAtY(PlayerState& player, int world_y, int slope_state = 0) noexcept {
  player.body.y_fp = FixedFromPx(world_y);
  player.body.vy_fp = 0;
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

bool TryJumpLiftoff(
  PlayerState& player,
  const assets::TileMap& map,
  const TileCollision& collision,
  WorldFeedback& feedback
) noexcept {
  const int head_check_y =
    player.PixelY() - player.StandingHeight() - kJumpHeadroomMargin;
  const bool blocked_above = collision.IsCeilingAt(
                               map,
                               player.PixelX() - kFootProbeHalfSpan,
                               head_check_y
                             ) ||
                             collision.IsCeilingAt(
                               map,
                               player.PixelX() + kFootProbeHalfSpan,
                               head_check_y
                             );
  if (blocked_above) {
    return false;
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
  return true;
}

bool StepVerticalCollision(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  const std::int32_t prev_y_fp = player.body.y_fp;
  const std::int32_t next_y_fp = player.body.y_fp + player.body.vy_fp;
  const int next_x = player.PixelX();
  const int next_y = PxFromFixed(next_y_fp);

  if (player.body.vy_fp < 0) {
    if (
      traits.can_climb && input.up &&
      CanGrabClimbable(map, collision, next_x, next_y - player.StandingHeight())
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
  const int cur_y = player.PixelY();
  const int prev_y = PxFromFixed(prev_y_fp);
  const bool was_grounded = player.IsGrounded();

  if (!was_grounded && player.body.vy_fp > 0) {
    const std::uint16_t foot_tile =
      collision.TileIndexAtPixel(map, next_x, cur_y);
    if (
      collision.IsSpikeTile(foot_tile) &&
      ApplyPlayerDamage(player, kStandardDamageHp, next_x, feedback)
    ) {
      return true;
    }
  }

  if (player.IsOnPlatform()) {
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

void ResolveWaterInteraction(
  PlayerState& player,
  int water_y,
  WorldFeedback& feedback
) noexcept {
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  const int surface_y = water_y + traits.water_offset;
  if (player.PixelY() < surface_y) {
    return;
  }

  switch (traits.water_policy) {
    case WaterPolicy::kSwim:
      player.body.vy_fp = std::min(player.body.vy_fp, detail::kSmacksDiveVy);
      player.mode = SwimmingMode{};
      feedback.Emit(WorldEvent::kWaterSplash);
      break;

    case WaterPolicy::kFloat:
      LandAtY(player, surface_y);
      break;

    case WaterPolicy::kDamage:
      player.body.y_fp = FixedFromPx(surface_y);
      if (!ApplyPlayerDamage(
            player,
            kStandardDamageHp,
            player.PixelX() + player.facing,
            feedback
          )) {
        player.body.vy_fp = kPlayerJumpVy;
        player.mode = AirborneMode{.jumped_since_grounded = true};
      }

      break;
  }
}

void StepKinematicsAndWorld(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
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
    player.body.vy_fp = std::min(
      player.body.vy_fp + detail::kToucanGlideGravity,
      detail::kToucanGlideMaxVy
    );
  } else if (auto* air = std::get_if<AirborneMode>(&player.mode)) {
    player.body.vy_fp =
      std::min(player.body.vy_fp + kPlayerGravity, kPlayerMaxFallVy);
    if (player.body.vy_fp > 0) {
      ++air->air_frames;
      air->uninterruptible_spring = false;
    }
  }

  if (StepVerticalCollision(player, input, map, collision, events, feedback)) {
    return;
  }

  // Matches START.EXE 1010:64c0: if climbing a slope pushed the player's head
  // into a ceiling, revert the step and stop horizontal motion.
  if (player.IsOnSlope() && player.body.y_fp < prev_y_fp) {
    std::optional<TileCoord> slope_ceiling_tile;
    if (
      CheckCeilingCollision(
        map,
        collision,
        player.PixelX(),
        player.PixelY(),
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

  if (water_world_y.has_value()) {
    ResolveWaterInteraction(player, *water_world_y, feedback);
  }
}

void StepGroundedMode(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
  const CharacterTraits& traits = TraitsForCharacter(player.character);
  auto* g = std::get_if<GroundedMode>(&player.mode);
  if (g == nullptr) {
    return;
  }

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
    collision.IsClimbableAt(map, player.PixelX(), player.PixelY() + 1)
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
    (void)TryJumpLiftoff(player, map, collision, feedback);
  }

  StepKinematicsAndWorld(
    player,
    input,
    map,
    collision,
    water_world_y,
    events,
    feedback
  );
}

void StepAirborneMode(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  bool jump_down,
  bool jump_pressed,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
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
    (void)TryJumpLiftoff(player, map, collision, feedback);
    air = std::get_if<AirborneMode>(&player.mode);
  }

  if (
    air != nullptr && !air->uninterruptible_spring && !jump_down &&
    player.body.vy_fp < kPlayerJumpReleaseClampVy
  ) {
    player.body.vy_fp = kPlayerJumpReleaseClampVy;
  }

  detail::TryStartToucanFlight(player, jump_pressed, feedback);

  StepKinematicsAndWorld(
    player,
    input,
    map,
    collision,
    water_world_y,
    events,
    feedback
  );
}

void StepGlidingMode(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  bool jump_pressed,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    input.left,
    input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    kPlayerNormalMaxVx
  );

  detail::StepToucanGlideControl(player, input, jump_pressed, feedback);

  StepKinematicsAndWorld(
    player,
    input,
    map,
    collision,
    water_world_y,
    events,
    feedback
  );
}

}  // namespace

PlayerStepEvents StepPlayerController(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  WorldFeedback& feedback
) noexcept {
  PlayerStepEvents events{};
  ++player.anim_tick;

  if (auto* exit_door = std::get_if<ExitingDoorMode>(&player.mode)) {
    if (exit_door->timer > 0) {
      --exit_door->timer;
    }

    if (exit_door->timer <= 0) {
      events.exit_door_finished = true;
    }

    return events;
  }

  if (auto* dying = std::get_if<DyingMode>(&player.mode)) {
    player.body.x_fp += player.body.vx_fp;
    player.body.y_fp += player.body.vy_fp;
    player.body.vy_fp =
      std::min(player.body.vy_fp + kDeathGravity, kPlayerMaxFallVy);
    if (dying->timer > 0) {
      --dying->timer;
    }

    if (dying->timer <= 0) {
      events.death_finished = true;
    }

    return events;
  }

  if (player.invuln_timer > 0) {
    --player.invuln_timer;
    if (player.invuln_timer == 0) {
      player.milk_invincible = false;
    }
  }

  if (player.platform_regrab_cooldown > 0) {
    --player.platform_regrab_cooldown;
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
      [&](const ClimbingMode&) noexcept {
        detail::StepClimbingMode(player, map, collision);
      },
      [&](const HangingMode&) noexcept {
        detail::StepHangingMode(player, input, map, collision);
      },
      [&](const SwimmingMode&) noexcept {
        if (water_world_y.has_value()) {
          detail::StepSwimmingMode(
            player,
            input,
            map,
            collision,
            *water_world_y,
            jump_down,
            events,
            feedback
          );
          return;
        }

        player.mode = AirborneMode{};
        StepAirborneMode(
          player,
          input,
          map,
          collision,
          water_world_y,
          jump_down,
          jump_pressed,
          events,
          feedback
        );
      },
      [&](const GroundedMode&) noexcept {
        StepGroundedMode(
          player,
          input,
          map,
          collision,
          water_world_y,
          events,
          feedback
        );
      },
      [&](const AirborneMode&) noexcept {
        StepAirborneMode(
          player,
          input,
          map,
          collision,
          water_world_y,
          jump_down,
          jump_pressed,
          events,
          feedback
        );
      },
      [&](const GlidingMode&) noexcept {
        StepGlidingMode(
          player,
          input,
          map,
          collision,
          water_world_y,
          jump_pressed,
          events,
          feedback
        );
      },
    },
    active_mode
  );

  return events;
}

}  // namespace kellogg::world
