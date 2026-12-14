#include "game/screens/gameplay_renderer.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/level_loader.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "game/screens/screen_helpers.h"
#include "presentation/font_renderer.h"
#include "presentation/hud_renderer.h"
#include "presentation/screen_layout.h"
#include "presentation/sprite_renderer.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"
#include "world/camera.h"
#include "world/render_queue.h"
#include "world/world_context.h"

namespace kellogg::game {
namespace {

constexpr int kHalfDivisor = 2;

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

constexpr auto kEnemySpriteFiles = std::to_array<std::string_view>({
  "A.SRB",
  "B.SRB",
  "C.SRB",
  "D.SRB",
  "E.SRB",
  "F.SRB",
  "G.SRB",
  "H.SRB",
  "I.SRB",
  "J.SRB",
  "K.SRB",
  "L.SRB",
  "N.SRB",
  "O.SRB",
});

assets::SpriteSheet LoadEnemySprites(const assets::FloppyArchive& archive) {
  std::vector<assets::SpriteSheet> sheets;
  sheets.reserve(kEnemySpriteFiles.size());
  for (const std::string_view file : kEnemySpriteFiles) {
    sheets.push_back(archive.Decode(file, assets::DecodeSrb));
  }

  return assets::MergeSpriteSheets(sheets);
}

const assets::SpriteFrame* ResolveSpriteFrame(
  const assets::LevelAssets& level_assets,
  const GameplaySpriteAssets& sprite_assets,
  world::SpriteBankId bank,
  std::uint16_t sprite_id
) noexcept {
  const assets::SpriteSheet* sheet = nullptr;
  switch (bank) {
    case world::SpriteBankId::kCharacter:
      sheet = &level_assets.character_sprites;
      break;
    case world::SpriteBankId::kCereal:
      sheet = &level_assets.cereal_sprites;
      break;
    case world::SpriteBankId::kDoors:
      sheet = &sprite_assets.doors_sprites;
      break;
    case world::SpriteBankId::kVitamin:
      sheet = &sprite_assets.vitamin_sprites;
      break;
    case world::SpriteBankId::kKeys:
      sheet = &sprite_assets.keys_sprites;
      break;
    case world::SpriteBankId::kFlower:
      sheet = &sprite_assets.flower_sprites;
      break;
    case world::SpriteBankId::kCloud:
      sheet = &sprite_assets.cloud_sprites;
      break;
    case world::SpriteBankId::kPlatform:
      sheet = &sprite_assets.platform_sprites;
      break;
    case world::SpriteBankId::kEnemies:
      sheet = &sprite_assets.enemy_sprites;
      break;
    case world::SpriteBankId::kBoss:
      sheet = &level_assets.boss_sprites;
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

void DrawPlayfieldSprites(
  engine::Blitter& playfield,
  const GameplayRenderView& view,
  const world::CameraState& camera,
  int water_screen_y
) {
  std::vector<world::SpriteDrawCmd> queue;
  view.world.EmitSprites(queue);

  for (const world::RenderLayer layer : kRenderLayers) {
    for (const world::SpriteDrawCmd& cmd : queue) {
      if (cmd.layer != layer) {
        continue;
      }

      const assets::SpriteFrame* frame = ResolveSpriteFrame(
        view.level_assets,
        view.sprite_assets,
        cmd.bank,
        cmd.sprite_id
      );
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
}

void DrawOverlayBanner(
  engine::Blitter& playfield,
  const GameplayRenderView& view
) noexcept {
  if (!view.paused && !view.world.TimedOut()) {
    return;
  }

  const int box_x = kScreenCenterX - (kBannerBoxWidth / kHalfDivisor);
  const int box_y = kBannerCenterY - kBannerBoxPadY;
  playfield.FillRect(
    {box_x, box_y, kBannerBoxWidth, kBannerBoxHeight},
    kBannerBgColor
  );
  presentation::DrawText(
    playfield,
    view.small_font,
    kScreenCenterX,
    kBannerCenterY,
    view.paused ? view.strings.pause_banner : view.strings.time_out_banner,
    {.align = presentation::TextAlign::kCenter}
  );
}

void DrawHud(
  engine::Blitter& blitter,
  const GameplayRenderView& view
) noexcept {
  const world::LevelInventory& inv = view.world.Inventory();
  const presentation::HudState hud{
    .flakes = inv.collected_flakes,
    .keys_mask = inv.keys_mask,
    .score = view.run_state.score,
    .health_half_hearts = view.displayed_health_half_hearts,
    .lives = view.run_state.lives,
    .timer_seconds = view.world.TimerSeconds(),
  };
  presentation::DrawHudBar(
    blitter,
    view.hud_bar,
    view.hud_sprites,
    view.level_assets.character_sprites,
    hud
  );
}

}  // namespace

GameplaySpriteAssets LoadGameplaySpriteAssets(
  const assets::FloppyArchive& archive
) {
  return {
    .doors_sprites = archive.Decode("DOORS.SRB", assets::DecodeSrb),
    .vitamin_sprites = archive.Decode("VITAMIN.SRB", assets::DecodeSrb),
    .keys_sprites = archive.Decode("KEYS.SRB", assets::DecodeSrb),
    .flower_sprites = archive.Decode("BLUME.SRB", assets::DecodeSrb),
    .cloud_sprites = archive.Decode("WOLKE.SRB", assets::DecodeSrb),
    .platform_sprites = archive.Decode("PLATFW1.SRB", assets::DecodeSrb),
    .enemy_sprites = LoadEnemySprites(archive),
  };
}

void RenderGameplay(engine::Blitter& blitter, const GameplayRenderView& view) {
  const world::CameraState& camera = view.world.Camera();
  const std::optional<int> water_world_y = view.world.WaterWorldY();
  const int water_screen_y = water_world_y.has_value()
                               ? (*water_world_y - camera.y)
                               : presentation::kNoWaterLine;

  engine::Blitter playfield = blitter.Clipped(presentation::kPlayfieldRect);
  presentation::DrawTileMap(
    playfield,
    view.world.Map(),
    view.level_assets.tiles,
    {camera.x, camera.y},
    water_world_y
  );

  DrawPlayfieldSprites(playfield, view, camera, water_screen_y);
  DrawOverlayBanner(playfield, view);
  DrawHud(blitter, view);
}

}  // namespace kellogg::game
