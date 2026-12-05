#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>
#include <filesystem>

#include "tools/inspector/asset_inspector.h"

namespace kellogg::tools {
namespace {

TEST_CASE("AssetInspector loads floppy archive, renders frames, and quits") {
  InspectorConfig config;
  config.window_width = 960;
  config.window_height = 640;
  config.data_dir = std::filesystem::path(KELLOGG_ORIGINAL_DIR);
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
