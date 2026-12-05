#include "game/screen_navigator.h"

#include <utility>

#include "engine/framebuffer.h"

namespace kellogg::game {

void ScreenNavigator::SetImmediatePalette(
  const engine::RgbaPalette& palette
) noexcept {
  stage_ = Stage::kIdle;
  on_swap_ = nullptr;
  hold_remaining_ = 0;
  fader_.SetImmediate(palette);
}

void ScreenNavigator::StartFadeIn(
  const engine::RgbaPalette& target,
  int duration_frames,
  bool allow_skip
) noexcept {
  on_swap_ = nullptr;
  hold_remaining_ = 0;
  spec_ = TransitionSpec::Fade(0, duration_frames, allow_skip);

  if (duration_frames <= 0) {
    fader_.SetImmediate(target);
    stage_ = Stage::kIdle;
    return;
  }

  fader_.SetImmediate(engine::RgbaPalette{});
  fader_.StartFadeTo(target, duration_frames);
  stage_ = Stage::kFadingIn;
}

void ScreenNavigator::TransitionTo(
  const engine::RgbaPalette& current_palette,
  TransitionSpec spec,
  SwapCallback on_swap
) {
  spec_ = spec;
  on_swap_ = std::move(on_swap);
  hold_remaining_ = spec_.hold_black_frames;

  if (spec_.fade_out_frames > 0) {
    fader_.SetImmediate(current_palette);
    if (spec_.fade_mask.has_value()) {
      fader_.StartFadeOut(spec_.fade_out_frames, *spec_.fade_mask);
    } else {
      fader_.StartFadeOut(spec_.fade_out_frames);
    }

    stage_ = Stage::kFadingOut;
    return;
  }

  if (hold_remaining_ > 0) {
    fader_.SetImmediate(engine::RgbaPalette{});
    stage_ = Stage::kHoldingBlack;
    return;
  }

  PerformSwap();
}

void ScreenNavigator::PerformSwap() {
  engine::RgbaPalette target{};
  if (on_swap_) {
    SwapCallback cb = std::move(on_swap_);
    on_swap_ = nullptr;
    target = cb();
  }

  if (spec_.fade_in_frames > 0) {
    if (!spec_.fade_mask.has_value()) {
      fader_.SetImmediate(engine::RgbaPalette{});
    }

    fader_.StartFadeTo(target, spec_.fade_in_frames);
    stage_ = Stage::kFadingIn;
  } else {
    fader_.SetImmediate(target);
    stage_ = Stage::kIdle;
  }
}

bool ScreenNavigator::Step(bool skip_requested) {
  if (stage_ == Stage::kIdle) {
    return false;
  }

  if (skip_requested && spec_.allow_skip) {
    if (stage_ == Stage::kFadingOut || stage_ == Stage::kHoldingBlack) {
      spec_.fade_in_frames = 0;
      PerformSwap();
    } else if (stage_ == Stage::kFadingIn) {
      while (fader_.Active()) {
        fader_.Step();
      }

      stage_ = Stage::kIdle;
    }

    return true;
  }

  switch (stage_) {
    case Stage::kFadingOut:
      fader_.Step();
      if (!fader_.Active()) {
        if (hold_remaining_ > 0) {
          stage_ = Stage::kHoldingBlack;
        } else {
          PerformSwap();
        }
      }

      return true;

    case Stage::kHoldingBlack:
      --hold_remaining_;
      if (hold_remaining_ <= 0) {
        PerformSwap();
      }

      return true;

    case Stage::kFadingIn:
      fader_.Step();
      if (!fader_.Active()) {
        stage_ = Stage::kIdle;
      }

      return true;

    case Stage::kIdle:
      return false;
  }

  return false;
}

void ScreenNavigator::Cancel() noexcept {
  stage_ = Stage::kIdle;
  on_swap_ = nullptr;
  hold_remaining_ = 0;
}

}  // namespace kellogg::game
