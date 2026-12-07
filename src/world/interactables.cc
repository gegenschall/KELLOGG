#include "world/interactables.h"

#include <array>
#include <cstdint>
#include <vector>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "world/anim_sequence.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr int kPickupHitWidth = assets::kTilePx;
constexpr int kPickupHitHeight = assets::kTilePx;
constexpr int kCerealBoxHitWidth = assets::kTilePx * 2;
constexpr int kCerealBoxHitHeight = assets::kTilePx * 2;
constexpr int kFlowerHitWidth = 48;
constexpr int kFlowerHitHeight = 28;
constexpr int kCloudHitWidth = 32;
constexpr int kCloudHitHeight = 16;

constexpr std::uint16_t kSpriteGiantFlake = 0x0198U;
constexpr std::uint16_t kSpriteSpringFlower = 0x019AU;
constexpr std::uint16_t kSpriteVitaminFirst = 0x0258U;
constexpr std::uint16_t kSpriteMasterKey = 0x025DU;
constexpr std::uint16_t kSpriteKey1 = 0x025EU;
constexpr std::uint16_t kSpriteKey2 = 0x025FU;
constexpr std::uint16_t kSpriteKey3 = 0x0260U;
constexpr std::uint16_t kSpriteMilkBottle = 0x0261U;
constexpr std::uint16_t kSpriteCerealBox = 0x0262U;

constexpr int kGiantFlakeHealHp = 6;
constexpr std::uint32_t kVitaminScorePoints = 50U;
constexpr int kSpringCompressPx = 8;
constexpr int kCloudDissolveFrames = 30;
constexpr int kCloudRespawnFrames = 280;

// Decoded bouncing cereal flake loop (Data6:0x651c, 8 frames, period 8 ticks).
constexpr std::uint32_t kBouncingFlakeAnimPeriod = 8U;
constexpr std::array<std::uint16_t, 8> kBouncingFlakeFrames = {
  0x0190U,
  0x0191U,
  0x0192U,
  0x0193U,
  0x0194U,
  0x0195U,
  0x0196U,
  0x0197U,
};
constexpr AnimClip kBouncingFlakeClip{
  .period_ticks = kBouncingFlakeAnimPeriod,
  .frames = kBouncingFlakeFrames,
  .mode = AnimMode::kLoop,
};

constexpr std::int32_t kBouncingFlakeGravity = 0x00003000;
constexpr std::int32_t kBouncingFlakeMaxVy = 0x00040000;
constexpr std::int32_t kBouncingFlakeMinBounceVy = 0x00010000;
constexpr int kBouncingFlakeBounceDivisor = 2;
constexpr int kBouncingFlakeCollectDelay = 70;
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

// Vanishing Cloud dissolve sequence (WOLKE.SRB, 0x019D..0x01A0, HOLD).
constexpr std::array<std::uint16_t, 4> kCloudDissolveSpriteIds = {
  0x019DU,
  0x019EU,
  0x019FU,
  0x01A0U,
};
constexpr std::uint32_t kCloudDissolveAnimPeriod =
  static_cast<std::uint32_t>(kCloudDissolveFrames) /
  static_cast<std::uint32_t>(kCloudDissolveSpriteIds.size());
constexpr AnimClip kCloudDissolveClip{
  .period_ticks = kCloudDissolveAnimPeriod,
  .frames = kCloudDissolveSpriteIds,
  .mode = AnimMode::kHold,
};

[[nodiscard]] bool IsPickupEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityGiantFlake || type_id == kEntityMilkBottle ||
         (type_id >= kEntityVitaminFirst && type_id <= kEntityVitaminLast) ||
         (type_id >= kEntityMasterKey && type_id <= kEntityKey1);
}

[[nodiscard]] std::uint8_t KeyMaskForEntity(std::uint8_t type_id) noexcept {
  switch (type_id) {
    case kEntityMasterKey:
      return assets::kAllKeysMask;
    case kEntityKey3:
      return assets::kKey3Bit;
    case kEntityKey2:
      return assets::kKey2Bit;
    case kEntityKey1:
      return assets::kKey1Bit;
    default:
      return 0;
  }
}

