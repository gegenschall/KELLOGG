#ifndef KELLOGG_WORLD_MOVING_PLATFORMS_H_
#define KELLOGG_WORLD_MOVING_PLATFORMS_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_step_context.h"

namespace kellogg::world {

enum class PlatformPath : std::uint8_t {
  kHorizontal = 0,
  kVertical = 1,
  kSmallCircle = 2,
  kLargeCircle = 3,
};

struct MovingPlatform {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t vx_fp = 0;
  std::int32_t vy_fp = 0;
  std::int32_t dx_fp = 0;
  std::int32_t dy_fp = 0;
  int anchor_x = 0;
  int anchor_y = 0;
  int width = 0;
  std::uint16_t sprite_id = 0;
  PlatformPath path = PlatformPath::kHorizontal;
  bool spiked = false;
  bool auto_start = false;
  bool waiting = true;
  bool negate_orbit_x = true;
  bool orbit_phase_half = false;
  bool first_launch = true;
  int dir = 1;
  int pause_timer = 0;
  int regrab_cooldown = 0;
  bool player_was_riding = false;
};

// Solid moving platforms (H, V, small/large circular, spiked) matching
// START.EXE 1010:7bf1..8325. Riding state lives exclusively in
// GroundedMode::riding_platform_id so leaving GroundedMode (jump, spring, box
// bounce, damage, warp) dismounts automatically.
class MovingPlatforms {
 public:
  void PopulateFromArea(
    const assets::AreaData& area,
    const assets::TileMap& map,
    const TileCollision& collision
  );

  void ResetAll() noexcept;

  void StepAndCarry(WorldStepContext& ctx) noexcept;

  void ResolveRiding(WorldStepContext& ctx) noexcept;

  void EmitSprites(std::vector<SpriteDrawCmd>& queue) const;

  [[nodiscard]] const std::vector<MovingPlatform>& Platforms() const noexcept {
    return platforms_;
  }

 private:
  int platform_angle_ = 0;
  std::vector<MovingPlatform> platforms_;
};

}  // namespace kellogg::world

#endif
