#include "game/overworld_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "assets/asset_catalog.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/input_state.h"
#include "game/overworld_data.h"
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
  engine::Framebuffer& framebuffer
) noexcept
    : assets_(assets),
      audio_(audio),
      framebuffer_(framebuffer),
      palette_(presentation::ToRgbaPalette(assets.background.palette)) {}

void OverworldScreen::ResetToStart() noexcept {
  level_ = 1;
  active_character_ = assets::CharacterId::kTony;
}

engine::RgbaPalette OverworldScreen::Enter(bool animate_walk) {
  tick_ = 0;
  EnsureFramebufferSize(
    framebuffer_,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  audio_.PlayTrack(audio::MusicTrack::kOverworld, true);

  const auto& node = OverworldNode(level_);
  if (node.forced_character.has_value()) {
    active_character_ = *node.forced_character;
  }

  walking_ = animate_walk && !node.trail_stones.empty();
  walk_step_ = 0;
  walk_timer_ = 0;

  Render();
  return palette_;
}

void OverworldScreen::Render() {
  engine::Blitter blitter(framebuffer_);
  blitter.BlitOpaque(presentation::AsSurface(assets_.background), 0, 0);

  if (level_ >= kWorld2UnlockLevel) {
    blitter.BlitOpaque(
      presentation::AsSurface(assets_.world2_overlay),
      kWorld2OverlayX,
      kWorld2OverlayY
    );
  }

  if (level_ >= kWorld3UnlockLevel) {
    blitter.BlitOpaque(
      presentation::AsSurface(assets_.world3_overlay),
      kWorld3OverlayX,
      kWorld3OverlayY
    );
  }

  const auto all_nodes = AllOverworldNodes();
  for (int lvl = 1; lvl < level_; ++lvl) {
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

  const auto& current = OverworldNode(level_);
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
      const auto char_idx = static_cast<std::size_t>(active_character_);
      blitter.BlitTransparent(
        presentation::AsSurface(assets_.character_icons[char_idx]),
        current.char_icon_pos.x,
        current.char_icon_pos.y,
        kKarteTransparentKey
      );
    }
  }
}

OverworldAction OverworldScreen::Tick(
  const InputState& input,
  bool cheat_mode
) {
  if (input.back_pressed) {
    return OverworldAction::kReturnToMenu;
  }

  if (input.confirm_pressed) {
    return OverworldAction::kEnterLevel;
  }

  if (cheat_mode) {
    if (
      input.right_pressed && level_ < static_cast<int>(kOverworldLevelCount)
    ) {
      ++level_;
      Enter(true);
      return OverworldAction::kNone;
    }

    if (input.left_pressed && level_ > 1) {
      --level_;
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
      const auto& current = OverworldNode(level_);
      if (static_cast<std::size_t>(walk_step_) >= current.trail_stones.size()) {
        walking_ = false;
        tick_ = 0;
      }
    }
  }

  Render();
  return OverworldAction::kNone;
}

}  // namespace kellogg::game
