#ifndef KELLOGG_PLATFORM_SDL_SESSION_H_
#define KELLOGG_PLATFORM_SDL_SESSION_H_

// Internal SDL3 RAII helpers shared between kellogg_platform and the debug
// asset inspector. Only include from .cc translation units, never from public
// headers.

#include <SDL3/SDL.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace kellogg::platform {

using WindowHandle = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using RendererHandle =
  std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>;
using TextureHandle =
  std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;

[[nodiscard]] inline std::string SdlErrorMessage(const char* action) {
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

}  // namespace kellogg::platform

#endif
