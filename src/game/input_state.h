#ifndef KELLOGG_GAME_INPUT_STATE_H_
#define KELLOGG_GAME_INPUT_STATE_H_

namespace kellogg::game {

// Platform-agnostic per-tick input snapshot passed into GameSession::Tick().
struct InputState {
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
  bool confirm = false;  // Space / Enter / Fire
  bool back = false;     // Escape
  bool special = false;  // Alt / Ctrl / Button 2

  bool left_pressed = false;
  bool right_pressed = false;
  bool up_pressed = false;
  bool down_pressed = false;
  bool confirm_pressed = false;
  bool back_pressed = false;
  bool special_pressed = false;
  // True when any non-modifier key was pressed this tick, including arrows,
  // confirm, and back. Check specific keys (e.g. left_pressed) before this.
  bool any_key_pressed = false;

  // Uppercase ASCII letter ('A'..'Z') pressed this tick, or '\0' if none.
  char typed_char = '\0';

  void ClearEdges() noexcept {
    left_pressed = false;
    right_pressed = false;
    up_pressed = false;
    down_pressed = false;
    confirm_pressed = false;
    back_pressed = false;
    special_pressed = false;
    any_key_pressed = false;
    typed_char = '\0';
  }
};

}  // namespace kellogg::game

#endif
