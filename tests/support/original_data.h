#ifndef KELLOGG_TESTS_SUPPORT_ORIGINAL_DATA_H_
#define KELLOGG_TESTS_SUPPORT_ORIGINAL_DATA_H_

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include "assets/floppy_archive.h"

namespace kellogg::test_support {

inline std::optional<std::string> ReadEnvVar(const char* name) {
#ifdef _WIN32
  char* raw = nullptr;
  std::size_t len = 0;
  if (_dupenv_s(&raw, &len, name) != 0 || raw == nullptr) {
    return std::nullopt;
  }

  std::string value(raw);
  std::free(raw);
  return value;
#else
  const char* raw = std::getenv(name);
  if (raw == nullptr || *raw == '\0') {
    return std::nullopt;
  }

  return std::string(raw);
#endif
}

inline std::filesystem::path OriginalDataDir() {
  if (
    const auto env_dir = ReadEnvVar("KELLOGG_ORIGINAL_DIR"); env_dir.has_value()
  ) {
    return std::filesystem::path(*env_dir);
  }

  return std::filesystem::path(KELLOGG_ORIGINAL_DIR);
}

inline bool RequireOriginalDataEnabled() {
  const auto env_req = ReadEnvVar("KELLOGG_REQUIRE_ORIGINAL_DATA");
  return env_req.has_value() && *env_req == "1";
}

// Returns the original PCKELL.SET path if present, or std::nullopt otherwise.
inline std::optional<std::filesystem::path> TryOriginalDataPath() {
  const std::filesystem::path dir = OriginalDataDir();
  const std::filesystem::path pckell_set = dir / "PCKELL.SET";
  if (!std::filesystem::exists(pckell_set)) {
    return std::nullopt;
  }

  return pckell_set;
}

// Loads and caches the original FloppyArchive, or returns nullptr when absent.
inline const assets::FloppyArchive* TryOriginalArchive() {
  static const auto archive = []() -> std::optional<assets::FloppyArchive> {
    const auto path = TryOriginalDataPath();
    if (!path.has_value()) {
      return std::nullopt;
    }

    return assets::FloppyArchive::LoadFromFile(*path);
  }();

  return archive.has_value() ? &(*archive) : nullptr;
}

}  // namespace kellogg::test_support

// Helper macro for [original_data] tests: skips cleanly when PCKELL.SET is
// absent (unless KELLOGG_REQUIRE_ORIGINAL_DATA=1 is set).
#define KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(var_name)                             \
  const ::kellogg::assets::FloppyArchive* const var_name##_ptr =               \
    ::kellogg::test_support::TryOriginalArchive();                             \
  if (var_name##_ptr == nullptr) {                                             \
    if (::kellogg::test_support::RequireOriginalDataEnabled()) {               \
      FAIL("Original PCKELL.SET not found (KELLOGG_REQUIRE_ORIGINAL_DATA=1)"); \
    }                                                                          \
    SKIP("Original PCKELL.SET not found");                                     \
  }                                                                            \
  const ::kellogg::assets::FloppyArchive& var_name = *var_name##_ptr

#endif
