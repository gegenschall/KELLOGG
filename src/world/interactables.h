#ifndef KELLOGG_WORLD_INTERACTABLES_H_
#define KELLOGG_WORLD_INTERACTABLES_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/player/player_state.h"
#include "world/projectiles.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::world {

struct PickupItem {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  bool collected = false;
};

struct CerealBox {
  int x = 0;
  int y = 0;
  bool broken = false;
};

struct SpringFlower {
  int x = 0;
  int y = 0;
  int compress_offset = 0;
};

struct VanishingCloud {
  int x = 0;
  int y = 0;
  bool triggered = false;
  int timer = 0;
  bool vanished = false;
  int respawn_timer = 0;
};

// Level-placed interactive props populated from .ARE: pickups (giant flakes,
// milk bottles, vitamins, keys), breakable cereal boxes, spring flowers, and
// vanishing clouds. Pure gameplay hitboxes with zero SpriteSheet dependencies.
class LevelInteractables {
 public:
  void PopulateFromArea(const assets::AreaData& area);

  void Step(
    PlayerState& player,
    LevelInventory& inventory,
    ProjectilePool& projectiles,
    WorldFeedback& feedback
  );

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] const std::vector<PickupItem>& Pickups() const noexcept {
    return pickups_;
  }

  [[nodiscard]] const std::vector<CerealBox>& CerealBoxes() const noexcept {
    return cereal_boxes_;
  }

  [[nodiscard]] const std::vector<SpringFlower>&
  SpringFlowers() const noexcept {
    return spring_flowers_;
  }

  [[nodiscard]] const std::vector<VanishingCloud>&
  VanishingClouds() const noexcept {
    return vanishing_clouds_;
  }

 private:
  std::vector<PickupItem> pickups_;
  std::vector<CerealBox> cereal_boxes_;
  std::vector<SpringFlower> spring_flowers_;
  std::vector<VanishingCloud> vanishing_clouds_;
};

}  // namespace kellogg::world

#endif
