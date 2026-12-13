#ifndef KELLOGG_GAME_SCREEN_TYPES_H_
#define KELLOGG_GAME_SCREEN_TYPES_H_

#include <cstdint>

namespace kellogg::game {

enum class GameScreen : std::uint8_t {
  kIntroRauser,
  kIntroFactor5,
  kIntroKelloggs,
  kIntroTitle,
  kIntroNotice,
  kMainMenu,
  kHighScores,
  kManual,
  kOptions,
  kSoundTest,
  kOverworld,
  kGameplay,
  kBonusTally,
  kBossTally,
  kVictoryCredits,
  kGameOver,
  kHighScoreEntry,
};

struct BootOptions {
  bool skip_intro = false;     // -I
  bool skip_rauser = false;    // -R
  bool skip_title = false;     // -T
  bool disable_sound = false;  // -S
};

inline constexpr int kTutorialLevelNumber = 0;
inline constexpr int kBoss1Level = 7;
inline constexpr int kBoss2Level = 14;
inline constexpr int kBoss3Level = 21;

inline constexpr int kMenuFadeFrames = 20;
inline constexpr int kOverworldFadeFrames = 35;
inline constexpr int kNoticeFadeFrames = 35;

[[nodiscard]] constexpr bool IsBossLevel(int level_number) noexcept {
  return level_number == kBoss1Level || level_number == kBoss2Level ||
         level_number == kBoss3Level;
}

struct BonusTallyParams {
  int level_number = 1;
  int collected_flakes = 0;
  int total_collectibles = 0;
  std::uint8_t collected_vitamins_mask = 0;
  int total_vitamins = 0;
};

}  // namespace kellogg::game

#endif
