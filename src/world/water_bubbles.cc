#include "world/water_bubbles.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr std::int32_t kBubbleInitVx = 0x00028000;   // 2.5 px/f
constexpr std::int32_t kBubbleDecelX = 0x00000800;   // 0.03125 px/f^2
constexpr std::int32_t kBubbleRiseVy = -0x00010000;  // -1.0 px/f
constexpr int kBubbleMaxAgeFrames = 180;
constexpr int kBubbleSpawnHeightOffset = 20;
constexpr int kBubbleHitHalfSizePx = 10;

}  // namespace

void WaterBubblePool::Spawn(
  const PlayerState& player,
  WorldFeedback& feedback,
  std::size_t reserved_trapped_count
) {
  if (bubbles_.size() + reserved_trapped_count >= kMaxActiveBubbles) {
    return;
  }

  bubbles_.push_back(
    {
      .body =
        {
          .x_fp = player.body.x_fp,
          .y_fp = FixedFromPx(player.body.PixelY() - kBubbleSpawnHeightOffset),
          .vx_fp = player.facing * kBubbleInitVx,
          .vy_fp = kBubbleRiseVy,
        },
      .age = 0,
    }
  );
  feedback.Emit(WorldEvent::kBubbleSpawned);
}

bool WaterBubblePool::ConsumeOverlapping(const Box& target_box) noexcept {
  for (auto it = bubbles_.begin(); it != bubbles_.end(); ++it) {
    const int bx = it->body.PixelX();
    const int by = it->body.PixelY();
    const Box bbox{
      .left = bx - kBubbleHitHalfSizePx,
      .top = by - kBubbleHitHalfSizePx,
      .right = bx + kBubbleHitHalfSizePx,
      .bottom = by + kBubbleHitHalfSizePx,
    };
    if (BoxesOverlap(bbox, target_box)) {
      bubbles_.erase(it);
      return true;
    }
  }

  return false;
}

void WaterBubblePool::Step(std::optional<int> water_world_y) noexcept {
  std::erase_if(bubbles_, [&](WaterBubble& bubble) noexcept {
    ++bubble.age;
    bubble.body.x_fp += bubble.body.vx_fp;
    bubble.body.y_fp += kBubbleRiseVy;
    const std::int32_t vx = bubble.body.vx_fp;
    bubble.body.vx_fp =
      std::clamp<std::int32_t>(0, vx - kBubbleDecelX, vx + kBubbleDecelX);

    const int by = bubble.body.PixelY();
    return bubble.age >= kBubbleMaxAgeFrames ||
           (water_world_y.has_value() && by <= *water_world_y);
  });
}

void WaterBubblePool::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const WaterBubble& bubble : bubbles_) {
    const std::uint16_t sid = kWaterBubbleClip.SpriteIdAtTick(
      static_cast<std::uint32_t>(bubble.age),
      /*facing=*/1,
      /*mirrorable=*/false
    );
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kCharacter,
        .sprite_id = sid,
        .world_x = bubble.body.PixelX(),
        .world_y = bubble.body.PixelY(),
      }
    );
  }
}

}  // namespace kellogg::world
