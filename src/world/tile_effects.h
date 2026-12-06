#ifndef KELLOGG_WORLD_TILE_EFFECTS_H_
#define KELLOGG_WORLD_TILE_EFFECTS_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {

struct FlakeTile {
  int tx = 0;
  int ty = 0;
  std::uint8_t variant = 0;
  bool collected = false;
};

struct AnimatedBlock {
  int tx = 0;
  int ty = 0;
  std::uint16_t current_tile = 0;
  std::uint16_t target_tile = 0;
  int step_dir = 1;
  int timer = 0;
};

// Map-mutating tile systems: animated collectible flake tiles (400..426) and
// hidden/crumbling blocks stepped through W*ANI.ICO.
class TileEffects {
 public:
  void PopulateFromArea(const assets::AreaData& area, assets::TileMap& map);

  void TriggerBlockAnimation(
    assets::TileMap& map,
    int tx,
    int ty,
    bool from_below,
    WorldFeedback& feedback
  );

  // Accepts a mutable TileMap explicitly because WorldEnv::map is read-only.
  void Step(WorldStepContext& ctx, assets::TileMap& map);

  [[nodiscard]] const std::vector<FlakeTile>& FlakeTiles() const noexcept {
    return flake_tiles_;
  }

  [[nodiscard]] const std::vector<AnimatedBlock>&
  AnimatedBlocks() const noexcept {
    return animated_blocks_;
  }

 private:
  int flake_anim_tick_ = 0;
  int flake_anim_frame_ = 0;
  std::vector<FlakeTile> flake_tiles_;
  std::vector<AnimatedBlock> animated_blocks_;
};

}  // namespace kellogg::world

#endif
