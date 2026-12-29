#ifndef KELLOGG_PLATFORM_FILE_DIALOG_H_
#define KELLOGG_PLATFORM_FILE_DIALOG_H_

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace kellogg::platform {

enum class FileDialogStatus {
  kSelected,
  kCanceled,
  kUnavailable,
};

struct FileDialogResult {
  FileDialogStatus status = FileDialogStatus::kUnavailable;
  std::filesystem::path path;
  std::string error;
};

struct FileDialogFilter {
  std::string_view name;
  std::string_view pattern;
};

struct OpenFileDialogOptions {
  std::string_view title;
  std::span<const FileDialogFilter> filters;
  std::filesystem::path default_location;
};

// Shows a native modal open-file dialog and blocks until the user selects a
// file or cancels. Returns kUnavailable when running with a headless video
// driver ("dummy" or "offscreen") or when the platform dialog backend fails.
// Must be called from the main thread.
[[nodiscard]] FileDialogResult ShowOpenFileDialog(
  const OpenFileDialogOptions& options
);

// Repeatedly prompts with ShowOpenFileDialog until try_accept returns an empty
// error string, the user cancels, or the dialog is unavailable. When try_accept
// returns a non-empty error message, displays it via ShowErrorMessageBox and
// re-opens the dialog in the failed file's directory.
[[nodiscard]] FileDialogResult PromptForValidFile(
  OpenFileDialogOptions options,
  std::string_view error_title,
  const std::function<std::string(const std::filesystem::path&)>& try_accept
);

}  // namespace kellogg::platform

#endif
