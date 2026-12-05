#include "world/player_controller.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <variant>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr int kDuckHeightDivisor = 2;
constexpr int kJumpHeadroomMargin = 10;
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
constexpr std::int32_t kToucanGlideGravity = 0x00000400;    // 0.015625 px/f^2
constexpr std::int32_t kToucanGlideMaxVy = 0x00010000;      // +1.0 px/f

constexpr std::int32_t kCocoHangSpeed = 0x00008000;  // 0.5 px/f
constexpr int kCocoClimbFrames = 35;

constexpr int kCoyoteFrames = 9;
constexpr int kGroundJumpBufferFrames = 14;
constexpr int kCoyoteJumpBufferFrames = 20;
constexpr int kLookDownHoldFrames = 140;
constexpr int kIdleTriggerFrames = 210;

constexpr std::int32_t kKnockbackVx = 0x00018000;     // 1.5 px/f
constexpr std::int32_t kKnockbackVy = -0x00028000;    // -2.5 px/f
constexpr std::int32_t kDeathLaunchVy = -0x00020000;  // -2.0 px/f
constexpr std::int32_t kDeathGravity = 0x00000800;    // 0.03125 px/f^2
constexpr std::int32_t kDeathDriftVx = -0x00010000;   // -1.0 px/f

constexpr int kSlopeProbeSnapMargin = 10;
constexpr int kDownhillSlopeSnapPx = 2;
constexpr int kStandardDamageHp = 2;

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

constexpr std::uint32_t kWalkAnimDivisor = 4U;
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

constexpr std::array<CharacterTraits, assets::kCharacterCount>
  kCharacterTraits = {{
    // kTony
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = kDefaultWaterOffset,
      .water_policy = WaterPolicy::kDamage,
      .can_sprint = true,
      .can_glide = false,
      .can_climb = false,
      .can_bubble = false,
    },
    // kSmacks
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = 22,
      .water_policy = WaterPolicy::kSwim,
      .can_sprint = false,
      .can_glide = false,
      .can_climb = false,
      .can_bubble = true,
    },
    // kToucan
    {
      .standing_height = 32,
      .water_offset = 14,
      .water_policy = WaterPolicy::kFloat,
      .can_sprint = false,
      .can_glide = true,
      .can_climb = false,
      .can_bubble = false,
    },
    // kCoco
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = kDefaultWaterOffset,
      .water_policy = WaterPolicy::kDamage,
      .can_sprint = false,
      .can_glide = false,
      .can_climb = true,
      .can_bubble = false,
    },
  }};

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
  player.jump_held_frames = kCoyoteJumpBufferFrames;
  player.mode = AirborneMode{
    .jumped_since_grounded = true,
    .sprinting = keep_sprint,
    .uninterruptible_spring = false,
    .air_frames = 0,
  };
  feedback.Emit(WorldEvent::kJump);
  return true;
}

void StepClimbing(
  PlayerState& player,
  ClimbingMode& climb,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  --climb.timer;
  if (climb.timer > 0) {
    return;
  }

  if (climb.dir > 0) {
    int target_y = std::max(
      0,
      ((player.PixelY() - player.StandingHeight()) / assets::kTilePx) *
        assets::kTilePx
    );
    if (
      (collision.FlagsAtPixel(map, player.PixelX(), target_y) &
        kTileQuadMask) == kSolidBottomHalf
    ) {
      target_y += assets::kTileHalfPx;
    }

    player.body.y_fp = FixedFromPx(target_y);
    player.body.vx_fp = 0;
    player.body.vy_fp = 0;
    player.mode = GroundedMode{};
  } else {
    player.body.y_fp = FixedFromPx(player.PixelY() + player.StandingHeight());
    player.body.vx_fp = 0;
    player.body.vy_fp = 0;
    player.mode = HangingMode{};
  }
}

void StepHanging(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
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

  const std::int32_t next_x_fp = player.body.x_fp + player.body.vx_fp;
  const int next_x = PxFromFixed(next_x_fp);
  const int head_y = player.PixelY() - player.StandingHeight();
  const int wall_x =
    next_x + (player.body.vx_fp > 0 ? kPlayerHalfWidth : -kPlayerHalfWidth);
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
    player.body.x_fp = next_x_fp;
  } else {
    player.body.vx_fp = 0;
  }
}

