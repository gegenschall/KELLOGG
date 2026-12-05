#include "game/player_physics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "engine/framebuffer.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "game/tile_collision.h"
#include "presentation/screen_layout.h"

namespace kellogg::game {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kTileHalfPx = kTilePx / 2;
constexpr int kSnapFloorMask = ~7;
constexpr int kFootProbeHalfSpan = 5;
constexpr int kWallProbeBottomOffset = 1;
constexpr int kWallProbeMidOffset = 17;
constexpr int kWallProbeTopOffset = 33;
constexpr int kJumpHeadroomMargin = 10;
constexpr int kHeightStandard = 40;
constexpr int kHeightToucan = 32;
constexpr int kWaterOffsetStandard = 42;
constexpr int kWaterOffsetSmacks = 22;
constexpr int kWaterOffsetToucan = 14;
constexpr int kWaterSurfaceTolerance = 4;

constexpr std::int32_t kTonySprintAnimThreshold = 0x00028000;  // 2.5 px/f
constexpr std::int32_t kSmacksBuoyancyVy = -0x00002000;        // -0.125 px/f
constexpr std::int32_t kSmacksDiveVy = 0x0000A000;             // +0.625 px/f
constexpr std::int32_t kSmacksSwimUpVy = -0x00010000;          // -1.0 px/f
constexpr std::int32_t kSmacksSwimMaxVx = 0x00014000;          // 1.25 px/f

constexpr int kToucanFlightMinFallFrames = 20;
constexpr int kToucanGlideMinFrames = 20;
constexpr std::int32_t kToucanInitialFlapVy = -0x00018000;  // -1.5 px/f
constexpr std::int32_t kToucanFlapDecay = 0x00002000;       // +0.125 px/f
constexpr std::int32_t kToucanMinFlapVy = -0x0000E000;      // -0.875 px/f
constexpr std::int32_t kToucanGlideGravity = 0x00000400;    // 0.015625 px/f2
constexpr std::int32_t kToucanGlideMaxVy = 0x00010000;      // +1.0 px/f

constexpr std::int32_t kCocoHangSpeed = 0x00008000;  // 0.5 px/f
constexpr int kCocoClimbFrames = 35;

constexpr int kCoyoteFrames = 9;
constexpr int kGroundJumpBufferFrames = 14;
constexpr int kCoyoteJumpBufferFrames = 20;
constexpr int kLookDownHoldFrames = 140;
constexpr int kLookDownMaxPanPx = 32;
constexpr int kLookDownPanStepPx = 2;
constexpr int kIdleTriggerFrames = 210;

constexpr std::int32_t kKnockbackVx = 0x00018000;     // 1.5 px/f
constexpr std::int32_t kKnockbackVy = -0x00028000;    // -2.5 px/f
constexpr std::int32_t kDeathLaunchVy = -0x00020000;  // -2.0 px/f
constexpr std::int32_t kDeathGravity = 0x00000800;    // 0.03125 px/f^2
constexpr std::int32_t kDeathDriftVx = -0x00010000;   // -1.0 px/f

constexpr int kCameraDeadzoneLeft = 129;
constexpr int kCameraDeadzoneRight = 191;
constexpr int kCameraDeadzoneTop = 89;
constexpr int kCameraDeadzoneBottom = 151;
constexpr int kCameraMaxStepPx = 4;

// Universal player sprite IDs (left-facing adds +50 / +0x32).
constexpr std::uint16_t kMirrorOffset = 50U;
constexpr std::uint32_t kSpriteWalkCount = 8U;
constexpr std::uint16_t kSpriteJumpRise = 0x0008U;
constexpr std::uint16_t kSpriteFall = 0x0009U;
constexpr std::uint16_t kSpriteStand = 0x000AU;
constexpr std::uint16_t kSpriteDuck = 0x000CU;
constexpr std::uint16_t kSpriteSprintFirst = 0x000DU;
constexpr std::uint32_t kSpriteSprintCount = 4U;
constexpr std::uint16_t kSpriteHurt = 0x0011U;
constexpr std::uint16_t kSpriteSwimFirst = 0x0019U;
constexpr std::uint32_t kSpriteSwimCount = 4U;
constexpr std::uint16_t kSpriteToucanGlide = 0x001DU;
constexpr std::uint16_t kSpriteToucanFlap = 0x0022U;
constexpr std::uint16_t kSpriteCocoHangFirst = 0x0023U;
constexpr std::uint32_t kSpriteCocoHangCount = 4U;
constexpr std::uint16_t kSpriteCocoClimbFirst = 0x0027U;
constexpr std::uint32_t kSpriteCocoClimbCount = 4U;
constexpr std::uint16_t kSpriteExitDoor = 0x002DU;

constexpr std::uint32_t kWalkAnimDivisor = 5U;
constexpr std::uint32_t kSprintAnimDivisor = 4U;
constexpr std::uint32_t kSwimAnimDivisor = 10U;
constexpr std::uint32_t kHangAnimDivisor = 8U;
constexpr int kIdleAnimDivisor = 25;
constexpr int kInvulnBlinkMask = 2;

// Decoded idle sequence Data6:0x645e (18 frames, period 25 ticks).
constexpr std::array<std::uint16_t, 18> kIdleAnimFrames = {
  0x017U,
  0x018U,
  0x017U,
  0x016U,
  0x017U,
  0x016U,
  0x017U,
  0x016U,
  0x017U,
  0x018U,
  0x017U,
  0x016U,
  0x017U,
  0x00AU,
  0x00AU,
  0x00AU,
  0x00AU,
  0x00AU,
};

constexpr int kSlopeProbeSnapMargin = 10;
constexpr int kStandardDamageHp = 2;
constexpr int kHalfDivisor = 2;

bool CheckWallCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height
) noexcept {
  if (collision.IsWallAt(map, x, y - kWallProbeBottomOffset)) {
    return true;
  }

  if (collision.IsWallAt(map, x, y - kWallProbeMidOffset)) {
    return true;
  }

  if (
    height > kHeightToucan &&
    collision.IsWallAt(map, x, y - kWallProbeTopOffset)
  ) {
    return true;
  }

  return false;
}

