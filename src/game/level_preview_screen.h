#ifndef KELLOGG_GAME_LEVEL_PREVIEW_SCREEN_H_
#define KELLOGG_GAME_LEVEL_PREVIEW_SCREEN_H_

#include <optional>
#include <string>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {

inline constexpr int kTutorialLevelNumber = 0;

// Temporary level viewer until Milestone 5 gameplay physics replaces it.
class LevelPreviewScreen {
 public:
  LevelPreviewScreen(
    const assets::FloppyArchive& archive,
    const assets::HudAssets& hud_assets,
    const presentation::SmallFontRenderer& small_font,
    const GameStrings& strings,
    AudioController& audio,
    engine::Framebuffer& framebuffer
  ) noexcept;

  engine::RgbaPalette Enter(
    int level_number,
    assets::CharacterId fallback_character,
    int lives
  );

  // Returns true when the user exits back to the Overworld or Main Menu.
  bool Tick(const InputState& input);

  [[nodiscard]] const engine::RgbaPalette& ActivePalette() const noexcept {
    return data_.has_value() ? data_->palette : empty_palette_;
  }

  [[nodiscard]] int LevelNumber() const noexcept {
    return data_.has_value() ? data_->level_number : 1;
  }

 private:
  struct Data {
    int level_number = 1;
    int lives = 3;
    assets::WorldId world = assets::WorldId::kWorld1;
    assets::CharacterId character = assets::CharacterId::kTony;
    std::string title;
    assets::TileMap map;
    assets::AreaData area;
    assets::TileBank tiles;
    assets::SpriteSheet char_sprites;
    engine::RgbaPalette palette{};
    int cam_x = 0;
    int cam_y = 0;
  };

  void ClampCamera() noexcept;
  void Render();

  const assets::FloppyArchive& archive_;
  const assets::HudAssets& hud_assets_;
  const presentation::SmallFontRenderer& small_font_;
  const GameStrings& strings_;
  AudioController& audio_;
  engine::Framebuffer& framebuffer_;
  engine::RgbaPalette empty_palette_{};
  std::optional<Data> data_;
};

}  // namespace kellogg::game

#endif