[[nodiscard]] SpriteBankId PickupSpriteBank(std::uint8_t type_id) noexcept {
  if (type_id == kEntityGiantFlake) {
    return SpriteBankId::kCereal;
  }

  if (type_id >= kEntityMasterKey && type_id <= kEntityKey1) {
    return SpriteBankId::kKeys;
  }

  return SpriteBankId::kVitamin;
}

[[nodiscard]] std::uint16_t PickupSpriteId(std::uint8_t type_id) noexcept {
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

}  // namespace

void LevelInteractables::PopulateFromArea(const assets::AreaData& area) {
  pickups_.clear();
  cereal_boxes_.clear();
  bouncing_flakes_.clear();
  spring_flowers_.clear();
  vanishing_clouds_.clear();

  for (const assets::AreaEntity& ent : area.entities) {
    const int ex = static_cast<int>(ent.x);
    const int ey = static_cast<int>(ent.y);

    if (IsPickupEntityType(ent.type_id)) {
      pickups_.push_back(
        {.x = ex, .y = ey, .type_id = ent.type_id, .collected = false}
      );
    } else if (ent.type_id == kEntityCerealBox) {
      cereal_boxes_.push_back({.x = ex, .y = ey, .broken = false});
    } else if (ent.type_id == kEntitySpringFlower) {
      spring_flowers_.push_back({.x = ex, .y = ey, .compress_offset = 0});
    } else if (ent.type_id == kEntityVanishingCloud) {
      vanishing_clouds_.push_back({.x = ex, .y = ey});
    }
  }
}

void LevelInteractables::SpawnBoxFlakes(int center_x, int center_y) {
  for (const FlakeVelocity& vel : kBoxShatterVelocities) {
    bouncing_flakes_.push_back(
      {
        .body =
          {
            .x_fp = FixedFromPx(center_x),
            .y_fp = FixedFromPx(center_y),
            .vx_fp = vel.vx_fp,
            .vy_fp = vel.vy_fp,
          },
        .age = 0,
      }
    );
  }
}

