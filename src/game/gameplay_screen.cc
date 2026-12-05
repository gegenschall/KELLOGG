#include "game/gameplay_screen.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/input_state.h"
#include "game/level_objects.h"
#include "game/overworld_data.h"
#include "game/player_physics.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "game/tile_collision.h"
#include "presentation/hud_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/small_font_renderer.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"

namespace kellogg::game {
namespace {

constexpr int kTicksPerSecond = 70;
constexpr int kDoorWarpFadeFrames = 14;
constexpr int kHalfDivisor = 2;

// Character switcher overlay (WECH_1..8.PCC, display order
// Tony/Smacks/Coco/Toucan).
constexpr std::array<assets::CharacterId, assets::kCharacterCount>
  kSwitchDisplayOrder = {
    assets::CharacterId::kTony,
    assets::CharacterId::kSmacks,
    assets::CharacterId::kCoco,
    assets::CharacterId::kToucan,
};
constexpr std::array<int, assets::kCharacterCount> kSwitchPortraitX = {
  40,
  100,
  160,
  220,
};
constexpr int kSwitchPortraitY = 70;
constexpr int kSwitchPromptY = 40;
constexpr int kSwitchHighlightPad = 3;
constexpr int kSwitchBorderThickness = 2;
constexpr std::uint8_t kSwitchHighlightColor = 255;

// Overlay banner layout.
constexpr int kBannerCenterY = 80;
constexpr int kBannerBoxHeight = 19;
constexpr int kBannerBoxPadY = 6;
constexpr int kBannerBoxWidth = 140;
constexpr std::uint8_t kBannerBgColor = 0;

void DrawWorldSprite(
  engine::Blitter& playfield,
  const assets::SpriteSheet& sheet,
  std::uint16_t sprite_id,
  int world_x,
  int world_y,
  const CameraState& camera,
  const presentation::SpriteDrawParams& params
) noexcept {
  if (
    const assets::SpriteFrame* frame = sheet.Find(sprite_id); frame != nullptr
  ) {
    presentation::DrawSprite(
      playfield,
      *frame,
      world_x - camera.x,
      world_y - camera.y,
      params
    );
  }
}

void DrawOutlineRect(
  engine::Blitter& blitter,
  engine::Rect rect,
  int thickness,
  std::uint8_t color
) noexcept {
  blitter.FillRect({rect.x, rect.y, rect.width, thickness}, color);
  blitter.FillRect(
    {rect.x, rect.y + rect.height - thickness, rect.width, thickness},
    color
  );
  blitter.FillRect({rect.x, rect.y, thickness, rect.height}, color);
  blitter.FillRect(
    {rect.x + rect.width - thickness, rect.y, thickness, rect.height},
    color
  );
}

}  // namespace

GameplayScreen::GameplayScreen(
  const assets::FloppyArchive& archive,
  const assets::HudAssets& hud_assets,
  const assets::GameplayAssets& gameplay_assets,
  const presentation::SmallFontRenderer& small_font,
  const GameStrings& strings,
  AudioController& audio,
  RunState& run_state
) noexcept
    : archive_(archive),
      hud_assets_(hud_assets),
      gameplay_assets_(gameplay_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      run_state_(run_state),
      switch_palette_(
        presentation::ToRgbaPalette(gameplay_assets.switch_unlocked[0].palette)
      ) {}

const engine::RgbaPalette& GameplayScreen::ActivePalette() const noexcept {
  if (!data_.has_value()) {
    return empty_palette_;
  }

  if (data_->switch_menu_open) {
    return switch_palette_;
  }

  return data_->warp_fader.Current();
}

engine::RgbaPalette GameplayScreen::Enter(int level_number) {
  Data next;
  next.level_number = level_number;

  std::string stem;
  audio::MusicTrack track = audio::MusicTrack::kNatur1;
  assets::CharacterId start_char = run_state_.character;

  if (level_number == kTutorialLevelNumber) {
    stem = "W1L0";
    next.world = assets::WorldId::kWorld1;
    start_char = assets::CharacterId::kTony;
    next.title = std::string(strings_.tutorial_title);
    track = audio::MusicTrack::kNatur1;
  } else {
    const auto& node = OverworldNode(level_number);
    stem = std::string(node.code);
    next.world = node.world;
    start_char = node.forced_character.value_or(run_state_.character);
    next.title = std::string(node.display_name);
    track = node.music;
  }

  assets::LevelAssets loaded =
    assets::LoadLevel(archive_, stem, start_char, next.world);
  next.map = std::move(loaded.map);
  next.area = std::move(loaded.area);
  next.tiles = std::move(loaded.tiles);
  next.char_sprites = std::move(loaded.character_sprites);
  next.cereal_sprites = std::move(loaded.cereal_sprites);
  next.collision = TileCollision(next.world);

  next.base_palette = presentation::ToRgbaPalette(loaded.palette);
  next.warp_fader.SetImmediate(next.base_palette);

  const int spawn_x = static_cast<int>(next.area.spawns[0].WorldX());
  const int spawn_y = static_cast<int>(next.area.spawns[0].WorldY());
  const int start_hp = std::max(run_state_.health, kPlayerMinRespawnHealth);
  ResetPlayerAt(next.player, start_char, spawn_x, spawn_y, start_hp);
  SnapCameraToPlayer(next.camera, next.player, next.map);

  run_state_.character = start_char;
  run_state_.health = next.player.health;
  run_state_.flakes = 0;

  next.timer_seconds = kInitialTimerSeconds;
  next.timer_ticks = 0;
  next.objects.Populate(next.area, next.map, next.collision);

  data_ = std::move(next);
  audio_.PlayTrack(track, true);
  return ActivePalette();
}

void GameplayScreen::SwitchCharacter(assets::CharacterId next_character) {
  if (!data_.has_value() || data_->player.character == next_character) {
    return;
  }

  Data& d = *data_;
  d.player.character = next_character;
  d.player.hanging = false;
  d.player.climb_timer = 0;
  d.player.gliding = false;
  d.player.sprinting = false;
  d.player.in_water = false;
  run_state_.character = next_character;

  assets::LoadTileBankCharacterCollectibles(
    d.tiles,
    archive_,
    d.world,
    next_character
  );
  d.char_sprites = assets::LoadCharacterSprites(archive_, next_character);
  d.cereal_sprites =
    assets::LoadCharacterCerealSprites(archive_, next_character);
  d.base_palette = presentation::ToRgbaPalette(
    assets::LoadWorldGameplayPalette(archive_, d.world, next_character)
  );
  d.warp_fader.SetImmediate(d.base_palette);
}

void GameplayScreen::PlayObjectFeedbackSfx(
  const ObjectStepFeedback& feedback
) noexcept {
  if (feedback.flake_collected) {
    audio_.TriggerSfx(audio::SfxId::kFlake);
  }

  if (feedback.healed_or_key) {
    audio_.TriggerSfx(audio::SfxId::kKeyOrHeal);
  }

  if (feedback.vitamin_collected) {
    audio_.TriggerSfx(audio::SfxId::kVitamin);
  }

  if (feedback.crumble_block) {
    audio_.TriggerSfx(audio::SfxId::kCrumbleBlock);
  }

  if (feedback.box_broken) {
    audio_.TriggerSfx(audio::SfxId::kHit);
  }

  if (feedback.spring_bounced) {
    audio_.TriggerSfx(audio::SfxId::kSpringBounce);
  }

  if (feedback.cloud_bounced) {
    audio_.TriggerSfx(audio::SfxId::kJump);
  }

  if (feedback.player_hurt) {
    audio_.TriggerSfx(audio::SfxId::kPlayerHurt);
  }

  if (feedback.bubble_spawned) {
    audio_.TriggerSfx(audio::SfxId::kSmacksBubble);
  }

  if (feedback.door_activated) {
    audio_.TriggerSfx(audio::SfxId::kDoorWarp);
  }
}

void GameplayScreen::UpdateWarpFade() {
  Data& d = *data_;
  d.warp_fader.Step();
  if (d.warp_fader.Active()) {
    return;
  }

  if (d.warp_phase == WarpPhase::kFadeOut) {
    d.player.x_fp = FixedFromPx(d.warp_target_x);
    d.player.y_fp = FixedFromPx(d.warp_target_y);
    d.player.vx_fp = 0;
    d.player.vy_fp = 0;
    d.player.on_platform = false;
    d.objects.ClearTransientOnWarpOrRespawn();
    SnapCameraToPlayer(d.camera, d.player, d.map);
    d.warp_fader.StartFadeTo(d.base_palette, kDoorWarpFadeFrames);
    d.warp_phase = WarpPhase::kFadeIn;
  } else if (d.warp_phase == WarpPhase::kFadeIn) {
    d.warp_phase = WarpPhase::kNone;
    d.warp_fader.SetImmediate(d.base_palette);
  }
}

void GameplayScreen::TickSwitchMenu(const InputState& input) {
  Data& d = *data_;
  const int count = static_cast<int>(kSwitchDisplayOrder.size());
  if (input.left_pressed) {
    d.switch_cursor = WrapIndex(d.switch_cursor, -1, count);
  } else if (input.right_pressed) {
    d.switch_cursor = WrapIndex(d.switch_cursor, 1, count);
  } else if (input.back_pressed) {
    d.switch_menu_open = false;
  } else if (input.confirm_pressed || input.special_pressed) {
    const assets::CharacterId chosen =
      kSwitchDisplayOrder[static_cast<std::size_t>(d.switch_cursor)];
    if ((run_state_.unlocked_chars_mask & CharacterUnlockBit(chosen)) != 0U) {
      SwitchCharacter(chosen);
      d.switch_menu_open = false;
      audio_.TriggerSfx(audio::SfxId::kKeyOrHeal);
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
    .collected_flakes = d.objects.CollectedFlakes(),
    .collected_vitamins_mask = d.objects.VitaminsMask(),
    .total_vitamins = static_cast<int>(d.area.vitamin_count),
  };
}

GameplayStepResult GameplayScreen::Tick(const InputState& input) {
  if (!data_.has_value()) {
    return {};
  }

  Data& d = *data_;

  if (d.switch_menu_open) {
    TickSwitchMenu(input);
    return {};
  }

  if (input.back_pressed) {
    run_state_.health = d.player.health;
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

  if (d.warp_phase != WarpPhase::kNone) {
    UpdateWarpFade();
    return {};
  }

  ++d.tick;

  // Level timer (599 -> 0 s, 70 ticks/sec).
  if (!d.player.dying && !d.player.exiting_door) {
    ++d.timer_ticks;
    if (d.timer_ticks >= kTicksPerSecond) {
      d.timer_ticks = 0;
      if (d.timer_seconds > 0) {
        --d.timer_seconds;
      }

      if (d.timer_seconds == 0 && !d.timed_out) {
        d.timed_out = true;
        StartPlayerDeath(d.player);
        audio_.TriggerSfx(audio::SfxId::kPlayerHurt);
      }
    }
  }

  ObjectStepFeedback feedback{};

  // Interactive doors checked before movement so stationary ALT enters cleanly.
  const DoorInteraction door_interaction =
    d.objects.TryInteractWithDoor(input, d.player, d.area, feedback);
  if (door_interaction.kind == DoorInteractionKind::kSecretWarp) {
    PlayObjectFeedbackSfx(feedback);
    run_state_.health = d.player.health;
    return MakeResult(
      GameplayAction::kSecretWarp,
      door_interaction.secret_warp_level
    );
  }

  if (door_interaction.kind == DoorInteractionKind::kSwitchBooth) {
    PlayObjectFeedbackSfx(feedback);
    d.switch_menu_open = true;
    d.switch_cursor = 0;
    for (std::size_t i = 0; i < kSwitchDisplayOrder.size(); ++i) {
      if (kSwitchDisplayOrder[i] == d.player.character) {
        d.switch_cursor = static_cast<int>(i);
        break;
      }
    }

    return {};
  }

  if (door_interaction.kind == DoorInteractionKind::kTeleport) {
    PlayObjectFeedbackSfx(feedback);
    d.warp_target_x = door_interaction.target_x;
    d.warp_target_y = door_interaction.target_y;
    d.warp_phase = WarpPhase::kFadeOut;
    d.warp_fader.SetImmediate(d.base_palette);
    d.warp_fader.StartFadeOut(
      kDoorWarpFadeFrames,
      presentation::GameplayPlayfieldFadeMask()
    );
    return {};
  }

  // Step moving platforms and carry riding player before physics.
  d.objects.StepMovingPlatforms(d.map, d.collision);
  d.objects.CarryRidingPlayer(d.player);

  const std::optional<int> water_world_y = d.area.WaterLine();
  const PlayerStepEvents events = StepPlayerPhysics(
    d.player,
    input,
    d.map,
    d.collision,
    water_world_y,
    d.camera.y
  );

  if (events.jumped) {
    audio_.TriggerSfx(audio::SfxId::kJump);
  }

  if (events.flapped_or_splashed) {
    audio_.TriggerSfx(audio::SfxId::kWingFlapSplash);
  }

  if (events.hurt) {
    audio_.TriggerSfx(audio::SfxId::kPlayerHurt);
  }

  if (events.spawn_bubble) {
    d.objects.SpawnBubble(d.player, feedback);
  }

  if (events.head_bumped_tile.has_value()) {
    d.objects.TriggerBlockAnimation(
      d.map,
      events.head_bumped_tile->tx,
      events.head_bumped_tile->ty,
      true,
      feedback
    );
  }

  if (events.stood_on_tile.has_value()) {
    d.objects.TriggerBlockAnimation(
      d.map,
      events.stood_on_tile->tx,
      events.stood_on_tile->ty,
      false,
      feedback
    );
  }

  d.objects.ResolveMovingPlatformRiding(d.player, feedback);
  d.objects.UpdateFlakeTiles(d.map, d.player, run_state_, feedback);
  d.objects.UpdateAnimatedBlocks(d.map);
  d.objects.UpdatePickups(
    d.player,
    gameplay_assets_,
    d.cereal_sprites,
    run_state_,
    feedback
  );
  d.objects.UpdateCerealBoxesAndBouncingFlakes(
    d.map,
    d.collision,
    d.player,
    gameplay_assets_,
    run_state_,
    feedback
  );
  d.objects.UpdateSpringsAndClouds(d.player, gameplay_assets_, feedback);
  d.objects.UpdateBubbles(water_world_y);
  PlayObjectFeedbackSfx(feedback);

  UpdateCamera(d.camera, d.player, d.map);
  run_state_.health = d.player.health;

  if (events.exit_door_finished) {
    return MakeResult(GameplayAction::kCompletedLevel);
  }

  if (events.death_finished) {
    --run_state_.lives;
    if (run_state_.lives <= 0) {
      run_state_.lives = 0;
      return MakeResult(GameplayAction::kGameOver);
    }

    const int spawn_x = static_cast<int>(d.area.spawns[0].WorldX());
    const int spawn_y = static_cast<int>(d.area.spawns[0].WorldY());
    ResetPlayerAt(
      d.player,
      d.player.character,
      spawn_x,
      spawn_y,
      kPlayerMinRespawnHealth
    );
    run_state_.health = d.player.health;
    d.objects.ClearTransientOnWarpOrRespawn();
    d.timer_seconds = kInitialTimerSeconds;
    d.timer_ticks = 0;
    d.timed_out = false;
    SnapCameraToPlayer(d.camera, d.player, d.map);
  }

  return {};
}

void GameplayScreen::RenderSwitchMenu(engine::Blitter& blitter) const {
  const Data& d = *data_;
  small_font_.DrawCentered(
    blitter,
    kScreenCenterX,
    kSwitchPromptY,
    strings_.switch_character_prompt
  );

  for (std::size_t i = 0; i < assets::kCharacterCount; ++i) {
    const assets::CharacterId cid = kSwitchDisplayOrder[i];
    const bool unlocked =
      (run_state_.unlocked_chars_mask & CharacterUnlockBit(cid)) != 0U;
    const assets::PccImage& portrait = unlocked
                                         ? gameplay_assets_.switch_unlocked[i]
                                         : gameplay_assets_.switch_locked[i];
    const int px = kSwitchPortraitX[i];
    const int py = kSwitchPortraitY;

    if (static_cast<int>(i) == d.switch_cursor) {
      const engine::Rect border{
        px - kSwitchHighlightPad,
        py - kSwitchHighlightPad,
        portrait.width + kSwitchHighlightPad * kHalfDivisor,
        portrait.height + kSwitchHighlightPad * kHalfDivisor,
      };
      DrawOutlineRect(
        blitter,
        border,
        kSwitchBorderThickness,
        kSwitchHighlightColor
      );
    }

    blitter.BlitOpaque(presentation::AsSurface(portrait), px, py);
  }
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
  if (d.switch_menu_open) {
    RenderSwitchMenu(blitter);
    return;
  }

  const std::optional<int> water_world_y = d.area.WaterLine();
  const int water_screen_y = water_world_y.has_value()
                               ? (*water_world_y - d.camera.y)
                               : presentation::kNoWaterLine;
  const presentation::SpriteDrawParams sprite_params{
    .water_screen_y = water_screen_y,
  };

  engine::Blitter playfield = blitter.Clipped(presentation::kPlayfieldRect);
  presentation::DrawTileMap(
    playfield,
    d.map,
    d.tiles,
    {d.camera.x, d.camera.y},
    water_world_y
  );

  // Layer 0: Doors.
  for (const DoorObject& door : d.objects.Doors()) {
    DrawWorldSprite(
      playfield,
      gameplay_assets_.doors_sprites,
      LevelObjects::DoorSpriteId(door),
      door.x,
      door.y,
      d.camera,
      sprite_params
    );
  }

  // Layer 1: Platforms, springs, clouds, boxes, pickups, bouncing flakes,
  // bubbles.
  for (const MovingPlatform& plat : d.objects.MovingPlatforms()) {
    DrawWorldSprite(
      playfield,
      gameplay_assets_.platform_sprites,
      LevelObjects::PlatformSpriteId(plat),
      PxFromFixed(plat.x_fp),
      PxFromFixed(plat.y_fp),
      d.camera,
      sprite_params
    );
  }

  for (const SpringFlower& flower : d.objects.SpringFlowers()) {
    DrawWorldSprite(
      playfield,
      gameplay_assets_.flower_sprites,
      LevelObjects::SpringFlowerSpriteId(),
      flower.x,
      flower.y + flower.compress_offset,
      d.camera,
      sprite_params
    );
  }

  for (const VanishingCloud& cloud : d.objects.VanishingClouds()) {
    if (cloud.vanished) {
      continue;
    }

    DrawWorldSprite(
      playfield,
      gameplay_assets_.cloud_sprites,
      LevelObjects::CloudSpriteId(cloud),
      cloud.x,
      cloud.y,
      d.camera,
      sprite_params
    );
  }

  for (const CerealBox& box : d.objects.CerealBoxes()) {
    if (box.broken) {
      continue;
    }

    DrawWorldSprite(
      playfield,
      gameplay_assets_.vitamin_sprites,
      LevelObjects::CerealBoxSpriteId(),
      box.x,
      box.y,
      d.camera,
      sprite_params
    );
  }

  for (const PickupItem& item : d.objects.Pickups()) {
    if (item.collected) {
      continue;
    }

    if (
      const assets::SpriteFrame* frame = LevelObjects::PickupSpriteFrame(
        item.type_id,
        gameplay_assets_,
        d.cereal_sprites
      );
      frame != nullptr
    ) {
      presentation::DrawSprite(
        playfield,
        *frame,
        item.x - d.camera.x,
        item.y - d.camera.y,
        sprite_params
      );
    }
  }

  for (const BouncingFlake& flake : d.objects.BouncingFlakes()) {
    if (flake.collected) {
      continue;
    }

    DrawWorldSprite(
      playfield,
      d.cereal_sprites,
      LevelObjects::BouncingFlakeSpriteId(flake),
      PxFromFixed(flake.x_fp),
      PxFromFixed(flake.y_fp),
      d.camera,
      sprite_params
    );
  }

  for (const WaterBubble& bubble : d.objects.Bubbles()) {
    DrawWorldSprite(
      playfield,
      gameplay_assets_.bubble_sprites,
      LevelObjects::BubbleSpriteId(bubble),
      PxFromFixed(bubble.x_fp),
      PxFromFixed(bubble.y_fp),
      d.camera,
      sprite_params
    );
  }

  // Layer 2: Player sprite.
  if (d.player.IsVisible() && !d.char_sprites.Frames().empty()) {
    const assets::SpriteFrame* frame = d.char_sprites.Find(d.player.SpriteId());
    if (frame == nullptr) {
      frame = d.char_sprites.Find(0);
    }

    if (frame == nullptr) {
      frame = &d.char_sprites.Frames().front();
    }

    presentation::DrawSprite(
      playfield,
      *frame,
      d.player.PixelX() - d.camera.x,
      d.player.PixelY() - d.camera.y,
      sprite_params
    );
  }

  // Pause / Time Out overlay banners.
  if (d.paused || d.timed_out) {
    const int box_x = kScreenCenterX - (kBannerBoxWidth / kHalfDivisor);
    const int box_y = kBannerCenterY - kBannerBoxPadY;
    playfield.FillRect(
      {box_x, box_y, kBannerBoxWidth, kBannerBoxHeight},
      kBannerBgColor
    );
    small_font_.DrawCentered(
      playfield,
      kScreenCenterX,
      kBannerCenterY,
      d.paused ? strings_.pause_banner : strings_.time_out_banner
    );
  }

  // Bottom 320x24 GAMEBAR HUD.
  const presentation::HudState hud{
    .flakes = d.objects.CollectedFlakes(),
    .keys_mask = d.objects.KeysMask(),
    .score = run_state_.score,
    .health_half_hearts = d.player.health,
    .lives = run_state_.lives,
    .timer_seconds = d.timer_seconds,
  };
  presentation::DrawHudBar(
    blitter,
    hud_assets_,
    d.char_sprites,
    hud,
    presentation::kPlayfieldHeight
  );
}

}  // namespace kellogg::game
