#ifndef KELLOGG_WORLD_WORLD_INPUT_H_
#define KELLOGG_WORLD_WORLD_INPUT_H_

namespace kellogg::world {

// Gameplay-only per-tick input snapshot consumed by kellogg_world simulation.
struct WorldInput {
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
  bool confirm = false;  // Jump / Climb / Interact
  bool special = false;  // Sprint / Bubble / Open Door

  bool up_pressed = false;
  bool confirm_pressed = false;
  bool special_pressed = false;
};

}  // namespace kellogg::world

#endif