bool CheckCeilingCollision(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  int height,
  std::optional<TileCoord>& bumped_tile
) noexcept {
  const int head_y = y - height;
  for (const int probe_x : {x - kFootProbeHalfSpan, x + kFootProbeHalfSpan}) {
    if (collision.IsCeilingAt(map, probe_x, head_y)) {
      if (probe_x >= 0 && head_y >= 0) {
        bumped_tile = TileCoord{probe_x / kTilePx, head_y / kTilePx};
      }

      return true;
    }

    const std::uint16_t tile_id =
      collision.TileIndexAtPixel(map, probe_x, head_y);
    if (
      TileCollision::IsHintBlockTile(tile_id) ||
      TileCollision::IsHiddenBlockTile(tile_id)
    ) {
      if (probe_x >= 0 && head_y >= 0) {
        bumped_tile = TileCoord{probe_x / kTilePx, head_y / kTilePx};
      }

      return true;
    }
  }

  return false;
}

std::optional<int> ProbeSlopeY(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y
) noexcept {
  if (const auto s = collision.SlopeSurfaceYAt(map, x, y); s.has_value()) {
    return s;
  }

  if (
    const auto s = collision.SlopeSurfaceYAt(map, x, y + kTileHalfPx);
    s.has_value()
  ) {
    return s;
  }

  if (
    const auto s = collision.SlopeSurfaceYAt(map, x, y - kTileHalfPx);
    s.has_value()
  ) {
    return s;
  }

  return std::nullopt;
}

bool ProbeSolidFloor(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int y,
  std::optional<TileCoord>& stood_tile
) noexcept {
  for (const int probe_x : {x - kFootProbeHalfSpan, x + kFootProbeHalfSpan}) {
    if (collision.IsSolidFloorAt(map, probe_x, y)) {
      if (probe_x >= 0 && y >= 0) {
        stood_tile = TileCoord{probe_x / kTilePx, y / kTilePx};
      }

      return true;
    }
  }

  return false;
}

bool CanGrabClimbable(
  const assets::TileMap& map,
  const TileCollision& collision,
  int x,
  int head_y
) noexcept {
  return collision.IsClimbableAt(map, x, head_y) ||
         collision.IsClimbableAt(map, x, head_y + kTileHalfPx);
}

