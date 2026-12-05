#ifndef KELLOGG_WORLD_ACTORS_BUBBLES_H_
#define KELLOGG_WORLD_ACTORS_BUBBLES_H_

#include <cstddef>
#include <optional>

#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/render_queue.h"

namespace kellogg::world {

inline constexpr std::size_t kMaxActiveBubbles = 2;

struct WaterBubbleActor {
  KinematicBody body{};
  int age = 0;
};

[[nodiscard]] WaterBubbleActor MakeWaterBubble(
  const PlayerState& player
) noexcept;

// Advances bubble position; returns true while alive, false when expired or
// surfaced.
[[nodiscard]] bool StepWaterBubble(
  WaterBubbleActor& bubble,
  std::optional<int> water_world_y
) noexcept;

void EmitWaterBubbleSprite(
  const WaterBubbleActor& bubble,
  const assets::SpriteSheet& bubble_sprites,
  RenderQueue& queue
);

}  // namespace kellogg::world

#endif
