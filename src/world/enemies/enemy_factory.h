#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_FACTORY_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_FACTORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "world/enemies/enemy_types.h"
#include "world/spawn_window.h"

namespace kellogg::world::enemies {

// Selects the defeat tumble animation, gravity, and optional spinning helmet
// spawned when an enemy dies (Code3:0x697b, 0x9c7e..0x9d7d, 0x767d).
enum class DeathDebrisKind : std::uint8_t {
  kTumbleKWithHelmet,
  kTumbleJWithHelmet,
  kFlying,
  kSnorkeling,
  kHopping,
};

// Declarative combat, rendering, and defeat properties derived exhaustively
// from an enemy's active behavior variant.
struct EnemyTraits {
  bool stompable = true;
  bool combat_active = true;
  bool contact_harmful = true;
  bool sprite_mirrorable = true;
  DeathDebrisKind death_debris = DeathDebrisKind::kTumbleKWithHelmet;
};

[[nodiscard]] EnemyTraits DescribeEnemyTraits(
  const EnemyBehavior& behavior
) noexcept;

// Constructs an active EnemyInstance from a dormant .ARE spawn slot, applying
// START.EXE's shared underwater conversion rule (Code3:0x67fe).
[[nodiscard]] EnemyInstance MakeEnemyFromSlot(
  std::size_t slot_index,
  const SpawnSlot& slot,
  std::optional<int> water_world_y
) noexcept;

}  // namespace kellogg::world::enemies

#endif
