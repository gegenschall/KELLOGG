#ifndef KELLOGG_GAME_GAMEPLAY_RENDERER_H_
#define KELLOGG_GAME_GAMEPLAY_RENDERER_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "assets/level_loader.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "presentation/small_font_renderer.h"
#include "world/level_world.h"
#include "world/render_queue.h"

namespace kellogg::game {

struct GameplayRenderView {
  const world::LevelWorld& world;
  const assets::LevelAssets& level_assets;
  const assets::GameplaySpriteAssets& sprite_assets;
  const assets::HudAssets& hud_assets;
  const presentation::SmallFontRenderer& small_font;
  const GameStrings& strings;
  const RunState& run_state;
  bool paused = false;
};

// Stateless renderer for gameplay playfield tiles, 3-layer RenderQueue sprites
// with water split and white-flash silhouettes, pause/timeout overlay banners,
// and the bottom 320x24 GAMEBAR HUD.
class GameplayRenderer {
 public:
  [[nodiscard]] static const assets::SpriteFrame* ResolveSpriteFrame(
    const assets::LevelAssets& level_assets,
    const assets::GameplaySpriteAssets& sprite_assets,
    world::SpriteBankId bank,
    std::uint16_t sprite_id
  ) noexcept;

  static void Render(engine::Blitter& blitter, const GameplayRenderView& view);
};

}  // namespace kellogg::game

#endif