int ClampCameraAxis(int value, int max_value) noexcept {
  return std::clamp(value, 0, std::max(0, max_value));
}

void LandPlayerAtY(PlayerState& player, int world_y) noexcept {
  player.y_fp = FixedFromPx(world_y);
  player.vy_fp = 0;
  player.grounded = true;
  player.jumped_since_grounded = false;
  player.gliding = false;
  player.air_frames = 0;
}

void AccelerateHorizontal(
  PlayerState& player,
  bool move_left,
  bool move_right,
  std::int32_t max_vx
) noexcept {
  if (move_left && !move_right) {
    player.facing = -1;
    if (player.vx_fp > -max_vx) {
      player.vx_fp = std::max(player.vx_fp - kPlayerAccelX, -max_vx);
    } else {
      player.vx_fp = std::min(player.vx_fp + kPlayerDecelX, -max_vx);
    }
  } else if (move_right && !move_left) {
    player.facing = 1;
    if (player.vx_fp < max_vx) {
      player.vx_fp = std::min(player.vx_fp + kPlayerAccelX, max_vx);
    } else {
      player.vx_fp = std::max(player.vx_fp - kPlayerDecelX, max_vx);
    }
  } else if (player.vx_fp > 0) {
    player.vx_fp = std::max(0, player.vx_fp - kPlayerDecelX);
  } else if (player.vx_fp < 0) {
    player.vx_fp = std::min(0, player.vx_fp + kPlayerDecelX);
  }
}

void MoveHorizontalWithWalls(
  PlayerState& player,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (player.vx_fp == 0) {
    return;
  }

  const std::int32_t next_x_fp = player.x_fp + player.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int probe_x =
    next_x + (player.vx_fp > 0 ? kPlayerHalfWidth : -kPlayerHalfWidth);
  if (!CheckWallCollision(
        map,
        collision,
        probe_x,
        player.PixelY(),
        player.CurrentHeight()
      )) {
    player.x_fp = next_x_fp;
  } else {
    player.vx_fp = 0;
  }
}

void StepCocoClimb(
  PlayerState& player,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  --player.climb_timer;
  if (player.climb_timer > 0) {
    return;
  }

  if (player.climb_dir > 0) {
    int target_y = std::max(
      0,
      ((player.PixelY() - player.StandingHeight()) / kTilePx) * kTilePx
    );
    if (
      (collision.FlagsAtPixel(map, player.PixelX(), target_y) &
        kTileQuadMask) == kSolidBottomHalf
    ) {
      target_y += kTileHalfPx;
    }

    LandPlayerAtY(player, target_y);
    player.hanging = false;
  } else {
    player.y_fp = FixedFromPx(player.PixelY() + player.StandingHeight());
    player.hanging = true;
    player.grounded = false;
  }

  player.climb_dir = 0;
  player.vx_fp = 0;
  player.vy_fp = 0;
}

void StepCocoHang(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  player.vx_fp = 0;
  player.vy_fp = 0;

  if (input.confirm_pressed) {
    player.climb_timer = kCocoClimbFrames;
    player.climb_dir = 1;
    return;
  }

  if (input.down && !input.confirm) {
    player.hanging = false;
    player.grounded = false;
    player.jumped_since_grounded = true;
    player.air_frames = kCoyoteFrames + 1;
    return;
  }

  if (input.left && !input.right) {
    player.facing = -1;
    player.vx_fp = -kCocoHangSpeed;
  } else if (input.right && !input.left) {
    player.facing = 1;
    player.vx_fp = kCocoHangSpeed;
  }

  if (player.vx_fp == 0) {
    return;
  }

  const std::int32_t next_x_fp = player.x_fp + player.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int head_y = player.PixelY() - player.StandingHeight();
  const int wall_x =
    next_x + (player.vx_fp > 0 ? kPlayerHalfWidth : -kPlayerHalfWidth);
  if (
    !CheckWallCollision(
      map,
      collision,
      wall_x,
      player.PixelY(),
      player.StandingHeight()
    ) &&
    CanGrabClimbable(map, collision, next_x, head_y)
  ) {
    player.x_fp = next_x_fp;
  } else {
    player.vx_fp = 0;
  }
}

