#include "world/enemies/enemy_debris.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "world/camera.h"
#include "world/enemies/enemy_animations.h"
#include "world/enemies/enemy_factory.h"
#include "world/enemies/enemy_locomotion.h"
#include "world/enemies/enemy_types.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"

namespace kellogg::world {
namespace {

constexpr std::int32_t kDeathTumbleVxFp = 0x00010000;       // ±1.0 px/f
constexpr std::int32_t kDeathTumbleVyFp = -0x00028000;      // -2.5 px/f
constexpr std::int32_t kHopperDeathGravityFp = 0x00002000;  // 0.125 px/f^2

constexpr int kHelmetSpawnOffsetY = 40;
constexpr std::int32_t kHelmetBaseVxFp = 0x00008000;     // ±0.5 px/f
constexpr std::int32_t kHelmetMinVyFp = -0x00020000;     // -2.0 px/f
constexpr std::int32_t kHelmetGravityFp = 0x00001000;    // 0.0625 px/f^2
constexpr std::int32_t kHelmetMaxFallVyFp = 0x00030000;  // 3.0 px/f
constexpr int kHelmetVyJitterShift = 8;
constexpr int kHelmetVxFromVyShift = 3;

constexpr int kDeathDespawnBelowCamPx = 220;

constexpr std::uint32_t kLcgMultiplier = 1664525U;
constexpr std::uint32_t kLcgIncrement = 1013904223U;
constexpr std::uint32_t kLcgByteShift = 16U;
constexpr std::uint32_t kByteMask = 0xFFU;

}  // namespace

void EnemyDebrisPool::SpawnForDefeatedEnemy(const EnemyInstance& enemy) {
  // Matches START.EXE Code3:0x697b + 0x9c7e..0x9d7d + 0x767d.
  const int dir = enemy.facing < 0 ? -1 : 1;
  EnemyDebris body_debris{};
  body_debris.body.x_fp = enemy.body.x_fp;
  body_debris.body.y_fp = enemy.body.y_fp;
  body_debris.body.vx_fp = dir * kDeathTumbleVxFp;
  body_debris.body.vy_fp = kDeathTumbleVyFp;
  body_debris.gravity_fp = enemies::kEnemyGravityFp;
  body_debris.max_vy_fp = enemies::kEnemyMaxFallVyFp;
  body_debris.is_helmet = false;

  const enemies::EnemyTraits traits =
    enemies::DescribeEnemyTraits(enemy.behavior);
  bool spawn_helmet = false;

  switch (traits.death_debris) {
    case enemies::DeathDebrisKind::kFlying:
      body_debris.anim.Reset(enemies::kDeathFlyingClip);
      break;

    case enemies::DeathDebrisKind::kSnorkeling:
      body_debris.anim.Reset(enemies::kDeathSnorkelClip);
      break;

    case enemies::DeathDebrisKind::kTumbleJWithHelmet:
      // Shooters (0x69ba) and Armored Ants (0x7023) use 0x9d3c (J.SRB +
      // helmet).
      body_debris.anim.Reset(enemies::kDeathTumbleJClip);
      spawn_helmet = true;
      break;

    case enemies::DeathDebrisKind::kHopping:
      body_debris.gravity_fp = kHopperDeathGravityFp;
      body_debris.anim = enemy.anim;
      break;

    case enemies::DeathDebrisKind::kTumbleKWithHelmet:
      // Walking, Edge-Jumping, Lobbing, and Charging Ants (0x9d4b).
      body_debris.anim.Reset(enemies::kDeathTumbleKClip);
      spawn_helmet = true;
      break;
  }

  debris_.push_back(body_debris);

  if (!spawn_helmet) {
    return;
  }

  // Spinning helmet/cap debris (Code3:0x9cb1..0x9d2f).
  rng_state_ = rng_state_ * kLcgMultiplier + kLcgIncrement;
  const auto rand_byte =
    static_cast<std::int32_t>((rng_state_ >> kLcgByteShift) & kByteMask);
  const std::int32_t helmet_vy_fp =
    kHelmetMinVyFp - (rand_byte << kHelmetVyJitterShift);
  const std::int32_t helmet_vx_fp =
    (dir * kHelmetBaseVxFp) + (helmet_vy_fp >> kHelmetVxFromVyShift);

  EnemyDebris helmet{};
  helmet.body.x_fp = enemy.body.x_fp;
  helmet.body.y_fp = enemy.body.y_fp - FixedFromPx(kHelmetSpawnOffsetY);
  helmet.body.vx_fp = helmet_vx_fp;
  helmet.body.vy_fp = helmet_vy_fp;
  helmet.gravity_fp = kHelmetGravityFp;
  helmet.max_vy_fp = kHelmetMaxFallVyFp;
  helmet.anim.Reset(enemies::kHelmetDebrisClip);
  helmet.is_helmet = true;
  debris_.push_back(helmet);
}

void EnemyDebrisPool::Step(const CameraState& camera) noexcept {
  std::erase_if(debris_, [&](EnemyDebris& item) -> bool {
    if (item.body.PixelY() - camera.y >= kDeathDespawnBelowCamPx) {
      return true;
    }

    item.body.vy_fp =
      std::min(item.body.vy_fp + item.gravity_fp, item.max_vy_fp);
    item.body.y_fp += item.body.vy_fp;
    item.body.x_fp += item.body.vx_fp;
    item.anim.Step();
    return false;
  });
}

void EnemyDebrisPool::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const EnemyDebris& item : debris_) {
    queue.push_back(
      {
        .layer = item.is_helmet ? RenderLayer::kPlayer : RenderLayer::kActors,
        .bank = SpriteBankId::kEnemies,
        .sprite_id =
          item.anim.CurrentSpriteId(/*facing=*/1, /*mirrorable=*/false),
        .world_x = item.body.PixelX(),
        .world_y = item.body.PixelY(),
      }
    );
  }
}

}  // namespace kellogg::world
