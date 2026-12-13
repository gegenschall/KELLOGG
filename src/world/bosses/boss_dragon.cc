#include "world/bosses/boss_dragon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include "world/anim_sequence.h"
#include "world/bosses/boss_animations.h"
#include "world/combat.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {
namespace {

constexpr int kSpawnX = 944;
constexpr int kSpawnY = 300;
constexpr int kWakePlayerY = 380;
constexpr int kInitialBobPhase = 1000;
constexpr int kInitialStateTimer = 1000;

constexpr std::int32_t kFlyByVxFp = 0x00028000;  // 2.5 px/f leftward
constexpr int kRespawnOffsetX = 300;
constexpr int kRespawnBaseY = 250;
constexpr int kSwoopRespawnAddY = 40;  // -> Y = 290
constexpr int kAttackTriggerAheadX = 100;
constexpr int kTelegraphFrames = 70;
constexpr int kFireballBreathFrames = 140;
constexpr int kFireballFireMask = 0x0F;
constexpr int kSwoopStepX = 2;
constexpr int kSwoopStepY = 1;
constexpr int kArenaBottomY = 380;
constexpr int kFireballSpawnOffsetX = -16;

constexpr int kAimTier0MinY = 310;
constexpr int kAimTier1MinY = 280;
constexpr std::uint8_t kFireballRandMaskHigh = 0x3FU;
constexpr std::uint8_t kFireballRandMaskLow = 0x1FU;
constexpr std::uint8_t kFireballAttackChanceMask = 0x03U;

constexpr int kFlashFrames = 70;
constexpr int kFlashToggleBit = 2;
constexpr int kDeathFrames = 210;
constexpr int kDeathDropStepY = 3;
constexpr int kDeathSpreadStep = 3;

constexpr int kBobPhaseStep = 21;
constexpr int kBobPhaseWrap = 2016;  // 0x7E0
constexpr double kSineTablePeriod = 2048.0;
constexpr double kSineTableMaxAmp = 127.0;
constexpr int kBobFixedShift = 12;  // sin8 << 12 -> +/-8.0 px in 16.16

constexpr int kHurtboxHalfSize = 8;
constexpr int kHeadStompHalfWidth = 20;
constexpr int kHeadStompTopOffset = 14;
constexpr int kHeadStompBottomOffset = 6;

constexpr std::uint16_t kBodyFlySprite = 0x0388U;
constexpr std::uint16_t kBodyTelegraphSprite = 0x0395U;
constexpr std::uint16_t kBodyAttackSprite = 0x0398U;
constexpr std::uint16_t kHeadTelegraphSprite = 0x0394U;
constexpr std::uint16_t kHeadSwoopSprite = 0x0397U;
constexpr std::uint16_t kWingsSwoopSprite = 0x0390U;
constexpr std::uint16_t kTailTelegraphSprite = 0x0396U;
constexpr std::uint16_t kTailSwoopSprite = 0x0399U;

constexpr std::uint32_t kLcgMultiplier = 1664525U;
constexpr std::uint32_t kLcgIncrement = 1013904223U;
constexpr unsigned kLcgByteShift = 16U;

struct PoseOffsets {
  int head_dx = 0;
  int head_dy = 0;
  int wings_dx = 0;
  int wings_dy = 0;
  int tail_dx = 0;
  int tail_dy = 0;
};

// Decoded from START.EXE Data6:0x6fd2 (FlyBy, Telegraph, Attack).
constexpr std::array<PoseOffsets, 3> kPoseOffsets = {{
  {-40, -1, -9, -2, 34, 2},
  {-30, -14, -6, -2, 36, 14},
  {-38, 11, -9, -2, 33, -9},
}};

struct AimTierSpec {
  std::int32_t vx_fp = 0;
  std::int32_t vy_fp = 0;
  int spawn_dy = 0;
  std::uint16_t head_sprite = 0;
  const AnimClip* clip = nullptr;
};

constexpr std::array<AimTierSpec, 3> kAimTiers = {{
  {-0x00020000, 0x00008000, 0, 0x0391U, &kDragonFireballTier0Clip},
  {-0x00014000, 0x00008000, 0, 0x0392U, &kDragonFireballTier1Clip},
  {-0x00018000, 0x00020000, 16, 0x0393U, &kDragonFireballTier2Clip},
}};

[[nodiscard]] const AimTierSpec& AimTier(int tier) noexcept {
  const int clamped =
    std::clamp(tier, 0, static_cast<int>(kAimTiers.size()) - 1);
  return kAimTiers[static_cast<std::size_t>(clamped)];
}

[[nodiscard]] std::size_t PoseIndexForPhase(DragonPhase phase) noexcept {
  switch (phase) {
    case DragonPhase::kFlyBy:
      return 0U;
    case DragonPhase::kTelegraph:
      return 1U;
    case DragonPhase::kSwoop:
    case DragonPhase::kFireball:
      return 2U;
  }

  return 0U;
}

[[nodiscard]] std::uint8_t NextRandomByte(DragonBoss& boss) noexcept {
  boss.rng_state = boss.rng_state * kLcgMultiplier + kLcgIncrement;
  return static_cast<std::uint8_t>(boss.rng_state >> kLcgByteShift);
}

void HurtPlayerAt(WorldStepContext& ctx, int cx, int cy) noexcept {
  const Box hurtbox{
    .left = cx - kHurtboxHalfSize,
    .top = cy - kHurtboxHalfSize,
    .right = cx + kHurtboxHalfSize,
    .bottom = cy + kHurtboxHalfSize,
  };
  TryApplyBossContactDamage(ctx.player, hurtbox, cx, ctx.feedback);
}

[[nodiscard]] std::int32_t ComputeDragonBobOffsetFp(int phase) noexcept {
  const double rad =
    (static_cast<double>(phase) / kSineTablePeriod) * (2.0 * std::numbers::pi);
  const auto sample =
    static_cast<std::int32_t>(std::lround(std::sin(rad) * kSineTableMaxAmp));
  return sample * (1 << kBobFixedShift);
}

void SyncCompositeParts(DragonBoss& boss) noexcept {
  const PoseOffsets& off = kPoseOffsets[PoseIndexForPhase(boss.phase)];
  const int bx = boss.body.PixelX();
  const int by = boss.body.PixelY();
  const int spread = boss.death_spread;

  boss.wings_x = bx + off.wings_dx;
  boss.wings_y = by + off.wings_dy - (2 * spread);
  boss.head_x = bx + off.head_dx - spread;
  boss.head_y = by + off.head_dy - spread;
  boss.tail_x = bx + off.tail_dx + spread;
  boss.tail_y = by + off.tail_dy - spread;
}

void UpdateBodySprite(DragonBoss& boss) noexcept {
  switch (boss.phase) {
    case DragonPhase::kFlyBy:
      boss.body_sprite_id = kBodyFlySprite;
      break;
    case DragonPhase::kTelegraph:
      boss.body_sprite_id = kBodyTelegraphSprite;
      break;
    case DragonPhase::kSwoop:
    case DragonPhase::kFireball:
      boss.body_sprite_id = kBodyAttackSprite;
      break;
  }
}

void StepSwoopMotion(DragonBoss& boss) noexcept {
  boss.body.x_fp -= FixedFromPx(kSwoopStepX);
  boss.body.y_fp += FixedFromPx(kSwoopStepY);
  if (boss.body.PixelY() > kArenaBottomY) {
    boss.phase = DragonPhase::kFlyBy;
  }
}

void StepFireballTimer(DragonBoss& boss) noexcept {
  --boss.state_timer;
  if (boss.state_timer <= 0) {
    boss.phase = DragonPhase::kFlyBy;
  }
}

void RespawnDragonRight(
  DragonBoss& boss,
  const WorldStepContext& ctx
) noexcept {
  boss.state_timer = kTelegraphFrames;
  boss.can_attack = true;
  boss.body.x_fp = ctx.player.body.x_fp + FixedFromPx(kRespawnOffsetX);
  boss.body.y_fp = FixedFromPx(kRespawnBaseY);
  boss.bob_offset_fp = 0;

  if ((NextRandomByte(boss) & 1U) != 0U) {
    boss.swoop_mode = true;
    boss.body.y_fp += FixedFromPx(kSwoopRespawnAddY);
    return;
  }

  boss.swoop_mode = false;
  const int rand_y =
    static_cast<int>(NextRandomByte(boss) & kFireballRandMaskHigh) +
    static_cast<int>(NextRandomByte(boss) & kFireballRandMaskLow);
  boss.body.y_fp += FixedFromPx(rand_y);

  // Fixed threshold order vs START.EXE Code3:0x9a1f..0x9a45 (see QUIRKS.md).
  const int y = boss.body.PixelY();
  boss.aim_tier = (y > kAimTier0MinY) ? 0 : (y > kAimTier1MinY ? 1 : 2);
}

void StepBodyPhase(DragonBoss& boss, const WorldStepContext& ctx) noexcept {
  switch (boss.phase) {
    case DragonPhase::kFlyBy:
      boss.body.x_fp -= kFlyByVxFp;
      if (boss.body.PixelX() <= ctx.env.camera.x - kRespawnOffsetX) {
        RespawnDragonRight(boss, ctx);
      }

      if (
        boss.can_attack &&
        boss.body.PixelX() < ctx.player.body.PixelX() + kAttackTriggerAheadX
      ) {
        boss.can_attack = false;
        if (boss.swoop_mode) {
          boss.phase = DragonPhase::kTelegraph;
        } else if ((NextRandomByte(boss) & kFireballAttackChanceMask) != 0U) {
          boss.phase = DragonPhase::kTelegraph;
          boss.state_timer = kTelegraphFrames;
        }
      }

      break;
    case DragonPhase::kTelegraph:
      --boss.state_timer;
      if (boss.state_timer <= 0) {
        if (boss.swoop_mode) {
          boss.phase = DragonPhase::kSwoop;
          StepSwoopMotion(boss);
        } else {
          boss.phase = DragonPhase::kFireball;
          boss.state_timer = kFireballBreathFrames;
          StepFireballTimer(boss);
        }
      }

      break;
    case DragonPhase::kSwoop:
      StepSwoopMotion(boss);
      break;
    case DragonPhase::kFireball:
      StepFireballTimer(boss);
      break;
  }
}

void StepHeadAndFireballs(DragonBoss& boss, WorldStepContext& ctx) {
  if (boss.hp > 0 && boss.flash_timer == 0) {
    const Box stomp_box{
      .left = boss.head_x - kHeadStompHalfWidth,
      .top = boss.head_y - kHeadStompTopOffset,
      .right = boss.head_x + kHeadStompHalfWidth,
      .bottom = boss.head_y - kHeadStompBottomOffset,
    };
    if (
      TryResolveBossStomp(
        ctx.player,
        stomp_box,
        /*inclusive_bounds=*/false,
        ctx.feedback
      )
    ) {
      boss.flash_timer = kFlashFrames;
      --boss.hp;
      if (boss.hp == 0) {
        boss.state_timer = kDeathFrames;
      }
    } else {
      HurtPlayerAt(ctx, boss.head_x, boss.head_y);
    }
  }

  if (
    boss.hp > 0 && boss.phase == DragonPhase::kFireball &&
    (boss.state_timer & kFireballFireMask) == 0
  ) {
    const AimTierSpec& tier = AimTier(boss.aim_tier);
    DragonFireball fb{};
    fb.aim_tier = boss.aim_tier;
    fb.body.x_fp = FixedFromPx(boss.head_x + kFireballSpawnOffsetX);
    fb.body.y_fp = FixedFromPx(boss.head_y + tier.spawn_dy);
    fb.anim.Reset(*tier.clip);
    boss.fireballs.push_back(fb);
  }

  switch (boss.phase) {
    case DragonPhase::kTelegraph:
      boss.head_sprite_id = kHeadTelegraphSprite;
      break;
    case DragonPhase::kSwoop:
      boss.head_sprite_id = kHeadSwoopSprite;
      break;
    case DragonPhase::kFireball:
      boss.head_sprite_id = AimTier(boss.aim_tier).head_sprite;
      break;
    case DragonPhase::kFlyBy:
      boss.head_anim.Step();
      boss.head_sprite_id =
        boss.head_anim.CurrentSpriteId(1, /*mirrorable=*/false);
      break;
  }
}

void StepFireballs(DragonBoss& boss, WorldStepContext& ctx) noexcept {
  std::erase_if(boss.fireballs, [&](DragonFireball& fb) -> bool {
    if (boss.flash_timer == 0) {
      HurtPlayerAt(ctx, fb.body.PixelX(), fb.body.PixelY());
    }

    fb.anim.Step();
    const AimTierSpec& tier = AimTier(fb.aim_tier);
    fb.body.x_fp += tier.vx_fp;
    fb.body.y_fp += tier.vy_fp;
    return fb.body.PixelY() >= kArenaBottomY;
  });
}

}  // namespace

