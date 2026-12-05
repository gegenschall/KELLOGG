#include "assets/level.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::string_view kMapMagic = "TLE1";
constexpr std::uint16_t kExpectedMapVersion = 9;
constexpr std::size_t kMapHeaderSize = 10;

constexpr std::uint16_t kRawCollectibleTile0 = 2;
constexpr std::uint16_t kRawCollectibleTile1 = 3;
constexpr std::uint16_t kRawCollectibleTile2 = 4;
constexpr std::uint16_t kRemappedCollectibleTile0 = 0x0190U;
constexpr std::uint16_t kRemappedCollectibleTile1 = 0x0198U;
constexpr std::uint16_t kRemappedCollectibleTile2 = 0x01A0U;

constexpr std::size_t kAreaReservedWords = 4;
constexpr std::size_t kAreaZeroPadBytes = 196;
constexpr std::size_t kAreaGridOffset = 0x160;
constexpr std::size_t kAreaGridSlots = 2500;
constexpr std::size_t kAreaGridBytes = kAreaGridSlots * 2U;
constexpr std::uint16_t kAreaEmptyCell = 0xFFFFU;
constexpr std::uint16_t kAreaListEnd = 0xFFFFU;
constexpr std::size_t kAreaEntityRecordBytes = 6;
constexpr std::uint16_t kAreaEntityTypeMask = 0x00FFU;
constexpr std::uint16_t kAreaCellPixels = 64;
constexpr std::uint16_t kTilesPerAreaCell = 4;
constexpr std::uint16_t kTilePixels = 16;
constexpr std::uint16_t kAmigaScrollMarginX = 336;
constexpr std::uint16_t kAmigaScrollMarginY = 208;

constexpr std::uint8_t kTypeFlake0 = 151;
constexpr std::uint8_t kTypeFlake1 = 153;
constexpr std::uint8_t kTypeFlake2 = 154;
constexpr std::uint8_t kTypeCerealBox = 102;
constexpr std::uint16_t kFlakesPerBox = 5;
constexpr std::uint8_t kTypeVitaminFirst = 157;
constexpr std::uint8_t kTypeVitaminLast = 162;

}  // namespace

TileMap DecodeMap(std::span<const std::uint8_t> data) {
  BinaryReader reader(data);
  if (reader.ReadAscii(kMapMagic.size()) != kMapMagic) {
    throw std::runtime_error("Invalid MAP magic (expected TLE1)");
  }

  const std::uint16_t width = reader.ReadU16Be();
  const std::uint16_t height = reader.ReadU16Be();
  const std::uint16_t version = reader.ReadU16Be();
  if (version != kExpectedMapVersion || width == 0 || height == 0) {
    throw std::runtime_error("Invalid MAP header");
  }

  const std::size_t tile_count =
    static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  if (data.size() != kMapHeaderSize + tile_count * 2U) {
    throw std::runtime_error("MAP size does not match width * height");
  }

  TileMap map;
  map.width = width;
  map.height = height;
  map.tiles.resize(tile_count);

  for (std::size_t i = 0; i < tile_count; ++i) {
    std::uint16_t word = reader.ReadU16Be();
    const std::uint16_t tile_idx = word & kTileIndexMask;
    const std::uint16_t flags = word & kTileFlagMask;
    if (tile_idx == kRawCollectibleTile0) {
      word = static_cast<std::uint16_t>(flags | kRemappedCollectibleTile0);
    } else if (tile_idx == kRawCollectibleTile1) {
      word = static_cast<std::uint16_t>(flags | kRemappedCollectibleTile1);
    } else if (tile_idx == kRawCollectibleTile2) {
      word = static_cast<std::uint16_t>(flags | kRemappedCollectibleTile2);
    }

    map.tiles[i] = word;
  }

  // Match FUN_1010_15df post-load fixup: enforce ceiling flag on row y = 0.
  for (std::uint16_t x = 0; x < width; ++x) {
    map.tiles[x] = static_cast<std::uint16_t>(map.tiles[x] | kTileCeilingBit);
  }

  return map;
}

