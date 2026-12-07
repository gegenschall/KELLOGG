#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_ANIMATIONS_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_ANIMATIONS_H_

#include <array>
#include <cstdint>

#include "world/anim_sequence.h"

namespace kellogg::world::enemies {

// Decoded START.EXE Data6 enemy animation sequences (0x6486..0x6570, see
// animations.md). Every sprite ID is the raw 16-bit ID embedded in the
// corresponding A.SRB..O.SRB file merged into SpriteBankId::kEnemies.
// Facing left adds +50 (+0x32) for mirrorable frames.

// Data6:0x6486 — Snorkeling Ant swim (H.SRB: 0x07F..0x082 right, 0x0B1..0x0B4
// left).
inline constexpr std::array<std::uint16_t, 4> kSnorkelFrames = {
  0x007FU,
  0x0080U,
  0x0081U,
  0x0082U,
};
inline constexpr AnimClip kSnorkelClip{
  .period_ticks = 12U,
  .frames = kSnorkelFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6492 — Flying Ant hover/patrol (C.SRB: 0x0CA..0x0CD right).
inline constexpr std::array<std::uint16_t, 4> kFlyingFrames = {
  0x00CAU,
  0x00CBU,
  0x00CCU,
  0x00CDU,
};
inline constexpr AnimClip kFlyingClip{
  .period_ticks = 6U,
  .frames = kFlyingFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x649e — Walking & Edge-Jumping Ant walk (A.SRB: 0x064..0x067 right).
inline constexpr std::array<std::uint16_t, 4> kWalkFrames = {
  0x0064U,
  0x0065U,
  0x0066U,
  0x0067U,
};
inline constexpr AnimClip kWalkClip{
  .period_ticks = 6U,
  .frames = kWalkFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x64aa — Edge-Jumping Ant leap pose (B.SRB: 0x068 right).
inline constexpr std::array<std::uint16_t, 1> kEdgeJumpLeapFrames = {
  0x0068U,
};
inline constexpr AnimClip kEdgeJumpLeapClip{
  .period_ticks = 8U,
  .frames = kEdgeJumpLeapFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64b0 — Armored Ant & Patrolling Shooter walk.
// Spans D.SRB (0x06C, 0x06E, 0x06F) + E.SRB (0x06D) in unified kEnemies bank.
inline constexpr std::array<std::uint16_t, 4> kArmoredWalkFrames = {
  0x006CU,
  0x006DU,
  0x006EU,
  0x006FU,
};
inline constexpr AnimClip kArmoredWalkClip{
  .period_ticks = 8U,
  .frames = kArmoredWalkFrames,
  .mode = AnimMode::kLoop,
};

// Armored Ant stunned shell pose (D.SRB: 0x070 right).
inline constexpr std::array<std::uint16_t, 1> kArmoredStunnedFrames = {
  0x0070U,
};
inline constexpr AnimClip kArmoredStunnedClip{
  .period_ticks = 8U,
  .frames = kArmoredStunnedFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64bc — Shooter aim / fire (F.SRB: 0x071, 0x072 + O.SRB: 0x0C9).
inline constexpr std::array<std::uint16_t, 3> kShooterAimFrames = {
  0x0071U,
  0x0072U,
  0x00C9U,
};
inline constexpr AnimClip kShooterAimClip{
  .period_ticks = 7U,
  .frames = kShooterAimFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64c6 — Shooter recoil / cooldown (F.SRB: 0x073..0x077 right).
inline constexpr std::array<std::uint16_t, 10> kShooterRecoilFrames = {
  0x0073U,
  0x0074U,
  0x0075U,
  0x0074U,
  0x0075U,
  0x0074U,
  0x0074U,
  0x0075U,
  0x0076U,
  0x0077U,
};
inline constexpr AnimClip kShooterRecoilClip{
  .period_ticks = 12U,
  .frames = kShooterRecoilFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64de — Stationary Shooter idle (E.SRB: 0x06D right).
inline constexpr std::array<std::uint16_t, 1> kStationaryShooterIdleFrames = {
  0x006DU,
};
inline constexpr AnimClip kStationaryShooterIdleClip{
  .period_ticks = 12U,
  .frames = kStationaryShooterIdleFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64e4 — Charging / Ambush Ant idle (I.SRB: 0x086, 0x087).
// 0x086 has no +50 mirror frame; idle always renders unmirrored.
inline constexpr std::array<std::uint16_t, 2> kChargerIdleFrames = {
  0x0086U,
  0x0087U,
};
inline constexpr AnimClip kChargerIdleClip{
  .period_ticks = 70U,
  .frames = kChargerIdleFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x64ec — Charging / Ambush Ant dash (I.SRB: 0x084, 0x085 right).
inline constexpr std::array<std::uint16_t, 2> kChargerDashFrames = {
  0x0084U,
  0x0085U,
};
inline constexpr AnimClip kChargerDashClip{
  .period_ticks = 8U,
  .frames = kChargerDashFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x64f4 — Hopping Ant idle (N.SRB: 0x0C8, unmirrored).
inline constexpr std::array<std::uint16_t, 1> kHopperIdleFrames = {
  0x00C8U,
};
inline constexpr AnimClip kHopperIdleClip{
  .period_ticks = 10U,
  .frames = kHopperIdleFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x64fa — Hopping Ant jump (J.SRB: 0x088, 0x089, unmirrored).
inline constexpr std::array<std::uint16_t, 2> kHopperJumpFrames = {
  0x0088U,
  0x0089U,
};
inline constexpr AnimClip kHopperJumpClip{
  .period_ticks = 20U,
  .frames = kHopperJumpFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6502 — Lobbing / Throwing Ant idle (G.SRB: 0x079 right).
inline constexpr std::array<std::uint16_t, 1> kLobberIdleFrames = {
  0x0079U,
};
inline constexpr AnimClip kLobberIdleClip{
  .period_ticks = 12U,
  .frames = kLobberIdleFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6508 — Lobbing Ant windup (G.SRB: 0x07A, 0x07B + O.SRB: 0x0C9).
inline constexpr std::array<std::uint16_t, 3> kLobberWindupFrames = {
  0x007AU,
  0x007BU,
  0x00C9U,
};
inline constexpr AnimClip kLobberWindupClip{
  .period_ticks = 10U,
  .frames = kLobberWindupFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6512 — Lobbing Ant throw follow-through (G.SRB: 0x07C..0x07E right).
inline constexpr std::array<std::uint16_t, 3> kLobberThrowFrames = {
  0x007CU,
  0x007DU,
  0x007EU,
};
inline constexpr AnimClip kLobberThrowClip{
  .period_ticks = 12U,
  .frames = kLobberThrowFrames,
  .mode = AnimMode::kHold,
};

// Defeat tumble & helmet debris clips (Code3:0x697b, 0x9cb1, 0x9d30..0x9d7d).
// Verified live in START.EXE: period = 16 ticks, unmirrored.

// Data6:0x6550 — Shooter & Armored Ant death tumble (J.SRB: 0x088, 0x089).
inline constexpr std::array<std::uint16_t, 2> kDeathTumbleJFrames = {
  0x0088U,
  0x0089U,
};
inline constexpr AnimClip kDeathTumbleJClip{
  .period_ticks = 16U,
  .frames = kDeathTumbleJFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6562 — Walking/Edge-Jumping/Lobbing/Charging death tumble
// (K.SRB: 0x08A, 0x08B).
inline constexpr std::array<std::uint16_t, 2> kDeathTumbleKFrames = {
  0x008AU,
  0x008BU,
};
inline constexpr AnimClip kDeathTumbleKClip{
  .period_ticks = 16U,
  .frames = kDeathTumbleKFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x656a — Flying Ant death tumble (C.SRB: 0x0CE).
inline constexpr std::array<std::uint16_t, 1> kDeathFlyingFrames = {
  0x00CEU,
};
inline constexpr AnimClip kDeathFlyingClip{
  .period_ticks = 16U,
  .frames = kDeathFlyingFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6570 — Snorkeling Ant defeat tumble (H.SRB: 0x07F).
inline constexpr std::array<std::uint16_t, 1> kDeathSnorkelFrames = {
  0x007FU,
};
inline constexpr AnimClip kDeathSnorkelClip{
  .period_ticks = 16U,
  .frames = kDeathSnorkelFrames,
  .mode = AnimMode::kHold,
};

// Data6:0x6558 — Spinning helmet/cap debris (L.SRB: 0x08C..0x08E).
inline constexpr std::array<std::uint16_t, 3> kHelmetDebrisFrames = {
  0x008CU,
  0x008DU,
  0x008EU,
};
inline constexpr AnimClip kHelmetDebrisClip{
  .period_ticks = 16U,
  .frames = kHelmetDebrisFrames,
  .mode = AnimMode::kLoop,
};

}  // namespace kellogg::world::enemies

#endif