void StepSmacksSwim(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  int water_y,
  bool jump_down,
  PlayerStepEvents& events
) noexcept {
  player.grounded = false;
  player.ducking = false;
  player.gliding = false;

  if (input.special_pressed) {
    events.spawn_bubble = true;
  }

  AccelerateHorizontal(player, input.left, input.right, kSmacksSwimMaxVx);

  const int surface_y = water_y + player.WaterOffset();
  if (input.down) {
    player.vy_fp = kSmacksDiveVy;
  } else if (jump_down) {
    if (player.PixelY() <= surface_y + kWaterSurfaceTolerance) {
      player.in_water = false;
      player.vy_fp = kPlayerJumpVy;
      player.jumped_since_grounded = true;
      player.air_frames = 0;
      player.jump_held_frames = kCoyoteJumpBufferFrames;
      events.jumped = true;
    } else {
      player.vy_fp = kSmacksSwimUpVy;
    }
  } else if (player.PixelY() > surface_y) {
    player.vy_fp = kSmacksBuoyancyVy;
  } else {
    player.vy_fp = 0;
    player.y_fp = FixedFromPx(surface_y);
  }

  MoveHorizontalWithWalls(player, map, collision);

  const std::int32_t next_y_fp = player.y_fp + player.vy_fp;
  const int next_y = PxFromFixed(next_y_fp);
  if (player.vy_fp > 0) {
    std::optional<TileCoord> floor_tile;
    if (ProbeSolidFloor(map, collision, player.PixelX(), next_y, floor_tile)) {
      player.y_fp = FixedFromPx(next_y & kSnapFloorMask);
      player.vy_fp = 0;
    } else {
      player.y_fp = next_y_fp;
    }
  } else if (player.vy_fp < 0) {
    if (!CheckCeilingCollision(
          map,
          collision,
          player.PixelX(),
          next_y,
          player.CurrentHeight(),
          events.head_bumped_tile
        )) {
      player.y_fp = next_y_fp;
    } else {
      player.vy_fp = 0;
    }
  }
}

void StepJumpAndFlight(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  bool jump_down,
  bool jump_pressed,
  PlayerStepEvents& events
) noexcept {
  // Jump liftoff (14-frame ground jump buffer + 9-frame ledge coyote time +
  // headroom check).
  const bool can_ground_jump =
    player.grounded && player.jump_held_frames > 0 &&
    player.jump_held_frames < kGroundJumpBufferFrames;
  const bool can_coyote_jump =
    !player.grounded && !player.jumped_since_grounded && !player.gliding &&
    player.vy_fp >= 0 && player.air_frames > 0 &&
    player.air_frames <= kCoyoteFrames && player.jump_held_frames > 0 &&
    player.jump_held_frames < kCoyoteJumpBufferFrames;

  if (can_ground_jump || can_coyote_jump) {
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
    if (!blocked_above) {
      player.grounded = false;
      player.on_platform = false;
      player.jumped_since_grounded = true;
      player.ducking = false;
      player.uninterruptible_spring = false;
      player.vy_fp = kPlayerJumpVy;
      player.air_frames = 0;
      player.jump_held_frames = kCoyoteJumpBufferFrames;
      events.jumped = true;
    }
  }

  // Variable jump height release clamp.
  if (
    !player.grounded && !player.gliding && !player.uninterruptible_spring &&
    !jump_down && player.vy_fp < kPlayerJumpReleaseClampVy
  ) {
    player.vy_fp = kPlayerJumpReleaseClampVy;
  }

  // Toucan Sam flight: initiate flap/glide after >= 20 fall frames.
  if (player.character == assets::CharacterId::kToucan && !player.grounded) {
    if (player.gliding) {
      if (input.down) {
        player.gliding = false;
      } else {
        ++player.glide_timer;
        if (
          jump_pressed && player.glide_timer >= kToucanGlideMinFrames &&
          player.flap_vy_fp < kToucanMinFlapVy
        ) {
          player.flap_vy_fp += kToucanFlapDecay;
          player.vy_fp = player.flap_vy_fp;
          player.glide_timer = 0;
          events.flapped_or_splashed = true;
        }
      }
    } else if (
      jump_pressed && player.vy_fp > 0 &&
      player.air_frames >= kToucanFlightMinFallFrames
    ) {
      player.gliding = true;
      player.flap_vy_fp = kToucanInitialFlapVy;
      player.vy_fp = player.flap_vy_fp;
      player.glide_timer = 0;
      events.flapped_or_splashed = true;
    }
  }
}

