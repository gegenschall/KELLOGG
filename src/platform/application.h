#ifndef KELLOGG_PLATFORM_APPLICATION_H_
#define KELLOGG_PLATFORM_APPLICATION_H_

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "engine/tick_clock.h"
#include "engine/viewport.h"

namespace kellogg::platform {

inline constexpr int kDefaultWindowWidth = 960;
inline constexpr int kDefaultWindowHeight = 720;

struct BootFlags {
  bool skip_intro = false;     // -I
  bool skip_rauser = false;    // -R
  bool skip_title = false;     // -T
  bool disable_sound = false;  // -S
};

struct ApplicationConfig {
  std::string title = "Tony & Friends in Kellogg's Land";
  int window_width = kDefaultWindowWidth;
  int window_height = kDefaultWindowHeight;
  engine::TickClockConfig clock = {};
  engine::ScaleMode scale_mode = engine::ScaleMode::kFit;
  bool preserve_crt_aspect = true;
  std::filesystem::path data_dir;
  std::filesystem::path hiscore_path;
  BootFlags boot;
};

class Application {
 public:
  explicit Application(ApplicationConfig config = {});
  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;
  Application(Application&&) = delete;
  Application& operator=(Application&&) = delete;

  void Run();
  bool Iterate();

  [[nodiscard]] std::uint64_t TickCount() const noexcept;
  [[nodiscard]] bool HasArchive() const noexcept;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::platform

#endif
