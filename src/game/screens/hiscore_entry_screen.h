#ifndef KELLOGG_GAME_SCREENS_HISCORE_ENTRY_SCREEN_H_
#define KELLOGG_GAME_SCREENS_HISCORE_ENTRY_SCREEN_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/hiscore_table.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"

namespace kellogg::game {

// Interactive high score name entry screen (FUN_1008_2354 + FUN_1008_215d).
class HiscoreEntryScreen final : public Screen {
 public:
  HiscoreEntryScreen(
    ScreenContext ctx,
    HiscoreTable& hiscores,
    std::filesystem::path hiscore_path
  ) noexcept;

  engine::RgbaPalette Enter(
    std::uint32_t score,
    std::uint16_t total_items,
    int level_reached
  );

  [[nodiscard]] ScreenCommand Tick(const engine::InputState& input) override;
  void Render(engine::Framebuffer& framebuffer) const override;

  [[nodiscard]] const engine::RgbaPalette&
  ActivePalette() const noexcept override {
    return palette_;
  }

  [[nodiscard]] GameScreen CurrentScreen() const noexcept override {
    return GameScreen::kHighScoreEntry;
  }

  [[nodiscard]] bool IsEditing() const noexcept {
    return editing_;
  }

 private:
  ScreenContext ctx_;
  HiscoreTable& hiscores_;
  std::filesystem::path hiscore_path_;

  engine::RgbaPalette palette_{};
  std::size_t rank_ = kHiscoreEntryCount;
  std::string name_;
  bool editing_ = false;
  int blink_tick_ = 0;
  int credit_tick_ = 0;
};

}  // namespace kellogg::game

#endif
