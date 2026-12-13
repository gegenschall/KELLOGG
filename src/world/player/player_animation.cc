#include <array>
#include <cstdint>
#include <variant>
#include <vector>

#include "world/anim_sequence.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr int kIdleTriggerFrames = 210;

// Universal static player sprite IDs (left-facing adds +50 / +0x32).
constexpr std::uint16_t kSpriteJumpRise = 0x0008U;
constexpr std::uint16_t kSpriteFall = 0x0009U;
constexpr std::uint16_t kSpriteStand = 0x000AU;
constexpr std::uint16_t kSpriteDuck = 0x000CU;
constexpr std::uint16_t kSpriteDeath1 = 0x0011U;
constexpr std::uint16_t kSpriteDeath2 = 0x0012U;
constexpr std::uint16_t kSpriteDeath3 = 0x0013U;
constexpr std::uint16_t kSpriteDeathSparkleA = 0x0014U;
constexpr std::uint16_t kSpriteDeathSparkleB = 0x0015U;
constexpr std::uint16_t kSpriteToucanGlide = 0x001DU;
constexpr std::uint16_t kSpriteToucanFlap = 0x0022U;
constexpr std::uint16_t kSpriteExitDoor = 0x002DU;
constexpr int kDeathFrame2Threshold = 20;
constexpr int kDeathFrame3Threshold = 80;
constexpr int kDeathSparkleToggleBit = 0x08;

constexpr std::uint32_t kWalkAnimPeriod = 4U;
constexpr std::uint32_t kSprintAnimPeriod = 4U;
constexpr std::uint32_t kSwimAnimPeriod = 10U;
constexpr std::uint32_t kHangAnimPeriod = 8U;
constexpr std::uint32_t kIdleAnimPeriod = 25U;

constexpr std::array<std::uint16_t, 8> kWalkFrames = {
  0x0000U,
  0x0001U,
  0x0002U,
  0x0003U,
  0x0004U,
  0x0005U,
  0x0006U,
  0x0007U,
};
constexpr AnimClip kWalkClip{
  .period_ticks = kWalkAnimPeriod,
  .frames = kWalkFrames,
  .mode = AnimMode::kLoop,
};

// Decoded Tony sprint sequence Data6:0x6430 (4 frames, period 4 ticks).
constexpr std::array<std::uint16_t, 4> kSprintFrames = {
  0x000DU,
  0x000EU,
  0x000FU,
  0x0010U,
};
constexpr AnimClip kSprintClip{
  .period_ticks = kSprintAnimPeriod,
  .frames = kSprintFrames,
  .mode = AnimMode::kLoop,
};

// Decoded Smacks swim sequence Data6:0x643c (4 frames, period 10 ticks).
constexpr std::array<std::uint16_t, 4> kSwimFrames = {
  0x0019U,
  0x001AU,
  0x001BU,
  0x001CU,
};
constexpr AnimClip kSwimClip{
  .period_ticks = kSwimAnimPeriod,
  .frames = kSwimFrames,
  .mode = AnimMode::kLoop,
};

constexpr std::array<std::uint16_t, 4> kCocoHangFrames = {
  0x0023U,
  0x0024U,
  0x0025U,
  0x0026U,
};
constexpr AnimClip kCocoHangClip{
  .period_ticks = kHangAnimPeriod,
  .frames = kCocoHangFrames,
  .mode = AnimMode::kLoop,
};

constexpr std::array<std::uint16_t, 4> kCocoClimbFrames = {
  0x0027U,
  0x0028U,
  0x0029U,
  0x002AU,
};
constexpr AnimClip kCocoClimbClip{
  .period_ticks = kHangAnimPeriod,
  .frames = kCocoClimbFrames,
  .mode = AnimMode::kLoop,
};

