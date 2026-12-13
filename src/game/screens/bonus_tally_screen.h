#ifndef KELLOGG_GAME_SCREENS_BONUS_TALLY_SCREEN_H_
#define KELLOGG_GAME_SCREENS_BONUS_TALLY_SCREEN_H_

#include <array>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

// Post-level bonus tally (FUN_1008_3d1a) and boss clear tally (FUN_1008_4133).
class BonusTallyScreen final : public Screen {
 public:
  BonusTallyScreen(ScreenContext ctx, const assets::FloppyArchive& archive);

  engine::RgbaPalette Enter(const BonusTallyParams& params);

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return is_boss_ ? GameScreen::kBossTally : GameScreen::kBonusTally;
  }

  [[nodiscard]] bool IsBossTally() const noexcept {
    return is_boss_;
  }

  [[nodiscard]] int ClearedLevel() const noexcept {
    return level_number_;
  }

 private:
  struct Assets {
    std::array<assets::PccImage, assets::kCharacterCount> item_icons;
    std::array<assets::PccImage, assets::kCharacterCount> face_icons;
    std::array<assets::PccImage, assets::kVitaminCount> vitamins;
  };

  enum class Phase : std::uint8_t {
    kCountFlakes,
    kRevealVitamins,
    kCountBossBonus,
    kPostTallyHold,
    kWaitForKey,
  };

  void CheckExtraLifeThreshold(bool play_sfx);

  ScreenContext ctx_;
  Assets tally_assets_;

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
