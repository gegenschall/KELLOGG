#ifndef KELLOGG_GAME_BONUS_TALLY_SCREEN_H_
#define KELLOGG_GAME_BONUS_TALLY_SCREEN_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/run_state.h"

namespace kellogg::game {

inline constexpr int kBoss1Level = 7;
inline constexpr int kBoss2Level = 14;
inline constexpr int kBoss3Level = 21;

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

// Post-level bonus tally (FUN_1008_3d1a) and boss clear tally (FUN_1008_4133).
class BonusTallyScreen {
 public:
  BonusTallyScreen(
    const assets::MenuAssets& menu_assets,
    const assets::TallyAssets& tally_assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings,
    AudioController& audio,
    RunState& run_state
  ) noexcept;

  engine::RgbaPalette Enter(const BonusTallyParams& params);

  // Returns true once the tally has finished and the player confirmed exit.
  bool Tick(const engine::InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] bool IsBossTally() const noexcept {
    return is_boss_;
  }

  [[nodiscard]] int ClearedLevel() const noexcept {
    return level_number_;
  }

 private:
  enum class Phase : std::uint8_t {
    kCountFlakes,
    kRevealVitamins,
    kCountBossBonus,
    kPostTallyHold,
    kWaitForKey,
  };

  void CheckExtraLifeThreshold(bool play_sfx);

  const assets::MenuAssets& menu_assets_;
  const assets::TallyAssets& tally_assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;
  RunState& run_state_;

  engine::RgbaPalette palette_{};
  bool is_boss_ = false;
  int level_number_ = 1;
  Phase phase_ = Phase::kWaitForKey;
  int step_tick_ = 0;
  int wait_ticks_ = 0;

  int total_collectibles_ = 0;
  int counted_flakes_ = 0;
  int remaining_flakes_ = 0;
  int flake_sfx_stride_ = 0;

  std::uint8_t collected_vitamins_mask_ = 0;
  std::uint8_t revealed_vitamins_mask_ = 0;
  int total_vitamins_ = 0;
  int next_vitamin_idx_ = 0;
  int revealed_vitamin_count_ = 0;

  int remaining_boss_steps_ = 0;
  int extra_lives_earned_ = 0;
};

}  // namespace kellogg::game

#endif
