#ifndef KELLOGG_WORLD_MOVING_PLATFORMS_H_
#define KELLOGG_WORLD_MOVING_PLATFORMS_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"

namespace kellogg::world {

struct MovingPlatform {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t dx_fp = 0;
  std::int32_t dy_fp = 0;
  int anchor_x = 0;
  int anchor_y = 0;
  std::uint8_t style = 0;
  std::uint8_t path = 0;
  bool spiked = false;
  bool wait_or_ccw = false;
  bool phase_or_reverse = false;
  bool started = true;
  int dir = 1;
  int pause_timer = 0;
};

// Solid moving platforms (H, V, small/large circular, spiked). Riding state
// lives exclusively in GroundedMode::riding_platform_id so leaving
// GroundedMode (jump, spring, box bounce, damage, warp) dismounts
// automatically.
class MovingPlatforms {
 public:
  void PopulateFromArea(
    const assets::AreaData& area,
    const assets::TileMap& map,
    const TileCollision& collision
  );

  void StepAndCarry(
    const assets::TileMap& map,
    const TileCollision& collision,
    PlayerState& player
  ) noexcept;

  void ResolveRiding(PlayerState& player, WorldFeedback& feedback) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] const std::vector<MovingPlatform>& Platforms() const noexcept {
    return platforms_;
  }

 private:
  int platform_angle_ = 0;
  std::vector<MovingPlatform> platforms_;
};

}  // namespace kellogg::world

#endif
