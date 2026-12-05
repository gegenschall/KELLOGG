#include "platform/application.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "engine/framebuffer.h"
#include "engine/tick_clock.h"
#include "engine/viewport.h"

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

bool IsModifierKey(SDL_Scancode scancode) noexcept {
  return scancode == SDL_SCANCODE_LSHIFT || scancode == SDL_SCANCODE_RSHIFT ||
         scancode == SDL_SCANCODE_LCTRL || scancode == SDL_SCANCODE_RCTRL ||
         scancode == SDL_SCANCODE_LALT || scancode == SDL_SCANCODE_RALT ||
         scancode == SDL_SCANCODE_LGUI || scancode == SDL_SCANCODE_RGUI;
}

void ApplyKeyEvent(
  InputSnapshot& input,
  const SDL_KeyboardEvent& key_event,
  bool down
) noexcept {
  const bool edge = down && !key_event.repeat;

  switch (key_event.scancode) {
    case SDL_SCANCODE_LEFT:
      input.left = down;
      if (edge) {
        input.left_pressed = true;
      }

      break;
    case SDL_SCANCODE_RIGHT:
      input.right = down;
      if (edge) {
        input.right_pressed = true;
      }

      break;
    case SDL_SCANCODE_UP:
      input.up = down;
      if (edge) {
        input.up_pressed = true;
      }

      break;
    case SDL_SCANCODE_DOWN:
      input.down = down;
      if (edge) {
        input.down_pressed = true;
      }

      break;
    case SDL_SCANCODE_SPACE:
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
      input.confirm = down;
      if (edge) {
        input.confirm_pressed = true;
      }

      break;
    case SDL_SCANCODE_ESCAPE:
      input.back = down;
      if (edge) {
        input.back_pressed = true;
      }

      break;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
      input.special = down;
      if (edge) {
        input.special_pressed = true;
      }

      break;
    default:
      break;
  }

  if (edge) {
    if (!IsModifierKey(key_event.scancode)) {
      input.any_key_pressed = true;
    }

    if (key_event.key >= SDLK_A && key_event.key <= SDLK_Z) {
      input.typed_char = static_cast<char>('A' + (key_event.key - SDLK_A));
    }
  }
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
using TextureHandle =
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;

}  // namespace

struct Application::State {
  SdlSession sdl;
  WindowHandle window;
  RendererHandle renderer;
  TextureHandle screen_texture;
  int texture_width = 0;
  int texture_height = 0;
  std::vector<std::uint32_t> rgba_scratch;

  HostCallbacks callbacks;
  InputSnapshot input;
  engine::TickClock clock;
  engine::ScaleMode scale_mode = engine::ScaleMode::kFit;
  bool preserve_crt_aspect = true;
  std::uint64_t last_time_ns = 0;
  std::uint64_t tick_count = 0;
  bool running = true;
  bool needs_present = true;

  State(ApplicationConfig config, HostCallbacks host_callbacks)
      : window(nullptr, &SDL_DestroyWindow),
        renderer(nullptr, &SDL_DestroyRenderer),
        screen_texture(nullptr, &SDL_DestroyTexture),
        callbacks(std::move(host_callbacks)),
        clock(config.clock),
        scale_mode(config.scale_mode),
        preserve_crt_aspect(config.preserve_crt_aspect) {
    if (!callbacks.render_frame) {
      throw std::invalid_argument(
        "Application requires a non-empty render_frame callback"
      );
    }

    window.reset(SDL_CreateWindow(
      config.title.c_str(),
      config.window_width,
      config.window_height,
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    ));
    if (!window) {
      throw std::runtime_error(SdlErrorMessage("Failed to create SDL window"));
    }

    renderer.reset(SDL_CreateRenderer(window.get(), nullptr));
    if (!renderer) {
      throw std::runtime_error(
        SdlErrorMessage("Failed to create SDL renderer")
      );
    }

    (void)SDL_SetRenderVSync(renderer.get(), 1);
    EnsureTextureSize(engine::kLogicalWidth, engine::kLogicalHeight);
    last_time_ns = SDL_GetTicksNS();
  }

