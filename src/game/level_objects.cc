#include "game/level_objects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "game/input_state.h"
#include "game/player_physics.h"
#include "game/run_state.h"
#include "game/tile_collision.h"

namespace kellogg::game {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kHalfDivisor = 2;
constexpr int kFallbackBoxTiles = 2;

// Entity type IDs in .ARE files (Data6:0xc1e2).
constexpr std::uint8_t kEntityVanishingCloud = 40;
constexpr std::uint8_t kEntitySpringFlower = 41;
constexpr std::uint8_t kEntityPlatformFirst = 71;
constexpr std::uint8_t kEntityPlatformLast = 82;
constexpr std::uint8_t kEntityGiantFlake = 101;
constexpr std::uint8_t kEntityCerealBox = 102;
constexpr std::uint8_t kEntityFlake0 = 151;
constexpr std::uint8_t kEntityMilkBottle = 152;
constexpr std::uint8_t kEntityFlake1 = 153;
constexpr std::uint8_t kEntityFlake2 = 154;
constexpr std::uint8_t kEntityVitaminFirst = 157;
constexpr std::uint8_t kEntityVitaminLast = 162;
constexpr std::uint8_t kEntityMasterKey = 163;
constexpr std::uint8_t kEntityKey3 = 164;
constexpr std::uint8_t kEntityKey2 = 165;
constexpr std::uint8_t kEntityKey1 = 166;
constexpr std::uint8_t kEntityExitDoor = 194;
constexpr std::uint8_t kEntityLockedDoorFirst = 196;
constexpr std::uint8_t kEntityLockedDoorLast = 198;
constexpr std::uint8_t kEntitySwitchDoor = 199;
constexpr std::uint8_t kEntityUnlockedDoor = 200;

// Sprite IDs in shared object .SRB files.
constexpr std::uint16_t kSpriteBouncingFlakeFirst = 0x0190U;
constexpr std::uint16_t kSpriteBouncingFlakeCount = 8U;
constexpr std::uint16_t kSpriteGiantFlake = 0x0198U;
constexpr std::uint16_t kSpriteSpringFlower = 0x019AU;
constexpr std::uint16_t kSpriteCloudFirst = 0x019DU;
constexpr std::uint16_t kSpriteCloudCount = 4U;
constexpr std::uint16_t kSpritePlatformBase = 0x012CU;
constexpr std::uint16_t kSpritePlatformSpikedOffset = 3U;
constexpr std::uint16_t kSpriteVitaminFirst = 0x0258U;
constexpr std::uint16_t kSpriteMasterKey = 0x025DU;
constexpr std::uint16_t kSpriteKey1 = 0x025EU;
constexpr std::uint16_t kSpriteKey2 = 0x025FU;
constexpr std::uint16_t kSpriteKey3 = 0x0260U;
constexpr std::uint16_t kSpriteMilkBottle = 0x0261U;
constexpr std::uint16_t kSpriteCerealBox = 0x0262U;
constexpr std::uint16_t kSpriteDoorSwitchOpen = 0x03A3U;
constexpr std::uint16_t kSpriteDoorLockedFirst = 0x03A4U;
constexpr std::uint16_t kSpriteDoorUnlocked = 0x03A7U;
constexpr std::uint16_t kSpriteDoorSwitchClosed = 0x03A8U;
constexpr std::uint16_t kSpriteBubbleFirst = 0x008CU;
constexpr std::uint16_t kSpriteBubbleCount = 3U;

// Collectible tile slots (400..426 in TileBank).
constexpr std::uint16_t kFlakeTileStride = 8U;
constexpr std::uint16_t kFlakeTileBase = 400U;
constexpr std::uint16_t kFlakeBackgroundBase = 424U;
constexpr int kFlakeAnimPeriodTicks = 6;
constexpr int kFlakesPerHeal = 50;
constexpr int kFlakeHealHp = 2;
constexpr int kGiantFlakeHealHp = 6;
constexpr std::uint32_t kVitaminScorePoints = 50U;
constexpr std::uint8_t kMasterKeyMask = 0x07U;
constexpr std::uint8_t kKey1Mask = 0x01U;
constexpr std::uint8_t kKey2Mask = 0x02U;
constexpr std::uint8_t kKey3Mask = 0x04U;

// Animated hidden & crumbling blocks (W*ANI.ICO slots 0x1AB..0x1BF).
constexpr int kBlockAnimStepFrames = 9;
constexpr std::array<std::uint16_t, 3> kHiddenBlockStart = {
  0x01B0U,
  0x01B7U,
  0x01BEU,
};
constexpr std::array<std::uint16_t, 3> kHiddenBlockEnd = {
  0x01ABU,
  0x01B2U,
  0x01B9U,
};
constexpr std::array<std::uint16_t, 3> kCrumbleBlockStart = {
  0x01ACU,
  0x01B3U,
  0x01BAU,
};
constexpr std::array<std::uint16_t, 3> kCrumbleBlockEnd = {
  0x01B1U,
  0x01B8U,
  0x01BFU,
};

// Breakable box & bouncing flakes.
constexpr std::int32_t kBouncingFlakeGravity = 0x00003000;
constexpr std::int32_t kBouncingFlakeMaxVy = 0x00040000;
constexpr std::int32_t kBoxStompReboundVy = -0x00028000;
constexpr int kBouncingFlakeCollectDelay = 70;
constexpr int kBouncingFlakeAnimPeriod = 8;
constexpr int kBouncingFlakeBounceDivisor = 2;
constexpr std::int32_t kBouncingFlakeMinBounceVy = 0x00010000;
constexpr int kBouncingFlakeHalfSize = 8;

struct FlakeVelocity {
  std::int32_t vx_fp;
  std::int32_t vy_fp;
};

constexpr std::array<FlakeVelocity, 5> kBoxShatterVelocities = {{
  {-2 * kFpOne, -3 * kFpOne},
  {2 * kFpOne, -3 * kFpOne},
  {-1 * kFpOne, -2 * kFpOne},
  {1 * kFpOne, -2 * kFpOne},
  {0, -2 * kFpOne},
}};

// Spring flowers & vanishing clouds.
constexpr int kSpringCompressPx = 8;
constexpr int kFlowerHitWidth = 48;
constexpr int kFlowerHitHeight = 28;
constexpr int kCloudDissolveFrames = 30;
constexpr int kCloudRespawnFrames = 280;
constexpr int kCloudHitWidth = 32;
constexpr int kCloudHitHeight = 16;

// Moving platforms.
constexpr std::uint8_t kPlatformPathCount = 4U;
constexpr std::uint8_t kPlatformPathH = 0U;
constexpr std::uint8_t kPlatformPathV = 1U;
constexpr std::uint8_t kPlatformPathSmallCircle = 2U;
constexpr std::int32_t kPlatformLinearSpeed = 0x00028000;  // 2.5 px/f
constexpr int kPlatformPauseFrames = 70;
constexpr int kPlatformAngleStep = 4;
constexpr int kPlatformAngleMask = 2047;
constexpr int kPlatformHalfTurnAngle = 1024;
constexpr double kPlatformAnglePeriod = 2048.0;
constexpr double kTwoPiMultiplier = 2.0;
constexpr double kSmallCircleRadius = 64.0;
constexpr double kLargeCircleRadius = 96.0;
constexpr int kPlatformWideWidth = 48;
constexpr int kPlatformNarrowWidth = 32;
constexpr int kPlatformLandTolerancePx = 8;
constexpr int kPlatformRegrabCooldownFrames = 20;
constexpr int kSpikedPlatformDamageHp = 1;

// Doors & warps.
constexpr int kDoorInteractWidth = 32;
constexpr int kDoorInteractHeight = 50;
constexpr int kMaxWarpLevel = 21;

// Smacks underwater bubbles.
constexpr std::size_t kMaxActiveBubbles = 2;
constexpr std::int32_t kBubbleInitVx = 0x00028000;  // 2.5 px/f
constexpr std::int32_t kBubbleDecelX = 0x00000800;
constexpr std::int32_t kBubbleRiseVy = -0x00010000;  // -1.0 px/f
constexpr int kBubbleMaxAgeFrames = 180;
constexpr int kBubbleAnimPeriod = 15;
constexpr int kBubbleSpawnHeightOffset = 20;

struct Box {
  int left = 0;
  int top = 0;
  int right = 0;
  int bottom = 0;
};

bool BoxesOverlap(const Box& a, const Box& b) noexcept {
  return a.left < b.right && a.right > b.left && a.top < b.bottom &&
         a.bottom > b.top;
}

Box PlayerBox(const PlayerState& player) noexcept {
  const int px = player.PixelX();
  const int py = player.PixelY();
  return {
    .left = px - kPlayerHalfWidth,
    .top = py - player.CurrentHeight(),
    .right = px + kPlayerHalfWidth,
    .bottom = py,
  };
}

Box SpriteWorldBox(
  const assets::SpriteFrame* frame,
  int x,
  int y,
  int fallback_w,
  int fallback_h
) noexcept {
  if (frame == nullptr) {
    return {x, y, x + fallback_w, y + fallback_h};
  }

  const int left = x - static_cast<int>(frame->origin_x);
  const int top = y - static_cast<int>(frame->origin_y);
  return {
    .left = left,
    .top = top,
    .right = left + static_cast<int>(frame->width),
    .bottom = top + static_cast<int>(frame->height),
  };
}

std::uint16_t PickupSpriteId(std::uint8_t type_id) noexcept {
  if (type_id == kEntityGiantFlake) {
    return kSpriteGiantFlake;
  }

  if (type_id == kEntityMilkBottle) {
    return kSpriteMilkBottle;
  }

  if (type_id >= kEntityVitaminFirst && type_id <= kEntityVitaminLast) {
    return static_cast<std::uint16_t>(
      kSpriteVitaminFirst + (type_id - kEntityVitaminFirst)
    );
  }

  if (type_id == kEntityMasterKey) {
    return kSpriteMasterKey;
  }

  if (type_id == kEntityKey3) {
    return kSpriteKey3;
  }

  if (type_id == kEntityKey2) {
    return kSpriteKey2;
  }

  return kSpriteKey1;
}

int PlatformWidthForStyle(std::uint8_t style) noexcept {
  return style == 0 ? kPlatformWideWidth : kPlatformNarrowWidth;
}

std::pair<std::int32_t, std::int32_t> CircularPlatformPosition(
  const MovingPlatform& plat,
  int global_angle
) noexcept {
  const int signed_angle = plat.wait_or_ccw ? (-global_angle) : global_angle;
  const int phase_angle =
    (signed_angle + (plat.phase_or_reverse ? kPlatformHalfTurnAngle : 0)) &
    kPlatformAngleMask;
  const double rad = (static_cast<double>(phase_angle) / kPlatformAnglePeriod) *
                     (kTwoPiMultiplier * std::numbers::pi);
  const double radius = plat.path == kPlatformPathSmallCircle
                          ? kSmallCircleRadius
                          : kLargeCircleRadius;
  const double nx = static_cast<double>(plat.anchor_x) + std::cos(rad) * radius;
  const double ny = static_cast<double>(plat.anchor_y) + std::sin(rad) * radius;
  return {
    static_cast<std::int32_t>(nx * static_cast<double>(kFpOne)),
    static_cast<std::int32_t>(ny * static_cast<double>(kFpOne)),
  };
}

void StampFlakeTile(
  assets::TileMap& map,
  const FlakeTile& flake,
  int anim_frame
) noexcept {
  if (
    flake.tx < 0 || flake.ty < 0 || flake.tx >= static_cast<int>(map.width) ||
    flake.ty >= static_cast<int>(map.height)
  ) {
    return;
  }

  const std::size_t map_idx = static_cast<std::size_t>(flake.ty) * map.width +
                              static_cast<std::size_t>(flake.tx);
  const std::uint16_t flags = map.tiles[map_idx] & assets::kTileFlagMask;
  const auto slot = static_cast<std::uint16_t>(
    kFlakeTileBase + flake.variant * kFlakeTileStride +
    static_cast<std::uint16_t>(anim_frame)
  );
  map.tiles[map_idx] = static_cast<std::uint16_t>(flags | slot);
}

}  // namespace