// Returns true if movement ended early (e.g. Coco grabbed a branch or player
// hit a spike tile).
bool StepVerticalCollision(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerStepEvents& events
) noexcept {
  const std::int32_t prev_y_fp = player.y_fp;
  const std::int32_t next_y_fp = player.y_fp + player.vy_fp;
  const int next_x = player.PixelX();
  const int next_y = PxFromFixed(next_y_fp);

  if (player.vy_fp < 0) {
    // Rising: check Coco climbable grab first when holding Up.
    if (
      player.character == assets::CharacterId::kCoco && input.up &&
      CanGrabClimbable(map, collision, next_x, next_y - player.StandingHeight())
    ) {
      player.y_fp = next_y_fp;
      player.vy_fp = 0;
      player.vx_fp = 0;
      player.hanging = true;
      player.grounded = false;
      return true;
    }

    if (
      CheckCeilingCollision(
        map,
        collision,
        next_x,
        next_y,
        player.CurrentHeight(),
        events.head_bumped_tile
      )
    ) {
      player.vy_fp = 0;
    } else {
      player.y_fp = next_y_fp;
    }

    return false;
  }

  // Falling or grounded: check spikes, then slopes, then 8x8 solid floors.
  player.y_fp = next_y_fp;
  const int cur_y = player.PixelY();
  const int prev_y = PxFromFixed(prev_y_fp);

  if (!player.grounded && player.vy_fp > 0) {
    const std::uint16_t foot_tile =
      collision.TileIndexAtPixel(map, next_x, cur_y);
    if (collision.IsSpikeTile(foot_tile) && player.invuln_timer == 0) {
      ApplyPlayerDamage(player, kStandardDamageHp, next_x);
      events.hurt = true;
      return true;
    }
  }

  if (player.on_platform) {
    return false;
  }

  const auto slope_y = ProbeSlopeY(map, collision, next_x, cur_y);
  if (
    slope_y.has_value() && cur_y >= *slope_y &&
    (player.grounded || prev_y <= *slope_y + kSlopeProbeSnapMargin)
  ) {
    LandPlayerAtY(player, *slope_y);
  } else if (
    ProbeSolidFloor(map, collision, next_x, cur_y, events.stood_on_tile)
  ) {
    const int snapped_y = cur_y & kSnapFloorMask;
    if (player.grounded || prev_y <= snapped_y + kTileHalfPx) {
      LandPlayerAtY(player, snapped_y);
    }
  } else {
    // Check if stepping down onto an adjacent slope when walking off flat
    // ground.
    const auto below_slope =
      player.grounded ? ProbeSlopeY(map, collision, next_x, cur_y + kTileHalfPx)
                      : std::nullopt;
    if (
      below_slope.has_value() && *below_slope <= cur_y + kSlopeProbeSnapMargin
    ) {
      LandPlayerAtY(player, *below_slope);
    } else {
      player.grounded = false;
    }
  }

  return false;
}

void ResolveWaterInteraction(
  PlayerState& player,
  int water_y,
  PlayerStepEvents& events
) noexcept {
  const int surface_y = water_y + player.WaterOffset();
  if (player.PixelY() < surface_y) {
    return;
  }

  if (player.character == assets::CharacterId::kSmacks) {
    player.in_water = true;
    player.grounded = false;
    player.jumped_since_grounded = false;
    player.vy_fp = std::min(player.vy_fp, kSmacksDiveVy);
    events.flapped_or_splashed = true;
  } else if (player.character == assets::CharacterId::kToucan) {
    LandPlayerAtY(player, surface_y);
  } else {
    // Tony and Coco cannot swim: -2 HP and bounce out.
    player.y_fp = FixedFromPx(surface_y);
    if (player.invuln_timer == 0) {
      ApplyPlayerDamage(
        player,
        kStandardDamageHp,
        player.PixelX() + player.facing
      );
      events.hurt = true;
    } else {
      player.vy_fp = kPlayerJumpVy;
      player.grounded = false;
      player.jumped_since_grounded = true;
    }
  }
}

}  // namespace