// Decoded idle sequence Data6:0x645e (18 frames, period 25 ticks).
constexpr std::array<std::uint16_t, 18> kIdleAnimFrames = {
  0x017U,
  0x018U,
  0x017U,
  0x016U,
  0x017U,
  0x016U,
  0x017U,
  0x016U,
  0x017U,
  0x018U,
  0x017U,
  0x016U,
  0x017U,
  0x00AU,
  0x00AU,
  0x00AU,
  0x00AU,
  0x00AU,
};
constexpr AnimClip kIdleClip{
  .period_ticks = kIdleAnimPeriod,
  .frames = kIdleAnimFrames,
  .mode = AnimMode::kLoop,
};

}  // namespace

std::uint16_t PlayerState::SpriteId() const noexcept {
  return std::visit(
    Overloaded{
      [](const ExitingDoorMode&) noexcept { return kSpriteExitDoor; },
      [](const DyingMode& dying) noexcept {
        // START.EXE 1010:6053..6083 uses unmirrored frames 0x11 -> 0x12 ->
        // 0x13.
        const int elapsed = kPlayerDeathDurationFrames - dying.timer;
        if (elapsed >= kDeathFrame3Threshold) {
          return kSpriteDeath3;
        }

        if (elapsed >= kDeathFrame2Threshold) {
          return kSpriteDeath2;
        }

        return kSpriteDeath1;
      },
      [this](const ClimbingMode&) noexcept {
        return kCocoClimbClip.SpriteIdAtTick(anim_tick, facing);
      },
      [this](const HangingMode&) noexcept {
        const std::uint32_t tick = body.vx_fp != 0 ? anim_tick : 0U;
        return kCocoHangClip.SpriteIdAtTick(tick, facing);
      },
      [this](const SwimmingMode&) noexcept {
        return kSwimClip.SpriteIdAtTick(anim_tick, facing);
      },
      [this](const GlidingMode&) noexcept {
        const std::uint16_t base =
          body.vy_fp < 0 ? kSpriteToucanFlap : kSpriteToucanGlide;
        return ApplyFacingMirror(base, facing);
      },
      [this](const AirborneMode&) noexcept {
        const std::uint16_t base =
          body.vy_fp < 0 ? kSpriteJumpRise : kSpriteFall;
        return ApplyFacingMirror(base, facing);
      },
      [this](const GroundedMode& g) noexcept -> std::uint16_t {
        if (g.ducking) {
          return ApplyFacingMirror(kSpriteDuck, facing);
        }

        if (g.sprinting && TraitsForCharacter(character).can_sprint) {
          return kSprintClip.SpriteIdAtTick(anim_tick, facing);
        }

        if (body.vx_fp != 0) {
          return kWalkClip.SpriteIdAtTick(anim_tick, facing);
        }

        if (g.idle_frames >= kIdleTriggerFrames) {
          const auto idle_tick =
            static_cast<std::uint32_t>(g.idle_frames - kIdleTriggerFrames);
          return kIdleClip.SpriteIdAtTick(idle_tick, facing);
        }

        return ApplyFacingMirror(kSpriteStand, facing);
      },
    },
    mode
  );
}

void PlayerState::EmitSprite(std::vector<SpriteDrawCmd>& queue) const {
  if (
    const auto* dying = std::get_if<DyingMode>(&mode);
    dying != nullptr && dying->sparkle_active
  ) {
    const int elapsed = kPlayerDeathDurationFrames - dying->timer;
    const std::uint16_t sparkle_id = (elapsed & kDeathSparkleToggleBit) != 0
                                       ? kSpriteDeathSparkleA
                                       : kSpriteDeathSparkleB;
    queue.push_back(
      {
        .layer = RenderLayer::kPlayer,
        .bank = SpriteBankId::kCharacter,
        .sprite_id = sparkle_id,
        .world_x = dying->sparkle_body.PixelX(),
        .world_y = dying->sparkle_body.PixelY(),
      }
    );
  }

  if (!IsVisible()) {
    return;
  }

  queue.push_back(
    {
      .layer = RenderLayer::kPlayer,
      .bank = SpriteBankId::kCharacter,
      .sprite_id = SpriteId(),
      .world_x = body.PixelX(),
      .world_y = body.PixelY(),
    }
  );
}

}  // namespace kellogg::world