void LevelObjects::Populate(
  const assets::AreaData& area,
  assets::TileMap& map,
  const TileCollision& collision
) {
  *this = LevelObjects{};

  for (const assets::AreaEntity& ent : area.entities) {
    const int ex = static_cast<int>(ent.x);
    const int ey = static_cast<int>(ent.y);
    const int tx = ex / kTilePx;
    const int ty = ey / kTilePx;

    if (
      ent.type_id == kEntityFlake0 || ent.type_id == kEntityFlake1 ||
      ent.type_id == kEntityFlake2
    ) {
      const std::uint8_t variant = ent.type_id == kEntityFlake0
                                     ? 0U
                                     : (ent.type_id == kEntityFlake1 ? 1U : 2U);
      const FlakeTile flake{
        .tx = tx,
        .ty = ty,
        .variant = variant,
        .collected = false,
      };
      flake_tiles_.push_back(flake);
      StampFlakeTile(map, flake, flake_anim_frame_);
    } else if (
      ent.type_id == kEntityGiantFlake || ent.type_id == kEntityMilkBottle ||
      (ent.type_id >= kEntityVitaminFirst &&
        ent.type_id <= kEntityVitaminLast) ||
      (ent.type_id >= kEntityMasterKey && ent.type_id <= kEntityKey1)
    ) {
      pickups_.push_back({ex, ey, ent.type_id, false});
    } else if (ent.type_id == kEntityCerealBox) {
      cereal_boxes_.push_back({ex, ey, false});
    } else if (ent.type_id == kEntitySpringFlower) {
      spring_flowers_.push_back({ex, ey, 0});
    } else if (ent.type_id == kEntityVanishingCloud) {
      vanishing_clouds_.push_back({ex, ey, false, 0, false, 0});
    } else if (
      ent.type_id >= kEntityPlatformFirst && ent.type_id <= kEntityPlatformLast
    ) {
      const auto idx =
        static_cast<std::uint8_t>(ent.type_id - kEntityPlatformFirst);
      MovingPlatform plat{};
      plat.anchor_x = ex;
      plat.anchor_y = ey;
      plat.style = static_cast<std::uint8_t>(idx / kPlatformPathCount);
      plat.path = static_cast<std::uint8_t>(idx % kPlatformPathCount);
      plat.wait_or_ccw = collision.ReadMetaBit(map, tx, ty);
      plat.phase_or_reverse = collision.ReadMetaBit(map, tx + 1, ty);
      plat.spiked = collision.ReadMetaBit(map, tx + 2, ty);
      plat.started = !plat.wait_or_ccw || plat.path >= kPlatformPathSmallCircle;
      plat.dir = plat.phase_or_reverse ? -1 : 1;
      if (plat.path >= kPlatformPathSmallCircle) {
        const auto [cx_fp, cy_fp] =
          CircularPlatformPosition(plat, platform_angle_);
        plat.x_fp = cx_fp;
        plat.y_fp = cy_fp;
      } else {
        plat.x_fp = FixedFromPx(ex);
        plat.y_fp = FixedFromPx(ey);
      }

      moving_platforms_.push_back(plat);
    } else if (
      ent.type_id == kEntityExitDoor ||
      (ent.type_id >= kEntityLockedDoorFirst &&
        ent.type_id <= kEntityLockedDoorLast) ||
      ent.type_id == kEntitySwitchDoor || ent.type_id == kEntityUnlockedDoor
    ) {
      DoorObject door{};
      door.x = ex;
      door.y = ey;
      door.type_id = ent.type_id;
      door.spawn_target = collision.ReadMeta5(map, tx, ty);
      door.secret_warp_level = collision.ReadMeta5(map, tx, ty + 1);
      door.unlocked =
        (ent.type_id == kEntityUnlockedDoor || ent.type_id == kEntityExitDoor);
      doors_.push_back(door);
    }
  }
}