void StepSwimming(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  int water_y,
  bool jump_down,
  PlayerStepEvents& events,
  WorldFeedback& feedback
) noexcept {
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
    if (player.PixelY() <= surface_y + kWaterSurfaceTolerance) {
      player.body.vy_fp = kPlayerJumpVy;
      player.jump_held_frames = kCoyoteJumpBufferFrames;
      player.mode = AirborneMode{.jumped_since_grounded = true};
      feedback.Emit(WorldEvent::kJump);
    } else {
      player.body.vy_fp = kSmacksSwimUpVy;
    }
  } else if (player.PixelY() > surface_y) {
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
    if (ProbeSolidFloor(map, collision, player.PixelX(), next_y, floor_tile)) {
      player.body.y_fp = FixedFromPx(next_y & kSnapFloorMask);
      player.body.vy_fp = 0;
    } else {
      player.body.y_fp = next_y_fp;
    }
  } else if (player.body.vy_fp < 0) {
    if (!CheckCeilingCollision(
          map,
          collision,
          player.PixelX(),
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

void StepLandAndAirControl(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  bool jump_down,
  bool jump_pressed,
  WorldFeedback& feedback
) noexcept {
  const CharacterTraits& traits = TraitsForCharacter(player.character);

  bool ducking = false;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->ducking = input.down && !input.left && !input.right;
    ducking = g->ducking;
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
      player.mode = ClimbingMode{.timer = kCocoClimbFrames, .dir = -1};
      return;
    }
  }

  const bool want_sprint = traits.can_sprint && input.special &&
                           (player.IsGrounded() || player.IsSprinting());
  const std::int32_t max_vx =
    want_sprint ? kTonySprintMaxVx : kPlayerNormalMaxVx;
  AccelerateHorizontal(
    player.body.vx_fp,
    player.facing,
    !ducking && input.left,
    !ducking && input.right,
    kPlayerAccelX,
    kPlayerDecelX,
    max_vx
  );

  const bool sprinting =
    traits.can_sprint && std::abs(player.body.vx_fp) > kTonySprintAnimThreshold;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->sprinting = sprinting;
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
  } else if (auto* a = std::get_if<AirborneMode>(&player.mode)) {
    a->sprinting = sprinting;
    const bool can_coyote = !a->jumped_since_grounded &&
                            player.body.vy_fp >= 0 && a->air_frames > 0 &&
                            a->air_frames <= kCoyoteFrames &&
                            player.jump_held_frames > 0 &&
                            player.jump_held_frames < kCoyoteJumpBufferFrames;
    if (can_coyote) {
      (void)TryJumpLiftoff(player, map, collision, feedback);
    }
  }

  if (auto* a = std::get_if<AirborneMode>(&player.mode)) {
    if (
      !a->uninterruptible_spring && !jump_down &&
      player.body.vy_fp < kPlayerJumpReleaseClampVy
    ) {
      player.body.vy_fp = kPlayerJumpReleaseClampVy;
    }

    if (
      traits.can_glide && jump_pressed && player.body.vy_fp > 0 &&
      a->air_frames >= kToucanFlightMinFallFrames
    ) {
      player.body.vy_fp = kToucanInitialFlapVy;
      player.mode = GlidingMode{
        .flap_vy_fp = kToucanInitialFlapVy,
        .glide_timer = 0,
      };
      feedback.Emit(WorldEvent::kWingFlap);
    }
  } else if (auto* gl = std::get_if<GlidingMode>(&player.mode)) {
    if (input.down) {
      player.mode = AirborneMode{.jumped_since_grounded = true};
    } else {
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
  }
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
      player.body.vy_fp = std::min(player.body.vy_fp, kSmacksDiveVy);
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

}  // namespace

const CharacterTraits& TraitsForCharacter(assets::CharacterId id) noexcept {
  const auto idx = static_cast<std::size_t>(id);
  if (idx < kCharacterTraits.size()) {
    return kCharacterTraits[idx];
  }

  return kCharacterTraits[0];
}

bool PlayerState::WantLookDown() const noexcept {
  const auto* g = std::get_if<GroundedMode>(&mode);
  return g != nullptr && g->look_down_frames >= kLookDownHoldFrames;
}

int PlayerState::StandingHeight() const noexcept {
  return TraitsForCharacter(character).standing_height;
}

int PlayerState::CurrentHeight() const noexcept {
  const int base = StandingHeight();
  const auto* g = std::get_if<GroundedMode>(&mode);
  return (g != nullptr && g->ducking) ? (base / kDuckHeightDivisor) : base;
}

Box PlayerState::Hitbox() const noexcept {
  return body.Hitbox(kPlayerHalfWidth, CurrentHeight());
}

std::uint16_t PlayerState::SpriteId() const noexcept {
  bool apply_mirror = true;
  const std::uint16_t base = std::visit(
    Overloaded{
      [&apply_mirror](const ExitingDoorMode&) noexcept {
        apply_mirror = false;
        return kSpriteExitDoor;
      },
      [](const DyingMode&) noexcept { return kSpriteHurt; },
      [this](const ClimbingMode&) noexcept {
        return CyclingSpriteId(
          kSpriteCocoClimbFirst,
          kSpriteCocoClimbCount,
          anim_tick,
          kHangAnimDivisor
        );
      },
      [this](const HangingMode&) noexcept {
        return body.vx_fp != 0 ? CyclingSpriteId(
                                   kSpriteCocoHangFirst,
                                   kSpriteCocoHangCount,
                                   anim_tick,
                                   kHangAnimDivisor
                                 )
                               : kSpriteCocoHangFirst;
      },
      [this](const SwimmingMode&) noexcept {
        return CyclingSpriteId(
          kSpriteSwimFirst,
          kSpriteSwimCount,
          anim_tick,
          kSwimAnimDivisor
        );
      },
      [this](const GlidingMode&) noexcept {
        return body.vy_fp < 0 ? kSpriteToucanFlap : kSpriteToucanGlide;
      },
      [this](const AirborneMode&) noexcept {
        return body.vy_fp < 0 ? kSpriteJumpRise : kSpriteFall;
      },
      [this](const GroundedMode& g) noexcept -> std::uint16_t {
        if (g.ducking) {
          return kSpriteDuck;
        }

        if (g.sprinting && TraitsForCharacter(character).can_sprint) {
          return CyclingSpriteId(
            kSpriteSprintFirst,
            kSpriteSprintCount,
            anim_tick,
            kSprintAnimDivisor
          );
        }

        if (body.vx_fp != 0) {
          return CyclingSpriteId(
            0U,
            kSpriteWalkCount,
            anim_tick,
            kWalkAnimDivisor
          );
        }

        if (g.idle_frames >= kIdleTriggerFrames) {
          const std::size_t idx =
            static_cast<std::size_t>(
              (g.idle_frames - kIdleTriggerFrames) / kIdleAnimDivisor
            ) %
            kIdleAnimFrames.size();
          return kIdleAnimFrames[idx];
        }

        return kSpriteStand;
      },
    },
    mode
  );

  if (apply_mirror && facing < 0) {
    return static_cast<std::uint16_t>(base + kMirrorOffset);
  }

  return base;
}

bool PlayerState::IsVisible() const noexcept {
  if (invuln_timer > 0 && !milk_invincible && !IsDying()) {
    return (invuln_timer & kInvulnBlinkMask) == 0;
  }

  return true;
}

void PlayerState::EmitSprite(RenderQueue& queue) const {
  if (!IsVisible()) {
    return;
  }

  queue.Push(
    RenderLayer::kPlayer,
    SpriteBankId::kCharacter,
    SpriteId(),
    PixelX(),
    PixelY()
  );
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
  player.body.x_fp = FixedFromPx(world_x);
  player.body.y_fp = FixedFromPx(world_y);
  player.health = std::clamp(health, kPlayerMinRespawnHealth, kPlayerMaxHealth);
}

void TeleportPlayerTo(PlayerState& player, int world_x, int world_y) noexcept {
  player.body.x_fp = FixedFromPx(world_x);
  player.body.y_fp = FixedFromPx(world_y);
  player.body.vx_fp = 0;
  player.body.vy_fp = 0;
  player.mode = AirborneMode{};
}

void SwitchPlayerCharacter(
  PlayerState& player,
  assets::CharacterId next_character
) noexcept {
  player.character = next_character;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->sprinting = false;
  } else if (auto* a = std::get_if<AirborneMode>(&player.mode)) {
    a->sprinting = false;
  } else if (player.IsActive()) {
    player.mode = AirborneMode{};
  }
}

