#ifndef KELLOGG_GAME_PLAYER_PHYSICS_H_
#define KELLOGG_GAME_PLAYER_PHYSICS_H_

#include <cstdint>
#include <optional>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "game/tile_collision.h"

namespace kellogg::game {

// Fixed-point 16.16 physics constants from START.EXE Code3 (1010:4ee8..6688).
inline constexpr int kFpShift = 16;
inline constexpr std::int32_t kFpOne = 1 << kFpShift;
inline constexpr std::int32_t kPlayerAccelX = 0x00002000;       // 0.125 px/f^2
inline constexpr std::int32_t kPlayerDecelX = 0x00002000;       // 0.125 px/f^2
inline constexpr std::int32_t kPlayerGravity = 0x00002000;      // 0.125 px/f^2
inline constexpr std::int32_t kPlayerNormalMaxVx = 0x00018000;  // 1.5 px/f
inline constexpr std::int32_t kTonySprintMaxVx = 0x00030000;    // 3.0 px/f
inline constexpr std::int32_t kPlayerMaxFallVy = 0x00040000;    // 4.0 px/f
inline constexpr std::int32_t kPlayerJumpVy = -0x0004A000;      // -4.625 px/f
inline constexpr std::int32_t kPlayerJumpReleaseClampVy =
  -0x00020000;                                                // -2.0 px/f
inline constexpr std::int32_t kPlayerSpringVy = -0x00065000;  // -6.3125 px/f

inline constexpr int kPlayerHurtInvulnFrames = 210;
inline constexpr int kPlayerMilkInvulnFrames = 700;
inline constexpr int kPlayerDeathDurationFrames = 350;
inline constexpr int kPlayerExitDoorFrames = 70;
inline constexpr int kPlayerHalfWidth = 10;

[[nodiscard]] constexpr std::int32_t FixedFromPx(int px) noexcept {
  return static_cast<std::int32_t>(
    static_cast<std::int64_t>(px) * static_cast<std::int64_t>(kFpOne)
  );
}

[[nodiscard]] constexpr int PxFromFixed(std::int32_t fp) noexcept {
  return fp >> kFpShift;
}

struct TileCoord {
  int tx = 0;
  int ty = 0;
};

struct PlayerState {
  assets::CharacterId character = assets::CharacterId::kTony;
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t vx_fp = 0;
  std::int32_t vy_fp = 0;

  int facing = 1;  // +1 right, -1 left
  int health = kPlayerMaxHealth;
  int invuln_timer = 0;
  bool milk_invincible = false;

  bool grounded = false;
  bool on_platform = false;
  bool jumped_since_grounded = false;
  bool ducking = false;
  bool sprinting = false;
  bool uninterruptible_spring = false;
  bool in_water = false;

  // Toucan Sam flight & glide state
  bool gliding = false;
  std::int32_t flap_vy_fp = 0;
  int glide_timer = 0;

  // Coco hang & climb state
  bool hanging = false;
  int climb_timer = 0;
  int climb_dir = 0;  // +1 climbing up onto ledge, -1 climbing down underneath

  // Jump feel timers
  int air_frames = 0;
  int jump_held_frames = 0;
  int platform_regrab_cooldown = 0;

  // Idle & look-down camera timers
  int idle_frames = 0;
  int look_down_frames = 0;
  std::uint32_t anim_tick = 0;

  // Special sequence states
  bool dying = false;
  int death_timer = 0;
  bool exiting_door = false;
  int exit_door_timer = 0;

  [[nodiscard]] int PixelX() const noexcept {
    return PxFromFixed(x_fp);
  }

  [[nodiscard]] int PixelY() const noexcept {
    return PxFromFixed(y_fp);
  }

  [[nodiscard]] int StandingHeight() const noexcept;
  [[nodiscard]] int CurrentHeight() const noexcept;
  [[nodiscard]] int WaterOffset() const noexcept;
  [[nodiscard]] std::uint16_t SpriteId() const noexcept;
  [[nodiscard]] bool IsVisible() const noexcept;
};

struct PlayerStepEvents {
  bool jumped = false;
  bool flapped_or_splashed = false;
  bool spawn_bubble = false;
  bool hurt = false;
  bool death_finished = false;
  bool exit_door_finished = false;
  std::optional<TileCoord> head_bumped_tile;
  std::optional<TileCoord> stood_on_tile;
};

struct CameraState {
  int x = 0;
  int y = 0;
  int look_down_offset = 0;
};

void ResetPlayerAt(
  PlayerState& player,
  assets::CharacterId character,
  int world_x,
  int world_y,
  int health
) noexcept;

void ApplyPlayerDamage(
  PlayerState& player,
  int damage_hp,
  int source_x
) noexcept;

void LaunchPlayerSpring(
  PlayerState& player,
  std::int32_t impulse_vy_fp,
  bool uninterruptible
) noexcept;

void StartPlayerDeath(PlayerState& player) noexcept;
void StartPlayerExitDoor(PlayerState& player) noexcept;

PlayerStepEvents StepPlayerPhysics(
  PlayerState& player,
  const InputState& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  int camera_y
) noexcept;

void SnapCameraToPlayer(
  CameraState& camera,
  const PlayerState& player,
  const assets::TileMap& map
) noexcept;

void UpdateCamera(
  CameraState& camera,
  const PlayerState& player,
  const assets::TileMap& map
) noexcept;

}  // namespace kellogg::game

#endif
