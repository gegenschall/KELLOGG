#ifndef KELLOGG_GAME_SCREENS_SWITCH_BOOTH_OVERLAY_H_
#define KELLOGG_GAME_SCREENS_SWITCH_BOOTH_OVERLAY_H_

#include <array>
#include <optional>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

// Modal character-switch booth overlay (WECH_1..8.PCC, display order
// Tony/Smacks/Coco/Toucan).
class SwitchBoothOverlay {
 public:
  SwitchBoothOverlay(
    const assets::FloppyArchive& archive,
    const presentation::SmallFont& small_font,
    const GameStrings& strings
  );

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

  [[nodiscard]] std::optional<assets::CharacterId> Tick(
    const engine::InputState& input,
    const RunState& run_state
  ) noexcept;

  void Render(
    engine::Blitter& blitter,
    const RunState& run_state
  ) const noexcept;

 private:
  struct Assets {
    std::array<assets::PccImage, assets::kCharacterCount> switch_unlocked;
    std::array<assets::PccImage, assets::kCharacterCount> switch_locked;
  };

  Assets assets_;
  const presentation::SmallFont& small_font_;
  const GameStrings& strings_;

  engine::RgbaPalette palette_{};
  bool open_ = false;
  int cursor_ = 0;
};

}  // namespace kellogg::game

#endif
