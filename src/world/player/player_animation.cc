#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/world_utils.h"

namespace kellogg::world {
namespace {

constexpr int kIdleTriggerFrames = 210;

// Universal player sprite IDs (left-facing adds +50 / +0x32).
constexpr std::uint16_t kMirrorOffset = 50U;
constexpr std::uint32_t kSpriteWalkCount = 8U;
constexpr std::uint16_t kSpriteJumpRise = 0x0008U;
constexpr std::uint16_t kSpriteFall = 0x0009U;
constexpr std::uint16_t kSpriteStand = 0x000AU;
constexpr std::uint16_t kSpriteDuck = 0x000CU;
constexpr std::uint16_t kSpriteSprintFirst = 0x000DU;
constexpr std::uint32_t kSpriteSprintCount = 4U;
constexpr std::uint16_t kSpriteHurt = 0x0011U;
constexpr std::uint16_t kSpriteSwimFirst = 0x0019U;
constexpr std::uint32_t kSpriteSwimCount = 4U;
constexpr std::uint16_t kSpriteToucanGlide = 0x001DU;
constexpr std::uint16_t kSpriteToucanFlap = 0x0022U;
constexpr std::uint16_t kSpriteCocoHangFirst = 0x0023U;
constexpr std::uint32_t kSpriteCocoHangCount = 4U;
constexpr std::uint16_t kSpriteCocoClimbFirst = 0x0027U;
constexpr std::uint32_t kSpriteCocoClimbCount = 4U;
constexpr std::uint16_t kSpriteExitDoor = 0x002DU;

constexpr std::uint32_t kWalkAnimDivisor = 4U;
constexpr std::uint32_t kSprintAnimDivisor = 4U;
constexpr std::uint32_t kSwimAnimDivisor = 10U;
constexpr std::uint32_t kHangAnimDivisor = 8U;
constexpr int kIdleAnimDivisor = 25;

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

}  // namespace

std::uint16_t PlayerState::SpriteId() const noexcept {
  bool apply_mirror = true;
  const std::uint16_t base = std::visit(
    Overloaded{
      [&apply_mirror](const ExitingDoorMode&) noexcept {
        apply_mirror = false;
        return kSpriteExitDoor;
      },
      [](const DyingMode&) noexcept { return kSpriteHurt; },
      [this](const ClimbingMode&) noexcept {
        return CyclingSpriteId(
          kSpriteCocoClimbFirst,
          kSpriteCocoClimbCount,
          anim_tick,
          kHangAnimDivisor
        );
      },
      [this](const HangingMode&) noexcept {
        return body.vx_fp != 0 ? CyclingSpriteId(
                                   kSpriteCocoHangFirst,
                                   kSpriteCocoHangCount,
                                   anim_tick,
                                   kHangAnimDivisor
                                 )
                               : kSpriteCocoHangFirst;
      },
      [this](const SwimmingMode&) noexcept {
        return CyclingSpriteId(
          kSpriteSwimFirst,
          kSpriteSwimCount,
          anim_tick,
          kSwimAnimDivisor
        );
      },
      [this](const GlidingMode&) noexcept {
        return body.vy_fp < 0 ? kSpriteToucanFlap : kSpriteToucanGlide;
      },
      [this](const AirborneMode&) noexcept {
        return body.vy_fp < 0 ? kSpriteJumpRise : kSpriteFall;
      },
      [this](const GroundedMode& g) noexcept -> std::uint16_t {
        if (g.ducking) {
          return kSpriteDuck;
        }

        if (g.sprinting && TraitsForCharacter(character).can_sprint) {
          return CyclingSpriteId(
            kSpriteSprintFirst,
            kSpriteSprintCount,
            anim_tick,
            kSprintAnimDivisor
          );
        }

        if (body.vx_fp != 0) {
          return CyclingSpriteId(
            0U,
            kSpriteWalkCount,
            anim_tick,
            kWalkAnimDivisor
          );
        }

        if (g.idle_frames >= kIdleTriggerFrames) {
          const std::size_t idx =
            static_cast<std::size_t>(
              (g.idle_frames - kIdleTriggerFrames) / kIdleAnimDivisor
            ) %
            kIdleAnimFrames.size();
          return kIdleAnimFrames[idx];
        }

        return kSpriteStand;
      },
    },
    mode
  );

  if (apply_mirror && facing < 0) {
    return static_cast<std::uint16_t>(base + kMirrorOffset);
  }

  return base;
}

void PlayerState::EmitSprite(RenderQueue& queue) const {
  if (!IsVisible()) {
    return;
  }

  queue.Push(
    RenderLayer::kPlayer,
    SpriteBankId::kCharacter,
    SpriteId(),
    PixelX(),
    PixelY()
  );
}

}  // namespace kellogg::world
