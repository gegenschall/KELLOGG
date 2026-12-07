#include "world/anim_sequence.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "assets/asset_types.h"
#include "assets/level.h"
#include "world/camera.h"
#include "world/entity_ids.h"
#include "world/interactables.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/water_bubbles.h"
#include "world/world_context.h"
#include "world/world_step_context.h"

namespace kellogg::world {
namespace {

constexpr std::array<std::uint16_t, 3> kNonContiguousFrames = {
  0x0071U,
  0x0072U,
  0x00C9U,
};
constexpr AnimClip kLoopClip{
  .period_ticks = 4U,
  .frames = kNonContiguousFrames,
  .mode = AnimMode::kLoop,
};
constexpr AnimClip kHoldClip{
  .period_ticks = 5U,
  .frames = kNonContiguousFrames,
  .mode = AnimMode::kHold,
};

// Compile-time verification that AnimClip and AnimPlayer are pure constexpr.
constexpr std::uint16_t kConstexprLoopSample = kLoopClip.SpriteIdAtTick(12U);
static_assert(kConstexprLoopSample == 0x0071U);
constexpr std::uint16_t kConstexprHoldSample =
  kHoldClip.SpriteIdAtTick(999U, -1, true);
static_assert(kConstexprHoldSample == 0x00C9U + kSpriteMirrorOffset);

constexpr std::uint16_t SampleConstexprPlayer() noexcept {
  AnimPlayer player;
  player.Play(kHoldClip);
  for (int i = 0; i < 6; ++i) {
    player.Step();
  }

  return player.CurrentSpriteId(-1, true);
}

static_assert(SampleConstexprPlayer() == 0x0072U + kSpriteMirrorOffset);

assets::TileMap MakeBlankMap(std::uint16_t width, std::uint16_t height) {
  assets::TileMap map;
  map.width = width;
  map.height = height;
  map.tiles.assign(
    static_cast<std::size_t>(width) * static_cast<std::size_t>(height),
    0U
  );
  return map;
}

TEST_CASE(
  "AnimClip evaluates kLoop, kHold, non-contiguous IDs, and mirroring"
) {
  // kLoop wraps cleanly over non-contiguous frame IDs.
  REQUIRE(kLoopClip.SpriteIdAtTick(0U) == 0x0071U);
  REQUIRE(kLoopClip.SpriteIdAtTick(3U) == 0x0071U);
  REQUIRE(kLoopClip.SpriteIdAtTick(4U) == 0x0072U);
  REQUIRE(kLoopClip.SpriteIdAtTick(8U) == 0x00C9U);
  REQUIRE(kLoopClip.SpriteIdAtTick(11U) == 0x00C9U);
  REQUIRE(kLoopClip.SpriteIdAtTick(12U) == 0x0071U);
  REQUIRE(kLoopClip.SpriteIdAtTick(20U) == 0x00C9U);

  // kHold advances through every frame and clamps on the last frame.
  REQUIRE(kHoldClip.SpriteIdAtTick(0U) == 0x0071U);
  REQUIRE(kHoldClip.SpriteIdAtTick(4U) == 0x0071U);
  REQUIRE(kHoldClip.SpriteIdAtTick(5U) == 0x0072U);
  REQUIRE(kHoldClip.SpriteIdAtTick(10U) == 0x00C9U);
  REQUIRE(kHoldClip.SpriteIdAtTick(15U) == 0x00C9U);
  REQUIRE(
    kHoldClip.SpriteIdAtTick(std::numeric_limits<std::uint32_t>::max()) ==
    0x00C9U
  );

  // +50 mirror applies only when mirrorable && facing < 0.
  REQUIRE(kLoopClip.SpriteIdAtTick(4U, 1, true) == 0x0072U);
  REQUIRE(kLoopClip.SpriteIdAtTick(4U, 0, true) == 0x0072U);
  REQUIRE(kLoopClip.SpriteIdAtTick(4U, -1, true) == 0x0072U + 50U);
  REQUIRE(kLoopClip.SpriteIdAtTick(4U, -1, false) == 0x0072U);

  REQUIRE(ApplyFacingMirror(0x000AU, 1) == 0x000AU);
  REQUIRE(ApplyFacingMirror(0x000AU, 0) == 0x000AU);
  REQUIRE(ApplyFacingMirror(0x000AU, -1) == 0x000AU + 50U);
  REQUIRE(ApplyFacingMirror(0x000AU, -1, false) == 0x000AU);
}

TEST_CASE("AnimClip safely guards empty frame lists and zero period") {
  constexpr AnimClip kEmptyLoop{
    .period_ticks = 4U,
    .frames = std::span<const std::uint16_t>{},
    .mode = AnimMode::kLoop,
  };
  constexpr AnimClip kEmptyHold{
    .period_ticks = 4U,
    .frames = std::span<const std::uint16_t>{},
    .mode = AnimMode::kHold,
  };
  constexpr AnimClip kZeroPeriod{
    .period_ticks = 0U,
    .frames = kNonContiguousFrames,
    .mode = AnimMode::kLoop,
  };

  REQUIRE(kEmptyLoop.SpriteIdAtTick(0U, 1, true) == 0U);
  REQUIRE(kEmptyLoop.SpriteIdAtTick(100U, -1, true) == 0U);
  REQUIRE(kEmptyHold.SpriteIdAtTick(100U, -1, true) == 0U);

  REQUIRE(kZeroPeriod.SpriteIdAtTick(0U, 1, true) == 0x0071U);
  REQUIRE(kZeroPeriod.SpriteIdAtTick(500U, -1, true) == 0x0071U + 50U);
  REQUIRE(kZeroPeriod.SpriteIdAtTick(500U, -1, false) == 0x0071U);
}

TEST_CASE("AnimPlayer handles Play vs Reset, kLoop, kHold, and edge cases") {
  // Default-constructed player has no clip and reports finished.
  AnimPlayer player;
  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0U);
  REQUIRE(player.CurrentSpriteId(-1, true) == 0U);
  player.Step();
  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0U);

