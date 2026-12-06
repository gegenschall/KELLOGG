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
    BoxesOverlap(player_box, profile.body_box) && ApplyPlayerDamage(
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
  if (!player.IsActive()) {
    return CombatOutcome::kNone;
  }

  const Box player_box = player.Hitbox();

  if (stompable && player.IsFalling() && BoxesOverlap(player_box, stomp_box)) {
    LaunchPlayerSpring(player, kPlayerJumpVy, /*uninterruptible=*/false);
    feedback.Emit(WorldEvent::kEnemyDefeated);
    return CombatOutcome::kStomped;
  }

  if (
    BoxesOverlap(player_box, body_box) &&
    ApplyPlayerDamage(player, kEnemyContactDamageHp, source_x, feedback)
  ) {
    return CombatOutcome::kDamagedPlayer;
  }

  return CombatOutcome::kNone;
}

}  // namespace kellogg::world
