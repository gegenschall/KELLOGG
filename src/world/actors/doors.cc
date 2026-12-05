#include "world/actors/doors.h"

#include <cstdint>

#include "assets/ico.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "world/player_controller.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::world {
namespace {

constexpr int kTilePx = static_cast<int>(assets::kTileWidth);
constexpr int kDoorInteractWidth = 32;
constexpr int kDoorInteractHeight = 50;
constexpr int kMaxWarpLevel = 21;

constexpr std::uint8_t kEntityExitDoor = 194;
constexpr std::uint8_t kEntityLockedDoorFirst = 196;
constexpr std::uint8_t kEntityLockedDoorLast = 198;
constexpr std::uint8_t kEntitySwitchDoor = 199;
constexpr std::uint8_t kEntityUnlockedDoor = 200;

constexpr std::uint16_t kSpriteDoorSwitchOpen = 0x03A3U;
constexpr std::uint16_t kSpriteDoorLockedFirst = 0x03A4U;
constexpr std::uint16_t kSpriteDoorUnlocked = 0x03A7U;
constexpr std::uint16_t kSpriteDoorSwitchClosed = 0x03A8U;

}  // namespace

bool IsDoorEntityType(std::uint8_t type_id) noexcept {
  return type_id == kEntityExitDoor ||
         (type_id >= kEntityLockedDoorFirst &&
           type_id <= kEntityLockedDoorLast) ||
         type_id == kEntitySwitchDoor || type_id == kEntityUnlockedDoor;
}

DoorActor MakeDoorFromArea(
  const assets::AreaEntity& ent,
  const assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  const int ex = static_cast<int>(ent.x);
  const int ey = static_cast<int>(ent.y);
  const int tx = ex / kTilePx;
  const int ty = ey / kTilePx;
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

DoorInteraction TryInteractDoor(
  DoorActor& door,
  const WorldInput& input,
  PlayerState& player,
  const assets::AreaData& area,
  std::uint8_t& keys_mask,
  WorldFeedback& feedback
) noexcept {
  if (
    !input.special_pressed || !player.IsGrounded() || player.body.vx_fp != 0 ||
    !player.IsActive()
  ) {
    return {};
  }

  const int px = player.PixelX();
  const int py = player.PixelY();
  if (
    px < door.x || px > door.x + kDoorInteractWidth || py < door.y ||
    py > door.y + kDoorInteractHeight
  ) {
    return {};
  }

  if (door.type_id == kEntityExitDoor) {
    StartPlayerExitDoor(player);
    feedback.door_activated = true;
    return {.kind = DoorInteractionKind::kExitDoor};
  }

  if (door.type_id == kEntitySwitchDoor) {
    feedback.door_activated = true;
    return {.kind = DoorInteractionKind::kSwitchBooth};
  }

  if (
    door.type_id >= kEntityLockedDoorFirst &&
    door.type_id <= kEntityLockedDoorLast && !door.unlocked
  ) {
    const auto required_bit = static_cast<std::uint8_t>(
      1U << static_cast<unsigned>(door.type_id - kEntityLockedDoorFirst)
    );
    if ((keys_mask & required_bit) == 0U) {
      return {};
    }

    keys_mask = static_cast<std::uint8_t>(keys_mask & ~required_bit);
    door.unlocked = true;
  }

  if (door.secret_warp_level >= 1 && door.secret_warp_level <= kMaxWarpLevel) {
    feedback.door_activated = true;
    return {
      .kind = DoorInteractionKind::kSecretWarp,
      .secret_warp_level = static_cast<int>(door.secret_warp_level),
    };
  }

  if (door.spawn_target < assets::kAreaSpawnCount) {
    const auto& dest = area.spawns[door.spawn_target];
    feedback.door_activated = true;
    return {
      .kind = DoorInteractionKind::kTeleport,
      .target_x = static_cast<int>(dest.WorldX()),
      .target_y = static_cast<int>(dest.WorldY()),
    };
  }

  return {};
}

void EmitDoorSprite(
  const DoorActor& door,
  const assets::SpriteSheet& doors_sprites,
  RenderQueue& queue
) {
  std::uint16_t sid = kSpriteDoorUnlocked;
  if (door.type_id == kEntitySwitchDoor) {
    sid = kSpriteDoorSwitchClosed;
  } else if (
    door.type_id >= kEntityLockedDoorFirst &&
    door.type_id <= kEntityLockedDoorLast && !door.unlocked
  ) {
    sid = static_cast<std::uint16_t>(
      kSpriteDoorLockedFirst + (door.type_id - kEntityLockedDoorFirst)
    );
  } else if (door.type_id == kEntityExitDoor) {
    sid = kSpriteDoorSwitchOpen;
  }

  queue.Push(RenderLayer::kDoors, doors_sprites, sid, door.x, door.y);
}

}  // namespace kellogg::world
