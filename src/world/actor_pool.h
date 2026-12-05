#ifndef KELLOGG_WORLD_ACTOR_POOL_H_
#define KELLOGG_WORLD_ACTOR_POOL_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/actors/bubbles.h"
#include "world/actors/doors.h"
#include "world/actors/pickups.h"
#include "world/actors/springs_clouds.h"
#include "world/moving_platforms.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

using Actor = std::variant<
  DoorActor,
  PickupActor,
  CerealBoxActor,
  BouncingFlakeActor,
  SpringFlowerActor,
  VanishingCloudActor,
  WaterBubbleActor>;

// Closed sum-type actor pool populated from .ARE entities. Adding new actor
// families (e.g. enemies, projectiles, bosses) extends Actor without changing
// GameplayScreen::Render().
class ActorPool {
 public:
  void PopulateFromArea(
    const assets::AreaData& area,
    const assets::TileMap& map,
    const TileCollision& collision
  );

  [[nodiscard]] DoorInteraction TryInteractWithDoors(
    const WorldInput& input,
    PlayerState& player,
    const assets::AreaData& area,
    WorldFeedback& feedback
  ) noexcept;

  void SpawnBubble(const PlayerState& player, WorldFeedback& feedback);

  void StepAll(
    const assets::TileMap& map,
    const TileCollision& collision,
    std::optional<int> water_world_y,
    PlayerState& player,
    MovingPlatforms& platforms,
    TileEffects& tile_effects,
    const assets::GameplayAssets& assets,
    const assets::SpriteSheet& cereal_sprites,
    WorldFeedback& feedback
  );

  void EmitSprites(
    RenderQueue& queue,
    const assets::GameplayAssets& assets,
    const assets::SpriteSheet& cereal_sprites
  ) const;

  void ClearBubbles() noexcept;

  [[nodiscard]] std::uint8_t KeysMask() const noexcept {
    return keys_mask_;
  }

  [[nodiscard]] std::uint8_t VitaminsMask() const noexcept {
    return vitamins_mask_;
  }

  [[nodiscard]] std::size_t ActiveBubbleCount() const noexcept;

  [[nodiscard]] const std::vector<Actor>& Actors() const noexcept {
    return actors_;
  }

 private:
  std::uint8_t keys_mask_ = 0;
  std::uint8_t vitamins_mask_ = 0;
  std::vector<Actor> actors_;
};

}  // namespace kellogg::world

#endif
