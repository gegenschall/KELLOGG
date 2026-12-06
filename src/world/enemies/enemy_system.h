#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_SYSTEM_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_SYSTEM_H_

#include <cstddef>
#include <optional>
#include <vector>

#include "assets/level.h"
#include "world/camera.h"
#include "world/enemies/enemy_types.h"
#include "world/projectiles.h"
#include "world/render_queue.h"
#include "world/spawn_window.h"
#include "world/world_step_context.h"

namespace kellogg::world {

// Owns all regular enemies for a loaded level: camera-driven .ARE spawning,
// off-screen culling & respawn, 70 Hz per-archetype behavior updates, combat
// resolution against PlayerState, and Layer 1 sprite emission.
class EnemySystem {
 public:
  void PopulateFromArea(const assets::AreaData& area);

  // Activates dormant spawn slots inside CameraSpawnRect(camera). Shared-loop
  // enemies spawned at or below `water_world_y + 32` automatically convert into
  // underwater Snorkeling Ants (Code3:0x67f5).
  void SyncSpawnWindow(
    const CameraState& camera,
    std::optional<int> water_world_y
  );

  // Steps all active enemies, resolves bubble capture and player combat, and
  // culls living enemies outside CameraCullRect(ctx.env.camera) back to dormant
  // so they respawn on return.
  void Step(WorldStepContext& ctx, ProjectilePool& projectiles);

  // Despawns active enemies back to dormant while preserving defeated slots
  // (used on intra-level door teleports).
  void OnTeleport() noexcept;

  // Resets all spawn slots (including defeated) back to dormant and clears
  // active enemies (used on player respawn / level restart).
  void ResetAll() noexcept;

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] const std::vector<EnemyInstance>&
  ActiveEnemies() const noexcept {
    return active_;
  }

  [[nodiscard]] std::size_t ActiveCount() const noexcept {
    return active_.size();
  }

  [[nodiscard]] const std::vector<EnemyDebris>& Debris() const noexcept {
    return debris_;
  }

  [[nodiscard]] std::size_t DebrisCount() const noexcept {
    return debris_.size();
  }

  [[nodiscard]] const SpawnWindow& Spawns() const noexcept {
    return spawns_;
  }

 private:
  static constexpr std::uint32_t kInitialDebrisRngSeed = 0x12345678U;

  void SpawnDefeatDebris(const EnemyInstance& enemy);
  void StepDebris(const CameraState& camera) noexcept;

  SpawnWindow spawns_;
  std::vector<EnemyInstance> active_;
  std::vector<EnemyDebris> debris_;
  std::uint32_t debris_rng_state_ = kInitialDebrisRngSeed;
};

}  // namespace kellogg::world

#endif
