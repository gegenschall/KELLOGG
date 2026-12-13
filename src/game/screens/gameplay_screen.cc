#include "game/screens/gameplay_screen.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/overworld_data.h"
#include "game/screen_navigator.h"
#include "game/screen_types.h"
#include "game/screens/chocos_dialog_overlay.h"
#include "game/screens/gameplay_renderer.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "game/screens/switch_booth_overlay.h"
#include "presentation/font_renderer.h"
#include "presentation/palette.h"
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
  const MenuAssets& menu_assets,
  const presentation::BitmapFont& small_font,
  const GameStrings& strings,
  int selected_level
) {
  DrawMenuBackdrop(blitter, menu_assets, false);
  presentation::DrawText(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectTitleY,
    strings.cheat_level_select_title,
    {.align = presentation::TextAlign::kCenter, .advance = kCompactFontAdvance}
  );
  presentation::DrawText(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectPromptLine1Y,
    strings.cheat_level_select_prompt_line1,
    {.align = presentation::TextAlign::kCenter, .advance = kCompactFontAdvance}
  );
  presentation::DrawText(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectPromptLine2Y,
    strings.cheat_level_select_prompt_line2,
    {.align = presentation::TextAlign::kCenter, .advance = kCompactFontAdvance}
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
  presentation::DrawText(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectLevelY,
    level_line,
    {.align = presentation::TextAlign::kCenter}
  );
  presentation::DrawText(
    blitter,
    small_font,
    kScreenCenterX,
    kCheatSelectHintY,
    strings.cheat_level_select_hint,
    {.align = presentation::TextAlign::kCenter, .advance = kCompactFontAdvance}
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
  ScreenContext ctx,
  const assets::FloppyArchive& archive
)
    : ctx_(ctx),
      archive_(archive),
      hud_bar_(archive.Decode("GAMEBAR.PCC", assets::DecodePcc)),
      hud_sprites_(archive.Decode("GAMEBAR.SRB", assets::DecodeSrb)),
      sprite_assets_(LoadGameplaySpriteAssets(archive)),
      menu_palette_(
        presentation::ToRgbaPalette(ctx.menu_assets.background.palette)
      ),
      switch_booth_(archive, ctx.small_font, ctx.strings),
      chocos_dialog_(archive, ctx.small_font, ctx.strings) {}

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
    start_char = node.forced_character.value_or(ctx_.run_state.character);
    track = node.music;
  }

  assets::LevelAssets loaded =
    assets::LoadLevel(archive_, stem, start_char, world_id);
  const int start_hp =
    std::max(ctx_.run_state.health, world::kPlayerMinRespawnHealth);

  const assets::BossId boss_id = loaded.boss;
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
        start_hp,
        world::kInitialTimerSeconds,
        boss_id
      ),
      .base_palette = base_palette,
      .warp_nav = {},
      .level_start_score = ctx_.run_state.score,
      .level_start_total_items = ctx_.run_state.total_items,
      .cheat_select_level = std::nullopt,
      .intro_fanfare_frames = fanfare.duration_frames,
      .paused = false,
    }
  );
  data_->warp_nav.SetImmediatePalette(data_->base_palette);
  SyncRunState(*data_);

  ctx_.audio.PlayTrack(fanfare.track, false);
  return ActivePalette();
}

void GameplayScreen::SyncRunState(const Data& data) noexcept {
  ctx_.run_state.character = data.world.Player().character;
  ctx_.run_state.health = data.world.Player().health;
  ctx_.run_state.flakes =
    static_cast<std::uint16_t>(data.world.Inventory().collected_flakes);
}

void GameplayScreen::RestoreLevelStartSnapshot(const Data& data) noexcept {
  ctx_.run_state.score = data.level_start_score;
  ctx_.run_state.total_items = data.level_start_total_items;
  ctx_.run_state.flakes = 0;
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
  ctx_.run_state.score += feedback.score_delta;

  for (const WorldEventSfx& entry : kWorldEventSfxMap) {
    if (feedback.Has(entry.event)) {
      ctx_.audio.TriggerSfx(entry.sfx);
    }
  }
}

ScreenCommand GameplayScreen::MakeLevelCompleteCommand(
  const Data& data
) const noexcept {
  if (data.level_number == kTutorialLevelNumber) {
    return screen_cmd::GoToMainMenu{
      .fade_out_frames = kMenuFadeFrames,
      .allow_skip = false,
      .reset_run = true,
    };
  }

  return screen_cmd::EnterBonusTally{
    .params =
      {
        .level_number = data.level_number,
        .collected_flakes = static_cast<int>(ctx_.run_state.flakes),
        .total_collectibles =
          static_cast<int>(data.world.Area().collectible_count),
        .collected_vitamins_mask = data.world.Inventory().vitamins_mask,
        .total_vitamins = static_cast<int>(data.world.Area().vitamin_count),
      },
  };
}

