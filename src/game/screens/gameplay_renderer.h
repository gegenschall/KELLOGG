#ifndef KELLOGG_GAME_SCREENS_GAMEPLAY_RENDERER_H_
#define KELLOGG_GAME_SCREENS_GAMEPLAY_RENDERER_H_

#include "assets/asset_types.h"
#include "assets/level_loader.h"
#include "engine/blitter.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "world/level_world.h"

namespace kellogg::game {

struct GameplayRenderView {
  const world::LevelWorld& world;
  const assets::LevelAssets& level_assets;
  const assets::GameplaySpriteAssets& sprite_assets;
  const assets::HudAssets& hud_assets;
  const assets::SmallFontAssets& small_font;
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
