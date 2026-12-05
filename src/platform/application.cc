#include "platform/application.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/tick_clock.h"

namespace kellogg::platform {
namespace {

constexpr std::uint8_t kClearColor = 0;
constexpr std::uint8_t kClearAlpha = 255;

std::string SdlErrorMessage(const char* action) {
  const char* detail = SDL_GetError();
  std::string message(action);
  if (detail != nullptr && *detail != '\0') {
    message += ": ";
    message += detail;
  }
  return message;
}

class SdlSession {
 public:
  SdlSession() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
      throw std::runtime_error(SdlErrorMessage("Failed to initialize SDL3"));
    }
  }

  ~SdlSession() {
    SDL_Quit();
  }

  SdlSession(const SdlSession&) = delete;
  SdlSession& operator=(const SdlSession&) = delete;
  SdlSession(SdlSession&&) = delete;
  SdlSession& operator=(SdlSession&&) = delete;
};

using WindowHandle = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using RendererHandle =
  std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>;

}  // namespace

struct Application::State {
  SdlSession sdl;
  WindowHandle window;
  RendererHandle renderer;
  engine::TickClock clock;
  std::uint64_t last_time_ns = 0;
  std::uint64_t tick_count = 0;
  bool running = true;
  bool needs_present = true;

  explicit State(ApplicationConfig config)
      : window(
          SDL_CreateWindow(
            config.title.c_str(),
            config.window_width,
            config.window_height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
          ),
          &SDL_DestroyWindow
        ),
        renderer(nullptr, &SDL_DestroyRenderer),
        clock(config.clock),
        last_time_ns(SDL_GetTicksNS()) {
    if (!window) {
      throw std::runtime_error(SdlErrorMessage("Failed to create SDL window"));
    }
    renderer.reset(SDL_CreateRenderer(window.get(), nullptr));
    if (!renderer) {
      throw std::runtime_error(
        SdlErrorMessage("Failed to create SDL renderer")
      );
    }
  }
};

Application::Application(ApplicationConfig config)
    : state_(std::make_unique<State>(std::move(config))) {}

Application::~Application() = default;

void Application::Run() {
  while (Iterate()) {
  }
}

bool Application::Iterate() {
  if (!state_->running) {
    return false;
  }

  auto handle_event = [this](const SDL_Event& event) {
    if (event.type == SDL_EVENT_QUIT) {
      state_->running = false;
      return;
    }
    if (
      event.type == SDL_EVENT_KEY_DOWN &&
      event.key.scancode == SDL_SCANCODE_ESCAPE
    ) {
      state_->running = false;
      return;
    }
    if (
      event.type == SDL_EVENT_WINDOW_EXPOSED ||
      event.type == SDL_EVENT_WINDOW_RESIZED ||
      event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED
    ) {
      state_->needs_present = true;
    }
  };

  SDL_Event event{};
  const std::int32_t wait_ms = state_->clock.WaitMilliseconds();
  if (wait_ms > 0) {
    if (SDL_WaitEventTimeout(&event, wait_ms)) {
      handle_event(event);
    }
  }
  while (SDL_PollEvent(&event)) {
    handle_event(event);
  }

  if (!state_->running) {
    return false;
  }

  const std::uint64_t now_ns = SDL_GetTicksNS();
  const std::uint64_t delta_ns =
    now_ns >= state_->last_time_ns ? now_ns - state_->last_time_ns : 0;
  state_->last_time_ns = now_ns;

  const int steps = state_->clock.Advance(static_cast<std::int64_t>(delta_ns));
  if (steps > 0) {
    state_->tick_count += static_cast<std::uint64_t>(steps);
    state_->needs_present = true;
  }

  if (state_->needs_present) {
    SDL_SetRenderDrawColor(
      state_->renderer.get(),
      kClearColor,
      kClearColor,
      kClearColor,
      kClearAlpha
    );
    SDL_RenderClear(state_->renderer.get());
    SDL_RenderPresent(state_->renderer.get());
    state_->needs_present = false;
  }

  return state_->running;
}

std::uint64_t Application::TickCount() const noexcept {
  return state_->tick_count;
}

}  // namespace kellogg::platform
