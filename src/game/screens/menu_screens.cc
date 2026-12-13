#include "game/screens/menu_screens.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#include "assets/asset_types.h"
#include "assets/pcc.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/run_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"

namespace kellogg::game {
namespace {

// Exact Y positions from START.EXE FUN_1008_204e, FUN_1008_3567, FUN_1008_314c.
constexpr std::array<int, kMainMenuItemCount> kMenuItemYs = {
  45,
  60,
  75,
  90,
  110,
};
constexpr int kMenuIdxHighscores = 0;
constexpr int kMenuIdxManual = 1;
constexpr int kMenuIdxOptions = 2;
constexpr int kMenuIdxStart = 3;
constexpr int kMenuIdxQuit = 4;

constexpr int kOptionsItemCount = 3;
constexpr int kOptionsDefaultCursor = 2;  // EXIT
constexpr std::array<int, kOptionsItemCount> kOptionsItemYs = {60, 75, 110};

constexpr int kSoundTestItemCount = 4;
constexpr int kSoundTestDefaultCursor = 2;  // FX 0
constexpr std::array<int, kSoundTestItemCount> kSoundTestItemYs = {
  50,
  65,
  80,
  110,
};
constexpr int kSoundTestMaxSfx = 15;  // FX 0..14 in original Sound Test

constexpr int kBannerFrames = 140;
constexpr int kBannerY = 34;

constexpr std::size_t kCheatBufferLen = 15;
constexpr std::string_view kCheatSoundTest = "ILOVEKELLOGGS";
constexpr std::string_view kCheatMode = "PCENGINEBYNEON";
constexpr std::string_view kCheatExtraLives = "SMACKSAREGREAT";

}  // namespace

MenuScreens::MenuScreens(
  ScreenContext ctx,
  const assets::PccImage& large_font_sheet,
  const HiscoreTable& hiscores
) noexcept
    : ctx_(ctx),
      large_font_sheet_(large_font_sheet),
      hiscores_(hiscores),
      palette_(presentation::ToRgbaPalette(ctx.menu_assets.background.palette)),
      selected_menu_(kMenuIdxStart) {}

engine::RgbaPalette MenuScreens::EnterMainMenu() {
  screen_ = GameScreen::kMainMenu;
  selected_menu_ = kMenuIdxStart;
  blink_tick_ = kBlinkHiddenFrames;
  ctx_.audio.PlayTrack(audio::MusicTrack::kTitleMenu, true);
  return palette_;
}

void MenuScreens::EnterManual() {
  screen_ = GameScreen::kManual;
  manual_page_ = 0;
}

void MenuScreens::EnterOptions() {
  screen_ = GameScreen::kOptions;
  selected_option_ = kOptionsDefaultCursor;
  blink_tick_ = kBlinkHiddenFrames;
}

void MenuScreens::EnterSoundTest() {
  screen_ = GameScreen::kSoundTest;
  sound_test_cursor_ = kSoundTestDefaultCursor;
  blink_tick_ = kBlinkHiddenFrames;
  ctx_.audio.EnsureBankLoaded(assets::AudioBankId::kOngame2);
  ctx_.audio.Synthesizer().StopMusic();
}

void MenuScreens::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  switch (screen_) {
    case GameScreen::kMainMenu:
      RenderMainMenu(framebuffer);
      break;
    case GameScreen::kHighScores:
      RenderHighScores(framebuffer);
      break;
    case GameScreen::kManual:
      RenderManual(framebuffer);
      break;
    case GameScreen::kOptions:
      RenderOptions(framebuffer);
      break;
    case GameScreen::kSoundTest:
      RenderSoundTest(framebuffer);
      break;
    default:
      break;
  }
}

void MenuScreens::RenderMainMenu(engine::Framebuffer& framebuffer) const {
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, true);
  DrawBlinkingMenu(
    blitter,
    large_font_sheet_,
    ctx_.strings.main_menu_items,
    kMenuItemYs,
    selected_menu_,
    blink_tick_
  );

  if (banner_ticks_remaining_ > 0 && !banner_text_.empty()) {
    presentation::DrawSmallTextCentered(
      blitter,
      ctx_.small_font,
      kScreenCenterX,
      kBannerY,
      banner_text_
    );
  }

  DrawRollingCredits(blitter, ctx_.small_font, ctx_.strings, credit_tick_);
}

void MenuScreens::RenderHighScores(engine::Framebuffer& framebuffer) const {
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, false);
  DrawHighscoreTable(blitter, ctx_.small_font, ctx_.strings, hiscores_);
  DrawRollingCredits(blitter, ctx_.small_font, ctx_.strings, credit_tick_);
}

void MenuScreens::RenderManual(engine::Framebuffer& framebuffer) const {
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, false);
  DrawCompactLines(
    blitter,
    ctx_.small_font,
    ctx_.strings.manual_pages[manual_page_]
  );
}

