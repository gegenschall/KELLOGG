#ifndef KELLOGG_GAME_LEVEL_OBJECTS_H_
#define KELLOGG_GAME_LEVEL_OBJECTS_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "assets/srb.h"
#include "game/input_state.h"
#include "game/player_physics.h"
#include "game/run_state.h"
#include "game/tile_collision.h"

namespace kellogg::game {

struct FlakeTile {
  int tx = 0;
  int ty = 0;
  std::uint8_t variant = 0;
  bool collected = false;
};

struct AnimatedBlock {
  int tx = 0;
  int ty = 0;
  std::uint16_t current_tile = 0;
  std::uint16_t target_tile = 0;
  int step_dir = 1;
  int timer = 0;
};

struct PickupItem {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  bool collected = false;
};

struct CerealBox {
  int x = 0;
  int y = 0;
  bool broken = false;
};

struct BouncingFlake {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t vx_fp = 0;
  std::int32_t vy_fp = 0;
  int age = 0;
  bool collected = false;
};

struct SpringFlower {
  int x = 0;
  int y = 0;
  int compress_offset = 0;
};

struct VanishingCloud {
  int x = 0;
  int y = 0;
  bool triggered = false;
  int timer = 0;
  bool vanished = false;
  int respawn_timer = 0;
};

struct MovingPlatform {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t dx_fp = 0;
  std::int32_t dy_fp = 0;
  int anchor_x = 0;
  int anchor_y = 0;
  std::uint8_t style = 0;
  std::uint8_t path = 0;
  bool spiked = false;
  bool wait_or_ccw = false;
  bool phase_or_reverse = false;
  bool started = true;
  int dir = 1;
  int pause_timer = 0;
};

struct DoorObject {
  int x = 0;
  int y = 0;
  std::uint8_t type_id = 0;
  std::uint8_t spawn_target = 0;
  std::uint8_t secret_warp_level = 0;
  bool unlocked = false;
};

struct WaterBubble {
  std::int32_t x_fp = 0;
  std::int32_t y_fp = 0;
  std::int32_t vx_fp = 0;
  int age = 0;
};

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

// Audio/event feedback accumulated during one 70 Hz interactive-object tick.
struct ObjectStepFeedback {
  bool flake_collected = false;
  bool healed_or_key = false;
  bool vitamin_collected = false;
  bool crumble_block = false;
  bool box_broken = false;
  bool spring_bounced = false;
  bool cloud_bounced = false;
  bool player_hurt = false;
  bool bubble_spawned = false;
  bool door_activated = false;
};

// Interactive level entities & 70 Hz object simulation extracted from
// GameplayScreen so object rules can be unit-tested independently of rendering
// and audio.
class LevelObjects {
 public:
  void Populate(
    const assets::AreaData& area,
    assets::TileMap& map,
    const TileCollision& collision
  );

  void TriggerBlockAnimation(
    assets::TileMap& map,
    int tx,
    int ty,
    bool from_below,
    ObjectStepFeedback& feedback
  );

  void StepMovingPlatforms(
    const assets::TileMap& map,
    const TileCollision& collision
  ) noexcept;

  void CarryRidingPlayer(PlayerState& player) const noexcept;

  void ResolveMovingPlatformRiding(
    PlayerState& player,
    ObjectStepFeedback& feedback
  ) noexcept;

  void UpdateFlakeTiles(
    assets::TileMap& map,
    PlayerState& player,
    RunState& run_state,
    ObjectStepFeedback& feedback
  ) noexcept;

  void UpdateAnimatedBlocks(assets::TileMap& map);

  void UpdatePickups(
    PlayerState& player,
    const assets::GameplayAssets& assets,
    const assets::SpriteSheet& cereal_sprites,
    RunState& run_state,
    ObjectStepFeedback& feedback
  ) noexcept;

  void UpdateCerealBoxesAndBouncingFlakes(
    const assets::TileMap& map,
    const TileCollision& collision,
    PlayerState& player,
    const assets::GameplayAssets& assets,
    RunState& run_state,
    ObjectStepFeedback& feedback
  );

  void UpdateSpringsAndClouds(
    PlayerState& player,
    const assets::GameplayAssets& assets,
    ObjectStepFeedback& feedback
  ) noexcept;

