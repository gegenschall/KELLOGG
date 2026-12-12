#ifndef KELLOGG_WORLD_ANIM_SEQUENCE_H_
#define KELLOGG_WORLD_ANIM_SEQUENCE_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include "assets/srb.h"

namespace kellogg::world {

// Left-facing sprite ID offset used by START.EXE for mirrored .SRB frames
// (Data6 animation table + .SRB mirror_flag == 1 generates base_id + 50).
inline constexpr std::uint16_t kSpriteMirrorOffset = assets::kMirrorIdOffset;

// Mirror a right-facing base sprite ID when facing left (< 0) and mirrorable.
[[nodiscard]] constexpr std::uint16_t ApplyFacingMirror(
  std::uint16_t sprite_id,
  int facing,
  bool mirrorable = true
) noexcept {
  if (mirrorable && facing < 0) {
    return static_cast<std::uint16_t>(sprite_id + kSpriteMirrorOffset);
  }

  return sprite_id;
}

// Playback termination mode matching START.EXE Data6 sequence terminators
// (0xFFFF = loop back to frame 0, 0xFFFE = hold on last frame).
enum class AnimMode : std::uint8_t {
  kLoop,
  kHold,
};

// Stateless animation sequence descriptor over a non-owning frame list.
struct AnimClip {
  std::uint32_t period_ticks = 1U;
  std::span<const std::uint16_t> frames;
  AnimMode mode = AnimMode::kLoop;

  [[nodiscard]] constexpr std::uint16_t SpriteIdAtTick(
    std::uint32_t tick,
    int facing = 1,
    bool mirrorable = true
  ) const noexcept {
    if (frames.empty()) {
      return 0U;
    }

    if (period_ticks == 0U) {
      return ApplyFacingMirror(frames.front(), facing, mirrorable);
    }

    const std::size_t step = static_cast<std::size_t>(tick / period_ticks);
    const std::size_t index = mode == AnimMode::kHold
                                ? std::min(step, frames.size() - 1U)
                                : step % frames.size();
    return ApplyFacingMirror(frames[index], facing, mirrorable);
  }
};

// Lightweight stateful playback cursor for a single AnimClip.
class AnimPlayer {
 public:
  constexpr void Play(const AnimClip& clip) noexcept {
    if (clip_ == &clip) {
      return;
    }

    clip_ = &clip;
    tick_ = 0U;
  }

  constexpr void Reset(const AnimClip& clip) noexcept {
    clip_ = &clip;
    tick_ = 0U;
  }

  constexpr void Step() noexcept {
    if (
      clip_ == nullptr || clip_->frames.empty() || clip_->period_ticks == 0U
    ) {
      return;
    }

    const std::uint64_t total_ticks =
      static_cast<std::uint64_t>(clip_->period_ticks) * clip_->frames.size();
    if (clip_->mode == AnimMode::kLoop) {
      const std::uint64_t next = static_cast<std::uint64_t>(tick_) + 1U;
      if (next >= total_ticks) {
        tick_ = 0U;
      } else if (tick_ < std::numeric_limits<std::uint32_t>::max()) {
        ++tick_;
      }

      return;
    }

    if (
      static_cast<std::uint64_t>(tick_) < total_ticks &&
      tick_ < std::numeric_limits<std::uint32_t>::max()
    ) {
      ++tick_;
    }
  }

  [[nodiscard]] constexpr bool IsFinished() const noexcept {
    if (
      clip_ == nullptr || clip_->frames.empty() || clip_->period_ticks == 0U
    ) {
      return true;
    }

    if (clip_->mode == AnimMode::kLoop) {
      return false;
    }

    const std::uint64_t total_ticks =
      static_cast<std::uint64_t>(clip_->period_ticks) * clip_->frames.size();
    return static_cast<std::uint64_t>(tick_) >= total_ticks;
  }

  [[nodiscard]] constexpr std::uint16_t CurrentSpriteId(
    int facing = 1,
    bool mirrorable = true
  ) const noexcept {
    if (clip_ == nullptr) {
      return 0U;
    }

    return clip_->SpriteIdAtTick(tick_, facing, mirrorable);
  }

 private:
  const AnimClip* clip_ = nullptr;
  std::uint32_t tick_ = 0U;
};

}  // namespace kellogg::world

#endif
