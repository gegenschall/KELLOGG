#include "game/game_session.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <variant>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "engine/palette_fader.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/hiscore_table.h"
#include "game/overworld_data.h"
#include "game/run_state.h"
#include "game/screen_navigator.h"
#include "game/screen_types.h"
#include "game/screens/bonus_tally_screen.h"
#include "game/screens/game_over_screen.h"
#include "game/screens/hiscore_entry_screen.h"
#include "game/screens/screen.h"
#include "game/screens/victory_credits_screen.h"
#include "support/original_data.h"
#include "world/entity_ids.h"

namespace kellogg::game {
namespace {

engine::InputState PressConfirm() {
  engine::InputState in;
  in.confirm = true;
  in.confirm_pressed = true;
  in.any_key_pressed = true;
  return in;
}

engine::InputState PressBack() {
  engine::InputState in;
  in.back_pressed = true;
  in.any_key_pressed = true;
  return in;
}

engine::InputState PressUp() {
  engine::InputState in;
  in.up = true;
  in.up_pressed = true;
  in.any_key_pressed = true;
  return in;
}

engine::InputState PressDown() {
  engine::InputState in;
  in.down = true;
  in.down_pressed = true;
  in.any_key_pressed = true;
  return in;
}

engine::InputState PressLeft() {
  engine::InputState in;
  in.left = true;
  in.left_pressed = true;
  in.any_key_pressed = true;
  return in;
}

engine::InputState PressRight() {
  engine::InputState in;
  in.right = true;
  in.right_pressed = true;
  in.any_key_pressed = true;
  return in;
}

bool AdvanceUntil(GameSession& session, GameScreen target, int max_ticks) {
  const engine::InputState idle;
  for (int i = 0; i < max_ticks; ++i) {
    if (session.Screen() == target) {
      // Allow any remaining fade-in ticks to settle so subsequent input is not
      // gated by an active ScreenNavigator transition.
      for (int settle = 0; settle < 40; ++settle) {
        session.Tick(idle);
      }

      return session.Screen() == target;
    }

    session.Tick(idle);
  }

  return session.Screen() == target;
}

void AdvanceTicks(GameSession& session, int ticks) {
  const engine::InputState idle;
  for (int i = 0; i < ticks; ++i) {
    session.Tick(idle);
  }
}

void TypeCode(GameSession& session, std::string_view code) {
  for (const char ch : code) {
    engine::InputState in;
    in.PushTypedChar(ch);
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

  // Masked transition preserves unmasked palette entries (e.g. HUD colors)
  // across fade-out, swap, and fade-in.
  engine::RgbaPalette masked_pal{};
  masked_pal[1] = {200, 100, 50, 255};
  masked_pal[2] = {10, 220, 30, 255};
  engine::PaletteMask mask{};
  mask.set(1U);  // Only index 1 fades; index 2 stays untouched.

  swaps = 0;
  nav.TransitionTo(
    masked_pal,
    TransitionSpec{
      .fade_out_frames = 4,
      .hold_black_frames = 0,
      .fade_in_frames = 4,
      .fade_mask = mask,
      .allow_skip = false,
    },
    [&]() {
      ++swaps;
      return masked_pal;
    }
  );
  for (int i = 0; i < 4; ++i) {
    REQUIRE(nav.Step(false));
    REQUIRE(nav.CurrentPalette()[2].g == 220U);
  }

  REQUIRE(swaps == 1);
  REQUIRE(nav.CurrentPalette()[1].r == 0U);
  REQUIRE(nav.CurrentPalette()[2].g == 220U);
  for (int i = 0; i < 4; ++i) {
    REQUIRE(nav.Step(false));
    REQUIRE(nav.CurrentPalette()[2].g == 220U);
  }

  REQUIRE_FALSE(nav.IsTransitioning());
  REQUIRE(nav.CurrentPalette()[1].r == 200U);
  REQUIRE(nav.CurrentPalette()[2].g == 220U);
}

TEST_CASE("HiscoreTable round-trips HISCORE.DAT XOR encryption and checksum") {
  HiscoreTable table;
  REQUIRE(table.Entries()[0].name == "MATTHIAS");
  REQUIRE(table.Entries()[0].score == 100000U);
  REQUIRE(table.Entries()[7].name == "BORIS");
  REQUIRE(table.Entries()[7].score == 2500U);

  REQUIRE(table.Qualifies(50000U));
  REQUIRE_FALSE(table.Qualifies(2500U));
  REQUIRE(table.Insert("tony", 55000U, 1234U, 22U) == 3U);
  REQUIRE(table.Entries()[3].name == "TONY");
  REQUIRE(table.Entries()[3].level_reached == kMaxRecordedLevel);

  // Tie with top score inserts after existing equal entry; lowest qualifying
  // score lands in last place.
  REQUIRE(table.Insert("tie", 100000U, 10U, 1U) == 1U);
  const std::uint32_t last_place_score = table.Entries()[7].score + 1U;
  REQUIRE(table.Insert("last", last_place_score, 1U, 1U) == 7U);

  auto raw = table.Serialize();
  REQUIRE(raw.size() == kHiscoreFileSize);

  const auto decoded = HiscoreTable::Deserialize(raw);
  REQUIRE(decoded.has_value());
  REQUIRE(decoded->Entries()[1].name == "TIE");
  REQUIRE(decoded->Entries()[7].name == "LAST");

  raw[10] ^= 0x01U;
  REQUIRE_FALSE(HiscoreTable::Deserialize(raw).has_value());

  // Missing file falls back to defaults.
  const HiscoreTable fallback = HiscoreTable::LoadOrDefault(
    std::filesystem::path("/definitely/nonexistent/hiscore.dat")
  );
  REQUIRE(fallback.Entries()[0].name == "MATTHIAS");

  // SaveToFile writes atomically via a temporary file and leaves no .tmp file.
  const std::filesystem::path save_path =
    std::filesystem::temp_directory_path() / "kellogg_hiscore_atomic_test.dat";
  std::filesystem::path tmp_path = save_path;
  tmp_path += ".tmp";
  std::error_code cleanup_ec;
  std::filesystem::remove(save_path, cleanup_ec);
  std::filesystem::remove(tmp_path, cleanup_ec);

  REQUIRE(table.SaveToFile(save_path));
  REQUIRE(std::filesystem::exists(save_path));
  REQUIRE_FALSE(std::filesystem::exists(tmp_path));
  const HiscoreTable reloaded = HiscoreTable::LoadOrDefault(save_path);
  REQUIRE(reloaded.Entries()[1].name == "TIE");
  REQUIRE(reloaded.Entries()[7].name == "LAST");

  std::filesystem::remove(save_path, cleanup_ec);
}

TEST_CASE("OverworldData exposes all 21 sequential level nodes") {
  const auto nodes = AllOverworldNodes();
  REQUIRE(
    nodes.size() == static_cast<std::size_t>(assets::kCampaignLevelCount)
  );
  REQUIRE(OverworldNode(1).code == "W1L1");
  REQUIRE(OverworldNode(1).forced_character == assets::CharacterId::kTony);
  REQUIRE(OverworldNode(7).forced_character == assets::CharacterId::kSmacks);
  REQUIRE(OverworldNode(8).forced_character == assets::CharacterId::kCoco);
  REQUIRE(OverworldNode(15).forced_character == assets::CharacterId::kToucan);
  REQUIRE(OverworldNode(21).code == "W3L7");

  // CharacterForLevel derives character from data, not navigation history.
  REQUIRE(CharacterForLevel(1) == assets::CharacterId::kTony);
  REQUIRE(CharacterForLevel(6) == assets::CharacterId::kTony);
  REQUIRE(CharacterForLevel(7) == assets::CharacterId::kSmacks);
  REQUIRE(CharacterForLevel(8) == assets::CharacterId::kCoco);
  REQUIRE(CharacterForLevel(13) == assets::CharacterId::kCoco);
  REQUIRE(CharacterForLevel(15) == assets::CharacterId::kToucan);
  REQUIRE(CharacterForLevel(21) == assets::CharacterId::kToucan);

  // Verify overworld trail stone spacing and endpoints match START.EXE data
  // (including the verified Data6:0x6e52 quirk on trail 19's last stone).
  for (const auto& node : nodes) {
    for (std::size_t i = 1; i < node.trail_stones.size(); ++i) {
      const int dx = node.trail_stones[i].x - node.trail_stones[i - 1U].x;
      const int dy = node.trail_stones[i].y - node.trail_stones[i - 1U].y;
      REQUIRE(std::abs(dx) <= 8);
      REQUIRE(std::abs(dy) <= 8);
    }

    if (!node.trail_stones.empty()) {
      const auto& last = node.trail_stones.back();
      const int end_dx = std::abs(node.node_pos.x - last.x);
      const int end_dy = std::abs(node.node_pos.y - last.y);
      const int max_end_gap = node.level_number == 19 ? 15 : 12;
      REQUIRE(end_dx <= max_end_gap);
      REQUIRE(end_dy <= 12);
    }
  }

  RunState run;
  run.level = 12;
  run.character = assets::CharacterId::kCoco;
  run.starting_lives = kCheatStartingLives;
  run.lives = 1;
  run.health = 4;
  run.score = 9999U;
  run.flakes = 42U;
  run.total_items = 123U;
  run.unlocked_chars_mask = kAllUnlockedCharactersMask;
  run.cheats = true;
  run.ResetForNewGame();
  REQUIRE(run.level == 1);
  REQUIRE(run.character == assets::CharacterId::kTony);
  REQUIRE(run.lives == kCheatStartingLives);
  REQUIRE(run.health == world::kPlayerMaxHealth);
  REQUIRE(run.score == 0U);
  REQUIRE(run.flakes == 0U);
  REQUIRE(run.total_items == 0U);
  REQUIRE(run.unlocked_chars_mask == kInitialUnlockedCharactersMask);
  REQUIRE(run.cheats);

  const GameSessionConfig default_cfg;
#ifdef NDEBUG
  REQUIRE_FALSE(default_cfg.enable_cheats);
#else
  REQUIRE(default_cfg.enable_cheats);
#endif
}

TEST_CASE(
  "GameSession intro sequence steps through all screens and supports ESC skip",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  audio::TfmxSynthesizer synth;
  GameSession session(archive, synth);

  REQUIRE(session.Screen() == GameScreen::kIntroRauser);
  // Tick does not resize/render the framebuffer until Render() is invoked.
  REQUIRE(session.Framebuffer().Width() == 320);
  REQUIRE(session.Framebuffer().Height() == 200);
  session.Render();
  REQUIRE(session.Framebuffer().Width() == 640);
  REQUIRE(session.Framebuffer().Height() == 480);

  // Confirm initiates fade; second confirm skips fade to Factor 5.
  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroFactor5);
  session.Render();
  REQUIRE(session.Framebuffer().Width() == 320);
  REQUIRE(session.Framebuffer().Height() == 200);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroKelloggs);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroTitle);
  session.Render();
  REQUIRE(session.Framebuffer().Width() == 360);
  REQUIRE(session.Framebuffer().Height() == assets::kTitleScreenHeight);

  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroNotice);
  session.Render();
  REQUIRE(session.Framebuffer().Width() == 320);
  REQUIRE(session.Framebuffer().Height() == 200);

  session.Tick(PressBack());
  REQUIRE(session.Screen() == GameScreen::kMainMenu);
}

