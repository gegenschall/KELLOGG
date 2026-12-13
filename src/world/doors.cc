#include "world/doors.h"

#include <cstdint>
#include <optional>
#include <vector>

#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "engine/input_state.h"
#include "world/entity_ids.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr int kDoorInteractWidth = 32;
constexpr int kDoorInteractHeight = 50;

// Open-overlay and switch-booth sprite IDs from START.EXE (1010:8af7..8b48).
// Closed doors for types 194, 196..198, and 200 are baked into the tilemap
// (START.EXE initializes sprite_id = 0xFFFF and swaps in the open overlay only
// upon activation at 1010:8d74). Only the switch booth (199) draws a closed
// sprite by default.
constexpr std::uint16_t kSpriteDoorSwitchOpen = 0x03A3U;
constexpr std::uint16_t kSpriteDoorLockedOpenFirst = 0x03A4U;
constexpr std::uint16_t kSpriteDoorUnlockedOpen = 0x03A7U;
constexpr std::uint16_t kSpriteDoorSwitchClosed = 0x03A8U;

[[nodiscard]] std::optional<std::uint16_t> SpriteForDoor(
  const Door& door
) noexcept {
  if (door.type_id == kEntitySwitchDoor) {
    return door.opened ? kSpriteDoorSwitchOpen : kSpriteDoorSwitchClosed;
  }

  if (!door.opened) {
    return std::nullopt;
  }

  if (
    door.type_id >= kEntityLockedDoorFirst &&
    door.type_id <= kEntityLockedDoorLast
  ) {
    return static_cast<std::uint16_t>(
      kSpriteDoorLockedOpenFirst + (door.type_id - kEntityLockedDoorFirst)
    );
  }

  if (door.type_id == kEntityUnlockedDoor) {
    return kSpriteDoorUnlockedOpen;
  }

  return std::nullopt;
}

[[nodiscard]] bool IsDoorEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityExitDoor ||
         (type_id >= kEntityLockedDoorFirst &&
           type_id <= kEntityLockedDoorLast) ||
         type_id == kEntitySwitchDoor || type_id == kEntityUnlockedDoor;
}

[[nodiscard]] Door MakeDoorFromArea(
  const assets::AreaEntity& ent,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  const int ex = static_cast<int>(ent.x);
  const int ey = static_cast<int>(ent.y);
  const int tx = ex / assets::kTilePx;
  const int ty = ey / assets::kTilePx;
  return {
    .x = ex,
    .y = ey,
    .type_id = ent.type_id,
    .spawn_target = collision.ReadMeta5(map, tx, ty),
    .secret_warp_level = collision.ReadMeta5(map, tx, ty + 1),
    .unlocked =
      (ent.type_id == kEntityUnlockedDoor || ent.type_id == kEntityExitDoor),
  };
}

}  // namespace

void DoorSystem::PopulateFromArea(
  const assets::AreaData& area,
  const assets::TileMap& map,
  const TileCollision& collision
) {
  doors_.clear();

  for (const assets::AreaEntity& ent : area.entities) {
    if (IsDoorEntityType(ent.type_id)) {
      doors_.push_back(MakeDoorFromArea(ent, map, collision));
    }
  }
}

DoorInteraction DoorSystem::TryInteract(
  WorldStepContext& ctx,
  const engine::InputState& input,
  const assets::AreaData& area
) noexcept {
  const PlayerState& player = ctx.player;
  LevelInventory& inventory = ctx.inventory;
  WorldFeedback& feedback = ctx.feedback;

  if (
    !input.special_pressed || !player.IsGrounded() || player.body.vx_fp != 0 ||
    !player.IsActive()
  ) {
    return {};
  }

  const int px = player.body.PixelX();
  const int py = player.body.PixelY();

  for (Door& door : doors_) {
    if (
      px < door.x || px > door.x + kDoorInteractWidth || py < door.y ||
      py > door.y + kDoorInteractHeight
    ) {
      continue;
    }

    if (door.type_id == kEntityExitDoor) {
      door.opened = true;
      feedback.Emit(WorldEvent::kDoorActivated);
      return {.kind = DoorInteractionKind::kExitDoor};
    }

    if (door.type_id == kEntitySwitchDoor) {
      door.opened = true;
      feedback.Emit(WorldEvent::kDoorActivated);
      return {.kind = DoorInteractionKind::kSwitchBooth};
    }

    if (
      door.type_id >= kEntityLockedDoorFirst &&
      door.type_id <= kEntityLockedDoorLast && !door.unlocked
    ) {
      const std::uint8_t required_bit = assets::KeyBitForSlot(
        static_cast<unsigned>(door.type_id - kEntityLockedDoorFirst)
      );
      if ((inventory.keys_mask & required_bit) == 0U) {
        continue;
      }

      inventory.keys_mask =
        static_cast<std::uint8_t>(inventory.keys_mask & ~required_bit);
      door.unlocked = true;
    }

    if (
      door.secret_warp_level >= 1 &&
      door.secret_warp_level <= assets::kCampaignLevelCount
    ) {
      door.opened = true;
      feedback.Emit(WorldEvent::kDoorActivated);
      return {
        .kind = DoorInteractionKind::kSecretWarp,
        .secret_warp_level = static_cast<int>(door.secret_warp_level),
      };
    }

    if (door.spawn_target < assets::kAreaSpawnCount) {
      const auto& dest = area.spawns[door.spawn_target];
      door.opened = true;
      feedback.Emit(WorldEvent::kDoorActivated);
      return {
        .kind = DoorInteractionKind::kTeleport,
        .target_x = static_cast<int>(dest.WorldX()),
        .target_y = static_cast<int>(dest.WorldY()),
      };
    }
  }

  return {};
}

void DoorSystem::CloseAll() noexcept {
  for (Door& door : doors_) {
    door.opened = false;
  }
}

void DoorSystem::EmitSprites(std::vector<SpriteDrawCmd>& queue) const {
  for (const Door& door : doors_) {
    const std::optional<std::uint16_t> sid = SpriteForDoor(door);
    if (!sid.has_value()) {
      continue;
    }

    queue.push_back(
      {
        .layer = RenderLayer::kDoors,
        .bank = SpriteBankId::kDoors,
        .sprite_id = *sid,
        .world_x = door.x,
        .world_y = door.y,
      }
    );
  }
}

}  // namespace kellogg::world
