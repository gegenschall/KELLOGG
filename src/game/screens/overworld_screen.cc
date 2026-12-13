#include "game/screens/overworld_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/overworld_data.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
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
  ScreenContext ctx,
  const assets::FloppyArchive& archive
)
    : ctx_(ctx),
      assets_{
        .background = archive.Decode("KARTE.PCC", assets::DecodePcc),
        .node_active = archive.Decode("KARTE0.PCC", assets::DecodePcc),
        .stone_active = archive.Decode("KARTE1.PCC", assets::DecodePcc),
        .node_done = archive.Decode("KARTE2.PCC", assets::DecodePcc),
        .stone_done = archive.Decode("KARTE3.PCC", assets::DecodePcc),
        .character_icons =
          {
            archive.Decode("KARTE4.PCC", assets::DecodePcc),
            archive.Decode("KARTE5.PCC", assets::DecodePcc),
            archive.Decode("KARTE6.PCC", assets::DecodePcc),
            archive.Decode("KARTE7.PCC", assets::DecodePcc),
          },
        .world2_overlay = archive.Decode("KARTE8.PCC", assets::DecodePcc),
        .world3_overlay = archive.Decode("KARTE9.PCC", assets::DecodePcc),
      },
      palette_(presentation::ToRgbaPalette(assets_.background.palette)) {}

engine::RgbaPalette OverworldScreen::Enter(bool animate_walk) {
  tick_ = 0;
  ctx_.audio.PlayTrack(audio::MusicTrack::kOverworld, true);

  const auto& node = OverworldNode(ctx_.run_state.level);
  if (node.forced_character.has_value()) {
    ctx_.run_state.character = *node.forced_character;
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

  const int level = ctx_.run_state.level;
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
      const auto char_idx = static_cast<std::size_t>(ctx_.run_state.character);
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

ScreenCommand OverworldScreen::Tick(const engine::InputState& input) {
  if (input.back_pressed) {
    return screen_cmd::EndRun{.fade_out_frames = kOverworldFadeFrames};
  }

  if (input.confirm_pressed) {
    return screen_cmd::EnterGameplay{
      .level = ctx_.run_state.level,
      .fade_out_frames = kOverworldFadeFrames,
    };
  }

  if (ctx_.run_state.cheats) {
    if (
      input.right_pressed && ctx_.run_state.level < assets::kCampaignLevelCount
    ) {
      ++ctx_.run_state.level;
      ctx_.run_state.character = CharacterForLevel(ctx_.run_state.level);
      Enter(true);
      return screen_cmd::Stay{};
    }

    if (input.left_pressed && ctx_.run_state.level > 1) {
      --ctx_.run_state.level;
      ctx_.run_state.character = CharacterForLevel(ctx_.run_state.level);
      Enter(false);
      return screen_cmd::Stay{};
    }
  }

  ++tick_;
  if (walking_) {
    ++walk_timer_;
    if (walk_timer_ >= kOverworldStepFrames) {
      walk_timer_ = 0;
      ++walk_step_;
      const auto& current = OverworldNode(ctx_.run_state.level);
      if (static_cast<std::size_t>(walk_step_) >= current.trail_stones.size()) {
        walking_ = false;
        tick_ = 0;
      }
    }
  }

  return screen_cmd::Stay{};
}

}  // namespace kellogg::game
