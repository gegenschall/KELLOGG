#ifndef KELLOGG_GAME_INPUT_STATE_H_
#define KELLOGG_GAME_INPUT_STATE_H_

#include <cstddef>

#include "engine/input_state.h"

namespace kellogg::game {

inline constexpr std::size_t kMaxTypedCharsPerTick =
  engine::kMaxTypedCharsPerTick;
using InputState = engine::InputState;

}  // namespace kellogg::game

#endif
