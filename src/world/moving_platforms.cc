#include "world/moving_platforms.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/camera.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr std::uint16_t kSpritePlatformBase = 0x012CU;
constexpr std::uint16_t kSpritePlatformSpikedOffset = 3U;

constexpr int kPlatformWideWidth = 48;
constexpr int kPlatformNarrowWidth = 32;
constexpr int kHalfDivisor = 2;
constexpr int kTileSnapMask = ~0x0F;
constexpr int kStepOffSlopeMarginPx = 10;
constexpr std::int32_t kFpFracMask = 0x0000FFFF;
constexpr std::int32_t kPlatformLinearSpeed = 0x00028000;  // 2.5 px/f
constexpr int kPlatformPauseFrames = 70;
constexpr int kPlatformAngleStep = 4;
constexpr int kPlatformAngleMask = 2047;
constexpr int kPlatformQuarterTurnAngle = 512;
constexpr int kPlatformHalfTurnAngle = 1024;
constexpr double kPlatformAnglePeriod = 2048.0;
constexpr double kTwoPiMultiplier = 2.0;
constexpr double kSineTableMaxAmp = 127.0;
constexpr std::int32_t kOrbitUnitScaleFp = 0x00008000;  // 0.5 px per sine unit
constexpr int kPlatformLandDepthPx = 12;
constexpr int kPlatformWaterMarginPx = 16;
constexpr int kPlatformRegrabCooldownFrames = 20;
constexpr int kSpikedPlatformDamageHp = 1;

// Active camera margins matching START.EXE 1010:7f6e, 80a7, 81a6:
// X in [cam_x - 256 .. cam_x + 576] (span 0x340),
// Y in [cam_y - 256 .. cam_y + 432] (span 0x2b0).
constexpr int kCullMarginPx = 256;
constexpr int kCullSpanX = 0x0340;
constexpr int kCullSpanY = 0x02B0;

struct PlatformTypeSpec {
  std::uint16_t sprite_offset;
  int width;
  PlatformPath path;
};

// Exact .ARE ID 71..82 init table from START.EXE FUN_1010_3efd (0xc2fe..0xc32a)
// and 1010:7ce3..7f10.
constexpr std::array<PlatformTypeSpec, 12> kPlatformSpecs = {{
  // 71..74: sprite 0x12D (narrow 32 px)
  {
    .sprite_offset = 1U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kHorizontal,
  },
  {
    .sprite_offset = 1U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kVertical,
  },
  {
    .sprite_offset = 1U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kSmallCircle,
  },
  {
    .sprite_offset = 1U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kLargeCircle,
  },
  // 75..78: sprite 0x12C (wide 48 px; tid 77 sets hitbox width 0x20 in 7e02)
  {
    .sprite_offset = 0U,
    .width = kPlatformWideWidth,
    .path = PlatformPath::kHorizontal,
  },
  {
    .sprite_offset = 0U,
    .width = kPlatformWideWidth,
    .path = PlatformPath::kVertical,
  },
  {
    .sprite_offset = 0U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kSmallCircle,
  },
  {
    .sprite_offset = 0U,
    .width = kPlatformWideWidth,
    .path = PlatformPath::kLargeCircle,
  },
  // 79..82: sprite 0x12E (narrow 32 px; tid 80 sets hitbox width 0x30 in 7da4)
  {
    .sprite_offset = 2U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kHorizontal,
  },
  {
    .sprite_offset = 2U,
    .width = kPlatformWideWidth,
    .path = PlatformPath::kVertical,
  },
  {
    .sprite_offset = 2U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kSmallCircle,
  },
  {
    .sprite_offset = 2U,
    .width = kPlatformNarrowWidth,
    .path = PlatformPath::kLargeCircle,
  },
}};

[[nodiscard]] bool IsCircular(PlatformPath path) noexcept {
  return path == PlatformPath::kSmallCircle ||
         path == PlatformPath::kLargeCircle;
}

[[nodiscard]] std::int32_t OrbitOffsetFp(
  int angle_index,
  bool negate,
  bool large_radius
) noexcept {
  const double rad = (static_cast<double>(angle_index & kPlatformAngleMask) /
                       kPlatformAnglePeriod) *
                     (kTwoPiMultiplier * std::numbers::pi);
  auto sample =
    static_cast<std::int32_t>(std::lround(std::sin(rad) * kSineTableMaxAmp));
  if (negate) {
    sample = -sample;
  }

  std::int32_t offset_fp = sample * kOrbitUnitScaleFp;
  if (large_radius) {
    offset_fp += offset_fp / kHalfDivisor;
  }

  return offset_fp;
}

