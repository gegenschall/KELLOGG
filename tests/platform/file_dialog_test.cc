#include "platform/file_dialog.h"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <system_error>

#include "platform/system.h"

namespace kellogg::platform {
namespace {

TEST_CASE(
  "ShowOpenFileDialog returns unavailable under headless video driver"
) {
  constexpr std::array<FileDialogFilter, 1> kFilters = {{
    {.name = "Floppy Archive", .pattern = "set"},
  }};
  const FileDialogResult result = ShowOpenFileDialog(
    {
      .title = "Select PCKELL.SET",
      .filters = kFilters,
      .default_location = {},
    }
  );
  REQUIRE(result.status == FileDialogStatus::kUnavailable);
  REQUIRE(result.path.empty());
}

TEST_CASE(
  "PromptForValidFile returns unavailable without invoking callback when "
  "headless"
) {
  constexpr std::array<FileDialogFilter, 1> kFilters = {{
    {.name = "Floppy Archive", .pattern = "set"},
  }};
  bool called = false;
  const FileDialogResult result = PromptForValidFile(
    {
      .title = "Select PCKELL.SET",
      .filters = kFilters,
      .default_location = {},
    },
    "Test",
    [&called](const std::filesystem::path&) -> std::string {
      called = true;
      return {};
    }
  );
  REQUIRE(result.status == FileDialogStatus::kUnavailable);
  REQUIRE_FALSE(called);
}

TEST_CASE("SaveDataPath and LoadSavedDataPath persist UTF-8 paths cleanly") {
  const std::filesystem::path temp_dir =
    std::filesystem::temp_directory_path() / "kellogg_saved_data_path_test";
  std::error_code ec;
  std::filesystem::remove_all(temp_dir, ec);

  REQUIRE(LoadSavedDataPath(temp_dir).empty());
  REQUIRE_FALSE(SaveDataPath({}, temp_dir / "PCKELL.SET"));
  REQUIRE_FALSE(SaveDataPath(temp_dir, {}));

  const std::filesystem::path first_path =
    std::filesystem::path(u8"J\u00FCrgen/Spiele/PCKELL.SET");
  REQUIRE(SaveDataPath(temp_dir, first_path));
  REQUIRE(LoadSavedDataPath(temp_dir) == first_path);

  const std::filesystem::path updated_path =
    std::filesystem::path(u8"Kellogg/Original/pckell.set");
  REQUIRE(SaveDataPath(temp_dir, updated_path));
  REQUIRE(LoadSavedDataPath(temp_dir) == updated_path);

  std::filesystem::remove_all(temp_dir, ec);
}

}  // namespace
}  // namespace kellogg::platform
