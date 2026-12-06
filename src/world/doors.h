#ifndef KELLOGG_WORLD_DOORS_H_
#define KELLOGG_WORLD_DOORS_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

struct Door {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  std::uint8_t spawn_target = 0;
  std::uint8_t secret_warp_level = 0;
  bool unlocked = false;
};

// Static level portals: exit door (194), locked key doors (196..198),
// character-switch booth (199), and unlocked/secret warp doors (200).
// Returns pure DoorInteraction results; LevelWorld applies player transitions.
class DoorSystem {
 public:
  void PopulateFromArea(
    const assets::AreaData& area,
    const assets::TileMap& map,
    const TileCollision& collision
  );

  [[nodiscard]] DoorInteraction TryInteract(
    const WorldInput& input,
    const PlayerState& player,
    const assets::AreaData& area,
    LevelInventory& inventory,
    WorldFeedback& feedback
  ) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] const std::vector<Door>& Doors() const noexcept {
    return doors_;
  }

 private:
  std::vector<Door> doors_;
};

}  // namespace kellogg::world

#endif
