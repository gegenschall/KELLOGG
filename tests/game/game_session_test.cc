#include "game/game_session.h"

#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <filesystem>
#include <string_view>

#include "assets/asset_catalog.h"
#include "assets/floppy_archive.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "game/hiscore_table.h"
#include "game/input_state.h"
#include "game/overworld_data.h"
#include "game/screen_navigator.h"

namespace kellogg::game {
namespace {

const assets::FloppyArchive& OriginalArchive() {
  static const assets::FloppyArchive archive =
    assets::FloppyArchive::LoadFromFile(
      std::filesystem::path(KELLOGG_ORIGINAL_DIR) / "PCKELL.SET"
    );
  return archive;
}

InputState PressConfirm() {
  InputState in;
  in.confirm = true;
  in.confirm_pressed = true;
  in.any_key_pressed = true;
  return in;
}

InputState PressBack() {
  InputState in;
  in.back = true;
  in.back_pressed = true;
  in.any_key_pressed = true;
  return in;
}

InputState PressUp() {
  InputState in;
  in.up = true;
  in.up_pressed = true;
  in.any_key_pressed = true;
  return in;
}

InputState PressDown() {
  InputState in;
  in.down = true;
  in.down_pressed = true;
  in.any_key_pressed = true;
  return in;
}

InputState PressRight() {
  InputState in;
  in.right = true;
  in.right_pressed = true;
  in.any_key_pressed = true;
  return in;
}

void AdvanceTicks(GameSession& session, int ticks) {
  const InputState idle;
  for (int i = 0; i < ticks; ++i) {
    session.Tick(idle);
  }
}

void TypeCode(GameSession& session, std::string_view code) {
  for (const char ch : code) {
    InputState in;
    in.typed_char = ch;
    in.any_key_pressed = true;
    session.Tick(in);
  }
}

TEST_CASE("ScreenNavigator drives FadeThroughBlack and skippable transitions") {
  ScreenNavigator nav;
  engine::RgbaPalette pal_a{};
  pal_a[1] = {200, 100, 50, 255};
  engine::RgbaPalette pal_b{};
  pal_b[1] = {40, 180, 220, 255};

  int swaps = 0;
  nav.TransitionTo(
    pal_a,
    TransitionSpec::FadeThroughBlack(4, 3, 2, true),
    [&]() {
      ++swaps;
      return pal_b;
    }
  );

  REQUIRE(nav.IsTransitioning());
  for (int i = 0; i < 4; ++i) {
    REQUIRE(nav.Step(false));
  }

  // Now in hold-black (3 ticks); swap has not occurred yet.
  REQUIRE(swaps == 0);
  REQUIRE(nav.CurrentPalette()[1].r == 0);

  for (int i = 0; i < 2; ++i) {
    REQUIRE(nav.Step(false));
    REQUIRE(swaps == 0);
  }

  // Final black-hold tick triggers swap and starts 2-frame fade-in.
  REQUIRE(nav.Step(false));
  REQUIRE(swaps == 1);
  REQUIRE(nav.IsTransitioning());

  REQUIRE(nav.Step(false));
  REQUIRE(nav.IsTransitioning());
  REQUIRE(nav.Step(false));
  REQUIRE_FALSE(nav.IsTransitioning());
  REQUIRE(nav.CurrentPalette()[1].r == pal_b[1].r);
  REQUIRE(nav.CurrentPalette()[1].g == pal_b[1].g);
  REQUIRE(nav.CurrentPalette()[1].b == pal_b[1].b);

  // Skippable fade-out jumps straight to swap at full target palette.
  swaps = 0;
  nav.TransitionTo(pal_b, TransitionSpec::Fade(10, 10, true), [&]() {
    ++swaps;
    return pal_a;
  });
  REQUIRE(nav.IsTransitioning());
  REQUIRE(nav.Step(true));
  REQUIRE(swaps == 1);
  REQUIRE_FALSE(nav.IsTransitioning());
  REQUIRE(nav.CurrentPalette()[1].r == pal_a[1].r);
}

TEST_CASE("HiscoreTable round-trips HISCORE.DAT XOR encryption and checksum") {
  HiscoreTable table = HiscoreTable::Defaults();
  REQUIRE(table.Entries()[0].name == "MATTHIAS");
  REQUIRE(table.Entries()[0].score == 100000U);
  REQUIRE(table.Entries()[7].name == "BORIS");
  REQUIRE(table.Entries()[7].score == 2500U);

  REQUIRE(table.Qualifies(50000U));
  REQUIRE_FALSE(table.Qualifies(2500U));
  REQUIRE(table.Insert("tony", 55000U, 1234U, 22U) == 3U);
  REQUIRE(table.Entries()[3].name == "TONY");
  REQUIRE(table.Entries()[3].level_reached == kMaxRecordedLevel);

  auto raw = table.Serialize();
  REQUIRE(raw.size() == kHiscoreFileSize);

  const auto decoded = HiscoreTable::Deserialize(raw);
  REQUIRE(decoded.has_value());
  REQUIRE(decoded->Entries()[3].name == "TONY");
  REQUIRE(decoded->Entries()[3].score == 55000U);
  REQUIRE(decoded->Entries()[3].total_items == 1234U);

  raw[10] ^= 0x01U;
  REQUIRE_FALSE(HiscoreTable::Deserialize(raw).has_value());
}

TEST_CASE("OverworldData exposes all 21 sequential level nodes") {
  const auto nodes = AllOverworldNodes();
  REQUIRE(nodes.size() == kOverworldLevelCount);
  REQUIRE(OverworldNode(1).code == "W1L1");
  REQUIRE(OverworldNode(1).forced_character == assets::CharacterId::kTony);
  REQUIRE(OverworldNode(7).forced_character == assets::CharacterId::kSmacks);
  REQUIRE(OverworldNode(8).forced_character == assets::CharacterId::kCoco);
  REQUIRE(OverworldNode(15).forced_character == assets::CharacterId::kToucan);
  REQUIRE(OverworldNode(21).code == "W3L7");
}

TEST_CASE(
  "GameSession intro sequence steps through all screens and supports ESC skip",
  "[original_data]"
) {
  audio::TfmxSynthesizer synth;
  GameSession session(OriginalArchive(), synth);

  REQUIRE(session.Screen() == GameScreen::kIntroRauser);
  REQUIRE(session.Framebuffer().Width() == 640);
  REQUIRE(session.Framebuffer().Height() == 480);

  // Confirm initiates fade; second confirm skips fade to Factor 5.
  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroFactor5);
  REQUIRE(session.Framebuffer().Width() == 320);
  REQUIRE(session.Framebuffer().Height() == 200);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroKelloggs);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroTitle);
  REQUIRE(session.Framebuffer().Width() == 360);
  REQUIRE(session.Framebuffer().Height() == assets::kTitleScreenHeight);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroNotice);
  REQUIRE(session.Framebuffer().Width() == 320);
  REQUIRE(session.Framebuffer().Height() == 200);

  session.Tick(PressBack());
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
}

