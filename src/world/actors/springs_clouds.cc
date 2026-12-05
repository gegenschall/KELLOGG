#include "world/actors/springs_clouds.h"

#include <algorithm>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/ico.h"
#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/moving_platforms.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);

constexpr std::uint8_t kEntityVanishingCloud = 40;
constexpr std::uint8_t kEntitySpringFlower = 41;

constexpr std::uint16_t kSpriteSpringFlower = 0x019AU;
constexpr std::uint16_t kSpriteCloudFirst = 0x019DU;
constexpr std::uint16_t kSpriteCloudCount = 4U;

constexpr int kSpringCompressPx = 8;
constexpr int kFlowerHitWidth = 48;
constexpr int kFlowerHitHeight = 28;
constexpr int kCloudDissolveFrames = 30;
constexpr int kCloudRespawnFrames = 280;
constexpr int kCloudHitWidth = 32;
constexpr int kCloudHitHeight = 16;

}  // namespace

bool IsSpringFlowerEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntitySpringFlower;
}

bool IsVanishingCloudEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityVanishingCloud;
}

void StepSpringFlower(
  SpringFlowerActor& flower,
  PlayerState& player,
  MovingPlatforms& platforms,
  const assets::GameplayAssets& assets,
  WorldFeedback& feedback
) noexcept {
  if (flower.compress_offset > 0) {
    --flower.compress_offset;
  }

  if (!player.IsActive() || player.body.vy_fp < 0) {
    return;
  }

  const assets::SpriteFrame* flower_frame =
    assets.flower_sprites.Find(kSpriteSpringFlower);
  const Box fbox = SpriteWorldBox(
    flower_frame,
    flower.x,
    flower.y,
    kFlowerHitWidth,
    kFlowerHitHeight
  );
  if (BoxesOverlap(player.Hitbox(), fbox) && player.PixelY() <= fbox.bottom) {
    LaunchPlayerSpring(player, kPlayerSpringVy, true);
    platforms.ClearRiding();
    flower.compress_offset = kSpringCompressPx;
    feedback.spring_bounced = true;
  }
}

void EmitSpringFlowerSprite(
  const SpringFlowerActor& flower,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
) {
  queue.Push(
    RenderLayer::kActors,
    assets.flower_sprites,
    kSpriteSpringFlower,
    flower.x,
    flower.y + flower.compress_offset
  );
}

void StepVanishingCloud(
  VanishingCloudActor& cloud,
  PlayerState& player,
  MovingPlatforms& platforms,
  const assets::GameplayAssets& assets,
  WorldFeedback& feedback
) noexcept {
  if (cloud.vanished) {
    ++cloud.respawn_timer;
    if (cloud.respawn_timer >= kCloudRespawnFrames) {
      cloud.vanished = false;
      cloud.triggered = false;
      cloud.timer = 0;
      cloud.respawn_timer = 0;
    }

    return;
  }

  if (cloud.triggered) {
    ++cloud.timer;
    if (cloud.timer >= kCloudDissolveFrames) {
      cloud.vanished = true;
      cloud.respawn_timer = 0;
      return;
    }
  }

  if (!player.IsActive() || player.body.vy_fp < 0) {
    return;
  }

  const assets::SpriteFrame* cloud_frame =
    assets.cloud_sprites.Find(kSpriteCloudFirst);
  const Box cbox = SpriteWorldBox(
    cloud_frame,
    cloud.x,
    cloud.y,
    kCloudHitWidth,
    kCloudHitHeight
  );
  if (
    BoxesOverlap(player.Hitbox(), cbox) && player.PixelY() <= cbox.top + kTilePx
  ) {
    LaunchPlayerSpring(player, kPlayerJumpVy, false);
    platforms.ClearRiding();
    cloud.triggered = true;
    feedback.cloud_bounced = true;
  }
}

void EmitVanishingCloudSprite(
  const VanishingCloudActor& cloud,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
) {
  if (cloud.vanished) {
    return;
  }

  const std::uint16_t frame_off =
    cloud.triggered ? std::min(
                        static_cast<std::uint16_t>(
                          (cloud.timer * static_cast<int>(kSpriteCloudCount)) /
                          kCloudDissolveFrames
                        ),
                        static_cast<std::uint16_t>(kSpriteCloudCount - 1U)
                      )
                    : std::uint16_t{0U};
  queue.Push(
    RenderLayer::kActors,
    assets.cloud_sprites,
    static_cast<std::uint16_t>(kSpriteCloudFirst + frame_off),
    cloud.x,
    cloud.y
  );
}

}  // namespace kellogg::world
