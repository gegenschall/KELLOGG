#include "world/actors/pickups.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kHalfDivisor = 2;
constexpr int kFallbackBoxTiles = 2;

constexpr std::uint8_t kEntityGiantFlake = 101;
constexpr std::uint8_t kEntityCerealBox = 102;
constexpr std::uint8_t kEntityMilkBottle = 152;
constexpr std::uint8_t kEntityVitaminFirst = 157;
constexpr std::uint8_t kEntityVitaminLast = 162;
constexpr std::uint8_t kEntityMasterKey = 163;
constexpr std::uint8_t kEntityKey3 = 164;
constexpr std::uint8_t kEntityKey2 = 165;
constexpr std::uint8_t kEntityKey1 = 166;

constexpr std::uint16_t kSpriteBouncingFlakeFirst = 0x0190U;
constexpr std::uint16_t kSpriteBouncingFlakeCount = 8U;
constexpr std::uint16_t kSpriteGiantFlake = 0x0198U;
constexpr std::uint16_t kSpriteVitaminFirst = 0x0258U;
constexpr std::uint16_t kSpriteMasterKey = 0x025DU;
constexpr std::uint16_t kSpriteKey1 = 0x025EU;
constexpr std::uint16_t kSpriteKey2 = 0x025FU;
constexpr std::uint16_t kSpriteKey3 = 0x0260U;
constexpr std::uint16_t kSpriteMilkBottle = 0x0261U;
constexpr std::uint16_t kSpriteCerealBox = 0x0262U;

constexpr int kGiantFlakeHealHp = 6;
constexpr std::uint32_t kVitaminScorePoints = 50U;
constexpr std::uint8_t kMasterKeyMask = 0x07U;
constexpr std::uint8_t kKey1Mask = 0x01U;
constexpr std::uint8_t kKey2Mask = 0x02U;
constexpr std::uint8_t kKey3Mask = 0x04U;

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

const assets::SpriteFrame* PickupSpriteFrame(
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

}  // namespace

bool IsPickupEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityGiantFlake || type_id == kEntityMilkBottle ||
         (type_id >= kEntityVitaminFirst && type_id <= kEntityVitaminLast) ||
         (type_id >= kEntityMasterKey && type_id <= kEntityKey1);
}

bool IsCerealBoxEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityCerealBox;
}

void StepPickup(
  PickupActor& item,
  PlayerState& player,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  std::uint8_t& keys_mask,
  std::uint8_t& vitamins_mask,
  WorldFeedback& feedback
) noexcept {
  if (item.collected || !player.IsActive()) {
    return;
  }

  const assets::SpriteFrame* frame =
    PickupSpriteFrame(item.type_id, assets, cereal_sprites);
  const Box ibox = SpriteWorldBox(frame, item.x, item.y, kTilePx, kTilePx);
  if (!BoxesOverlap(player.Hitbox(), ibox)) {
    return;
  }

  item.collected = true;
  if (item.type_id == kEntityGiantFlake) {
    player.health =
      std::min(kPlayerMaxHealth, player.health + kGiantFlakeHealHp);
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
    vitamins_mask = static_cast<std::uint8_t>(vitamins_mask | bit);
    feedback.score_delta += kVitaminScorePoints;
    feedback.vitamin_collected = true;
  } else if (item.type_id == kEntityMasterKey) {
    keys_mask = static_cast<std::uint8_t>(keys_mask | kMasterKeyMask);
    feedback.healed_or_key = true;
  } else if (item.type_id == kEntityKey3) {
    keys_mask = static_cast<std::uint8_t>(keys_mask | kKey3Mask);
    feedback.healed_or_key = true;
  } else if (item.type_id == kEntityKey2) {
    keys_mask = static_cast<std::uint8_t>(keys_mask | kKey2Mask);
    feedback.healed_or_key = true;
  } else if (item.type_id == kEntityKey1) {
    keys_mask = static_cast<std::uint8_t>(keys_mask | kKey1Mask);
    feedback.healed_or_key = true;
  }
}

void EmitPickupSprite(
  const PickupActor& item,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  RenderQueue& queue
) {
  if (item.collected) {
    return;
  }

  queue.Push(
    RenderLayer::kActors,
    PickupSpriteFrame(item.type_id, assets, cereal_sprites),
    item.x,
    item.y
  );
}

bool StepCerealBox(
  CerealBoxActor& box,
  PlayerState& player,
  const assets::GameplayAssets& assets,
  std::vector<BouncingFlakeActor>& spawned_flakes,
  WorldFeedback& feedback
) {
  if (box.broken || !player.IsActive() || player.body.vy_fp <= 0) {
    return false;
  }

  const assets::SpriteFrame* box_frame =
    assets.vitamin_sprites.Find(kSpriteCerealBox);
  const Box bbox = SpriteWorldBox(
    box_frame,
    box.x,
    box.y,
    kTilePx * kFallbackBoxTiles,
    kTilePx * kFallbackBoxTiles
  );
  if (
    !BoxesOverlap(player.Hitbox(), bbox) || player.PixelY() > bbox.top + kTilePx
  ) {
    return false;
  }

  box.broken = true;
  LaunchPlayerSpring(player, kBoxStompReboundVy, false);
  feedback.box_broken = true;

  const int cx = (bbox.left + bbox.right) / kHalfDivisor;
  const int cy = (bbox.top + bbox.bottom) / kHalfDivisor;
  for (const FlakeVelocity& v : kBoxShatterVelocities) {
    spawned_flakes.push_back(
      {
        .body =
          {
            .x_fp = FixedFromPx(cx),
            .y_fp = FixedFromPx(cy),
            .vx_fp = v.vx_fp,
            .vy_fp = v.vy_fp,
          },
        .age = 0,
        .collected = false,
      }
    );
  }

  return true;
}

void EmitCerealBoxSprite(
  const CerealBoxActor& box,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
) {
  if (box.broken) {
    return;
  }

  queue.Push(
    RenderLayer::kActors,
    assets.vitamin_sprites,
    kSpriteCerealBox,
    box.x,
    box.y
  );
}

void StepBouncingFlake(
  BouncingFlakeActor& flake,
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerState& player,
  TileEffects& tile_effects,
  WorldFeedback& feedback
) noexcept {
  if (flake.collected) {
    return;
  }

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

  if (player.IsActive() && flake.age >= kBouncingFlakeCollectDelay) {
    const int fx = flake.body.PixelX();
    const int fy = flake.body.PixelY();
    const Box fbox{
      fx - kBouncingFlakeHalfSize,
      fy - kBouncingFlakeHalfSize,
      fx + kBouncingFlakeHalfSize,
      fy + kBouncingFlakeHalfSize,
    };
    if (BoxesOverlap(player.Hitbox(), fbox)) {
      flake.collected = true;
      tile_effects.RecordCollectedFlake(player, feedback);
    }
  }
}

void EmitBouncingFlakeSprite(
  const BouncingFlakeActor& flake,
  const assets::SpriteSheet& cereal_sprites,
  RenderQueue& queue
) {
  if (flake.collected) {
    return;
  }

  const auto sid = static_cast<std::uint16_t>(
    kSpriteBouncingFlakeFirst + static_cast<std::uint16_t>(
                                  (flake.age / kBouncingFlakeAnimPeriod) %
                                  static_cast<int>(kSpriteBouncingFlakeCount)
                                )
  );
  queue.Push(
    RenderLayer::kActors,
    cereal_sprites,
    sid,
    flake.body.PixelX(),
    flake.body.PixelY()
  );
}

}  // namespace kellogg::world
