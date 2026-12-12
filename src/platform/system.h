#ifndef KELLOGG_PLATFORM_SYSTEM_H_
#define KELLOGG_PLATFORM_SYSTEM_H_

#include <filesystem>
#include <string_view>
#include <vector>

namespace kellogg::platform {

// Shows a native modal error dialog when running with an interactive video
// driver. Skipped when SDL_VIDEO_DRIVER (or SDL_VIDEODRIVER) is "dummy" or
// "offscreen" so headless tests and CI runs never block.
void ShowErrorMessageBox(
  std::string_view title,
  std::string_view message
) noexcept;

// Returns the directory containing the running executable, or an empty path if
// unavailable.
[[nodiscard]] std::filesystem::path ExecutableDirectory();

// Returns the per-user application data directory for (org, app), or an empty
// path if unavailable.
[[nodiscard]] std::filesystem::path PreferencesDirectory(
  std::string_view org,
  std::string_view app
);

// Returns the standard search directories for the external original floppy
// files (<exe>/original, ./original, ../original, and user prefs dir).
[[nodiscard]] std::vector<std::filesystem::path> DefaultDataCandidates(
  std::string_view org,
  std::string_view app
);

}  // namespace kellogg::platform

#endif
