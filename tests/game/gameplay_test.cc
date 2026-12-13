#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "assets/asset_types.h"
#include "assets/chocos_dialogs.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "audio/audio_catalog.h"
#include "audio/tfmx_synthesizer.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/audio_controller.h"
#include "game/game_strings.h"
#include "game/run_state.h"
#include "game/screen_types.h"
#include "game/screens/chocos_dialog_overlay.h"
#include "game/screens/gameplay_renderer.h"
#include "game/screens/gameplay_screen.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/small_font_renderer.h"
#include "support/original_data.h"
#include "world/enemies/enemy_types.h"
#include "world/entity_ids.h"
#include "world/level_world.h"
#include "world/player/player_state.h"
#include "world/render_queue.h"

namespace kellogg::game {
namespace {

TEST_CASE(
  "GameplayScreen runs W1L1 with movement, pause, cheat hotkeys, and snapshots",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const MenuAssets menu_assets = LoadMenuAssets(archive);
  const presentation::SmallFont font = LoadSmallFont(archive);
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  RunState run_state;
  run_state.cheats = true;
  run_state.health = world::kPlayerMinRespawnHealth;
  run_state.score = 1200U;
  run_state.total_items = 45U;

  GameplayScreen screen(
    {
      .menu_assets = menu_assets,
      .small_font = font,
      .strings = Strings(Locale::kGerman),
      .audio = audio,
      .run_state = run_state,
    },
    archive
  );

  (void)screen.Enter(1);
  REQUIRE(screen.LevelNumber() == 1);
  REQUIRE(screen.World() != nullptr);
  REQUIRE(screen.World()->Player().character == assets::CharacterId::kTony);
  REQUIRE(screen.World()->Player().health == world::kPlayerMinRespawnHealth);
  REQUIRE(screen.World()->TimerSeconds() == 599);

  const int start_x = screen.World()->Player().body.PixelX();

  // Walk right for 70 ticks (1 second): player moves right and timer
  // decrements.
  engine::InputState walk_right;
  walk_right.right = true;
  for (int i = 0; i < 70; ++i) {
    REQUIRE(IsStay(screen.Tick(walk_right)));
  }

  REQUIRE(screen.World()->Player().body.PixelX() > start_x);
  REQUIRE(screen.World()->TimerSeconds() == 598);

  // Render() populates the 320x200 framebuffer independently of Tick().
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  screen.Render(fb);
  REQUIRE(fb.Width() == engine::kLogicalWidth);
  REQUIRE(fb.Height() == engine::kLogicalHeight);

  // Pause toggle freezes timer and movement.
  engine::InputState toggle_pause;
  toggle_pause.pause_pressed = true;
  (void)screen.Tick(toggle_pause);
  REQUIRE(screen.IsPaused());

  const int paused_x = screen.World()->Player().body.PixelX();
  for (int i = 0; i < 75; ++i) {
    (void)screen.Tick(walk_right);
  }

  REQUIRE(screen.World()->Player().body.PixelX() == paused_x);
  REQUIRE(screen.World()->TimerSeconds() == 598);

  // Unpause and verify original START.EXE cheat hotkeys 1-4.
  (void)screen.Tick(toggle_pause);
  REQUIRE_FALSE(screen.IsPaused());

  // Cheats disabled ignores hotkeys 1-4.
  run_state.cheats = false;
  engine::InputState key_1;
  key_1.digit_pressed = '1';
  (void)screen.Tick(key_1);
  REQUIRE(screen.World()->Player().health == world::kPlayerMinRespawnHealth);
  run_state.cheats = true;

  // '1': Full Health (12 half-hearts = 6 full hearts).
  REQUIRE(IsStay(screen.Tick(key_1)));
  REQUIRE(screen.World()->Player().health == world::kPlayerMaxHealth);
  REQUIRE(run_state.health == world::kPlayerMaxHealth);

  // '3': Grant all 3 keys (0x07).
  engine::InputState key_3;
  key_3.digit_pressed = '3';
  REQUIRE(IsStay(screen.Tick(key_3)));
  REQUIRE(screen.World()->Inventory().keys_mask == assets::kAllKeysMask);

  // '4': Level select overlay (0..21 wrapping both directions, ESC cancels,
  // Confirm returns EnterGameplay).
  engine::InputState key_4;
  key_4.digit_pressed = '4';
  REQUIRE(IsStay(screen.Tick(key_4)));
  REQUIRE(screen.CheatLevelSelectCursor() == 1);
  screen.Render(fb);

  engine::InputState press_down;
  press_down.down = true;
  press_down.down_pressed = true;
  (void)screen.Tick(press_down);
  REQUIRE(screen.CheatLevelSelectCursor() == 0);
  (void)screen.Tick(press_down);
  REQUIRE(screen.CheatLevelSelectCursor() == assets::kCampaignLevelCount);

  engine::InputState press_up;
  press_up.up = true;
  press_up.up_pressed = true;
  (void)screen.Tick(press_up);
  REQUIRE(screen.CheatLevelSelectCursor() == 0);

  engine::InputState press_back;
  press_back.back_pressed = true;
  REQUIRE(IsStay(screen.Tick(press_back)));
  REQUIRE_FALSE(screen.CheatLevelSelectCursor().has_value());

  REQUIRE(IsStay(screen.Tick(key_4)));
  REQUIRE(screen.CheatLevelSelectCursor() == 1);
  (void)screen.Tick(press_up);
  REQUIRE(screen.CheatLevelSelectCursor() == 2);
  engine::InputState press_confirm;
  press_confirm.confirm = true;
  press_confirm.confirm_pressed = true;
  const ScreenCommand warp_cmd = screen.Tick(press_confirm);
  const auto* warp_req = std::get_if<screen_cmd::EnterGameplay>(&warp_cmd);
  REQUIRE(warp_req != nullptr);
  REQUIRE(warp_req->level == 2);
  REQUIRE_FALSE(screen.CheatLevelSelectCursor().has_value());

  // '2': Instant level clear triggers EnterBonusTally.
  engine::InputState key_2;
  key_2.digit_pressed = '2';
  const ScreenCommand clear_cmd = screen.Tick(key_2);
  REQUIRE(std::holds_alternative<screen_cmd::EnterBonusTally>(clear_cmd));

  // ESC restores level-start score/items snapshot and returns to overworld even
  // on lives == 1 without losing a life (matching READ.ME; see QUIRKS.md).
  run_state.lives = 1;
  run_state.score += 350U;
  run_state.total_items += 10U;
  run_state.flakes = 10U;
  const ScreenCommand esc_cmd = screen.Tick(press_back);
  REQUIRE(std::holds_alternative<screen_cmd::EnterOverworld>(esc_cmd));
  REQUIRE(run_state.lives == 1);
  REQUIRE(run_state.score == 1200U);
  REQUIRE(run_state.total_items == 45U);
  REQUIRE(run_state.flakes == 0U);
}

TEST_CASE(
  "GameplayScreen restores level-start score/items snapshot on player death",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const MenuAssets menu_assets = LoadMenuAssets(archive);
  const presentation::SmallFont font = LoadSmallFont(archive);
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  RunState run_state;
  run_state.lives = 3;
  run_state.score = 500U;
  run_state.total_items = 12U;

  GameplayScreen screen(
    {
      .menu_assets = menu_assets,
      .small_font = font,
      .strings = Strings(Locale::kGerman),
      .audio = audio,
      .run_state = run_state,
    },
    archive
  );

  (void)screen.Enter(1);
  run_state.score += 250U;
  run_state.total_items += 7U;

  // Walk right in W1L1 until Tony takes fatal damage / falls into a pit and
  // finishes the 350-frame death sequence, losing 1 life and respawning.
  engine::InputState walk_right;
  walk_right.right = true;
  bool respawned = false;
  for (int i = 0; i < 4000; ++i) {
    (void)screen.Tick(walk_right);
    if (run_state.lives < 3) {
      respawned = true;
      break;
    }
  }

  REQUIRE(respawned);
  REQUIRE(run_state.lives == 2);
  REQUIRE(run_state.score == 500U);
  REQUIRE(run_state.total_items == 12U);
  REQUIRE(run_state.flakes == 0U);
  REQUIRE(screen.World()->Inventory().collected_flakes == 0);
  REQUIRE(screen.World()->Inventory().keys_mask == 0U);
  REQUIRE(screen.World()->Player().health == world::kPlayerMinRespawnHealth);
}

TEST_CASE(
  "LoadGameplaySpriteAssets merges all 14 enemy SRB files without collisions",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const GameplaySpriteAssets sprites = LoadGameplaySpriteAssets(archive);
  const assets::SpriteSheet& enemies = sprites.enemy_sprites;
  REQUIRE(enemies.Frames().size() == 84U);

  for (const assets::SpriteFrame& frame : enemies.Frames()) {
    REQUIRE(frame.id >= 0x064U);
    REQUIRE(frame.id <= 0x0FFU);
    REQUIRE(enemies.Find(frame.id) == &frame);
  }

  const auto required_ids = std::to_array<std::uint16_t>({
    0x064U,
    0x065U,
    0x066U,
    0x067U,
    0x068U,
    0x06CU,
    0x06DU,
    0x06EU,
    0x06FU,
    0x070U,
    0x071U,
    0x072U,
    0x0C9U,
    0x079U,
    0x07AU,
    0x07BU,
    0x07CU,
    0x07DU,
    0x07EU,
    0x095U,
    0x0C7U,
    0x094U,
    0x0C6U,
    0x07FU,
    0x080U,
    0x081U,
    0x082U,
    0x08CU,
    0x08DU,
    0x08EU,
    0x0C8U,
    0x0CAU,
    0x0CBU,
    0x0CCU,
    0x0CDU,
    0x0CEU,
    0x0FBU,
    0x0FFU,
  });
  for (const std::uint16_t id : required_ids) {
    REQUIRE(enemies.Find(id) != nullptr);
  }

  // Separate banks remain populated and independent (e.g. 0x25D overlap).
  REQUIRE(sprites.vitamin_sprites.Find(0x25DU) != nullptr);
  REQUIRE(sprites.keys_sprites.Find(0x25DU) != nullptr);
}

TEST_CASE(
  "Real campaign levels spawn enemies with valid enemy sprite frames",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const GameplaySpriteAssets sprites = LoadGameplaySpriteAssets(archive);

  // Check W1L1 (20 enemies), W1L2 (46 enemies incl. underwater), W3L5 (98).
  constexpr std::array<std::string_view, 3> kStems = {"W1L1", "W1L2", "W3L5"};
  for (const std::string_view stem : kStems) {
    assets::LevelAssets level =
      assets::LoadLevel(archive, stem, assets::CharacterId::kTony);
    world::LevelWorld world(
      level.world,
      std::move(level.map),
      std::move(level.area),
      assets::CharacterId::kTony,
      world::kPlayerMaxHealth
    );

    REQUIRE_FALSE(world.Enemies().Spawns().Slots().empty());

    // Step 120 ticks and verify every emitted enemy sprite resolves cleanly.
    const engine::InputState idle{};
    for (int t = 0; t < 120; ++t) {
      (void)world.Step(idle);
      std::vector<world::SpriteDrawCmd> queue;
      world.EmitSprites(queue);
      for (const world::SpriteDrawCmd& cmd : queue) {
        if (cmd.bank == world::SpriteBankId::kEnemies) {
          REQUIRE(sprites.enemy_sprites.Find(cmd.sprite_id) != nullptr);
        }
      }
    }
  }

  // Verify all enemy death-tumble & helmet debris sprite frames resolve.
  constexpr std::array<std::uint16_t, 9> kDeathSpriteIds = {
    0x0088U,
    0x0089U,
    0x008AU,
    0x008BU,
    0x008CU,
    0x008DU,
    0x008EU,
    0x00CEU,
    0x007FU,
  };
  for (const std::uint16_t death_sid : kDeathSpriteIds) {
    REQUIRE(sprites.enemy_sprites.Find(death_sid) != nullptr);
  }

  // Verify W1L2 underwater ants convert to SnorkelingBehavior, and ground ants
  // respect exact START.EXE W1L2 patrol/slope/ledge boundaries.
  assets::LevelAssets w1l2 =
    assets::LoadLevel(archive, "W1L2", assets::CharacterId::kSmacks);
  world::LevelWorld w1l2_world(
    w1l2.world,
    std::move(w1l2.map),
    std::move(w1l2.area),
    assets::CharacterId::kSmacks,
    world::kPlayerMaxHealth
  );

  // Place player safely in the lower pit (950, 448) below W1L2 Edge-Jumper
  // (754, 384) and step 260 ticks: must turn at uphill slope 2019 (x=724) and
  // leap off right ledge 4027 (x=920), matching live START.EXE traces.
  w1l2_world.TeleportPlayer(950, 448);
  int jumper_min_x = 10000;
  int jumper_max_x = 0;
  bool jumper_leaped = false;
  for (int i = 0; i < 260; ++i) {
    (void)w1l2_world.Step({});
    for (
      const world::EnemyInstance& enemy : w1l2_world.Enemies().ActiveEnemies()
    ) {
      if (
        const auto* ej =
          std::get_if<world::EdgeJumpingBehavior>(&enemy.behavior)
      ) {
        if (enemy.home_x == 754) {
          jumper_min_x = std::min(jumper_min_x, enemy.body.PixelX());
          jumper_max_x = std::max(jumper_max_x, enemy.body.PixelX());
          if (ej->leaping) {
            jumper_leaped = true;
          }
        }
      }
    }
  }

  REQUIRE(jumper_min_x == 723);
  REQUIRE(jumper_max_x >= 920);
  REQUIRE(jumper_leaped);

  w1l2_world.TeleportPlayer(720, 480);  // near underwater ants in W1L2
  bool found_snorkel = false;
  for (
    const world::EnemyInstance& enemy : w1l2_world.Enemies().ActiveEnemies()
  ) {
    if (std::holds_alternative<world::SnorkelingBehavior>(enemy.behavior)) {
      found_snorkel = true;
      break;
    }
  }

  REQUIRE(found_snorkel);
}

TEST_CASE("ChocosDialogOverlay paginates, gates input, animates, and renders") {
  // Empty input still produces one dismissible page; UTF-8 umlauts count as 1
  // glyph each ("türen sind schön!!" == 18 glyphs).
  const auto empty_pages = PaginateChocosDialog("");
  REQUIRE(empty_pages.size() == 1U);
  REQUIRE(empty_pages[0].empty());

  const auto umlaut_pages = PaginateChocosDialog("türen sind schön!! ende");
  REQUIRE(umlaut_pages.size() == 1U);
  REQUIRE(umlaut_pages[0].size() == 2U);
  REQUIRE(umlaut_pages[0][0] == "türen sind schön!!");
  REQUIRE(umlaut_pages[0][1] == "ende");

  auto make_solid_pcc = [](int w, int h, std::uint8_t color) {
    assets::PccImage img;
    img.width = w;
    img.height = h;
    img.pixels.assign(static_cast<std::size_t>(w * h), color);
    return img;
  };

  ChocosDialogAssets assets{};
  for (std::size_t i = 0; i < assets.frame.size(); ++i) {
    assets.frame[i] =
      make_solid_pcc(16, 16, static_cast<std::uint8_t>(97U + i));
  }

  assets.frame[0].pixels[0] = 0;  // transparent corner pixel in FRA_LO
  assets.portrait = make_solid_pcc(80, 80, 65);
  for (assets::PccImage& m : assets.mouth) {
    m = make_solid_pcc(30, 22, 70);
  }

  for (assets::PccImage& h : assets.hand) {
    h = make_solid_pcc(22, 27, 71);
  }

  for (assets::PccImage& e : assets.eyes) {
    e = make_solid_pcc(12, 4, 72);
  }

  assets.dialogs[assets::ChocosDialogId(0, 1)] =
    "eins zwei drei vier fuenf sechs sieben acht neun zehn elf zwoelf "
    "dreizehn vierzehn fuenfzehn sechzehn siebzehn achtzehn neunzehn zwanzig";

  presentation::SmallFont font;
  ChocosDialogOverlay overlay(
    std::move(assets),
    font,
    Strings(Locale::kGerman)
  );

  REQUIRE_FALSE(overlay.Open(0, 0));
  REQUIRE_FALSE(overlay.Open(0, 2));
  REQUIRE(overlay.Open(0, 1));
  REQUIRE(overlay.PageCount() == 2U);
  REQUIRE(overlay.CurrentPageIndex() == 0U);

  // Holding Space from the triggering jump must not skip page 0.
  engine::InputState hold_confirm;
  hold_confirm.confirm = true;
  REQUIRE_FALSE(overlay.Tick(hold_confirm));
  REQUIRE(overlay.CurrentPageIndex() == 0U);

  // Release Space and run idle ticks until mouth, hand, and eye overlays draw.
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  auto pixel_at = [&fb](int x, int y) {
    return fb.Pixels()[static_cast<std::size_t>(y * fb.Width() + x)];
  };

  bool saw_mouth = false;
  bool saw_hand = false;
  bool saw_eye = false;
  for (int i = 0; i < 2500 && !(saw_mouth && saw_hand && saw_eye); ++i) {
    REQUIRE_FALSE(overlay.Tick({}));
    fb.Clear(42);
    engine::Blitter blitter(fb);
    overlay.Render(blitter);
    saw_mouth = saw_mouth || pixel_at(64, 68) == 70;
    saw_hand = saw_hand || pixel_at(33, 68) == 71;
    saw_eye = saw_eye || pixel_at(74, 64) == 72;
  }

  REQUIRE(saw_mouth);
  REQUIRE(saw_hand);
  REQUIRE(saw_eye);
  REQUIRE(pixel_at(15, 32) == 42);    // outside frame untouched
  REQUIRE(pixel_at(16, 32) == 42);    // transparent corner preserves background
  REQUIRE(pixel_at(17, 32) == 97);    // FRA_LO solid pixel
  REQUIRE(pixel_at(140, 60) == 101);  // FRA_M (index 4 -> 97+4)
  REQUIRE(pixel_at(32, 48) == 65);    // portrait

  // ESC does not close the dialog (matches START.EXE).
  engine::InputState esc;
  esc.back_pressed = true;
  REQUIRE_FALSE(overlay.Tick(esc));
  REQUIRE(overlay.IsOpen());

  // Pressing Space advances to page 1 and re-arms release-gate.
  engine::InputState press_confirm;
  press_confirm.confirm = true;
  press_confirm.confirm_pressed = true;
  REQUIRE_FALSE(overlay.Tick(press_confirm));
  REQUIRE(overlay.CurrentPageIndex() == 1U);
  REQUIRE_FALSE(overlay.Tick(hold_confirm));

  // Release then press Alt on last page closes the dialog.
  REQUIRE_FALSE(overlay.Tick({}));
  engine::InputState press_alt;
  press_alt.special = true;
  press_alt.special_pressed = true;
  REQUIRE(overlay.Tick(press_alt));
  REQUIRE_FALSE(overlay.IsOpen());
}

TEST_CASE(
  "GameplayScreen opens, pauses, renders, and closes Chocos dialog in W1L0",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const MenuAssets menu_assets = LoadMenuAssets(archive);
  const ChocosDialogAssets chocos_assets = LoadChocosDialogAssets(archive);
  const presentation::SmallFont font = LoadSmallFont(archive);
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  RunState run_state;

  // Verify Chocos overlay PCC dimensions and START.EXE W1L0 @0 pagination.
  for (const assets::PccImage& tile : chocos_assets.frame) {
    REQUIRE(tile.width == 16);
    REQUIRE(tile.height == 16);
  }

  REQUIRE(chocos_assets.portrait.width == 80);
  REQUIRE(chocos_assets.portrait.height == 80);
  for (const assets::PccImage& mouth : chocos_assets.mouth) {
    REQUIRE(mouth.width == 30);
    REQUIRE(mouth.height == 22);
  }

  for (const assets::PccImage& hand : chocos_assets.hand) {
    REQUIRE(hand.width == 22);
    REQUIRE(hand.height == 27);
  }

  for (const assets::PccImage& eye : chocos_assets.eyes) {
    REQUIRE(eye.width == 12);
    REQUIRE(eye.height == 4);
  }

  const auto pages0 = PaginateChocosDialog(chocos_assets.dialogs.at(0));
  REQUIRE(pages0.size() == 8U);
  REQUIRE(pages0[0].size() == 7U);
  REQUIRE(pages0[0][0] == "hallo, ich bin");
  REQUIRE(pages0[0][6] == "aufgabe im spiel");
  REQUIRE(pages0[7].size() == 1U);
  REQUIRE(pages0[7][0] == "fragezeichen.");

  GameplayScreen screen(
    {
      .menu_assets = menu_assets,
      .small_font = font,
      .strings = Strings(Locale::kGerman),
      .audio = audio,
      .run_state = run_state,
    },
    archive
  );

  (void)screen.Enter(kTutorialLevelNumber);
  REQUIRE(screen.World() != nullptr);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kTonyFanfare).subsong
  );

