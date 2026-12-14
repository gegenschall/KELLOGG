#ifndef KELLOGG_WORLD_COMBAT_H_
#define KELLOGG_WORLD_COMBAT_H_

#include <cstdint>

#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/world_context.h"

namespace kellogg::world {

// Shared enemy & projectile combat constants from START.EXE Code3 (06-enemies).
inline constexpr int kEnemyContactDamageHp = 2;
inline constexpr std::uint32_t kEnemyDefeatScorePoints = 50U;

inline constexpr int kEnemyBodyHalfWidth = 5;
inline constexpr int kEnemyBodyHeight = 25;
inline constexpr int kEnemyStompHalfWidth = 20;
inline constexpr int kEnemyStompTopOffset = 29;
inline constexpr int kEnemyStompBottomOffset = 21;

[[nodiscard]] constexpr Box EnemyBodyBox(int world_x, int world_y) noexcept {
  return {
    .left = world_x - kEnemyBodyHalfWidth,
    .top = world_y - kEnemyBodyHeight,
    .right = world_x + kEnemyBodyHalfWidth,
    .bottom = world_y,
  };
}

[[nodiscard]] constexpr Box EnemyStompBox(int world_x, int world_y) noexcept {
  return {
    .left = world_x - kEnemyStompHalfWidth,
    .top = world_y - kEnemyStompTopOffset,
    .right = world_x + kEnemyStompHalfWidth,
    .bottom = world_y - kEnemyStompBottomOffset,
  };
}

enum class CombatOutcome : std::uint8_t {
  kNone,
  kKilledByMilk,
  kStomped,
  kDamagedPlayer,
};

struct EnemyCombatProfile {
  Box body_box{};
  Box stomp_box{};
  int source_x = 0;
  int contact_damage_hp = kEnemyContactDamageHp;
  bool stompable = true;
  bool vulnerable_to_milk = true;
};

// Awards +50 pts and emits WorldEvent::kEnemyDefeated (SFX 7).
void AwardEnemyDefeatScore(WorldFeedback& feedback) noexcept;

// Resolves player vs enemy interaction in canonical START.EXE priority order:
//   1. Milk invincibility instant kill (+50 pts, SFX 7)
//   2. Falling player stomp weakpoint (bounces player, emits SFX 7; caller
//      applies AwardEnemyDefeatScore when the stomp actually kills)
//   3. Body contact damage (-2 HP + knockback, SFX 14)
[[nodiscard]] CombatOutcome ResolvePlayerVsEnemy(
  PlayerState& player,
  const EnemyCombatProfile& profile,
  WorldFeedback& feedback
) noexcept;

// Resolves player vs hostile projectile (horizontal stompable shot or
// unstompable arcing projectile). Projectiles do not award milk-kill points.
[[nodiscard]] CombatOutcome ResolvePlayerVsProjectile(
  PlayerState& player,
  const Box& body_box,
  const Box& stomp_box,
  int source_x,
  bool stompable,
  WorldFeedback& feedback
) noexcept;

// Resolves a falling player's feet point against a boss stomp weakpoint.
// Bosses cannot be one-hit-killed by Milk Invincibility. On hit, bounces the
// player upward and emits WorldEvent::kEnemyDefeated (SFX 7).
[[nodiscard]] bool TryResolveBossStomp(
  PlayerState& player,
  const Box& stomp_box,
  bool inclusive_bounds,
  WorldFeedback& feedback
) noexcept;

// Resolves player hitbox overlap against a boss contact hurtbox (-2 HP +
// knockback, SFX 14).
bool TryApplyBossContactDamage(
  PlayerState& player,
  const Box& hurtbox,
  int source_x,
  WorldFeedback& feedback
) noexcept;

}  // namespace kellogg::world

#endif
