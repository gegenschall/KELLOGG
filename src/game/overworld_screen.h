#ifndef KELLOGG_GAME_OVERWORLD_SCREEN_H_
#define KELLOGG_GAME_OVERWORLD_SCREEN_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/input_state.h"
#include "game/run_state.h"

namespace kellogg::game {

enum class OverworldAction : std::uint8_t {
  kNone,
  kStartLevel,
  kReturnToMenu,
};

class OverworldScreen {
 public:
  OverworldScreen(
    const assets::OverworldAssets& assets,
    AudioController& audio,
    RunState& run_state
  ) noexcept;

  engine::RgbaPalette Enter(bool animate_walk);
  OverworldAction Tick(const InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

 private:
  const assets::OverworldAssets& assets_;
  AudioController& audio_;
  RunState& run_state_;

  engine::RgbaPalette palette_{};
  std::uint32_t tick_ = 0;
  int walk_step_ = 0;
  int walk_timer_ = 0;
  bool walking_ = false;
};

}  // namespace kellogg::game

#endif