TEST_CASE(
  "GameSession Main Menu, Options, Manual, Cheats, Sound Test, and Overworld",
  "[original_data]"
) {
  audio::TfmxSynthesizer synth;
  GameSessionConfig cfg;
  cfg.boot.skip_intro = true;
  GameSession session(OriginalArchive(), synth, cfg);

  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);
  REQUIRE(synth.IsMusicPlaying());
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kTitleMenu).subsong
  );

  // Navigate to OPTIONEN (index 2). Options defaults cursor to EXIT (2).
  session.Tick(PressUp());
  REQUIRE(session.SelectedMenuItem() == 2);
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kOptions);
  session.Tick(PressUp());  // FX (1)
  session.Tick(PressUp());  // MUSIK (0)
  session.Tick(PressConfirm());
  REQUIRE_FALSE(synth.MusicEnabled());
  session.Tick(PressDown());  // FX (1)
  session.Tick(PressConfirm());
  REQUIRE_FALSE(synth.SfxEnabled());
  session.Tick(PressConfirm());
  REQUIRE(synth.SfxEnabled());
  session.Tick(PressUp());  // MUSIK (0)
  session.Tick(PressConfirm());
  REQUIRE(synth.MusicEnabled());
  session.Tick(PressBack());
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);

  // Without Cheat Mode, Left/Right browsing on KARTE Overworld is disabled.
  session.Tick(PressConfirm());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kOverworld);
  REQUIRE(session.CurrentOverworldLevel() == 1);
  session.Tick(PressRight());
  REQUIRE(session.CurrentOverworldLevel() == 1);
  session.Tick(PressBack());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kMainMenu);

  // Secret Main Menu codes.
  TypeCode(session, "PCENGINEBYNEON");
  REQUIRE(session.CheatModeEnabled());
  TypeCode(session, "SMACKSAREGREAT");
  REQUIRE(session.StartingLives() == 6);
  TypeCode(session, "ILOVEKELLOGGS");
  REQUIRE(session.Screen() == GameScreen::kSoundTest);

  // Sound Test defaults cursor to FX 0 (index 2); move up twice to Track (0).
  session.Tick(PressUp());
  session.Tick(PressUp());
  session.Tick(PressRight());
  session.Tick(PressConfirm());
  REQUIRE(synth.IsMusicPlaying());
  REQUIRE(synth.CurrentSubsong() == 1);
  session.Tick(PressBack());
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);

  // Manual (ANLEITUNG, index 1) -> 3 pages -> Tutorial W1L0 preview -> Main
  // Menu.
  session.Tick(PressUp());
  session.Tick(PressUp());
  REQUIRE(session.SelectedMenuItem() == 1);
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kManual);
  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  AdvanceTicks(session, 50);
  REQUIRE(session.Screen() == GameScreen::kLevelPreview);
  session.Tick(PressBack());
  AdvanceTicks(session, 50);
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);

  // START (index 3) -> Overworld (with Cheat Mode) -> Level 2 -> Preview ->
  // Back -> QUIT.
  session.Tick(PressConfirm());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kOverworld);
  REQUIRE(session.CurrentOverworldLevel() == 1);
  session.Tick(PressRight());
  REQUIRE(session.CurrentOverworldLevel() == 2);
  session.Tick(PressConfirm());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kLevelPreview);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kNatur1).subsong
  );
  session.Tick(PressBack());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kOverworld);
  session.Tick(PressBack());
  AdvanceTicks(session, 60);
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);

  session.Tick(PressDown());
  REQUIRE(session.SelectedMenuItem() == 4);
  session.Tick(PressConfirm());
  AdvanceTicks(session, 25);
  REQUIRE(session.ShouldQuit());
}

}  // namespace
}  // namespace kellogg::game
