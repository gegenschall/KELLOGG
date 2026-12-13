#ifndef KELLOGG_GAME_SCREENS_CHOCOS_DIALOG_OVERLAY_H_
#define KELLOGG_GAME_SCREENS_CHOCOS_DIALOG_OVERLAY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "assets/chocos_dialogs.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "engine/blitter.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

inline constexpr std::size_t kChocosFrameTileCount = 9;
inline constexpr std::size_t kChocosMouthFrameCount = 4;
inline constexpr std::size_t kChocosHandFrameCount = 2;
inline constexpr std::size_t kChocosEyeFrameCount = 3;

inline constexpr int kChocosMaxLineChars = 18;
inline constexpr std::size_t kChocosLinesPerPage = 7;

struct ChocosDialogAssets {
  // 3x3 row-major 9-slice frame: FRA_{LO,O,RO,L,M,R,LU,U,RU}.PCC.
  std::array<assets::PccImage, kChocosFrameTileCount> frame;
  assets::PccImage portrait;                                   // CHOCOS.PCC
  std::array<assets::PccImage, kChocosMouthFrameCount> mouth;  // CHOCOS2..5.PCC
  std::array<assets::PccImage, kChocosHandFrameCount> hand;    // CHOCOS6..7.PCC
  std::array<assets::PccImage, kChocosEyeFrameCount> eyes;     // CHOCOS8..10
  assets::ChocosDialogMap dialogs;                             // START.EXE
};

[[nodiscard]] ChocosDialogAssets LoadChocosDialogAssets(
  const assets::FloppyArchive& archive
);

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
    const assets::FloppyArchive& archive,
    const presentation::SmallFont& small_font,
    const GameStrings& strings
  );

  ChocosDialogOverlay(
    ChocosDialogAssets assets,
    const presentation::SmallFont& small_font,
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

  ChocosDialogAssets assets_;
  const presentation::SmallFont& small_font_;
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
