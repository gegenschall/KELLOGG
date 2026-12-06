#ifndef KELLOGG_PLATFORM_APPLICATION_H_
#define KELLOGG_PLATFORM_APPLICATION_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "engine/tick_clock.h"

namespace kellogg::platform {

inline constexpr int kDefaultWindowWidth = 960;
inline constexpr int kDefaultWindowHeight = 720;
inline constexpr std::size_t kMaxTypedCharsPerTick =
  engine::kMaxTypedCharsPerTick;

using InputSnapshot = engine::InputState;

struct FrameView {
  const engine::Framebuffer* framebuffer = nullptr;
  const engine::RgbaPalette* palette = nullptr;
};

struct HostCallbacks {
  // Called once per simulation tick with the latest input snapshot.
  std::function<void(const InputSnapshot&)> tick;
  // Called once per video present (after catch-up ticks) to render and return
  // the indexed framebuffer and RGBA palette to upload. Required.
  std::function<FrameView()> render_frame;
  // Checked after each tick; returning true ends the application loop.
  std::function<bool()> should_quit;
  // Optional notification invoked on startup and whenever the window pauses or
  // resumes due to focus loss, minimization, or occlusion.
  std::function<void(bool paused)> on_pause_changed;
};

struct ApplicationConfig {
  std::string title = "Tony & Friends in Kellogg's Land";
  int window_width = kDefaultWindowWidth;
  int window_height = kDefaultWindowHeight;
  engine::TickClockConfig clock = {};
  // When true, advances one simulation tick per display present (vsync-paced)
  // instead of fixed 70 Hz accumulation, eliminating 70-on-60 Hz scroll judder.
  bool lock_to_display_refresh = false;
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
