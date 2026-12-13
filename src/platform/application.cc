#include "platform/application.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "engine/tick_clock.h"
#include "engine/viewport.h"
#include "platform/sdl_session.h"

namespace kellogg::platform {
namespace {

constexpr std::uint8_t kClearColor = 0;
constexpr std::uint8_t kClearAlpha = 255;
constexpr std::int32_t kPausedWaitMs = 50;
constexpr std::uint64_t kHitchThresholdNs = 50'000'000;

bool IsModifierKey(SDL_Scancode scancode) noexcept {
  return scancode == SDL_SCANCODE_LSHIFT || scancode == SDL_SCANCODE_RSHIFT ||
         scancode == SDL_SCANCODE_LCTRL || scancode == SDL_SCANCODE_RCTRL ||
         scancode == SDL_SCANCODE_LALT || scancode == SDL_SCANCODE_RALT ||
         scancode == SDL_SCANCODE_LGUI || scancode == SDL_SCANCODE_RGUI;
}

void ApplyKeyDownEdge(
  engine::InputState& input,
  const SDL_KeyboardEvent& key_event
) noexcept {
  if (key_event.repeat) {
    return;
  }

  switch (key_event.scancode) {
    case SDL_SCANCODE_LEFT:
      input.left_pressed = true;
      break;
    case SDL_SCANCODE_RIGHT:
      input.right_pressed = true;
      break;
    case SDL_SCANCODE_UP:
      input.up_pressed = true;
      break;
    case SDL_SCANCODE_DOWN:
      input.down_pressed = true;
      break;
    case SDL_SCANCODE_SPACE:
      input.confirm_pressed = true;
      break;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
      input.confirm_pressed = true;
      input.enter_pressed = true;
      break;
    case SDL_SCANCODE_BACKSPACE:
      input.backspace_pressed = true;
      break;
    case SDL_SCANCODE_ESCAPE:
      input.back_pressed = true;
      break;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
      input.special_pressed = true;
      break;
    case SDL_SCANCODE_P:
      input.pause_pressed = true;
      break;
    default:
      break;
  }

  if (!IsModifierKey(key_event.scancode)) {
    input.any_key_pressed = true;
  }

  if (key_event.key >= SDLK_A && key_event.key <= SDLK_Z) {
    input.PushTypedChar(static_cast<char>('A' + (key_event.key - SDLK_A)));
  } else if (key_event.key == SDLK_SPACE) {
    input.PushTypedChar(' ');
  } else if (key_event.key == SDLK_COMMA) {
    input.PushTypedChar(',');
  } else if (key_event.key == SDLK_PERIOD) {
    input.PushTypedChar('.');
  } else if (key_event.key == SDLK_MINUS) {
    input.PushTypedChar('-');
  } else if (key_event.key >= SDLK_0 && key_event.key <= SDLK_9) {
    input.digit_pressed = static_cast<char>('0' + (key_event.key - SDLK_0));
  }
}

void SyncHeldKeys(engine::InputState& input) noexcept {
  int num_keys = 0;
  const bool* keys = SDL_GetKeyboardState(&num_keys);
  if (keys == nullptr || num_keys <= 0) {
    return;
  }

  auto held = [keys, num_keys](SDL_Scancode scancode) noexcept -> bool {
    const int idx = static_cast<int>(scancode);
    return idx >= 0 && idx < num_keys && keys[idx];
  };

  input.left = held(SDL_SCANCODE_LEFT);
  input.right = held(SDL_SCANCODE_RIGHT);
  input.up = held(SDL_SCANCODE_UP);
  input.down = held(SDL_SCANCODE_DOWN);
  input.confirm = held(SDL_SCANCODE_SPACE) || held(SDL_SCANCODE_RETURN) ||
                  held(SDL_SCANCODE_KP_ENTER);
  input.special = held(SDL_SCANCODE_LALT) || held(SDL_SCANCODE_RALT) ||
                  held(SDL_SCANCODE_LCTRL) || held(SDL_SCANCODE_RCTRL);
}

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
  engine::InputState input;
  engine::TickClock clock;
  bool lock_to_display_refresh = false;
  std::uint64_t last_time_ns = 0;
  std::uint64_t tick_count = 0;
  bool started = false;
  bool focus_lost = false;
  bool window_hidden = false;
  bool window_occluded = false;
  bool paused = false;
  bool running = true;
  bool needs_present = true;

