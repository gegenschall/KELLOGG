#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

#include "platform/application.h"

namespace {

constexpr std::string_view kDataPrefix = "--data=";
constexpr std::string_view kHiscorePrefix = "--hiscore=";

void PrintUsage(std::ostream& out) {
  out << "Usage: kellogg [--data <dir>] [--hiscore <file>] [-I] [-R] [-T] [-S] "
         "[--help]\n"
      << "\n"
      << "Options:\n"
      << "  --data <dir>      Directory containing original PCKELL.SET floppy "
         "file\n"
      << "                    (defaults to ./original or ../original if "
         "present).\n"
      << "  --hiscore <file>  Path to HISCORE.DAT save file.\n"
      << "  -I, -i            Skip the entire intro sequence straight to Main "
         "Menu.\n"
      << "  -R, -r            Skip the Rauser Advertainment intro logo.\n"
      << "  -T, -t            Skip the hi-res title screen illustration.\n"
      << "  -S                Disable sound playback.\n"
      << "  -h, --help        Show this help message and exit.\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    kellogg::platform::ApplicationConfig config;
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

      if (arg == "--hiscore") {
        if (i + 1 >= argc) {
          std::cerr << "Missing value for --hiscore\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        config.hiscore_path = argv[++i];
        continue;
      }

      if (arg.starts_with(kHiscorePrefix)) {
        config.hiscore_path = arg.substr(kHiscorePrefix.size());
        continue;
      }

      if (arg == "-I" || arg == "-i") {
        config.boot.skip_intro = true;
        continue;
      }

      if (arg == "-R" || arg == "-r") {
        config.boot.skip_rauser = true;
        continue;
      }

      if (arg == "-T" || arg == "-t") {
        config.boot.skip_title = true;
        continue;
      }

      if (arg == "-S") {
        config.boot.disable_sound = true;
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

    kellogg::platform::Application app(std::move(config));
    app.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
