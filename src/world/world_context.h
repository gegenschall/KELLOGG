#ifndef KELLOGG_WORLD_WORLD_CONTEXT_H_
#define KELLOGG_WORLD_WORLD_CONTEXT_H_

#include <cstdint>

namespace kellogg::world {

enum class DoorInteractionKind : std::uint8_t {
  kNone,
  kExitDoor,
  kSwitchBooth,
  kTeleport,
  kSecretWarp,
};

struct DoorInteraction {
  DoorInteractionKind kind = DoorInteractionKind::kNone;
  int target_x = 0;
  int target_y = 0;
  int secret_warp_level = 0;
};

// Audio/gameplay feedback emitted during one 70 Hz simulation tick, decoded by
// GameplayScreen into AudioController SFX calls and RunState updates.
struct WorldFeedback {
  bool jumped = false;
  bool flapped_or_splashed = false;
  bool player_hurt = false;
  bool flake_collected = false;
  bool healed_or_key = false;
  bool vitamin_collected = false;
  bool crumble_block = false;
  bool box_broken = false;
  bool spring_bounced = false;
  bool cloud_bounced = false;
  bool bubble_spawned = false;
  bool door_activated = false;

  std::uint32_t score_delta = 0;
  int flakes_delta = 0;
};

}  // namespace kellogg::world

#endif