void LevelObjects::AddFlake(
  PlayerState& player,
  RunState& run_state,
  ObjectStepFeedback& feedback
) noexcept {
  ++collected_flakes_;
  ++flakes_since_heal_;
  run_state.flakes = static_cast<std::uint16_t>(collected_flakes_);
  feedback.flake_collected = true;

  if (flakes_since_heal_ >= kFlakesPerHeal) {
    flakes_since_heal_ -= kFlakesPerHeal;
    player.health = std::min(kPlayerMaxHealth, player.health + kFlakeHealHp);
    run_state.health = player.health;
    feedback.healed_or_key = true;
  }
}

void LevelObjects::TriggerBlockAnimation(
  assets::TileMap& map,
  int tx,
  int ty,
  bool from_below,
  ObjectStepFeedback& feedback
) {
  if (
    tx < 0 || ty < 0 || tx >= static_cast<int>(map.width) ||
    ty >= static_cast<int>(map.height)
  ) {
    return;
  }

  for (const AnimatedBlock& anim : animated_blocks_) {
    if (anim.tx == tx && anim.ty == ty) {
      return;
    }
  }

  const std::size_t idx =
    static_cast<std::size_t>(ty) * map.width + static_cast<std::size_t>(tx);
  const std::uint16_t raw = map.tiles[idx];
  const std::uint16_t tile_id = raw & assets::kTileIndexMask;

  if (TileCollision::IsHiddenBlockTile(tile_id)) {
    const auto variant = static_cast<std::size_t>(tile_id - kHiddenBlockFirst);
    const std::uint16_t start_tile = kHiddenBlockStart[variant];
    map.tiles[idx] =
      static_cast<std::uint16_t>((raw & assets::kTileFlagMask) | start_tile);
    animated_blocks_.push_back(
      {
        .tx = tx,
        .ty = ty,
        .current_tile = start_tile,
        .target_tile = kHiddenBlockEnd[variant],
        .step_dir = -1,
        .timer = kBlockAnimStepFrames,
      }
    );
    feedback.crumble_block = true;
  } else if (!from_below && TileCollision::IsCrumbleBlockTile(tile_id)) {
    const auto variant = static_cast<std::size_t>(tile_id - kCrumbleBlockFirst);
    const std::uint16_t start_tile = kCrumbleBlockStart[variant];
    map.tiles[idx] =
      static_cast<std::uint16_t>((raw & assets::kTileFlagMask) | start_tile);
    animated_blocks_.push_back(
      {
        .tx = tx,
        .ty = ty,
        .current_tile = start_tile,
        .target_tile = kCrumbleBlockEnd[variant],
        .step_dir = 1,
        .timer = kBlockAnimStepFrames,
      }
    );
    feedback.crumble_block = true;
  }
}

