#include <SDL3/SDL_main.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "game/game_session.h"
#include "game/input_state.h"
#include "platform/application.h"
#include "platform/audio_output.h"
#include "platform/system.h"

namespace {

constexpr std::string_view kAppTitle = "Tony & Friends in Kellogg's Land";
constexpr std::string_view kPrefOrg = "Kellogg";
constexpr std::string_view kPrefApp = "kellogg";
constexpr std::string_view kDataPrefix = "--data=";
constexpr std::string_view kHiscorePrefix = "--hiscore=";

void PrintUsage(std::ostream& out) {
  out << "Usage: kellogg [--data <dir>] [--hiscore <file>] [--sync-display] "
         "[-I] [-R] [-T] [-S] [--help]\n"
      << "\n"
      << "Options:\n"
      << "  --data <dir>      Directory containing original PCKELL.SET floppy "
         "file\n"
      << "                    (searches <exe>/original, ./original, "
         "../original,\n"
      << "                    and user preferences dir by default).\n"
      << "  --hiscore <file>  Path to HISCORE.DAT save file.\n"
      << "  --sync-display    Step one tick per display refresh (smooth 60 Hz "
         "scroll).\n"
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
  kellogg::game::InputState dst{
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
    .pause_pressed = src.pause_pressed,
    .any_key_pressed = src.any_key_pressed,
    .digit_pressed = src.digit_pressed,
  };
  for (std::uint8_t i = 0; i < src.typed_count; ++i) {
    dst.PushTypedChar(src.typed_chars[i]);
  }

  return dst;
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
  std::filesystem::path resolved_archive;
  try {
    std::filesystem::path data_dir;
    bool explicit_data = false;
    kellogg::game::GameSessionConfig game_cfg;
    kellogg::platform::ApplicationConfig app_cfg;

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

        data_dir = kellogg::assets::PathFromUtf8(argv[++i]);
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

        data_dir = kellogg::assets::PathFromUtf8(value);
        explicit_data = true;
        continue;
      }

      if (arg == "--hiscore") {
        if (i + 1 >= argc || std::string_view(argv[i + 1]).empty()) {
          std::cerr << "Missing value for --hiscore\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        game_cfg.hiscore_path = kellogg::assets::PathFromUtf8(argv[++i]);
        continue;
      }

      if (arg.starts_with(kHiscorePrefix)) {
        const std::string_view value = arg.substr(kHiscorePrefix.size());
        if (value.empty()) {
          std::cerr << "Missing value for --hiscore\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        game_cfg.hiscore_path = kellogg::assets::PathFromUtf8(value);
        continue;
      }

      if (arg == "--sync-display") {
        app_cfg.lock_to_display_refresh = true;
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
      const auto candidates = DefaultDataCandidates();
      data_dir = kellogg::assets::FloppyArchive::FindDefaultDataDir(candidates);
    }

    if (data_dir.empty()) {
      const std::string msg =
        "PCKELL.SET not found. Start with --data <dir> pointing to the "
        "original floppy files.";
      std::cerr << "Error: " << msg << "\n";
      kellogg::platform::ShowErrorMessageBox(kAppTitle, msg);
      return EXIT_FAILURE;
    }

    resolved_archive = kellogg::assets::FloppyArchive::ResolvePath(data_dir);
    const auto archive =
      kellogg::assets::FloppyArchive::LoadFromFile(resolved_archive);
    kellogg::audio::TfmxSynthesizer synthesizer(
      kellogg::audio::kDefaultSampleRate
    );
    kellogg::game::GameSession session(
      archive,
      synthesizer,
      std::move(game_cfg)
    );

    kellogg::platform::AudioOutput* audio_ptr = nullptr;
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
      .on_pause_changed =
        [&audio_ptr](bool paused) {
          if (audio_ptr != nullptr) {
            audio_ptr->SetPaused(paused);
          }
        },
    };

    // Declaration order guarantees AudioOutput is destroyed before Application
    // (which calls SDL_Quit()) and before synthesizer/session. Opening audio
    // paused lets Application resume it on the first Iterate() after the window
    // and renderer are ready.
    kellogg::platform::Application app(
      std::move(app_cfg),
      std::move(callbacks)
    );
    kellogg::platform::AudioOutput audio_output(
      [&synthesizer](std::span<std::int16_t> pcm) {
        synthesizer.RenderStereoS16(pcm);
      },
      synthesizer.SampleRate(),
      /*start_paused=*/true
    );
    audio_ptr = &audio_output;
    if (!audio_output.IsOpen()) {
      std::cerr << "Warning: audio output unavailable ("
                << audio_output.LastError() << ")\n";
    }

    app.Run();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::string msg = error.what();
    if (!resolved_archive.empty()) {
      msg += "\n\nData path: " + kellogg::assets::PathToUtf8(resolved_archive);
    }

    msg += "\nStart with --data <dir> containing PCKELL.SET.";
    std::cerr << "Error: " << msg << "\n";
    kellogg::platform::ShowErrorMessageBox(kAppTitle, msg);
    return EXIT_FAILURE;
  }
}
