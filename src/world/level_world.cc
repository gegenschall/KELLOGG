#include "world/level_world.h"

#include <cmath>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "engine/tick_clock.h"
#include "world/camera.h"
#include "world/entity_ids.h"
#include "world/player/player_controller.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr int kTicksPerSecond = engine::kTickRateHz;
// START.EXE 1010:5079..5092: phase += 8 & 0x7FF, sin_table[phase] >> 5.
constexpr int kWaterWavePhaseStep = 8;
constexpr int kWaterWavePhaseMask = 2047;
constexpr double kWaterWavePeriod = 2048.0;
constexpr double kTwoPiMultiplier = 2.0;
constexpr double kSineTableMaxAmp = 127.0;
constexpr int kWaterWaveRightShift = 5;

[[nodiscard]] int ComputeWaterWaveOffset(int phase) noexcept {
  const double rad =
    (static_cast<double>(phase & kWaterWavePhaseMask) / kWaterWavePeriod) *
    (kTwoPiMultiplier * std::numbers::pi);
  const auto sample =
    static_cast<int>(std::lround(std::sin(rad) * kSineTableMaxAmp));
  return sample >> kWaterWaveRightShift;
}

}  // namespace

LevelWorld::LevelWorld(
  assets::WorldId world_id,
  assets::TileMap map,
  assets::AreaData area,
  assets::CharacterId initial_character,
  int initial_health,
  int initial_timer_seconds,
  assets::BossId boss_id
)
    : initial_map_(map),
      map_(std::move(map)),
      area_(std::move(area)),
      collision_(world_id),
      initial_timer_seconds_(initial_timer_seconds),
      timer_seconds_(initial_timer_seconds) {
  const int spawn_x = static_cast<int>(area_.spawns[0].WorldX());
  const int spawn_y = static_cast<int>(area_.spawns[0].WorldY());
  ResetPlayerAt(player_, initial_character, spawn_x, spawn_y, initial_health);
  SnapCameraToPoint(
    camera_,
    player_.body.PixelX(),
    player_.body.PixelY(),
    map_
  );

  tile_effects_.PopulateFromArea(area_, map_);
  platforms_.PopulateFromArea(area_, map_, collision_);
  doors_.PopulateFromArea(area_, map_, collision_);
  interactables_.PopulateFromArea(area_);
  enemies_.PopulateFromArea(area_);
  enemies_.SyncSpawnWindow(camera_, area_.WaterLine());
  boss_.Initialize(boss_id, area_.WaterLine());
}

