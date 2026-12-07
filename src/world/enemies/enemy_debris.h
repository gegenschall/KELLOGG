#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_DEBRIS_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_DEBRIS_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "world/anim_sequence.h"
#include "world/camera.h"
#include "world/enemies/enemy_types.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"

namespace kellogg::world {

// Non-colliding visual debris spawned when an enemy is defeated: either the
// tumbling enemy body (Code3:0x9d7e / 0x767d, RenderLayer::kActors) or its
// flying spinning helmet/cap (Code3:0x9cb1 / 0x9dc9, RenderLayer::kPlayer).
struct EnemyDebris {
  KinematicBody body{};
  std::int32_t gravity_fp = 0;
  std::int32_t max_vy_fp = 0;
  AnimPlayer anim{};
  bool is_helmet = false;
};

// Self-contained pool of non-colliding enemy death tumble bodies and flying
// helmets, with deterministic LCG helmet velocity jitter.
class EnemyDebrisPool {
 public:
  void SpawnForDefeatedEnemy(const EnemyInstance& enemy);

  void Step(const CameraState& camera) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  void Clear() noexcept {
    debris_.clear();
  }

  [[nodiscard]] const std::vector<EnemyDebris>& Items() const noexcept {
    return debris_;
  }

  [[nodiscard]] std::size_t Count() const noexcept {
    return debris_.size();
  }

 private:
  static constexpr std::uint32_t kInitialRngSeed = 0x12345678U;

  std::vector<EnemyDebris> debris_;
  std::uint32_t rng_state_ = kInitialRngSeed;
};

}  // namespace kellogg::world

#endif