void LevelObjects::StepMovingPlatforms(
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  platform_angle_ = (platform_angle_ + kPlatformAngleStep) & kPlatformAngleMask;

  for (MovingPlatform& plat : moving_platforms_) {
    const std::int32_t old_x_fp = plat.x_fp;
    const std::int32_t old_y_fp = plat.y_fp;

    if (!plat.started) {
      plat.dx_fp = 0;
      plat.dy_fp = 0;
      continue;
    }

    if (plat.path == kPlatformPathH || plat.path == kPlatformPathV) {
      if (plat.pause_timer > 0) {
        --plat.pause_timer;
      } else {
        const std::int32_t step = plat.dir * kPlatformLinearSpeed;
        if (plat.path == kPlatformPathH) {
          plat.x_fp += step;
        } else {
          plat.y_fp += step;
        }

        const int px = PxFromFixed(plat.x_fp);
        const int py = PxFromFixed(plat.y_fp);
        if (collision.IsPlatformTurnaroundAt(map, px, py)) {
          plat.dir = -plat.dir;
          plat.pause_timer = kPlatformPauseFrames;
        }
      }
    } else {
      const auto [nx_fp, ny_fp] =
        CircularPlatformPosition(plat, platform_angle_);
      plat.x_fp = nx_fp;
      plat.y_fp = ny_fp;
    }

    plat.dx_fp = plat.x_fp - old_x_fp;
    plat.dy_fp = plat.y_fp - old_y_fp;
  }
}

void LevelObjects::CarryRidingPlayer(PlayerState& player) const noexcept {
  if (!riding_platform_.has_value()) {
    return;
  }

  const MovingPlatform& plat = moving_platforms_[*riding_platform_];
  player.x_fp += plat.dx_fp;
  player.y_fp += plat.dy_fp;
  player.grounded = true;
  player.on_platform = true;
}

