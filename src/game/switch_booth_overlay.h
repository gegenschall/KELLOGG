#ifndef KELLOGG_GAME_SWITCH_BOOTH_OVERLAY_H_
#define KELLOGG_GAME_SWITCH_BOOTH_OVERLAY_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

enum class SwitchBoothAction : std::uint8_t {
  kNone,
  kClosed,
  kSelectedCharacter,
};

struct SwitchBoothStepResult {
  SwitchBoothAction action = SwitchBoothAction::kNone;
  assets::CharacterId selected_character = assets::CharacterId::kTony;
};

// Modal character-switch booth overlay (WECH_1..8.PCC, display order
// Tony/Smacks/Coco/Toucan).
class SwitchBoothOverlay {
 public:
  SwitchBoothOverlay(
    const assets::SwitchBoothAssets& assets,
    const presentation::SmallFontRenderer& small_font,
    const GameStrings& strings
  ) noexcept;

  [[nodiscard]] bool IsOpen() const noexcept {
    return open_;
  }

  void Open(assets::CharacterId current) noexcept;

  void Close() noexcept {
    open_ = false;
  }

  [[nodiscard]] const engine::RgbaPalette& Palette() const noexcept {
    return palette_;
  }

  [[nodiscard]] SwitchBoothStepResult Tick(
    const InputState& input,
    const RunState& run_state
  ) noexcept;

  void Render(
    engine::Blitter& blitter,
    const RunState& run_state
  ) const noexcept;

 private:
  const assets::SwitchBoothAssets& assets_;
  const presentation::SmallFontRenderer& small_font_;
  const GameStrings& strings_;

  engine::RgbaPalette palette_{};
  bool open_ = false;
  int cursor_ = 0;
};

}  // namespace kellogg::game

#endif
