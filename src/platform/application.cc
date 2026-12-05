#include "platform/application.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "assets/floppy_archive.h"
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

std::filesystem::path ResolveArchivePath(
  const std::filesystem::path& data_dir
) {
  if (std::filesystem::is_regular_file(data_dir)) {
    return data_dir;
  }

  return data_dir / "PCKELL.SET";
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
  std::optional<assets::FloppyArchive> archive;
  SdlSession sdl;
  WindowHandle window;
  RendererHandle renderer;
  TextureHandle screen_texture;
  engine::Framebuffer framebuffer;
  engine::RgbaPalette palette{};
  std::vector<std::uint32_t> rgba_scratch;
  engine::TickClock clock;
  engine::ScaleMode scale_mode = engine::ScaleMode::kFit;
  std::uint64_t last_time_ns = 0;
  std::uint64_t tick_count = 0;
  bool running = true;
  bool needs_present = true;

  explicit State(ApplicationConfig config)
      : window(nullptr, &SDL_DestroyWindow),
        renderer(nullptr, &SDL_DestroyRenderer),
        screen_texture(nullptr, &SDL_DestroyTexture),
        framebuffer(engine::kLogicalWidth, engine::kLogicalHeight),
        rgba_scratch(
          static_cast<std::size_t>(engine::kLogicalWidth) *
          static_cast<std::size_t>(engine::kLogicalHeight)
        ),
        clock(config.clock),
        scale_mode(config.scale_mode),
        last_time_ns(SDL_GetTicksNS()) {
    if (!config.data_dir.empty()) {
      archive.emplace(
        assets::FloppyArchive::LoadFromFile(ResolveArchivePath(config.data_dir))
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

    screen_texture.reset(SDL_CreateTexture(
      renderer.get(),
      SDL_PIXELFORMAT_ABGR8888,
      SDL_TEXTUREACCESS_STREAMING,
      framebuffer.Width(),
      framebuffer.Height()
    ));
    if (!screen_texture) {
      throw std::runtime_error(
        SdlErrorMessage("Failed to create streaming framebuffer texture")
      );
    }

    SDL_SetTextureScaleMode(screen_texture.get(), SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(screen_texture.get(), SDL_BLENDMODE_NONE);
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

    int out_w = 0;
    int out_h = 0;
    SDL_GetCurrentRenderOutputSize(state_->renderer.get(), &out_w, &out_h);

    state_->framebuffer.ResolveAbgr8888(state_->palette, state_->rgba_scratch);
    const int pitch =
      state_->framebuffer.Width() * static_cast<int>(sizeof(std::uint32_t));
    SDL_UpdateTexture(
      state_->screen_texture.get(),
      nullptr,
      state_->rgba_scratch.data(),
      pitch
    );

    const engine::ViewportRect rect = engine::FitViewport(
      state_->framebuffer.Width(),
      state_->framebuffer.Height(),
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
    state_->needs_present = false;
  }

  return state_->running;
}

std::uint64_t Application::TickCount() const noexcept {
  return state_->tick_count;
}

bool Application::HasArchive() const noexcept {
  return state_->archive.has_value();
}

}  // namespace kellogg::platform
