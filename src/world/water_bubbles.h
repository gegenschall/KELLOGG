#ifndef KELLOGG_WORLD_WATER_BUBBLES_H_
#define KELLOGG_WORLD_WATER_BUBBLES_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "world/anim_sequence.h"
#include "world/kinematic_body.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::world {

inline constexpr std::size_t kMaxActiveBubbles = 2;

// Decoded Smacks bubble loop (Data6:0x6544, SMACKS.SRB /
// SpriteBankId::kCharacter, 4 frames, period 8 ticks). Shared by free bubbles
// and trapped-ant overlays.
inline constexpr std::array<std::uint16_t, 4> kWaterBubbleFrames = {
  0x001DU,
  0x001EU,
  0x001FU,
  0x001EU,
};
inline constexpr AnimClip kWaterBubbleClip{
  .period_ticks = 8U,
  .frames = kWaterBubbleFrames,
  .mode = AnimMode::kLoop,
};

struct WaterBubble {
  KinematicBody body{};
  int age = 0;
};

// Manages Smacks' active underwater bubbles, enforcing the 2-bubble cap
// (including any bubbles currently carrying trapped Snorkeling Ants).
class WaterBubblePool {
 public:
  void Spawn(
    const PlayerState& player,
    WorldFeedback& feedback,
    std::size_t reserved_trapped_count = 0
  );

  // Consumes the first active bubble whose hitbox overlaps target_box.
  [[nodiscard]] bool ConsumeOverlapping(const Box& target_box) noexcept;

  void Step(std::optional<int> water_world_y) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  void Clear() noexcept {
    bubbles_.clear();
  }

  [[nodiscard]] std::size_t Count() const noexcept {
    return bubbles_.size();
  }

  [[nodiscard]] const std::vector<WaterBubble>& Items() const noexcept {
    return bubbles_;
  }

 private:
  std::vector<WaterBubble> bubbles_;
};

}  // namespace kellogg::world

#endif
