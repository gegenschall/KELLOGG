#ifndef KELLOGG_WORLD_PROJECTILES_H_
#define KELLOGG_WORLD_PROJECTILES_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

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

enum class HostileProjectileKind : std::uint8_t {
  kHorizontalShot,
  kBouncingArc,
};

struct HostileProjectile {
  HostileProjectileKind kind = HostileProjectileKind::kHorizontalShot;
  KinematicBody body{};
  int facing = 1;  // +1 right, -1 left
};

// Dynamic, transient world projectiles with bounded lifetimes: Smacks'
// underwater bubbles, cereal-box shatter flakes, and hostile enemy shots.
// Collected/expired entries are erased immediately so vectors never accumulate
// tombstones.
class ProjectilePool {
 public:
  void SpawnBubble(const PlayerState& player, WorldFeedback& feedback);
  void SpawnBoxFlakes(int center_x, int center_y);
  void SpawnEnemyHorizontalShot(int world_x, int world_y, int facing);
  void SpawnEnemyArcProjectile(int world_x, int world_y, int facing);

  // Consumes the first active Smacks bubble overlapping `target_box`, returning
  // true when a bubble was captured (used by underwater Snorkeling Ants).
  [[nodiscard]] bool ConsumeBubbleOverlapping(const Box& target_box) noexcept;

  void Step(WorldStepContext& ctx) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  void ClearBubbles() noexcept {
    bubbles_.clear();
  }

  void ClearHostileProjectiles() noexcept {
    hostile_.clear();
  }

  void ClearAll() noexcept {
    bubbles_.clear();
    bouncing_flakes_.clear();
    hostile_.clear();
  }

  [[nodiscard]] std::size_t ActiveBubbleCount() const noexcept {
    return bubbles_.size();
  }

  [[nodiscard]] std::size_t BouncingFlakeCount() const noexcept {
    return bouncing_flakes_.size();
  }

  [[nodiscard]] std::size_t HostileProjectileCount() const noexcept {
    return hostile_.size();
  }

  [[nodiscard]] const std::vector<WaterBubble>& Bubbles() const noexcept {
    return bubbles_;
  }

  [[nodiscard]] const std::vector<BouncingFlake>&
  BouncingFlakes() const noexcept {
    return bouncing_flakes_;
  }

  [[nodiscard]] const std::vector<HostileProjectile>&
  HostileProjectiles() const noexcept {
    return hostile_;
  }

 private:
  std::vector<WaterBubble> bubbles_;
  std::vector<BouncingFlake> bouncing_flakes_;
  std::vector<HostileProjectile> hostile_;
};

}  // namespace kellogg::world

#endif