[[nodiscard]] std::pair<std::int32_t, std::int32_t> CircularPlatformPosition(
  const MovingPlatform& plat,
  int global_angle
) noexcept {
  const int phase = plat.orbit_phase_half ? kPlatformHalfTurnAngle : 0;
  const bool large = plat.path == PlatformPath::kLargeCircle;
  const std::int32_t ox_fp =
    OrbitOffsetFp(global_angle + phase, plat.negate_orbit_x, large);
  const std::int32_t oy_fp = OrbitOffsetFp(
    global_angle + kPlatformQuarterTurnAngle + phase,
    false,
    large
  );
  return {
    FixedFromPx(plat.anchor_x) + ox_fp,
    FixedFromPx(plat.anchor_y) + oy_fp,
  };
}

void ResetPlatformState(MovingPlatform& plat, int global_angle) noexcept {
  plat.vx_fp = 0;
  plat.vy_fp = 0;
  plat.dx_fp = 0;
  plat.dy_fp = 0;
  plat.waiting = !plat.auto_start;
  plat.first_launch = true;
  plat.dir = plat.path == PlatformPath::kVertical ? -1 : 1;
  plat.pause_timer = 0;
  plat.regrab_cooldown = 0;
  plat.player_was_riding = false;

  if (IsCircular(plat.path)) {
    const auto [cx_fp, cy_fp] = CircularPlatformPosition(plat, global_angle);
    plat.x_fp = cx_fp;
    plat.y_fp = cy_fp;
  } else {
    plat.x_fp = FixedFromPx(plat.anchor_x);
    plat.y_fp = FixedFromPx(plat.anchor_y);
  }
}

[[nodiscard]] bool IsWithinMapBounds(
  const MovingPlatform& plat,
  const assets::TileMap& map
) noexcept {
  const int px = PxFromFixed(plat.x_fp);
  const int py = PxFromFixed(plat.y_fp);
  const int map_px_w = static_cast<int>(map.width) * assets::kTilePx;
  const int map_px_h = static_cast<int>(map.height) * assets::kTilePx;
  return px >= 0 && py >= 0 && px < map_px_w && py < map_px_h;
}

[[nodiscard]] bool IsInActiveCameraWindow(
  const MovingPlatform& plat,
  const CameraState& camera
) noexcept {
  const int px = PxFromFixed(plat.x_fp);
  const int py = PxFromFixed(plat.y_fp);
  const int rel_x = px - camera.x + kCullMarginPx;
  const int rel_y = py - camera.y + kCullMarginPx;

  switch (plat.path) {
    case PlatformPath::kHorizontal:
      return rel_y >= 0 && rel_y <= kCullSpanY;
    case PlatformPath::kVertical:
      return rel_x >= 0 && rel_x <= kCullSpanX;
    case PlatformPath::kSmallCircle:
    case PlatformPath::kLargeCircle:
      return rel_x >= 0 && rel_x < kCullSpanX && rel_y >= 0 &&
             rel_y < kCullSpanY;
  }

  return true;
}

[[nodiscard]] std::int32_t SnapFpPixelKeepingFrac(
  std::int32_t value_fp,
  int snapped_px
) noexcept {
  return FixedFromPx(snapped_px) + (value_fp & kFpFracMask);
}

