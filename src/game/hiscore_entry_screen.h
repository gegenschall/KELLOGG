#ifndef KELLOGG_GAME_HISCORE_ENTRY_SCREEN_H_
#define KELLOGG_GAME_HISCORE_ENTRY_SCREEN_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"

namespace kellogg::game {

// Interactive high score name entry screen (FUN_1008_2354 + FUN_1008_215d).
class HiscoreEntryScreen {
 public:
  HiscoreEntryScreen(
    const assets::MenuAssets& menu_assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings,
    HiscoreTable& hiscores,
    std::filesystem::path hiscore_path,
    AudioController& audio
  ) noexcept;

  engine::RgbaPalette Enter(
    std::uint32_t score,
    std::uint16_t total_items,
    int level_reached
  );

  // Returns true once the player confirms the saved high score table.
  bool Tick(const engine::InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] bool IsEditing() const noexcept {
    return editing_;
  }

 private:
  const assets::MenuAssets& menu_assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;
  HiscoreTable& hiscores_;
  std::filesystem::path hiscore_path_;
  AudioController& audio_;

  engine::RgbaPalette palette_{};
  std::size_t rank_ = kHiscoreEntryCount;
  std::string name_;
  bool editing_ = false;
  int blink_tick_ = 0;
  int credit_tick_ = 0;
};

}  // namespace kellogg::game

#endif
