#include "platform/application.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "platform/audio_output.h"

namespace kellogg::platform {
namespace {

TEST_CASE("Application requires a non-empty render_frame callback") {
  const ApplicationConfig config;
  REQUIRE_THROWS_AS(
    Application(config, HostCallbacks{}),
    std::invalid_argument
  );
}

TEST_CASE(
  "Application drives HostCallbacks, presents frames, and stops on quit"
) {
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  engine::RgbaPalette pal{};
  int render_calls = 0;

  ApplicationConfig config;
  config.title = "Kellogg Test";
  config.window_width = 320;
  config.window_height = 200;

  HostCallbacks callbacks{
    .tick = [](const engine::InputState&) {},
    .render_frame = [&]() -> FrameView {
      ++render_calls;
      return {.framebuffer = &fb, .palette = &pal};
    },
    .should_quit = []() { return false; },
    .on_pause_changed = {},
  };

  Application app(config, callbacks);
  REQUIRE(app.Iterate());
  REQUIRE(render_calls >= 1);

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(app.Iterate());
}

TEST_CASE("Application routes keyboard input and honors should_quit") {
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  engine::RgbaPalette pal{};
  bool saw_back = false;

  ApplicationConfig config;
  config.title = "Kellogg Input Test";
  config.window_width = 320;
  config.window_height = 200;

  HostCallbacks callbacks{
    .tick =
      [&](const engine::InputState& input) {
        if (input.back_pressed) {
          saw_back = true;
        }
      },
    .render_frame = [&]() -> FrameView {
      return {.framebuffer = &fb, .palette = &pal};
    },
    .should_quit = [&]() { return saw_back; },
    .on_pause_changed = {},
  };

  Application app(config, callbacks);

  SDL_Event esc_event{};
  esc_event.type = SDL_EVENT_KEY_DOWN;
  esc_event.key.scancode = SDL_SCANCODE_ESCAPE;
  REQUIRE(SDL_PushEvent(&esc_event));

  // Iterate until a tick processes the queued Escape event and triggers quit.
  bool still_running = true;
  for (int attempt = 0; attempt < 20 && still_running; ++attempt) {
    still_running = app.Iterate();
  }

  REQUIRE(saw_back);
  REQUIRE_FALSE(still_running);
}

TEST_CASE(
  "Application handles focus pause/resume, display lock, and device reset"
) {
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  engine::RgbaPalette pal{};
  int render_calls = 0;
  bool last_paused = true;
  int pause_notifications = 0;

  ApplicationConfig config;
  config.title = "Kellogg Lifecycle Test";
  config.window_width = 320;
  config.window_height = 200;
  config.lock_to_display_refresh = true;

  HostCallbacks callbacks{
    .tick = [](const engine::InputState&) {},
    .render_frame = [&]() -> FrameView {
      ++render_calls;
      return {.framebuffer = &fb, .palette = &pal};
    },
    .should_quit = []() { return false; },
    .on_pause_changed =
      [&](bool paused) {
        last_paused = paused;
        ++pause_notifications;
      },
  };

  Application app(config, callbacks);
  REQUIRE(app.Iterate());
  REQUIRE(app.TickCount() == 1U);
  REQUIRE_FALSE(last_paused);
  REQUIRE(pause_notifications == 1);

  // Focus loss pauses simulation and fires on_pause_changed(true).
  SDL_Event focus_lost{};
  focus_lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  REQUIRE(SDL_PushEvent(&focus_lost));
  REQUIRE(app.Iterate());
  REQUIRE(last_paused);
  REQUIRE(app.TickCount() == 1U);

  // Focus regained resumes ticks and fires on_pause_changed(false).
  SDL_Event focus_gained{};
  focus_gained.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
  REQUIRE(SDL_PushEvent(&focus_gained));
  REQUIRE(app.Iterate());
  REQUIRE_FALSE(last_paused);
  REQUIRE(app.TickCount() == 2U);

  // Render device reset recreates the streaming texture cleanly on next frame.
  const int renders_before_reset = render_calls;
  SDL_Event reset_event{};
  reset_event.type = SDL_EVENT_RENDER_DEVICE_RESET;
  REQUIRE(SDL_PushEvent(&reset_event));
  REQUIRE(app.Iterate());
  REQUIRE(render_calls > renders_before_reset);
}

TEST_CASE(
  "AudioOutput opens dummy playback stream and reports errors cleanly"
) {
  SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
  {
    AudioOutput output(
      [](std::span<std::int16_t> pcm) {
        std::fill(pcm.begin(), pcm.end(), std::int16_t{0});
      },
      kDefaultAudioSampleRate,
      /*start_paused=*/true
    );

    REQUIRE(output.IsOpen());
    REQUIRE(output.LastError().empty());
    REQUIRE(output.SampleRate() == kDefaultAudioSampleRate);
    output.SetPaused(false);
    output.SetPaused(true);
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
