#include "platform/application.h"

#include <SDL3/SDL.h>

#include <catch2/catch_test_macros.hpp>

namespace kellogg::platform {
namespace {

TEST_CASE("Application iterates cleanly and stops on SDL_EVENT_QUIT") {
  Application app(
    {
      .title = "Kellogg Test",
      .window_width = 320,
      .window_height = 200,
    }
  );

  REQUIRE(app.Iterate());

  SDL_Event quit_event{};
  quit_event.type = SDL_EVENT_QUIT;
  REQUIRE(SDL_PushEvent(&quit_event));
  REQUIRE_FALSE(app.Iterate());
}

TEST_CASE("Application stops on Escape key down") {
  Application app(
    {
      .title = "Kellogg Escape Test",
      .window_width = 320,
      .window_height = 200,
    }
  );

  SDL_Event esc_event{};
  esc_event.type = SDL_EVENT_KEY_DOWN;
  esc_event.key.scancode = SDL_SCANCODE_ESCAPE;
  REQUIRE(SDL_PushEvent(&esc_event));
  REQUIRE_FALSE(app.Iterate());
}

}  // namespace
}  // namespace kellogg::platform
