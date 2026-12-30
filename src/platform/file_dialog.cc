#include "platform/file_dialog.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "platform/sdl_session.h"
#include "platform/system.h"

namespace kellogg::platform {
namespace {

constexpr std::uint32_t kDialogPollIntervalMs = 16U;

struct VideoSubSystemGuard {
  bool owns_video = false;

  ~VideoSubSystemGuard() {
    if (owns_video) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
      if (SDL_WasInit(0U) == 0U) {
        SDL_Quit();
      }
    }
  }
};

struct PropertiesGuard {
  SDL_PropertiesID id = 0;

  ~PropertiesGuard() {
    if (id != 0U) {
      SDL_DestroyProperties(id);
    }
  }
};

struct OpenFileDialogState {
  std::mutex mutex;
  std::atomic<bool> done{false};
  FileDialogResult result;
};

void SDLCALL OnOpenFileDialogComplete(
  void* userdata,
  const char* const* filelist,
  int /*filter*/
) {
  auto* state = static_cast<OpenFileDialogState*>(userdata);
  {
    const std::scoped_lock lock(state->mutex);
    if (filelist == nullptr) {
      state->result.status = FileDialogStatus::kUnavailable;
      state->result.error = SdlErrorMessage("File dialog failed");
    } else if (filelist[0] != nullptr && filelist[0][0] != '\0') {
      state->result.status = FileDialogStatus::kSelected;
      state->result.path = detail::Utf8ToPath(filelist[0]);
    } else {
      state->result.status = FileDialogStatus::kCanceled;
    }
  }

  state->done.store(true, std::memory_order_release);
}

std::string FormatDefaultLocation(const std::filesystem::path& location) {
  if (location.empty()) {
    return {};
  }

  std::string utf8 = detail::PathToUtf8(location);
  std::error_code ec;
  if (
    std::filesystem::is_directory(location, ec) && !utf8.empty() &&
    utf8.back() != '/' && utf8.back() != '\\'
  ) {
    utf8.push_back(
      static_cast<char>(std::filesystem::path::preferred_separator)
    );
  }

  return utf8;
}

FileDialogResult ShowOpenFileDialogWithVideo(
  const OpenFileDialogOptions& options
) {
  const PropertiesGuard props{.id = SDL_CreateProperties()};
  if (props.id == 0U) {
    return {
      .status = FileDialogStatus::kUnavailable,
      .path = {},
      .error = SdlErrorMessage("Failed to create file dialog properties"),
    };
  }

  const std::string title_str(options.title);
  if (!title_str.empty()) {
    (void)SDL_SetStringProperty(
      props.id,
      SDL_PROP_FILE_DIALOG_TITLE_STRING,
      title_str.c_str()
    );
  }

  (void)
    SDL_SetBooleanProperty(props.id, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, false);

  std::vector<std::pair<std::string, std::string>> owned_filters;
  owned_filters.reserve(options.filters.size());
  for (const FileDialogFilter& filter : options.filters) {
    owned_filters.emplace_back(filter.name, filter.pattern);
  }

  std::vector<SDL_DialogFileFilter> sdl_filters;
  sdl_filters.reserve(owned_filters.size());
  for (const auto& [name, pattern] : owned_filters) {
    sdl_filters.push_back({.name = name.c_str(), .pattern = pattern.c_str()});
  }

  if (!sdl_filters.empty()) {
    (void)SDL_SetPointerProperty(
      props.id,
      SDL_PROP_FILE_DIALOG_FILTERS_POINTER,
      sdl_filters.data()
    );
    (void)SDL_SetNumberProperty(
      props.id,
      SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER,
      static_cast<Sint64>(sdl_filters.size())
    );
  }

  const std::string location_str =
    FormatDefaultLocation(options.default_location);
  if (!location_str.empty()) {
    (void)SDL_SetStringProperty(
      props.id,
      SDL_PROP_FILE_DIALOG_LOCATION_STRING,
      location_str.c_str()
    );
  }

  // Pump pending OS startup events and bring the app to the foreground before
  // entering a modal file dialog without an existing window (critical on macOS
  // when launched directly from Finder before Application creates a window).
  SDL_PumpEvents();
  detail::ActivateAppForDialog();

  OpenFileDialogState dialog_state;
  SDL_ShowFileDialogWithProperties(
    SDL_FILEDIALOG_OPENFILE,
    &OnOpenFileDialogComplete,
    &dialog_state,
    props.id
  );

  while (!dialog_state.done.load(std::memory_order_acquire)) {
    SDL_PumpEvents();
    SDL_Delay(kDialogPollIntervalMs);
  }

  SDL_PumpEvents();

  const std::scoped_lock lock(dialog_state.mutex);
  return std::move(dialog_state.result);
}

}  // namespace

FileDialogResult ShowOpenFileDialog(const OpenFileDialogOptions& options) {
  if (detail::IsHeadlessVideoDriver()) {
    return {.status = FileDialogStatus::kUnavailable, .path = {}, .error = {}};
  }

  const bool needs_video = (SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0U;
  if (needs_video && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    return {
      .status = FileDialogStatus::kUnavailable,
      .path = {},
      .error = SdlErrorMessage("Failed to initialize SDL3 video"),
    };
  }

  const VideoSubSystemGuard video_guard{.owns_video = needs_video};
  return ShowOpenFileDialogWithVideo(options);
}

FileDialogResult PromptForValidFile(
  OpenFileDialogOptions options,
  std::string_view error_title,
  const std::function<std::string(const std::filesystem::path&)>& try_accept
) {
  if (detail::IsHeadlessVideoDriver()) {
    return {.status = FileDialogStatus::kUnavailable, .path = {}, .error = {}};
  }

  const bool needs_video = (SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) == 0U;
  if (needs_video && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    return {
      .status = FileDialogStatus::kUnavailable,
      .path = {},
      .error = SdlErrorMessage("Failed to initialize SDL3 video"),
    };
  }

  const VideoSubSystemGuard video_guard{.owns_video = needs_video};

  while (true) {
    FileDialogResult dialog = ShowOpenFileDialogWithVideo(options);
    if (dialog.status != FileDialogStatus::kSelected) {
      return dialog;
    }

    if (!try_accept) {
      return dialog;
    }

    const std::string error = try_accept(dialog.path);
    if (error.empty()) {
      return dialog;
    }

    detail::ActivateAppForDialog();
    ShowErrorMessageBox(error_title, error);
    options.default_location = dialog.path.parent_path();
  }
}

}  // namespace kellogg::platform
