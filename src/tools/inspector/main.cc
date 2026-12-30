#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

#include "assets/floppy_archive.h"
#include "platform/system.h"
#include "tools/inspector/asset_inspector.h"

namespace {

constexpr std::string_view kPrefOrg = "Kellogg";
constexpr std::string_view kPrefApp = "kellogg";
constexpr std::string_view kDataPrefix = "--data=";
#if defined(__APPLE__)
constexpr std::string_view kMacPsnPrefix = "-psn_";
#endif

void PrintUsage(std::ostream& out) {
  out
    << "Usage: kellogg_inspector [--data <dir>] [--help]\n"
    << "\n"
    << "Debug-only asset inspector for Tony & Friends in Kellogg's Land.\n"
    << "\n"
    << "Options:\n"
    << "  --data <dir>  Directory or file path for original PCKELL.SET\n"
    << "                (searches <exe>/original, ./original, ../original,\n"
    << "                user preferences dir, or prompts with a file dialog).\n"
    << "  -h, --help    Show this help message and exit.\n";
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

#if defined(__APPLE__)
      if (arg.starts_with(kMacPsnPrefix)) {
        continue;
      }
#endif

      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(std::cerr);
      return EXIT_FAILURE;
    }

    config.pref_dir =
      kellogg::platform::PreferencesDirectory(kPrefOrg, kPrefApp);

    if (!explicit_data) {
      const auto candidates =
        kellogg::platform::DefaultDataCandidates(kPrefOrg, kPrefApp);
      config.data_dir =
        kellogg::assets::FloppyArchive::FindDefaultDataDir(candidates);
      config.prompt_open_on_start = config.data_dir.empty();
    }

    kellogg::tools::AssetInspector inspector(std::move(config));
    inspector.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
