#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/game_ids.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"
#include "assets/zip_implode.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/palette_fader.h"
#include "presentation/font_renderer.h"
#include "presentation/hud_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"
#include "presentation/tile_map_renderer.h"
#include "presentation/water_line.h"
#include "support/original_data.h"

namespace kellogg::presentation {
namespace {

TEST_CASE(
  "SplitAtWaterLine and DrawTileMap handle offset views without water"
) {
  const engine::Rect view{.x = 0, .y = 20, .width = 32, .height = 16};
  const WaterSplit dry = SplitAtWaterLine(view, kNoWaterLine);
  REQUIRE(dry.above.height == 16);
  REQUIRE(dry.below.Empty());

  const WaterSplit mid = SplitAtWaterLine(view, 26);
  REQUIRE(mid.above.y == 20);
  REQUIRE(mid.above.height == 6);
  REQUIRE(mid.below.y == 26);
  REQUIRE(mid.below.height == 10);

  // Positive view.y with std::nullopt water_world_y must not overflow.
  engine::Framebuffer fb(32, 48);
  engine::Blitter sub(fb, view);
  assets::TileMap map;
  map.width = 2;
  map.height = 1;
  map.tiles = {0U, 0U};
  assets::TileBank empty_bank;
  DrawTileMap(sub, map, empty_bank, {.x = 0, .y = 0}, std::nullopt);
  REQUIRE(fb.Pixels()[20U * 32U] == kBackgroundIndex);

  // Synthetic TileBank without FloppyArchive renders above/below water split.
  assets::Tile solid_tile{};
  solid_tile.pixels.fill(
    0x95U
  );  // high bit set -> masked above water, kept below
  const std::vector<assets::Tile> world_tiles = {solid_tile};

  assets::TileBank synthetic_bank;
  synthetic_bank.SetWorldTiles(world_tiles, {});
  REQUIRE(synthetic_bank.At(0U) != nullptr);

  engine::Framebuffer water_fb(16, 16);
  engine::Blitter water_blitter(water_fb);
  assets::TileMap single_map;
  single_map.width = 1;
  single_map.height = 1;
  single_map.tiles = {0U};
  DrawTileMap(water_blitter, single_map, synthetic_bank, {.x = 0, .y = 0}, 8);
  REQUIRE(water_fb.Pixels()[0U] == 0x15U);
  REQUIRE(water_fb.Pixels()[8U * 16U] == 0x95U);

  // GameplayPlayfieldFadeMask sets 0..63 and 128..191 and preserves HUD bands.
  const engine::PaletteMask mask = GameplayPlayfieldFadeMask();
  REQUIRE(mask.test(0U));
  REQUIRE(mask.test(63U));
  REQUIRE_FALSE(mask.test(64U));
  REQUIRE_FALSE(mask.test(127U));
  REQUIRE(mask.test(128U));
  REQUIRE(mask.test(191U));
  REQUIRE_FALSE(mask.test(192U));
  REQUIRE_FALSE(mask.test(255U));
}

TEST_CASE(
  "Title screen asset stitches KELL256A..D into 320x480 and blits",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const std::array<assets::PccImage, assets::kPccQuadrantCount> quadrants{
    archive.Decode("KELL256A.PCC", assets::DecodePcc),
    archive.Decode("KELL256B.PCC", assets::DecodePcc),
    archive.Decode("KELL256C.PCC", assets::DecodePcc),
    archive.Decode("KELL256D.PCC", assets::DecodePcc),
  };
  const assets::PccImage title = assets::StitchPccQuadrants(quadrants);
  REQUIRE(title.width == 320);
  REQUIRE(title.height == 480);

  engine::Framebuffer fb(title.width, title.height);
  engine::Blitter blitter(fb);
  blitter.BlitOpaque(AsSurface(title), 0, 0);

  REQUIRE(fb.Pixels().size() == 320U * 480U);
  const auto nonzero =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(nonzero > 50000);
  REQUIRE(assets::ComputeCrc32(fb.Pixels()) == 0x23539199U);

  std::vector<std::uint32_t> rgba(fb.Pixels().size());
  fb.ResolveAbgr8888(ToRgbaPalette(title.palette), rgba);
  REQUIRE(rgba[0] != 0U);
}

TEST_CASE(
  "W1L1 renders tilemap water split, Tony sprite, and HUD bar",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const auto map = assets::DecodeMap(archive.Require("W1L1.MAP"));
  const auto area =
    assets::DecodeArea(archive.Require("W1L1.ARE"), map.width, map.height);
  auto bank = assets::LoadTileBankForLevel(
    archive,
    assets::WorldId::kWorld1,
    assets::CharacterId::kTony
  );
  REQUIRE(bank.At(0) != nullptr);
  REQUIRE(bank.At(assets::TileBank::kCerealBaseSlot) != nullptr);
  REQUIRE(bank.At(assets::TileBank::kAnimatedBaseSlot) != nullptr);
  REQUIRE(bank.At(assets::TileBank::kSnakeBaseSlot) == nullptr);

  // Verify mid-level character collectible reload keeps world tiles intact.
  assets::LoadTileBankCharacterCollectibles(
    bank,
    archive,
    assets::WorldId::kWorld1,
    assets::CharacterId::kSmacks
  );
  REQUIRE(bank.At(0) != nullptr);
  REQUIRE(bank.At(assets::TileBank::kCerealBaseSlot) != nullptr);

  const auto hud_bar = archive.Decode("GAMEBAR.PCC", assets::DecodePcc);
  const auto hud_sprites = archive.Decode("GAMEBAR.SRB", assets::DecodeSrb);
  const auto tony_srb = archive.Decode(
    assets::CharacterSpec(assets::CharacterId::kTony).srb_file,
    assets::DecodeSrb
  );
  const auto palette = ToRgbaPalette(
    assets::LoadWorldGameplayPalette(
      archive,
      assets::WorldId::kWorld1,
      assets::CharacterId::kTony
    )
  );

  const int cam_y = static_cast<int>(area.water_y) - 80;
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  engine::Blitter playfield(fb, kPlayfieldRect);
  DrawTileMap(playfield, map, bank, {.x = 0, .y = cam_y}, area.WaterLine());

  const auto pixels = fb.Pixels();
  bool any_above_high_bit = false;
  for (int y = 0; y < 80; ++y) {
    for (int x = 0; x < fb.Width(); ++x) {
      if (
        (pixels[static_cast<std::size_t>(y * fb.Width() + x)] & 0x80U) != 0U
      ) {
        any_above_high_bit = true;
      }
    }
  }
  REQUIRE_FALSE(any_above_high_bit);

  int underwater_high_bit_count = 0;
  for (int y = 80; y < engine::kPlayfieldHeight; ++y) {
    for (int x = 0; x < fb.Width(); ++x) {
      if (
        (pixels[static_cast<std::size_t>(y * fb.Width() + x)] & 0x80U) != 0U
      ) {
        ++underwater_high_bit_count;
      }
    }
  }
  REQUIRE(underwater_high_bit_count > 1000);

  const auto* tony = tony_srb.Find(0x000AU);
  REQUIRE(tony != nullptr);
  REQUIRE(tony_srb.Find(0x03FFU) == nullptr);

  DrawSprite(playfield, *tony, 100, 70, {.white_flash = true});
  const auto flash_pixels =
    std::count(pixels.begin(), pixels.end(), std::uint8_t{127});
  REQUIRE(flash_pixels > 100);

  const HudState hud{
    .flakes = 42,
    .keys_mask = 0x05,
    .score = 123456,
    .health_half_hearts = 9,
    .lives = 4,
    .timer_seconds = 185,
  };
  const engine::Rect hud_rect{
    .x = 0,
    .y = engine::kPlayfieldHeight,
    .width = engine::kLogicalWidth,
    .height = kHudHeight,
  };
  engine::Blitter hud_blitter(fb, hud_rect);
  DrawHudBar(hud_blitter, hud_bar, hud_sprites, tony_srb, hud);
  const std::size_t hud_offset =
    static_cast<std::size_t>(engine::kPlayfieldHeight * fb.Width());
  const auto hud_nonzero = std::count_if(
    pixels.begin() + static_cast<std::ptrdiff_t>(hud_offset),
    pixels.end(),
    [](std::uint8_t px) { return px != 0; }
  );
  REQUIRE(hud_nonzero > 2000);
  REQUIRE(assets::ComputeCrc32(fb.Pixels()) == 0x6040A3D2U);

  std::vector<std::uint32_t> rgba(pixels.size());
  fb.ResolveAbgr8888(palette, rgba);
  REQUIRE(rgba.size() == 320U * 200U);
}

TEST_CASE(
  "Small and large font renderers measure and render text",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const BitmapFont small_font = MakeSmallFont(
    archive.Decode("FON_1.PCC", assets::DecodePcc),
    archive.Decode("FON_1B.PCC", assets::DecodePcc)
  );
  const BitmapFont large_font =
    MakeLargeFont(archive.Decode("FON_2.PCC", assets::DecodePcc));

  engine::Framebuffer fb(320, 200);
  engine::Blitter blitter(fb);

  fb.Clear(0);
  REQUIRE(MeasureTextWidth(small_font, "ÄÖÜß 123!") == 9 * 9);
  DrawText(
    blitter,
    small_font,
    160,
    8,
    "HALLO ÄÖÜß 123!",
    {.align = TextAlign::kCenter}
  );
  const auto small_drawn =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(small_drawn > 100);
  REQUIRE(assets::ComputeCrc32(fb.Pixels()) == 0x57C4D79FU);

  // Explicit advance parameter renders without copying the font.
  fb.Clear(0);
  REQUIRE(MeasureTextWidth(small_font, "HALLO", 8) == 5 * 8);
  DrawText(blitter, small_font, 10, 8, "HALLO", {.advance = 8});
  const auto compact_drawn =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(compact_drawn > 20);
  REQUIRE(assets::ComputeCrc32(fb.Pixels()) == 0x7C97A29DU);

  fb.Clear(0);
  REQUIRE(MeasureTextWidth(large_font, "START") == 5 * 16);
  DrawText(
    blitter,
    large_font,
    160,
    40,
    "START",
    {.align = TextAlign::kCenter}
  );
  const auto large_drawn =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(large_drawn > 400);
  REQUIRE(assets::ComputeCrc32(fb.Pixels()) == 0xCBDFD233U);
}

}  // namespace
}  // namespace kellogg::presentation
