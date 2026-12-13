#include "world/bosses/boss_schlange.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/ico.h"
#include "assets/level.h"
#include "world/combat.h"
#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/tile_collision.h"
#include "world/world_step_context.h"

namespace kellogg::world::bosses {
namespace {

constexpr int kHeadSpawnX = 911;  // 912 - 1 so frame 1 hits tile alignment
constexpr int kHeadSpawnY = 496;
constexpr int kTailSpawnX = 912;
constexpr int kTailSpawnY = 704;
constexpr int kTileAlignMask = assets::kTilePx - 1;

constexpr std::uint8_t kDirRight = 0;
constexpr std::uint8_t kDirLeft = 1;
constexpr std::uint8_t kDirUp = 2;
constexpr std::uint8_t kDirDown = 3;

constexpr std::uint16_t kTailBaseSprite = 0x0384U;

constexpr std::uint16_t kPathMarkerMinTile = 0x01E0U;
constexpr std::uint16_t kMarkerToBodyDelta = 0x0014U;
constexpr std::uint16_t kBodyHorizontalTile = 0x01CCU;
constexpr std::uint16_t kBodyCornerUpRightTile = 0x01CDU;
constexpr std::uint16_t kBodyVerticalTile = 0x01CEU;
constexpr std::uint16_t kBodyCornerUpLeftTile = 0x01CFU;
constexpr std::uint16_t kBodyCornerDownLeftTile = 0x01D3U;
constexpr std::uint16_t kBodyCornerDownRightTile = 0x01D5U;

constexpr std::uint16_t kMarkerHorizontal = 0x01E0U;
constexpr std::uint16_t kMarkerCorner1 = 0x01E1U;
constexpr std::uint16_t kMarkerVertical = 0x01E2U;
constexpr std::uint16_t kMarkerCorner2 = 0x01E3U;
constexpr std::uint16_t kMarkerCorner3 = 0x01E7U;
constexpr std::uint16_t kMarkerCorner4 = 0x01E9U;

constexpr int kHitInvulnFrames = 140;
constexpr int kDeathFlashFrames = 500;
constexpr int kDeathCountdownTicks = 399;  // 0xFE70 incremented to 0xFFFF
constexpr std::uint32_t kMouthAnimBit = 8U;
constexpr std::uint32_t kFlashAnimBit = 2U;

constexpr int kStompWidth = 32;
constexpr int kStompTopOffset = 8;
constexpr int kBodyHalfWidth = 5;
constexpr int kBodyDepth = 10;

constexpr int kTailSegmentSteps = 16;
constexpr int kTailPivotStep = 3;
constexpr int kTailEraseStep = 15;

struct DirSpec {
  int dx = 0;
  int dy = 0;
  std::uint16_t head_base_sprite = 0;
  std::uint16_t straight_body_tile = 0;
  int tail_sentinel_dx = 0;
  int tail_sentinel_dy = 0;
};

constexpr std::array<DirSpec, 4> kDirs = {{
  {1, 0, 0x0388U, kBodyHorizontalTile, -assets::kTilePx, 0},  // Right
  {-1, 0, 0x038AU, kBodyHorizontalTile, 0, 0},                // Left
  {0, -1, 0x038CU, kBodyVerticalTile, 0, 0},                  // Up
  {0, 1, 0x038EU, kBodyVerticalTile, 0, -assets::kTilePx},    // Down
}};

// Decoded from START.EXE Data6:0x65ae..0x68dd. Straight scripts have
// in_dir == out_dir; corners step 3 px in `in_dir`, pivot by `(pivot_dx,
// pivot_dy)` while flattening the corner tile, then step 12 px in `out_dir`.
struct TailSegmentSpec {
  std::uint8_t in_dir = 0;
  std::uint8_t out_dir = 0;
  int pivot_dx = 0;
  int pivot_dy = 0;
  std::uint16_t end_marker_tile = 0;
};

constexpr std::array<TailSegmentSpec, 12> kTailScripts = {{
  {kDirRight, kDirRight, 0, 0, kMarkerHorizontal},  // kRightToRight (0x65ae)
  {kDirRight, kDirUp, -3, 12, kMarkerCorner1},      // kRightToUp (0x65f2)
  {kDirUp, kDirUp, 0, 0, kMarkerVertical},          // kUpToUp (0x6636)
  {kDirUp, kDirRight, 4, -13, kMarkerCorner2},      // kUpToRight (0x667a)
  {kDirRight, kDirDown, -3, 4, kMarkerCorner4},     // kRightToDown (0x66be)
  {kDirDown, kDirDown, 0, 0, kMarkerVertical},      // kDownToDown (0x6702)
  {kDirDown, kDirRight, 4, -3, kMarkerCorner3},     // kDownToRight (0x6746)
  {kDirUp, kDirLeft, 12, -13, kMarkerCorner4},      // kUpToLeft (0x678a)
  {kDirLeft, kDirLeft, 0, 0, kMarkerHorizontal},    // kLeftToLeft (0x67ce)
  {kDirLeft, kDirDown, -13, 4, kMarkerCorner2},     // kLeftToDown (0x6812)
  {kDirDown, kDirLeft, 12, -3, kMarkerCorner1},     // kDownToLeft (0x6856)
  {kDirLeft, kDirUp, -13, 12, kMarkerCorner3},      // kLeftToUp (0x689a)
}};

void CarveHeadTile(
  SchlangeBoss& boss,
  assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  const int hx = boss.head_x;
  const int hy = boss.head_y;

  boss.head_dir = kDirDown;
  for (std::size_t d = 0; d < kDirs.size(); ++d) {
    const int nx = hx + (kDirs[d].dx * assets::kTilePx);
    const int ny = hy + (kDirs[d].dy * assets::kTilePx);
    if (collision.TileIndexAtPixel(map, nx, ny) >= kPathMarkerMinTile) {
      boss.head_dir = static_cast<int>(d);
      break;
    }
  }

  boss.head_base_sprite =
    kDirs[static_cast<std::size_t>(boss.head_dir)].head_base_sprite;

  const std::uint16_t current_tile = collision.TileIndexAtPixel(map, hx, hy);
  if (current_tile < kMarkerToBodyDelta) {
    return;
  }

  const auto body_tile =
    static_cast<std::uint16_t>(current_tile - kMarkerToBodyDelta);
  const int tx = hx / assets::kTilePx;
  const int ty = hy / assets::kTilePx;

  if (body_tile == kBodyHorizontalTile) {
    map.SetWord(
      tx,
      ty,
      static_cast<std::uint16_t>(assets::kTileClimbableBit | body_tile)
    );
  } else if (body_tile == kBodyVerticalTile) {
    map.SetWord(
      tx,
      ty,
      static_cast<std::uint16_t>(assets::kTileWallBit | body_tile)
    );
  } else {
    map.SetTileIndex(tx, ty, body_tile);
  }
}

[[nodiscard]] SnakeTailScript SelectNextTailScript(
  const assets::TileMap& map,
  const TileCollision& collision,
  int scan_x,
  int scan_y
) noexcept {
  switch (collision.TileIndexAtPixel(map, scan_x + assets::kTilePx, scan_y)) {
    case kBodyHorizontalTile:
      return SnakeTailScript::kRightToRight;
    case kBodyCornerDownRightTile:
      return SnakeTailScript::kRightToDown;
    case kBodyCornerUpRightTile:
      return SnakeTailScript::kRightToUp;
    default:
      break;
  }

  switch (collision.TileIndexAtPixel(map, scan_x - assets::kTilePx, scan_y)) {
    case kBodyHorizontalTile:
      return SnakeTailScript::kLeftToLeft;
    case kBodyCornerDownLeftTile:
      return SnakeTailScript::kLeftToUp;
    case kBodyCornerUpLeftTile:
      return SnakeTailScript::kLeftToDown;
    default:
      break;
  }

  switch (collision.TileIndexAtPixel(map, scan_x, scan_y - assets::kTilePx)) {
    case kBodyVerticalTile:
      return SnakeTailScript::kUpToUp;
    case kBodyCornerUpLeftTile:
      return SnakeTailScript::kUpToRight;
    case kBodyCornerDownRightTile:
      return SnakeTailScript::kUpToLeft;
    default:
      break;
  }

  switch (collision.TileIndexAtPixel(map, scan_x, scan_y + assets::kTilePx)) {
    case kBodyCornerDownLeftTile:
      return SnakeTailScript::kDownToRight;
    case kBodyVerticalTile:
      return SnakeTailScript::kDownToDown;
    default:
      return SnakeTailScript::kDownToLeft;
  }
}

void StepTailOnePx(
  SchlangeBoss& boss,
  assets::TileMap& map,
  const TileCollision& collision
) noexcept {
  if (boss.tail_step >= kTailSegmentSteps) {
    const TailSegmentSpec& finished =
      kTailScripts[static_cast<std::size_t>(boss.tail_script)];
    const DirSpec& out_dir = kDirs[finished.out_dir];
    boss.tail_script = SelectNextTailScript(
      map,
      collision,
      boss.tail_x + out_dir.tail_sentinel_dx,
      boss.tail_y + out_dir.tail_sentinel_dy
    );
    boss.tail_step = 0;
  }

  const TailSegmentSpec& spec =
    kTailScripts[static_cast<std::size_t>(boss.tail_script)];
  const bool is_corner = spec.in_dir != spec.out_dir;
  const DirSpec& in_dir = kDirs[spec.in_dir];
  const DirSpec& out_dir = kDirs[spec.out_dir];

  std::uint16_t write_tile = 0U;
  if (is_corner && boss.tail_step == kTailPivotStep) {
    write_tile = out_dir.straight_body_tile;
  } else if (boss.tail_step == kTailEraseStep) {
    write_tile = spec.end_marker_tile;
  }

  if (write_tile != 0U && boss.tail_x >= 0 && boss.tail_y >= 0) {
    map.SetWord(
      boss.tail_x / assets::kTilePx,
      boss.tail_y / assets::kTilePx,
      write_tile
    );
  }

  int dx = out_dir.dx;
  int dy = out_dir.dy;
  std::uint8_t spr = spec.out_dir;
  if (is_corner && boss.tail_step < kTailPivotStep) {
    dx = in_dir.dx;
    dy = in_dir.dy;
    spr = spec.in_dir;
  } else if (is_corner && boss.tail_step == kTailPivotStep) {
    dx = spec.pivot_dx;
    dy = spec.pivot_dy;
  }

  boss.tail_x += dx;
  boss.tail_y += dy;
  boss.tail_sprite_id = static_cast<std::uint16_t>(kTailBaseSprite + spr);
  ++boss.tail_step;
}

}  // namespace

void ResetSchlange(SchlangeBoss& boss) noexcept {
  boss = {};
  boss.head_x = kHeadSpawnX;
  boss.head_y = kHeadSpawnY;
  boss.head_dir = kDirRight;
  boss.head_base_sprite = kDirs[kDirRight].head_base_sprite;
  boss.head_sprite_id = boss.head_base_sprite;
  boss.tail_x = kTailSpawnX;
  boss.tail_y = kTailSpawnY;
  boss.tail_sprite_id = kTailBaseSprite;
  boss.tail_script = SnakeTailScript::kRightToRight;
  boss.hp = SchlangeBoss::kInitialHp;
}

bool StepSchlange(
  SchlangeBoss& boss,
  WorldStepContext& ctx,
  assets::TileMap& map
) noexcept {
  if (boss.defeated_finished) {
    return true;
  }

  if (boss.death_ticks_remaining > 0) {
    --boss.death_ticks_remaining;
    if (boss.death_ticks_remaining == 0) {
      boss.defeated_finished = true;
    }
  }

  if (boss.invuln_timer == 0 && boss.hp > 0) {
    const Box stomp_box{
      .left = boss.head_x,
      .top = boss.head_y - kStompTopOffset,
      .right = boss.head_x + kStompWidth,
      .bottom = boss.head_y,
    };
    if (
      TryResolveBossStomp(
        ctx.player,
        stomp_box,
        /*inclusive_bounds=*/true,
        ctx.feedback
      )
    ) {
      boss.invuln_timer = kHitInvulnFrames;
    } else {
      const Box body_box{
        .left = boss.head_x - kBodyHalfWidth,
        .top = boss.head_y,
        .right = boss.head_x + kBodyHalfWidth,
        .bottom = boss.head_y + kBodyDepth,
      };
      TryApplyBossContactDamage(
        ctx.player,
        body_box,
        boss.head_x,
        ctx.feedback
      );
    }
  }

  if (boss.invuln_timer > 0) {
    --boss.invuln_timer;
    if (boss.invuln_timer == 0 && boss.hp > 0) {
      --boss.hp;
      if (boss.hp == 0) {
        boss.death_ticks_remaining = kDeathCountdownTicks;
        boss.invuln_timer = kDeathFlashFrames;
      }
    }
  }

  ++boss.anim_tick;

  if (boss.hp > 0) {
    const DirSpec& dir = kDirs[static_cast<std::size_t>(boss.head_dir)];
    boss.head_x += dir.dx;
    boss.head_y += dir.dy;
    if (((boss.head_x | boss.head_y) & kTileAlignMask) == 0) {
      CarveHeadTile(boss, map, ctx.env.collision);
    }

    StepTailOnePx(boss, map, ctx.env.collision);
  }

  const std::uint16_t mouth_offset =
    (boss.anim_tick & kMouthAnimBit) != 0U ? 1U : 0U;
  boss.head_sprite_id =
    static_cast<std::uint16_t>(boss.head_base_sprite + mouth_offset);
  boss.head_white_flash =
    boss.invuln_timer > 0 && (boss.anim_tick & kFlashAnimBit) != 0U;

  return boss.defeated_finished;
}

void EmitSchlangeSprites(
  const SchlangeBoss& boss,
  std::vector<SpriteDrawCmd>& queue
) {
  queue.push_back(
    {
      .layer = RenderLayer::kActors,
      .bank = SpriteBankId::kBoss,
      .sprite_id = boss.head_sprite_id,
      .world_x = boss.head_x,
      .world_y = boss.head_y,
      .white_flash = boss.head_white_flash,
    }
  );
  queue.push_back(
    {
      .layer = RenderLayer::kActors,
      .bank = SpriteBankId::kBoss,
      .sprite_id = boss.tail_sprite_id,
      .world_x = boss.tail_x,
      .world_y = boss.tail_y,
      .white_flash = false,
    }
  );
}

}  // namespace kellogg::world::bosses
