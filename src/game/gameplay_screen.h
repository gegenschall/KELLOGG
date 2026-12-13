#ifndef KELLOGG_GAME_GAMEPLAY_SCREEN_H_
#define KELLOGG_GAME_GAMEPLAY_SCREEN_H_

#include <cstdint>
#include <optional>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "audio/audio_catalog.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/chocos_dialog_overlay.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "game/switch_booth_overlay.h"
#include "world/level_world.h"
#include "world/world_context.h"

namespace kellogg::game {

inline constexpr int kTutorialLevelNumber = 0;

enum class GameplayAction : std::uint8_t {
  kNone,
  kCompletedLevel,
  kSecretWarp,
  kCheatWarp,
  kGameOver,
  kExitToOverworld,
  kExitToMenu,
};

struct GameplayStepResult {
  GameplayAction action = GameplayAction::kNone;
  int warp_level = 0;
  std::uint8_t collected_vitamins_mask = 0;
  int total_vitamins = 0;
  int total_collectibles = 0;
  bool timed_out = false;
};

// Thin screen coordinator for 70 Hz gameplay: owns level loading, pause,
// door warp fade transitions, RunState sync, and audio feedback dispatch.
// Delegates character-switch UI to SwitchBoothOverlay, frame rendering to
// RenderGameplay, and gameplay simulation to world::LevelWorld.
class GameplayScreen {
 public:
  GameplayScreen(
    const assets::FloppyArchive& archive,
    const assets::MenuAssets& menu_assets,
    const assets::HudAssets& hud_assets,
    const assets::GameplaySpriteAssets& sprite_assets,
    const assets::SwitchBoothAssets& switch_booth_assets,
    const assets::ChocosDialogAssets& chocos_assets,
    const assets::SmallFontAssets& small_font,
    const GameStrings& strings,
    AudioController& audio,
    RunState& run_state
  ) noexcept;

  engine::RgbaPalette Enter(int level_number);
  GameplayStepResult Tick(const engine::InputState& input);
  void Render(engine::Framebuffer& framebuffer) const;

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept;

  [[nodiscard]] int LevelNumber() const noexcept {
    return data_.has_value() ? data_->level_number : 1;
  }

  [[nodiscard]] const world::LevelWorld* World() const noexcept {
    return data_.has_value() ? &data_->world : nullptr;
  }

  [[nodiscard]] world::LevelWorld* World() noexcept {
    return data_.has_value() ? &data_->world : nullptr;
  }

  [[nodiscard]] bool IsPaused() const noexcept {
    return data_.has_value() && data_->paused;
  }

  [[nodiscard]] const ChocosDialogOverlay& ChocosDialog() const noexcept {
    return chocos_dialog_;
  }

  [[nodiscard]] std::optional<int> CheatLevelSelectCursor() const noexcept {
    return data_.has_value() ? data_->cheat_select_level : std::nullopt;
  }

  [[nodiscard]] bool IsSwitchBoothOpen() const noexcept {
    return switch_booth_.IsOpen();
  }

  [[nodiscard]] int DisplayedHealthHalfHearts() const noexcept {
    return data_.has_value() ? data_->displayed_health_half_hearts : 0;
  }

 private:
  struct Data {
    int level_number = 1;
    audio::MusicTrack level_music = audio::MusicTrack::kNatur1;

    // map and area are moved into `world`; `level_assets` retains tiles,
    // character/cereal sprites, palette, world id, and active character.
    assets::LevelAssets level_assets;
    world::LevelWorld world;

    engine::RgbaPalette base_palette{};
    ScreenNavigator warp_nav;

    std::uint32_t level_start_score = 0;
    std::uint16_t level_start_total_items = 0;
    std::optional<int> cheat_select_level;
    int intro_fanfare_frames = 0;
    int clear_fanfare_frames = 0;
    int displayed_health_half_hearts = 0;
    bool level_clear_pending = false;
    bool paused = false;
  };

  void SwitchCharacter(assets::CharacterId next_character);
  void SyncRunState(const Data& data) noexcept;
  void RestoreLevelStartSnapshot(const Data& data) noexcept;
  void ApplyWorldFeedback(const world::WorldFeedback& feedback) noexcept;
  [[nodiscard]] GameplayStepResult MakeResult(
    GameplayAction action,
    int warp_level = 0
  ) const noexcept;

  const assets::FloppyArchive& archive_;
  const assets::MenuAssets& menu_assets_;
  const assets::HudAssets& hud_assets_;
  const assets::GameplaySpriteAssets& sprite_assets_;
  const assets::SmallFontAssets& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;
  RunState& run_state_;

  engine::RgbaPalette menu_palette_{};
  SwitchBoothOverlay switch_booth_;
  ChocosDialogOverlay chocos_dialog_;
  std::optional<Data> data_;
};

}  // namespace kellogg::game

#endif
