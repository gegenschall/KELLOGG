#include "game/screens/chocos_dialog_overlay.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/chocos_dialogs.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "assets/text_encoding.h"
#include "engine/blitter.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "presentation/small_font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {
namespace {

// Layout coordinates from START.EXE Code1 1000:20ce / 1000:1be7 / 1000:1768.
constexpr int kFrameX = 16;
constexpr int kFrameY = 32;
constexpr int kFrameCols = 18;
constexpr int kFrameRows = 7;
constexpr int kFrameTileSize = 16;
constexpr int kFrameGridCols = 3;

constexpr int kPortraitX = 32;
constexpr int kPortraitY = 48;
constexpr int kHandX = 33;
constexpr int kHandY = 68;
constexpr int kEyeX = 74;
constexpr int kEyeY = 64;
constexpr int kMouthX = 64;
constexpr int kMouthY = 68;

constexpr int kTextX = 124;
constexpr int kTextStartY = 50;
constexpr int kTextLineStepY = 9;
constexpr int kPromptY = 119;
constexpr int kPromptNextX = 129;
constexpr int kPromptEndX = 138;

constexpr std::uint8_t kTransparentKey = 0;
constexpr std::string_view kWhitespace = " \t\r\n";

// Animation probabilities & timings from START.EXE Code1 1000:1768..18de.
constexpr std::uint32_t kHandTriggerChance = 100U;
constexpr std::uint32_t kEyeBlinkChance = 250U;
constexpr std::uint32_t kMouthRandomChoices = 8U;
constexpr std::uint32_t kMouthDistinctPrefix = 3U;
constexpr std::size_t kMouthDefaultFrame = 3U;
constexpr int kMouthStepTicks = 6;

constexpr int kEyeStateIdle = 0;
constexpr int kEyeStateHalfClose = 2;
constexpr int kEyeStateClosed = 4;
constexpr int kEyeStateHalfOpen = 8;
constexpr int kEyeStateOpen = 9;

constexpr std::size_t kHandFrameA = 0U;
constexpr std::size_t kHandFrameB = 1U;
constexpr std::size_t kEyeFrameOpen = 0U;
constexpr std::size_t kEyeFrameHalf = 1U;
constexpr std::size_t kEyeFrameClosed = 2U;

}  // namespace

ChocosDialogAssets LoadChocosDialogAssets(
  const assets::FloppyArchive& archive
) {
  return {
    .frame =
      {
        archive.Decode("FRA_LO.PCC", assets::DecodePcc),
        archive.Decode("FRA_O.PCC", assets::DecodePcc),
        archive.Decode("FRA_RO.PCC", assets::DecodePcc),
        archive.Decode("FRA_L.PCC", assets::DecodePcc),
        archive.Decode("FRA_M.PCC", assets::DecodePcc),
        archive.Decode("FRA_R.PCC", assets::DecodePcc),
        archive.Decode("FRA_LU.PCC", assets::DecodePcc),
        archive.Decode("FRA_U.PCC", assets::DecodePcc),
        archive.Decode("FRA_RU.PCC", assets::DecodePcc),
      },
    .portrait = archive.Decode("CHOCOS.PCC", assets::DecodePcc),
    .mouth =
      {
        archive.Decode("CHOCOS2.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS3.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS4.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS5.PCC", assets::DecodePcc),
      },
    .hand =
      {
        archive.Decode("CHOCOS6.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS7.PCC", assets::DecodePcc),
      },
    .eyes =
      {
        archive.Decode("CHOCOS8.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS9.PCC", assets::DecodePcc),
        archive.Decode("CHOCOS10.PCC", assets::DecodePcc),
      },
    .dialogs =
      archive.Decode("START.EXE", assets::DecodeChocosDialogsFromStartExe),
  };
}

std::vector<std::vector<std::string>> PaginateChocosDialog(
  std::string_view text
) {
  std::vector<std::vector<std::string>> pages;
  std::vector<std::string> current_page;
  std::string current_line;
  int current_line_chars = 0;

  auto flush_line = [&] {
    if (current_line.empty()) {
      return;
    }

    current_page.push_back(std::move(current_line));
    current_line.clear();
    current_line_chars = 0;

    if (current_page.size() >= kChocosLinesPerPage) {
      pages.push_back(std::move(current_page));
      current_page.clear();
    }
  };

  std::size_t pos = 0;
  while (
    (pos = text.find_first_not_of(kWhitespace, pos)) != std::string_view::npos
  ) {
    const std::size_t word_end = text.find_first_of(kWhitespace, pos);
    const std::string_view word = text.substr(
      pos,
      word_end == std::string_view::npos ? std::string_view::npos
                                         : word_end - pos
    );
    pos = word_end == std::string_view::npos ? text.size() : word_end;

    const int word_chars = assets::CountNormalizedChars(word);
    if (current_line.empty()) {
      current_line.assign(word);
      current_line_chars = word_chars;
    } else if (current_line_chars + 1 + word_chars <= kChocosMaxLineChars) {
      current_line.push_back(' ');
      current_line.append(word);
      current_line_chars += 1 + word_chars;
    } else {
      flush_line();
      current_line.assign(word);
      current_line_chars = word_chars;
    }
  }

  flush_line();
  if (!current_page.empty() || pages.empty()) {
    pages.push_back(std::move(current_page));
  }

  return pages;
}

ChocosDialogOverlay::ChocosDialogOverlay(
  const assets::FloppyArchive& archive,
  const presentation::SmallFont& small_font,
  const GameStrings& strings
)
    : ChocosDialogOverlay(
        LoadChocosDialogAssets(archive),
        small_font,
        strings
      ) {}

