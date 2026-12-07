#include "game/intro_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "assets/asset_types.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_session.h"
#include "game/game_strings.h"
#include "game/screen_helpers.h"
#include "game/screen_navigator.h"
#include "presentation/palette.h"
#include "presentation/surface_views.h"

namespace kellogg::game {
namespace {

// Mode 12h (640x480) geometry for Rauser Advertainment intro (FUN_1008_157d).
constexpr int kRauserWidth = 640;
constexpr int kRauserHeight = 480;
constexpr int kRauser1TargetY = 186;
constexpr int kRauser2TargetY = 248;
constexpr int kRauser3TargetY = 178;
constexpr int kRauser3GapX = 8;
constexpr int kRauserSlideOffsetY = 160;
constexpr int kRauser3StartFrame = 14;
constexpr int kRauserRevealFrames = 54;
constexpr int kRauserMusicFrame = 45;
constexpr int kRauserFlashFrames = 4;
constexpr int kRauserFadeBackFrames = 20;
constexpr int kRauserHoldFrames = 100;

constexpr int kRauserPhaseReveal = 0;
constexpr int kRauserPhaseFlash = 1;
constexpr int kRauserPhaseFadeBack = 2;
constexpr int kRauserPhaseHold = 3;
constexpr int kKelloggsPhaseWhiteHold = 0;
constexpr int kKelloggsPhaseFade = 1;
constexpr int kKelloggsPhaseHold = 2;

// Exact 70 Hz timings from FUN_1008_1305, FUN_1008_17a6, FUN_1008_0bdb.
constexpr int kLogoFadeFrames = 20;
constexpr int kBlackHoldFrames = 70;
constexpr int kFactor5HoldFrames = 280;
constexpr int kKelloggsWhiteHoldFrames = 105;  // 70 + 35 frames before reveal
constexpr int kKelloggsFadeFrames = 70;
constexpr int kKelloggsHoldFrames = 100;
constexpr int kNoticeFadeFrames = 35;

constexpr int kKelloggsWhiteStart = 0x20;
constexpr int kKelloggsWhiteEnd = 0x2F;
constexpr std::uint8_t kChannelMax = 255;

// Exact Mode X Hi-Res framebuffer (360x480) from FUN_1000_211c / CRTC[0x01]=89.
// The 320x480 KELL256A..D artwork sits centered inside 360x480, giving the
// authentic 1.78:1 Mode X pixel aspect ratio when displayed in a 4:3 frame.
constexpr int kTitleModeWidth = 360;
constexpr int kTitleModeHeight = 480;
constexpr int kTitleHalfHeight = 240;
constexpr int kTitleWipeStride = 2;

constexpr engine::RgbaColor kWhiteRgba{
  kChannelMax,
  kChannelMax,
  kChannelMax,
  kChannelMax,
};

engine::RgbaPalette MakeSolidPalette(engine::RgbaColor color) noexcept {
  engine::RgbaPalette pal{};
  pal.fill(color);
  return pal;
}

}  // namespace

IntroSequence::IntroSequence(
  const assets::IntroAssets& intro_assets,
  const assets::MenuAssets& menu_assets,
  const assets::SmallFontAssets& small_font,
  const GameStrings& strings,
  const BootOptions& boot,
  AudioController& audio,
  ScreenNavigator& navigator
) noexcept
    : intro_assets_(intro_assets),
      menu_assets_(menu_assets),
      small_font_(small_font),
      strings_(strings),
      boot_(boot),
      audio_(audio),
      navigator_(navigator) {}

void IntroSequence::Start() {
  if (boot_.skip_rauser) {
    navigator_.SetImmediatePalette(EnterFactor5());
  } else {
    navigator_.SetImmediatePalette(EnterRauser());
  }
}

engine::RgbaPalette IntroSequence::EnterRauser() {
  screen_ = GameScreen::kIntroRauser;
  tick_ = 0;
  phase_ = 0;
  const engine::RgbaPalette pal =
    presentation::ToRgbaPalette(intro_assets_.rauser1.palette);
  local_fader_.SetImmediate(pal);
  return pal;
}

engine::RgbaPalette IntroSequence::EnterFactor5() {
  screen_ = GameScreen::kIntroFactor5;
  tick_ = 0;
  phase_ = 0;
  // Original FUN_1008_1305 starts TITEL2 subsong 1 BEFORE the 70-frame black
  // lead-in so the swoosh swells during black and climaxes across the logo.
  audio_.PlayTrack(audio::MusicTrack::kFactor5Logo, false);
  const engine::RgbaPalette black{};
  local_fader_.SetImmediate(black);
  return black;
}

engine::RgbaPalette IntroSequence::EnterKelloggs() {
  screen_ = GameScreen::kIntroKelloggs;
  tick_ = 0;
  phase_ = 0;
  audio_.PlayTrack(audio::MusicTrack::kTitleMenu, true);

  engine::RgbaPalette initial =
    presentation::ToRgbaPalette(intro_assets_.kelloggs.palette);
  for (int i = kKelloggsWhiteStart; i <= kKelloggsWhiteEnd; ++i) {
    initial[static_cast<std::size_t>(i)] = kWhiteRgba;
  }

  local_fader_.SetImmediate(initial);
  return initial;
}

engine::RgbaPalette IntroSequence::EnterTitle() {
  screen_ = GameScreen::kIntroTitle;
  tick_ = 0;
  phase_ = 0;
  const engine::RgbaPalette pal =
    presentation::ToRgbaPalette(intro_assets_.title_screen.palette);
  local_fader_.SetImmediate(pal);
  return pal;
}

engine::RgbaPalette IntroSequence::EnterNotice() {
  screen_ = GameScreen::kIntroNotice;
  tick_ = 0;
  phase_ = 0;
  audio_.PlayTrack(audio::MusicTrack::kTitleMenu, true);
  const engine::RgbaPalette pal =
    presentation::ToRgbaPalette(menu_assets_.background.palette);
  local_fader_.SetImmediate(pal);
  return pal;
}

void IntroSequence::Render(engine::Framebuffer& framebuffer) const {
  switch (screen_) {
    case GameScreen::kIntroRauser:
      RenderRauser(framebuffer);
      break;
    case GameScreen::kIntroFactor5:
      RenderFactor5(framebuffer);
      break;
    case GameScreen::kIntroKelloggs:
      RenderKelloggs(framebuffer);
      break;
    case GameScreen::kIntroTitle:
      RenderTitle(framebuffer);
      break;
    case GameScreen::kIntroNotice:
      RenderNotice(framebuffer);
      break;
    default:
      break;
  }
}

void IntroSequence::RenderRauser(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(framebuffer, kRauserWidth, kRauserHeight);
  framebuffer.Clear(0);
  engine::Blitter blitter(framebuffer);

  const int progress =
    phase_ == 0 ? std::min(tick_, kRauserRevealFrames) : kRauserRevealFrames;
  const int remaining = kRauserRevealFrames - progress;
  const int slide_dy = (kRauserSlideOffsetY * remaining) / kRauserRevealFrames;

  const int x1 = (kRauserWidth - intro_assets_.rauser1.width) / 2;
  const int x2 = (kRauserWidth - intro_assets_.rauser2.width) / 2;
  const int x3 = x1 + intro_assets_.rauser1.width + kRauser3GapX;

  blitter.BlitOpaque(
    presentation::AsSurface(intro_assets_.rauser1),
    x1,
    kRauser1TargetY - slide_dy
  );
  blitter.BlitOpaque(
    presentation::AsSurface(intro_assets_.rauser2),
    x2,
    kRauser2TargetY + slide_dy
  );

  if (progress >= kRauser3StartFrame) {
    const int span = kRauserRevealFrames - kRauser3StartFrame;
    const int r3_progress = progress - kRauser3StartFrame;
    const int vis_h3 = (intro_assets_.rauser3.height * r3_progress) / span;
    if (vis_h3 > 0) {
      blitter.BlitOpaque(
        presentation::AsSurface(intro_assets_.rauser3),
        {0, 0, intro_assets_.rauser3.width, vis_h3},
        x3,
        kRauser3TargetY
      );
    }
  }
}

void IntroSequence::RenderFactor5(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  framebuffer.Clear(0);
  engine::Blitter blitter(framebuffer);
  blitter.BlitOpaque(presentation::AsSurface(intro_assets_.factor5), 0, 0);
}

void IntroSequence::RenderKelloggs(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  framebuffer.Clear(0);
  engine::Blitter blitter(framebuffer);
  blitter.BlitOpaque(presentation::AsSurface(intro_assets_.kelloggs), 0, 0);
}

void IntroSequence::RenderTitle(engine::Framebuffer& framebuffer) const {
  // Original 2-pass opposing interlaced curtain wipe (FUN_1008_17a6):
  // Pass 1: top half downward (even rows) & bottom half upward (odd rows).
  // Pass 2: bottom half downward (even rows) & top half upward (odd rows).
  EnsureFramebufferSize(framebuffer, kTitleModeWidth, kTitleModeHeight);
  framebuffer.Clear(0);
  engine::Blitter blitter(framebuffer);
  const engine::SurfaceView view =
    presentation::AsSurface(intro_assets_.title_screen);
  const int w = intro_assets_.title_screen.width;
  const int h = intro_assets_.title_screen.height;
  const int offset_x = (kTitleModeWidth - w) / 2;
  const int pass_steps = kTitleHalfHeight / kTitleWipeStride;

  const int pass1_steps = std::min(tick_, pass_steps);
  for (int step = 0; step < pass1_steps; ++step) {
    const int y_top = step * kTitleWipeStride;
    const int y_bot = (h - 1) - (step * kTitleWipeStride);
    blitter.BlitOpaque(view, {0, y_top, w, 1}, offset_x, y_top);
    blitter.BlitOpaque(view, {0, y_bot, w, 1}, offset_x, y_bot);
  }

  const int pass2_steps =
    tick_ > pass_steps ? std::min(tick_ - pass_steps, pass_steps) : 0;
  for (int step = 0; step < pass2_steps; ++step) {
    const int y_bot = kTitleHalfHeight + (step * kTitleWipeStride);
    const int y_top = (kTitleHalfHeight - 1) - (step * kTitleWipeStride);
    blitter.BlitOpaque(view, {0, y_bot, w, 1}, offset_x, y_bot);
    blitter.BlitOpaque(view, {0, y_top, w, 1}, offset_x, y_top);
  }
}

void IntroSequence::RenderNotice(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, menu_assets_, false);
  DrawCompactLines(blitter, small_font_, strings_.freeware_notice);
}

