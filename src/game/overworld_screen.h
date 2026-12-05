#ifndef KELLOGG_GAME_OVERWORLD_SCREEN_H_
#define KELLOGG_GAME_OVERWORLD_SCREEN_H_

#include <cstdint>

#include "assets/asset_catalog.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/input_state.h"

namespace kellogg::game {

enum class OverworldAction : std::uint8_t {
  kNone,
  kEnterLevel,
  kReturnToMenu,
};

class OverworldScreen {
 public:
  OverworldScreen(
    const assets::OverworldAssets& assets,
    AudioController& audio,
    engine::Framebuffer& framebuffer
  ) noexcept;

  void ResetToStart() noexcept;
  engine::RgbaPalette Enter(bool animate_walk);
  OverworldAction Tick(const InputState& input, bool cheat_mode);

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return palette_;
  }

  [[nodiscard]] int CurrentLevel() const noexcept {
    return level_;
  }

  [[nodiscard]] assets::CharacterId ActiveCharacter() const noexcept {
    return active_character_;
  }

 private:
  void Render();

  const assets::OverworldAssets& assets_;
  AudioController& audio_;
  engine::Framebuffer& framebuffer_;

  engine::RgbaPalette palette_{};
  int level_ = 1;
  assets::CharacterId active_character_ = assets::CharacterId::kTony;
  std::uint32_t tick_ = 0;
  int walk_step_ = 0;
  int walk_timer_ = 0;
  bool walking_ = false;
};

}  // namespace kellogg::game

#endif
