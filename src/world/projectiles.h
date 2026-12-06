#ifndef KELLOGG_WORLD_PROJECTILES_H_
#define KELLOGG_WORLD_PROJECTILES_H_

#include <cstddef>
#include <optional>
#include <vector>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"

namespace kellogg::world {

inline constexpr std::size_t kMaxActiveBubbles = 2;

struct WaterBubble {
  KinematicBody body{};
  int age = 0;
};

struct BouncingFlake {
  KinematicBody body{};
  int age = 0;
};

// Dynamic, transient world projectiles with bounded lifetimes: Smacks'
// underwater bubbles and cereal-box shatter flakes. Collected/expired entries
// are erased immediately so vectors never accumulate tombstones.
class ProjectilePool {
 public:
  void SpawnBubble(const PlayerState& player, WorldFeedback& feedback);
  void SpawnBoxFlakes(int center_x, int center_y);

  void Step(
    const assets::TileMap& map,
    const TileCollision& collision,
    std::optional<int> water_world_y,
    PlayerState& player,
    LevelInventory& inventory,
    WorldFeedback& feedback
  ) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  void ClearBubbles() noexcept {
    bubbles_.clear();
  }

  void ClearAll() noexcept {
    bubbles_.clear();
    bouncing_flakes_.clear();
  }

  [[nodiscard]] std::size_t ActiveBubbleCount() const noexcept {
    return bubbles_.size();
  }

  [[nodiscard]] std::size_t BouncingFlakeCount() const noexcept {
    return bouncing_flakes_.size();
  }

  [[nodiscard]] const std::vector<WaterBubble>& Bubbles() const noexcept {
    return bubbles_;
  }

  [[nodiscard]] const std::vector<BouncingFlake>&
  BouncingFlakes() const noexcept {
    return bouncing_flakes_;
  }

 private:
  std::vector<WaterBubble> bubbles_;
  std::vector<BouncingFlake> bouncing_flakes_;
};

}  // namespace kellogg::world

#endif
