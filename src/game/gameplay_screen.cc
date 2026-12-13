#include "game/gameplay_screen.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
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
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/chocos_dialog_overlay.h"
#include "game/game_strings.h"
#include "game/gameplay_renderer.h"
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "game/screen_navigator.h"
#include "game/switch_booth_overlay.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"
#include "world/entity_ids.h"
#include "world/level_world.h"
#include "world/world_context.h"

namespace kellogg::game {
namespace {

constexpr int kDoorWarpFadeFrames = 14;
constexpr int kSilentClearWaitFrames = 70;

int StepDisplayedHealth(int displayed, int actual) noexcept {
  const int target = std::clamp(actual, 0, world::kPlayerMaxHealth);
  if (displayed < target) {
    return displayed + 1;
  }

  if (displayed > target) {
    return displayed - 1;
  }

  return displayed;
}

static_assert(
  kCheatLevelCount == static_cast<std::size_t>(assets::kCampaignLevelCount) + 1U
);

constexpr int kCheatSelectTitleY = 46;
constexpr int kCheatSelectPromptLine1Y = 66;
constexpr int kCheatSelectPromptLine2Y = 76;
constexpr int kCheatSelectLevelY = 100;
constexpr int kCheatSelectHintY = 124;

void RenderCheatLevelSelect(
  engine::Blitter& blitter,
  const assets::MenuAssets& menu_assets,
  const assets::SmallFontAssets& small_font,
  const GameStrings& strings,
  int selected_level
) {
  DrawMenuBackdrop(blitter, menu_assets, false);
  presentation::DrawSmallTextCentered(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectTitleY,
    strings.cheat_level_select_title,
    kCompactFontAdvance
  );
  presentation::DrawSmallTextCentered(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectPromptLine1Y,
    strings.cheat_level_select_prompt_line1,
    kCompactFontAdvance
  );
  presentation::DrawSmallTextCentered(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectPromptLine2Y,
    strings.cheat_level_select_prompt_line2,
    kCompactFontAdvance
  );

  const int clamped = std::clamp(
    selected_level,
    kTutorialLevelNumber,
    assets::kCampaignLevelCount
  );
  const std::string level_line = std::format(
    "{:02} - {}",
    clamped,
    strings.cheat_level_names[static_cast<std::size_t>(clamped)]
  );
  presentation::DrawSmallTextCentered(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectLevelY,
    level_line
  );
  presentation::DrawSmallTextCentered(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectHintY,
    strings.cheat_level_select_hint,
    kCompactFontAdvance
  );
}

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

}  // namespace

GameplayScreen::GameplayScreen(
  const assets::FloppyArchive& archive,
  const assets::MenuAssets& menu_assets,
  const assets::HudAssets& hud_assets,
  const assets::GameplaySpriteAssets& sprite_assets,
  const assets::SwitchBoothAssets& switch_booth_assets,
  const assets::ChocosDialogAssets& chocos_assets,
  const assets::SmallFontAssets& small_font,
  const GameStrings& strings,
  AudioController& audio,
  RunState& run_state
) noexcept
    : archive_(archive),
      menu_assets_(menu_assets),
      hud_assets_(hud_assets),
      sprite_assets_(sprite_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      run_state_(run_state),
      menu_palette_(
        presentation::ToRgbaPalette(menu_assets.background.palette)
      ),
      switch_booth_(switch_booth_assets, small_font, strings),
      chocos_dialog_(chocos_assets, small_font, strings) {}

const engine::RgbaPalette& GameplayScreen::ActivePalette() const noexcept {
  if (!data_.has_value()) {
    static constexpr engine::RgbaPalette kEmptyPalette{};
    return kEmptyPalette;
  }

  if (data_->cheat_select_level.has_value()) {
    return menu_palette_;
  }

  if (switch_booth_.IsOpen()) {
    return switch_booth_.Palette();
  }

  return data_->warp_nav.CurrentPalette();
}

engine::RgbaPalette GameplayScreen::Enter(int level_number) {
  switch_booth_.Close();
  chocos_dialog_.Close();

  std::string_view stem = kTutorialLevelStem;
  assets::WorldId world_id = assets::WorldId::kWorld1;
  assets::CharacterId start_char = assets::CharacterId::kTony;
  audio::MusicTrack track = audio::MusicTrack::kNatur1;

  if (level_number != kTutorialLevelNumber) {
    const auto& node = OverworldNode(level_number);
    stem = node.code;
    world_id = node.world;
    start_char = node.forced_character.value_or(run_state_.character);
    track = node.music;
  }

  assets::LevelAssets loaded =
    assets::LoadLevel(archive_, stem, start_char, world_id);
  const int start_hp =
    std::max(run_state_.health, world::kPlayerMinRespawnHealth);

  assets::TileMap map = std::move(loaded.map);
  assets::AreaData area = std::move(loaded.area);
  engine::RgbaPalette base_palette =
    presentation::ToRgbaPalette(loaded.palette);

  const audio::CharacterFanfareSpec fanfare =
    audio::CharacterFanfare(start_char);
  data_.emplace(
    Data{
      .level_number = level_number,
      .level_music = track,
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
      .level_start_score = run_state_.score,
      .level_start_total_items = run_state_.total_items,
      .cheat_select_level = std::nullopt,
      .intro_fanfare_frames = fanfare.duration_frames,
      .paused = false,
    }
  );
  data_->warp_nav.SetImmediatePalette(data_->base_palette);
  SyncRunState(*data_);

  audio_.PlayTrack(fanfare.track, false);
  return ActivePalette();
}

void GameplayScreen::SyncRunState(const Data& data) noexcept {
  run_state_.character = data.world.Player().character;
  run_state_.health = data.world.Player().health;
  run_state_.flakes =
    static_cast<std::uint16_t>(data.world.Inventory().collected_flakes);
}

void GameplayScreen::RestoreLevelStartSnapshot(const Data& data) noexcept {
  run_state_.score = data.level_start_score;
  run_state_.total_items = data.level_start_total_items;
  run_state_.flakes = 0;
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
  int warp_level
) const noexcept {
  const Data& d = *data_;
  return {
    .action = action,
    .warp_level = warp_level,
    .collected_vitamins_mask = d.world.Inventory().vitamins_mask,
    .total_vitamins = static_cast<int>(d.world.Area().vitamin_count),
    .total_collectibles = static_cast<int>(d.world.Area().collectible_count),
    .timed_out = d.world.TimedOut(),
  };
}

GameplayStepResult GameplayScreen::Tick(const engine::InputState& input) {
  if (!data_.has_value()) {
    return {};
  }

  Data& d = *data_;

  if (d.level_clear_pending) {
    d.displayed_health_half_hearts = StepDisplayedHealth(
      d.displayed_health_half_hearts,
      d.world.Player().health
    );
    if (d.clear_fanfare_frames > 0) {
      --d.clear_fanfare_frames;
    }

    if (d.clear_fanfare_frames <= 0) {
      d.level_clear_pending = false;
      return MakeResult(GameplayAction::kCompletedLevel);
    }

    return {};
  }

  if (d.cheat_select_level.has_value()) {
    if (input.back_pressed) {
      d.cheat_select_level.reset();
      return {};
    }

    if (input.up_pressed) {
      d.cheat_select_level =
        WrapIndex(*d.cheat_select_level, 1, static_cast<int>(kCheatLevelCount));
    } else if (input.down_pressed) {
      d.cheat_select_level = WrapIndex(
        *d.cheat_select_level,
        -1,
        static_cast<int>(kCheatLevelCount)
      );
    } else if (input.confirm_pressed || input.special_pressed) {
      const int chosen = *d.cheat_select_level;
      d.cheat_select_level.reset();
      return MakeResult(GameplayAction::kCheatWarp, chosen);
    }

    return {};
  }

  if (switch_booth_.IsOpen()) {
    const auto chosen = switch_booth_.Tick(input, run_state_);
    if (chosen.has_value()) {
      SwitchCharacter(*chosen);
      audio_.TriggerSfx(audio::SfxId::kKeyOrHeal);
    }

    if (!switch_booth_.IsOpen()) {
      audio_.PlayTrack(d.level_music, true);
    }

    return {};
  }

  if (chocos_dialog_.IsOpen()) {
    if (chocos_dialog_.Tick(input)) {
      audio_.PlayTrack(d.level_music, true);
    }

    return {};
  }

  if (input.back_pressed) {
    // Restore level-start score/items (FUN_1000_0773) and keep returning to
    // the map even on lives == 1 (matching READ.ME; see QUIRKS.md).
    RestoreLevelStartSnapshot(d);
    run_state_.character = d.world.Player().character;
    run_state_.health =
      std::max(d.world.Player().health, world::kPlayerMinRespawnHealth);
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

  if (d.warp_nav.Step(false)) {
    return {};
  }

  // Original START.EXE in-game cheat hotkeys (Code1 1000:0d1f..0d66).
  if (run_state_.cheats && d.world.Player().IsActive()) {
    switch (input.digit_pressed) {
      case '1':
        d.world.RestoreFullHealth();
        SyncRunState(d);
        break;
      case '2':
        SyncRunState(d);
        return MakeResult(GameplayAction::kCompletedLevel);
      case '3':
        d.world.GrantAllKeys();
        break;
      case '4':
        d.cheat_select_level = std::clamp(
          d.level_number,
          kTutorialLevelNumber,
          assets::kCampaignLevelCount
        );
        return {};
      default:
        break;
    }
  }

  if (d.intro_fanfare_frames > 0) {
    --d.intro_fanfare_frames;
    if (d.intro_fanfare_frames == 0) {
      audio_.PlayTrack(d.level_music, true);
    }
  }

  const world::WorldStepResult step = d.world.Step(input);
  ApplyWorldFeedback(step.feedback);
  SyncRunState(d);
  d.displayed_health_half_hearts = StepDisplayedHealth(
    d.displayed_health_half_hearts,
    d.world.Player().health
  );

  if (
    step.hint_trigger_id.has_value() &&
    chocos_dialog_.Open(d.level_number, *step.hint_trigger_id)
  ) {
    d.intro_fanfare_frames = 0;
    audio_.PlayTrack(audio::MusicTrack::kChocosDialog, true);
    return {};
  }

  if (step.door.kind == world::DoorInteractionKind::kSecretWarp) {
    return MakeResult(GameplayAction::kSecretWarp, step.door.secret_warp_level);
  }

  if (step.door.kind == world::DoorInteractionKind::kSwitchBooth) {
    d.intro_fanfare_frames = 0;
    switch_booth_.Open(d.world.Player().character);
    audio_.PlayTrack(audio::MusicTrack::kOverworld, true);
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
      .TransitionTo(d.base_palette, warp_spec, [&d, target_x, target_y] {
        d.world.TeleportPlayer(target_x, target_y);
        return d.base_palette;
      });
    return {};
  }

  if (step.exit_door_finished) {
    const audio::CharacterFanfareSpec fanfare =
      audio::CharacterFanfare(d.world.Player().character);
    d.intro_fanfare_frames = 0;
    d.level_clear_pending = true;
    d.clear_fanfare_frames = audio_.Synthesizer().MusicEnabled()
                               ? fanfare.duration_frames
                               : kSilentClearWaitFrames;
    audio_.PlayTrack(fanfare.track, false);
    return {};
  }

  if (step.death_finished) {
    RestoreLevelStartSnapshot(d);
    --run_state_.lives;
    if (run_state_.lives <= 0) {
      run_state_.lives = 0;
      return MakeResult(GameplayAction::kGameOver);
    }

    d.world.RespawnAtStart(world::kPlayerMinRespawnHealth);
    d.displayed_health_half_hearts = 0;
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

  const Data& d = *data_;
  if (d.cheat_select_level.has_value()) {
    RenderCheatLevelSelect(
      blitter,
      menu_assets_,
      small_font_,
      strings_,
      *d.cheat_select_level
    );
    return;
  }

  if (switch_booth_.IsOpen()) {
    switch_booth_.Render(blitter, run_state_);
    return;
  }

  RenderGameplay(
    blitter,
    {
      .world = d.world,
      .level_assets = d.level_assets,
      .sprite_assets = sprite_assets_,
      .hud_assets = hud_assets_,
      .small_font = small_font_,
      .strings = strings_,
      .run_state = run_state_,
      .displayed_health_half_hearts = d.displayed_health_half_hearts,
      .paused = d.paused,
    }
  );

  if (chocos_dialog_.IsOpen()) {
    chocos_dialog_.Render(blitter);
  }
}

}  // namespace kellogg::game