void StepHorizontalPlatform(
  MovingPlatform& plat,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (plat.pause_timer > 0) {
    --plat.pause_timer;
    return;
  }

  if (plat.vx_fp == 0) {
    const int px = PxFromFixed(plat.x_fp);
    const int py = PxFromFixed(plat.y_fp);
    bool go_right = true;
    if (plat.first_launch) {
      plat.first_launch = false;
      go_right = !collision.IsPlatformTurnaroundAt(map, px + plat.width, py);
    } else if (
      collision.IsPlatformTurnaroundAt(map, px - assets::kTilePx, py)
    ) {
      go_right = true;
    } else if (collision.IsPlatformTurnaroundAt(map, px + plat.width, py)) {
      go_right = false;
    } else {
      go_right = plat.dir != -1;
    }

    if (go_right) {
      plat.vx_fp = kPlatformLinearSpeed;
      plat.x_fp += kFpOne;
      plat.dir = 1;
    } else {
      plat.vx_fp = -kPlatformLinearSpeed;
      plat.x_fp -= kFpOne;
      plat.dir = -1;
    }

    return;
  }

  const int old_x = PxFromFixed(plat.x_fp);
  plat.x_fp += plat.vx_fp;
  const int new_x = PxFromFixed(plat.x_fp);
  if (((old_x ^ new_x) & kTileSnapMask) == 0) {
    return;
  }

  const int py = PxFromFixed(plat.y_fp);
  const int snapped_base = new_x & kTileSnapMask;
  if (plat.dir == 1) {
    const int probe_x = snapped_base + plat.width - assets::kTilePx;
    if (collision.IsPlatformTurnaroundAt(map, probe_x, py)) {
      plat.vx_fp = 0;
      plat.pause_timer = kPlatformPauseFrames;
      plat.x_fp = SnapFpPixelKeepingFrac(plat.x_fp, snapped_base);
    }
  } else {
    const int probe_x = snapped_base + assets::kTilePx;
    if (collision.IsPlatformTurnaroundAt(map, probe_x, py)) {
      plat.vx_fp = 0;
      plat.pause_timer = kPlatformPauseFrames;
      plat.x_fp = SnapFpPixelKeepingFrac(plat.x_fp, probe_x);
    }
  }
}

void StepVerticalPlatform(
  MovingPlatform& plat,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (plat.pause_timer > 0) {
    --plat.pause_timer;
    return;
  }

  if (plat.vy_fp == 0) {
    const int px = PxFromFixed(plat.x_fp);
    const int py = PxFromFixed(plat.y_fp);
    bool go_down = false;
    if (collision.IsPlatformTurnaroundAt(map, px, py + assets::kTilePx)) {
      go_down = false;
    } else if (
      collision.IsPlatformTurnaroundAt(map, px, py - assets::kTilePx)
    ) {
      go_down = true;
    } else {
      go_down = plat.dir == 1;
    }

    if (go_down) {
      plat.vy_fp = kPlatformLinearSpeed;
      plat.y_fp += kFpOne;
      plat.dir = 1;
    } else {
      plat.vy_fp = -kPlatformLinearSpeed;
      plat.y_fp -= kFpOne;
      plat.dir = -1;
    }

    return;
  }

  const int old_y = PxFromFixed(plat.y_fp);
  plat.y_fp += plat.vy_fp;
  const int new_y = PxFromFixed(plat.y_fp);
  if (((old_y ^ new_y) & kTileSnapMask) == 0) {
    return;
  }

  const int px = PxFromFixed(plat.x_fp);
  const int snapped_base = new_y & kTileSnapMask;
  if (plat.dir == 1) {
    if (collision.IsPlatformTurnaroundAt(map, px, snapped_base)) {
      plat.vy_fp = 0;
      plat.pause_timer = kPlatformPauseFrames;
      plat.y_fp = SnapFpPixelKeepingFrac(plat.y_fp, snapped_base);
    }
  } else {
    const int probe_y = snapped_base + assets::kTilePx;
    if (collision.IsPlatformTurnaroundAt(map, px, probe_y)) {
      plat.vy_fp = 0;
      plat.pause_timer = kPlatformPauseFrames;
      plat.y_fp = SnapFpPixelKeepingFrac(plat.y_fp, probe_y);
    }
  }
}

void CarryRidingPlayer(
  const MovingPlatform& plat,
  const WorldEnv& env,
  PlayerState& player
) noexcept {
  if (plat.dx_fp != 0) {
    const std::int32_t next_x_fp = player.body.x_fp + plat.dx_fp;
    const int probe_x = PxFromFixed(next_x_fp) +
                        (plat.dx_fp > 0 ? kPlayerHalfWidth : -kPlayerHalfWidth);
    if (!CheckWallCollision(
          env.map,
          env.collision,
          probe_x,
          player.body.PixelY(),
          player.CurrentHeight(),
          false
        )) {
      player.body.x_fp = next_x_fp;
    }
  }

  if (plat.dy_fp == 0) {
    return;
  }

  const std::int32_t next_y_fp = player.body.y_fp + plat.dy_fp;
  if (plat.dy_fp < 0) {
    std::optional<TileCoord> bumped;
    if (
      CheckCeilingCollision(
        env.map,
        env.collision,
        player.body.PixelX(),
        PxFromFixed(next_y_fp),
        player.CurrentHeight(),
        false,
        bumped
      )
    ) {
      StartPlayerFall(player);
      return;
    }
  }

  player.body.y_fp = next_y_fp;
}

