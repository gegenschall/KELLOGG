#include "world/bosses/boss_system.h"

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
#include "world/world_utils.h"

namespace kellogg::world {

void BossSystem::Initialize(
  assets::BossId boss_id,
  std::optional<int> base_water_y
) {
  boss_id_ = boss_id;
  switch (boss_id) {
    case assets::BossId::kNone:
      boss_.emplace<std::monostate>();
      break;
    case assets::BossId::kKrokodil:
      bosses::ResetKrokodil(
        boss_.emplace<bosses::KrokodilBoss>(),
        base_water_y
      );
      break;
    case assets::BossId::kSchlange:
      bosses::ResetSchlange(boss_.emplace<bosses::SchlangeBoss>());
      break;
    case assets::BossId::kDragon:
      bosses::ResetDragon(boss_.emplace<bosses::DragonBoss>());
      break;
  }
}

void BossSystem::Reset(std::optional<int> base_water_y) noexcept {
  std::visit(
    Overloaded{
      [](std::monostate&) noexcept {},
      [base_water_y](bosses::KrokodilBoss& b) noexcept {
        bosses::ResetKrokodil(b, base_water_y);
      },
      [](bosses::SchlangeBoss& b) noexcept { bosses::ResetSchlange(b); },
      [](bosses::DragonBoss& b) noexcept { bosses::ResetDragon(b); },
    },
    boss_
  );
}

bool BossSystem::LocksPlayerInput() const noexcept {
  if (const auto* snake = std::get_if<bosses::SchlangeBoss>(&boss_)) {
    return snake->IsDying();
  }

  return false;
}

bool BossSystem::Step(WorldStepContext& ctx, assets::TileMap& map) {
  return std::visit(
    Overloaded{
      [](std::monostate&) noexcept { return false; },
      [&](bosses::KrokodilBoss& b) noexcept {
        return bosses::StepKrokodil(b, ctx);
      },
      [&](bosses::SchlangeBoss& b) noexcept {
        return bosses::StepSchlange(b, ctx, map);
      },
      [&](bosses::DragonBoss& b) { return bosses::StepDragon(b, ctx); },
    },
    boss_
  );
}

void BossSystem::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  std::visit(
    Overloaded{
      [](const std::monostate&) noexcept {},
      [&](const bosses::KrokodilBoss& b) {
        bosses::EmitKrokodilSprites(b, queue);
      },
      [&](const bosses::SchlangeBoss& b) {
        bosses::EmitSchlangeSprites(b, queue);
      },
      [&](const bosses::DragonBoss& b) { bosses::EmitDragonSprites(b, queue); },
    },
    boss_
  );
}

}  // namespace kellogg::world
