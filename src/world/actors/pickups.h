#ifndef KELLOGG_WORLD_ACTORS_PICKUPS_H_
#define KELLOGG_WORLD_ACTORS_PICKUPS_H_

#include <cstdint>
#include <vector>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"

namespace kellogg::world {

struct PickupActor {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  bool collected = false;
};

struct CerealBoxActor {
  int x = 0;
  int y = 0;
  bool broken = false;
};

struct BouncingFlakeActor {
  KinematicBody body{};
  int age = 0;
  bool collected = false;
};

[[nodiscard]] bool IsPickupEntityType(std::uint8_t type_id) noexcept;
[[nodiscard]] bool IsCerealBoxEntityType(std::uint8_t type_id) noexcept;

void StepPickup(
  PickupActor& item,
  PlayerState& player,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  std::uint8_t& keys_mask,
  std::uint8_t& vitamins_mask,
  WorldFeedback& feedback
) noexcept;

void EmitPickupSprite(
  const PickupActor& item,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  RenderQueue& queue
);

// Returns true if the box broke this tick (player bounced).
bool StepCerealBox(
  CerealBoxActor& box,
  PlayerState& player,
  const assets::GameplayAssets& assets,
  std::vector<BouncingFlakeActor>& spawned_flakes,
  WorldFeedback& feedback
);

void EmitCerealBoxSprite(
  const CerealBoxActor& box,
  const assets::GameplayAssets& assets,
  RenderQueue& queue
);

void StepBouncingFlake(
  BouncingFlakeActor& flake,
  const assets::TileMap& map,
  const TileCollision& collision,
  PlayerState& player,
  TileEffects& tile_effects,
  WorldFeedback& feedback
) noexcept;

void EmitBouncingFlakeSprite(
  const BouncingFlakeActor& flake,
  const assets::SpriteSheet& cereal_sprites,
  RenderQueue& queue
);

}  // namespace kellogg::world

#endif
