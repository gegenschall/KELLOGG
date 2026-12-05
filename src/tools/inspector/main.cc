#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

#include "tools/inspector/asset_inspector.h"

namespace {

constexpr std::string_view kDataPrefix = "--data=";

void PrintUsage(std::ostream& out) {
  out
    << "Usage: kellogg_inspector [--data <dir>] [--help]\n"
    << "\n"
    << "Debug-only asset inspector for Tony & Friends in Kellogg's Land.\n"
    << "\n"
    << "Options:\n"
    << "  --data <dir>  Directory containing original PCKELL.SET floppy file\n"
    << "                (defaults to ./original or ../original if present).\n"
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
        if (i + 1 >= argc) {
          std::cerr << "Missing value for --data\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        config.data_dir = argv[++i];
        explicit_data = true;
        continue;
      }

      if (arg.starts_with(kDataPrefix)) {
        config.data_dir = arg.substr(kDataPrefix.size());
        explicit_data = true;
        continue;
      }

      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(std::cerr);
      return EXIT_FAILURE;
    }

    if (!explicit_data) {
      for (const char* candidate : {"original", "../original"}) {
        const std::filesystem::path default_dir(candidate);
        if (std::filesystem::is_regular_file(default_dir / "PCKELL.SET")) {
          config.data_dir = default_dir;
          break;
        }
      }
    }

    kellogg::tools::AssetInspector inspector(std::move(config));
    inspector.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