  // Play starts a clip; calling Play again with the same clip does NOT reset.
  player.Play(kLoopClip);
  REQUIRE_FALSE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x0071U);

  for (int i = 0; i < 4; ++i) {
    player.Step();
  }

  REQUIRE(player.CurrentSpriteId() == 0x0072U);
  REQUIRE(player.CurrentSpriteId(-1, true) == 0x0072U + 50U);
  REQUIRE(player.CurrentSpriteId(-1, false) == 0x0072U);

  player.Play(kLoopClip);
  REQUIRE(player.CurrentSpriteId() == 0x0072U);

  // Reset restarts from tick 0 even when given the same clip.
  player.Reset(kLoopClip);
  REQUIRE(player.CurrentSpriteId() == 0x0071U);

  // Looping clip wraps back to frame 0 and never finishes.
  for (int i = 0; i < 12; ++i) {
    player.Step();
  }

  REQUIRE_FALSE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x0071U);

  // Switching to a different clip via Play resets to tick 0.
  for (int i = 0; i < 5; ++i) {
    player.Step();
  }

  REQUIRE(player.CurrentSpriteId() == 0x0072U);
  player.Play(kHoldClip);
  REQUIRE_FALSE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x0071U);

  // kHold finishes after period_ticks * frames.size() steps (5 * 3 = 15) and
  // holds on the last frame thereafter.
  for (int tick = 0; tick < 15; ++tick) {
    REQUIRE_FALSE(player.IsFinished());
    if (tick < 5) {
      REQUIRE(player.CurrentSpriteId() == 0x0071U);
    } else if (tick < 10) {
      REQUIRE(player.CurrentSpriteId() == 0x0072U);
    } else {
      REQUIRE(player.CurrentSpriteId() == 0x00C9U);
    }

    player.Step();
  }

  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x00C9U);
  player.Step();
  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x00C9U);

  // Single-frame kHold clip runs for its full period before finishing.
  static constexpr std::array<std::uint16_t, 1> kSingleFrame = {0x0068U};
  static constexpr AnimClip kSingleHoldClip{
    .period_ticks = 8U,
    .frames = kSingleFrame,
    .mode = AnimMode::kHold,
  };
  player.Play(kSingleHoldClip);
  for (int i = 0; i < 8; ++i) {
    REQUIRE_FALSE(player.IsFinished());
    REQUIRE(player.CurrentSpriteId() == 0x0068U);
    player.Step();
  }

  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0x0068U);

  // Empty and zero-period clips report finished and never divide by zero.
  static constexpr AnimClip kEmptyClip{
    .period_ticks = 4U,
    .frames = std::span<const std::uint16_t>{},
    .mode = AnimMode::kLoop,
  };
  player.Play(kEmptyClip);
  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId() == 0U);
  player.Step();
  REQUIRE(player.CurrentSpriteId() == 0U);

  static constexpr AnimClip kZeroPeriodClip{
    .period_ticks = 0U,
    .frames = kNonContiguousFrames,
    .mode = AnimMode::kLoop,
  };
  player.Play(kZeroPeriodClip);
  REQUIRE(player.IsFinished());
  REQUIRE(player.CurrentSpriteId(-1, true) == 0x0071U + 50U);
  player.Step();
  REQUIRE(player.CurrentSpriteId() == 0x0071U);
}

