#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/floppy_archive.h"
#include "platform/system.h"
#include "tools/inspector/asset_inspector.h"

namespace {

constexpr std::string_view kPrefOrg = "Kellogg";
constexpr std::string_view kPrefApp = "kellogg";
constexpr std::string_view kDataPrefix = "--data=";

void PrintUsage(std::ostream& out) {
  out
    << "Usage: kellogg_inspector [--data <dir>] [--help]\n"
    << "\n"
    << "Debug-only asset inspector for Tony & Friends in Kellogg's Land.\n"
    << "\n"
    << "Options:\n"
    << "  --data <dir>  Directory containing original PCKELL.SET floppy file\n"
    << "                (searches <exe>/original, ./original, ../original,\n"
    << "                and user preferences dir by default).\n"
    << "  -h, --help    Show this help message and exit.\n";
}

std::vector<std::filesystem::path> DefaultDataCandidates() {
  std::vector<std::filesystem::path> candidates;
  if (
    const auto exe_dir = kellogg::platform::ExecutableDirectory();
    !exe_dir.empty()
  ) {
    candidates.push_back(exe_dir / "original");
  }

  candidates.emplace_back("original");
  candidates.emplace_back("../original");
  if (
    const auto pref_dir =
      kellogg::platform::PreferencesDirectory(kPrefOrg, kPrefApp);
    !pref_dir.empty()
  ) {
    candidates.push_back(pref_dir / "original");
  }

  return candidates;
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    kellogg::tools::InspectorConfig config;
    bool explicit_data = false;

    for (int i = 1; i < argc; ++i) {
      const std::string_view arg(argv[i]);
      if (arg == "-h" || arg == "--help") {
        PrintUsage(std::cout);
        return EXIT_SUCCESS;
      }

      if (arg == "--data") {
        if (i + 1 >= argc || std::string_view(argv[i + 1]).empty()) {
          std::cerr << "Missing value for --data\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        config.data_dir = kellogg::assets::PathFromUtf8(argv[++i]);
        explicit_data = true;
        continue;
      }

      if (arg.starts_with(kDataPrefix)) {
        const std::string_view value = arg.substr(kDataPrefix.size());
        if (value.empty()) {
          std::cerr << "Missing value for --data\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        config.data_dir = kellogg::assets::PathFromUtf8(value);
        explicit_data = true;
        continue;
      }

      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(std::cerr);
      return EXIT_FAILURE;
    }

    if (!explicit_data) {
      const auto candidates = DefaultDataCandidates();
      config.data_dir =
        kellogg::assets::FloppyArchive::FindDefaultDataDir(candidates);
    }

    kellogg::tools::AssetInspector inspector(std::move(config));
    inspector.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