bool IntroSequence::Tick(const engine::InputState& input) {
  switch (screen_) {
    case GameScreen::kIntroRauser:
      if (input.confirm_pressed) {
        navigator_.TransitionTo(
          local_fader_.Current(),
          TransitionSpec::Fade(kLogoFadeFrames, 0, true),
          [this]() { return EnterFactor5(); }
        );
        return false;
      }

      ++tick_;
      if (phase_ == 0 && tick_ == kRauserMusicFrame) {
        audio_.PlayTrack(audio::MusicTrack::kRauserLogo, false);
      }

      if (phase_ == kRauserPhaseReveal && tick_ >= kRauserRevealFrames) {
        phase_ = kRauserPhaseFlash;
        tick_ = 0;
        local_fader_.SetImmediate(MakeSolidPalette(kWhiteRgba));
      } else if (phase_ == kRauserPhaseFlash && tick_ >= kRauserFlashFrames) {
        phase_ = kRauserPhaseFadeBack;
        tick_ = 0;
        local_fader_.StartFadeTo(
          presentation::ToRgbaPalette(intro_assets_.rauser1.palette),
          kRauserFadeBackFrames
        );
      } else if (phase_ == kRauserPhaseFadeBack && !local_fader_.Active()) {
        // Original FUN_1008_157d runs the 100-frame hold AFTER FUN_1000_261a
        // finishes fading back from white.
        phase_ = kRauserPhaseHold;
        tick_ = 0;
      } else if (phase_ == kRauserPhaseHold && tick_ >= kRauserHoldFrames) {
        navigator_.TransitionTo(
          local_fader_.Current(),
          TransitionSpec::Fade(kLogoFadeFrames, 0, true),
          [this]() { return EnterFactor5(); }
        );
        return false;
      }

      local_fader_.Step();
      return false;

    case GameScreen::kIntroFactor5:
      if (input.confirm_pressed) {
        const int out_frames = phase_ == 0 ? 0 : kLogoFadeFrames;
        navigator_.TransitionTo(
          local_fader_.Current(),
          TransitionSpec::Fade(out_frames, kLogoFadeFrames, true),
          [this]() { return EnterKelloggs(); }
        );
        return false;
      }

      ++tick_;
      if (phase_ == 0 && tick_ >= kBlackHoldFrames) {
        phase_ = 1;
        tick_ = 0;
        const engine::RgbaPalette pal =
          presentation::ToRgbaPalette(intro_assets_.factor5.palette);
        local_fader_.SetImmediate(pal);
        navigator_.StartFadeIn(pal, kLogoFadeFrames, true);
      } else if (phase_ == 1 && tick_ >= kFactor5HoldFrames) {
        navigator_.TransitionTo(
          local_fader_.Current(),
          TransitionSpec::Fade(kLogoFadeFrames, kLogoFadeFrames, true),
          [this]() { return EnterKelloggs(); }
        );
      }

      return false;

    case GameScreen::kIntroKelloggs:
      if (input.confirm_pressed) {
        if (boot_.skip_title) {
          navigator_.TransitionTo(
            local_fader_.Current(),
            TransitionSpec::Fade(kLogoFadeFrames, kNoticeFadeFrames, true),
            [this]() { return EnterNotice(); }
          );
        } else {
          navigator_.TransitionTo(
            local_fader_.Current(),
            TransitionSpec::FadeThroughBlack(
              kLogoFadeFrames,
              kBlackHoldFrames,
              0,
              true
            ),
            [this]() { return EnterTitle(); }
          );
        }

        return false;
      }

      ++tick_;
      local_fader_.Step();

      if (
        phase_ == kKelloggsPhaseWhiteHold && tick_ >= kKelloggsWhiteHoldFrames
      ) {
        phase_ = kKelloggsPhaseFade;
        tick_ = 0;
        local_fader_.StartFadeTo(
          presentation::ToRgbaPalette(intro_assets_.kelloggs.palette),
          kKelloggsFadeFrames
        );
      } else if (phase_ == kKelloggsPhaseFade && !local_fader_.Active()) {
        // Original FUN_1008_17a6 runs the 100-frame hold AFTER FUN_1000_261a
        // finishes the 70-frame palette cross-fade.
        phase_ = kKelloggsPhaseHold;
        tick_ = 0;
      } else if (phase_ == kKelloggsPhaseHold && tick_ >= kKelloggsHoldFrames) {
        if (boot_.skip_title) {
          navigator_.TransitionTo(
            local_fader_.Current(),
            TransitionSpec::Fade(kLogoFadeFrames, kNoticeFadeFrames, true),
            [this]() { return EnterNotice(); }
          );
        } else {
          navigator_.TransitionTo(
            local_fader_.Current(),
            TransitionSpec::FadeThroughBlack(
              kLogoFadeFrames,
              kBlackHoldFrames,
              0,
              true
            ),
            [this]() { return EnterTitle(); }
          );
        }
      }

      return false;

    case GameScreen::kIntroTitle: {
      const int wipe_done_ticks = kTitleHalfHeight;
      if (
        input.confirm_pressed ||
        (tick_ >= wipe_done_ticks && input.any_key_pressed)
      ) {
        navigator_.TransitionTo(
          local_fader_.Current(),
          TransitionSpec::Fade(kLogoFadeFrames, kNoticeFadeFrames, true),
          [this]() { return EnterNotice(); }
        );
        return false;
      }

      if (tick_ < std::numeric_limits<int>::max()) {
        ++tick_;
      }

      return false;
    }

    case GameScreen::kIntroNotice:
      if (input.confirm_pressed || input.any_key_pressed) {
        return true;
      }

      if (tick_ < std::numeric_limits<int>::max()) {
        ++tick_;
      }

      return false;

    default:
      return true;
  }
}

}  // namespace kellogg::game