void LevelObjects::ResolveMovingPlatformRiding(
  PlayerState& player,
  ObjectStepFeedback& feedback
) noexcept {
  if (player.dying || player.exiting_door || player.in_water) {
    riding_platform_.reset();
    player.on_platform = false;
    return;
  }

  if (riding_platform_.has_value()) {
    if (!player.on_platform || player.vy_fp < 0) {
      riding_platform_.reset();
      player.on_platform = false;
      player.platform_regrab_cooldown = kPlatformRegrabCooldownFrames;
      return;
    }

    const MovingPlatform& plat = moving_platforms_[*riding_platform_];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int plat_w = PlatformWidthForStyle(plat.style);
    const int px = player.PixelX();

    if (
      px + kPlayerHalfWidth < plat_x || px - kPlayerHalfWidth > plat_x + plat_w
    ) {
      riding_platform_.reset();
      player.on_platform = false;
      player.grounded = false;
      return;
    }

    player.y_fp = FixedFromPx(plat_y);
    player.vy_fp = 0;
    player.grounded = true;
    player.on_platform = true;
    player.jumped_since_grounded = false;
    return;
  }

  if (player.vy_fp < 0 || player.platform_regrab_cooldown > 0) {
    return;
  }

  const int px = player.PixelX();
  const int py = player.PixelY();
  for (std::size_t i = 0; i < moving_platforms_.size(); ++i) {
    MovingPlatform& plat = moving_platforms_[i];
    const int plat_x = PxFromFixed(plat.x_fp);
    const int plat_y = PxFromFixed(plat.y_fp);
    const int plat_w = PlatformWidthForStyle(plat.style);

    if (
      px + kPlayerHalfWidth >= plat_x &&
      px - kPlayerHalfWidth <= plat_x + plat_w &&
      py >= plat_y - kPlatformLandTolerancePx &&
      py <= plat_y + kPlatformLandTolerancePx
    ) {
      if (plat.spiked) {
        if (player.invuln_timer == 0) {
          ApplyPlayerDamage(
            player,
            kSpikedPlatformDamageHp,
            plat_x + plat_w / kHalfDivisor
          );
          feedback.player_hurt = true;
        }

        return;
      }

      plat.started = true;
      riding_platform_ = i;
      player.y_fp = FixedFromPx(plat_y);
      player.vy_fp = 0;
      player.grounded = true;
      player.on_platform = true;
      player.jumped_since_grounded = false;
      player.gliding = false;
      player.air_frames = 0;
      return;
    }
  }
}

void LevelObjects::UpdateFlakeTiles(
  assets::TileMap& map,
  PlayerState& player,
  RunState& run_state,
  ObjectStepFeedback& feedback
) noexcept {
  ++flake_anim_tick_;
  bool advance_frame = false;
  if (flake_anim_tick_ >= kFlakeAnimPeriodTicks) {
    flake_anim_tick_ = 0;
    flake_anim_frame_ =
      (flake_anim_frame_ + 1) % static_cast<int>(kFlakeTileStride);
    advance_frame = true;
  }

  const Box pbox = PlayerBox(player);
  const bool can_collect = !player.dying && !player.exiting_door;

  for (FlakeTile& flake : flake_tiles_) {
    if (flake.collected) {
      continue;
    }

    if (
      flake.tx < 0 || flake.ty < 0 || flake.tx >= static_cast<int>(map.width) ||
      flake.ty >= static_cast<int>(map.height)
    ) {
      continue;
    }

    const std::size_t map_idx = static_cast<std::size_t>(flake.ty) * map.width +
                                static_cast<std::size_t>(flake.tx);
    const std::uint16_t flags = map.tiles[map_idx] & assets::kTileFlagMask;

    if (can_collect) {
      const int fx = flake.tx * kTilePx;
      const int fy = flake.ty * kTilePx;
      if (BoxesOverlap(pbox, {fx, fy, fx + kTilePx, fy + kTilePx})) {
        flake.collected = true;
        const auto bg_slot =
          static_cast<std::uint16_t>(kFlakeBackgroundBase + flake.variant);
        map.tiles[map_idx] = static_cast<std::uint16_t>(flags | bg_slot);
        AddFlake(player, run_state, feedback);
        continue;
      }
    }

    if (advance_frame) {
      StampFlakeTile(map, flake, flake_anim_frame_);
    }
  }
}

void LevelObjects::UpdateAnimatedBlocks(assets::TileMap& map) {
  for (std::size_t i = 0; i < animated_blocks_.size();) {
    AnimatedBlock& anim = animated_blocks_[i];
    --anim.timer;
    if (anim.timer > 0) {
      ++i;
      continue;
    }

    if (anim.current_tile == anim.target_tile) {
      animated_blocks_.erase(
        animated_blocks_.begin() + static_cast<std::ptrdiff_t>(i)
      );
      continue;
    }

    anim.current_tile = static_cast<std::uint16_t>(
      static_cast<int>(anim.current_tile) + anim.step_dir
    );
    anim.timer = kBlockAnimStepFrames;

    const std::size_t map_idx = static_cast<std::size_t>(anim.ty) * map.width +
                                static_cast<std::size_t>(anim.tx);
    const std::uint16_t flags = map.tiles[map_idx] & assets::kTileFlagMask;
    map.tiles[map_idx] = static_cast<std::uint16_t>(flags | anim.current_tile);
    ++i;
  }
}

