#ifndef KELLOGG_WORLD_WORLD_CONTEXT_H_
#define KELLOGG_WORLD_WORLD_CONTEXT_H_

#include <cstdint>

namespace kellogg::world {

enum class DoorInteractionKind : std::uint8_t {
  kNone,
  kExitDoor,
  kSwitchBooth,
  kTeleport,
  kSecretWarp,
};

struct DoorInteraction {
  DoorInteractionKind kind = DoorInteractionKind::kNone;
  int target_x = 0;
  int target_y = 0;
  int secret_warp_level = 0;
};

// Semantic gameplay events emitted during a 70 Hz simulation tick and mapped
// to SFX by GameplayScreen without coupling kellogg_world to kellogg_audio.
enum class WorldEvent : std::uint8_t {
  kJump = 0,
  kWingFlap = 1,
  kWaterSplash = 2,
  kPlayerHurt = 3,
  kFlakeCollected = 4,
  kHeal = 5,
  kKeyPickup = 6,
  kVitaminCollected = 7,
  kCrumbleBlock = 8,
  kBoxBroken = 9,
  kSpringBounce = 10,
  kBubbleSpawned = 11,
  kDoorActivated = 12,
  kEnemyDefeated = 13,
};

[[nodiscard]] constexpr std::uint32_t WorldEventBit(WorldEvent event) noexcept {
  return 1U << static_cast<unsigned>(event);
}

struct WorldFeedback {
  std::uint32_t events_mask = 0;
  std::uint32_t score_delta = 0;

  void Emit(WorldEvent event) noexcept {
    events_mask |= WorldEventBit(event);
  }

  [[nodiscard]] bool Has(WorldEvent event) const noexcept {
    return (events_mask & WorldEventBit(event)) != 0U;
  }
};

// Unified per-level collectible inventory owned by LevelWorld.
struct LevelInventory {
  static constexpr int kFlakesPerHeal = 50;
  static constexpr int kFlakeHealHp = 2;

  int collected_flakes = 0;
  int flakes_since_heal = 0;
  std::uint8_t keys_mask = 0;
  std::uint8_t vitamins_mask = 0;

  // Records a collected flake (tile or bouncing). Returns the HP healed (0 or
  // kFlakeHealHp) so callers can apply HealPlayer without cyclic includes.
  [[nodiscard]] int CollectFlake(WorldFeedback& feedback) noexcept {
    ++collected_flakes;
    ++flakes_since_heal;
    feedback.Emit(WorldEvent::kFlakeCollected);

    if (flakes_since_heal >= kFlakesPerHeal) {
      flakes_since_heal -= kFlakesPerHeal;
      feedback.Emit(WorldEvent::kHeal);
      return kFlakeHealHp;
    }

    return 0;
  }
};

}  // namespace kellogg::world

#endif
