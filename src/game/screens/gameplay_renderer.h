#ifndef KELLOGG_GAME_SCREENS_GAMEPLAY_RENDERER_H_
#define KELLOGG_GAME_SCREENS_GAMEPLAY_RENDERER_H_

#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"
#include "world/level_world.h"

namespace kellogg::game {

struct GameplaySpriteAssets {
  assets::SpriteSheet doors_sprites;
  assets::SpriteSheet vitamin_sprites;
  assets::SpriteSheet keys_sprites;
  assets::SpriteSheet flower_sprites;
  assets::SpriteSheet cloud_sprites;
  assets::SpriteSheet platform_sprites;
  assets::SpriteSheet enemy_sprites;
};

[[nodiscard]] GameplaySpriteAssets LoadGameplaySpriteAssets(
  const assets::FloppyArchive& archive
);

struct GameplayRenderView {
  const world::LevelWorld& world;
  const assets::LevelAssets& level_assets;
  const GameplaySpriteAssets& sprite_assets;
  const assets::PccImage& hud_bar;
  const assets::SpriteSheet& hud_sprites;
  const presentation::SmallFont& small_font;
  const GameStrings& strings;
  const RunState& run_state;
  int displayed_health_half_hearts = 0;
  bool paused = false;
};

// Renders gameplay playfield tiles, 3-layer sprite queue with water split and
// white-flash silhouettes, pause/timeout overlay banners, and the bottom
// 320x24 GAMEBAR HUD.
void RenderGameplay(engine::Blitter& blitter, const GameplayRenderView& view);

}  // namespace kellogg::game

#endif
