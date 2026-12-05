#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

#include "platform/application.h"

namespace {

void PrintUsage(std::ostream& out) {
  out << "Usage: kellogg [--help]\n"
      << "\n"
      << "Options:\n"
      << "  -h, --help  Show this help message and exit.\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    for (int i = 1; i < argc; ++i) {
      const std::string_view arg(argv[i]);
      if (arg == "-h" || arg == "--help") {
        PrintUsage(std::cout);
        return EXIT_SUCCESS;
      }
      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(std::cerr);
      return EXIT_FAILURE;
    }

    kellogg::platform::Application app;
    app.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
