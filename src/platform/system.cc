#include "platform/system.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kellogg::platform {
namespace {

std::filesystem::path PathFromUtf8Internal(std::string_view utf8) {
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

bool IsHeadlessVideoDriver() noexcept {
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

}  // namespace

void ShowErrorMessageBox(
  std::string_view title,
  std::string_view message
) noexcept {
  if (IsHeadlessVideoDriver()) {
    return;
  }

  try {
    const std::string title_str(title);
    const std::string msg_str(message);
    (void)SDL_ShowSimpleMessageBox(
      SDL_MESSAGEBOX_ERROR,
      title_str.c_str(),
      msg_str.c_str(),
      nullptr
    );
  } catch (...) {
    // Message box display is best-effort on fatal exit paths.
  }
}

std::filesystem::path ExecutableDirectory() {
  const char* base_path = SDL_GetBasePath();
  if (base_path == nullptr || *base_path == '\0') {
    return {};
  }

  return PathFromUtf8Internal(base_path);
}

std::filesystem::path PreferencesDirectory(
  std::string_view org,
  std::string_view app
) {
  const std::string org_str(org);
  const std::string app_str(app);
  char* pref_path = SDL_GetPrefPath(org_str.c_str(), app_str.c_str());
  if (pref_path == nullptr) {
    return {};
  }

  std::filesystem::path result = PathFromUtf8Internal(pref_path);
  SDL_free(pref_path);
  return result;
}

std::vector<std::filesystem::path> DefaultDataCandidates(
  std::string_view org,
  std::string_view app
) {
  std::vector<std::filesystem::path> candidates;
  if (const auto exe_dir = ExecutableDirectory(); !exe_dir.empty()) {
    candidates.push_back(exe_dir / "original");
  }

  candidates.emplace_back("original");
  candidates.emplace_back("../original");
  if (const auto pref_dir = PreferencesDirectory(org, app); !pref_dir.empty()) {
    candidates.push_back(pref_dir / "original");
  }

  return candidates;
}

}  // namespace kellogg::platform
