#include "world/tile_effects.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/tile_collision.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);

constexpr std::uint8_t kEntityFlake0 = 151;
constexpr std::uint8_t kEntityFlake1 = 153;
constexpr std::uint8_t kEntityFlake2 = 154;

// Collectible tile slots (400..426 in TileBank).
constexpr std::uint16_t kFlakeTileStride = 8U;
constexpr std::uint16_t kFlakeTileBase = 400U;
constexpr std::uint16_t kFlakeBackgroundBase = 424U;
constexpr int kFlakeAnimPeriodTicks = 6;
constexpr int kFlakesPerHeal = 50;
constexpr int kFlakeHealHp = 2;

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

void TileEffects::PopulateFromArea(
  const assets::AreaData& area,
  assets::TileMap& map
) {
  *this = TileEffects{};

  for (const assets::AreaEntity& ent : area.entities) {
    if (
      ent.type_id != kEntityFlake0 && ent.type_id != kEntityFlake1 &&
      ent.type_id != kEntityFlake2
    ) {
      continue;
    }

    const int tx = static_cast<int>(ent.x) / kTilePx;
    const int ty = static_cast<int>(ent.y) / kTilePx;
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
  }
}

void TileEffects::RecordCollectedFlake(
  PlayerState& player,
  WorldFeedback& feedback
) noexcept {
  ++collected_flakes_;
  ++flakes_since_heal_;
  ++feedback.flakes_delta;
  feedback.flake_collected = true;

  if (flakes_since_heal_ >= kFlakesPerHeal) {
    flakes_since_heal_ -= kFlakesPerHeal;
    player.health = std::min(kPlayerMaxHealth, player.health + kFlakeHealHp);
    feedback.healed_or_key = true;
  }
}

void TileEffects::TriggerBlockAnimation(
  assets::TileMap& map,
  int tx,
  int ty,
  bool from_below,
  WorldFeedback& feedback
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

void TileEffects::Step(
  assets::TileMap& map,
  PlayerState& player,
  WorldFeedback& feedback
) {
  ++flake_anim_tick_;
  bool advance_frame = false;
  if (flake_anim_tick_ >= kFlakeAnimPeriodTicks) {
    flake_anim_tick_ = 0;
    flake_anim_frame_ =
      (flake_anim_frame_ + 1) % static_cast<int>(kFlakeTileStride);
    advance_frame = true;
  }

  const Box pbox = player.Hitbox();
  const bool can_collect = player.IsActive();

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
        RecordCollectedFlake(player, feedback);
        continue;
      }
    }

    if (advance_frame) {
      StampFlakeTile(map, flake, flake_anim_frame_);
    }
  }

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

}  // namespace kellogg::world
