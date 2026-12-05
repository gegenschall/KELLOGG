#ifndef KELLOGG_GAME_SCREEN_NAVIGATOR_H_
#define KELLOGG_GAME_SCREEN_NAVIGATOR_H_

#include <cstdint>
#include <functional>
#include <optional>

#include "engine/framebuffer.h"
#include "engine/palette_fader.h"

namespace kellogg::game {

// Declarative specification for screen-to-screen transitions.
struct TransitionSpec {
  int fade_out_frames = 0;    // 0 = instant cut
  int hold_black_frames = 0;  // black gap between outgoing and incoming screen
  int fade_in_frames = 0;     // 0 = immediate palette on incoming screen
  std::optional<engine::PaletteMask> fade_mask;  // empty = fade all entries
  bool allow_skip = false;  // confirm input completes the active fade

  [[nodiscard]] static constexpr TransitionSpec Cut() noexcept {
    return {};
  }

  [[nodiscard]] static constexpr TransitionSpec Fade(
    int out_frames,
    int in_frames,
    bool allow_skip = false
  ) noexcept {
    return {
      .fade_out_frames = out_frames,
      .hold_black_frames = 0,
      .fade_in_frames = in_frames,
      .fade_mask = std::nullopt,
      .allow_skip = allow_skip,
    };
  }

  [[nodiscard]] static constexpr TransitionSpec FadeThroughBlack(
    int out_frames,
    int hold_frames,
    int in_frames,
    bool allow_skip = false
  ) noexcept {
    return {
      .fade_out_frames = out_frames,
      .hold_black_frames = hold_frames,
      .fade_in_frames = in_frames,
      .fade_mask = std::nullopt,
      .allow_skip = allow_skip,
    };
  }
};

// Drives declarative screen-to-screen palette transitions:
//   FadeOut -> HoldBlack -> SwapCallback -> FadeIn -> Idle.
class ScreenNavigator {
 public:
  // Invoked at the swap point; must enter the next screen and return its
  // target RGBA palette.
  using SwapCallback = std::function<engine::RgbaPalette()>;

  void SetImmediatePalette(const engine::RgbaPalette& palette) noexcept;
  void StartFadeIn(
    const engine::RgbaPalette& target,
    int duration_frames,
    bool allow_skip = false
  ) noexcept;

  void TransitionTo(
    const engine::RgbaPalette& current_palette,
    TransitionSpec spec,
    SwapCallback on_swap
  );

  // Advances the active transition by one 70 Hz tick. Returns true while a
  // transition is in progress (consuming normal screen input).
  bool Step(bool skip_requested);

  // Aborts any active transition and drops the pending swap callback, leaving
  // the fader at its current palette; the caller must enter the next screen
  // and set its palette directly.
  void Cancel() noexcept;

  [[nodiscard]] bool IsTransitioning() const noexcept {
    return stage_ != Stage::kIdle;
  }

  [[nodiscard]] bool AllowsSkip() const noexcept {
    return spec_.allow_skip;
  }

  [[nodiscard]] const engine::RgbaPalette& CurrentPalette() const noexcept {
    return fader_.Current();
  }

 private:
  enum class Stage : std::uint8_t {
    kIdle,
    kFadingOut,
    kHoldingBlack,
    kFadingIn,
  };

  void PerformSwap();

  engine::PaletteFader fader_;
  Stage stage_ = Stage::kIdle;
  TransitionSpec spec_{};
  int hold_remaining_ = 0;
  SwapCallback on_swap_;
};

}  // namespace kellogg::game

#endif