void ResetDragon(DragonBoss& boss, std::uint32_t rng_seed) noexcept {
  boss = {};
  boss.body.x_fp = FixedFromPx(kSpawnX);
  boss.body.y_fp = FixedFromPx(kSpawnY);
  boss.bob_phase = kInitialBobPhase;
  boss.state_timer = kInitialStateTimer;
  boss.hp = DragonBoss::kInitialHp;
  boss.dormant = true;
  boss.can_attack = true;
  boss.rng_state = rng_seed;
  boss.wings_anim.Reset(kDragonWingsClip);
  boss.head_anim.Reset(kDragonHeadClip);
  boss.tail_anim.Reset(kDragonTailClip);
  UpdateBodySprite(boss);
  SyncCompositeParts(boss);
}

bool StepDragon(DragonBoss& boss, WorldStepContext& ctx) {
  if (boss.defeated_finished) {
    return true;
  }

  // 1. Body update & flash countdown.
  if (boss.hp > 0 && boss.flash_timer == 0) {
    HurtPlayerAt(ctx, boss.body.PixelX(), boss.body.PixelY());
  }

  if (boss.flash_timer > 0) {
    --boss.flash_timer;
    if ((boss.flash_timer & kFlashToggleBit) != 0) {
      boss.white_flash = !boss.white_flash;
    }
  } else {
    boss.white_flash = false;
  }

  if (boss.dormant) {
    if (ctx.player.body.PixelY() < kWakePlayerY) {
      boss.dormant = false;
    }
  } else if (boss.hp == 0) {
    boss.body.y_fp += FixedFromPx(kDeathDropStepY);
    boss.death_spread += kDeathSpreadStep;
    --boss.state_timer;
    if (boss.state_timer <= 0) {
      boss.defeated_finished = true;
    }
  } else {
    StepBodyPhase(boss, ctx);
  }

  // Sine bob & composite sync run every frame (including dormant/dying).
  boss.body.y_fp -= boss.bob_offset_fp;
  boss.bob_phase = (boss.bob_phase + kBobPhaseStep) % kBobPhaseWrap;
  boss.bob_offset_fp = ComputeDragonBobOffsetFp(boss.bob_phase);
  boss.body.y_fp += boss.bob_offset_fp;
  UpdateBodySprite(boss);
  SyncCompositeParts(boss);

  // 2. Head, wings, tail, and active fireballs.
  StepHeadAndFireballs(boss, ctx);

  if (boss.phase == DragonPhase::kSwoop) {
    boss.wings_sprite_id = kWingsSwoopSprite;
  } else {
    boss.wings_anim.Step();
    boss.wings_sprite_id =
      boss.wings_anim.CurrentSpriteId(1, /*mirrorable=*/false);
  }

  if (boss.hp > 0 && boss.flash_timer == 0) {
    HurtPlayerAt(ctx, boss.tail_x, boss.tail_y);
  }

  if (boss.phase == DragonPhase::kTelegraph) {
    boss.tail_sprite_id = kTailTelegraphSprite;
  } else if (boss.phase == DragonPhase::kSwoop) {
    boss.tail_sprite_id = kTailSwoopSprite;
  } else {
    boss.tail_anim.Step();
    boss.tail_sprite_id =
      boss.tail_anim.CurrentSpriteId(1, /*mirrorable=*/false);
  }

  StepFireballs(boss, ctx);
  return boss.defeated_finished;
}

void EmitDragonSprites(
  const DragonBoss& boss,
  std::vector<SpriteDrawCmd>& queue
) {
  const auto emit = [&](std::uint16_t sid, int x, int y, bool flash) {
    queue.push_back(
      {
        .layer = RenderLayer::kActors,
        .bank = SpriteBankId::kBoss,
        .sprite_id = sid,
        .world_x = x,
        .world_y = y,
        .white_flash = flash,
      }
    );
  };

  emit(
    boss.body_sprite_id,
    boss.body.PixelX(),
    boss.body.PixelY(),
    boss.white_flash
  );
  emit(boss.head_sprite_id, boss.head_x, boss.head_y, boss.white_flash);
  emit(boss.wings_sprite_id, boss.wings_x, boss.wings_y, boss.white_flash);
  emit(boss.tail_sprite_id, boss.tail_x, boss.tail_y, boss.white_flash);

  for (const DragonFireball& fb : boss.fireballs) {
    emit(
      fb.anim.CurrentSpriteId(1, /*mirrorable=*/false),
      fb.body.PixelX(),
      fb.body.PixelY(),
      false
    );
  }
}

}  // namespace kellogg::world::bosses
