#include "game/gameplay_screen.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/gameplay_renderer.h"
#include "game/input_state.h"
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "game/screen_navigator.h"
#include "game/switch_booth_overlay.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"
#include "world/level_world.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::game {
namespace {

constexpr int kDoorWarpFadeFrames = 14;

struct WorldEventSfx {
  world::WorldEvent event;
  audio::SfxId sfx;
};

constexpr std::array<WorldEventSfx, 14> kWorldEventSfxMap = {{
  {world::WorldEvent::kJump, audio::SfxId::kJump},
  {world::WorldEvent::kWingFlap, audio::SfxId::kWingFlapSplash},
  {world::WorldEvent::kWaterSplash, audio::SfxId::kWingFlapSplash},
  {world::WorldEvent::kPlayerHurt, audio::SfxId::kPlayerHurt},
  {world::WorldEvent::kFlakeCollected, audio::SfxId::kFlake},
  {world::WorldEvent::kHeal, audio::SfxId::kKeyOrHeal},
  {world::WorldEvent::kKeyPickup, audio::SfxId::kKeyOrHeal},
  {world::WorldEvent::kVitaminCollected, audio::SfxId::kVitamin},
  {world::WorldEvent::kCrumbleBlock, audio::SfxId::kCrumbleBlock},
  {world::WorldEvent::kBoxBroken, audio::SfxId::kHit},
  {world::WorldEvent::kSpringBounce, audio::SfxId::kSpringBounce},
  {world::WorldEvent::kBubbleSpawned, audio::SfxId::kSmacksBubble},
  {world::WorldEvent::kDoorActivated, audio::SfxId::kDoorWarp},
  {world::WorldEvent::kEnemyDefeated, audio::SfxId::kHit},
}};

world::WorldInput ToWorldInput(const InputState& input) noexcept {
  return {
    .left = input.left,
    .right = input.right,
    .up = input.up,
    .down = input.down,
    .confirm = input.confirm,
    .special = input.special,
    .up_pressed = input.up_pressed,
    .confirm_pressed = input.confirm_pressed,
    .special_pressed = input.special_pressed,
  };
}

}  // namespace