void LevelObjects::UpdatePickups(
  PlayerState& player,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  RunState& run_state,
  ObjectStepFeedback& feedback
) noexcept {
  if (player.dying || player.exiting_door) {
    return;
  }

  const Box pbox = PlayerBox(player);
  for (PickupItem& item : pickups_) {
    if (item.collected) {
      continue;
    }

    const assets::SpriteFrame* frame =
      PickupSpriteFrame(item.type_id, assets, cereal_sprites);
    const Box ibox = SpriteWorldBox(frame, item.x, item.y, kTilePx, kTilePx);
    if (!BoxesOverlap(pbox, ibox)) {
      continue;
    }

    item.collected = true;
    if (item.type_id == kEntityGiantFlake) {
      player.health =
        std::min(kPlayerMaxHealth, player.health + kGiantFlakeHealHp);
      run_state.health = player.health;
      feedback.healed_or_key = true;
    } else if (item.type_id == kEntityMilkBottle) {
      player.invuln_timer = kPlayerMilkInvulnFrames;
      player.milk_invincible = true;
      feedback.healed_or_key = true;
    } else if (
      item.type_id >= kEntityVitaminFirst && item.type_id <= kEntityVitaminLast
    ) {
      const auto bit = static_cast<std::uint8_t>(
        1U << static_cast<unsigned>(item.type_id - kEntityVitaminFirst)
      );
      vitamins_mask_ = static_cast<std::uint8_t>(vitamins_mask_ | bit);
      run_state.score += kVitaminScorePoints;
      feedback.vitamin_collected = true;
    } else if (item.type_id == kEntityMasterKey) {
      keys_mask_ = static_cast<std::uint8_t>(keys_mask_ | kMasterKeyMask);
      feedback.healed_or_key = true;
    } else if (item.type_id == kEntityKey3) {
      keys_mask_ = static_cast<std::uint8_t>(keys_mask_ | kKey3Mask);
      feedback.healed_or_key = true;
    } else if (item.type_id == kEntityKey2) {
      keys_mask_ = static_cast<std::uint8_t>(keys_mask_ | kKey2Mask);
      feedback.healed_or_key = true;
    } else if (item.type_id == kEntityKey1) {
      keys_mask_ = static_cast<std::uint8_t>(keys_mask_ | kKey1Mask);
      feedback.healed_or_key = true;
    }
  }
}

void LevelObjects::UpdateCerealBoxesAndBouncingFlakes(
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerState& player,
  const assets::GameplayAssets& assets,
  RunState& run_state,
  ObjectStepFeedback& feedback
) {
  const Box pbox = PlayerBox(player);

  if (!player.dying && !player.exiting_door && player.vy_fp > 0) {
    const assets::SpriteFrame* box_frame =
      assets.vitamin_sprites.Find(kSpriteCerealBox);
    for (CerealBox& box : cereal_boxes_) {
      if (box.broken) {
        continue;
      }

      const Box bbox = SpriteWorldBox(
        box_frame,
        box.x,
        box.y,
        kTilePx * kFallbackBoxTiles,
        kTilePx * kFallbackBoxTiles
      );
      if (BoxesOverlap(pbox, bbox) && player.PixelY() <= bbox.top + kTilePx) {
        box.broken = true;
        player.vy_fp = kBoxStompReboundVy;
        player.grounded = false;
        player.jumped_since_grounded = true;
        feedback.box_broken = true;

        const int cx = (bbox.left + bbox.right) / kHalfDivisor;
        const int cy = (bbox.top + bbox.bottom) / kHalfDivisor;
        for (const FlakeVelocity& v : kBoxShatterVelocities) {
          bouncing_flakes_.push_back(
            {
              .x_fp = FixedFromPx(cx),
              .y_fp = FixedFromPx(cy),
              .vx_fp = v.vx_fp,
              .vy_fp = v.vy_fp,
              .age = 0,
              .collected = false,
            }
          );
        }

        break;
      }
    }
  }

  for (BouncingFlake& flake : bouncing_flakes_) {
    if (flake.collected) {
      continue;
    }

    ++flake.age;
    flake.vy_fp =
      std::min(flake.vy_fp + kBouncingFlakeGravity, kBouncingFlakeMaxVy);

    const std::int32_t next_x_fp = flake.x_fp + flake.vx_fp;
    const int next_x = PxFromFixed(next_x_fp);
    const int cur_y = PxFromFixed(flake.y_fp);
    if (collision.IsWallAt(map, next_x, cur_y)) {
      flake.vx_fp = -flake.vx_fp;
    } else {
      flake.x_fp = next_x_fp;
    }

    const std::int32_t next_y_fp = flake.y_fp + flake.vy_fp;
    const int next_y = PxFromFixed(next_y_fp);
    const int cur_x = PxFromFixed(flake.x_fp);
    if (flake.vy_fp > 0 && collision.IsSolidFloorAt(map, cur_x, next_y)) {
      if (flake.vy_fp > kBouncingFlakeMinBounceVy) {
        flake.vy_fp = -(flake.vy_fp / kBouncingFlakeBounceDivisor);
        flake.vx_fp /= kBouncingFlakeBounceDivisor;
      } else {
        flake.vy_fp = 0;
        flake.vx_fp = 0;
      }
    } else {
      flake.y_fp = next_y_fp;
    }

    if (
      !player.dying && !player.exiting_door &&
      flake.age >= kBouncingFlakeCollectDelay
    ) {
      const int fx = PxFromFixed(flake.x_fp);
      const int fy = PxFromFixed(flake.y_fp);
      const Box fbox{
        fx - kBouncingFlakeHalfSize,
        fy - kBouncingFlakeHalfSize,
        fx + kBouncingFlakeHalfSize,
        fy + kBouncingFlakeHalfSize,
      };
      if (BoxesOverlap(pbox, fbox)) {
        flake.collected = true;
        AddFlake(player, run_state, feedback);
      }
    }
  }
}

