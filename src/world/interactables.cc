#include "world/interactables.h"

#include <array>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "world/anim_sequence.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/projectiles.h"
#include "world/render_queue.h"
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
constexpr std::int32_t kBoxStompReboundVy = -0x00028000;
constexpr int kSpringCompressPx = 8;
constexpr int kCloudDissolveFrames = 30;
constexpr int kCloudRespawnFrames = 280;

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

void LevelInteractables::Step(
  WorldStepContext& ctx,
  ProjectilePool& projectiles
) {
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
    if (box.broken || !player_active || player.body.vy_fp <= 0) {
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
      player.PixelY() > bbox.top + assets::kTilePx
    ) {
      continue;
    }

    box.broken = true;
    LaunchPlayerSpring(player, kBoxStompReboundVy, false);
    feedback.Emit(WorldEvent::kBoxBroken);
    projectiles.SpawnBoxFlakes(bbox.CenterX(), bbox.CenterY());
    break;
  }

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
    if (BoxesOverlap(player.Hitbox(), fbox) && player.PixelY() <= fbox.bottom) {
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
      player.PixelY() <= cbox.top + assets::kTilePx
    ) {
      LaunchPlayerSpring(player, kPlayerJumpVy, false);
      cloud.triggered = true;
      feedback.Emit(WorldEvent::kJump);
    }
  }
}

void LevelInteractables::EmitSprites(RenderQueue& queue) const {
  for (const PickupItem& item : pickups_) {
    if (item.collected) {
      continue;
    }

    queue.Push(
      RenderLayer::kActors,
      PickupSpriteBank(item.type_id),
      PickupSpriteId(item.type_id),
      item.x,
      item.y
    );
  }

  for (const CerealBox& box : cereal_boxes_) {
    if (box.broken) {
      continue;
    }

    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kVitamin,
      kSpriteCerealBox,
      box.x,
      box.y
    );
  }

  for (const SpringFlower& flower : spring_flowers_) {
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kFlower,
      kSpriteSpringFlower,
      flower.x,
      flower.y + flower.compress_offset
    );
  }

  for (const VanishingCloud& cloud : vanishing_clouds_) {
    if (cloud.vanished) {
      continue;
    }

    const std::uint32_t anim_tick =
      cloud.triggered ? static_cast<std::uint32_t>(cloud.timer) : 0U;
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kCloud,
      kCloudDissolveClip.SpriteIdAtTick(anim_tick, /*facing=*/1, false),
      cloud.x,
      cloud.y
    );
  }
}

}  // namespace kellogg::world
