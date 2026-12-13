#ifndef KELLOGG_WORLD_BOSSES_BOSS_DRAGON_H_
#define KELLOGG_WORLD_BOSSES_BOSS_DRAGON_H_

#include <cstdint>
#include <vector>

#include "world/anim_sequence.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {

enum class DragonPhase : std::uint8_t {
  kFlyBy = 0,
  kTelegraph = 1,
  kSwoop = 2,
  kFireball = 3,
};

struct DragonFireball {
  KinematicBody body{};
  AnimPlayer anim{};
  int aim_tier = 0;  // 0 = shallow, 1 = medium, 2 = steep
};

// Boss 3: Endgegner / Dragon (W3L7, DRAGON.SRB, START.EXE
// Code3:0x9658..0x9c7a).
struct DragonBoss {
  static constexpr int kInitialHp = 9;
  static constexpr std::uint32_t kDefaultRngSeed = 0x19940307U;

  KinematicBody body{};
  int head_x = 0;
  int head_y = 0;
  int wings_x = 0;
  int wings_y = 0;
  int tail_x = 0;
  int tail_y = 0;

  AnimPlayer wings_anim{};
  AnimPlayer head_anim{};
  AnimPlayer tail_anim{};
  std::uint16_t body_sprite_id = 0;
  std::uint16_t head_sprite_id = 0;
  std::uint16_t wings_sprite_id = 0;
  std::uint16_t tail_sprite_id = 0;

  DragonPhase phase = DragonPhase::kFlyBy;
  int bob_phase = 0;
  std::int32_t bob_offset_fp = 0;

  int hp = kInitialHp;
  int state_timer = 0;
  int flash_timer = 0;
  int death_spread = 0;
  int aim_tier = 0;
  bool dormant = true;
  bool can_attack = true;
  bool swoop_mode = false;
  bool white_flash = false;
  bool defeated_finished = false;

  std::uint32_t rng_state = kDefaultRngSeed;
  std::vector<DragonFireball> fireballs;
};

void ResetDragon(
  DragonBoss& boss,
  std::uint32_t rng_seed = DragonBoss::kDefaultRngSeed
) noexcept;

// Steps the 4-part Dragon composite boss and its fireballs by one 70 Hz tick.
// Returns true once the 210-frame death explosion completes.
[[nodiscard]] bool StepDragon(DragonBoss& boss, WorldStepContext& ctx);

void EmitDragonSprites(
  const DragonBoss& boss,
  std::vector<SpriteDrawCmd>& queue
);

}  // namespace kellogg::world::bosses

#endif
