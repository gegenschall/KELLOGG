#include "world/combat.h"

#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/world_context.h"

namespace kellogg::world {

void AwardEnemyDefeatScore(WorldFeedback& feedback) noexcept {
  feedback.score_delta += kEnemyDefeatScorePoints;
  feedback.Emit(WorldEvent::kEnemyDefeated);
}

CombatOutcome ResolvePlayerVsEnemy(
  PlayerState& player,
  const EnemyCombatProfile& profile,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsActive()) {
    return CombatOutcome::kNone;
  }

  const Box player_box = player.Hitbox();

  if (
    profile.vulnerable_to_milk && player.IsMilkInvincible() &&
    (BoxesOverlap(player_box, profile.body_box) ||
      BoxesOverlap(player_box, profile.stomp_box))
  ) {
    AwardEnemyDefeatScore(feedback);
    return CombatOutcome::kKilledByMilk;
  }

  if (
    profile.stompable && player.IsFalling() &&
    BoxesOverlap(player_box, profile.stomp_box)
  ) {
    LaunchPlayerSpring(player, kPlayerJumpVy, /*uninterruptible=*/false);
    feedback.Emit(WorldEvent::kEnemyDefeated);
    return CombatOutcome::kStomped;
  }

  if (
    profile.contact_damage_hp > 0 &&
    BoxesOverlap(player_box, profile.body_box) &&
    ApplyPlayerDamage(
      player,
      profile.contact_damage_hp,
      profile.source_x,
      feedback
    )
  ) {
    return CombatOutcome::kDamagedPlayer;
  }

  return CombatOutcome::kNone;
}

CombatOutcome ResolvePlayerVsProjectile(
  PlayerState& player,
  const Box& body_box,
  const Box& stomp_box,
  int source_x,
  bool stompable,
  WorldFeedback& feedback
) noexcept {
  return ResolvePlayerVsEnemy(
    player,
    {
      .body_box = body_box,
      .stomp_box = stomp_box,
      .source_x = source_x,
      .contact_damage_hp = kEnemyContactDamageHp,
      .stompable = stompable,
      .vulnerable_to_milk = false,
    },
    feedback
  );
}

bool TryResolveBossStomp(
  PlayerState& player,
  const Box& stomp_box,
  bool inclusive_bounds,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsFalling() || player.IsInWater()) {
    return false;
  }

  const int px = player.body.PixelX();
  const int py = player.body.PixelY();
  const bool hit = inclusive_bounds
                     ? (px >= stomp_box.left && px <= stomp_box.right &&
                         py >= stomp_box.top && py <= stomp_box.bottom)
                     : (px > stomp_box.left && px < stomp_box.right &&
                         py > stomp_box.top && py < stomp_box.bottom);
  if (!hit) {
    return false;
  }

  LaunchPlayerSpring(player, kPlayerJumpVy, /*uninterruptible=*/false);
  feedback.Emit(WorldEvent::kEnemyDefeated);
  return true;
}

bool TryApplyBossContactDamage(
  PlayerState& player,
  const Box& hurtbox,
  int source_x,
  WorldFeedback& feedback
) noexcept {
  if (!player.IsActive() || !BoxesOverlap(player.Hitbox(), hurtbox)) {
    return false;
  }

  return ApplyPlayerDamage(player, kEnemyContactDamageHp, source_x, feedback);
}

}  // namespace kellogg::world