  ~State() {
    screen_texture.reset();
  }

  State(const State&) = delete;
  State& operator=(const State&) = delete;
  State(State&&) = delete;
  State& operator=(State&&) = delete;

  void EnsureTextureSize(int width, int height) {
    if (screen_texture && texture_width == width && texture_height == height) {
      return;
    }

    screen_texture.reset(SDL_CreateTexture(
      renderer.get(),
      SDL_PIXELFORMAT_ABGR8888,
      SDL_TEXTUREACCESS_STREAMING,
      width,
      height
    ));
    if (!screen_texture) {
      throw std::runtime_error(
        SdlErrorMessage("Failed to create streaming framebuffer texture")
      );
    }

    SDL_SetTextureScaleMode(screen_texture.get(), SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(screen_texture.get(), SDL_BLENDMODE_NONE);
    texture_width = width;
    texture_height = height;
    rgba_scratch.resize(
      static_cast<std::size_t>(width) * static_cast<std::size_t>(height)
    );
  }
};

Application::Application(ApplicationConfig config, HostCallbacks callbacks)
    : state_(std::make_unique<State>(std::move(config), std::move(callbacks))) {
}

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

    if (event.type == SDL_EVENT_KEY_DOWN) {
      ApplyKeyEvent(state_->input, event.key, true);
      return;
    }

    if (event.type == SDL_EVENT_KEY_UP) {
      ApplyKeyEvent(state_->input, event.key, false);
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
    for (int i = 0; i < steps; ++i) {
      ++state_->tick_count;
      if (state_->callbacks.tick) {
        state_->callbacks.tick(state_->input);
      }

      state_->input.ClearEdges();
      if (state_->callbacks.should_quit && state_->callbacks.should_quit()) {
        state_->running = false;
        break;
      }
    }

    state_->needs_present = true;
  }

  if (!state_->running) {
    return false;
  }

  if (state_->needs_present) {
    const FrameView view = state_->callbacks.render_frame();
    if (view.framebuffer != nullptr && view.palette != nullptr) {
      const engine::Framebuffer& fb = *view.framebuffer;
      const engine::RgbaPalette& pal = *view.palette;

      state_->EnsureTextureSize(fb.Width(), fb.Height());

      SDL_SetRenderDrawColor(
        state_->renderer.get(),
        kClearColor,
        kClearColor,
        kClearColor,
        kClearAlpha
      );
      SDL_RenderClear(state_->renderer.get());

      int out_w = 0;
      int out_h = 0;
      SDL_GetCurrentRenderOutputSize(state_->renderer.get(), &out_w, &out_h);

      fb.ResolveAbgr8888(pal, state_->rgba_scratch);
      const int pitch = fb.Width() * static_cast<int>(sizeof(std::uint32_t));
      SDL_UpdateTexture(
        state_->screen_texture.get(),
        nullptr,
        state_->rgba_scratch.data(),
        pitch
      );

      const engine::ViewportRect rect =
        (state_->scale_mode == engine::ScaleMode::kFit &&
          state_->preserve_crt_aspect)
          ? engine::FitAspectViewport(engine::kCrtAspectRatio, out_w, out_h)
          : engine::FitViewport(
              fb.Width(),
              fb.Height(),
              out_w,
              out_h,
              state_->scale_mode
            );
      if (rect.width > 0 && rect.height > 0) {
        const SDL_FRect dst{
          static_cast<float>(rect.x),
          static_cast<float>(rect.y),
          static_cast<float>(rect.width),
          static_cast<float>(rect.height),
        };
        SDL_RenderTexture(
          state_->renderer.get(),
          state_->screen_texture.get(),
          nullptr,
          &dst
        );
      }

      SDL_RenderPresent(state_->renderer.get());
    }

    state_->needs_present = false;
  }

  return state_->running;
}

std::uint64_t Application::TickCount() const noexcept {
  return state_->tick_count;
}

}  // namespace kellogg::platform
