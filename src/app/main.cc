#include <SDL3/SDL_main.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <string_view>
#include <utility>

#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "game/game_session.h"
#include "game/input_state.h"
#include "platform/application.h"
#include "platform/audio_output.h"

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
      << "  -S                Start with music and SFX muted.\n"
      << "  -h, --help        Show this help message and exit.\n";
}

kellogg::game::InputState ToGameInput(
  const kellogg::platform::InputSnapshot& src
) noexcept {
  return {
    .left = src.left,
    .right = src.right,
    .up = src.up,
    .down = src.down,
    .confirm = src.confirm,
    .back = src.back,
    .special = src.special,
    .left_pressed = src.left_pressed,
    .right_pressed = src.right_pressed,
    .up_pressed = src.up_pressed,
    .down_pressed = src.down_pressed,
    .confirm_pressed = src.confirm_pressed,
    .back_pressed = src.back_pressed,
    .special_pressed = src.special_pressed,
    .any_key_pressed = src.any_key_pressed,
    .typed_char = src.typed_char,
  };
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    std::filesystem::path data_dir;
    bool explicit_data = false;
    kellogg::game::GameSessionConfig game_cfg;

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

        data_dir = argv[++i];
        explicit_data = true;
        continue;
      }

      if (arg.starts_with(kDataPrefix)) {
        data_dir = arg.substr(kDataPrefix.size());
        explicit_data = true;
        continue;
      }

      if (arg == "--hiscore") {
        if (i + 1 >= argc) {
          std::cerr << "Missing value for --hiscore\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        game_cfg.hiscore_path = argv[++i];
        continue;
      }

      if (arg.starts_with(kHiscorePrefix)) {
        game_cfg.hiscore_path = arg.substr(kHiscorePrefix.size());
        continue;
      }

      if (arg == "-I" || arg == "-i") {
        game_cfg.boot.skip_intro = true;
        continue;
      }

      if (arg == "-R" || arg == "-r") {
        game_cfg.boot.skip_rauser = true;
        continue;
      }

      if (arg == "-T" || arg == "-t") {
        game_cfg.boot.skip_title = true;
        continue;
      }

      if (arg == "-S") {
        game_cfg.boot.disable_sound = true;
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
          data_dir = default_dir;
          break;
        }
      }
    }

    if (data_dir.empty()) {
      std::cerr << "PCKELL.SET not found; pass --data <dir>\n";
      return EXIT_FAILURE;
    }

    const auto archive = kellogg::assets::FloppyArchive::LoadFromFile(
      kellogg::assets::FloppyArchive::ResolvePath(data_dir)
    );
    kellogg::audio::TfmxSynthesizer synthesizer(
      kellogg::audio::kDefaultSampleRate
    );
    kellogg::game::GameSession session(
      archive,
      synthesizer,
      std::move(game_cfg)
    );

    kellogg::platform::ApplicationConfig app_cfg;
    kellogg::platform::HostCallbacks callbacks{
      .tick = [&session](
                const kellogg::platform::InputSnapshot& input
              ) { session.Tick(ToGameInput(input)); },
      .render_frame = [&session]() -> kellogg::platform::FrameView {
        session.Render();
        return {
          .framebuffer = &session.Framebuffer(),
          .palette = &session.Palette(),
        };
      },
      .should_quit = [&session]() { return session.ShouldQuit(); },
    };

    // Declaration order guarantees AudioOutput is destroyed before Application
    // (which calls SDL_Quit()) and before synthesizer/session.
    kellogg::platform::Application app(
      std::move(app_cfg),
      std::move(callbacks)
    );
    const kellogg::platform::AudioOutput audio_output(
      [&synthesizer](std::span<std::int16_t> pcm) {
        synthesizer.RenderStereoS16(pcm);
      },
      synthesizer.SampleRate()
    );
    if (!audio_output.IsOpen()) {
      std::cerr << "Warning: audio output unavailable ("
                << audio_output.LastError() << ")\n";
    }

    app.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
