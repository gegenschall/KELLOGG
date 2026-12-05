#include "platform/application.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <span>
#include <string_view>

#include "platform/audio_output.h"
#include "support/original_data.h"

namespace kellogg::platform {
namespace {

TEST_CASE("Application iterates cleanly and stops on SDL_EVENT_QUIT") {
  ApplicationConfig config;
  config.title = "Kellogg Test";
  config.window_width = 320;
  config.window_height = 200;
  Application app(config);

  REQUIRE_FALSE(app.HasArchive());
  REQUIRE(app.Iterate());

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(app.Iterate());
}

TEST_CASE("Application stops on Escape key down") {
  ApplicationConfig config;
  config.title = "Kellogg Escape Test";
  config.window_width = 320;
  config.window_height = 200;
  Application app(config);

  SDL_Event esc_event{};
  esc_event.type = SDL_EVENT_KEY_DOWN;
  esc_event.key.scancode = SDL_SCANCODE_ESCAPE;
  REQUIRE(SDL_PushEvent(&esc_event));
  REQUIRE_FALSE(app.Iterate());
}

TEST_CASE(
  "Application loads floppy archive and iterates cleanly",
  "[original_data]"
) {
  const auto pckell_set = test_support::TryOriginalDataPath();
  if (!pckell_set.has_value()) {
    if (test_support::RequireOriginalDataEnabled()) {
      FAIL("Original PCKELL.SET not found (KELLOGG_REQUIRE_ORIGINAL_DATA=1)");
    }

    SKIP("Original PCKELL.SET not found");
  }

  ApplicationConfig config;
  config.title = "Kellogg Data Test";
  config.window_width = 640;
  config.window_height = 400;
  config.data_dir = pckell_set->parent_path();
  Application app(config);

  REQUIRE(app.HasArchive());
  REQUIRE(app.Iterate());

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(app.Iterate());
}

TEST_CASE(
  "AudioOutput opens dummy playback stream and reports errors cleanly"
) {
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  {
    AudioOutput output([](std::span<std::int16_t> pcm) {
      std::fill(pcm.begin(), pcm.end(), std::int16_t{0});
    });

    REQUIRE(output.IsOpen());
    REQUIRE(output.LastError().empty());
    REQUIRE(output.SampleRate() == kDefaultAudioSampleRate);
    const char* driver = SDL_GetCurrentAudioDriver();
    REQUIRE(driver != nullptr);
    REQUIRE(std::string_view(driver) == "dummy");
  }

  const AudioOutput empty_cb(nullptr);
  REQUIRE_FALSE(empty_cb.IsOpen());
  REQUIRE_FALSE(empty_cb.LastError().empty());
}

}  // namespace
}  // namespace kellogg::platform
