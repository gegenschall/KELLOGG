#include "game/gameplay_screen.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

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
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_helpers.h"
#include "game/screen_navigator.h"
#include "presentation/hud_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/small_font_renderer.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"
#include "world/camera.h"
#include "world/level_world.h"
#include "world/render_queue.h"
#include "world/world_context.h"
#include "world/world_input.h"

namespace kellogg::game {
namespace {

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

constexpr std::array<world::RenderLayer, 3> kRenderLayers = {
  world::RenderLayer::kDoors,
  world::RenderLayer::kActors,
  world::RenderLayer::kPlayer,
};

struct WorldEventSfx {
  world::WorldEvent event;
  audio::SfxId sfx;
};

constexpr std::array<WorldEventSfx, 13> kWorldEventSfxMap = {{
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
      switch_booth_assets_(switch_booth_assets),
      small_font_(small_font),
      strings_(strings),
      audio_(audio),
      run_state_(run_state),
      switch_palette_(
        presentation::ToRgbaPalette(
          switch_booth_assets.switch_unlocked[0].palette
        )
      ) {}

const engine::RgbaPalette& GameplayScreen::ActivePalette() const noexcept {
  if (!data_.has_value()) {
    return empty_palette_;
  }

  if (data_->switch_menu_open) {
    return switch_palette_;
  }

  return data_->warp_nav.CurrentPalette();
}

engine::RgbaPalette GameplayScreen::Enter(int level_number) {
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
    if (run_state_.IsCharacterUnlocked(chosen)) {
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
    .collected_vitamins_mask = d.world.Inventory().vitamins_mask,
    .total_vitamins = static_cast<int>(d.world.Area().vitamin_count),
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
    d.switch_menu_open = true;
    d.switch_cursor = 0;
    for (std::size_t i = 0; i < kSwitchDisplayOrder.size(); ++i) {
      if (kSwitchDisplayOrder[i] == d.world.Player().character) {
        d.switch_cursor = static_cast<int>(i);
        break;
      }
    }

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

const assets::SpriteFrame* GameplayScreen::ResolveSpriteFrame(
  const Data& data,
  world::SpriteBankId bank,
  std::uint16_t sprite_id
) const noexcept {
  const assets::SpriteSheet* sheet = nullptr;
  switch (bank) {
    case world::SpriteBankId::kCharacter:
      sheet = &data.level_assets.character_sprites;
      break;
    case world::SpriteBankId::kCereal:
      sheet = &data.level_assets.cereal_sprites;
      break;
    case world::SpriteBankId::kDoors:
      sheet = &sprite_assets_.doors_sprites;
      break;
    case world::SpriteBankId::kVitamin:
      sheet = &sprite_assets_.vitamin_sprites;
      break;
    case world::SpriteBankId::kKeys:
      sheet = &sprite_assets_.keys_sprites;
      break;
    case world::SpriteBankId::kFlower:
      sheet = &sprite_assets_.flower_sprites;
      break;
    case world::SpriteBankId::kCloud:
      sheet = &sprite_assets_.cloud_sprites;
      break;
    case world::SpriteBankId::kPlatform:
      sheet = &sprite_assets_.platform_sprites;
      break;
    case world::SpriteBankId::kBubble:
      sheet = &sprite_assets_.bubble_sprites;
      break;
  }

  if (sheet == nullptr || sheet->Frames().empty()) {
    return nullptr;
  }

  const assets::SpriteFrame* frame = sheet->Find(sprite_id);
  if (frame == nullptr && bank == world::SpriteBankId::kCharacter) {
    frame = sheet->Find(0);
    if (frame == nullptr) {
      frame = &sheet->Frames().front();
    }
  }

  return frame;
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
    const bool unlocked = run_state_.IsCharacterUnlocked(cid);
    const assets::PccImage& portrait =
      unlocked ? switch_booth_assets_.switch_unlocked[i]
               : switch_booth_assets_.switch_locked[i];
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

  const world::CameraState& camera = d.world.Camera();
  const std::optional<int> water_world_y = d.world.WaterWorldY();
  const int water_screen_y = water_world_y.has_value()
                               ? (*water_world_y - camera.y)
                               : presentation::kNoWaterLine;

  engine::Blitter playfield = blitter.Clipped(presentation::kPlayfieldRect);
  presentation::DrawTileMap(
    playfield,
    d.world.Map(),
    d.level_assets.tiles,
    {camera.x, camera.y},
    water_world_y
  );

  world::RenderQueue queue;
  d.world.EmitSprites(queue);

  for (const world::RenderLayer layer : kRenderLayers) {
    for (const world::SpriteDrawCmd& cmd : queue.Commands()) {
      if (cmd.layer != layer) {
        continue;
      }

      const assets::SpriteFrame* frame =
        ResolveSpriteFrame(d, cmd.bank, cmd.sprite_id);
      if (frame == nullptr) {
        continue;
      }

      const presentation::SpriteDrawParams params{
        .water_screen_y = water_screen_y,
        .white_flash = cmd.white_flash,
      };
      presentation::DrawSprite(
        playfield,
        *frame,
        cmd.world_x - camera.x,
        cmd.world_y - camera.y,
        params
      );
    }
  }

  // Pause / Time Out overlay banners.
  if (d.paused || d.world.TimedOut()) {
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
  const world::LevelInventory& inv = d.world.Inventory();
  const presentation::HudState hud{
    .flakes = inv.collected_flakes,
    .keys_mask = inv.keys_mask,
    .score = run_state_.score,
    .health_half_hearts = d.world.Player().health,
    .lives = run_state_.lives,
    .timer_seconds = d.world.TimerSeconds(),
  };
  presentation::DrawHudBar(
    blitter,
    hud_assets_,
    d.level_assets.character_sprites,
    hud,
    presentation::kPlayfieldHeight
  );
}

}  // namespace kellogg::game
