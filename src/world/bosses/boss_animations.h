#ifndef KELLOGG_WORLD_BOSSES_BOSS_ANIMATIONS_H_
#define KELLOGG_WORLD_BOSSES_BOSS_ANIMATIONS_H_

#include <array>
#include <cstdint>

#include "world/anim_sequence.h"

namespace kellogg::world::bosses {

// Decoded START.EXE Data6 boss animation sequences (KROKO.SRB: 0x6588..0x65a4,
// DRAGON.SRB: 0x6f48..0x6fc8). Raw Data6 period values advance on countdown 0,
// so each frame displays for (raw_period + 1) ticks at 70 Hz.

// --- Boss 1: Krokodil (KROKO.SRB, mirrorable +0x32 when facing left) ---

// Data6:0x6588 — Swim patrol (period 0x14 -> 21 ticks, loop).
inline constexpr std::array<std::uint16_t, 4> kKrokoSwimFrames = {
  0x0387U,
  0x0388U,
  0x0389U,
  0x038AU,
};
inline constexpr AnimClip kKrokoSwimClip{
  .period_ticks = 21U,
  .frames = kKrokoSwimFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6594 — Turn around (period 0x14 -> 21 ticks, loop).
inline constexpr std::array<std::uint16_t, 1> kKrokoTurnFrames = {
  0x0385U,
};
inline constexpr AnimClip kKrokoTurnClip{
  .period_ticks = 21U,
  .frames = kKrokoTurnFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x659a — Brake & hit submerge (period 0x64 -> 101 ticks, loop).
inline constexpr std::array<std::uint16_t, 3> kKrokoBrakeFrames = {
  0x0384U,
  0x0386U,
  0x0384U,
};
inline constexpr AnimClip kKrokoBrakeClip{
  .period_ticks = 101U,
  .frames = kKrokoBrakeFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x65a4 — Water leap (period 0x1e -> 31 ticks, hold last frame).
inline constexpr std::array<std::uint16_t, 3> kKrokoLeapFrames = {
  0x038FU,
  0x038EU,
  0x038DU,
};
inline constexpr AnimClip kKrokoLeapClip{
  .period_ticks = 31U,
  .frames = kKrokoLeapFrames,
  .mode = AnimMode::kHold,
};

// --- Boss 3: Dragon (DRAGON.SRB, unmirrored left-facing sprites) ---

// Data6:0x6f48 — Dragon wings flap (period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 16> kDragonWingsFrames = {
  0x038DU,
  0x038DU,
  0x038DU,
  0x038DU,
  0x038DU,
  0x038DU,
  0x038DU,
  0x038EU,
  0x038FU,
  0x0390U,
  0x0390U,
  0x0390U,
  0x0390U,
  0x038FU,
  0x038EU,
  0x038DU,
};
inline constexpr AnimClip kDragonWingsClip{
  .period_ticks = 6U,
  .frames = kDragonWingsFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6f6c — Dragon head idle/fly (period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 16> kDragonHeadFrames = {
  0x0386U,
  0x0386U,
  0x0386U,
  0x0386U,
  0x0386U,
  0x0386U,
  0x0386U,
  0x0385U,
  0x0385U,
  0x0385U,
  0x0385U,
  0x0384U,
  0x0384U,
  0x0384U,
  0x0385U,
  0x0385U,
};
inline constexpr AnimClip kDragonHeadClip{
  .period_ticks = 6U,
  .frames = kDragonHeadFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6f90 — Dragon tail sway (period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 16> kDragonTailFrames = {
  0x038BU,
  0x038BU,
  0x038BU,
  0x038BU,
  0x038BU,
  0x038BU,
  0x038BU,
  0x038AU,
  0x038AU,
  0x038AU,
  0x038AU,
  0x0389U,
  0x0389U,
  0x0389U,
  0x038AU,
  0x038AU,
};
inline constexpr AnimClip kDragonTailClip{
  .period_ticks = 6U,
  .frames = kDragonTailFrames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6fb4 — Dragon fireball tier 0 (shallow, period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 3> kDragonFireballTier0Frames = {
  0x039AU,
  0x039BU,
  0x039CU,
};
inline constexpr AnimClip kDragonFireballTier0Clip{
  .period_ticks = 6U,
  .frames = kDragonFireballTier0Frames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6fbe — Dragon fireball tier 1 (medium, period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 3> kDragonFireballTier1Frames = {
  0x039DU,
  0x039EU,
  0x039FU,
};
inline constexpr AnimClip kDragonFireballTier1Clip{
  .period_ticks = 6U,
  .frames = kDragonFireballTier1Frames,
  .mode = AnimMode::kLoop,
};

// Data6:0x6fc8 — Dragon fireball tier 2 (steep, period 5 -> 6 ticks, loop).
inline constexpr std::array<std::uint16_t, 3> kDragonFireballTier2Frames = {
  0x03A0U,
  0x03A1U,
  0x03A2U,
};
inline constexpr AnimClip kDragonFireballTier2Clip{
  .period_ticks = 6U,
  .frames = kDragonFireballTier2Frames,
  .mode = AnimMode::kLoop,
};

}  // namespace kellogg::world::bosses

#endif
