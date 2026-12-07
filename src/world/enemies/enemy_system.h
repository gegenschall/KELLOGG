#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_SYSTEM_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_SYSTEM_H_

#include <cstddef>
#include <optional>
#include <vector>

#include "assets/level.h"
#include "world/camera.h"
#include "world/enemies/enemy_debris.h"
#include "world/enemies/enemy_types.h"
#include "world/hostile_projectiles.h"
#include "world/render_queue.h"
#include "world/spawn_window.h"
#include "world/water_bubbles.h"
#include "world/world_step_context.h"

namespace kellogg::world {

// Manages camera-windowed enemy spawning, 70 Hz AI/combat stepping, defeat
// debris orchestration, and RenderQueue emission for all regular enemies.
class EnemySystem {
 public:
  void PopulateFromArea(const assets::AreaData& area);

  // Activates dormant enemies whose home lies inside CameraSpawnRect(camera).
  void SyncSpawnWindow(
    const CameraState& camera,
    std::optional<int> water_world_y
  );

  // Steps all active enemies, resolves player combat, spawns projectiles,
  // culls off-screen enemies, and updates defeat debris.
  void Step(
    WorldStepContext& ctx,
    HostileProjectilePool& hostile_projectiles,
    WaterBubblePool& bubbles
  );

  // Clears live enemies and debris on warp/door teleport; undefeated slots
  // return to dormant while defeated slots stay defeated.
  void OnTeleport() noexcept;

  // Resets all spawn slots to dormant and clears active enemies and debris
  // (e.g., on full level respawn).
  void ResetAll() noexcept;

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] const std::vector<EnemyInstance>&
  ActiveEnemies() const noexcept {
    return active_;
  }

  [[nodiscard]] std::size_t ActiveCount() const noexcept {
    return active_.size();
  }

  [[nodiscard]] std::size_t TotalSpawnCount() const noexcept {
    return spawns_.Size();
  }

  [[nodiscard]] const SpawnWindow& Spawns() const noexcept {
    return spawns_;
  }

  [[nodiscard]] const std::vector<EnemyDebris>& Debris() const noexcept {
    return debris_.Items();
  }

  [[nodiscard]] std::size_t DebrisCount() const noexcept {
    return debris_.Count();
  }

  // Counts active Snorkeling Ants currently floating inside Smacks' bubbles
  // so WaterBubblePool enforces START.EXE's shared 2-bubble cap.
  [[nodiscard]] std::size_t TrappedBubbleCount() const noexcept;

 private:
  SpawnWindow spawns_;
  std::vector<EnemyInstance> active_;
  EnemyDebrisPool debris_;
};

}  // namespace kellogg::world

#endif