void LevelObjects::UpdateSpringsAndClouds(
  PlayerState& player,
  const assets::GameplayAssets& assets,
  ObjectStepFeedback& feedback
) noexcept {
  const Box pbox = PlayerBox(player);
  const bool can_bounce =
    !player.dying && !player.exiting_door && player.vy_fp >= 0;

  const assets::SpriteFrame* flower_frame =
    assets.flower_sprites.Find(kSpriteSpringFlower);
  for (SpringFlower& flower : spring_flowers_) {
    if (flower.compress_offset > 0) {
      --flower.compress_offset;
    }

    if (!can_bounce) {
      continue;
    }

    const Box fbox = SpriteWorldBox(
      flower_frame,
      flower.x,
      flower.y,
      kFlowerHitWidth,
      kFlowerHitHeight
    );
    if (BoxesOverlap(pbox, fbox) && player.PixelY() <= fbox.bottom) {
      LaunchPlayerSpring(player, kPlayerSpringVy, true);
      riding_platform_.reset();
      flower.compress_offset = kSpringCompressPx;
      feedback.spring_bounced = true;
    }
  }

  const assets::SpriteFrame* cloud_frame =
    assets.cloud_sprites.Find(kSpriteCloudFirst);
  for (VanishingCloud& cloud : vanishing_clouds_) {
    if (cloud.vanished) {
      ++cloud.respawn_timer;
      if (cloud.respawn_timer >= kCloudRespawnFrames) {
        cloud.vanished = false;
        cloud.triggered = false;
        cloud.timer = 0;
        cloud.respawn_timer = 0;
      }

      continue;
    }

    if (cloud.triggered) {
      ++cloud.timer;
      if (cloud.timer >= kCloudDissolveFrames) {
        cloud.vanished = true;
        cloud.respawn_timer = 0;
        continue;
      }
    }

    if (!can_bounce) {
      continue;
    }

    const Box cbox = SpriteWorldBox(
      cloud_frame,
      cloud.x,
      cloud.y,
      kCloudHitWidth,
      kCloudHitHeight
    );
    if (BoxesOverlap(pbox, cbox) && player.PixelY() <= cbox.top + kTilePx) {
      LaunchPlayerSpring(player, kPlayerJumpVy, false);
      riding_platform_.reset();
      cloud.triggered = true;
      feedback.cloud_bounced = true;
    }
  }
}

void LevelObjects::SpawnBubble(
  const PlayerState& player,
  ObjectStepFeedback& feedback
) {
  if (bubbles_.size() >= kMaxActiveBubbles) {
    return;
  }

  bubbles_.push_back(
    {
      .x_fp = player.x_fp,
      .y_fp = FixedFromPx(player.PixelY() - kBubbleSpawnHeightOffset),
      .vx_fp = player.facing * kBubbleInitVx,
      .age = 0,
    }
  );
  feedback.bubble_spawned = true;
}