void MenuScreens::RenderOptions(engine::Framebuffer& framebuffer) const {
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, true);

  const std::array<std::string_view, kOptionsItemCount> labels = {
    ctx_.audio.Synthesizer().MusicEnabled() ? ctx_.strings.options_music_on
                                            : ctx_.strings.options_music_off,
    ctx_.audio.Synthesizer().SfxEnabled() ? ctx_.strings.options_sfx_on
                                          : ctx_.strings.options_sfx_off,
    ctx_.strings.options_exit,
  };
  DrawBlinkingMenu(
    blitter,
    large_font_sheet_,
    labels,
    kOptionsItemYs,
    selected_option_,
    blink_tick_
  );
  DrawRollingCredits(blitter, ctx_.small_font, ctx_.strings, credit_tick_);
}

void MenuScreens::RenderSoundTest(engine::Framebuffer& framebuffer) const {
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, true);

  const std::string_view track_label =
    ctx_.strings.sound_test_tracks[static_cast<std::size_t>(sound_test_track_)];
  const std::string sfx_line =
    std::format("{}{}", ctx_.strings.sound_test_fx_prefix, sound_test_sfx_);

  const std::array<std::string_view, kSoundTestItemCount> labels = {
    track_label,
    ctx_.strings.sound_test_stop_music,
    sfx_line,
    ctx_.strings.sound_test_exit,
  };
  DrawBlinkingMenu(
    blitter,
    large_font_sheet_,
    labels,
    kSoundTestItemYs,
    sound_test_cursor_,
    blink_tick_
  );
  DrawRollingCredits(blitter, ctx_.small_font, ctx_.strings, credit_tick_);
}

void MenuScreens::HandleCheatChar(char ch) {
  if (ch < 'A' || ch > 'Z') {
    return;
  }

  cheat_buffer_.push_back(ch);
  if (cheat_buffer_.size() > kCheatBufferLen) {
    cheat_buffer_.erase(0, cheat_buffer_.size() - kCheatBufferLen);
  }

  if (cheat_buffer_.ends_with(kCheatSoundTest)) {
    cheat_buffer_.clear();
    EnterSoundTest();
  } else if (cheat_buffer_.ends_with(kCheatMode)) {
    cheat_buffer_.clear();
    ctx_.run_state.cheats = true;
    banner_text_ = ctx_.strings.cheat_enabled_banner;
    banner_ticks_remaining_ = kBannerFrames;
  } else if (cheat_buffer_.ends_with(kCheatExtraLives)) {
    cheat_buffer_.clear();
    ctx_.run_state.starting_lives = kCheatStartingLives;
    ctx_.run_state.lives = kCheatStartingLives;
    banner_text_ = ctx_.strings.extra_lives_banner;
    banner_ticks_remaining_ = kBannerFrames;
  }
}

void MenuScreens::AdvanceMenuTicks() noexcept {
  const int credit_period =
    kCreditCycleFrames * static_cast<int>(ctx_.strings.rolling_credits.size());
  credit_tick_ = (credit_tick_ + 1) % credit_period;
  blink_tick_ = (blink_tick_ + 1) % kBlinkPeriodFrames;
}

ScreenCommand MenuScreens::TickMainMenu(const engine::InputState& input) {
  AdvanceMenuTicks();

  if (banner_ticks_remaining_ > 0) {
    --banner_ticks_remaining_;
  }

  for (std::uint8_t i = 0; i < input.typed_count; ++i) {
    HandleCheatChar(input.typed_chars[i]);
    if (screen_ != GameScreen::kMainMenu) {
      return screen_cmd::Stay{};
    }
  }

  if (input.up_pressed) {
    selected_menu_ =
      WrapIndex(selected_menu_, -1, static_cast<int>(kMainMenuItemCount));
    blink_tick_ = kBlinkHiddenFrames;
  } else if (input.down_pressed) {
    selected_menu_ =
      WrapIndex(selected_menu_, 1, static_cast<int>(kMainMenuItemCount));
    blink_tick_ = kBlinkHiddenFrames;
  }

  if (input.confirm_pressed) {
    switch (selected_menu_) {
      case kMenuIdxHighscores:
        screen_ = GameScreen::kHighScores;
        return screen_cmd::Stay{};
      case kMenuIdxManual:
        EnterManual();
        return screen_cmd::Stay{};
      case kMenuIdxOptions:
        EnterOptions();
        return screen_cmd::Stay{};
      case kMenuIdxStart:
        return screen_cmd::StartCampaign{};
      case kMenuIdxQuit:
        return screen_cmd::QuitGame{};
      default:
        break;
    }
  }

  return screen_cmd::Stay{};
}

ScreenCommand MenuScreens::TickHighScores(const engine::InputState& input) {
  const int credit_period =
    kCreditCycleFrames * static_cast<int>(ctx_.strings.rolling_credits.size());
  credit_tick_ = (credit_tick_ + 1) % credit_period;

  if (input.back_pressed || input.confirm_pressed || input.any_key_pressed) {
    EnterMainMenu();
    return screen_cmd::Stay{};
  }

  return screen_cmd::Stay{};
}