  void SpawnBubble(const PlayerState& player, ObjectStepFeedback& feedback);
  void UpdateBubbles(std::optional<int> water_world_y);

  DoorInteraction TryInteractWithDoor(
    const InputState& input,
    PlayerState& player,
    const assets::AreaData& area,
    ObjectStepFeedback& feedback
  ) noexcept;

  void ClearTransientOnWarpOrRespawn() noexcept;

  [[nodiscard]] int CollectedFlakes() const noexcept {
    return collected_flakes_;
  }

  [[nodiscard]] std::uint8_t KeysMask() const noexcept {
    return keys_mask_;
  }

  [[nodiscard]] std::uint8_t VitaminsMask() const noexcept {
    return vitamins_mask_;
  }

  [[nodiscard]] const std::vector<FlakeTile>& FlakeTiles() const noexcept {
    return flake_tiles_;
  }

  [[nodiscard]] const std::vector<AnimatedBlock>&
  AnimatedBlocks() const noexcept {
    return animated_blocks_;
  }

  [[nodiscard]] const std::vector<PickupItem>& Pickups() const noexcept {
    return pickups_;
  }

  [[nodiscard]] const std::vector<CerealBox>& CerealBoxes() const noexcept {
    return cereal_boxes_;
  }

  [[nodiscard]] const std::vector<BouncingFlake>&
  BouncingFlakes() const noexcept {
    return bouncing_flakes_;
  }

  [[nodiscard]] const std::vector<SpringFlower>&
  SpringFlowers() const noexcept {
    return spring_flowers_;
  }

  [[nodiscard]] const std::vector<VanishingCloud>&
  VanishingClouds() const noexcept {
    return vanishing_clouds_;
  }

  [[nodiscard]] const std::vector<MovingPlatform>&
  MovingPlatforms() const noexcept {
    return moving_platforms_;
  }

  [[nodiscard]] const std::vector<DoorObject>& Doors() const noexcept {
    return doors_;
  }

  [[nodiscard]] const std::vector<WaterBubble>& Bubbles() const noexcept {
    return bubbles_;
  }

  // Shared sprite lookups used by both collision and GameplayScreen rendering.
  [[nodiscard]] static const assets::SpriteFrame* PickupSpriteFrame(
    std::uint8_t type_id,
    const assets::GameplayAssets& assets,
    const assets::SpriteSheet& cereal_sprites
  ) noexcept;
  [[nodiscard]] static std::uint16_t DoorSpriteId(
    const DoorObject& door
  ) noexcept;
  [[nodiscard]] static std::uint16_t PlatformSpriteId(
    const MovingPlatform& plat
  ) noexcept;
  [[nodiscard]] static std::uint16_t CloudSpriteId(
    const VanishingCloud& cloud
  ) noexcept;
  [[nodiscard]] static std::uint16_t BouncingFlakeSpriteId(
    const BouncingFlake& flake
  ) noexcept;
  [[nodiscard]] static std::uint16_t BubbleSpriteId(
    const WaterBubble& bubble
  ) noexcept;
  [[nodiscard]] static std::uint16_t SpringFlowerSpriteId() noexcept;
  [[nodiscard]] static std::uint16_t CerealBoxSpriteId() noexcept;

 private:
  void AddFlake(
    PlayerState& player,
    RunState& run_state,
    ObjectStepFeedback& feedback
  ) noexcept;

  int collected_flakes_ = 0;
  int flakes_since_heal_ = 0;
  std::uint8_t keys_mask_ = 0;
  std::uint8_t vitamins_mask_ = 0;

  int flake_anim_tick_ = 0;
  int flake_anim_frame_ = 0;
  int platform_angle_ = 0;
  std::optional<std::size_t> riding_platform_;

  std::vector<FlakeTile> flake_tiles_;
  std::vector<AnimatedBlock> animated_blocks_;
  std::vector<PickupItem> pickups_;
  std::vector<CerealBox> cereal_boxes_;
  std::vector<BouncingFlake> bouncing_flakes_;
  std::vector<SpringFlower> spring_flowers_;
  std::vector<VanishingCloud> vanishing_clouds_;
  std::vector<MovingPlatform> moving_platforms_;
  std::vector<DoorObject> doors_;
  std::vector<WaterBubble> bubbles_;
};

}  // namespace kellogg::game

#endif
