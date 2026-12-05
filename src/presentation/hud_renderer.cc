#include "presentation/hud_renderer.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "assets/asset_types.h"
#include "assets/srb.h"
#include "engine/blitter.h"
#include "presentation/screen_layout.h"
#include "presentation/sprite_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::presentation {
namespace {

struct Point {
  int x = 0;
  int y = 0;
};

struct DigitField {
  int x = 0;
  int y = 0;
  int step_x = 0;
  int digits = 0;
};

constexpr std::size_t kKeySlotCount = 3;
constexpr std::size_t kHeartCount = 6;

struct HudLayout {
  Point cereal_icon;
  Point face_icon;
  DigitField flakes;
  std::array<Point, kKeySlotCount> key_slots;
  int empty_key_right_offset = 0;
  DigitField score;
  std::array<Point, kHeartCount> hearts;
  DigitField lives;
  DigitField timer_minutes;
  DigitField timer_seconds;
};

struct HudSpriteIds {
  std::uint16_t cereal_icon = 0;
  std::uint16_t face_icon = 0;
  std::uint16_t digit_zero = 0;
  std::uint16_t full_heart = 0;
  std::uint16_t half_heart = 0;
  std::uint16_t empty_heart = 0;
  std::array<std::uint16_t, kKeySlotCount> keys{};
  std::uint16_t empty_key_left = 0;
};

constexpr HudLayout kLayout{
  .cereal_icon = {58, 5},
  .face_icon = {254, 5},
  .flakes = {75, 6, 8, 3},
  .key_slots = {{{106, 4}, {122, 4}, {138, 4}}},
  .empty_key_right_offset = 8,
  .score = {162, 6, 8, 6},
  .hearts = {{{218, 4}, {228, 4}, {238, 4}, {218, 13}, {228, 13}, {238, 13}}},
  .lives = {272, 6, 8, 1},
  .timer_minutes = {288, 6, 8, 1},
  .timer_seconds = {299, 6, 8, 2},
};

constexpr HudSpriteIds kSprites{
  .cereal_icon = 0x0030U,
  .face_icon = 0x0031U,
  .digit_zero = 0x01F4U,
  .full_heart = 0x01FEU,
  .half_heart = 0x01FFU,
  .empty_heart = 0x0200U,
  .keys = {0x0203U, 0x0204U, 0x0202U},
  .empty_key_left = 0x0206U,
};

constexpr std::uint32_t kDecimalBase = 10U;
constexpr std::uint32_t kMaxFlakes = 999U;
constexpr std::uint32_t kMaxScore = 999999U;
constexpr int kMaxHalfHearts = 12;
constexpr int kHalfHeartsPerHeart = 2;
constexpr std::uint32_t kMaxLives = 9U;
constexpr int kMaxTimerSeconds = 599;
constexpr int kSecondsPerMinute = 60;

void DrawSpriteId(
  engine::Blitter& blitter,
  const assets::SpriteSheet& sheet,
  std::uint16_t sprite_id,
  int x,
  int y
) noexcept {
  if (
    const assets::SpriteFrame* frame = sheet.Find(sprite_id); frame != nullptr
  ) {
    DrawSprite(blitter, *frame, x, y);
  }
}

void DrawFixedDigits(
  engine::Blitter& blitter,
  const assets::SpriteSheet& sprites,
  const DigitField& field,
  int dst_y,
  std::uint32_t value
) noexcept {
  for (int i = field.digits - 1; i >= 0; --i) {
    const auto digit = static_cast<std::uint16_t>(value % kDecimalBase);
    value /= kDecimalBase;
    DrawSpriteId(
      blitter,
      sprites,
      static_cast<std::uint16_t>(kSprites.digit_zero + digit),
      field.x + i * field.step_x,
      dst_y + field.y
    );
  }
}

}  // namespace

void DrawHudBar(
  engine::Blitter& blitter,
  const assets::HudAssets& hud_assets,
  const assets::SpriteSheet& character_sprites,
  const HudState& state,
  int dst_y
) noexcept {
  const engine::SurfaceView bar = AsSurface(hud_assets.bar);
  const int bar_h = std::min(bar.height, kHudHeight);
  blitter.BlitOpaque(bar, {0, 0, bar.width, bar_h}, 0, dst_y);

  DrawSpriteId(
    blitter,
    character_sprites,
    kSprites.cereal_icon,
    kLayout.cereal_icon.x,
    dst_y + kLayout.cereal_icon.y
  );
  DrawSpriteId(
    blitter,
    character_sprites,
    kSprites.face_icon,
    kLayout.face_icon.x,
    dst_y + kLayout.face_icon.y
  );

  const auto flakes =
    std::min(static_cast<std::uint32_t>(std::max(0, state.flakes)), kMaxFlakes);
  DrawFixedDigits(blitter, hud_assets.sprites, kLayout.flakes, dst_y, flakes);

  for (std::size_t i = 0; i < kLayout.key_slots.size(); ++i) {
    const Point slot = kLayout.key_slots[i];
    const bool has_key =
      (state.keys_mask & assets::KeyBitForSlot(static_cast<unsigned>(i))) != 0U;
    if (has_key) {
      DrawSpriteId(
        blitter,
        hud_assets.sprites,
        kSprites.keys[i],
        slot.x,
        dst_y + slot.y
      );
    } else {
      DrawSpriteId(
        blitter,
        hud_assets.sprites,
        kSprites.empty_key_left,
        slot.x,
        dst_y + slot.y
      );
      DrawSpriteId(
        blitter,
        hud_assets.sprites,
        kSprites.empty_heart,
        slot.x + kLayout.empty_key_right_offset,
        dst_y + slot.y
      );
    }
  }

  DrawFixedDigits(
    blitter,
    hud_assets.sprites,
    kLayout.score,
    dst_y,
    std::min(state.score, kMaxScore)
  );

  const int half_hearts =
    std::clamp(state.health_half_hearts, 0, kMaxHalfHearts);
  for (std::size_t i = 0; i < kLayout.hearts.size(); ++i) {
    const Point pos = kLayout.hearts[i];
    const int units = half_hearts - static_cast<int>(i) * kHalfHeartsPerHeart;
    std::uint16_t sprite_id = kSprites.empty_heart;
    if (units >= kHalfHeartsPerHeart) {
      sprite_id = kSprites.full_heart;
    } else if (units == 1) {
      sprite_id = kSprites.half_heart;
    }

    DrawSpriteId(blitter, hud_assets.sprites, sprite_id, pos.x, dst_y + pos.y);
  }

  const auto lives =
    std::min(static_cast<std::uint32_t>(std::max(0, state.lives)), kMaxLives);
  DrawFixedDigits(blitter, hud_assets.sprites, kLayout.lives, dst_y, lives);

  const int timer = std::clamp(state.timer_seconds, 0, kMaxTimerSeconds);
  DrawFixedDigits(
    blitter,
    hud_assets.sprites,
    kLayout.timer_minutes,
    dst_y,
    static_cast<std::uint32_t>(timer / kSecondsPerMinute)
  );
  DrawFixedDigits(
    blitter,
    hud_assets.sprites,
    kLayout.timer_seconds,
    dst_y,
    static_cast<std::uint32_t>(timer % kSecondsPerMinute)
  );
}

}  // namespace kellogg::presentation
