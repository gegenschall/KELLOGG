#include "world/actors/bubbles.h"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "assets/srb.h"
#include "world/kinematic_body.h"
#include "world/player_controller.h"
#include "world/render_queue.h"

namespace kellogg::world {
namespace {

constexpr std::uint16_t kSpriteBubbleFirst = 0x008CU;
constexpr std::uint16_t kSpriteBubbleCount = 3U;

constexpr std::int32_t kBubbleInitVx = 0x00028000;  // 2.5 px/f
constexpr std::int32_t kBubbleDecelX = 0x00000800;
constexpr std::int32_t kBubbleRiseVy = -0x00010000;  // -1.0 px/f
constexpr int kBubbleMaxAgeFrames = 180;
constexpr int kBubbleAnimPeriod = 15;
constexpr int kBubbleSpawnHeightOffset = 20;

}  // namespace

WaterBubbleActor MakeWaterBubble(const PlayerState& player) noexcept {
  return {
    .body =
      {
        .x_fp = player.body.x_fp,
        .y_fp = FixedFromPx(player.PixelY() - kBubbleSpawnHeightOffset),
        .vx_fp = player.facing * kBubbleInitVx,
        .vy_fp = kBubbleRiseVy,
      },
    .age = 0,
  };
}

bool StepWaterBubble(
  WaterBubbleActor& bubble,
  std::optional<int> water_world_y
) noexcept {
  ++bubble.age;
  bubble.body.x_fp += bubble.body.vx_fp;
  bubble.body.y_fp += kBubbleRiseVy;
  if (bubble.body.vx_fp > 0) {
    bubble.body.vx_fp = std::max(0, bubble.body.vx_fp - kBubbleDecelX);
  } else if (bubble.body.vx_fp < 0) {
    bubble.body.vx_fp = std::min(0, bubble.body.vx_fp + kBubbleDecelX);
  }

  const int by = bubble.body.PixelY();
  return bubble.age < kBubbleMaxAgeFrames &&
         (!water_world_y.has_value() || by > *water_world_y);
}

void EmitWaterBubbleSprite(
  const WaterBubbleActor& bubble,
  const assets::SpriteSheet& bubble_sprites,
  RenderQueue& queue
) {
  const auto sid = static_cast<std::uint16_t>(
    kSpriteBubbleFirst +
    static_cast<std::uint16_t>(
      (bubble.age / kBubbleAnimPeriod) % static_cast<int>(kSpriteBubbleCount)
    )
  );
  queue.Push(
    RenderLayer::kActors,
    bubble_sprites,
    sid,
    bubble.body.PixelX(),
    bubble.body.PixelY()
  );
}

}  // namespace kellogg::world