int PlayerState::StandingHeight() const noexcept {
  return character == assets::CharacterId::kToucan ? kHeightToucan
                                                   : kHeightStandard;
}

int PlayerState::CurrentHeight() const noexcept {
  const int base = StandingHeight();
  return ducking ? (base / kHalfDivisor) : base;
}

int PlayerState::WaterOffset() const noexcept {
  switch (character) {
    case assets::CharacterId::kSmacks:
      return kWaterOffsetSmacks;
    case assets::CharacterId::kToucan:
      return kWaterOffsetToucan;
    case assets::CharacterId::kTony:
    case assets::CharacterId::kCoco:
      return kWaterOffsetStandard;
  }

  return kWaterOffsetStandard;
}

std::uint16_t PlayerState::SpriteId() const noexcept {
  std::uint16_t base = kSpriteStand;

  if (exiting_door) {
    return kSpriteExitDoor;
  }

  if (dying) {
    base = kSpriteHurt;
  } else if (climb_timer > 0) {
    const auto frame = static_cast<std::uint16_t>(
      (anim_tick / kHangAnimDivisor) % kSpriteCocoClimbCount
    );
    base = static_cast<std::uint16_t>(kSpriteCocoClimbFirst + frame);
  } else if (hanging) {
    const auto frame =
      vx_fp != 0 ? static_cast<std::uint16_t>(
                     (anim_tick / kHangAnimDivisor) % kSpriteCocoHangCount
                   )
                 : std::uint16_t{0U};
    base = static_cast<std::uint16_t>(kSpriteCocoHangFirst + frame);
  } else if (in_water) {
    const auto frame = static_cast<std::uint16_t>(
      (anim_tick / kSwimAnimDivisor) % kSpriteSwimCount
    );
    base = static_cast<std::uint16_t>(kSpriteSwimFirst + frame);
  } else if (gliding) {
    base = vy_fp < 0 ? kSpriteToucanFlap : kSpriteToucanGlide;
  } else if (!grounded) {
    base = vy_fp < 0 ? kSpriteJumpRise : kSpriteFall;
  } else if (ducking) {
    base = kSpriteDuck;
  } else if (sprinting && character == assets::CharacterId::kTony) {
    const auto frame = static_cast<std::uint16_t>(
      (anim_tick / kSprintAnimDivisor) % kSpriteSprintCount
    );
    base = static_cast<std::uint16_t>(kSpriteSprintFirst + frame);
  } else if (vx_fp != 0) {
    base = static_cast<std::uint16_t>(
      (anim_tick / kWalkAnimDivisor) % kSpriteWalkCount
    );
  } else if (idle_frames >= kIdleTriggerFrames) {
    const std::size_t idx =
      static_cast<std::size_t>(
        (idle_frames - kIdleTriggerFrames) / kIdleAnimDivisor
      ) %
      kIdleAnimFrames.size();
    base = kIdleAnimFrames[idx];
  }

  if (facing < 0) {
    return static_cast<std::uint16_t>(base + kMirrorOffset);
  }

  return base;
}

bool PlayerState::IsVisible() const noexcept {
  if (invuln_timer > 0 && !milk_invincible && !dying) {
    return (invuln_timer & kInvulnBlinkMask) == 0;
  }

  return true;
}

void ResetPlayerAt(
  PlayerState& player,
  assets::CharacterId character,
  int world_x,
  int world_y,
  int health
) noexcept {
  player = PlayerState{};
  player.character = character;
  player.x_fp = FixedFromPx(world_x);
  player.y_fp = FixedFromPx(world_y);
  player.health = std::clamp(health, kPlayerMinRespawnHealth, kPlayerMaxHealth);
}