WorldStepResult LevelWorld::Step(const engine::InputState& input) {
  WorldStepResult result{};

  water_wave_phase_ =
    (water_wave_phase_ + kWaterWavePhaseStep) & kWaterWavePhaseMask;
  water_wave_offset_ = ComputeWaterWaveOffset(water_wave_phase_);

  // Level timer (599 -> 0 s, 70 ticks/sec).
  if (player_.IsActive()) {
    ++timer_ticks_;
    if (timer_ticks_ >= kTicksPerSecond) {
      timer_ticks_ = 0;
      if (timer_seconds_ > 0) {
        --timer_seconds_;
      }

      if (timer_seconds_ == 0 && !timed_out_) {
        timed_out_ = true;
        StartPlayerDeath(player_);
        result.feedback.Emit(WorldEvent::kPlayerHurt);
      }
    }
  }

  WorldStepContext ctx{
    .env =
      {
        .map = map_,
        .collision = collision_,
        .camera = camera_,
        .water_world_y = WaterWorldY(),
      },
    .player = player_,
    .inventory = inventory_,
    .feedback = result.feedback,
  };

  const engine::InputState effective_input =
    boss_.LocksPlayerInput() ? engine::InputState{} : input;

  // Phase 0: Stationary door interaction before movement.
  result.door = doors_.TryInteract(ctx, effective_input, area_);
  if (result.door.kind == DoorInteractionKind::kExitDoor) {
    StartPlayerExitDoor(player_);
  } else if (result.door.kind != DoorInteractionKind::kNone) {
    return result;
  }

  // Phase 1: Solids (moving platforms step and carry riders).
  platforms_.StepAndCarry(ctx);

  // Phase 2: Player FSM and kinematics.
  const PlayerStepEvents events = StepPlayerController(ctx, effective_input);

  if (events.spawn_bubble) {
    bubbles_.Spawn(player_, result.feedback, enemies_.TrappedBubbleCount());
  }

  if (events.head_bumped_tile.has_value()) {
    tile_effects_.TriggerBlockAnimation(
      map_,
      events.head_bumped_tile->tx,
      events.head_bumped_tile->ty,
      true,
      result.feedback
    );
  }

  if (events.stood_on_tile.has_value()) {
    tile_effects_.TriggerBlockAnimation(
      map_,
      events.stood_on_tile->tx,
      events.stood_on_tile->ty,
      false,
      result.feedback
    );
  }

  // Pit death below playfield bottom (checked before camera update so the
  // camera locks immediately on pit death).
  if (
    player_.IsActive() && player_.body.PixelY() > camera_.y +
                                                    engine::kPlayfieldHeight +
                                                    assets::kTilePx
  ) {
    StartPlayerDeath(player_);
    result.feedback.Emit(WorldEvent::kPlayerHurt);
  }

  // Phase 3: Post-physics solids, tile effects, interactables, enemies, and
  // projectiles.
  platforms_.ResolveRiding(ctx);
  tile_effects_.Step(ctx, map_);
  interactables_.Step(ctx);
  enemies_.Step(ctx, hostile_projectiles_, bubbles_);
  result.boss_defeated = boss_.Step(ctx, map_);
  bubbles_.Step(ctx.env.water_world_y);
  hostile_projectiles_.Step(ctx);

  UpdateCamera(
    camera_,
    player_.body.PixelX(),
    player_.body.PixelY(),
    player_.WantLookDown(),
    player_.IsDying(),
    map_
  );
  enemies_.SyncSpawnWindow(camera_, area_.WaterLine());

  result.hint_trigger_id = events.hint_trigger_id;
  result.death_finished = events.death_finished;
  result.exit_door_finished = events.exit_door_finished;
  return result;
}

void LevelWorld::TeleportPlayer(int world_x, int world_y) {
  TeleportPlayerTo(player_, world_x, world_y);
  doors_.CloseAll();
  bubbles_.Clear();
  hostile_projectiles_.Clear();
  enemies_.OnTeleport();
  SnapCameraToPoint(
    camera_,
    player_.body.PixelX(),
    player_.body.PixelY(),
    map_
  );
  enemies_.SyncSpawnWindow(camera_, area_.WaterLine());
}

void LevelWorld::CloseDoors() noexcept {
  doors_.CloseAll();
}

void LevelWorld::RespawnAtStart(int health) {
  map_ = initial_map_;
  inventory_ = {};
  const int spawn_x = static_cast<int>(area_.spawns[0].WorldX());
  const int spawn_y = static_cast<int>(area_.spawns[0].WorldY());
  ResetPlayerAt(player_, player_.character, spawn_x, spawn_y, health);
  tile_effects_.PopulateFromArea(area_, map_);
  platforms_.ResetAll();
  doors_.PopulateFromArea(area_, map_, collision_);
  interactables_.PopulateFromArea(area_);
  bubbles_.Clear();
  hostile_projectiles_.Clear();
  enemies_.ResetAll();
  boss_.Reset(area_.WaterLine());
  timer_seconds_ = initial_timer_seconds_;
  timer_ticks_ = 0;
  timed_out_ = false;
  SnapCameraToPoint(
    camera_,
    player_.body.PixelX(),
    player_.body.PixelY(),
    map_
  );
  enemies_.SyncSpawnWindow(camera_, area_.WaterLine());
}

void LevelWorld::SwitchCharacter(assets::CharacterId next_character) noexcept {
  SwitchPlayerCharacter(player_, next_character);
}

void LevelWorld::RestoreFullHealth() noexcept {
  HealPlayer(player_, kPlayerMaxHealth);
}

void LevelWorld::GrantAllKeys() noexcept {
  inventory_.keys_mask = assets::kAllKeysMask;
}

void LevelWorld::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  doors_.EmitSprites(queue);
  platforms_.EmitSprites(queue);
  interactables_.EmitSprites(queue);
  enemies_.EmitSprites(queue);
  boss_.EmitSprites(queue);
  bubbles_.EmitSprites(queue);
  hostile_projectiles_.EmitSprites(queue);
  player_.EmitSprite(queue);
}

}  // namespace kellogg::world
