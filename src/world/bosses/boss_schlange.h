#ifndef KELLOGG_WORLD_BOSSES_BOSS_SCHLANGE_H_
#define KELLOGG_WORLD_BOSSES_BOSS_SCHLANGE_H_

#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {

enum class SnakeTailScript : std::uint8_t {
  kRightToRight = 0,
  kRightToUp = 1,
  kUpToUp = 2,
  kUpToRight = 3,
  kRightToDown = 4,
  kDownToDown = 5,
  kDownToRight = 6,
  kUpToLeft = 7,
  kLeftToLeft = 8,
  kLeftToDown = 9,
  kDownToLeft = 10,
  kLeftToUp = 11,
};

// Boss 2: Schlange / Giant Snake (W2L7, BOSSNAKE.SRB + W2SNAKE.ICO,
// START.EXE Code3:0x8dad..0x91e6).
struct SchlangeBoss {
  static constexpr int kInitialHp = 10;

  // Head state
  int head_x = 0;
  int head_y = 0;
  int head_dir = 0;  // 0=+X, 1=-X, 2=-Y, 3=+Y
  std::uint16_t head_base_sprite = 0;
  std::uint16_t head_sprite_id = 0;
  std::uint32_t anim_tick = 0;
  int invuln_timer = 0;
  bool head_white_flash = false;

  // Tail state
  int tail_x = 0;
  int tail_y = 0;
  std::uint16_t tail_sprite_id = 0;
  SnakeTailScript tail_script = SnakeTailScript::kRightToRight;
  int tail_step = 0;

  // Shared snake state (moves 1 px/f while hp > 0, freezes while dying)
  int hp = kInitialHp;
  int death_ticks_remaining = 0;
  bool defeated_finished = false;

  [[nodiscard]] bool IsDying() const noexcept {
    return hp == 0 && !defeated_finished;
  }
};

void ResetSchlange(SchlangeBoss& boss) noexcept;

// Steps Schlange head + tail by one 70 Hz tick, dynamically carving snake body
// tiles and restoring path markers in `map`. Returns true once the death freeze
// completes.
[[nodiscard]] bool StepSchlange(
  SchlangeBoss& boss,
  WorldStepContext& ctx,
  assets::TileMap& map
) noexcept;

void EmitSchlangeSprites(
  const SchlangeBoss& boss,
  std::vector<SpriteDrawCmd>& queue
);

}  // namespace kellogg::world::bosses

#endif
