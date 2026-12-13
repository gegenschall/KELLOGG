#include "game/screens/bonus_tally_screen.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <string_view>

#include "assets/asset_types.h"
#include "assets/floppy_archive.h"
#include "assets/pcc.h"
#include "audio/audio_catalog.h"
#include "engine/blitter.h"
#include "engine/framebuffer.h"
#include "engine/input_state.h"
#include "game/run_state.h"
#include "game/screen_types.h"
#include "game/screens/screen.h"
#include "game/screens/screen_helpers.h"
#include "presentation/palette.h"
#include "presentation/small_font_renderer.h"
#include "presentation/surface_views.h"

namespace kellogg::game {
namespace {

// Exact 70 Hz timings and pixel coordinates from START.EXE Code2:
// FUN_1008_3d1a (bonus tally) and FUN_1008_4133 (boss tally).
constexpr int kTallyStepTicks = 2;
constexpr int kFlakeSfxPeriod = 6;
constexpr int kVitaminRevealTicks = 40;  // 0x28
constexpr int kPostTallyHoldTicks = 70;  // 0x46
constexpr std::uint32_t kPointsPerFlakeBonus = 10U;
constexpr std::uint32_t kBossPointsPerStep = 100U;  // 0x64
constexpr int kLevelsPerWorld = 7;
constexpr int kBossStepsPerWorld = 50;  // 0x32 -> 5000 / 10000 / 15000 pts

// Regular bonus tally layout (FUN_1008_3d1a).
constexpr int kScoreLabelX = 99;       // 0x63
constexpr int kScoreLabelY = 50;       // 0x32
constexpr int kScoreValueX = 159;      // 0x9f
constexpr int kItemIconLeftX = 32;     // 0x20
constexpr int kItemIconRightX = 158;   // 0x9e
constexpr int kItemIconY = 60;         // 0x3c
constexpr int kFlakesLineX = 50;       // 0x32
constexpr int kFlakesLineY = 65;       // 0x41
constexpr int kFlakesCountX = 263;     // 0x107
constexpr int kVitaminsHeaderX = 110;  // 0x6e
constexpr int kVitaminsHeaderY = 80;   // 0x50
constexpr int kVitaminBaseX = 90;      // 0x5a (+ (i+1) * 16)
constexpr int kVitaminStrideX = 16;
constexpr int kVitaminIconY = 95;  // 0x5f
constexpr int kExtraLifeX = 138;   // 0x8a
constexpr int kExtraLifeY = 120;   // 0x78
constexpr int kFaceIconX = 176;    // 0xb0
constexpr int kFaceIconY = 115;    // 0x73

// Boss tally layout (FUN_1008_4133).
constexpr int kBossCongratsX = 105;    // 0x69
constexpr int kBossCongratsY = 50;     // 0x32
constexpr int kBossMsgY = 70;          // 0x46
constexpr int kBossMsgCocoX = 70;      // 0x46
constexpr int kBossMsgToucanX = 42;    // 0x2a
constexpr int kBossMsgDragonX = 36;    // 0x24
constexpr int kBossScoreLabelX = 103;  // 0x67
constexpr int kBossScoreY = 90;        // 0x5a

[[nodiscard]] std::uint16_t SaturatingAddU16(
  std::uint16_t lhs,
  int rhs
) noexcept {
  if (rhs <= 0) {
    return lhs;
  }

  const std::uint32_t sum =
    static_cast<std::uint32_t>(lhs) + static_cast<std::uint32_t>(rhs);
  return static_cast<std::uint16_t>(
    std::min<std::uint32_t>(sum, std::numeric_limits<std::uint16_t>::max())
  );
}

}  // namespace

BonusTallyScreen::BonusTallyScreen(
  ScreenContext ctx,
  const assets::FloppyArchive& archive
)
    : ctx_(ctx),
      tally_assets_{
        .item_icons =
          {
            archive.Decode("ITE0.PCC", assets::DecodePcc),
            archive.Decode("ITE1.PCC", assets::DecodePcc),
            archive.Decode("ITE2.PCC", assets::DecodePcc),
            archive.Decode("ITE3.PCC", assets::DecodePcc),
          },
        .face_icons =
          {
            archive.Decode("FAC0.PCC", assets::DecodePcc),
            archive.Decode("FAC1.PCC", assets::DecodePcc),
            archive.Decode("FAC2.PCC", assets::DecodePcc),
            archive.Decode("FAC3.PCC", assets::DecodePcc),
          },
        .vitamins =
          {
            archive.Decode("VIT1.PCC", assets::DecodePcc),
            archive.Decode("VIT2.PCC", assets::DecodePcc),
            archive.Decode("VIT3.PCC", assets::DecodePcc),
            archive.Decode("VIT4.PCC", assets::DecodePcc),
            archive.Decode("VIT5.PCC", assets::DecodePcc),
            archive.Decode("VIT6.PCC", assets::DecodePcc),
          },
      },
      palette_(
        presentation::ToRgbaPalette(ctx.menu_assets.background.palette)
      ) {}

engine::RgbaPalette BonusTallyScreen::Enter(const BonusTallyParams& params) {
  is_boss_ = IsBossLevel(params.level_number);
  level_number_ = params.level_number;
  step_tick_ = 0;
  wait_ticks_ = 0;
  extra_lives_earned_ = 0;

  const int collected = std::max(0, params.collected_flakes);
  ctx_.run_state.total_items =
    SaturatingAddU16(ctx_.run_state.total_items, collected);
  ctx_.run_state.flakes = 0;

  ctx_.audio.EnsureBankLoaded(audio::AudioBankId::kOngame2);
  ctx_.audio.Synthesizer().StopMusic();

  if (is_boss_) {
    const int world_index = std::max(1, level_number_ / kLevelsPerWorld);
    remaining_boss_steps_ = world_index * kBossStepsPerWorld;
    phase_ = remaining_boss_steps_ > 0 ? Phase::kCountBossBonus
                                       : Phase::kPostTallyHold;
    if (phase_ == Phase::kPostTallyHold) {
      wait_ticks_ = kPostTallyHoldTicks;
    }

    return palette_;
  }

  total_collectibles_ = std::max(0, params.total_collectibles);
  counted_flakes_ = 0;
  remaining_flakes_ = collected;
  flake_sfx_stride_ = 0;

  collected_vitamins_mask_ = params.collected_vitamins_mask;
  revealed_vitamins_mask_ = 0;
  total_vitamins_ = std::clamp(
    params.total_vitamins,
    0,
    static_cast<int>(assets::kVitaminCount)
  );
  next_vitamin_idx_ = 0;
  revealed_vitamin_count_ = 0;

  phase_ = remaining_flakes_ > 0 ? Phase::kCountFlakes : Phase::kRevealVitamins;
  return palette_;
}

void BonusTallyScreen::CheckExtraLifeThreshold(bool play_sfx) {
  while (ctx_.run_state.score >= ctx_.run_state.next_extra_life_score) {
    if (play_sfx) {
      ctx_.audio.TriggerSfx(audio::SfxId::kKeyOrHeal);
    }

    ctx_.run_state.next_extra_life_score += kExtraLifeScoreInterval;
    ++extra_lives_earned_;
    ++ctx_.run_state.lives;
  }
}

ScreenCommand BonusTallyScreen::Tick(const engine::InputState& input) {
  switch (phase_) {
    case Phase::kCountFlakes: {
      ++step_tick_;
      if (step_tick_ < kTallyStepTicks) {
        return screen_cmd::Stay{};
      }

      step_tick_ = 0;
      if (remaining_flakes_ > 0) {
        if (flake_sfx_stride_ == 0) {
          ctx_.audio.TriggerSfx(audio::SfxId::kFlake);
        }

        flake_sfx_stride_ = (flake_sfx_stride_ + 1) % kFlakeSfxPeriod;
        ctx_.run_state.score += kPointsPerFlakeBonus;
        CheckExtraLifeThreshold(true);
        ++counted_flakes_;
        --remaining_flakes_;
      }

      if (remaining_flakes_ == 0) {
        phase_ = Phase::kRevealVitamins;
        wait_ticks_ = 0;
      }

      return screen_cmd::Stay{};
    }

    case Phase::kRevealVitamins: {
      if (wait_ticks_ > 0) {
        --wait_ticks_;
        return screen_cmd::Stay{};
      }

      while (next_vitamin_idx_ < static_cast<int>(assets::kVitaminCount)) {
        const auto bit = static_cast<std::uint8_t>(
          1U << static_cast<unsigned>(next_vitamin_idx_)
        );
        ++next_vitamin_idx_;
        if ((collected_vitamins_mask_ & bit) != 0U) {
          revealed_vitamins_mask_ =
            static_cast<std::uint8_t>(revealed_vitamins_mask_ | bit);
          ++revealed_vitamin_count_;
          ctx_.audio.TriggerSfx(audio::SfxId::kVitamin);
          wait_ticks_ = kVitaminRevealTicks;
          return screen_cmd::Stay{};
        }
      }

      if (
        revealed_vitamin_count_ > 0 &&
        revealed_vitamin_count_ == total_vitamins_
      ) {
        ctx_.audio.TriggerSfx(audio::SfxId::kKeyOrHeal);
        ++extra_lives_earned_;
        ++ctx_.run_state.lives;
      }

      phase_ = Phase::kPostTallyHold;
      wait_ticks_ = kPostTallyHoldTicks;
      return screen_cmd::Stay{};
    }

    case Phase::kCountBossBonus: {
      ++step_tick_;
      if (step_tick_ < kTallyStepTicks) {
        return screen_cmd::Stay{};
      }

      step_tick_ = 0;
      if (remaining_boss_steps_ > 0) {
        ctx_.run_state.score += kBossPointsPerStep;
        CheckExtraLifeThreshold(false);
        --remaining_boss_steps_;
      }

      if (remaining_boss_steps_ == 0) {
        phase_ = Phase::kPostTallyHold;
        wait_ticks_ = kPostTallyHoldTicks;
      }

      return screen_cmd::Stay{};
    }

    case Phase::kPostTallyHold: {
      if (wait_ticks_ > 0) {
        --wait_ticks_;
      }

      if (wait_ticks_ == 0) {
        ctx_.audio.PlayTrack(audio::MusicTrack::kScore, true);
        phase_ = Phase::kWaitForKey;
      }

      return screen_cmd::Stay{};
    }

    case Phase::kWaitForKey: {
      if (input.confirm_pressed || input.any_key_pressed) {
        ctx_.audio.Synthesizer().StopMusic();
        if (level_number_ >= assets::kCampaignLevelCount) {
          return screen_cmd::EnterVictoryCredits{};
        }

        return screen_cmd::EnterOverworld{
          .animate_walk = true,
          .advance_level = true,
        };
      }

      return screen_cmd::Stay{};
    }
  }

  return screen_cmd::Stay{};
}

void BonusTallyScreen::Render(engine::Framebuffer& framebuffer) const {
  EnsureFramebufferSize(
    framebuffer,
    engine::kLogicalWidth,
    engine::kLogicalHeight
  );
  engine::Blitter blitter(framebuffer);
  DrawMenuBackdrop(blitter, ctx_.menu_assets, true);

  const auto char_idx = static_cast<std::size_t>(ctx_.run_state.character);
  const std::string score_text = std::format("{:6}", ctx_.run_state.score);
  const std::string extra_life_text = std::format(
    "{}{}",
    extra_lives_earned_,
    ctx_.strings.tally_extra_life_suffix
  );

  if (is_boss_) {
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kBossCongratsX,
      kBossCongratsY,
      ctx_.strings.congratulations
    );

    int boss_msg_x = kBossMsgCocoX;
    std::string_view boss_msg;
    switch (level_number_) {
      case kBoss1Level:
        boss_msg_x = kBossMsgCocoX;
        boss_msg = ctx_.strings.boss_freed_coco;
        break;
      case kBoss2Level:
        boss_msg_x = kBossMsgToucanX;
        boss_msg = ctx_.strings.boss_freed_toucan;
        break;
      case kBoss3Level:
        boss_msg_x = kBossMsgDragonX;
        boss_msg = ctx_.strings.boss_defeated_dragon;
        break;
      default:
        break;
    }

    if (!boss_msg.empty()) {
      presentation::DrawSmallText(
        blitter,
        ctx_.small_font,
        boss_msg_x,
        kBossMsgY,
        boss_msg
      );
    }

    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kBossScoreLabelX,
      kBossScoreY,
      ctx_.strings.score_label
    );
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kScoreValueX,
      kBossScoreY,
      score_text
    );
  } else {
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kScoreLabelX,
      kScoreLabelY,
      ctx_.strings.score_label
    );
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kScoreValueX,
      kScoreLabelY,
      score_text
    );

    const engine::SurfaceView item_icon =
      presentation::AsSurface(tally_assets_.item_icons[char_idx]);
    blitter.BlitOpaque(item_icon, kItemIconLeftX, kItemIconY);
    blitter.BlitOpaque(item_icon, kItemIconRightX, kItemIconY);

    const std::string flakes_header = std::format(
      "{}{:3}{}",
      ctx_.strings.tally_maximum_prefix,
      total_collectibles_,
      ctx_.strings.tally_collected_suffix
    );
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kFlakesLineX,
      kFlakesLineY,
      flakes_header
    );

    const std::string counted_text = std::format("{:3}", counted_flakes_);
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kFlakesCountX,
      kFlakesLineY,
      counted_text
    );

    const std::string vitamins_header =
      std::format("{}{}", ctx_.strings.tally_vitamins_prefix, total_vitamins_);
    presentation::DrawSmallText(
      blitter,
      ctx_.small_font,
      kVitaminsHeaderX,
      kVitaminsHeaderY,
      vitamins_header
    );

    for (std::size_t v = 0; v < assets::kVitaminCount; ++v) {
      const auto bit = static_cast<std::uint8_t>(1U << v);
      if ((revealed_vitamins_mask_ & bit) == 0U) {
        continue;
      }

      const int vx = kVitaminBaseX + static_cast<int>(v + 1U) * kVitaminStrideX;
      blitter.BlitOpaque(
        presentation::AsSurface(tally_assets_.vitamins[v]),
        vx,
        kVitaminIconY
      );
    }
  }

  presentation::DrawSmallText(
    blitter,
    ctx_.small_font,
    kExtraLifeX,
    kExtraLifeY,
    extra_life_text
  );
  blitter.BlitOpaque(
    presentation::AsSurface(tally_assets_.face_icons[char_idx]),
    kFaceIconX,
    kFaceIconY
  );
}

}  // namespace kellogg::game