void LevelObjects::UpdateBubbles(std::optional<int> water_world_y) {
  for (std::size_t i = 0; i < bubbles_.size();) {
    WaterBubble& b = bubbles_[i];
    ++b.age;
    b.x_fp += b.vx_fp;
    b.y_fp += kBubbleRiseVy;
    if (b.vx_fp > 0) {
      b.vx_fp = std::max(0, b.vx_fp - kBubbleDecelX);
    } else if (b.vx_fp < 0) {
      b.vx_fp = std::min(0, b.vx_fp + kBubbleDecelX);
    }

    const int by = PxFromFixed(b.y_fp);
    if (
      b.age >= kBubbleMaxAgeFrames ||
      (water_world_y.has_value() && by <= *water_world_y)
    ) {
      bubbles_.erase(bubbles_.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }

    ++i;
  }
}

DoorInteraction LevelObjects::TryInteractWithDoor(
  const InputState& input,
  PlayerState& player,
  const assets::AreaData& area,
  ObjectStepFeedback& feedback
) noexcept {
  if (
    !input.special_pressed || !player.grounded || player.vx_fp != 0 ||
    player.dying || player.exiting_door
  ) {
    return {};
  }

  const int px = player.PixelX();
  const int py = player.PixelY();

  for (DoorObject& door : doors_) {
    if (
      px < door.x || px > door.x + kDoorInteractWidth || py < door.y ||
      py > door.y + kDoorInteractHeight
    ) {
      continue;
    }

    if (door.type_id == kEntityExitDoor) {
      StartPlayerExitDoor(player);
      feedback.door_activated = true;
      return {.kind = DoorInteractionKind::kExitDoor};
    }

    if (door.type_id == kEntitySwitchDoor) {
      feedback.door_activated = true;
      return {.kind = DoorInteractionKind::kSwitchBooth};
    }

    if (
      door.type_id >= kEntityLockedDoorFirst &&
      door.type_id <= kEntityLockedDoorLast && !door.unlocked
    ) {
      const auto required_bit = static_cast<std::uint8_t>(
        1U << static_cast<unsigned>(door.type_id - kEntityLockedDoorFirst)
      );
      if ((keys_mask_ & required_bit) == 0U) {
        return {};
      }

      keys_mask_ = static_cast<std::uint8_t>(keys_mask_ & ~required_bit);
      door.unlocked = true;
    }

    if (
      door.secret_warp_level >= 1 && door.secret_warp_level <= kMaxWarpLevel
    ) {
      feedback.door_activated = true;
      return {
        .kind = DoorInteractionKind::kSecretWarp,
        .secret_warp_level = static_cast<int>(door.secret_warp_level),
      };
    }

    if (door.spawn_target < assets::kAreaSpawnCount) {
      const auto& dest = area.spawns[door.spawn_target];
      riding_platform_.reset();
      feedback.door_activated = true;
      return {
        .kind = DoorInteractionKind::kTeleport,
        .target_x = static_cast<int>(dest.WorldX()),
        .target_y = static_cast<int>(dest.WorldY()),
      };
    }
  }

  return {};
}

void LevelObjects::ClearTransientOnWarpOrRespawn() noexcept {
  riding_platform_.reset();
  bubbles_.clear();
}

const assets::SpriteFrame* LevelObjects::PickupSpriteFrame(
  std::uint8_t type_id,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites
) noexcept {
  const std::uint16_t sid = PickupSpriteId(type_id);
  if (type_id == kEntityGiantFlake) {
    return cereal_sprites.Find(sid);
  }

  if (type_id >= kEntityMasterKey && type_id <= kEntityKey1) {
    return assets.keys_sprites.Find(sid);
  }

  return assets.vitamin_sprites.Find(sid);
}

std::uint16_t LevelObjects::DoorSpriteId(const DoorObject& door) noexcept {
  if (door.type_id == kEntitySwitchDoor) {
    return kSpriteDoorSwitchClosed;
  }

  if (
    door.type_id >= kEntityLockedDoorFirst &&
    door.type_id <= kEntityLockedDoorLast && !door.unlocked
  ) {
    return static_cast<std::uint16_t>(
      kSpriteDoorLockedFirst + (door.type_id - kEntityLockedDoorFirst)
    );
  }

  if (door.type_id == kEntityExitDoor) {
    return kSpriteDoorSwitchOpen;
  }

  return kSpriteDoorUnlocked;
}

std::uint16_t LevelObjects::PlatformSpriteId(
  const MovingPlatform& plat
) noexcept {
  return static_cast<std::uint16_t>(
    kSpritePlatformBase + plat.style +
    (plat.spiked ? kSpritePlatformSpikedOffset : 0U)
  );
}

std::uint16_t LevelObjects::CloudSpriteId(
  const VanishingCloud& cloud
) noexcept {
  const std::uint16_t frame_off =
    cloud.triggered ? std::min(
                        static_cast<std::uint16_t>(
                          (cloud.timer * static_cast<int>(kSpriteCloudCount)) /
                          kCloudDissolveFrames
                        ),
                        static_cast<std::uint16_t>(kSpriteCloudCount - 1U)
                      )
                    : std::uint16_t{0U};
  return static_cast<std::uint16_t>(kSpriteCloudFirst + frame_off);
}

std::uint16_t LevelObjects::BouncingFlakeSpriteId(
  const BouncingFlake& flake
) noexcept {
  return static_cast<std::uint16_t>(
    kSpriteBouncingFlakeFirst + static_cast<std::uint16_t>(
                                  (flake.age / kBouncingFlakeAnimPeriod) %
                                  static_cast<int>(kSpriteBouncingFlakeCount)
                                )
  );
}

std::uint16_t LevelObjects::BubbleSpriteId(const WaterBubble& bubble) noexcept {
  return static_cast<std::uint16_t>(
    kSpriteBubbleFirst +
    static_cast<std::uint16_t>(
      (bubble.age / kBubbleAnimPeriod) % static_cast<int>(kSpriteBubbleCount)
    )
  );
}

std::uint16_t LevelObjects::SpringFlowerSpriteId() noexcept {
  return kSpriteSpringFlower;
}

std::uint16_t LevelObjects::CerealBoxSpriteId() noexcept {
  return kSpriteCerealBox;
}

}  // namespace kellogg::game
