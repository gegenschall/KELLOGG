#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_TYPES_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_TYPES_H_

#include <cstddef>
#include <cstdint>
#include <variant>

#include "world/anim_sequence.h"
#include "world/kinematic_body.h"

namespace kellogg::world {

// Canonical .ARE -> foot-anchored enemy offset (Code3:0x6689: x += 16, y +=
// 32).
inline constexpr int kEnemyAreaOffsetX = 16;
inline constexpr int kEnemyAreaOffsetY = 32;

// Shared underwater conversion threshold (Code3:0x67fe: y >= water_y + 32).
inline constexpr int kSnorkelingWaterDepthOffsetPx = 32;

// Regular enemy patrol & attack ranges (06-enemies-and-bosses.md).
inline constexpr int kEnemyPatrolHalfRangePx = 128;
inline constexpr int kEnemyAttackTriggerRangePx = 100;

enum class LobPhase : std::uint8_t {
  kIdle,
  kWindup,
  kThrowCooldown,
};

enum class ShooterPhase : std::uint8_t {
  kPatrol,
  kAim,
  kRecoil,
};

enum class ChargePhase : std::uint8_t {
  kWaiting,
  kDashing,
};

enum class HopPhase : std::uint8_t {
  kWaiting,
  kAirborne,
};

struct WalkingBehavior {
  bool on_ground = true;
};

struct EdgeJumpingBehavior {
  bool on_ground = true;
  bool leaping = false;
};

struct ArmoredBehavior {
  bool on_ground = true;
  int stun_timer = 0;  // > 0 while stunned (140 frames = 2.0 s)
};

struct FlyingBehavior {
  int sine_phase = 0;
  int last_bob_offset_px = 0;
};

struct SnorkelingBehavior {
  bool trapped_in_bubble = false;
  int bubble_age = 0;
};

struct LobbingBehavior {
  LobPhase phase = LobPhase::kIdle;
  int timer = 0;
};

struct ShooterBehavior {
  bool stationary = false;
  ShooterPhase phase = ShooterPhase::kPatrol;
  int timer = 0;
  bool on_ground = true;
};

struct ChargingBehavior {
  ChargePhase phase = ChargePhase::kWaiting;
  int timer = 0;
  bool on_ground = true;
};

struct HoppingBehavior {
  HopPhase phase = HopPhase::kWaiting;
  int timer = 0;
};

using EnemyBehavior = std::variant<
  WalkingBehavior,
  EdgeJumpingBehavior,
  ArmoredBehavior,
  FlyingBehavior,
  SnorkelingBehavior,
  LobbingBehavior,
  ShooterBehavior,
  ChargingBehavior,
  HoppingBehavior>;

struct EnemyInstance {
  std::size_t spawn_slot = 0;
  KinematicBody body{};
  int home_x = 0;
  int home_y = 0;
  int facing = 1;  // +1 right, -1 left
  AnimPlayer anim{};
  EnemyBehavior behavior{};
};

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

}  // namespace kellogg::world

#endif