ScreenCommand MenuScreens::TickManual(const engine::InputState& input) {
  if (input.back_pressed) {
    EnterMainMenu();
    return screen_cmd::Stay{};
  }

  if (input.left_pressed) {
    if (manual_page_ > 0U) {
      --manual_page_;
    }

    return screen_cmd::Stay{};
  }

  if (input.confirm_pressed || input.right_pressed || input.any_key_pressed) {
    if (manual_page_ + 1U < ctx_.strings.manual_pages.size()) {
      ++manual_page_;
    } else {
      return screen_cmd::StartTutorial{};
    }
  }

  return screen_cmd::Stay{};
}

ScreenCommand MenuScreens::TickOptions(const engine::InputState& input) {
  AdvanceMenuTicks();

  if (input.back_pressed) {
    EnterMainMenu();
    return screen_cmd::Stay{};
  }

  if (input.up_pressed) {
    selected_option_ = WrapIndex(selected_option_, -1, kOptionsItemCount);
    blink_tick_ = kBlinkHiddenFrames;
  } else if (input.down_pressed) {
    selected_option_ = WrapIndex(selected_option_, 1, kOptionsItemCount);
    blink_tick_ = kBlinkHiddenFrames;
  }

  if (input.confirm_pressed || input.left_pressed || input.right_pressed) {
    if (selected_option_ == 0) {
      ctx_.audio.Synthesizer().SetMusicEnabled(
        !ctx_.audio.Synthesizer().MusicEnabled()
      );
      blink_tick_ = kBlinkHiddenFrames;
    } else if (selected_option_ == 1) {
      ctx_.audio.Synthesizer().SetSfxEnabled(
        !ctx_.audio.Synthesizer().SfxEnabled()
      );
      blink_tick_ = kBlinkHiddenFrames;
    } else if (input.confirm_pressed) {
      EnterMainMenu();
      return screen_cmd::Stay{};
    }
  }

  return screen_cmd::Stay{};
}

ScreenCommand MenuScreens::TickSoundTest(const engine::InputState& input) {
  AdvanceMenuTicks();

  if (input.back_pressed) {
    EnterMainMenu();
    return screen_cmd::Stay{};
  }

  if (input.up_pressed) {
    sound_test_cursor_ = WrapIndex(sound_test_cursor_, -1, kSoundTestItemCount);
    blink_tick_ = kBlinkHiddenFrames;
  } else if (input.down_pressed) {
    sound_test_cursor_ = WrapIndex(sound_test_cursor_, 1, kSoundTestItemCount);
    blink_tick_ = kBlinkHiddenFrames;
  }

  if (sound_test_cursor_ == 0) {
    if (input.left_pressed) {
      sound_test_track_ = WrapIndex(
        sound_test_track_,
        -1,
        static_cast<int>(kSoundTestMusicCount)
      );
      blink_tick_ = kBlinkHiddenFrames;
    } else if (input.right_pressed) {
      sound_test_track_ =
        WrapIndex(sound_test_track_, 1, static_cast<int>(kSoundTestMusicCount));
      blink_tick_ = kBlinkHiddenFrames;
    } else if (input.confirm_pressed) {
      ctx_.audio.PlayBankSubsong(
        assets::AudioBankId::kOngame2,
        sound_test_track_,
        true
      );
      blink_tick_ = kBlinkHiddenFrames;
    }
  } else if (sound_test_cursor_ == 1 && input.confirm_pressed) {
    ctx_.audio.Synthesizer().StopMusic();
  } else if (sound_test_cursor_ == 2) {
    if (input.left_pressed) {
      sound_test_sfx_ = WrapIndex(sound_test_sfx_, -1, kSoundTestMaxSfx);
      blink_tick_ = kBlinkHiddenFrames;
    } else if (input.right_pressed) {
      sound_test_sfx_ = WrapIndex(sound_test_sfx_, 1, kSoundTestMaxSfx);
      blink_tick_ = kBlinkHiddenFrames;
    } else if (input.confirm_pressed) {
      (void)ctx_.audio.Synthesizer().TriggerSfx(
        static_cast<std::size_t>(sound_test_sfx_)
      );
      blink_tick_ = kBlinkHiddenFrames;
    }
  } else if (sound_test_cursor_ == 3 && input.confirm_pressed) {
    EnterMainMenu();
    return screen_cmd::Stay{};
  }

  return screen_cmd::Stay{};
}

ScreenCommand MenuScreens::Tick(const engine::InputState& input) {
  switch (screen_) {
    case GameScreen::kMainMenu:
      return TickMainMenu(input);
    case GameScreen::kHighScores:
      return TickHighScores(input);
    case GameScreen::kManual:
      return TickManual(input);
    case GameScreen::kOptions:
      return TickOptions(input);
    case GameScreen::kSoundTest:
      return TickSoundTest(input);
    default:
      return screen_cmd::Stay{};
  }
}

}  // namespace kellogg::game
