#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>

#include "support/original_data.h"
#include "tools/inspector/asset_inspector.h"

namespace kellogg::tools {
namespace {

TEST_CASE("AssetInspector iterates cleanly without an archive and quits") {
  InspectorConfig config;
  config.window_width = 640;
  config.window_height = 480;
  config.prompt_open_on_start = true;
  AssetInspector inspector(config);

  REQUIRE(inspector.Iterate());

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(inspector.Iterate());
}

TEST_CASE(
  "AssetInspector loads floppy archive, renders frames, and quits",
  "[original_data]"
) {
  const auto pckell_set = test_support::TryOriginalDataPath();
  if (!pckell_set.has_value()) {
    if (test_support::RequireOriginalDataEnabled()) {
      FAIL("Original PCKELL.SET not found (KELLOGG_REQUIRE_ORIGINAL_DATA=1)");
    }

    SKIP("Original PCKELL.SET not found");
  }

  InspectorConfig config;
  config.window_width = 960;
  config.window_height = 640;
  config.data_dir = pckell_set->parent_path();
  AssetInspector inspector(config);

  REQUIRE(inspector.Iterate());
  REQUIRE(inspector.Iterate());

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(inspector.Iterate());
}

}  // namespace
}  // namespace kellogg::tools
