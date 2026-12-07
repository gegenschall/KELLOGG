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

constexpr int kWaterSurfaceTolerance = 4;

constexpr std::int32_t kSmacksBuoyancyVy = -0x00002000;  // -0.125 px/f
constexpr std::int32_t kSmacksSwimUpVy = -0x00010000;    // -1.0 px/f
constexpr std::int32_t kSmacksSwimMaxVx = 0x00014000;    // 1.25 px/f

constexpr int kToucanFlightMinFallFrames = 20;
constexpr int kToucanGlideMinFrames = 20;
constexpr std::int32_t kToucanInitialFlapVy = -0x00018000;  // -1.5 px/f
constexpr std::int32_t kToucanFlapDecay = 0x00002000;       // +0.125 px/f
constexpr std::int32_t kToucanMinFlapVy = -0x0000E000;      // -0.875 px/f

constexpr std::int32_t kCocoHangSpeed = 0x00008000;  // 0.5 px/f

}  // namespace

void StepClimbingMode(WorldStepContext& ctx) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;

  auto* climb = std::get_if<ClimbingMode>(&player.mode);
  if (climb == nullptr) {
    return;
  }

  --climb->timer;
  if (climb->timer > 0) {
    return;
  }

  const int standing_height =
    TraitsForCharacter(player.character).standing_height;
  const int dir = climb->dir;
  if (dir > 0) {
    int target_y = std::max(
      0,
      ((player.body.PixelY() - standing_height) / assets::kTilePx) *
        assets::kTilePx
    );
    if (
      (collision.FlagsAtPixel(map, player.body.PixelX(), target_y) &
        kTileQuadMask) == kSolidBottomHalf
    ) {
      target_y += assets::kTileHalfPx;
    }

    player.body.y_fp = FixedFromPx(target_y);
    player.body.vx_fp = 0;
    player.body.vy_fp = 0;
    player.mode = GroundedMode{};
  } else {
    player.body.y_fp = FixedFromPx(player.body.PixelY() + standing_height);
    player.body.vx_fp = 0;
    player.body.vy_fp = 0;
    player.mode = HangingMode{};
  }
}

void StepHangingMode(
  WorldStepContext& ctx,
  const engine::InputState& input
) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;

  player.body.vx_fp = 0;
  player.body.vy_fp = 0;

  if (input.confirm_pressed) {
    player.mode = ClimbingMode{.timer = kCocoClimbFrames, .dir = 1};
    return;
  }

  if (input.down && !input.confirm) {
    player.mode = AirborneMode{
      .jumped_since_grounded = true,
      .air_frames = kCoyoteFrames + 1,
    };
    return;
  }

  if (input.left && !input.right) {
    player.facing = -1;
    player.body.vx_fp = -kCocoHangSpeed;
  } else if (input.right && !input.left) {
    player.facing = 1;
    player.body.vx_fp = kCocoHangSpeed;
  }

  if (player.body.vx_fp == 0) {
    return;
  }

  const int standing_height =
    TraitsForCharacter(player.character).standing_height;
  const std::int32_t next_x_fp = player.body.x_fp + player.body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int head_y = player.body.PixelY() - standing_height;
  const int wall_x =
    next_x + (player.body.vx_fp > 0 ? kPlayerHalfWidth : -kPlayerHalfWidth);
  if (
    !CheckWallCollision(
      map,
      collision,
      wall_x,
      player.body.PixelY(),
      standing_height
    ) &&
    CanGrabClimbable(map, collision, next_x, head_y)
  ) {
    player.body.x_fp = next_x_fp;
  } else {
    player.body.vx_fp = 0;
  }
}

void StepSwimmingMode(
  WorldStepContext& ctx,
  const engine::InputState& input,
  int water_y,
  bool jump_down,
  PlayerStepEvents& events
) noexcept {
  PlayerState& player = ctx.player;
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  WorldFeedback& feedback = ctx.feedback;

  const CharacterTraits& traits = TraitsForCharacter(player.character);
  if (traits.can_bubble && input.special_pressed) {
    events.spawn_bubble = true;
  }

  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    input.left,
    input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    kSmacksSwimMaxVx
  );

  const int surface_y = water_y + traits.water_offset;
  if (input.down) {
    player.body.vy_fp = kSmacksDiveVy;
  } else if (jump_down) {
    if (player.body.PixelY() <= surface_y + kWaterSurfaceTolerance) {
      player.body.vy_fp = kPlayerJumpVy;
      player.jump_held_frames = kCoyoteJumpBufferFrames;
      player.mode = AirborneMode{.jumped_since_grounded = true};
      feedback.Emit(WorldEvent::kJump);
    } else {
      player.body.vy_fp = kSmacksSwimUpVy;
    }
  } else if (player.body.PixelY() > surface_y) {
    player.body.vy_fp = kSmacksBuoyancyVy;
  } else {
    player.body.vy_fp = 0;
    player.body.y_fp = FixedFromPx(surface_y);
  }

  MoveHorizontalWithWalls(
    player.body,
    kPlayerHalfWidth,
    player.CurrentHeight(),
    map,
    collision
  );

  const std::int32_t next_y_fp = player.body.y_fp + player.body.vy_fp;
  const int next_y = PxFromFixed(next_y_fp);
  if (player.body.vy_fp > 0) {
    std::optional<TileCoord> floor_tile;
    if (
      ProbeSolidFloor(map, collision, player.body.PixelX(), next_y, floor_tile)
    ) {
      player.body.y_fp = FixedFromPx(next_y & kSnapFloorMask);
      player.body.vy_fp = 0;
    } else {
      player.body.y_fp = next_y_fp;
    }
  } else if (player.body.vy_fp < 0) {
    if (!CheckCeilingCollision(
          map,
          collision,
          player.body.PixelX(),
          next_y,
          player.CurrentHeight(),
          true,
          events.head_bumped_tile
        )) {
      player.body.y_fp = next_y_fp;
    } else {
      player.body.vy_fp = 0;
    }
  }
}

void TryStartToucanFlight(WorldStepContext& ctx, bool jump_pressed) noexcept {
  PlayerState& player = ctx.player;
  WorldFeedback& feedback = ctx.feedback;

  const auto* air = std::get_if<AirborneMode>(&player.mode);
  if (
    air == nullptr || !TraitsForCharacter(player.character).can_glide ||
    !jump_pressed || player.body.vy_fp <= 0 ||
    air->air_frames < kToucanFlightMinFallFrames
  ) {
    return;
  }

  player.body.vy_fp = kToucanInitialFlapVy;
  player.mode = GlidingMode{
    .flap_vy_fp = kToucanInitialFlapVy,
    .glide_timer = 0,
  };
  feedback.Emit(WorldEvent::kWingFlap);
}

void StepToucanGlideControl(
  WorldStepContext& ctx,
  const engine::InputState& input,
  bool jump_pressed
) noexcept {
  PlayerState& player = ctx.player;
  WorldFeedback& feedback = ctx.feedback;

  auto* gl = std::get_if<GlidingMode>(&player.mode);
  if (gl == nullptr) {
    return;
  }

  if (input.down) {
    player.mode = AirborneMode{.jumped_since_grounded = true};
    return;
  }

  ++gl->glide_timer;
  if (
    jump_pressed && gl->glide_timer >= kToucanGlideMinFrames &&
    gl->flap_vy_fp < kToucanMinFlapVy
  ) {
    gl->flap_vy_fp += kToucanFlapDecay;
    player.body.vy_fp = gl->flap_vy_fp;
    gl->glide_timer = 0;
    feedback.Emit(WorldEvent::kWingFlap);
  }
}

}  // namespace kellogg::world::detail
