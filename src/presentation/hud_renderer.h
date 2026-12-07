#ifndef KELLOGG_PRESENTATION_HUD_RENDERER_H_
#define KELLOGG_PRESENTATION_HUD_RENDERER_H_

#include <cstdint>

#include "assets/asset_types.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"

namespace kellogg::presentation {

inline constexpr int kDefaultHudHalfHearts = 12;
inline constexpr int kDefaultHudLives = 3;
inline constexpr int kDefaultHudTimerSeconds = 300;

struct HudState {
  int flakes = 0;
  std::uint8_t keys_mask = 0;
  std::uint32_t score = 0;
  int health_half_hearts = kDefaultHudHalfHearts;
  int lives = kDefaultHudLives;
  int timer_seconds = kDefaultHudTimerSeconds;
};

// Draws the 320x24 bottom GAMEBAR HUD at (0, dst_y) using the blitter.
void DrawHudBar(
  engine::Blitter& blitter,
  const assets::HudAssets& hud_assets,
  const assets::SpriteSheet& character_sprites,
  const HudState& state,
  int dst_y = engine::kPlayfieldHeight
) noexcept;

}  // namespace kellogg::presentation

#endif