AreaData DecodeArea(
  std::span<const std::uint8_t> data,
  std::uint16_t map_width,
  std::uint16_t map_height
) {
  BinaryReader reader(data);

  for (std::size_t i = 0; i < kAreaReservedWords; ++i) {
    if (reader.ReadU16Be() != 0U) {
      throw std::runtime_error("Unexpected non-zero reserved word in ARE");
    }
  }

  const std::uint16_t map_row_bytes = reader.ReadU16Be();
  const std::uint16_t max_scroll_x = reader.ReadU16Be();
  const std::uint16_t max_scroll_y = reader.ReadU16Be();
  const std::uint16_t grid_w = reader.ReadU16Be();
  const std::uint16_t grid_h = reader.ReadU16Be();
  (void)reader.ReadU16Be();  // init_cam_x
  (void)reader.ReadU16Be();  // init_cam_y
  const std::uint16_t water_y = reader.ReadU16Be();
  const std::uint16_t vitamin_count = reader.ReadU16Be();
  const std::uint16_t collectible_count = reader.ReadU16Be();

  const auto expected_grid_w =
    static_cast<std::uint16_t>((map_width / kTilesPerAreaCell) + 1U);
  const auto expected_grid_h =
    static_cast<std::uint16_t>((map_height / kTilesPerAreaCell) + 1U);

  if (
    map_row_bytes != static_cast<std::uint16_t>(map_width * 2U) ||
    max_scroll_x != static_cast<std::uint16_t>(
                      map_width * kTilePixels - kAmigaScrollMarginX
                    ) ||
    max_scroll_y != static_cast<std::uint16_t>(
                      map_height * kTilePixels - kAmigaScrollMarginY
                    ) ||
    grid_w != expected_grid_w || grid_h != expected_grid_h
  ) {
    throw std::runtime_error("ARE header does not match MAP dimensions");
  }

  const std::size_t active_cells =
    static_cast<std::size_t>(grid_w) * static_cast<std::size_t>(grid_h);
  if (active_cells > kAreaGridSlots) {
    throw std::runtime_error("ARE spatial grid exceeds 2500-cell limit");
  }

  AreaData area;
  area.grid_width = grid_w;
  area.grid_height = grid_h;
  area.water_y = water_y;
  area.vitamin_count = vitamin_count;
  area.collectible_count = collectible_count;

  for (std::size_t i = 0; i < kAreaSpawnCount; ++i) {
    const std::uint16_t sx = reader.ReadU16Be();
    const std::uint16_t sy = reader.ReadU16Be();
    area.spawns[i] = {sx, sy};
  }

  for (std::size_t i = 0; i < kAreaZeroPadBytes; ++i) {
    if (reader.ReadU8() != 0U) {
      throw std::runtime_error("Non-zero padding byte in ARE header");
    }
  }

  if (reader.Position() != kAreaGridOffset) {
    throw std::runtime_error("ARE grid table offset mismatch");
  }

  std::vector<std::uint16_t> cell_ptrs(kAreaGridSlots);
  for (std::size_t i = 0; i < kAreaGridSlots; ++i) {
    cell_ptrs[i] = reader.ReadU16Be();
  }

  std::size_t max_end = kAreaGridBytes;
  const std::size_t entity_pool_bytes =
    data.size() > (kAreaGridOffset + kAreaGridBytes)
      ? (data.size() - kAreaGridOffset - kAreaGridBytes)
      : 0U;
  const std::size_t max_entities = entity_pool_bytes / kAreaEntityRecordBytes;
  std::uint16_t counted_vitamins = 0;
  std::uint16_t counted_collectibles = 0;

  for (std::uint16_t cy = 0; cy < grid_h; ++cy) {
    for (std::uint16_t cx = 0; cx < grid_w; ++cx) {
      const std::uint16_t rel_offset =
        cell_ptrs[static_cast<std::size_t>(cy) * grid_w + cx];
      if (rel_offset == kAreaEmptyCell) {
        continue;
      }

      if (rel_offset < kAreaGridBytes) {
        throw std::runtime_error("ARE cell pointer overlaps grid table");
      }

      reader.Seek(kAreaGridOffset + rel_offset);
      while (true) {
        const std::uint16_t word0 = reader.ReadU16Be();
        if (word0 == kAreaListEnd) {
          break;
        }

        if (area.entities.size() >= max_entities) {
          throw std::runtime_error("ARE entity lists overlap or exceed file");
        }

        const std::uint16_t off_x = reader.ReadU16Be();
        const std::uint16_t off_y = reader.ReadU16Be();
        const auto type_id =
          static_cast<std::uint8_t>(word0 & kAreaEntityTypeMask);
        area.entities.push_back(
          {
            type_id,
            static_cast<std::uint16_t>(cx * kAreaCellPixels + off_x),
            static_cast<std::uint16_t>(cy * kAreaCellPixels + off_y),
          }
        );

        if (
          type_id == kTypeFlake0 || type_id == kTypeFlake1 ||
          type_id == kTypeFlake2
        ) {
          ++counted_collectibles;
        } else if (type_id == kTypeCerealBox) {
          counted_collectibles =
            static_cast<std::uint16_t>(counted_collectibles + kFlakesPerBox);
        } else if (
          type_id >= kTypeVitaminFirst && type_id <= kTypeVitaminLast
        ) {
          ++counted_vitamins;
        }
      }

      const std::size_t rel_end = reader.Position() - kAreaGridOffset;
      if (rel_end > max_end) {
        max_end = rel_end;
      }
    }
  }

  if (kAreaGridOffset + max_end != data.size()) {
    throw std::runtime_error("ARE contains trailing unparsed bytes");
  }

  if (
    counted_vitamins != vitamin_count ||
    counted_collectibles != collectible_count
  ) {
    throw std::runtime_error("ARE header counts disagree with entity pool");
  }

  return area;
}

}  // namespace kellogg::assets
