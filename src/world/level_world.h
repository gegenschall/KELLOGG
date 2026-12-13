#ifndef KELLOGG_WORLD_LEVEL_WORLD_H_
#define KELLOGG_WORLD_LEVEL_WORLD_H_

#include <optional>
#include <vector>

#include "assets/game_ids.h"
#include "assets/level.h"
#include "engine/input_state.h"
#include "world/bosses/boss_system.h"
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

namespace kellogg::world {

struct WorldStepResult {
  WorldFeedback feedback{};
  DoorInteraction door{};
  std::optional<std::uint8_t> hint_trigger_id;
  bool death_finished = false;
  bool exit_door_finished = false;
  bool boss_defeated = false;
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
    int initial_timer_seconds = kInitialTimerSeconds,
    assets::BossId boss_id = assets::BossId::kNone
  );

  [[nodiscard]] WorldStepResult Step(const engine::InputState& input);

  void TeleportPlayer(int world_x, int world_y);
  void CloseDoors() noexcept;
  void RespawnAtStart(int health);
  void SwitchCharacter(assets::CharacterId next_character) noexcept;
  void RestoreFullHealth() noexcept;
  void GrantAllKeys() noexcept;

  void EmitSprites(std::vector<SpriteDrawCmd>& queue) const;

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

  [[nodiscard]] const EnemySystem& Enemies() const noexcept {
    return enemies_;
  }

  [[nodiscard]] const BossSystem& Boss() const noexcept {
    return boss_;
  }

  [[nodiscard]] int TimerSeconds() const noexcept {
    return timer_seconds_;
  }

  [[nodiscard]] bool TimedOut() const noexcept {
    return timed_out_;
  }

  [[nodiscard]] int WaterWaveOffset() const noexcept {
    return water_wave_offset_;
  }

  [[nodiscard]] std::optional<int> WaterWorldY() const noexcept {
    const std::optional<int> base = area_.WaterLine();
    if (!base.has_value()) {
      return std::nullopt;
    }

    return *base + water_wave_offset_;
  }

 private:
  assets::TileMap initial_map_;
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
  BossSystem boss_;
  WaterBubblePool bubbles_;
  HostileProjectilePool hostile_projectiles_;

  int initial_timer_seconds_ = kInitialTimerSeconds;
  int timer_seconds_ = kInitialTimerSeconds;
  int timer_ticks_ = 0;
  bool timed_out_ = false;
  int water_wave_phase_ = 0;
  int water_wave_offset_ = 0;
};

}  // namespace kellogg::world

#endif
