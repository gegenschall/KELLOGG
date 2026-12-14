#ifndef KELLOGG_WORLD_BOSSES_BOSS_SYSTEM_H_
#define KELLOGG_WORLD_BOSSES_BOSS_SYSTEM_H_

#include <optional>
#include <variant>
#include <vector>

#include "assets/game_ids.h"
#include "assets/level.h"
#include "world/bosses/boss_dragon.h"
#include "world/bosses/boss_krokodil.h"
#include "world/bosses/boss_schlange.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world {

using BossVariant = std::variant<
  std::monostate,
  bosses::KrokodilBoss,
  bosses::SchlangeBoss,
  bosses::DragonBoss>;

// Owns and steps the active boss encounter (if any) for a LevelWorld.
class BossSystem {
 public:
  void Initialize(assets::BossId boss_id, std::optional<int> base_water_y);

  void Reset(std::optional<int> base_water_y) noexcept;

  // Steps the active boss by one 70 Hz tick. Returns true once its defeat
  // sequence has completed.
  [[nodiscard]] bool Step(WorldStepContext& ctx, assets::TileMap& map);

  void EmitSprites(std::vector<SpriteDrawCmd>& queue) const;

  [[nodiscard]] bool LocksPlayerInput() const noexcept;

  [[nodiscard]] assets::BossId ActiveBossId() const noexcept {
    return boss_id_;
  }

  [[nodiscard]] const BossVariant& State() const noexcept {
    return boss_;
  }

 private:
  assets::BossId boss_id_ = assets::BossId::kNone;
  BossVariant boss_{};
};

}  // namespace kellogg::world

#endif