ChocosDialogOverlay::ChocosDialogOverlay(
  ChocosDialogAssets assets,
  const presentation::SmallFont& small_font,
  const GameStrings& strings
) noexcept
    : assets_(std::move(assets)), small_font_(small_font), strings_(strings) {}

bool ChocosDialogOverlay::Open(int level_number, std::uint8_t trigger_id) {
  if (trigger_id == 0U) {
    return false;
  }

  const auto it =
    assets_.dialogs.find(assets::ChocosDialogId(level_number, trigger_id));
  if (it == assets_.dialogs.end()) {
    return false;
  }

  pages_ = PaginateChocosDialog(it->second);
  page_index_ = 0;
  open_ = true;
  waiting_for_release_ = true;
  eye_state_ = kEyeStateIdle;
  mouth_timer_ = 0;
  mouth_frame_.reset();
  hand_frame_.reset();
  eye_frame_.reset();
  return true;
}

void ChocosDialogOverlay::StepAnimations() noexcept {
  auto roll = [&](std::uint32_t bound) noexcept {
    return std::uniform_int_distribution<std::uint32_t>{0U, bound - 1U}(rng_);
  };

  if (roll(kHandTriggerChance) == 0U) {
    hand_frame_ = kHandFrameA;
  }

  if (roll(kHandTriggerChance) == 0U) {
    hand_frame_ = kHandFrameB;
  }

  switch (eye_state_) {
    case kEyeStateIdle:
      if (roll(kEyeBlinkChance) == 0U) {
        ++eye_state_;
      }

      break;
    case kEyeStateHalfClose:
    case kEyeStateHalfOpen:
      eye_frame_ = kEyeFrameHalf;
      ++eye_state_;
      break;
    case kEyeStateClosed:
      eye_frame_ = kEyeFrameClosed;
      ++eye_state_;
      break;
    case kEyeStateOpen:
      eye_frame_ = kEyeFrameOpen;
      eye_state_ = kEyeStateIdle;
      break;
    default:
      ++eye_state_;
      break;
  }

  if (mouth_timer_ == kMouthStepTicks) {
    const std::uint32_t choice = roll(kMouthRandomChoices);
    mouth_frame_ = choice < kMouthDistinctPrefix
                     ? static_cast<std::size_t>(choice)
                     : kMouthDefaultFrame;
    mouth_timer_ = 0;
  } else {
    ++mouth_timer_;
  }
}

bool ChocosDialogOverlay::Tick(const engine::InputState& input) noexcept {
  if (!open_) {
    return false;
  }

  const bool button_held = input.confirm || input.special;
  if (waiting_for_release_) {
    if (!button_held) {
      waiting_for_release_ = false;
    }

    return false;
  }

  StepAnimations();

  if (button_held || input.confirm_pressed || input.special_pressed) {
    if (page_index_ + 1U < pages_.size()) {
      ++page_index_;
      waiting_for_release_ = true;
      eye_state_ = kEyeStateIdle;
      mouth_timer_ = 0;
      return false;
    }

    open_ = false;
    return true;
  }

  return false;
}

void ChocosDialogOverlay::Render(engine::Blitter& blitter) const noexcept {
  if (!open_ || pages_.empty() || page_index_ >= pages_.size()) {
    return;
  }

  for (int row = 0; row < kFrameRows; ++row) {
    const int r = row == 0 ? 0 : (row == kFrameRows - 1 ? 2 : 1);
    for (int col = 0; col < kFrameCols; ++col) {
      const int c = col == 0 ? 0 : (col == kFrameCols - 1 ? 2 : 1);
      const auto idx = static_cast<std::size_t>(r * kFrameGridCols + c);
      blitter.BlitTransparent(
        presentation::AsSurface(assets_.frame[idx]),
        kFrameX + col * kFrameTileSize,
        kFrameY + row * kFrameTileSize,
        kTransparentKey
      );
    }
  }

  blitter.BlitTransparent(
    presentation::AsSurface(assets_.portrait),
    kPortraitX,
    kPortraitY,
    kTransparentKey
  );
  if (hand_frame_.has_value()) {
    blitter.BlitTransparent(
      presentation::AsSurface(assets_.hand[*hand_frame_]),
      kHandX,
      kHandY,
      kTransparentKey
    );
  }

  if (eye_frame_.has_value()) {
    blitter.BlitTransparent(
      presentation::AsSurface(assets_.eyes[*eye_frame_]),
      kEyeX,
      kEyeY,
      kTransparentKey
    );
  }

  if (mouth_frame_.has_value()) {
    blitter.BlitTransparent(
      presentation::AsSurface(assets_.mouth[*mouth_frame_]),
      kMouthX,
      kMouthY,
      kTransparentKey
    );
  }

  const auto& lines = pages_[page_index_];
  for (std::size_t i = 0; i < lines.size(); ++i) {
    presentation::DrawSmallText(
      blitter,
      small_font_,
      kTextX,
      kTextStartY + static_cast<int>(i) * kTextLineStepY,
      lines[i]
    );
  }

  const bool last_page = (page_index_ + 1U >= pages_.size());
  presentation::DrawSmallText(
    blitter,
    small_font_,
    last_page ? kPromptEndX : kPromptNextX,
    kPromptY,
    last_page ? strings_.chocos_button_end : strings_.chocos_button_next
  );
}

}  // namespace kellogg::game
