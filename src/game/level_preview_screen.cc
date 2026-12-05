#include "game/level_preview_screen.h"

#include <algorithm>
#include <string>
#include <utility>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/overworld_data.h"
#include "game/screen_helpers.h"
#include "presentation/hud_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/small_font_renderer.h"
#include "presentation/sprite_renderer.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"

namespace kellogg::game {
namespace {

constexpr int kPreviewPanSpeed = 4;
constexpr int kPreviewBannerY = 4;

}  // namespace

LevelPreviewScreen::LevelPreviewScreen(
  const assets::FloppyArchive& archive,
  const assets::HudAssets& hud_assets,
  const presentation::SmallFontRenderer& small_font,
  const GameStrings& strings,
  AudioController& audio,
  engine::Framebuffer& framebuffer
) noexcept
    : archive_(archive),
      hud_assets_(hud_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      framebuffer_(framebuffer) {}

engine::RgbaPalette LevelPreviewScreen::Enter(
  int level_number,
  assets::CharacterId fallback_character,
  int lives
) {
  EnsureFramebufferSize(
    framebuffer_,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );

  Data next;
  next.level_number = level_number;
  next.lives = lives;

  std::string stem;
  audio::MusicTrack track = audio::MusicTrack::kNatur1;

  if (level_number == kTutorialLevelNumber) {
    stem = "W1L0";
    next.world = assets::WorldId::kWorld1;
    next.character = assets::CharacterId::kTony;
    next.title = std::string(strings_.tutorial_title);
    track = audio::MusicTrack::kNatur1;
  } else {
    const auto& node = OverworldNode(level_number);
    stem = std::string(node.code);
    next.world = node.world;
    next.character = node.forced_character.value_or(fallback_character);
    next.title = std::string(node.display_name);
    track = node.music;
  }

  next.map = assets::DecodeMap(archive_.Require(stem + ".MAP"));
  next.area = assets::DecodeArea(
    archive_.Require(stem + ".ARE"),
    next.map.width,
    next.map.height
  );
  next.tiles = assets::TileBank::LoadForLevel(
    archive_,
    next.world,
    next.character,
    stem == "W2L7"
  );
  next.char_sprites = assets::LoadCharacterSprites(archive_, next.character);
  next.palette = presentation::ToRgbaPalette(
    assets::LoadWorldGameplayPalette(archive_, next.world, next.character)
  );

  const int spawn_x = static_cast<int>(next.area.spawns[0].WorldX());
  const int spawn_y = static_cast<int>(next.area.spawns[0].WorldY());
  next.cam_x = spawn_x - (engine::kLogicalWidth / 2);
  next.cam_y = spawn_y - (presentation::kPlayfieldHeight / 2);

  data_ = std::move(next);
  ClampCamera();

  audio_.PlayTrack(track, true);
  Render();
  return data_->palette;
}

void LevelPreviewScreen::ClampCamera() noexcept {
  if (!data_.has_value()) {
    return;
  }

  const int max_cam_x = std::max(
    0,
    data_->map.width * static_cast<int>(assets::kTileWidth) -
      engine::kLogicalWidth
  );
  const int max_cam_y = std::max(
    0,
    data_->map.height * static_cast<int>(assets::kTileHeight) -
      presentation::kPlayfieldHeight
  );
  data_->cam_x = std::clamp(data_->cam_x, 0, max_cam_x);
  data_->cam_y = std::clamp(data_->cam_y, 0, max_cam_y);
}

void LevelPreviewScreen::Render() {
  if (!data_.has_value()) {
    return;
  }

  const Data& d = *data_;
  framebuffer_.Clear(0);
  engine::Blitter blitter(framebuffer_);

  const int water_y = d.area.water_y > 0 ? static_cast<int>(d.area.water_y)
                                         : presentation::kNoWaterLine;
  const int water_screen_y =
    d.area.water_y > 0 ? (water_y - d.cam_y) : presentation::kNoWaterLine;

  engine::Blitter playfield = blitter.Clipped(presentation::kPlayfieldRect);
  presentation::DrawTileMap(
    playfield,
    d.map,
    d.tiles,
    {d.cam_x, d.cam_y},
    water_y
  );

  if (!d.char_sprites.Frames().empty()) {
    const assets::SpriteFrame* spawn_frame = d.char_sprites.Find(0);
    if (spawn_frame == nullptr) {
      spawn_frame = &d.char_sprites.Frames().front();
    }

    const int spawn_x = static_cast<int>(d.area.spawns[0].WorldX());
    const int spawn_y = static_cast<int>(d.area.spawns[0].WorldY());
    presentation::DrawSprite(
      playfield,
      *spawn_frame,
      spawn_x - d.cam_x,
      spawn_y - d.cam_y,
      {.water_screen_y = water_screen_y}
    );
  }

  const presentation::HudState hud{
    .flakes = 0,
    .keys_mask = 0,
    .score = 0,
    .health_half_hearts = presentation::kDefaultHudHalfHearts,
    .lives = d.lives,
    .timer_seconds = presentation::kDefaultHudTimerSeconds,
  };
  presentation::DrawHudBar(
    blitter,
    hud_assets_,
    d.char_sprites,
    hud,
    presentation::kPlayfieldHeight
  );

  small_font_.DrawCentered(blitter, kScreenCenterX, kPreviewBannerY, d.title);
}

bool LevelPreviewScreen::Tick(const InputState& input) {
  if (input.back_pressed) {
    return true;
  }

  if (!data_.has_value()) {
    return false;
  }

  const int prev_x = data_->cam_x;
  const int prev_y = data_->cam_y;

  if (input.left) {
    data_->cam_x -= kPreviewPanSpeed;
  }

  if (input.right) {
    data_->cam_x += kPreviewPanSpeed;
  }

  if (input.up) {
    data_->cam_y -= kPreviewPanSpeed;
  }

  if (input.down) {
    data_->cam_y += kPreviewPanSpeed;
  }

  ClampCamera();
  if (data_->cam_x != prev_x || data_->cam_y != prev_y) {
    Render();
  }

  return false;
}

}  // namespace kellogg::game
