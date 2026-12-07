#include "world/spawn_window.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace kellogg::world {

void SpawnWindow::AddSlot(int spawn_x, int spawn_y, std::uint8_t type_id) {
  slots_.push_back(
    {
      .spawn_x = spawn_x,
      .spawn_y = spawn_y,
      .type_id = type_id,
      .state = SpawnSlotState::kDormant,
    }
  );
}

void SpawnWindow::MarkDespawnedOffscreen(std::size_t slot_index) noexcept {
  if (slot_index >= slots_.size()) {
    return;
  }

  if (slots_[slot_index].state == SpawnSlotState::kActive) {
    slots_[slot_index].state = SpawnSlotState::kDormant;
  }
}

void SpawnWindow::MarkDefeated(std::size_t slot_index) noexcept {
  if (slot_index >= slots_.size()) {
    return;
  }

  slots_[slot_index].state = SpawnSlotState::kDefeated;
}

void SpawnWindow::ResetActiveToDormant() noexcept {
  for (SpawnSlot& slot : slots_) {
    if (slot.state == SpawnSlotState::kActive) {
      slot.state = SpawnSlotState::kDormant;
    }
  }
}

void SpawnWindow::ResetAllToDormant() noexcept {
  for (SpawnSlot& slot : slots_) {
    slot.state = SpawnSlotState::kDormant;
  }
}

std::size_t SpawnWindow::CountInState(SpawnSlotState state) const noexcept {
  return static_cast<std::size_t>(
    std::ranges::count_if(slots_, [state](const SpawnSlot& slot) noexcept {
      return slot.state == state;
    })
  );
}

}  // namespace kellogg::world
