#ifndef KELLOGG_GAME_SCREENS_CHOCOS_DIALOG_OVERLAY_H_
#define KELLOGG_GAME_SCREENS_CHOCOS_DIALOG_OVERLAY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_types.h"
#include "engine/blitter.h"
#include "engine/input_state.h"
#include "game/game_strings.h"

namespace kellogg::game {

inline constexpr int kChocosMaxLineChars = 18;
inline constexpr std::size_t kChocosLinesPerPage = 7;

// Word-wraps dialog text to START.EXE's 18-glyph / 7-line pagination
// (Code1 FUN_1000_1be7).
[[nodiscard]] std::vector<std::vector<std::string>> PaginateChocosDialog(
  std::string_view text
);

// Modal Chocos '?' hint dialog overlay rendered over the frozen gameplay
// playfield (Code1 FUN_1000_20ce / FUN_1000_1be7 / FUN_1000_1768).
class ChocosDialogOverlay {
 public:
  ChocosDialogOverlay(
    const assets::ChocosDialogAssets& assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings
  ) noexcept;

  [[nodiscard]] bool IsOpen() const noexcept {
    return open_;
  }

  [[nodiscard]] std::size_t CurrentPageIndex() const noexcept {
    return page_index_;
  }

  [[nodiscard]] std::size_t PageCount() const noexcept {
    return pages_.size();
  }

  // Opens the dialog for (level_number, trigger_id). Returns false if no
  // matching dialog exists.
  bool Open(int level_number, std::uint8_t trigger_id);

  void Close() noexcept {
    open_ = false;
  }

  // Advances animations and page input. Returns true when the dialog closes.
  [[nodiscard]] bool Tick(const engine::InputState& input) noexcept;

  void Render(engine::Blitter& blitter) const noexcept;

 private:
  static constexpr std::uint32_t kDefaultRngSeed = 0x544F4E59U;

  void StepAnimations() noexcept;

  const assets::ChocosDialogAssets& assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;

  bool open_ = false;
  bool waiting_for_release_ = false;
  std::vector<std::vector<std::string>> pages_;
  std::size_t page_index_ = 0;

  std::minstd_rand rng_{kDefaultRngSeed};
  int eye_state_ = 0;
  int mouth_timer_ = 0;
  std::optional<std::size_t> mouth_frame_;
  std::optional<std::size_t> hand_frame_;
  std::optional<std::size_t> eye_frame_;
};

}  // namespace kellogg::game

#endif
