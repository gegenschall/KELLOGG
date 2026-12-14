#ifndef KELLOGG_WORLD_BOSSES_BOSS_KROKODIL_H_
#define KELLOGG_WORLD_BOSSES_BOSS_KROKODIL_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "world/anim_sequence.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {

enum class KrokodilPhase : std::uint8_t {
  kBrake = 0,
  kSwimPatrol = 1,
  kTurn = 2,
  kWaterLeap = 3,
  kHitSubmerge = 4,
  kDying = 5,
};

// Boss 1: Krokodil (W1L7, KROKO.SRB, START.EXE Code3:0x91e7..0x9657).
struct KrokodilBoss {
  static constexpr int kMaxHits = 9;

  KinematicBody body{};
  AnimPlayer anim{};
  KrokodilPhase phase = KrokodilPhase::kSwimPatrol;
  int facing = 1;  // +1 right, -1 left
  int timer = 0;
  int hits_taken = 0;
  int base_water_y = 0;
  bool white_flash = false;
  bool defeated_finished = false;
};

void ResetKrokodil(
  KrokodilBoss& boss,
  std::optional<int> base_water_y
) noexcept;

// Steps Krokodil by one 70 Hz tick. Returns true once the death sink finishes.
[[nodiscard]] bool StepKrokodil(
  KrokodilBoss& boss,
  WorldStepContext& ctx
) noexcept;

void EmitKrokodilSprites(
  const KrokodilBoss& boss,
  std::vector<SpriteDrawCmd>& queue
);

}  // namespace kellogg::world::bosses

#endif
