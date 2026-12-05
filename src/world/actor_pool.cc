#include "world/actor_pool.h"

#include <cstddef>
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
namespace {

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};

}  // namespace

void ActorPool::PopulateFromArea(
  const assets::AreaData& area,
  const assets::TileMap& map,
  const TileCollision& collision
) {
  *this = ActorPool{};

  for (const assets::AreaEntity& ent : area.entities) {
    const int ex = static_cast<int>(ent.x);
    const int ey = static_cast<int>(ent.y);

    if (IsDoorEntityType(ent.type_id)) {
      actors_.emplace_back(MakeDoorFromArea(ent, map, collision));
    } else if (IsPickupEntityType(ent.type_id)) {
      actors_.emplace_back(
        PickupActor{.x = ex,
          .y = ey,
          .type_id = ent.type_id,
          .collected = false}
      );
    } else if (IsCerealBoxEntityType(ent.type_id)) {
      actors_.emplace_back(CerealBoxActor{.x = ex, .y = ey, .broken = false});
    } else if (IsSpringFlowerEntityType(ent.type_id)) {
      actors_.emplace_back(
        SpringFlowerActor{.x = ex, .y = ey, .compress_offset = 0}
      );
    } else if (IsVanishingCloudEntityType(ent.type_id)) {
      actors_.emplace_back(VanishingCloudActor{.x = ex, .y = ey});
    }
  }
}

DoorInteraction ActorPool::TryInteractWithDoors(
  const WorldInput& input,
  PlayerState& player,
  const assets::AreaData& area,
  WorldFeedback& feedback
) noexcept {
  for (Actor& actor : actors_) {
    if (auto* door = std::get_if<DoorActor>(&actor)) {
      const DoorInteraction res =
        TryInteractDoor(*door, input, player, area, keys_mask_, feedback);
      if (res.kind != DoorInteractionKind::kNone) {
        return res;
      }
    }
  }

  return {};
}

std::size_t ActorPool::ActiveBubbleCount() const noexcept {
  std::size_t count = 0;
  for (const Actor& actor : actors_) {
    if (std::holds_alternative<WaterBubbleActor>(actor)) {
      ++count;
    }
  }

  return count;
}

void ActorPool::SpawnBubble(
  const PlayerState& player,
  WorldFeedback& feedback
) {
  if (ActiveBubbleCount() >= kMaxActiveBubbles) {
    return;
  }

  actors_.emplace_back(MakeWaterBubble(player));
  feedback.bubble_spawned = true;
}

void ActorPool::StepAll(
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  PlayerState& player,
  MovingPlatforms& platforms,
  TileEffects& tile_effects,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites,
  WorldFeedback& feedback
) {
  std::vector<BouncingFlakeActor> spawned_flakes;
  bool broke_box = false;

  for (std::size_t i = 0; i < actors_.size();) {
    bool keep = true;
    std::visit(
      Overloaded{
        [](DoorActor&) noexcept {},
        [&](PickupActor& item) noexcept {
          StepPickup(
            item,
            player,
            assets,
            cereal_sprites,
            keys_mask_,
            vitamins_mask_,
            feedback
          );
        },
        [&](CerealBoxActor& box) {
          if (!broke_box) {
            broke_box =
              StepCerealBox(box, player, assets, spawned_flakes, feedback);
          }
        },
        [&](BouncingFlakeActor& flake) noexcept {
          StepBouncingFlake(
            flake,
            map,
            collision,
            player,
            tile_effects,
            feedback
          );
        },
        [&](SpringFlowerActor& flower) noexcept {
          StepSpringFlower(flower, player, platforms, assets, feedback);
        },
        [&](VanishingCloudActor& cloud) noexcept {
          StepVanishingCloud(cloud, player, platforms, assets, feedback);
        },
        [&](WaterBubbleActor& bubble) noexcept {
          keep = StepWaterBubble(bubble, water_world_y);
        },
      },
      actors_[i]
    );

    if (!keep) {
      actors_.erase(actors_.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }

    ++i;
  }

  for (const BouncingFlakeActor& flake : spawned_flakes) {
    actors_.emplace_back(flake);
  }
}

void ActorPool::EmitSprites(
  RenderQueue& queue,
  const assets::GameplayAssets& assets,
  const assets::SpriteSheet& cereal_sprites
) const {
  for (const Actor& actor : actors_) {
    std::visit(
      Overloaded{
        [&](const DoorActor& door) {
          EmitDoorSprite(door, assets.doors_sprites, queue);
        },
        [&](const PickupActor& item) {
          EmitPickupSprite(item, assets, cereal_sprites, queue);
        },
        [&](const CerealBoxActor& box) {
          EmitCerealBoxSprite(box, assets, queue);
        },
        [&](const BouncingFlakeActor& flake) {
          EmitBouncingFlakeSprite(flake, cereal_sprites, queue);
        },
        [&](const SpringFlowerActor& flower) {
          EmitSpringFlowerSprite(flower, assets, queue);
        },
        [&](const VanishingCloudActor& cloud) {
          EmitVanishingCloudSprite(cloud, assets, queue);
        },
        [&](const WaterBubbleActor& bubble) {
          EmitWaterBubbleSprite(bubble, assets.bubble_sprites, queue);
        },
      },
      actor
    );
  }
}

void ActorPool::ClearBubbles() noexcept {
  std::erase_if(actors_, [](const Actor& actor) noexcept {
    return std::holds_alternative<WaterBubbleActor>(actor);
  });
}

}  // namespace kellogg::world
