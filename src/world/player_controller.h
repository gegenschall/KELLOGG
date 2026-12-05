#ifndef KELLOGG_WORLD_PLAYER_CONTROLLER_H_
#define KELLOGG_WORLD_PLAYER_CONTROLLER_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {

// Shared player physics constants from START.EXE Code3 (1010:4ee8..6688).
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
inline constexpr int kDefaultStandingHeight = 40;
inline constexpr int kDefaultWaterOffset = 42;

enum class WaterPolicy : std::uint8_t {
  kDamage,
  kSwim,
  kFloat,
};

struct CharacterTraits {
  int standing_height = kDefaultStandingHeight;
  int water_offset = kDefaultWaterOffset;
  WaterPolicy water_policy = WaterPolicy::kDamage;
  bool can_sprint = false;
  bool can_glide = false;
  bool can_climb = false;
  bool can_bubble = false;
};

[[nodiscard]] const CharacterTraits& TraitsForCharacter(
  assets::CharacterId id
) noexcept;

// Explicit movement FSM states: each mode carries only its own state-local
// data so invalid flag combinations (including stale platform riding) are
// unrepresentable by construction.
struct GroundedMode {
  std::optional<std::size_t> riding_platform_id;
  int slope_state = 0;  // 0 = flat, +1 = '/' slope, -1 = '\' slope
  bool ducking = false;
  bool sprinting = false;
  int idle_frames = 0;
  int look_down_frames = 0;
};

struct AirborneMode {
  bool jumped_since_grounded = false;
  bool sprinting = false;
  bool uninterruptible_spring = false;
  int air_frames = 0;
};

struct GlidingMode {
  std::int32_t flap_vy_fp = 0;
  int glide_timer = 0;
};

struct SwimmingMode {};

struct HangingMode {};

struct ClimbingMode {
  int timer = 0;
  int dir = 0;  // +1 climbing up onto ledge, -1 climbing down underneath
};

struct DyingMode {
  int timer = 0;
};

struct ExitingDoorMode {
  int timer = 0;
};

using MoveMode = std::variant<
  GroundedMode,
  AirborneMode,
  GlidingMode,
  SwimmingMode,
  HangingMode,
  ClimbingMode,
  DyingMode,
  ExitingDoorMode>;

struct PlayerState {
  assets::CharacterId character = assets::CharacterId::kTony;
  KinematicBody body{};
  MoveMode mode = AirborneMode{};

  int facing = 1;  // +1 right, -1 left
  int health = kPlayerMaxHealth;
  int invuln_timer = 0;
  bool milk_invincible = false;

  int jump_held_frames = 0;
  int platform_regrab_cooldown = 0;
  std::uint32_t anim_tick = 0;

  [[nodiscard]] int PixelX() const noexcept {
    return body.PixelX();
  }

  [[nodiscard]] int PixelY() const noexcept {
    return body.PixelY();
  }

  [[nodiscard]] bool IsGrounded() const noexcept {
    return std::holds_alternative<GroundedMode>(mode);
  }

  [[nodiscard]] std::optional<std::size_t> RidingPlatformId() const noexcept {
    const auto* g = std::get_if<GroundedMode>(&mode);
    return g != nullptr ? g->riding_platform_id : std::nullopt;
  }

  [[nodiscard]] bool IsOnPlatform() const noexcept {
    return RidingPlatformId().has_value();
  }

  [[nodiscard]] int SlopeState() const noexcept {
    const auto* g = std::get_if<GroundedMode>(&mode);
    return g != nullptr ? g->slope_state : 0;
  }

  [[nodiscard]] bool IsOnSlope() const noexcept {
    return SlopeState() != 0;
  }

  [[nodiscard]] bool IsSprinting() const noexcept {
    if (const auto* g = std::get_if<GroundedMode>(&mode)) {
      return g->sprinting;
    }

    if (const auto* a = std::get_if<AirborneMode>(&mode)) {
      return a->sprinting;
    }

    return false;
  }

  [[nodiscard]] bool IsGliding() const noexcept {
    return std::holds_alternative<GlidingMode>(mode);
  }

  [[nodiscard]] bool IsInWater() const noexcept {
    return std::holds_alternative<SwimmingMode>(mode);
  }

  [[nodiscard]] bool IsHanging() const noexcept {
    return std::holds_alternative<HangingMode>(mode);
  }

  [[nodiscard]] bool IsClimbing() const noexcept {
    return std::holds_alternative<ClimbingMode>(mode);
  }

  [[nodiscard]] bool IsDying() const noexcept {
    return std::holds_alternative<DyingMode>(mode);
  }

  [[nodiscard]] bool IsExitingDoor() const noexcept {
    return std::holds_alternative<ExitingDoorMode>(mode);
  }

  [[nodiscard]] bool IsActive() const noexcept {
    return !IsDying() && !IsExitingDoor();
  }

  [[nodiscard]] bool WantLookDown() const noexcept;
  [[nodiscard]] int StandingHeight() const noexcept;
  [[nodiscard]] int CurrentHeight() const noexcept;
  [[nodiscard]] Box Hitbox() const noexcept;
  [[nodiscard]] std::uint16_t SpriteId() const noexcept;
  [[nodiscard]] bool IsVisible() const noexcept;

  void EmitSprite(RenderQueue& queue) const;
};

struct PlayerStepEvents {
  bool spawn_bubble = false;
  bool death_finished = false;
  bool exit_door_finished = false;
  std::optional<TileCoord> head_bumped_tile;
  std::optional<TileCoord> stood_on_tile;
};

void ResetPlayerAt(
  PlayerState& player,
  assets::CharacterId character,
  int world_x,
  int world_y,
  int health
) noexcept;

void TeleportPlayerTo(PlayerState& player, int world_x, int world_y) noexcept;

void SwitchPlayerCharacter(
  PlayerState& player,
  assets::CharacterId next_character
) noexcept;

void HealPlayer(PlayerState& player, int heal_hp) noexcept;
void GrantMilkInvincibility(PlayerState& player) noexcept;
void StartPlayerFall(PlayerState& player) noexcept;

// Applies damage if the player is active and not invulnerable, emitting
// WorldEvent::kPlayerHurt on feedback. Returns true if damage was applied.
bool ApplyPlayerDamage(
  PlayerState& player,
  int damage_hp,
  int source_x,
  WorldFeedback& feedback
) noexcept;

void LaunchPlayerSpring(
  PlayerState& player,
  std::int32_t impulse_vy_fp,
  bool uninterruptible
) noexcept;

void StartPlayerDeath(PlayerState& player) noexcept;
void StartPlayerExitDoor(PlayerState& player) noexcept;

PlayerStepEvents StepPlayerController(
  PlayerState& player,
  const WorldInput& input,
  const assets::TileMap& map,
  const TileCollision& collision,
  std::optional<int> water_world_y,
  WorldFeedback& feedback
) noexcept;

}  // namespace kellogg::world

#endif
