#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tile_bank.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "presentation/font_renderer.h"
#include "presentation/hud_renderer.h"
#include "presentation/large_font_renderer.h"
#include "presentation/palette.h"
#include "presentation/screen_layout.h"
#include "presentation/small_font_renderer.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"
#include "presentation/tile_map_renderer.h"

namespace kellogg::presentation {
namespace {

const assets::FloppyArchive& OriginalArchive() {
  static const assets::FloppyArchive archive =
    assets::FloppyArchive::LoadFromFile(
      std::filesystem::path(KELLOGG_ORIGINAL_DIR) / "PCKELL.SET"
    );
  return archive;
}

TEST_CASE("Title screen asset stitches KELL256A..D into 320x480 and blits") {
  const assets::PccImage title = assets::LoadTitleScreen(OriginalArchive());
  REQUIRE(title.width == assets::kTitleScreenWidth);
  REQUIRE(title.height == assets::kTitleScreenHeight);

  engine::Framebuffer fb(title.width, title.height);
  engine::Blitter blitter(fb);
  blitter.BlitOpaque(AsSurface(title), 0, 0);

  REQUIRE(fb.Pixels().size() == 320U * 480U);
  const auto nonzero =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(nonzero > 50000);

  std::vector<std::uint32_t> rgba(fb.Pixels().size());
  fb.ResolveAbgr8888(ToRgbaPalette(title.palette), rgba);
  REQUIRE(rgba[0] != 0U);
}

TEST_CASE("W1L1 renders tilemap water split, Tony sprite, and HUD bar") {
  const auto& archive = OriginalArchive();
  const auto map = assets::DecodeMap(archive.Require("W1L1.MAP"));
  const auto area =
    assets::DecodeArea(archive.Require("W1L1.ARE"), map.width, map.height);
  auto bank = assets::TileBank::LoadForLevel(
    archive,
    assets::WorldId::kWorld1,
    assets::CharacterId::kTony
  );
  REQUIRE(bank.HasSlot(0));
  REQUIRE(bank.HasSlot(assets::TileBank::kCerealBaseSlot));
  REQUIRE(bank.HasSlot(assets::TileBank::kAnimatedBaseSlot));
  REQUIRE_FALSE(bank.HasSlot(assets::TileBank::kSnakeBaseSlot));

  // Verify mid-level character collectible reload keeps world tiles intact.
  bank.LoadCharacterCollectibles(
    archive,
    assets::WorldId::kWorld1,
    assets::CharacterId::kSmacks
  );
  REQUIRE(bank.HasSlot(0));
  REQUIRE(bank.HasSlot(assets::TileBank::kCerealBaseSlot));

  const auto hud_assets = assets::LoadHudAssets(archive);
  const auto tony_srb =
    assets::LoadCharacterSprites(archive, assets::CharacterId::kTony);
  const auto palette = ToRgbaPalette(
    assets::LoadWorldGameplayPalette(
      archive,
      assets::WorldId::kWorld1,
      assets::CharacterId::kTony
    )
  );

  const int cam_y = static_cast<int>(area.water_y) - 80;
  engine::Framebuffer fb(kScreenWidth, kScreenHeight);
  engine::Blitter playfield(fb, kPlayfieldRect);
  DrawTileMap(
    playfield,
    map,
    bank,
    {.x = 0, .y = cam_y},
    static_cast<int>(area.water_y)
  );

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
  for (int y = 80; y < kPlayfieldHeight; ++y) {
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
  engine::Blitter hud_blitter(fb, kHudRect);
  DrawHudBar(hud_blitter, hud_assets, tony_srb, hud);
  const std::size_t hud_offset =
    static_cast<std::size_t>(kPlayfieldHeight * fb.Width());
  const auto hud_nonzero = std::count_if(
    pixels.begin() + static_cast<std::ptrdiff_t>(hud_offset),
    pixels.end(),
    [](std::uint8_t px) { return px != 0; }
  );
  REQUIRE(hud_nonzero > 2000);

  std::vector<std::uint32_t> rgba(pixels.size());
  fb.ResolveAbgr8888(palette, rgba);
  REQUIRE(rgba.size() == 320U * 200U);
}

TEST_CASE("SmallFontRenderer and LargeFontRenderer implement FontRenderer") {
  const auto& archive = OriginalArchive();
  const SmallFontRenderer small_impl(assets::LoadSmallFontAssets(archive));
  const LargeFontRenderer large_impl(assets::LoadLargeFontAssets(archive));

  const FontRenderer& small_font = small_impl;
  const FontRenderer& large_font = large_impl;

  REQUIRE(small_font.GlyphHeight() == SmallFontRenderer::kGlyphHeight);
  REQUIRE(large_font.GlyphHeight() == LargeFontRenderer::kGlyphHeight);

  engine::Framebuffer fb(320, 200);
  engine::Blitter blitter(fb);

  fb.Clear(0);
  REQUIRE(small_font.MeasureWidth("ÄÖÜß 123!") == 9 * 9);
  small_font.DrawCentered(blitter, 160, 8, "HALLO ÄÖÜß 123!");
  const auto small_drawn =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(small_drawn > 100);

  fb.Clear(0);
  REQUIRE(large_font.MeasureWidth("START") == 5 * 16);
  large_font.DrawCentered(blitter, 160, 40, "START");
  const auto large_drawn =
    std::count_if(fb.Pixels().begin(), fb.Pixels().end(), [](std::uint8_t px) {
      return px != 0;
    });
  REQUIRE(large_drawn > 400);
}

}  // namespace
}  // namespace kellogg::presentation
