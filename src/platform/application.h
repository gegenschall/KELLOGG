#ifndef KELLOGG_PLATFORM_APPLICATION_H_
#define KELLOGG_PLATFORM_APPLICATION_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "engine/framebuffer.h"
#include "engine/tick_clock.h"
#include "engine/viewport.h"

namespace kellogg::platform {

inline constexpr int kDefaultWindowWidth = 960;
inline constexpr int kDefaultWindowHeight = 720;

// Platform-neutral per-tick input snapshot produced by the SDL3 shell.
struct InputSnapshot {
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
  bool confirm = false;
  bool back = false;
  bool special = false;

  bool left_pressed = false;
  bool right_pressed = false;
  bool up_pressed = false;
  bool down_pressed = false;
  bool confirm_pressed = false;
  bool back_pressed = false;
  bool special_pressed = false;
  bool any_key_pressed = false;

  char typed_char = '\0';

  void ClearEdges() noexcept {
    left_pressed = false;
    right_pressed = false;
    up_pressed = false;
    down_pressed = false;
    confirm_pressed = false;
    back_pressed = false;
    special_pressed = false;
    any_key_pressed = false;
    typed_char = '\0';
  }
};

struct FrameView {
  const engine::Framebuffer* framebuffer = nullptr;
  const engine::RgbaPalette* palette = nullptr;
};

struct HostCallbacks {
  // Called once per fixed 70 Hz tick with the latest input snapshot.
  std::function<void(const InputSnapshot&)> tick;
  // Called once per video present (after catch-up ticks) to render and return
  // the indexed framebuffer and RGBA palette to upload. Required.
  std::function<FrameView()> render_frame;
  // Checked after each tick; returning true ends the application loop.
  std::function<bool()> should_quit;
};

struct ApplicationConfig {
  std::string title = "Tony & Friends in Kellogg's Land";
  int window_width = kDefaultWindowWidth;
  int window_height = kDefaultWindowHeight;
  engine::TickClockConfig clock = {};
  engine::ScaleMode scale_mode = engine::ScaleMode::kFit;
  bool preserve_crt_aspect = true;
};

class Application {
 public:
  Application(ApplicationConfig config, HostCallbacks callbacks);
  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;
  Application(Application&&) = delete;
  Application& operator=(Application&&) = delete;

  void Run();
  bool Iterate();

  [[nodiscard]] std::uint64_t TickCount() const noexcept;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace kellogg::platform

#endif