void DismountToGroundOrFall(const WorldEnv& env, PlayerState& player) noexcept {
  auto* grounded = std::get_if<GroundedMode>(&player.mode);
  if (grounded == nullptr) {
    return;
  }

  grounded->riding_platform_id.reset();
  const int px = player.body.PixelX();
  const int py = player.body.PixelY();

  if (
    const auto slope = ProbeSlope(env.map, env.collision, px, py);
    slope.has_value() && py >= slope->surface_y &&
    py <= slope->surface_y + kStepOffSlopeMarginPx
  ) {
    player.body.y_fp = FixedFromPx(slope->surface_y);
    player.body.vy_fp = 0;
    grounded->slope_state = slope->dir;
    return;
  }

  std::optional<TileCoord> stood_tile;
  if (ProbeSolidFloor(env.map, env.collision, px, py, stood_tile)) {
    const int snapped_y = py & kSnapFloorMask;
    if (py <= snapped_y + assets::kTileHalfPx) {
      player.body.y_fp = FixedFromPx(snapped_y);
      player.body.vy_fp = 0;
      grounded->slope_state = 0;
      return;
    }
  }

  StartPlayerFall(player);
}

[[nodiscard]] bool IsPlatformSubmerged(
  int plat_y,
  std::optional<int> water_world_y
) noexcept {
  return water_world_y.has_value() &&
         plat_y > *water_world_y + kPlatformWaterMarginPx;
}

}  // namespace

void MovingPlatforms::PopulateFromArea(
  const assets::AreaData& area,
  const assets::TileMap& map,
  const TileCollision& collision
) {
  *this = MovingPlatforms{};

  for (const assets::AreaEntity& ent : area.entities) {
    if (
      ent.type_id < kEntityPlatformFirst || ent.type_id > kEntityPlatformLast
    ) {
      continue;
    }

    const int snapped_x = static_cast<int>(ent.x) & kTileSnapMask;
    const int snapped_y = static_cast<int>(ent.y) & kTileSnapMask;
    const int tx = snapped_x / assets::kTilePx;
    const int ty = snapped_y / assets::kTilePx;
    const auto spec_idx =
      static_cast<std::size_t>(ent.type_id - kEntityPlatformFirst);
    const PlatformTypeSpec& spec = kPlatformSpecs[spec_idx];

    const bool meta0 = collision.ReadMetaBit(map, tx, ty);
    const bool meta1 = collision.ReadMetaBit(map, tx + 1, ty);
    const bool meta2 = collision.ReadMetaBit(map, tx + 2, ty);

    MovingPlatform plat{};
    plat.anchor_x = snapped_x;
    plat.anchor_y = snapped_y;
    plat.width = spec.width;
    plat.path = spec.path;
    plat.spiked = meta2;
    plat.sprite_id = static_cast<std::uint16_t>(
      kSpritePlatformBase + spec.sprite_offset +
      (plat.spiked ? kSpritePlatformSpikedOffset : 0U)
    );
    plat.auto_start = IsCircular(plat.path) || meta0;
    plat.negate_orbit_x = !meta0;
    plat.orbit_phase_half = meta1;

    ResetPlatformState(plat, platform_angle_);
    platforms_.push_back(plat);
  }
}

void MovingPlatforms::ResetAll() noexcept {
  for (MovingPlatform& plat : platforms_) {
    ResetPlatformState(plat, platform_angle_);
  }
}