void HealPlayer(PlayerState& player, int heal_hp) noexcept {
  if (heal_hp <= 0 || !player.IsActive()) {
    return;
  }

  player.health = std::min(kPlayerMaxHealth, player.health + heal_hp);
}

void GrantMilkInvincibility(PlayerState& player) noexcept {
  player.invuln_timer = kPlayerMilkInvulnFrames;
  player.milk_invincible = true;
}

void StartPlayerFall(PlayerState& player) noexcept {
  const bool sprinting = player.IsSprinting();
  player.mode = AirborneMode{
    .jumped_since_grounded = false,
    .sprinting = sprinting,
  };
}

bool ApplyPlayerDamage(
  PlayerState& player,
  int damage_hp,
  int source_x,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsActive() || player.invuln_timer > 0 || damage_hp <= 0) {
    return false;
  }

  feedback.Emit(WorldEvent::kPlayerHurt);
  player.health = std::max(0, player.health - damage_hp);
  if (player.health <= 0) {
    StartPlayerDeath(player);
    return true;
  }

  const int push_dir = player.PixelX() >= source_x ? 1 : -1;
  player.body.vx_fp = push_dir * kKnockbackVx;
  player.body.vy_fp = kKnockbackVy;
  player.invuln_timer = kPlayerHurtInvulnFrames;
  player.milk_invincible = false;
  player.mode = AirborneMode{.jumped_since_grounded = true};
  return true;
}

