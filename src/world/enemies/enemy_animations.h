#ifndef KELLOGG_WORLD_ENEMIES_ENEMY_ANIMATIONS_H_
#define KELLOGG_WORLD_ENEMIES_ENEMY_ANIMATIONS_H_

#include <array>
#include <cstdint>

#include "world/anim_sequence.h"

namespace kellogg::world::enemies {

// Decoded Data6 enemy animation sequences (0x6486..0x6558, animations.md).
// Every clip matches START.EXE's exact frame list, 70 Hz period, and mode.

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

// Smacks' underwater bubble overlay (Data6:0x6544, SMACKS.SRB / kCharacter).
inline constexpr std::array<std::uint16_t, 4> kBubbleOverlayFrames = {
  0x001DU,
  0x001EU,
  0x001FU,
  0x001EU,
};
inline constexpr AnimClip kBubbleOverlayClip{
  .period_ticks = 8U,
  .frames = kBubbleOverlayFrames,
  .mode = AnimMode::kLoop,
};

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

inline constexpr std::array<std::uint16_t, 1> kEdgeJumpLeapFrames = {
  0x0068U,
};
inline constexpr AnimClip kEdgeJumpLeapClip{
  .period_ticks = 8U,
  .frames = kEdgeJumpLeapFrames,
  .mode = AnimMode::kHold,
};

// Spans D.SRB (0x6c, 0x6e, 0x6f) + E.SRB (0x6d) in unified kEnemies bank.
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

inline constexpr std::array<std::uint16_t, 1> kArmoredStunnedFrames = {
  0x0070U,
};
inline constexpr AnimClip kArmoredStunnedClip{
  .period_ticks = 8U,
  .frames = kArmoredStunnedFrames,
  .mode = AnimMode::kHold,
};

// Spans F.SRB (0x71, 0x72) + O.SRB (0xc9).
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

inline constexpr std::array<std::uint16_t, 1> kStationaryShooterIdleFrames = {
  0x006DU,
};
inline constexpr AnimClip kStationaryShooterIdleClip{
  .period_ticks = 12U,
  .frames = kStationaryShooterIdleFrames,
  .mode = AnimMode::kHold,
};

// I.SRB: 0x086 has no +50 mirror frame; idle always renders unmirrored.
inline constexpr std::array<std::uint16_t, 2> kChargerIdleFrames = {
  0x0086U,
  0x0087U,
};
inline constexpr AnimClip kChargerIdleClip{
  .period_ticks = 70U,
  .frames = kChargerIdleFrames,
  .mode = AnimMode::kLoop,
};

inline constexpr std::array<std::uint16_t, 2> kChargerDashFrames = {
  0x0084U,
  0x0085U,
};
inline constexpr AnimClip kChargerDashClip{
  .period_ticks = 8U,
  .frames = kChargerDashFrames,
  .mode = AnimMode::kLoop,
};

// N.SRB (0xc8) and J.SRB (0x88, 0x89) have mirror_flag == 0 (unmirrored).
inline constexpr std::array<std::uint16_t, 1> kHopperIdleFrames = {
  0x00C8U,
};
inline constexpr AnimClip kHopperIdleClip{
  .period_ticks = 10U,
  .frames = kHopperIdleFrames,
  .mode = AnimMode::kHold,
};

inline constexpr std::array<std::uint16_t, 2> kHopperJumpFrames = {
  0x0088U,
  0x0089U,
};
inline constexpr AnimClip kHopperJumpClip{
  .period_ticks = 20U,
  .frames = kHopperJumpFrames,
  .mode = AnimMode::kHold,
};

inline constexpr std::array<std::uint16_t, 1> kLobberIdleFrames = {
  0x0079U,
};
inline constexpr AnimClip kLobberIdleClip{
  .period_ticks = 12U,
  .frames = kLobberIdleFrames,
  .mode = AnimMode::kHold,
};

// Spans G.SRB (0x7a, 0x7b) + O.SRB (0xc9).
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
inline constexpr std::array<std::uint16_t, 2> kDeathTumbleJFrames = {
  0x0088U,
  0x0089U,
};
inline constexpr AnimClip kDeathTumbleJClip{
  .period_ticks = 16U,
  .frames = kDeathTumbleJFrames,
  .mode = AnimMode::kHold,
};

inline constexpr std::array<std::uint16_t, 2> kDeathTumbleKFrames = {
  0x008AU,
  0x008BU,
};
inline constexpr AnimClip kDeathTumbleKClip{
  .period_ticks = 16U,
  .frames = kDeathTumbleKFrames,
  .mode = AnimMode::kHold,
};

inline constexpr std::array<std::uint16_t, 1> kDeathFlyingFrames = {
  0x00CEU,
};
inline constexpr AnimClip kDeathFlyingClip{
  .period_ticks = 16U,
  .frames = kDeathFlyingFrames,
  .mode = AnimMode::kHold,
};

inline constexpr std::array<std::uint16_t, 1> kDeathSnorkelFrames = {
  0x007FU,
};
inline constexpr AnimClip kDeathSnorkelClip{
  .period_ticks = 16U,
  .frames = kDeathSnorkelFrames,
  .mode = AnimMode::kHold,
};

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
