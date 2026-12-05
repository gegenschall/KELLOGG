#ifndef KELLOGG_GAME_RUN_STATE_H_
#define KELLOGG_GAME_RUN_STATE_H_

#include <cstdint>

#include "assets/asset_types.h"

namespace kellogg::game {

inline constexpr int kDefaultStartingLives = 3;
inline constexpr int kCheatStartingLives = 6;

// Single source of truth for campaign/session run state, owned by GameSession
// and shared by reference with screens that read or mutate it.
struct RunState {
  int level = 1;
  assets::CharacterId character = assets::CharacterId::kTony;
  int starting_lives = kDefaultStartingLives;
  int lives = kDefaultStartingLives;
  std::uint32_t score = 0;
  std::uint16_t flakes = 0;
  bool cheats = false;

  void ResetForNewGame() noexcept {
    level = 1;
    character = assets::CharacterId::kTony;
    lives = starting_lives;
    score = 0;
    flakes = 0;
  }
};

}  // namespace kellogg::game

#endif
