#ifndef KELLOGG_GAME_VICTORY_CREDITS_SCREEN_H_
#define KELLOGG_GAME_VICTORY_CREDITS_SCREEN_H_

#include <cstddef>

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"

namespace kellogg::game {

// 5-page victory and full credits sequence (FUN_1008_108a) after W3L7.
class VictoryCreditsScreen {
 public:
  VictoryCreditsScreen(
    const assets::MenuAssets& menu_assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings,
    AudioController& audio
  ) noexcept;

  engine::RgbaPalette Enter();

  // Returns true once the player advances past the final page.
  bool Tick(const engine::InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] std::size_t Page() const noexcept {
    return page_;
  }

 private:
  const assets::MenuAssets& menu_assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;

  engine::RgbaPalette palette_{};
  std::size_t page_ = 0;
  int page_ticks_ = 0;
};

}  // namespace kellogg::game

#endif
