#ifndef KELLOGG_PLATFORM_SDL_SESSION_H_
#define KELLOGG_PLATFORM_SDL_SESSION_H_

// Internal SDL3 RAII helpers shared between kellogg_platform and the debug
// asset inspector. Only include from .cc translation units, never from public
// headers.

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace kellogg::platform {

namespace detail {

[[nodiscard]] inline bool IsHeadlessVideoDriver() noexcept {
  const char* driver = SDL_getenv("SDL_VIDEO_DRIVER");
  if (driver == nullptr || *driver == '\0') {
    driver = SDL_getenv("SDL_VIDEODRIVER");
  }

  if (driver == nullptr) {
    return false;
  }

  const std::string_view value(driver);
  return value == "dummy" || value == "offscreen";
}

[[nodiscard]] inline std::filesystem::path Utf8ToPath(std::string_view utf8) {
  if (utf8.empty()) {
    return {};
  }

  std::u8string u8;
  u8.reserve(utf8.size());
  for (const char ch : utf8) {
    u8.push_back(static_cast<char8_t>(static_cast<unsigned char>(ch)));
  }

  return {u8};
}

[[nodiscard]] inline std::string PathToUtf8(const std::filesystem::path& path) {
  const std::u8string u8 = path.u8string();
  return {reinterpret_cast<const char*>(u8.data()), u8.size()};
}

#if defined(__APPLE__)
void ActivateAppForDialog() noexcept;
#else
inline void ActivateAppForDialog() noexcept {}
#endif

}  // namespace detail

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
