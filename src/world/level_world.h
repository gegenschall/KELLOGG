#ifndef KELLOGG_WORLD_LEVEL_WORLD_H_
#define KELLOGG_WORLD_LEVEL_WORLD_H_

#include <cstdint>
#include <optional>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "world/camera.h"
#include "world/doors.h"
#include "world/enemies/enemy_system.h"
#include "world/entity_ids.h"
#include "world/hostile_projectiles.h"
#include "world/interactables.h"
#include "world/moving_platforms.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/water_bubbles.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

struct WorldStepResult {
  WorldFeedback feedback{};
  DoorInteraction door{};
  bool death_finished = false;
  bool exit_door_finished = false;
};

// Complete 70 Hz gameplay simulation facade for a single loaded level.
// Owns the mutable tilemap, area metadata, player FSM, camera, timer,
// inventory, moving platforms, tile effects, doors, interactables, and
// transient projectiles, enforcing the 4-phase tick order in one place.
class LevelWorld {
 public:
  LevelWorld(
    assets::WorldId world_id,
    assets::TileMap map,
    assets::AreaData area,
    assets::CharacterId initial_character,
    int initial_health,
    int initial_timer_seconds = kInitialTimerSeconds
  );

  [[nodiscard]] WorldStepResult Step(const WorldInput& input);

  void TeleportPlayer(int world_x, int world_y);
  void RespawnAtStart(int health);
  void SwitchCharacter(assets::CharacterId next_character) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  [[nodiscard]] assets::WorldId WorldId() const noexcept {
    return world_id_;
  }

  [[nodiscard]] const assets::TileMap& Map() const noexcept {
    return map_;
  }

  [[nodiscard]] const assets::AreaData& Area() const noexcept {
    return area_;
  }

  [[nodiscard]] const PlayerState& Player() const noexcept {
    return player_;
  }

  [[nodiscard]] const CameraState& Camera() const noexcept {
    return camera_;
  }

  [[nodiscard]] const LevelInventory& Inventory() const noexcept {
    return inventory_;
  }

  [[nodiscard]] const MovingPlatforms& Platforms() const noexcept {
    return platforms_;
  }

  [[nodiscard]] const TileEffects& Effects() const noexcept {
    return tile_effects_;
  }

  [[nodiscard]] const DoorSystem& Doors() const noexcept {
    return doors_;
  }

  [[nodiscard]] const LevelInteractables& Interactables() const noexcept {
    return interactables_;
  }

  [[nodiscard]] const EnemySystem& Enemies() const noexcept {
    return enemies_;
  }

  [[nodiscard]] const WaterBubblePool& Bubbles() const noexcept {
    return bubbles_;
  }

  [[nodiscard]] const HostileProjectilePool&
  HostileProjectiles() const noexcept {
    return hostile_projectiles_;
  }

  [[nodiscard]] std::uint32_t TickCount() const noexcept {
    return tick_;
  }

  [[nodiscard]] int TimerSeconds() const noexcept {
    return timer_seconds_;
  }

  [[nodiscard]] bool TimedOut() const noexcept {
    return timed_out_;
  }

  [[nodiscard]] std::optional<int> WaterWorldY() const noexcept {
    return area_.WaterLine();
  }

 private:
  assets::WorldId world_id_ = assets::WorldId::kWorld1;
  assets::TileMap map_;
  assets::AreaData area_;
  TileCollision collision_;

  PlayerState player_;
  CameraState camera_;
  LevelInventory inventory_{};
  TileEffects tile_effects_;
  MovingPlatforms platforms_;
  DoorSystem doors_;
  LevelInteractables interactables_;
  EnemySystem enemies_;
  WaterBubblePool bubbles_;
  HostileProjectilePool hostile_projectiles_;

  std::uint32_t tick_ = 0;
  int initial_timer_seconds_ = kInitialTimerSeconds;
  int timer_seconds_ = kInitialTimerSeconds;
  int timer_ticks_ = 0;
  bool timed_out_ = false;
};

}  // namespace kellogg::world

#endif
