#include <SDL3/SDL_main.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "assets/floppy_archive.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/input_state.h"
#include "game/game_session.h"
#include "platform/application.h"
#include "platform/audio_output.h"
#include "platform/file_dialog.h"
#include "platform/system.h"

namespace {

constexpr std::string_view kAppTitle = "Tony & Friends in Kellogg's Land";
constexpr std::string_view kPrefOrg = "Kellogg";
constexpr std::string_view kPrefApp = "kellogg";
constexpr std::string_view kDataFlag = "--data";
constexpr std::string_view kDataPrefix = "--data=";
constexpr std::string_view kHiscoreFlag = "--hiscore";
constexpr std::string_view kHiscorePrefix = "--hiscore=";
#if defined(__APPLE__)
constexpr std::string_view kMacPsnPrefix = "-psn_";
#endif

enum class OptionParseStatus {
  kNotMatched,
  kMatched,
  kMissingValue,
};

OptionParseStatus TryParsePathOption(
  int argc,
  char* argv[],
  int& index,
  std::string_view flag,
  std::string_view prefix,
  std::filesystem::path& out_path
) {
  const std::string_view arg(argv[index]);
  if (arg == flag) {
    if (index + 1 >= argc || std::string_view(argv[index + 1]).empty()) {
      return OptionParseStatus::kMissingValue;
    }

    out_path = kellogg::assets::PathFromUtf8(argv[++index]);
    return OptionParseStatus::kMatched;
  }

  if (arg.starts_with(prefix)) {
    const std::string_view value = arg.substr(prefix.size());
    if (value.empty()) {
      return OptionParseStatus::kMissingValue;
    }

    out_path = kellogg::assets::PathFromUtf8(value);
    return OptionParseStatus::kMatched;
  }

  return OptionParseStatus::kNotMatched;
}

void PrintUsage(std::ostream& out) {
  out << "Usage: kellogg [--data <dir>] [--hiscore <file>] [--sync-display] "
         "[-I] [-R] [-T] [-S] [--help]\n"
      << "\n"
      << "Options:\n"
      << "  --data <dir>      Directory or file path for original PCKELL.SET\n"
      << "                    (searches <exe>/original, ./original, "
         "../original,\n"
      << "                    user preferences dir, or prompts with a file "
         "dialog).\n"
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

constexpr std::string_view kArchiveDialogTitle = "Select original PCKELL.SET";
constexpr std::array<kellogg::platform::FileDialogFilter, 1> kArchiveFilters = {
  {
    {.name = "Kellogg's Land Floppy Archive (PCKELL.SET)", .pattern = "set"},
  }};

enum class ArchiveLoadStatus {
  kLoaded,
  kCanceled,
  kNotFound,
};

ArchiveLoadStatus LoadArchiveOrPrompt(
  const std::filesystem::path& data_dir,
  const std::filesystem::path& pref_dir,
  std::filesystem::path& resolved_archive,
  std::optional<kellogg::assets::FloppyArchive>& out_archive
) {
  if (!data_dir.empty()) {
    resolved_archive = kellogg::assets::FloppyArchive::ResolvePath(data_dir);
    out_archive.emplace(
      kellogg::assets::FloppyArchive::LoadFromFile(resolved_archive)
    );
    return ArchiveLoadStatus::kLoaded;
  }

  const kellogg::platform::OpenFileDialogOptions dialog_options{
    .title = kArchiveDialogTitle,
    .filters = kArchiveFilters,
    .default_location = {},
  };
  const kellogg::platform::FileDialogResult dialog =
    kellogg::platform::PromptForValidFile(
      dialog_options,
      kAppTitle,
      [&](const std::filesystem::path& selected_path) -> std::string {
        resolved_archive =
          kellogg::assets::FloppyArchive::ResolvePath(selected_path);
        try {
          out_archive.emplace(
            kellogg::assets::FloppyArchive::LoadFromFile(resolved_archive)
          );
          (void)kellogg::platform::SaveDataPath(pref_dir, resolved_archive);
          return {};
        } catch (const std::exception& error) {
          resolved_archive.clear();
          const std::string msg =
            std::string(error.what()) +
            "\n\nPlease select the original PCKELL.SET floppy archive.";
          std::cerr << "Error: " << msg << "\n";
          return msg;
        }
      }
    );
  if (dialog.status == kellogg::platform::FileDialogStatus::kSelected) {
    return ArchiveLoadStatus::kLoaded;
  }

  if (dialog.status == kellogg::platform::FileDialogStatus::kCanceled) {
    return ArchiveLoadStatus::kCanceled;
  }

  return ArchiveLoadStatus::kNotFound;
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

      if (
        const OptionParseStatus status =
          TryParsePathOption(argc, argv, i, kDataFlag, kDataPrefix, data_dir);
        status != OptionParseStatus::kNotMatched
      ) {
        if (status == OptionParseStatus::kMissingValue) {
          std::cerr << "Missing value for --data\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

        explicit_data = true;
        continue;
      }

      if (
        const OptionParseStatus status = TryParsePathOption(
          argc,
          argv,
          i,
          kHiscoreFlag,
          kHiscorePrefix,
          game_cfg.hiscore_path
        );
        status != OptionParseStatus::kNotMatched
      ) {
        if (status == OptionParseStatus::kMissingValue) {
          std::cerr << "Missing value for --hiscore\n";
          PrintUsage(std::cerr);
          return EXIT_FAILURE;
        }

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

#if defined(__APPLE__)
      if (arg.starts_with(kMacPsnPrefix)) {
        continue;
      }
#endif

      std::cerr << "Unknown option: " << arg << "\n";
      PrintUsage(std::cerr);
      return EXIT_FAILURE;
    }

    const std::filesystem::path pref_dir =
      kellogg::platform::PreferencesDirectory(kPrefOrg, kPrefApp);

    if (!explicit_data) {
      const auto candidates =
        kellogg::platform::DefaultDataCandidates(kPrefOrg, kPrefApp);
      data_dir = kellogg::assets::FloppyArchive::FindDefaultDataDir(candidates);
    }

    std::optional<kellogg::assets::FloppyArchive> archive;
    switch (
      LoadArchiveOrPrompt(data_dir, pref_dir, resolved_archive, archive)
    ) {
      case ArchiveLoadStatus::kLoaded:
        break;
      case ArchiveLoadStatus::kCanceled:
        return EXIT_SUCCESS;
      case ArchiveLoadStatus::kNotFound: {
        const std::string msg =
          "PCKELL.SET not found. Start with --data <dir> pointing to the "
          "original floppy files.";
        std::cerr << "Error: " << msg << "\n";
        kellogg::platform::ShowErrorMessageBox(kAppTitle, msg);
        return EXIT_FAILURE;
      }
    }

    if (game_cfg.hiscore_path.empty() && !pref_dir.empty()) {
      game_cfg.hiscore_path = pref_dir / "HISCORE.DAT";
    }

    kellogg::audio::TfmxSynthesizer synthesizer(
      kellogg::audio::kDefaultSampleRate
    );
    kellogg::game::GameSession session(
      *archive,
      synthesizer,
      std::move(game_cfg)
    );

    kellogg::platform::AudioOutput* audio_ptr = nullptr;
    kellogg::platform::HostCallbacks callbacks{
      .tick = [&session](
                const kellogg::engine::InputState& input
              ) { session.Tick(input); },
      .render_frame = [&session] -> kellogg::platform::FrameView {
        session.Render();
        return {
          .framebuffer = &session.Framebuffer(),
          .palette = &session.Palette(),
        };
      },
      .should_quit = [&session] { return session.ShouldQuit(); },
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
