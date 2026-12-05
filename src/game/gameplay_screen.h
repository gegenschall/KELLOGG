#ifndef KELLOGG_GAME_GAMEPLAY_SCREEN_H_
#define KELLOGG_GAME_GAMEPLAY_SCREEN_H_

#include <cstdint>
#include <optional>
#include <string>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"
#include "engine/framebuffer.h"
#include "engine/palette_fader.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"
#include "world/actor_pool.h"
#include "world/camera.h"
#include "world/moving_platforms.h"
#include "world/player_controller.h"
#include "world/tile_collision.h"
#include "world/tile_effects.h"
#include "world/world_context.h"

namespace kellogg::game {

inline constexpr int kTutorialLevelNumber = 0;
inline constexpr int kInitialTimerSeconds = 599;

enum class GameplayAction : std::uint8_t {
  kNone,
  kCompletedLevel,
  kSecretWarp,
  kGameOver,
  kExitToOverworld,
  kExitToMenu,
};

struct GameplayStepResult {
  GameplayAction action = GameplayAction::kNone;
  int secret_warp_level = 0;
  int collected_flakes = 0;
  std::uint8_t collected_vitamins_mask = 0;
  int total_vitamins = 0;
};

// Thin screen orchestrator for 70 Hz gameplay: owns level loading, timer,
// pause, switch booth, door warp fades, audio feedback dispatch, and generic
// tilemap + RenderQueue + HUD rendering.
class GameplayScreen {
 public:
  GameplayScreen(
    const assets::FloppyArchive& archive,
    const assets::HudAssets& hud_assets,
    const assets::GameplayAssets& gameplay_assets,
    const presentation::SmallFontRenderer& small_font,
    const GameStrings& strings,
    AudioController& audio,
    RunState& run_state
  ) noexcept;

  engine::RgbaPalette Enter(int level_number);
  GameplayStepResult Tick(const InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept;

  [[nodiscard]] int LevelNumber() const noexcept {
    return data_.has_value() ? data_->level_number : 1;
  }

  [[nodiscard]] assets::CharacterId ActiveCharacter() const noexcept {
    return data_.has_value() ? data_->player.character
                             : assets::CharacterId::kTony;
  }

  [[nodiscard]] int PlayerX() const noexcept {
    return data_.has_value() ? data_->player.PixelX() : 0;
  }

  [[nodiscard]] int PlayerY() const noexcept {
    return data_.has_value() ? data_->player.PixelY() : 0;
  }

  [[nodiscard]] int CollectedFlakes() const noexcept {
    return data_.has_value() ? data_->tile_effects.CollectedFlakes() : 0;
  }

  [[nodiscard]] int TimerSeconds() const noexcept {
    return data_.has_value() ? data_->timer_seconds : 0;
  }

  [[nodiscard]] bool IsPaused() const noexcept {
    return data_.has_value() && data_->paused;
  }

 private:
  enum class WarpPhase : std::uint8_t {
    kNone,
    kFadeOut,
    kFadeIn,
  };

  struct Data {
    int level_number = 1;
    assets::WorldId world = assets::WorldId::kWorld1;
    std::string title;

    assets::TileMap map;
    assets::AreaData area;
    assets::TileBank tiles;
    assets::SpriteSheet char_sprites;
    assets::SpriteSheet cereal_sprites;

    world::TileCollision collision{assets::WorldId::kWorld1};
    world::PlayerState player;
    world::CameraState camera;
    world::TileEffects tile_effects;
    world::MovingPlatforms platforms;
    world::ActorPool actors;

    engine::RgbaPalette base_palette{};
    engine::PaletteFader warp_fader;

    std::uint32_t tick = 0;
    int timer_seconds = kInitialTimerSeconds;
    int timer_ticks = 0;
    bool timed_out = false;
    bool paused = false;

    WarpPhase warp_phase = WarpPhase::kNone;
    int warp_target_x = 0;
    int warp_target_y = 0;

    bool switch_menu_open = false;
    int switch_cursor = 0;
  };

  void SwitchCharacter(assets::CharacterId next_character);
  void ApplyWorldFeedback(const world::WorldFeedback& feedback) noexcept;
  void UpdateWarpFade();
  void TickSwitchMenu(const InputState& input);
  void RenderSwitchMenu(engine::Blitter& blitter) const;
  [[nodiscard]] GameplayStepResult MakeResult(
    GameplayAction action,
    int secret_warp_level = 0
  ) const noexcept;

  const assets::FloppyArchive& archive_;
  const assets::HudAssets& hud_assets_;
  const assets::GameplayAssets& gameplay_assets_;
  const presentation::SmallFontRenderer& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;
  RunState& run_state_;

  engine::RgbaPalette empty_palette_{};
  engine::RgbaPalette switch_palette_{};
  std::optional<Data> data_;
};

}  // namespace kellogg::game

#endif