TEST_CASE("Player, VanishingCloud, and Projectiles use AnimClip consistently") {
  // Player animations: walk, sprint, swim, hang, climb, 18-frame idle, mirror.
  PlayerState player;
  ResetPlayerAt(player, assets::CharacterId::kTony, 64, 160, kPlayerMaxHealth);
  player.mode = GroundedMode{};
  player.body.vx_fp = kFpOne;
  player.anim_tick = 12U;  // 12 / 4 = frame 3
  REQUIRE(player.SpriteId() == 0x0003U);
  player.facing = -1;
  REQUIRE(player.SpriteId() == 0x0003U + 50U);

  // Tony sprint cycles 0x000D..0x0010 every 4 ticks.
  player.facing = 1;
  GroundedMode sprinting_mode;
  sprinting_mode.sprinting = true;
  player.mode = sprinting_mode;
  player.anim_tick = 8U;
  REQUIRE(player.SpriteId() == 0x000FU);

  // 18-frame idle sequence starts at idle_frames == 210, period 25, wraps.
  player.body.vx_fp = 0;
  GroundedMode idle_mode;
  idle_mode.idle_frames = 210;
  player.mode = idle_mode;
  REQUIRE(player.SpriteId() == 0x0017U);
  idle_mode.idle_frames = 210 + 25;
  player.mode = idle_mode;
  REQUIRE(player.SpriteId() == 0x0018U);
  idle_mode.idle_frames = 210 + 13 * 25;
  player.mode = idle_mode;
  REQUIRE(player.SpriteId() == 0x000AU);
  idle_mode.idle_frames = 210 + 18 * 25;
  player.mode = idle_mode;
  player.facing = -1;
  REQUIRE(player.SpriteId() == 0x0017U + 50U);

  // ExitingDoorMode is never mirrored.
  player.mode = ExitingDoorMode{};
  player.facing = -1;
  REQUIRE(player.SpriteId() == 0x002DU);

  // Coco hang idle vs moving and climb.
  player.character = assets::CharacterId::kCoco;
  player.facing = 1;
  player.mode = HangingMode{};
  player.body.vx_fp = 0;
  player.anim_tick = 16U;
  REQUIRE(player.SpriteId() == 0x0023U);
  player.body.vx_fp = kFpOne;
  REQUIRE(player.SpriteId() == 0x0025U);
  player.mode = ClimbingMode{};
  REQUIRE(player.SpriteId() == 0x0029U);

  // Smacks swim.
  player.character = assets::CharacterId::kSmacks;
  player.mode = SwimmingMode{};
  player.anim_tick = 20U;
  REQUIRE(player.SpriteId() == 0x001BU);

  // Vanishing cloud: 0x019D idle -> 0x019D..0x01A0 dissolve -> vanished at 30.
  const TileCollision w1(assets::WorldId::kWorld1);
  const assets::TileMap map = MakeBlankMap(40, 20);
  const CameraState camera{};

  assets::AreaData area;
  area.entities.push_back(
    {.type_id = kEntityVanishingCloud, .x = 100, .y = 120}
  );
  LevelInteractables interactables;
  interactables.PopulateFromArea(area);
  LevelInventory inventory{};
  WaterBubblePool bubbles;
  WorldFeedback fb{};
  WorldStepContext ctx{
    .env =
      {
        .map = map,
        .collision = w1,
        .camera = camera,
        .water_world_y = std::nullopt,
      },
    .player = player,
    .inventory = inventory,
    .feedback = fb,
  };

  RenderQueue queue;
  interactables.EmitSprites(queue);
  REQUIRE(queue.Commands().size() == 1U);
  REQUIRE(queue.Commands()[0].sprite_id == 0x019DU);

  // Trigger cloud bounce from above.
  ResetPlayerAt(player, assets::CharacterId::kTony, 112, 128, kPlayerMaxHealth);
  player.body.vy_fp = kFpOne;
  interactables.Step(ctx);
  REQUIRE(interactables.VanishingClouds()[0].triggered);

  // Step through dissolve ticks and verify monotonic kHold progression.
  std::uint16_t prev_sprite = 0x019DU;
  for (int tick = 0; tick < 30; ++tick) {
    queue.Clear();
    interactables.EmitSprites(queue);
    REQUIRE(queue.Commands().size() == 1U);
    const std::uint16_t sid = queue.Commands()[0].sprite_id;
    REQUIRE(sid >= prev_sprite);
    REQUIRE(sid <= 0x01A0U);
    prev_sprite = sid;

    // Keep player away so it does not re-bounce.
    player.body.y_fp = FixedFromPx(0);
    interactables.Step(ctx);
  }

  REQUIRE(prev_sprite == 0x01A0U);
  REQUIRE(interactables.VanishingClouds()[0].vanished);
  queue.Clear();
  interactables.EmitSprites(queue);
  REQUIRE(queue.Commands().empty());

  // WaterBubblePool: Smacks' bubble cycles 0x001D, 0x001E, 0x001F, 0x001E
  // (period 8, Data6:0x6544 in SMACKS.SRB / kCharacter bank).
  // LevelInteractables: bouncing flakes cycle 0x0190..0x0197 (period 8).
  ResetPlayerAt(
    player,
    assets::CharacterId::kSmacks,
    64,
    160,
    kPlayerMaxHealth
  );
  bubbles.Spawn(player, fb);
  interactables.SpawnBoxFlakes(200, 120);

  for (int i = 0; i < 8; ++i) {
    bubbles.Step(ctx.env.water_world_y);
    interactables.Step(ctx);
  }

  queue.Clear();
  bubbles.EmitSprites(queue);
  interactables.EmitSprites(queue);
  REQUIRE(queue.Commands().size() == 6U);
  REQUIRE(queue.Commands()[0].bank == SpriteBankId::kCharacter);
  REQUIRE(queue.Commands()[0].sprite_id == 0x001EU);
  REQUIRE(queue.Commands()[1].bank == SpriteBankId::kCereal);
  REQUIRE(queue.Commands()[1].sprite_id == 0x0191U);
}

}  // namespace
}  // namespace kellogg::world
