#ifndef KELLOGG_WORLD_SPAWN_WINDOW_H_
#define KELLOGG_WORLD_SPAWN_WINDOW_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/level.h"
#include "world/camera.h"
#include "world/kinematic_body.h"

namespace kellogg::world {

// Lifecycle of an .ARE spawn record kept outside immutable assets::AreaData.
// Living entities scrolled off-screen transition kActive -> kDormant so they
// respawn cleanly on return (START.EXE FUN_1010_b69a), while defeated entities
// stay kDefeated for the remainder of the current life (Code3:0xb6af).
enum class SpawnSlotState : std::uint8_t {
  kDormant,
  kActive,
  kDefeated,
};

struct SpawnSlot {
  int spawn_x = 0;
  int spawn_y = 0;
  std::uint8_t type_id = 0;
  SpawnSlotState state = SpawnSlotState::kDormant;
};

// Camera-driven spawn & off-screen respawn registry for .ARE entities.
class SpawnWindow {
 public:
  void Clear() noexcept {
    slots_.clear();
  }

  void AddSlot(int spawn_x, int spawn_y, std::uint8_t type_id);

  template <typename Predicate>
  void PopulateFromArea(
    const assets::AreaData& area,
    Predicate&& filter,
    int offset_x = 0,
    int offset_y = 0
  ) {
    slots_.clear();
    for (const assets::AreaEntity& ent : area.entities) {
      if (!filter(ent.type_id)) {
        continue;
      }

      AddSlot(
        static_cast<int>(ent.x) + offset_x,
        static_cast<int>(ent.y) + offset_y,
        ent.type_id
      );
    }
  }

  template <typename SpawnFn>
  void ActivateInRect(const Box& spawn_rect, SpawnFn&& on_spawn) {
    for (std::size_t i = 0; i < slots_.size(); ++i) {
      SpawnSlot& slot = slots_[i];
      if (slot.state != SpawnSlotState::kDormant) {
        continue;
      }

      if (!PointInBox(slot.spawn_x, slot.spawn_y, spawn_rect)) {
        continue;
      }

      slot.state = SpawnSlotState::kActive;
      on_spawn(i, slot);
    }
  }

  void MarkDespawnedOffscreen(std::size_t slot_index) noexcept;
  void MarkDefeated(std::size_t slot_index) noexcept;
  void ResetActiveToDormant() noexcept;
  void ResetAllToDormant() noexcept;

  [[nodiscard]] const std::vector<SpawnSlot>& Slots() const noexcept {
    return slots_;
  }

  [[nodiscard]] std::size_t Size() const noexcept {
    return slots_.size();
  }

  [[nodiscard]] std::size_t CountInState(SpawnSlotState state) const noexcept;

 private:
  std::vector<SpawnSlot> slots_;
};

}  // namespace kellogg::world

#endif
