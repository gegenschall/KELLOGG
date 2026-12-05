#include "engine/framebuffer.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/blitter.h"
#include "engine/palette_fader.h"
#include "engine/viewport.h"

namespace kellogg::engine {
namespace {

TEST_CASE(
  "Framebuffer resolves ABGR8888 and Blitter handles clip & transforms"
) {
  Framebuffer fb(8, 6);
  fb.Clear(3);
  REQUIRE(fb.Pixels()[0] == 3);

  Blitter blitter(fb);
  blitter.Plot(-1, 0, 9);
  blitter.Plot(8, 0, 9);
  blitter.Plot(2, 1, 7);
  REQUIRE(fb.Pixels()[1 * 8 + 2] == 7);

  blitter.FillRect({6, 4, 5, 5}, 11);
  REQUIRE(fb.Pixels()[4 * 8 + 6] == 11);
  REQUIRE(fb.Pixels()[5 * 8 + 7] == 11);
  REQUIRE(fb.Pixels()[4 * 8 + 5] == 3);

  const std::array<std::uint8_t, 4> sprite = {1, 255, 255, 2};
  blitter.BlitTransparent({sprite, 2, 2}, 0, 0, 255);
  REQUIRE(fb.Pixels()[0] == 1);
  REQUIRE(fb.Pixels()[1] == 3);
  REQUIRE(fb.Pixels()[8] == 3);
  REQUIRE(fb.Pixels()[9] == 2);

  // Sub-rect opaque blit with custom clip rectangle and Clipped() narrowing.
  const std::array<std::uint8_t, 9> sheet =
    {10, 11, 12, 20, 21, 22, 30, 31, 32};
  Blitter clipped = blitter.Clipped({3, 2, 2, 1});
  clipped.BlitOpaque({sheet, 3, 3}, {1, 1, 2, 2}, 3, 2);
  REQUIRE(fb.Pixels()[2 * 8 + 3] == 21);
  REQUIRE(fb.Pixels()[2 * 8 + 4] == 22);
  REQUIRE(fb.Pixels()[3 * 8 + 3] == 3);

  // Opaque masked blit (e.g. stripping high bit on tiles above water).
  const std::array<std::uint8_t, 2> raw_tile = {0x90U, 0xA5U};
  blitter.BlitOpaqueMasked({raw_tile, 2, 1}, {0, 0, 2, 1}, 0, 5, 0x7FU, 0);
  REQUIRE(fb.Pixels()[5 * 8 + 0] == 0x10U);
  REQUIRE(fb.Pixels()[5 * 8 + 1] == 0x25U);

  // Masked blit (sets underwater high bit) & solid silhouette blit.
  blitter.BlitMasked({sprite, 2, 2}, {0, 0, 2, 2}, 4, 0, 255, 0x7FU, 0x80U);
  REQUIRE(fb.Pixels()[4] == 0x81U);
  REQUIRE(fb.Pixels()[13] == 0x82U);

  blitter.BlitSilhouette({sprite, 2, 2}, {0, 0, 2, 2}, 6, 0, 255, 127);
  REQUIRE(fb.Pixels()[6] == 127);
  REQUIRE(fb.Pixels()[7] == 3);
  REQUIRE(fb.Pixels()[15] == 127);

  RgbaPalette pal{};
  pal[1] = {0x11, 0x22, 0x33, 0xFF};
  pal[3] = {0xAA, 0xBB, 0xCC, 0xFF};
  std::vector<std::uint32_t> rgba(
    static_cast<std::size_t>(fb.Width() * fb.Height())
  );
  fb.ResolveAbgr8888(pal, rgba);
  REQUIRE(rgba[0] == 0xFF332211U);
  REQUIRE(rgba[1] == 0xFFCCBBAAU);
}

TEST_CASE("FitViewport preserves aspect ratio for fit and integer scaling") {
  const auto fit_wide = FitViewport(320, 200, 1920, 1080, ScaleMode::kFit);
  REQUIRE(fit_wide.height == 1080);
  REQUIRE(fit_wide.width == 1728);
  REQUIRE(fit_wide.x == 96);
  REQUIRE(fit_wide.y == 0);

  const auto int_wide = FitViewport(320, 200, 1920, 1080, ScaleMode::kInteger);
  REQUIRE(int_wide.width == 1600);
  REQUIRE(int_wide.height == 1000);
  REQUIRE(int_wide.x == 160);
  REQUIRE(int_wide.y == 40);

  const auto fit_tall = FitViewport(320, 480, 960, 600, ScaleMode::kFit);
  REQUIRE(fit_tall.height == 600);
  REQUIRE(fit_tall.width == 400);
  REQUIRE(fit_tall.x == 280);
  REQUIRE(fit_tall.y == 0);

  const auto crt_fit = FitAspectViewport(kCrtAspectRatio, 1920, 1080);
  REQUIRE(crt_fit.width == 1440);
  REQUIRE(crt_fit.height == 1080);
  REQUIRE(crt_fit.x == 240);
  REQUIRE(crt_fit.y == 0);

  const auto crt_exact = FitAspectViewport(kCrtAspectRatio, 960, 720);
  REQUIRE(crt_exact.width == 960);
  REQUIRE(crt_exact.height == 720);
  REQUIRE(crt_exact.x == 0);
  REQUIRE(crt_exact.y == 0);
}

TEST_CASE("PaletteFader interpolates full and masked fade-outs") {
  RgbaPalette initial{};
  for (std::size_t i = 0; i < initial.size(); ++i) {
    initial[i] = {100, 120, 140, 255};
  }

  PaletteMask mask;
  for (std::size_t i = 0; i < 64U; ++i) {
    mask.set(i);
  }

  for (std::size_t i = 128U; i < 192U; ++i) {
    mask.set(i);
  }

  PaletteFader fader;
  fader.SetImmediate(initial);
  REQUIRE_FALSE(fader.Active());

  fader.StartFadeOut(4, mask);
  REQUIRE(fader.Active());

  REQUIRE(fader.Step());
  REQUIRE(fader.Step());
  REQUIRE(fader.Current()[10].r == 50);
  REQUIRE(fader.Current()[140].g == 60);
  REQUIRE(fader.Current()[100].r == 100);
  REQUIRE(fader.Current()[70].b == 140);

  REQUIRE(fader.Step());
  REQUIRE(fader.Step());
  REQUIRE_FALSE(fader.Active());
  REQUIRE(fader.Current()[0].r == 0);
  REQUIRE(fader.Current()[150].b == 0);
  REQUIRE(fader.Current()[100].r == 100);
  REQUIRE(fader.Current()[200].g == 120);

  // Full fade-out zeroes every entry.
  fader.SetImmediate(initial);
  fader.StartFadeOut(2);
  REQUIRE(fader.Step());
  REQUIRE(fader.Step());
  REQUIRE_FALSE(fader.Active());
  REQUIRE(fader.Current()[100].r == 0);
  REQUIRE(fader.Current()[200].g == 0);
}

}  // namespace
}  // namespace kellogg::engine