  State(const ApplicationConfig& config, HostCallbacks host_callbacks)
      : window(nullptr, &SDL_DestroyWindow),
        renderer(nullptr, &SDL_DestroyRenderer),
        screen_texture(nullptr, &SDL_DestroyTexture),
        callbacks(std::move(host_callbacks)),
        clock(config.clock),
        lock_to_display_refresh(config.lock_to_display_refresh) {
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

    CreateRenderer();
    EnsureTextureSize(engine::kLogicalWidth, engine::kLogicalHeight);
    last_time_ns = SDL_GetTicksNS();
  }

  ~State() = default;

  State(const State&) = delete;
  State& operator=(const State&) = delete;
  State(State&&) = delete;
  State& operator=(State&&) = delete;

  void CreateRenderer() {
    screen_texture.reset();
    texture_width = 0;
    texture_height = 0;

    renderer.reset(SDL_CreateRenderer(window.get(), nullptr));
    if (!renderer) {
      throw std::runtime_error(
        SdlErrorMessage("Failed to create SDL renderer")
      );
    }

    (void)SDL_SetRenderVSync(renderer.get(), 1);
  }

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

    if (!SDL_SetTextureScaleMode(
          screen_texture.get(),
          SDL_SCALEMODE_PIXELART
        )) {
      (void)
        SDL_SetTextureScaleMode(screen_texture.get(), SDL_SCALEMODE_NEAREST);
    }

    (void)SDL_SetTextureBlendMode(screen_texture.get(), SDL_BLENDMODE_NONE);
    texture_width = width;
    texture_height = height;
  }

  void UpdatePauseState() {
    const bool now_paused = focus_lost || window_hidden || window_occluded;
    if (now_paused == paused) {
      return;
    }

    paused = now_paused;
    if (paused) {
      input = {};
    } else {
      clock.Reset();
      last_time_ns = SDL_GetTicksNS();
      needs_present = true;
    }

    if (callbacks.on_pause_changed) {
      callbacks.on_pause_changed(paused);
    }
  }