void LevelInteractables::Step(WorldStepContext& ctx) {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  PlayerState& player = ctx.player;
  LevelInventory& inventory = ctx.inventory;
  WorldFeedback& feedback = ctx.feedback;
  const bool player_active = player.IsActive();

  for (PickupItem& item : pickups_) {
    if (item.collected || !player_active) {
      continue;
    }

    const Box ibox{
      item.x,
      item.y,
      item.x + kPickupHitWidth,
      item.y + kPickupHitHeight,
    };
    if (!BoxesOverlap(player.Hitbox(), ibox)) {
      continue;
    }

    item.collected = true;
    if (item.type_id == kEntityGiantFlake) {
      HealPlayer(player, kGiantFlakeHealHp);
      feedback.Emit(WorldEvent::kHeal);
    } else if (item.type_id == kEntityMilkBottle) {
      GrantMilkInvincibility(player);
      feedback.Emit(WorldEvent::kHeal);
    } else if (
      item.type_id >= kEntityVitaminFirst && item.type_id <= kEntityVitaminLast
    ) {
      const auto bit = static_cast<std::uint8_t>(
        1U << static_cast<unsigned>(item.type_id - kEntityVitaminFirst)
      );
      inventory.vitamins_mask =
        static_cast<std::uint8_t>(inventory.vitamins_mask | bit);
      feedback.score_delta += kVitaminScorePoints;
      feedback.Emit(WorldEvent::kVitaminCollected);
    } else if (
      const std::uint8_t key_mask = KeyMaskForEntity(item.type_id);
      key_mask != 0U
    ) {
      inventory.keys_mask =
        static_cast<std::uint8_t>(inventory.keys_mask | key_mask);
      feedback.Emit(WorldEvent::kKeyPickup);
    }
  }

  for (CerealBox& box : cereal_boxes_) {
    if (box.broken || !player.IsFalling()) {
      continue;
    }

    const Box bbox{
      box.x,
      box.y,
      box.x + kCerealBoxHitWidth,
      box.y + kCerealBoxHitHeight,
    };
    if (
      !BoxesOverlap(player.Hitbox(), bbox) ||
      player.body.PixelY() > bbox.top + assets::kTilePx
    ) {
      continue;
    }

    box.broken = true;
    LaunchPlayerSpring(player, kPlayerStompReboundVy, false);
    feedback.Emit(WorldEvent::kBoxBroken);
    SpawnBoxFlakes(
      box.x + (kCerealBoxHitWidth / 2),
      box.y + (kCerealBoxHitHeight / 2)
    );
    break;
  }

  std::erase_if(bouncing_flakes_, [&](BouncingFlake& flake) noexcept {
    ++flake.age;
    StepBouncingBody(
      flake.body,
      kBouncingFlakeGravity,
      kBouncingFlakeMaxVy,
      kBouncingFlakeMinBounceVy,
      kBouncingFlakeBounceDivisor,
      map,
      collision
    );

    if (!player.IsActive() || flake.age < kBouncingFlakeCollectDelay) {
      return false;
    }

    const int fx = flake.body.PixelX();
    const int fy = flake.body.PixelY();
    const Box fbox{
      fx - kBouncingFlakeHalfSize,
      fy - kBouncingFlakeHalfSize,
      fx + kBouncingFlakeHalfSize,
      fy + kBouncingFlakeHalfSize,
    };
    if (!BoxesOverlap(player.Hitbox(), fbox)) {
      return false;
    }

    const int heal_hp = inventory.CollectFlake(feedback);
    if (heal_hp > 0) {
      HealPlayer(player, heal_hp);
    }

    return true;
  });

  for (SpringFlower& flower : spring_flowers_) {
    if (flower.compress_offset > 0) {
      --flower.compress_offset;
    }

    if (!player_active || player.body.vy_fp < 0) {
      continue;
    }

    const Box fbox{
      flower.x,
      flower.y,
      flower.x + kFlowerHitWidth,
      flower.y + kFlowerHitHeight,
    };
    if (
      BoxesOverlap(player.Hitbox(), fbox) && player.body.PixelY() <= fbox.bottom
    ) {
      LaunchPlayerSpring(player, kPlayerSpringVy, true);
      flower.compress_offset = kSpringCompressPx;
      feedback.Emit(WorldEvent::kSpringBounce);
    }
  }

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

    if (!player_active || player.body.vy_fp < 0) {
      continue;
    }

    const Box cbox{
      cloud.x,
      cloud.y,
      cloud.x + kCloudHitWidth,
      cloud.y + kCloudHitHeight,
    };
    if (
      BoxesOverlap(player.Hitbox(), cbox) &&
      player.body.PixelY() <= cbox.top + assets::kTilePx
    ) {
      LaunchPlayerSpring(player, kPlayerJumpVy, false);
      cloud.triggered = true;
      feedback.Emit(WorldEvent::kJump);
    }
  }
}

void LevelInteractables::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const PickupItem& item : pickups_) {
    if (item.collected) {
      continue;
    }

    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = PickupSpriteBank(item.type_id),
        .sprite_id = PickupSpriteId(item.type_id),
        .world_x = item.x,
        .world_y = item.y,
      }
    );
  }

  for (const CerealBox& box : cereal_boxes_) {
    if (box.broken) {
      continue;
    }

    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kVitamin,
        .sprite_id = kSpriteCerealBox,
        .world_x = box.x,
        .world_y = box.y,
      }
    );
  }

  for (const BouncingFlake& flake : bouncing_flakes_) {
    const std::uint16_t sid = kBouncingFlakeClip.SpriteIdAtTick(
      static_cast<std::uint32_t>(flake.age),
      /*facing=*/1,
      /*mirrorable=*/false
    );
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kCereal,
        .sprite_id = sid,
        .world_x = flake.body.PixelX(),
        .world_y = flake.body.PixelY(),
      }
    );
  }

  for (const SpringFlower& flower : spring_flowers_) {
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kFlower,
        .sprite_id = kSpriteSpringFlower,
        .world_x = flower.x,
        .world_y = flower.y + flower.compress_offset,
      }
    );
  }

  for (const VanishingCloud& cloud : vanishing_clouds_) {
    if (cloud.vanished) {
      continue;
    }

    const std::uint32_t anim_tick =
      cloud.triggered ? static_cast<std::uint32_t>(cloud.timer) : 0U;
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kCloud,
        .sprite_id =
          kCloudDissolveClip.SpriteIdAtTick(anim_tick, /*facing=*/1, false),
        .world_x = cloud.x,
        .world_y = cloud.y,
      }
    );
  }
}

}  // namespace kellogg::world
