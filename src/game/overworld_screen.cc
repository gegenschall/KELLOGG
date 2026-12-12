#include "game/overworld_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "assets/asset_types.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/surface_views.h"

namespace kellogg::game {
namespace {

constexpr std::uint8_t kKarteTransparentKey = 255;
constexpr int kOverworldStepFrames = 25;
constexpr std::uint32_t kCharBlinkMask =
  0x10U;  // 16 frames ON, 16 frames OFF (FUN_1000_1494)

}  // namespace

OverworldScreen::OverworldScreen(
  const assets::OverworldAssets& assets,
  AudioController& audio,
  RunState& run_state
) noexcept
    : assets_(assets),
      audio_(audio),
      run_state_(run_state),
      palette_(presentation::ToRgbaPalette(assets.background.palette)) {}

engine::RgbaPalette OverworldScreen::Enter(bool animate_walk) {
  tick_ = 0;
  audio_.PlayTrack(audio::MusicTrack::kOverworld, true);

  const auto& node = OverworldNode(run_state_.level);
  if (node.forced_character.has_value()) {
    run_state_.character = *node.forced_character;
  }

  walking_ = animate_walk && !node.trail_stones.empty();
  walk_step_ = 0;
  walk_timer_ = 0;

  return palette_;
}

void OverworldScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  blitter.BlitOpaque(presentation::AsSurface(assets_.background), 0, 0);

  const int level = run_state_.level;
  if (level >= kWorld2UnlockLevel) {
    blitter.BlitOpaque(
      presentation::AsSurface(assets_.world2_overlay),
      kWorld2OverlayX,
      kWorld2OverlayY
    );
  }

  if (level >= kWorld3UnlockLevel) {
    blitter.BlitOpaque(
      presentation::AsSurface(assets_.world3_overlay),
      kWorld3OverlayX,
      kWorld3OverlayY
    );
  }

  const auto all_nodes = AllOverworldNodes();
  for (int lvl = 1; lvl < level; ++lvl) {
    const auto& node = all_nodes[static_cast<std::size_t>(lvl - 1)];
    for (const MapPoint& stone : node.trail_stones) {
      blitter.BlitTransparent(
        presentation::AsSurface(assets_.stone_done),
        stone.x,
        stone.y,
        kKarteTransparentKey
      );
    }

    blitter.BlitTransparent(
      presentation::AsSurface(assets_.node_done),
      node.node_pos.x,
      node.node_pos.y,
      kKarteTransparentKey
    );
  }

  const auto& current = OverworldNode(level);
  const std::size_t visible_stones =
    walking_ ? std::min(
                 static_cast<std::size_t>(walk_step_ + 1),
                 current.trail_stones.size()
               )
             : current.trail_stones.size();

  for (std::size_t i = 0; i < visible_stones; ++i) {
    const MapPoint& stone = current.trail_stones[i];
    blitter.BlitTransparent(
      presentation::AsSurface(assets_.stone_active),
      stone.x,
      stone.y,
      kKarteTransparentKey
    );
  }

  if (!walking_) {
    blitter.BlitTransparent(
      presentation::AsSurface(assets_.node_active),
      current.node_pos.x,
      current.node_pos.y,
      kKarteTransparentKey
    );

    if ((tick_ & kCharBlinkMask) == 0) {
      const auto char_idx = static_cast<std::size_t>(run_state_.character);
      const MapPoint icon_pos = current.CharIconPos();
      blitter.BlitTransparent(
        presentation::AsSurface(assets_.character_icons[char_idx]),
        icon_pos.x,
        icon_pos.y,
        kKarteTransparentKey
      );
    }
  }
}

OverworldAction OverworldScreen::Tick(const engine::InputState& input) {
  if (input.back_pressed) {
    return OverworldAction::kReturnToMenu;
  }

  if (input.confirm_pressed) {
    return OverworldAction::kStartLevel;
  }

  if (run_state_.cheats) {
    if (input.right_pressed && run_state_.level < assets::kCampaignLevelCount) {
      ++run_state_.level;
      run_state_.character = CharacterForLevel(run_state_.level);
      Enter(true);
      return OverworldAction::kNone;
    }

    if (input.left_pressed && run_state_.level > 1) {
      --run_state_.level;
      run_state_.character = CharacterForLevel(run_state_.level);
      Enter(false);
      return OverworldAction::kNone;
    }
  }

  ++tick_;
  if (walking_) {
    ++walk_timer_;
    if (walk_timer_ >= kOverworldStepFrames) {
      walk_timer_ = 0;
      ++walk_step_;
      const auto& current = OverworldNode(run_state_.level);
      if (static_cast<std::size_t>(walk_step_) >= current.trail_stones.size()) {
        walking_ = false;
        tick_ = 0;
      }
    }
  }

  return OverworldAction::kNone;
}

}  // namespace kellogg::game
