#include "platform/system.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "platform/sdl_session.h"

namespace kellogg::platform {
namespace {

constexpr std::string_view kSavedDataPathFile = "data_path.txt";

}  // namespace

void ShowErrorMessageBox(
  std::string_view title,
  std::string_view message
) noexcept {
  if (detail::IsHeadlessVideoDriver()) {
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

  return detail::Utf8ToPath(base_path);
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

  std::filesystem::path result = detail::Utf8ToPath(pref_path);
  SDL_free(pref_path);
  return result;
}

std::filesystem::path LoadSavedDataPath(const std::filesystem::path& pref_dir) {
  if (pref_dir.empty()) {
    return {};
  }

  std::ifstream input(pref_dir / kSavedDataPathFile, std::ios::binary);
  if (!input) {
    return {};
  }

  std::string line;
  if (!std::getline(input, line)) {
    return {};
  }

  while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
    line.pop_back();
  }

  return detail::Utf8ToPath(line);
}

bool SaveDataPath(
  const std::filesystem::path& pref_dir,
  const std::filesystem::path& data_path
) {
  if (pref_dir.empty() || data_path.empty()) {
    return false;
  }

  std::error_code dir_ec;
  std::filesystem::create_directories(pref_dir, dir_ec);
  if (dir_ec) {
    return false;
  }

  const std::filesystem::path target = pref_dir / kSavedDataPathFile;
  std::filesystem::path tmp_path = target;
  tmp_path += ".tmp";

  const std::string utf8 = detail::PathToUtf8(data_path);
  {
    std::ofstream output(tmp_path, std::ios::binary | std::ios::trunc);
    if (!output) {
      return false;
    }

    output.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    output.put('\n');
    output.close();
    if (output.fail()) {
      std::error_code remove_ec;
      std::filesystem::remove(tmp_path, remove_ec);
      return false;
    }
  }

  std::error_code rename_ec;
  std::filesystem::rename(tmp_path, target, rename_ec);
  if (rename_ec) {
    std::error_code remove_ec;
    std::filesystem::remove(tmp_path, remove_ec);
    return false;
  }

  return true;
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
    if (auto saved = LoadSavedDataPath(pref_dir); !saved.empty()) {
      candidates.push_back(std::move(saved));
    }
  }

  return candidates;
}

}  // namespace kellogg::platform