ScreenCommand GameplayScreen::Tick(const engine::InputState& input) {
  if (!data_.has_value()) {
    return screen_cmd::Stay{};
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
      return MakeLevelCompleteCommand(d);
    }

    return screen_cmd::Stay{};
  }

  if (d.cheat_select_level.has_value()) {
    if (input.back_pressed) {
      d.cheat_select_level.reset();
      return screen_cmd::Stay{};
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
      const int chosen = std::clamp(
        *d.cheat_select_level,
        kTutorialLevelNumber,
        assets::kCampaignLevelCount
      );
      d.cheat_select_level.reset();
      const bool is_campaign = chosen != kTutorialLevelNumber;
      return screen_cmd::EnterGameplay{
        .level = chosen,
        .fade_out_frames = kMenuFadeFrames,
        .set_campaign_active = is_campaign,
        .update_run_level = is_campaign,
      };
    }

    return screen_cmd::Stay{};
  }

  if (switch_booth_.IsOpen()) {
    if (
      const auto chosen = switch_booth_.Tick(input, ctx_.run_state);
      chosen.has_value()
    ) {
      SwitchCharacter(*chosen);
      ctx_.audio.TriggerSfx(audio::SfxId::kKeyOrHeal);
    }

    if (!switch_booth_.IsOpen()) {
      d.world.CloseDoors();
      ctx_.audio.PlayTrack(d.level_music, true);
    }

    return screen_cmd::Stay{};
  }

  if (chocos_dialog_.IsOpen()) {
    if (chocos_dialog_.Tick(input)) {
      ctx_.audio.PlayTrack(d.level_music, true);
    }

    return screen_cmd::Stay{};
  }

  if (input.back_pressed) {
    // Restore level-start score/items (FUN_1000_0773) and keep returning to
    // the map even on lives == 1 (matching READ.ME; see QUIRKS.md).
    RestoreLevelStartSnapshot(d);
    ctx_.run_state.character = d.world.Player().character;
    ctx_.run_state.health =
      std::max(d.world.Player().health, world::kPlayerMinRespawnHealth);
    if (d.level_number == kTutorialLevelNumber) {
      return screen_cmd::GoToMainMenu{.fade_out_frames = kMenuFadeFrames};
    }

    return screen_cmd::EnterOverworld{
      .animate_walk = false,
      .advance_level = false,
    };
  }

  if (input.pause_pressed) {
    d.paused = !d.paused;
    return screen_cmd::Stay{};
  }

  if (d.paused) {
    return screen_cmd::Stay{};
  }

  if (d.warp_nav.Step(false)) {
    return screen_cmd::Stay{};
  }

  // Original START.EXE in-game cheat hotkeys (Code1 1000:0d1f..0d66).
  if (ctx_.run_state.cheats && d.world.Player().IsActive()) {
    switch (input.digit_pressed) {
      case '1':
        d.world.RestoreFullHealth();
        SyncRunState(d);
        break;
      case '2':
        SyncRunState(d);
        return MakeLevelCompleteCommand(d);
      case '3':
        d.world.GrantAllKeys();
        break;
      case '4':
        d.cheat_select_level = std::clamp(
          d.level_number,
          kTutorialLevelNumber,
          assets::kCampaignLevelCount
        );
        return screen_cmd::Stay{};
      default:
        break;
    }
  }

  if (d.intro_fanfare_frames > 0) {
    --d.intro_fanfare_frames;
    if (d.intro_fanfare_frames == 0) {
      ctx_.audio.PlayTrack(d.level_music, true);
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
    ctx_.audio.PlayTrack(audio::MusicTrack::kChocosDialog, true);
    return screen_cmd::Stay{};
  }

  if (step.door.kind == world::DoorInteractionKind::kSecretWarp) {
    return screen_cmd::EnterGameplay{
      .level =
        std::clamp(step.door.secret_warp_level, 1, assets::kCampaignLevelCount),
      .fade_out_frames = kMenuFadeFrames,
      .set_campaign_active = true,
      .update_run_level = true,
    };
  }

  if (step.door.kind == world::DoorInteractionKind::kSwitchBooth) {
    d.intro_fanfare_frames = 0;
    switch_booth_.Open(d.world.Player().character);
    ctx_.audio.PlayTrack(audio::MusicTrack::kOverworld, true);
    return screen_cmd::Stay{};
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
    return screen_cmd::Stay{};
  }

  if (step.exit_door_finished || step.boss_defeated) {
    const audio::CharacterFanfareSpec fanfare =
      audio::CharacterFanfare(d.world.Player().character);
    d.intro_fanfare_frames = 0;
    d.level_clear_pending = true;
    d.clear_fanfare_frames = ctx_.audio.Synthesizer().MusicEnabled()
                               ? fanfare.duration_frames
                               : kSilentClearWaitFrames;
    ctx_.audio.PlayTrack(fanfare.track, false);
    return screen_cmd::Stay{};
  }

  if (step.death_finished) {
    RestoreLevelStartSnapshot(d);
    --ctx_.run_state.lives;
    if (ctx_.run_state.lives <= 0) {
      ctx_.run_state.lives = 0;
      return screen_cmd::EnterGameOver{.timed_out = d.world.TimedOut()};
    }

    d.world.RespawnAtStart(world::kPlayerMinRespawnHealth);
    d.displayed_health_half_hearts = 0;
    SyncRunState(d);
  }

  return screen_cmd::Stay{};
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
      ctx_.menu_assets,
      ctx_.small_font,
      ctx_.strings,
      *d.cheat_select_level
    );
    return;
  }

  if (switch_booth_.IsOpen()) {
    switch_booth_.Render(blitter, ctx_.run_state);
    return;
  }

  RenderGameplay(
    blitter,
    {
      .world = d.world,
      .level_assets = d.level_assets,
      .sprite_assets = sprite_assets_,
      .hud_bar = hud_bar_,
      .hud_sprites = hud_sprites_,
      .small_font = ctx_.small_font,
      .strings = ctx_.strings,
      .run_state = ctx_.run_state,
      .displayed_health_half_hearts = d.displayed_health_half_hearts,
      .paused = d.paused,
    }
  );

  if (chocos_dialog_.IsOpen()) {
    chocos_dialog_.Render(blitter);
  }
}

}  // namespace kellogg::game