TEST_CASE(
  "GameSession -T skips only title illustration after Kellogg logo reveal",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  audio::TfmxSynthesizer synth;
  GameSessionConfig cfg;
  cfg.boot.skip_rauser = true;
  cfg.boot.skip_title = true;
  GameSession session(archive, synth, cfg);

  REQUIRE(session.Screen() == GameScreen::kIntroFactor5);
  session.Tick(PressConfirm());
  session.Tick(PressConfirm());
  REQUIRE(session.Screen() == GameScreen::kIntroKelloggs);

  // After the 105-frame white hold + 70-frame reveal fade + 55 frames of the
  // 100-frame post-fade hold (matching FUN_1008_17a6), we must still be on the
  // Kellogg's logo.
  AdvanceTicks(session, 230);
  REQUIRE(session.Screen() == GameScreen::kIntroKelloggs);

  // Once the 100-frame post-fade hold finishes, -T transitions straight to
  // Notice (skipping Title).
  REQUIRE(AdvanceUntil(session, GameScreen::kIntroNotice, 150));
}

TEST_CASE(
  "GameSession menus, manual navigation, cheats, sound test, and overworld",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  audio::TfmxSynthesizer synth;
  GameSessionConfig cfg;
  cfg.boot.skip_intro = true;
  cfg.enable_cheats = false;
  GameSession session(archive, synth, cfg);

  REQUIRE_FALSE(session.Run().cheats);

  REQUIRE(session.Screen() == GameScreen::kMainMenu);
  REQUIRE(session.SelectedMenuItem() == 3);
  REQUIRE(synth.IsMusicPlaying());
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kTitleMenu).subsong
  );

  SECTION("Options toggles music and SFX") {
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
  }

  SECTION("Manual Left pages backward and never starts tutorial") {
    // Navigate to ANLEITUNG (index 1).
    session.Tick(PressUp());
    session.Tick(PressUp());
    REQUIRE(session.SelectedMenuItem() == 1);
    session.Tick(PressConfirm());
    REQUIRE(session.Screen() == GameScreen::kManual);

    // Left on page 0 stays on page 0 (does not advance or start tutorial).
    session.Tick(PressLeft());
    REQUIRE(session.Screen() == GameScreen::kManual);

    // Advance to page 1, then page 2 (last page).
    session.Tick(PressRight());
    session.Tick(PressRight());
    REQUIRE(session.Screen() == GameScreen::kManual);

    // Left on last page goes back to page 1 instead of starting tutorial.
    session.Tick(PressLeft());
    AdvanceTicks(session, 40);
    REQUIRE(session.Screen() == GameScreen::kManual);

    // Advance from page 1 -> page 2 -> confirm starts Tutorial (W1L0) gameplay,
    // and Back returns to Main Menu.
    session.Tick(PressRight());
    REQUIRE(session.Screen() == GameScreen::kManual);
    session.Tick(PressConfirm());
    REQUIRE(AdvanceUntil(session, GameScreen::kGameplay, 100));
    session.Render();
    session.Tick(PressBack());
    REQUIRE(AdvanceUntil(session, GameScreen::kMainMenu, 100));
    REQUIRE(session.SelectedMenuItem() == 3);
  }

  SECTION("Overworld disables level browsing without cheat mode") {
    session.Tick(PressConfirm());
    REQUIRE(AdvanceUntil(session, GameScreen::kOverworld, 100));
    REQUIRE(session.Run().level == 1);
    session.Tick(PressRight());
    REQUIRE(session.Run().level == 1);
    session.Tick(PressBack());
    REQUIRE(AdvanceUntil(session, GameScreen::kMainMenu, 100));
  }

  SECTION(
    "Cheat codes enable Sound Test, extra lives, overworld skip, and quit"
  ) {
    // Also exercise multiple typed characters queued in a single tick.
    const std::string_view cheat_code = "PCENGINEBYNEON";
    for (std::size_t pos = 0; pos < cheat_code.size(); pos += 4U) {
      engine::InputState burst;
      burst.any_key_pressed = true;
      for (std::size_t k = 0; k < 4U && pos + k < cheat_code.size(); ++k) {
        burst.PushTypedChar(cheat_code[pos + k]);
      }

      session.Tick(burst);
    }

    REQUIRE(session.Run().cheats);
    TypeCode(session, "SMACKSAREGREAT");
    REQUIRE(session.Run().starting_lives == 6);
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

    // START (index 3) -> Overworld -> Level 8 -> 7 -> 6 verifies character
    // derivation (Tony -> Coco -> Smacks -> Tony), then Back -> QUIT.
    session.Tick(PressConfirm());
    REQUIRE(AdvanceUntil(session, GameScreen::kOverworld, 100));
    REQUIRE(session.Run().level == 1);
    REQUIRE(session.Run().character == assets::CharacterId::kTony);
    for (int step = 0; step < 7; ++step) {
      session.Tick(PressRight());
    }

    REQUIRE(session.Run().level == 8);
    REQUIRE(session.Run().character == assets::CharacterId::kCoco);
    session.Tick(PressLeft());
    REQUIRE(session.Run().level == 7);
    REQUIRE(session.Run().character == assets::CharacterId::kSmacks);
    session.Tick(PressLeft());
    REQUIRE(session.Run().level == 6);
    REQUIRE(session.Run().character == assets::CharacterId::kTony);
    session.Render();

    // Confirm on Overworld enters Gameplay; test cheat level select ('4')
    // warping to Level 15 (W3L1, Toucan Sam) and instant clear ('2') advancing
    // to Level 16 on Overworld.
    session.Tick(PressConfirm());
    REQUIRE(AdvanceUntil(session, GameScreen::kGameplay, 100));
    session.Render();

    engine::InputState cheat_4;
    cheat_4.digit_pressed = '4';
    session.Tick(cheat_4);
    for (int step = 0; step < 9; ++step) {
      session.Tick(PressUp());
    }

    session.Render();
    session.Tick(PressConfirm());
    AdvanceTicks(session, 50);
    REQUIRE(session.Screen() == GameScreen::kGameplay);
    REQUIRE(session.Run().level == 15);
    REQUIRE(session.Run().character == assets::CharacterId::kToucan);
    REQUIRE(session.Run().IsCharacterUnlocked(assets::CharacterId::kToucan));

    engine::InputState cheat_2;
    cheat_2.digit_pressed = '2';
    session.Tick(cheat_2);
    REQUIRE(AdvanceUntil(session, GameScreen::kBonusTally, 100));
    AdvanceTicks(session, 80);
    session.Tick(PressConfirm());
    REQUIRE(AdvanceUntil(session, GameScreen::kOverworld, 100));
    REQUIRE(session.Run().level == 16);

    session.Tick(PressBack());
    REQUIRE(AdvanceUntil(session, GameScreen::kMainMenu, 100));
    REQUIRE(session.SelectedMenuItem() == 3);

    session.Tick(PressDown());
    REQUIRE(session.SelectedMenuItem() == 4);
    session.Tick(PressConfirm());
    AdvanceTicks(session, 25);
    REQUIRE(session.ShouldQuit());
  }
}

