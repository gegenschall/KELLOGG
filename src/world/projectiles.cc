#include "world/projectiles.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "assets/level.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr std::uint16_t kSpriteBubbleFirst = 0x008CU;
constexpr std::uint32_t kSpriteBubbleCount = 3U;
constexpr std::uint32_t kBubbleAnimPeriod = 15U;

constexpr std::int32_t kBubbleInitVx = 0x00028000;  // 2.5 px/f
constexpr std::int32_t kBubbleDecelX = 0x00000800;
constexpr std::int32_t kBubbleRiseVy = -0x00010000;  // -1.0 px/f
constexpr int kBubbleMaxAgeFrames = 180;
constexpr int kBubbleSpawnHeightOffset = 20;

constexpr std::uint16_t kSpriteBouncingFlakeFirst = 0x0190U;
constexpr std::uint32_t kSpriteBouncingFlakeCount = 8U;
constexpr std::uint32_t kBouncingFlakeAnimPeriod = 8U;

constexpr std::int32_t kBouncingFlakeGravity = 0x00003000;
constexpr std::int32_t kBouncingFlakeMaxVy = 0x00040000;
constexpr std::int32_t kBouncingFlakeMinBounceVy = 0x00010000;
constexpr int kBouncingFlakeBounceDivisor = 2;
constexpr int kBouncingFlakeCollectDelay = 70;
constexpr int kBouncingFlakeHalfSize = 8;

struct FlakeVelocity {
  std::int32_t vx_fp;
  std::int32_t vy_fp;
};

constexpr std::array<FlakeVelocity, 5> kBoxShatterVelocities = {{
  {-2 * kFpOne, -3 * kFpOne},
  {2 * kFpOne, -3 * kFpOne},
  {-1 * kFpOne, -2 * kFpOne},
  {1 * kFpOne, -2 * kFpOne},
  {0, -2 * kFpOne},
}};

}  // namespace

void ProjectilePool::SpawnBubble(
  const PlayerState& player,
  WorldFeedback& feedback
) {
  if (bubbles_.size() >= kMaxActiveBubbles) {
    return;
  }

  bubbles_.push_back(
    {
      .body =
        {
          .x_fp = player.body.x_fp,
          .y_fp = FixedFromPx(player.PixelY() - kBubbleSpawnHeightOffset),
          .vx_fp = player.facing * kBubbleInitVx,
          .vy_fp = kBubbleRiseVy,
        },
      .age = 0,
    }
  );
  feedback.Emit(WorldEvent::kBubbleSpawned);
}

void ProjectilePool::SpawnBoxFlakes(int center_x, int center_y) {
  for (const FlakeVelocity& vel : kBoxShatterVelocities) {
    bouncing_flakes_.push_back(
      {
        .body =
          {
            .x_fp = FixedFromPx(center_x),
            .y_fp = FixedFromPx(center_y),
            .vx_fp = vel.vx_fp,
            .vy_fp = vel.vy_fp,
          },
        .age = 0,
      }
    );
  }
}

void ProjectilePool::Step(WorldStepContext& ctx) noexcept {
  const assets::TileMap& map = ctx.env.map;
  const TileCollision& collision = ctx.env.collision;
  const std::optional<int> water_world_y = ctx.env.water_world_y;
  PlayerState& player = ctx.player;
  LevelInventory& inventory = ctx.inventory;
  WorldFeedback& feedback = ctx.feedback;

  std::erase_if(bubbles_, [&](WaterBubble& bubble) noexcept {
    ++bubble.age;
    bubble.body.x_fp += bubble.body.vx_fp;
    bubble.body.y_fp += kBubbleRiseVy;
    bubble.body.vx_fp = ApproachZero(bubble.body.vx_fp, kBubbleDecelX);

    const int by = bubble.body.PixelY();
    return bubble.age >= kBubbleMaxAgeFrames ||
           (water_world_y.has_value() && by <= *water_world_y);
  });

  std::erase_if(bouncing_flakes_, [&](BouncingFlake& flake) noexcept {
    ++flake.age;
    StepBouncingBody(
      flake.body,
      kBouncingFlakeGravity,
      kBouncingFlakeMaxVy,
      kBouncingFlakeMinBounceVy,
      kBouncingFlakeBounceDivisor,
      map,
      collision
    );

    if (!player.IsActive() || flake.age < kBouncingFlakeCollectDelay) {
      return false;
    }

    const int fx = flake.body.PixelX();
    const int fy = flake.body.PixelY();
    const Box fbox{
      fx - kBouncingFlakeHalfSize,
      fy - kBouncingFlakeHalfSize,
      fx + kBouncingFlakeHalfSize,
      fy + kBouncingFlakeHalfSize,
    };
    if (!BoxesOverlap(player.Hitbox(), fbox)) {
      return false;
    }

    const int heal_hp = inventory.CollectFlake(feedback);
    if (heal_hp > 0) {
      HealPlayer(player, heal_hp);
    }

    return true;
  });
}

void ProjectilePool::EmitSprites(RenderQueue& queue) const {
  for (const WaterBubble& bubble : bubbles_) {
    const std::uint16_t sid = CyclingSpriteId(
      kSpriteBubbleFirst,
      kSpriteBubbleCount,
      static_cast<std::uint32_t>(bubble.age),
      kBubbleAnimPeriod
    );
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kBubble,
      sid,
      bubble.body.PixelX(),
      bubble.body.PixelY()
    );
  }

  for (const BouncingFlake& flake : bouncing_flakes_) {
    const std::uint16_t sid = CyclingSpriteId(
      kSpriteBouncingFlakeFirst,
      kSpriteBouncingFlakeCount,
      static_cast<std::uint32_t>(flake.age),
      kBouncingFlakeAnimPeriod
    );
    queue.Push(
      RenderLayer::kActors,
      SpriteBankId::kCereal,
      sid,
      flake.body.PixelX(),
      flake.body.PixelY()
    );
  }
}

}  // namespace kellogg::world