  // Walk slightly left under the first '?' block (tx=10, ty=23) and jump.
  engine::InputState walk_left;
  walk_left.left = true;
  for (int i = 0; i < 6; ++i) {
    (void)screen.Tick(walk_left);
  }

  engine::InputState jump_press;
  jump_press.confirm = true;
  jump_press.confirm_pressed = true;
  engine::InputState jump_hold;
  jump_hold.confirm = true;
  for (int i = 0; i < 30 && !screen.ChocosDialog().IsOpen(); ++i) {
    (void)screen.Tick(i == 0 ? jump_press : jump_hold);
  }

  REQUIRE(screen.ChocosDialog().IsOpen());
  REQUIRE(screen.ChocosDialog().PageCount() == 8U);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kChocosDialog).subsong
  );

  // World movement and timer freeze while dialog is open.
  const int frozen_x = screen.World()->Player().body.PixelX();
  const int frozen_y = screen.World()->Player().body.PixelY();
  const int frozen_timer = screen.World()->TimerSeconds();
  for (int i = 0; i < 80; ++i) {
    (void)screen.Tick({});
  }

  REQUIRE(screen.World()->Player().body.PixelX() == frozen_x);
  REQUIRE(screen.World()->Player().body.PixelY() == frozen_y);
  REQUIRE(screen.World()->TimerSeconds() == frozen_timer);

  // Render overlay on top of frozen playfield + HUD.
  engine::Framebuffer fb(engine::kLogicalWidth, engine::kLogicalHeight);
  screen.Render(fb);
  REQUIRE(
    fb.Pixels()[static_cast<std::size_t>(48 * fb.Width() + 120)] == 100
  );  // FRA_M center fill between portrait and text
  REQUIRE(
    fb.Pixels()[static_cast<std::size_t>(60 * fb.Width() + 140)] != 100
  );  // Rendered text glyph over FRA_M

  // Advance through all 8 pages and confirm dialog closes and restores music.
  for (std::size_t page = 0; page < 8U; ++page) {
    REQUIRE(screen.ChocosDialog().IsOpen());
    REQUIRE(screen.ChocosDialog().CurrentPageIndex() == page);
    (void)screen.Tick({});
    (void)screen.Tick(jump_press);
  }

  REQUIRE_FALSE(screen.ChocosDialog().IsOpen());
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kNatur1).subsong
  );
}