  void UploadFramebuffer(
    const engine::Framebuffer& fb,
    const engine::RgbaPalette& pal
  ) {
    void* locked_pixels = nullptr;
    int locked_pitch = 0;
    const int expected_pitch =
      fb.Width() * static_cast<int>(sizeof(std::uint32_t));
    const std::size_t pixel_count = static_cast<std::size_t>(fb.Width()) *
                                    static_cast<std::size_t>(fb.Height());

    if (
      SDL_LockTexture(
        screen_texture.get(),
        nullptr,
        &locked_pixels,
        &locked_pitch
      )
    ) {
      if (locked_pitch == expected_pitch) {
        fb.ResolveAbgr8888(
          pal,
          std::span<std::uint32_t>(
            static_cast<std::uint32_t*>(locked_pixels),
            pixel_count
          )
        );
      } else {
        rgba_scratch.resize(pixel_count);
        fb.ResolveAbgr8888(pal, rgba_scratch);
        auto* dst_bytes = static_cast<std::uint8_t*>(locked_pixels);
        const auto row_bytes = static_cast<std::size_t>(expected_pitch);
        for (int row = 0; row < fb.Height(); ++row) {
          std::memcpy(
            dst_bytes + static_cast<std::size_t>(row) *
                          static_cast<std::size_t>(locked_pitch),
            rgba_scratch.data() + static_cast<std::size_t>(row) *
                                    static_cast<std::size_t>(fb.Width()),
            row_bytes
          );
        }
      }

      SDL_UnlockTexture(screen_texture.get());
      return;
    }

    rgba_scratch.resize(pixel_count);
    fb.ResolveAbgr8888(pal, rgba_scratch);
    (void)SDL_UpdateTexture(
      screen_texture.get(),
      nullptr,
      rgba_scratch.data(),
      expected_pitch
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

  if (!state_->started) {
    state_->started = true;
    state_->clock.Reset();
    state_->last_time_ns = SDL_GetTicksNS();
    if (state_->callbacks.on_pause_changed) {
      state_->callbacks.on_pause_changed(state_->paused);
    }
  }

  auto handle_event = [this](const SDL_Event& event) {
    switch (event.type) {
      case SDL_EVENT_QUIT:
        state_->running = false;
        return;

      case SDL_EVENT_KEY_DOWN:
        if (!state_->paused) {
          ApplyKeyDownEdge(state_->input, event.key);
        }

        return;

      case SDL_EVENT_WINDOW_FOCUS_LOST:
        state_->focus_lost = true;
        state_->UpdatePauseState();
        return;

      case SDL_EVENT_WINDOW_FOCUS_GAINED:
        state_->focus_lost = false;
        state_->UpdatePauseState();
        return;

      case SDL_EVENT_WINDOW_MINIMIZED:
      case SDL_EVENT_WINDOW_HIDDEN:
        state_->window_hidden = true;
        state_->UpdatePauseState();
        return;

      case SDL_EVENT_WINDOW_RESTORED:
      case SDL_EVENT_WINDOW_SHOWN:
        state_->window_hidden = false;
        state_->UpdatePauseState();
        return;

      case SDL_EVENT_WINDOW_OCCLUDED:
        state_->window_occluded = true;
        state_->UpdatePauseState();
        return;

      case SDL_EVENT_WINDOW_EXPOSED:
        state_->window_occluded = false;
        state_->UpdatePauseState();
        state_->needs_present = true;
        return;

      case SDL_EVENT_WINDOW_RESIZED:
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        state_->needs_present = true;
        return;

      case SDL_EVENT_RENDER_DEVICE_RESET:
      case SDL_EVENT_RENDER_TARGETS_RESET:
        state_->screen_texture.reset();
        state_->texture_width = 0;
        state_->texture_height = 0;
        state_->needs_present = true;
        return;

      case SDL_EVENT_RENDER_DEVICE_LOST:
        state_->CreateRenderer();
        state_->needs_present = true;
        return;

      default:
        return;
    }
  };

  SDL_Event event{};
  const std::int32_t wait_ms =
    state_->paused
      ? kPausedWaitMs
      : (state_->lock_to_display_refresh
            ? 0
            : static_cast<std::int32_t>(state_->clock.WaitTime().count()));
  if (wait_ms > 0 && SDL_WaitEventTimeout(&event, wait_ms)) {
    handle_event(event);
  }

  while (SDL_PollEvent(&event)) {
    handle_event(event);
  }

  if (!state_->running) {
    return false;
  }

  if (state_->paused) {
    return true;
  }

  SyncHeldKeys(state_->input);

  const std::uint64_t now_ns = SDL_GetTicksNS();
  const std::uint64_t delta_ns =
    now_ns >= state_->last_time_ns ? now_ns - state_->last_time_ns : 0;
  state_->last_time_ns = now_ns;

  const int steps =
    state_->lock_to_display_refresh
      ? 1
      : state_->clock.Advance(
          std::chrono::nanoseconds{static_cast<std::int64_t>(delta_ns)}
        );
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

    const std::uint64_t after_ns = SDL_GetTicksNS();
    if (after_ns > now_ns && after_ns - now_ns > kHitchThresholdNs) {
      state_->clock.Reset();
      state_->last_time_ns = after_ns;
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

      (void)SDL_SetRenderDrawColor(
        state_->renderer.get(),
        kClearColor,
        kClearColor,
        kClearColor,
        kClearAlpha
      );
      (void)SDL_RenderClear(state_->renderer.get());

      int out_w = 0;
      int out_h = 0;
      (void)
        SDL_GetCurrentRenderOutputSize(state_->renderer.get(), &out_w, &out_h);

      state_->UploadFramebuffer(fb, pal);

      const engine::Rect rect =
        engine::FitViewport(engine::kCrtAspectRatio, out_w, out_h);
      if (!rect.Empty()) {
        const SDL_FRect dst{
          static_cast<float>(rect.x),
          static_cast<float>(rect.y),
          static_cast<float>(rect.width),
          static_cast<float>(rect.height),
        };
        (void)SDL_RenderTexture(
          state_->renderer.get(),
          state_->screen_texture.get(),
          nullptr,
          &dst
        );
      }

      (void)SDL_RenderPresent(state_->renderer.get());
    }

    state_->needs_present = false;
  }

  return state_->running;
}

std::uint64_t Application::TickCount() const noexcept {
  return state_->tick_count;
}

}  // namespace kellogg::platform
