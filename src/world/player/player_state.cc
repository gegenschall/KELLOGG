#include "world/player/player_state.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

#include "assets/asset_types.h"
#include "world/entity_ids.h"
#include "world/kinematic_body.h"
#include "world/world_context.h"

namespace kellogg::world {
namespace {

constexpr int kDuckHeightDivisor = 2;
constexpr int kInvulnBlinkMask = 2;
constexpr int kSmacksWaterOffset = 22;
constexpr int kToucanStandingHeight = 32;
constexpr int kToucanWaterOffset = 14;

constexpr std::int32_t kKnockbackVx = 0x00018000;            // 1.5 px/f
constexpr std::int32_t kKnockbackVy = -0x00028000;           // -2.5 px/f
constexpr std::int32_t kDeathLaunchVy = -0x00020000;         // -2.0 px/f
constexpr std::int32_t kDeathDriftVx = -0x00010000;          // -1.0 px/f
constexpr std::int32_t kDeathSparkleLaunchVy = -0x00020000;  // -2.0 px/f
constexpr std::int32_t kDeathSparkleDriftVx = -0x0000A000;   // -0.625 px/f

constexpr std::array<CharacterTraits, assets::kCharacterCount>
  kCharacterTraits = {{
    // kTony
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = kDefaultWaterOffset,
      .water_policy = WaterPolicy::kDamage,
      .can_sprint = true,
      .can_glide = false,
      .can_climb = false,
      .can_bubble = false,
    },
    // kSmacks
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = kSmacksWaterOffset,
      .water_policy = WaterPolicy::kSwim,
      .can_sprint = false,
      .can_glide = false,
      .can_climb = false,
      .can_bubble = true,
    },
    // kToucan
    {
      .standing_height = kToucanStandingHeight,
      .water_offset = kToucanWaterOffset,
      .water_policy = WaterPolicy::kFloat,
      .can_sprint = false,
      .can_glide = true,
      .can_climb = false,
      .can_bubble = false,
    },
    // kCoco
    {
      .standing_height = kDefaultStandingHeight,
      .water_offset = kDefaultWaterOffset,
      .water_policy = WaterPolicy::kDamage,
      .can_sprint = false,
      .can_glide = false,
      .can_climb = true,
      .can_bubble = false,
    },
  }};

}  // namespace

const CharacterTraits& TraitsForCharacter(assets::CharacterId id) noexcept {
  const auto idx = static_cast<std::size_t>(id);
  if (idx < kCharacterTraits.size()) {
    return kCharacterTraits[idx];
  }

  return kCharacterTraits[0];
}

bool PlayerState::WantLookDown() const noexcept {
  const auto* g = std::get_if<GroundedMode>(&mode);
  return g != nullptr && g->look_down_frames >= kLookDownHoldFrames;
}

int PlayerState::CurrentHeight() const noexcept {
  const int base = TraitsForCharacter(character).standing_height;
  const auto* g = std::get_if<GroundedMode>(&mode);
  return (g != nullptr && g->ducking) ? (base / kDuckHeightDivisor) : base;
}

Box PlayerState::Hitbox() const noexcept {
  return body.Hitbox(kPlayerHalfWidth, CurrentHeight());
}

bool PlayerState::IsVisible() const noexcept {
  // Matches START.EXE 1010:5ae4..5afe: both hurt and Milk Bottle invuln blink.
  if (invuln_timer > 0 && !IsDying()) {
    return (invuln_timer & kInvulnBlinkMask) == 0;
  }

  return true;
}

void ResetPlayerAt(
  PlayerState& player,
  assets::CharacterId character,
  int world_x,
  int world_y,
  int health
) noexcept {
  player = PlayerState{};
  player.character = character;
  player.body.x_fp = FixedFromPx(world_x);
  player.body.y_fp = FixedFromPx(world_y);
  player.health = std::clamp(health, kPlayerMinRespawnHealth, kPlayerMaxHealth);
}

void TeleportPlayerTo(PlayerState& player, int world_x, int world_y) noexcept {
  player.body.x_fp = FixedFromPx(world_x);
  player.body.y_fp = FixedFromPx(world_y);
  player.body.vx_fp = 0;
  player.body.vy_fp = 0;
  player.hint_armed = true;
  player.mode = AirborneMode{};
}

void SwitchPlayerCharacter(
  PlayerState& player,
  assets::CharacterId next_character
) noexcept {
  player.character = next_character;
  if (auto* g = std::get_if<GroundedMode>(&player.mode)) {
    g->sprinting = false;
  } else if (auto* a = std::get_if<AirborneMode>(&player.mode)) {
    a->sprinting = false;
  } else if (player.IsActive()) {
    player.mode = AirborneMode{};
  }
}

void HealPlayer(PlayerState& player, int heal_hp) noexcept {
  if (heal_hp <= 0 || !player.IsActive()) {
    return;
  }

  player.health = std::min(kPlayerMaxHealth, player.health + heal_hp);
}

void GrantMilkInvincibility(PlayerState& player) noexcept {
  player.invuln_timer = kPlayerMilkInvulnFrames;
  player.milk_invincible = true;
}

void StartPlayerFall(PlayerState& player) noexcept {
  const bool sprinting = player.IsSprinting();
  player.mode = AirborneMode{
    .jumped_since_grounded = false,
    .sprinting = sprinting,
  };
}

bool ApplyPlayerDamage(
  PlayerState& player,
  int damage_hp,
  int source_x,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsActive() || player.invuln_timer > 0 || damage_hp <= 0) {
    return false;
  }

  feedback.Emit(WorldEvent::kPlayerHurt);
  player.health = std::max(0, player.health - damage_hp);
  if (player.health <= 0) {
    StartPlayerDeath(player);
    return true;
  }

  const int push_dir = player.body.PixelX() >= source_x ? 1 : -1;
  player.body.vx_fp = push_dir * kKnockbackVx;
  player.body.vy_fp = kKnockbackVy;
  player.invuln_timer = kPlayerHurtInvulnFrames;
  player.milk_invincible = false;
  player.mode = AirborneMode{.jumped_since_grounded = true};
  return true;
}

void LaunchPlayerSpring(
  PlayerState& player,
  std::int32_t impulse_vy_fp,
  bool uninterruptible
) noexcept {
  player.body.vy_fp = impulse_vy_fp;
  player.mode = AirborneMode{
    .jumped_since_grounded = true,
    .uninterruptible_spring = uninterruptible,
    .air_frames = 0,
  };
}

void StartPlayerDeath(PlayerState& player) noexcept {
  if (player.IsDying()) {
    return;
  }

  player.health = 0;
  player.body.vx_fp = kDeathDriftVx;
  player.body.vy_fp = kDeathLaunchVy;
  KinematicBody sparkle{};
  sparkle.x_fp = player.body.x_fp;
  sparkle.y_fp = player.body.y_fp;
  sparkle.vx_fp = kDeathSparkleDriftVx;
  sparkle.vy_fp = kDeathSparkleLaunchVy;
  player.mode = DyingMode{
    .timer = kPlayerDeathDurationFrames,
    .sparkle_body = sparkle,
    .sparkle_active = true,
  };
}

void StartPlayerExitDoor(PlayerState& player) noexcept {
  player.body.vx_fp = 0;
  player.body.vy_fp = 0;
  player.mode = ExitingDoorMode{.timer = kPlayerExitDoorFrames};
}

}  // namespace kellogg::world
