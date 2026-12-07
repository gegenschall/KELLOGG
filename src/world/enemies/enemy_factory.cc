#include "world/enemies/enemy_factory.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/spawn_window.h"
#include "world/world_utils.h"

namespace kellogg::world::enemies {
namespace {

[[nodiscard]] bool UsesSharedUnderwaterConversion(
  std::uint8_t type_id
) noexcept {
  // Matches START.EXE Code3:0x67f5: all enemies initialized via shared_init
  // (0x6689) check y >= water_y + 32 on frame 1 and convert to Snorkeling Ants.
  switch (type_id) {
    case kEntityWalkingAntR:
    case kEntityWalkingAntL:
    case kEntityLobbingAntR:
    case kEntityLobbingAntL:
    case kEntityFlyingAntR:
    case kEntityFlyingAntL:
    case kEntityPatrolShooterAntR:
    case kEntityPatrolShooterAntL:
    case kEntityStationaryShooterAntR:
    case kEntityStationaryShooterAntL:
    case kEntityEdgeJumpingAntR:
    case kEntityEdgeJumpingAntL:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] int InitialFacingForType(std::uint8_t type_id) noexcept {
  // Initial facing matches START.EXE init stubs (06-enemies-and-bosses.md).
  switch (type_id) {
    case kEntityWalkingAntL:
    case kEntityLobbingAntL:
    case kEntityArmoredAntL:
    case kEntityFlyingAntL:
    case kEntityEdgeJumpingAntL:
    case kEntityStationaryShooterAntL:
    case kEntityHoppingAntL:
      return -1;
    default:
      return 1;
  }
}

}  // namespace

EnemyTraits DescribeEnemyTraits(const EnemyBehavior& behavior) noexcept {
  return std::visit(
    Overloaded{
      [](const WalkingBehavior&) noexcept -> EnemyTraits {
        return {.death_debris = DeathDebrisKind::kTumbleKWithHelmet};
      },
      [](const EdgeJumpingBehavior&) noexcept -> EnemyTraits {
        return {.death_debris = DeathDebrisKind::kTumbleKWithHelmet};
      },
      [](const ArmoredBehavior& s) noexcept -> EnemyTraits {
        return {
          // Stunned Armored Ants only accept a finishing stomp (Code3:0x700b).
          .contact_harmful = s.stun_timer <= 0,
          .death_debris = DeathDebrisKind::kTumbleJWithHelmet,
        };
      },
      [](const FlyingBehavior&) noexcept -> EnemyTraits {
        return {.death_debris = DeathDebrisKind::kFlying};
      },
      [](const SnorkelingBehavior& s) noexcept -> EnemyTraits {
        return {
          .stompable = false,
          .combat_active = !s.trapped_in_bubble,
          .death_debris = DeathDebrisKind::kSnorkeling,
        };
      },
      [](const LobbingBehavior&) noexcept -> EnemyTraits {
        return {.death_debris = DeathDebrisKind::kTumbleKWithHelmet};
      },
      [](const ShooterBehavior&) noexcept -> EnemyTraits {
        return {.death_debris = DeathDebrisKind::kTumbleJWithHelmet};
      },
      [](const ChargingBehavior& s) noexcept -> EnemyTraits {
        return {
          .sprite_mirrorable = s.phase == ChargePhase::kDashing,
          .death_debris = DeathDebrisKind::kTumbleKWithHelmet,
        };
      },
      [](const HoppingBehavior&) noexcept -> EnemyTraits {
        return {
          .sprite_mirrorable = false,
          .death_debris = DeathDebrisKind::kHopping,
        };
      },
    },
    behavior
  );
}

EnemyInstance MakeEnemyFromSlot(
  std::size_t slot_index,
  const SpawnSlot& slot,
  std::optional<int> water_world_y
) noexcept {
  EnemyInstance enemy{};
  enemy.spawn_slot = slot_index;
  enemy.body.x_fp = FixedFromPx(slot.spawn_x);
  enemy.body.y_fp = FixedFromPx(slot.spawn_y);
  enemy.home_x = slot.spawn_x;
  enemy.home_y = slot.spawn_y;
  enemy.facing = InitialFacingForType(slot.type_id);

  const bool underwater =
    water_world_y.has_value() &&
    slot.spawn_y >= *water_world_y + kSnorkelingWaterDepthOffsetPx;

  if (underwater && UsesSharedUnderwaterConversion(slot.type_id)) {
    enemy.behavior = SnorkelingBehavior{};
    enemy.anim.Reset(kSnorkelClip);
    return enemy;
  }

  switch (slot.type_id) {
    case kEntityWalkingAntR:
    case kEntityWalkingAntL:
      enemy.behavior = WalkingBehavior{};
      enemy.anim.Reset(kWalkClip);
      break;

    case kEntityEdgeJumpingAntR:
    case kEntityEdgeJumpingAntL:
      enemy.behavior = EdgeJumpingBehavior{};
      enemy.anim.Reset(kWalkClip);
      break;

    case kEntityArmoredAntR:
    case kEntityArmoredAntL:
      enemy.behavior = ArmoredBehavior{};
      enemy.anim.Reset(kArmoredWalkClip);
      break;

    case kEntityFlyingAntR:
    case kEntityFlyingAntL:
      enemy.behavior = FlyingBehavior{};
      enemy.anim.Reset(kFlyingClip);
      break;

    case kEntityLobbingAntR:
    case kEntityLobbingAntL:
      enemy.behavior = LobbingBehavior{};
      enemy.anim.Reset(kLobberIdleClip);
      break;

    case kEntityPatrolShooterAntR:
    case kEntityPatrolShooterAntL:
      enemy.behavior = ShooterBehavior{.stationary = false};
      enemy.anim.Reset(kArmoredWalkClip);
      break;

    case kEntityStationaryShooterAntR:
    case kEntityStationaryShooterAntL:
      enemy.behavior = ShooterBehavior{.stationary = true};
      enemy.anim.Reset(kStationaryShooterIdleClip);
      break;

    case kEntityChargingAntR:
    case kEntityChargingAntL:
      enemy.behavior = ChargingBehavior{};
      enemy.anim.Reset(kChargerIdleClip);
      break;

    case kEntityHoppingAntR:
    case kEntityHoppingAntL:
      enemy.behavior = HoppingBehavior{};
      enemy.anim.Reset(kHopperIdleClip);
      break;

    default:
      enemy.behavior = WalkingBehavior{};
      enemy.anim.Reset(kWalkClip);
      break;
  }

  return enemy;
}

}  // namespace kellogg::world::enemies
