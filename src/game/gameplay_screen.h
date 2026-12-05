#ifndef KELLOGG_GAME_GAMEPLAY_SCREEN_H_
#define KELLOGG_GAME_GAMEPLAY_SCREEN_H_

#include <cstdint>
#include <optional>
#include <string>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "presentation/small_font_renderer.h"
#include "world/entity_ids.h"
#include "world/level_world.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::game {

inline constexpr int kTutorialLevelNumber = 0;
inline constexpr int kInitialTimerSeconds = world::kInitialTimerSeconds;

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
  std::uint8_t collected_vitamins_mask = 0;
  int total_vitamins = 0;
};

// Thin screen orchestrator for 70 Hz gameplay: owns level loading, pause,
// character-switch booth UI, door warp fade transitions, audio feedback
// dispatch, and generic tilemap + RenderQueue + HUD rendering. All gameplay
// simulation lives in world::LevelWorld.
class GameplayScreen {
 public:
  GameplayScreen(
    const assets::FloppyArchive& archive,
    const assets::HudAssets& hud_assets,
    const assets::GameplaySpriteAssets& sprite_assets,
    const assets::SwitchBoothAssets& switch_booth_assets,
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
    return data_.has_value() ? data_->world.Player().character
                             : assets::CharacterId::kTony;
  }

  [[nodiscard]] int PlayerX() const noexcept {
    return data_.has_value() ? data_->world.Player().PixelX() : 0;
  }

  [[nodiscard]] int PlayerY() const noexcept {
    return data_.has_value() ? data_->world.Player().PixelY() : 0;
  }

  [[nodiscard]] int CollectedFlakes() const noexcept {
    return data_.has_value() ? data_->world.Inventory().collected_flakes : 0;
  }

  [[nodiscard]] int TimerSeconds() const noexcept {
    return data_.has_value() ? data_->world.TimerSeconds() : 0;
  }

  [[nodiscard]] bool IsPaused() const noexcept {
    return data_.has_value() && data_->paused;
  }

 private:
  struct Data {
    int level_number = 1;
    std::string title;

    // map and area are moved into `world`; `level_assets` retains tiles,
    // character/cereal sprites, palette, world id, and active character.
    assets::LevelAssets level_assets;
    world::LevelWorld world;

    engine::RgbaPalette base_palette{};
    ScreenNavigator warp_nav;

    bool paused = false;
    bool switch_menu_open = false;
    int switch_cursor = 0;
  };

  void SwitchCharacter(assets::CharacterId next_character);
  void SyncRunState(const Data& data) noexcept;
  void ApplyWorldFeedback(const world::WorldFeedback& feedback) noexcept;
  void TickSwitchMenu(const InputState& input);
  void RenderSwitchMenu(engine::Blitter& blitter) const;
  [[nodiscard]] const assets::SpriteFrame* ResolveSpriteFrame(
    const Data& data,
    world::SpriteBankId bank,
    std::uint16_t sprite_id
  ) const noexcept;
  [[nodiscard]] GameplayStepResult MakeResult(
    GameplayAction action,
    int secret_warp_level = 0
  ) const noexcept;

  const assets::FloppyArchive& archive_;
  const assets::HudAssets& hud_assets_;
  const assets::GameplaySpriteAssets& sprite_assets_;
  const assets::SwitchBoothAssets& switch_booth_assets_;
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