void ApplyPlayerDamage(
  PlayerState& player,
  int damage_hp,
  int source_x
) noexcept {
  if (
    player.dying || player.exiting_door || player.invuln_timer > 0 ||
    damage_hp <= 0
  ) {
    return;
  }

  player.health = std::max(0, player.health - damage_hp);
  player.hanging = false;
  player.climb_timer = 0;
  player.gliding = false;
  player.ducking = false;
  player.grounded = false;
  player.on_platform = false;
  player.jumped_since_grounded = true;
  player.uninterruptible_spring = false;

  if (player.health <= 0) {
    StartPlayerDeath(player);
    return;
  }

  const int push_dir = player.PixelX() >= source_x ? 1 : -1;
  player.vx_fp = push_dir * kKnockbackVx;
  player.vy_fp = kKnockbackVy;
  player.invuln_timer = kPlayerHurtInvulnFrames;
  player.milk_invincible = false;
}

void LaunchPlayerSpring(
  PlayerState& player,
  std::int32_t impulse_vy_fp,
  bool uninterruptible
) noexcept {
  player.grounded = false;
  player.on_platform = false;
  player.jumped_since_grounded = true;
  player.ducking = false;
  player.hanging = false;
  player.gliding = false;
  player.in_water = false;
  player.vy_fp = impulse_vy_fp;
  player.uninterruptible_spring = uninterruptible;
  player.air_frames = 0;
}

void StartPlayerDeath(PlayerState& player) noexcept {
  if (player.dying) {
    return;
  }

  player.dying = true;
  player.health = 0;
  player.death_timer = kPlayerDeathDurationFrames;
  player.vx_fp = kDeathDriftVx;
  player.vy_fp = kDeathLaunchVy;
  player.grounded = false;
  player.on_platform = false;
  player.hanging = false;
  player.climb_timer = 0;
  player.gliding = false;
  player.in_water = false;
}

void StartPlayerExitDoor(PlayerState& player) noexcept {
  player.exiting_door = true;
  player.exit_door_timer = kPlayerExitDoorFrames;
  player.vx_fp = 0;
  player.vy_fp = 0;
  player.ducking = false;
  player.hanging = false;
  player.gliding = false;
}

