#include "world/tile_effects.h"

#include <array>
#include <cstddef>
#include <cstdint>

#include "assets/ico.h"
#include "assets/level.h"
#include "assets/tile_bank.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

// Collectible tile slots (400..426 in TileBank).
constexpr std::uint16_t kFlakeTileStride = 8U;
constexpr std::uint16_t kFlakeTileBase =
  static_cast<std::uint16_t>(assets::TileBank::kCerealBaseSlot);
constexpr std::uint16_t kFlakeBackgroundBase = kFlakeTileBase + 24U;
constexpr int kFlakeAnimPeriodTicks = 6;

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
  const auto slot = static_cast<std::uint16_t>(
    kFlakeTileBase + flake.variant * kFlakeTileStride +
    static_cast<std::uint16_t>(anim_frame)
  );
  map.SetTileIndex(flake.tx, flake.ty, slot);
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

    const int tx = static_cast<int>(ent.x) / assets::kTilePx;
    const int ty = static_cast<int>(ent.y) / assets::kTilePx;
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

void TileEffects::TriggerBlockAnimation(
  assets::TileMap& map,
  int tx,
  int ty,
  bool from_below,
  WorldFeedback& feedback
) {
  if (!map.InBounds(tx, ty)) {
    return;
  }

  for (const AnimatedBlock& anim : animated_blocks_) {
    if (anim.tx == tx && anim.ty == ty) {
      return;
    }
  }

  const std::uint16_t tile_id = map.TryAt(tx, ty) & assets::kTileIndexMask;
  std::uint16_t start_tile = 0;
  std::uint16_t target_tile = 0;
  int step_dir = 0;

  if (TileCollision::IsHiddenBlockTile(tile_id)) {
    const auto variant = static_cast<std::size_t>(tile_id - kHiddenBlockFirst);
    start_tile = kHiddenBlockStart[variant];
    target_tile = kHiddenBlockEnd[variant];
    step_dir = -1;
  } else if (!from_below && TileCollision::IsCrumbleBlockTile(tile_id)) {
    const auto variant = static_cast<std::size_t>(tile_id - kCrumbleBlockFirst);
    start_tile = kCrumbleBlockStart[variant];
    target_tile = kCrumbleBlockEnd[variant];
    step_dir = 1;
  } else {
    return;
  }

  map.SetTileIndex(tx, ty, start_tile);
  animated_blocks_.push_back(
    {
      .tx = tx,
      .ty = ty,
      .current_tile = start_tile,
      .target_tile = target_tile,
      .step_dir = step_dir,
      .timer = kBlockAnimStepFrames,
    }
  );
  feedback.Emit(WorldEvent::kCrumbleBlock);
}

void TileEffects::Step(WorldStepContext& ctx, assets::TileMap& map) {
  PlayerState& player = ctx.player;
  LevelInventory& inventory = ctx.inventory;
  WorldFeedback& feedback = ctx.feedback;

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
    if (flake.collected || !map.InBounds(flake.tx, flake.ty)) {
      continue;
    }

    if (can_collect) {
      const int fx = flake.tx * assets::kTilePx;
      const int fy = flake.ty * assets::kTilePx;
      if (
        BoxesOverlap(pbox, {fx, fy, fx + assets::kTilePx, fy + assets::kTilePx})
      ) {
        flake.collected = true;
        const auto bg_slot =
          static_cast<std::uint16_t>(kFlakeBackgroundBase + flake.variant);
        map.SetTileIndex(flake.tx, flake.ty, bg_slot);
        HealPlayer(player, inventory.CollectFlake(feedback));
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
    map.SetTileIndex(anim.tx, anim.ty, anim.current_tile);
    ++i;
  }
}

}  // namespace kellogg::world