GameplayScreen::GameplayScreen(
  const assets::FloppyArchive& archive,
  const assets::HudAssets& hud_assets,
  const assets::GameplaySpriteAssets& sprite_assets,
  const assets::SwitchBoothAssets& switch_booth_assets,
  const presentation::SmallFontRenderer& small_font,
  const GameStrings& strings,
  AudioController& audio,
  RunState& run_state
) noexcept
    : archive_(archive),
      hud_assets_(hud_assets),
      sprite_assets_(sprite_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      run_state_(run_state),
      switch_booth_(switch_booth_assets, small_font, strings) {}

const engine::RgbaPalette& GameplayScreen::ActivePalette() const noexcept {
  if (!data_.has_value()) {
    return empty_palette_;
  }

  if (switch_booth_.IsOpen()) {
    return switch_booth_.Palette();
  }

  return data_->warp_nav.CurrentPalette();
}

engine::RgbaPalette GameplayScreen::Enter(int level_number) {
  switch_booth_.Close();

  std::string_view stem = kTutorialLevelStem;
  assets::WorldId world_id = assets::WorldId::kWorld1;
  assets::CharacterId start_char = run_state_.character;
  std::string title;
  audio::MusicTrack track = audio::MusicTrack::kNatur1;

  if (level_number == kTutorialLevelNumber) {
    start_char = assets::CharacterId::kTony;
    title = std::string(strings_.tutorial_title);
  } else {
    const auto& node = OverworldNode(level_number);
    stem = node.code;
    world_id = node.world;
    start_char = node.forced_character.value_or(run_state_.character);
    title = std::string(node.display_name);
    track = node.music;
  }

  assets::LevelAssets loaded =
    assets::LoadLevel(archive_, stem, start_char, world_id);
  const int start_hp = std::max(run_state_.health, kPlayerMinRespawnHealth);

  assets::TileMap map = std::move(loaded.map);
  assets::AreaData area = std::move(loaded.area);
  engine::RgbaPalette base_palette =
    presentation::ToRgbaPalette(loaded.palette);

  data_.emplace(
    Data{
      .level_number = level_number,
      .title = std::move(title),
      .level_assets = std::move(loaded),
      .world = world::LevelWorld(
        world_id,
        std::move(map),
        std::move(area),
        start_char,
        start_hp
      ),
      .base_palette = base_palette,
      .warp_nav = {},
    }
  );
  data_->warp_nav.SetImmediatePalette(data_->base_palette);
  SyncRunState(*data_);

  audio_.PlayTrack(track, true);
  return ActivePalette();
}

void GameplayScreen::SyncRunState(const Data& data) noexcept {
  run_state_.character = data.world.Player().character;
  run_state_.health = data.world.Player().health;
  run_state_.flakes =
    static_cast<std::uint16_t>(data.world.Inventory().collected_flakes);
}

void GameplayScreen::SwitchCharacter(assets::CharacterId next_character) {
  if (!data_.has_value() || data_->world.Player().character == next_character) {
    return;
  }

  Data& d = *data_;
  assets::ReloadLevelCharacter(d.level_assets, archive_, next_character);
  d.world.SwitchCharacter(next_character);
  d.base_palette = presentation::ToRgbaPalette(d.level_assets.palette);
  d.warp_nav.SetImmediatePalette(d.base_palette);
  SyncRunState(d);
}

void GameplayScreen::ApplyWorldFeedback(
  const world::WorldFeedback& feedback
) noexcept {
  run_state_.score += feedback.score_delta;

  for (const WorldEventSfx& entry : kWorldEventSfxMap) {
    if (feedback.Has(entry.event)) {
      audio_.TriggerSfx(entry.sfx);
    }
  }
}

GameplayStepResult GameplayScreen::MakeResult(
  GameplayAction action,
  int secret_warp_level
) const noexcept {
  const Data& d = *data_;
  return {
    .action = action,
    .secret_warp_level = secret_warp_level,
    .collected_vitamins_mask = d.world.Inventory().vitamins_mask,
    .total_vitamins = static_cast<int>(d.world.Area().vitamin_count),
  };
}

GameplayStepResult GameplayScreen::Tick(const InputState& input) {
  if (!data_.has_value()) {
    return {};
  }

  Data& d = *data_;

  if (switch_booth_.IsOpen()) {
    const SwitchBoothStepResult booth_result =
      switch_booth_.Tick(input, run_state_);
    if (booth_result.action == SwitchBoothAction::kSelectedCharacter) {
      SwitchCharacter(booth_result.selected_character);
      audio_.TriggerSfx(audio::SfxId::kKeyOrHeal);
    }

    return {};
  }

  if (input.back_pressed) {
    SyncRunState(d);
    return MakeResult(
      d.level_number == kTutorialLevelNumber ? GameplayAction::kExitToMenu
                                             : GameplayAction::kExitToOverworld
    );
  }

  if (input.pause_pressed) {
    d.paused = !d.paused;
    return {};
  }

  if (d.paused) {
    return {};
  }

  if (
    run_state_.cheats && input.digit_pressed >= '1' &&
    input.digit_pressed <= '4'
  ) {
    const auto idx = static_cast<std::uint8_t>(input.digit_pressed - '1');
    SwitchCharacter(static_cast<assets::CharacterId>(idx));
  }

  if (d.warp_nav.Step(false)) {
    return {};
  }

  const world::WorldStepResult step = d.world.Step(ToWorldInput(input));
  ApplyWorldFeedback(step.feedback);
  SyncRunState(d);

  if (step.door.kind == world::DoorInteractionKind::kSecretWarp) {
    return MakeResult(GameplayAction::kSecretWarp, step.door.secret_warp_level);
  }

  if (step.door.kind == world::DoorInteractionKind::kSwitchBooth) {
    switch_booth_.Open(d.world.Player().character);
    return {};
  }

  if (step.door.kind == world::DoorInteractionKind::kTeleport) {
    const int target_x = step.door.target_x;
    const int target_y = step.door.target_y;
    const TransitionSpec warp_spec{
      .fade_out_frames = kDoorWarpFadeFrames,
      .hold_black_frames = 0,
      .fade_in_frames = kDoorWarpFadeFrames,
      .fade_mask = presentation::GameplayPlayfieldFadeMask(),
      .allow_skip = false,
    };
    d.warp_nav
      .TransitionTo(d.base_palette, warp_spec, [&d, target_x, target_y]() {
        d.world.TeleportPlayer(target_x, target_y);
        return d.base_palette;
      });
    return {};
  }

  if (step.exit_door_finished) {
    return MakeResult(GameplayAction::kCompletedLevel);
  }

  if (step.death_finished) {
    --run_state_.lives;
    if (run_state_.lives <= 0) {
      run_state_.lives = 0;
      return MakeResult(GameplayAction::kGameOver);
    }

    d.world.RespawnAtStart(kPlayerMinRespawnHealth);
    SyncRunState(d);
  }

  return {};
}

void GameplayScreen::Render(engine::Framebuffer& framebuffer) const {
  if (!data_.has_value()) {
    return;
  }

  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  framebuffer.Clear(0);
  engine::Blitter blitter(framebuffer);

  if (switch_booth_.IsOpen()) {
    switch_booth_.Render(blitter, run_state_);
    return;
  }

  const Data& d = *data_;
  GameplayRenderer::Render(
    blitter,
    {
      .world = d.world,
      .level_assets = d.level_assets,
      .sprite_assets = sprite_assets_,
      .hud_assets = hud_assets_,
      .small_font = small_font_,
      .strings = strings_,
      .run_state = run_state_,
      .paused = d.paused,
    }
  );
}

}  // namespace kellogg::game