PlayerStepEvents StepPlayerPhysics(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  int camera_y
) noexcept {
  PlayerStepEvents events{};
  ++player.anim_tick;

  if (player.exiting_door) {
    if (player.exit_door_timer > 0) {
      --player.exit_door_timer;
    }

    if (player.exit_door_timer <= 0) {
      events.exit_door_finished = true;
    }

    return events;
  }

  if (player.dying) {
    player.x_fp += player.vx_fp;
    player.y_fp += player.vy_fp;
    player.vy_fp = std::min(player.vy_fp + kDeathGravity, kPlayerMaxFallVy);
    if (player.death_timer > 0) {
      --player.death_timer;
    }

    if (player.death_timer <= 0) {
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

  if (player.climb_timer > 0) {
    StepCocoClimb(player, map, collision);
    return events;
  }

  if (player.hanging) {
    StepCocoHang(player, input, map, collision);
    return events;
  }

  if (
    player.in_water && player.character == assets::CharacterId::kSmacks &&
    water_world_y.has_value()
  ) {
    StepSmacksSwim(
      player,
      input,
      map,
      collision,
      *water_world_y,
      jump_down,
      events
    );
    return events;
  }

  // Ducking & look-down camera timer on ground.
  player.ducking = player.grounded && input.down && !input.left && !input.right;
  if (player.ducking) {
    if (player.look_down_frames < kLookDownHoldFrames) {
      ++player.look_down_frames;
    }
  } else {
    player.look_down_frames = 0;
  }

  // Coco climb down underneath a climbable (0x2000) floor tile.
  if (
    player.character == assets::CharacterId::kCoco && player.grounded &&
    input.down && input.confirm_pressed &&
    collision.IsClimbableAt(map, player.PixelX(), player.PixelY() + 1)
  ) {
    player.climb_timer = kCocoClimbFrames;
    player.climb_dir = -1;
    player.ducking = false;
    return events;
  }

  // Horizontal acceleration & Tony ALT sprint.
  const bool want_sprint = player.character == assets::CharacterId::kTony &&
                           input.special &&
                           (player.grounded || player.sprinting);
  const std::int32_t max_vx =
    want_sprint ? kTonySprintMaxVx : kPlayerNormalMaxVx;
  AccelerateHorizontal(
    player,
    !player.ducking && input.left,
    !player.ducking && input.right,
    max_vx
  );
  player.sprinting = player.character == assets::CharacterId::kTony &&
                     std::abs(player.vx_fp) > kTonySprintAnimThreshold;

  // Idle timer when motionless on ground.
  if (player.grounded && player.vx_fp == 0 && !player.ducking) {
    ++player.idle_frames;
  } else {
    player.idle_frames = 0;
  }

  StepJumpAndFlight(
    player,
    input,
    map,
    collision,
    jump_down,
    jump_pressed,
    events
  );
  MoveHorizontalWithWalls(player, map, collision);

  // Apply gravity when airborne.
  if (!player.grounded) {
    if (player.gliding) {
      player.vy_fp =
        std::min(player.vy_fp + kToucanGlideGravity, kToucanGlideMaxVy);
    } else {
      player.vy_fp = std::min(player.vy_fp + kPlayerGravity, kPlayerMaxFallVy);
    }

    if (player.vy_fp > 0) {
      ++player.air_frames;
      player.uninterruptible_spring = false;
    }
  }

  if (StepVerticalCollision(player, input, map, collision, events)) {
    return events;
  }

  if (water_world_y.has_value()) {
    ResolveWaterInteraction(player, *water_world_y, events);
  }

  // Pit death below playfield bottom.
  if (player.PixelY() > camera_y + presentation::kPlayfieldHeight + kTilePx) {
    StartPlayerDeath(player);
    events.hurt = true;
  }

  return events;
}

void SnapCameraToPlayer(
  CameraState& camera,
  const PlayerState& player,
  const assets::TileMap& map
) noexcept {
  const int max_cam_x =
    static_cast<int>(map.width) * kTilePx - engine::kLogicalWidth;
  const int max_cam_y =
    static_cast<int>(map.height) * kTilePx - presentation::kPlayfieldHeight;
  camera.x = ClampCameraAxis(
    player.PixelX() - (engine::kLogicalWidth / kHalfDivisor),
    max_cam_x
  );
  camera.y = ClampCameraAxis(
    player.PixelY() - (presentation::kPlayfieldHeight / kHalfDivisor),
    max_cam_y
  );
  camera.look_down_offset = 0;
}

void UpdateCamera(
  CameraState& camera,
  const PlayerState& player,
  const assets::TileMap& map
) noexcept {
  if (player.dying) {
    return;
  }

  const int target_look_down =
    player.look_down_frames >= kLookDownHoldFrames ? kLookDownMaxPanPx : 0;
  if (camera.look_down_offset < target_look_down) {
    camera.look_down_offset =
      std::min(camera.look_down_offset + kLookDownPanStepPx, target_look_down);
  } else if (camera.look_down_offset > target_look_down) {
    camera.look_down_offset =
      std::max(camera.look_down_offset - kLookDownPanStepPx, target_look_down);
  }

  const int screen_x = player.PixelX() - camera.x;
  const int screen_y = player.PixelY() - (camera.y - camera.look_down_offset);

  int dx = 0;
  if (screen_x < kCameraDeadzoneLeft) {
    dx = screen_x - kCameraDeadzoneLeft;
  } else if (screen_x > kCameraDeadzoneRight) {
    dx = screen_x - kCameraDeadzoneRight;
  }

  int dy = 0;
  if (screen_y < kCameraDeadzoneTop) {
    dy = screen_y - kCameraDeadzoneTop;
  } else if (screen_y > kCameraDeadzoneBottom) {
    dy = screen_y - kCameraDeadzoneBottom;
  }

  dx = std::clamp(dx, -kCameraMaxStepPx, kCameraMaxStepPx);
  dy = std::clamp(dy, -kCameraMaxStepPx, kCameraMaxStepPx);

  const int max_cam_x =
    static_cast<int>(map.width) * kTilePx - engine::kLogicalWidth;
  const int max_cam_y =
    static_cast<int>(map.height) * kTilePx - presentation::kPlayfieldHeight;

  camera.x = ClampCameraAxis(camera.x + dx, max_cam_x);
  camera.y = ClampCameraAxis(camera.y + dy, max_cam_y);
}

}  // namespace kellogg::game
