#ifndef KELLOGG_WORLD_ACTORS_SPRINGS_CLOUDS_H_
#define KELLOGG_WORLD_ACTORS_SPRINGS_CLOUDS_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "world/moving_platforms.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::world {

struct SpringFlowerActor {
  int x = 0;
  int y = 0;
  int compress_offset = 0;
};

struct VanishingCloudActor {
  int x = 0;
  int y = 0;
  bool triggered = false;
  int timer = 0;
  bool vanished = false;
  int respawn_timer = 0;
};

[[nodiscard]] bool IsSpringFlowerEntityType(std::uint8_t type_id) noexcept;
[[nodiscard]] bool IsVanishingCloudEntityType(std::uint8_t type_id) noexcept;

void StepSpringFlower(
  SpringFlowerActor& flower,
  PlayerState& player,
  MovingPlatforms& platforms,
  const assets::GameplayAssets& assets,
  WorldFeedback& feedback
) noexcept;

void EmitSpringFlowerSprite(
  const SpringFlowerActor& flower,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
);

void StepVanishingCloud(
  VanishingCloudActor& cloud,
  PlayerState& player,
  MovingPlatforms& platforms,
  const assets::GameplayAssets& assets,
  WorldFeedback& feedback
) noexcept;

void EmitVanishingCloudSprite(
  const VanishingCloudActor& cloud,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
);

}  // namespace kellogg::world

#endif