void MovingPlatforms::StepAndCarry(WorldStepContext& ctx) noexcept {
  platform_angle_ = (platform_angle_ + kPlatformAngleStep) & kPlatformAngleMask;
  const std::optional<std::size_t> riding_id = ctx.player.RidingPlatformId();

  for (std::size_t i = 0; i < platforms_.size(); ++i) {
    MovingPlatform& plat = platforms_[i];
    if (plat.regrab_cooldown > 0) {
      --plat.regrab_cooldown;
    }

    const std::int32_t old_x_fp = plat.x_fp;
    const std::int32_t old_y_fp = plat.y_fp;

    if (plat.waiting) {
      plat.dx_fp = 0;
      plat.dy_fp = 0;
      continue;
    }

    const bool is_rider_platform = riding_id.has_value() && *riding_id == i;
    if (
      !IsWithinMapBounds(plat, ctx.env.map) ||
      (!is_rider_platform && !IsInActiveCameraWindow(plat, ctx.env.camera))
    ) {
      if (is_rider_platform) {
        StartPlayerFall(ctx.player);
      }

      ResetPlatformState(plat, platform_angle_);
      continue;
    }

    switch (plat.path) {
      case PlatformPath::kHorizontal:
        StepHorizontalPlatform(plat, ctx.env.map, ctx.env.collision);
        break;
      case PlatformPath::kVertical:
        StepVerticalPlatform(plat, ctx.env.map, ctx.env.collision);
        break;
      case PlatformPath::kSmallCircle:
      case PlatformPath::kLargeCircle: {
        const auto [nx_fp, ny_fp] =
          CircularPlatformPosition(plat, platform_angle_);
        plat.x_fp = nx_fp;
        plat.y_fp = ny_fp;
        break;
      }
    }

    if (!IsWithinMapBounds(plat, ctx.env.map)) {
      if (is_rider_platform) {
        StartPlayerFall(ctx.player);
      }

      ResetPlatformState(plat, platform_angle_);
      continue;
    }

    plat.dx_fp = plat.x_fp - old_x_fp;
    plat.dy_fp = plat.y_fp - old_y_fp;
  }

  if (
    const std::optional<std::size_t> active_riding_id =
      ctx.player.RidingPlatformId();
    active_riding_id.has_value() && *active_riding_id < platforms_.size()
  ) {
    CarryRidingPlayer(platforms_[*active_riding_id], ctx.env, ctx.player);
  }
}

void MovingPlatforms::ResolveRiding(WorldStepContext& ctx) noexcept {
  PlayerState& player = ctx.player;
  const bool player_can_stand =
    player.IsActive() && !player.IsInWater() && player.body.vy_fp >= 0;
  std::optional<std::size_t> active_ride;

  if (
    const std::optional<std::size_t> riding_id = player.RidingPlatformId();
    riding_id.has_value() && *riding_id < platforms_.size()
  ) {
    const MovingPlatform& plat = platforms_[*riding_id];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int px = player.body.PixelX();

    if (
      !player_can_stand || IsPlatformSubmerged(plat_y, ctx.env.water_world_y) ||
      px <= plat_x || px >= plat_x + plat.width
    ) {
      DismountToGroundOrFall(ctx.env, player);
    } else {
      player.body.y_fp = plat.y_fp;
      player.body.vy_fp = 0;
      active_ride = riding_id;
    }
  } else if (player_can_stand) {
    const int px = player.body.PixelX();
    const int py = player.body.PixelY();

    for (std::size_t i = 0; i < platforms_.size(); ++i) {
      MovingPlatform& plat = platforms_[i];
      if (plat.regrab_cooldown > 0) {
        continue;
      }

      const int plat_x = PxFromFixed(plat.x_fp);
      const int plat_y = PxFromFixed(plat.y_fp);
      if (IsPlatformSubmerged(plat_y, ctx.env.water_world_y)) {
        continue;
      }

      if (
        px > plat_x && px < plat_x + plat.width && py >= plat_y &&
        py < plat_y + kPlatformLandDepthPx
      ) {
        plat.waiting = false;
        if (plat.spiked) {
          (void)ApplyPlayerDamage(
            player,
            kSpikedPlatformDamageHp,
            plat_x + (plat.width / kHalfDivisor),
            ctx.feedback
          );
          if (player.IsActive()) {
            LaunchPlayerSpring(player, kPlayerJumpVy, false);
          }

          break;
        }

        player.body.y_fp = plat.y_fp;
        player.body.vy_fp = 0;
        const bool sprinting = player.IsSprinting();
        player.mode = GroundedMode{
          .riding_platform_id = i,
          .sprinting = sprinting,
        };
        active_ride = i;
        break;
      }
    }
  }

  // Matches START.EXE 1010:82ff..8310: arm a per-platform 20-frame regrab
  // cooldown on the tick the player leaves a platform.
  for (std::size_t i = 0; i < platforms_.size(); ++i) {
    MovingPlatform& plat = platforms_[i];
    const bool riding_this = active_ride.has_value() && *active_ride == i;
    if (plat.player_was_riding && !riding_this) {
      plat.regrab_cooldown = kPlatformRegrabCooldownFrames;
    }

    plat.player_was_riding = riding_this;
  }
}

void MovingPlatforms::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const MovingPlatform& plat : platforms_) {
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kPlatform,
        .sprite_id = plat.sprite_id,
        .world_x = PxFromFixed(plat.x_fp),
        .world_y = PxFromFixed(plat.y_fp),
      }
    );
  }
}

}  // namespace kellogg::world
