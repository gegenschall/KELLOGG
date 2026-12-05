#ifndef KELLOGG_WORLD_ACTORS_DOORS_H_
#define KELLOGG_WORLD_ACTORS_DOORS_H_

#include <cstdint>

#include "assets/level.h"
#include "assets/srb.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

struct DoorActor {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  std::uint8_t spawn_target = 0;
  std::uint8_t secret_warp_level = 0;
  bool unlocked = false;
};

[[nodiscard]] bool IsDoorEntityType(std::uint8_t type_id) noexcept;

[[nodiscard]] DoorActor MakeDoorFromArea(
  const assets::AreaEntity& ent,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept;

[[nodiscard]] DoorInteraction TryInteractDoor(
  DoorActor& door,
  const WorldInput& input,
  PlayerState& player,
  const assets::AreaData& area,
  std::uint8_t& keys_mask,
  WorldFeedback& feedback
) noexcept;

void EmitDoorSprite(
  const DoorActor& door,
  const assets::SpriteSheet& doors_sprites,
  RenderQueue& queue
);

}  // namespace kellogg::world

#endif