TEST_CASE(
  "GameSession enables cheat mode by default only in debug builds",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  audio::TfmxSynthesizer synth;
  GameSessionConfig cfg;
  cfg.boot.skip_intro = true;
  GameSession session(archive, synth, cfg);

#ifdef NDEBUG
  REQUIRE_FALSE(session.Run().cheats);
#else
  REQUIRE(session.Run().cheats);
  session.Tick(PressConfirm());
  REQUIRE(AdvanceUntil(session, GameScreen::kOverworld, 100));
  REQUIRE(session.Run().level == 1);
  session.Tick(PressRight());
  REQUIRE(session.Run().level == 2);
#endif
}

TEST_CASE(
  "Campaign screens: BonusTally, BossTally, VictoryCredits, GameOver, "
  "HiscoreEntry",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const assets::MenuAssets menu_assets = assets::LoadMenuAssets(archive);
  const assets::TallyAssets tally_assets = assets::LoadTallyAssets(archive);
  const assets::SmallFontAssets small_font =
    assets::LoadSmallFontAssets(archive);
  const GameStrings& strings = Strings(Locale::kGerman);
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  const engine::InputState idle;

  SECTION("Regular bonus tally counts flakes, 10k life, and all-vitamin life") {
    RunState run;
    run.score = 9950U;
    run.lives = 3;
    run.flakes = 10U;

    const ScreenContext ctx{
      .menu_assets = menu_assets,
      .small_font = small_font,
      .strings = strings,
      .audio = audio,
      .run_state = run,
    };
    BonusTallyScreen tally(ctx, tally_assets);
    (void)tally.Enter(
      {
        .level_number = 1,
        .collected_flakes = 10,
        .total_collectibles = 158,
        .collected_vitamins_mask = 0x03U,
        .total_vitamins = 2,
      }
    );
    REQUIRE_FALSE(tally.IsBossTally());
    REQUIRE(run.total_items == 10U);
    REQUIRE(run.flakes == 0U);

    // 10 flakes * 2 ticks + 2 vitamins * 40 ticks + 70 hold ticks = 170 ticks.
    for (int i = 0; i < 180; ++i) {
      REQUIRE(IsStay(tally.Tick(idle)));
    }

    REQUIRE(run.score == 10050U);
    REQUIRE(run.lives == 5);  // +1 from 10,000 pts, +1 from all 2/2 vitamins
    REQUIRE(run.next_extra_life_score == 20000U);
    REQUIRE(synth.IsMusicPlaying());
    REQUIRE(synth.CurrentSubsong() == 10);  // ONGAME2 SCORE
    tally.Render(fb);
    const ScreenCommand done = tally.Tick(PressConfirm());
    REQUIRE(std::holds_alternative<screen_cmd::EnterOverworld>(done));
    REQUIRE_FALSE(synth.IsMusicPlaying());
  }

  SECTION("Boss clear tally awards 5000 / 10000 / 15000 points and 10k lives") {
    RunState run;
    run.lives = 3;
    const ScreenContext ctx{
      .menu_assets = menu_assets,
      .small_font = small_font,
      .strings = strings,
      .audio = audio,
      .run_state = run,
    };
    BonusTallyScreen tally(ctx, tally_assets);

    (void)tally.Enter({.level_number = kBoss3Level});
    REQUIRE(tally.IsBossTally());
    // 150 steps * 2 ticks + 70 hold ticks = 370 ticks.
    for (int i = 0; i < 380; ++i) {
      REQUIRE(IsStay(tally.Tick(idle)));
    }

    REQUIRE(run.score == 15000U);
    REQUIRE(run.lives == 4);  // crossed 10,000 pts
    REQUIRE(run.next_extra_life_score == 20000U);
    tally.Render(fb);
    const ScreenCommand done = tally.Tick(PressConfirm());
    REQUIRE(std::holds_alternative<screen_cmd::EnterVictoryCredits>(done));
  }

  SECTION("VictoryCreditsScreen steps through all 5 pages with guard delay") {
    RunState run;
    const ScreenContext ctx{
      .menu_assets = menu_assets,
      .small_font = small_font,
      .strings = strings,
      .audio = audio,
      .run_state = run,
    };
    VictoryCreditsScreen credits(ctx);
    (void)credits.Enter();
    REQUIRE(synth.IsMusicPlaying());
    REQUIRE(synth.CurrentSubsong() == 1);  // TITEL subsong 1

    for (std::size_t page = 0; page < kVictoryCreditsPageCount; ++page) {
      REQUIRE(credits.Page() == page);
      credits.Render(fb);
      // Input ignored during 35-tick guard.
      REQUIRE(IsStay(credits.Tick(PressConfirm())));
      for (int i = 0; i < 35; ++i) {
        REQUIRE(IsStay(credits.Tick(idle)));
      }

      const ScreenCommand cmd = credits.Tick(PressConfirm());
      const bool finished = std::holds_alternative<screen_cmd::EndRun>(cmd);
      REQUIRE(finished == (page + 1U == kVictoryCreditsPageCount));
    }
  }

  SECTION("GameOverScreen transitions TIME OUT -> GAME OVER -> done") {
    RunState run;
    const ScreenContext ctx{
      .menu_assets = menu_assets,
      .small_font = small_font,
      .strings = strings,
      .audio = audio,
      .run_state = run,
    };
    GameOverScreen screen(ctx);
    (void)screen.Enter(true);
    REQUIRE(screen.ShowingTimeOut());
    REQUIRE(synth.IsMusicPlaying());
    REQUIRE(synth.CurrentSubsong() == 3);  // ONGAME2 GAME OVER
    screen.Render(fb);

    REQUIRE(IsStay(screen.Tick(PressConfirm())));
    REQUIRE_FALSE(screen.ShowingTimeOut());
    screen.Render(fb);
    REQUIRE(
      std::holds_alternative<screen_cmd::EndRun>(screen.Tick(PressConfirm()))
    );
  }

  SECTION("HiscoreEntryScreen edits, clamps, saves, and reloads HISCORE.DAT") {
    const std::filesystem::path save_path =
      std::filesystem::temp_directory_path() / "kellogg_entry_test" /
      "HISCORE.DAT";
    std::error_code ec;
    std::filesystem::remove_all(save_path.parent_path(), ec);

    RunState run;
    const ScreenContext ctx{
      .menu_assets = menu_assets,
      .small_font = small_font,
      .strings = strings,
      .audio = audio,
      .run_state = run,
    };
    HiscoreTable table;
    HiscoreEntryScreen entry(ctx, table, save_path);
    (void)entry.Enter(150000U, 420U, 21);
    REQUIRE(entry.IsEditing());
    REQUIRE(synth.IsMusicPlaying());
    REQUIRE(synth.CurrentSubsong() == 2);  // TITEL subsong 2

    auto type_key = [&](char ch) {
      engine::InputState in;
      in.PushTypedChar(ch);
      in.any_key_pressed = true;
      REQUIRE(IsStay(entry.Tick(in)));
    };
    type_key('T');
    type_key('O');
    type_key('X');

    engine::InputState bs;
    bs.backspace_pressed = true;
    bs.any_key_pressed = true;
    REQUIRE(IsStay(entry.Tick(bs)));

    type_key('N');
    type_key('Y');
    entry.Render(fb);

    engine::InputState enter;
    enter.enter_pressed = true;
    enter.confirm_pressed = true;
    enter.any_key_pressed = true;
    REQUIRE(IsStay(entry.Tick(enter)));
    REQUIRE_FALSE(entry.IsEditing());
    REQUIRE(
      std::holds_alternative<screen_cmd::GoToMainMenu>(
        entry.Tick(PressConfirm())
      )
    );

    const HiscoreTable reloaded = HiscoreTable::LoadOrDefault(save_path);
    REQUIRE(reloaded.Entries()[0].name == "TONY");
    REQUIRE(reloaded.Entries()[0].score == 150000U);
    REQUIRE(reloaded.Entries()[0].total_items == 420U);
    REQUIRE(reloaded.Entries()[0].level_reached == 21U);

    std::filesystem::remove_all(save_path.parent_path(), ec);
  }
}

}  // namespace
}  // namespace kellogg::game
