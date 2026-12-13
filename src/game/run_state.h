#ifndef KELLOGG_GAME_RUN_STATE_H_
#define KELLOGG_GAME_RUN_STATE_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "game/overworld_data.h"
#include "world/entity_ids.h"

namespace kellogg::game {

inline constexpr int kDefaultStartingLives = 3;
inline constexpr int kCheatStartingLives = 6;
inline constexpr std::uint32_t kExtraLifeScoreInterval = 10000U;

[[nodiscard]] constexpr std::uint8_t CharacterUnlockBit(
  assets::CharacterId id
) noexcept {
  return static_cast<std::uint8_t>(1U << static_cast<unsigned>(id));
}

inline constexpr std::uint8_t kInitialUnlockedCharactersMask =
  static_cast<std::uint8_t>(
    CharacterUnlockBit(assets::CharacterId::kTony) |
    CharacterUnlockBit(assets::CharacterId::kSmacks)
  );
inline constexpr std::uint8_t kAllUnlockedCharactersMask =
  static_cast<std::uint8_t>(
    CharacterUnlockBit(assets::CharacterId::kTony) |
    CharacterUnlockBit(assets::CharacterId::kSmacks) |
    CharacterUnlockBit(assets::CharacterId::kToucan) |
    CharacterUnlockBit(assets::CharacterId::kCoco)
  );

[[nodiscard]] constexpr std::uint8_t UnlockedCharactersForLevel(
  int level
) noexcept {
  std::uint8_t mask = kInitialUnlockedCharactersMask;
  if (level >= kWorld2UnlockLevel) {
    mask = static_cast<std::uint8_t>(
      mask | CharacterUnlockBit(assets::CharacterId::kCoco)
    );
  }

  if (level >= kWorld3UnlockLevel) {
    mask = static_cast<std::uint8_t>(
      mask | CharacterUnlockBit(assets::CharacterId::kToucan)
    );
  }

  return mask;
}

// Single source of truth for campaign/session run state, owned by GameSession
// and shared by reference with screens that read or mutate it.
struct RunState {
  int level = 1;
  assets::CharacterId character = assets::CharacterId::kTony;
  int starting_lives = kDefaultStartingLives;
  int lives = kDefaultStartingLives;
  int health = world::kPlayerMaxHealth;
  std::uint32_t score = 0;
  std::uint16_t flakes = 0;
  std::uint16_t total_items = 0;
  std::uint32_t next_extra_life_score = kExtraLifeScoreInterval;
  std::uint8_t unlocked_chars_mask = kInitialUnlockedCharactersMask;
  bool cheats = false;

  void ResetForNewGame() noexcept {
    level = 1;
    character = assets::CharacterId::kTony;
    lives = starting_lives;
    health = world::kPlayerMaxHealth;
    score = 0;
    flakes = 0;
    total_items = 0;
    next_extra_life_score = kExtraLifeScoreInterval;
    unlocked_chars_mask = kInitialUnlockedCharactersMask;
  }

  void UnlockForLevel(int target_level) noexcept {
    unlocked_chars_mask = static_cast<std::uint8_t>(
      unlocked_chars_mask | UnlockedCharactersForLevel(target_level)
    );
  }

  [[nodiscard]] bool IsCharacterUnlocked(
    assets::CharacterId id
  ) const noexcept {
    return (unlocked_chars_mask & CharacterUnlockBit(id)) != 0U;
  }
};

}  // namespace kellogg::game

#endif
