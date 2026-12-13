#ifndef KELLOGG_ENGINE_INPUT_STATE_H_
#define KELLOGG_ENGINE_INPUT_STATE_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace kellogg::engine {

inline constexpr std::size_t kMaxTypedCharsPerTick = 8;

// Platform-neutral per-tick input snapshot shared across platform, game, and
// app layers.
struct InputState {
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
  bool confirm = false;  // Space / Enter / Fire
  bool special = false;  // Alt / Ctrl / Button 2

  bool left_pressed = false;
  bool right_pressed = false;
  bool up_pressed = false;
  bool down_pressed = false;
  bool confirm_pressed = false;
  bool enter_pressed = false;
  bool backspace_pressed = false;
  bool back_pressed = false;
  bool special_pressed = false;
  bool pause_pressed = false;  // P
  // True when any non-modifier key was pressed this tick, including arrows,
  // confirm, and back. Check specific keys (e.g. left_pressed) before this.
  bool any_key_pressed = false;

  // Printable uppercase ASCII characters ('A'..'Z', ' ', ',', '.', '-')
  // pressed this tick, in press order.
  std::array<char, kMaxTypedCharsPerTick> typed_chars{};
  std::uint8_t typed_count = 0;
  // ASCII digit ('0'..'9') pressed this tick, or '\0' if none.
  char digit_pressed = '\0';

  void PushTypedChar(char ch) noexcept {
    if (typed_count < typed_chars.size()) {
      typed_chars[typed_count] = ch;
      ++typed_count;
    }
  }

  void ClearEdges() noexcept {
    left_pressed = false;
    right_pressed = false;
    up_pressed = false;
    down_pressed = false;
    confirm_pressed = false;
    enter_pressed = false;
    backspace_pressed = false;
    back_pressed = false;
    special_pressed = false;
    pause_pressed = false;
    any_key_pressed = false;
    typed_count = 0;
    digit_pressed = '\0';
  }
};

}  // namespace kellogg::engine

#endif