TEST_CASE(
  "GameplayScreen plays character fanfares, switch booth music, and steps HUD "
  "hearts",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const MenuAssets menu_assets = LoadMenuAssets(archive);
  const presentation::SmallFont font = LoadSmallFont(archive);
  audio::TfmxSynthesizer synth;
  AudioController audio(archive, synth);
  RunState run_state;

  GameplayScreen screen(
    {
      .menu_assets = menu_assets,
      .small_font = font,
      .strings = Strings(Locale::kGerman),
      .audio = audio,
      .run_state = run_state,
    },
    archive
  );

  // Level 8 (W2L1, Coco): plays Coco fanfare (subsong 12, 215 ticks), steps
  // HUD hearts +1 half-heart/tick from 0 -> 12, then switches to kUrwald1.
  (void)screen.Enter(8);
  REQUIRE(screen.DisplayedHealthHalfHearts() == 0);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kCocoFanfare).subsong
  );
  for (int i = 1; i <= world::kPlayerMaxHealth; ++i) {
    (void)screen.Tick({});
    REQUIRE(screen.DisplayedHealthHalfHearts() == i);
  }

  for (
    int i = world::kPlayerMaxHealth; i < audio::kCocoFanfareFrames - 1; ++i
  ) {
    (void)screen.Tick({});
  }

  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kCocoFanfare).subsong
  );
  (void)screen.Tick({});
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kUrwald1).subsong
  );

  // Level 15 (W3L1, Toucan): plays Toucan fanfare (subsong 13, 335 ticks).
  (void)screen.Enter(15);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kToucanFanfare).subsong
  );
  for (int i = 0; i < audio::kToucanFanfareFrames; ++i) {
    (void)screen.Tick({});
  }

  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kBurg1).subsong
  );

  // W1L0: Switch Booth switches music to kOverworld and restores kNatur1 on
  // close; Exit Door plays Smacks clear fanfare before returning kCompleted.
  (void)screen.Enter(kTutorialLevelNumber);
  const auto find_entity = [&](std::uint8_t tid) {
    const auto& ents = screen.World()->Area().entities;
    const auto it = std::ranges::find_if(ents, [tid](const auto& e) {
      return e.type_id == tid;
    });
    REQUIRE(it != ents.end());
    return *it;
  };

  const auto switch_door = find_entity(world::kEntitySwitchDoor);
  screen.World()->TeleportPlayer(
    static_cast<int>(switch_door.x) + 16,
    static_cast<int>(switch_door.y) + 24
  );
  for (int i = 0; i < 30 && !screen.World()->Player().IsGrounded(); ++i) {
    (void)screen.Tick({});
  }

  REQUIRE(screen.World()->Player().IsGrounded());
  engine::InputState press_alt;
  press_alt.special = true;
  press_alt.special_pressed = true;
  (void)screen.Tick(press_alt);
  REQUIRE(screen.IsSwitchBoothOpen());
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kOverworld).subsong
  );

  // Select Smacks (right once from Tony) and confirm -> restores kNatur1.
  engine::InputState press_right;
  press_right.right = true;
  press_right.right_pressed = true;
  (void)screen.Tick(press_right);
  engine::InputState press_confirm;
  press_confirm.confirm = true;
  press_confirm.confirm_pressed = true;
  (void)screen.Tick(press_confirm);
  REQUIRE_FALSE(screen.IsSwitchBoothOpen());
  REQUIRE(screen.World()->Player().character == assets::CharacterId::kSmacks);
  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kNatur1).subsong
  );

  // Enter Exit Door -> 70-tick walk-in -> Smacks clear fanfare (370 ticks) ->
  // kCompletedLevel.
  const auto exit_door = find_entity(world::kEntityExitDoor);
  screen.World()->TeleportPlayer(
    static_cast<int>(exit_door.x) + 16,
    static_cast<int>(exit_door.y) + 24
  );
  for (int i = 0; i < 30 && !screen.World()->Player().IsGrounded(); ++i) {
    (void)screen.Tick({});
  }

  REQUIRE(screen.World()->Player().IsGrounded());
  (void)screen.Tick(press_alt);
  REQUIRE(screen.World()->Player().IsExitingDoor());
  for (int i = 0; i < world::kPlayerExitDoorFrames - 1; ++i) {
    REQUIRE(IsStay(screen.Tick({})));
  }

  REQUIRE(
    synth.CurrentSubsong() ==
    audio::MusicSpec(audio::MusicTrack::kSmacksFanfare).subsong
  );
  for (int i = 0; i < audio::kSmacksFanfareFrames - 1; ++i) {
    REQUIRE(IsStay(screen.Tick({})));
  }

  const ScreenCommand complete_cmd = screen.Tick({});
  const auto* menu_req = std::get_if<screen_cmd::GoToMainMenu>(&complete_cmd);
  REQUIRE(menu_req != nullptr);
  REQUIRE(menu_req->reset_run);
}

}  // namespace
}  // namespace kellogg::game