void LaunchPlayerSpring(
  PlayerState& player,
  std::int32_t impulse_vy_fp,
  bool uninterruptible
) noexcept {
  player.body.vy_fp = impulse_vy_fp;
  player.mode = AirborneMode{
    .jumped_since_grounded = true,
    .uninterruptible_spring = uninterruptible,
    .air_frames = 0,
  };
}

void StartPlayerDeath(PlayerState& player) noexcept {
  if (player.IsDying()) {
    return;
  }

  player.health = 0;
  player.body.vx_fp = kDeathDriftVx;
  player.body.vy_fp = kDeathLaunchVy;
  player.mode = DyingMode{.timer = kPlayerDeathDurationFrames};
}

void StartPlayerExitDoor(PlayerState& player) noexcept {
  player.body.vx_fp = 0;
  player.body.vy_fp = 0;
  player.mode = ExitingDoorMode{.timer = kPlayerExitDoorFrames};
}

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

  if (auto* climb = std::get_if<ClimbingMode>(&player.mode)) {
    StepClimbing(player, *climb, map, collision);
    return events;
  }

  if (std::holds_alternative<HangingMode>(player.mode)) {
    StepHanging(player, input, map, collision);
    return events;
  }

  if (std::holds_alternative<SwimmingMode>(player.mode)) {
    if (water_world_y.has_value()) {
      StepSwimming(
        player,
        input,
        map,
        collision,
        *water_world_y,
        jump_down,
        events,
        feedback
      );
      return events;
    }

    player.mode = AirborneMode{};
  }

  StepLandAndAirControl(
    player,
    input,
    map,
    collision,
    jump_down,
    jump_pressed,
    feedback
  );
  if (std::holds_alternative<ClimbingMode>(player.mode)) {
    return events;
  }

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
  } else if (auto* a = std::get_if<AirborneMode>(&player.mode)) {
    player.body.vy_fp =
      std::min(player.body.vy_fp + kPlayerGravity, kPlayerMaxFallVy);
    if (player.body.vy_fp > 0) {
      ++a->air_frames;
      a->uninterruptible_spring = false;
    }
  }

  if (StepVerticalCollision(player, input, map, collision, events, feedback)) {
    return events;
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

  return events;
}

}  // namespace kellogg::world
