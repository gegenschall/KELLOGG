#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "assets/asset_loaders.h"
#include "assets/asset_types.h"
#include "assets/binary_reader.h"
#include "assets/chocos_dialogs.h"
#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/level_loader.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/text_encoding.h"
#include "assets/tfmx.h"
#include "assets/tile_bank.h"
#include "assets/zip_implode.h"
#include "support/original_data.h"

namespace kellogg::assets {
namespace {

void PushU16Le(std::vector<std::uint8_t>& out, std::uint16_t v) {
  out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
  out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void PushU32Le(std::vector<std::uint8_t>& out, std::uint32_t v) {
  out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
  out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
  out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
  out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void PushU16Be(std::vector<std::uint8_t>& out, std::uint16_t v) {
  out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
  out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

std::vector<std::uint8_t> BuildSingleMemberZip(
  std::string_view name,
  std::span<const std::uint8_t> payload,
  std::uint16_t method,
  std::uint16_t flags,
  std::uint32_t uncompressed_size,
  std::uint32_t crc
) {
  std::vector<std::uint8_t> zip;
  const auto local_offset = static_cast<std::uint32_t>(zip.size());
  PushU32Le(zip, 0x04034B50U);
  PushU16Le(zip, 10U);
  PushU16Le(zip, flags);
  PushU16Le(zip, method);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU32Le(zip, crc);
  PushU32Le(zip, static_cast<std::uint32_t>(payload.size()));
  PushU32Le(zip, uncompressed_size);
  PushU16Le(zip, static_cast<std::uint16_t>(name.size()));
  PushU16Le(zip, 0U);
  zip.insert(zip.end(), name.begin(), name.end());
  zip.insert(zip.end(), payload.begin(), payload.end());

  const auto cd_offset = static_cast<std::uint32_t>(zip.size());
  PushU32Le(zip, 0x02014B50U);
  PushU16Le(zip, 10U);
  PushU16Le(zip, 10U);
  PushU16Le(zip, flags);
  PushU16Le(zip, method);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU32Le(zip, crc);
  PushU32Le(zip, static_cast<std::uint32_t>(payload.size()));
  PushU32Le(zip, uncompressed_size);
  PushU16Le(zip, static_cast<std::uint16_t>(name.size()));
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU32Le(zip, 0U);
  PushU32Le(zip, local_offset);
  zip.insert(zip.end(), name.begin(), name.end());
  const auto cd_size = static_cast<std::uint32_t>(zip.size() - cd_offset);

  PushU32Le(zip, 0x06054B50U);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 0U);
  PushU16Le(zip, 1U);
  PushU16Le(zip, 1U);
  PushU32Le(zip, cd_size);
  PushU32Le(zip, cd_offset);
  PushU16Le(zip, 0U);
  return zip;
}

std::vector<std::uint8_t> BuildPreMember(
  const std::vector<std::pair<std::string, std::vector<std::uint8_t>>>& entries
) {
  std::vector<std::uint8_t> pre;
  for (const auto& [name, data] : entries) {
    pre.push_back(static_cast<std::uint8_t>(name.size()));
    std::array<std::uint8_t, 255> field{};
    for (std::size_t i = 0; i < name.size() && i < field.size(); ++i) {
      field[i] = static_cast<std::uint8_t>(name[i]);
    }

    pre.insert(pre.end(), field.begin(), field.end());
    PushU32Le(pre, static_cast<std::uint32_t>(data.size()));
    pre.insert(pre.end(), data.begin(), data.end());
  }

  return pre;
}

std::vector<std::uint8_t> BuildValidSyntheticPcc() {
  std::vector<std::uint8_t> pcc(128, 0);
  pcc[0] = 0x0AU;  // manufacturer
  pcc[1] = 5U;     // version
  pcc[2] = 1U;     // RLE
  pcc[3] = 8U;     // bpp
  pcc[8] = 3U;     // xmax = 3 -> width = 4
  pcc[10] = 1U;    // ymax = 1 -> height = 2
  pcc[65] = 1U;    // planes
  pcc[66] = 4U;    // bytes_per_line
  // Row 0: RLE run of 4x pixel 7. Row 1: 4 literal pixels 1, 2, 3, 4.
  pcc.push_back(0xC4U);
  pcc.push_back(7U);
  pcc.push_back(1U);
  pcc.push_back(2U);
  pcc.push_back(3U);
  pcc.push_back(4U);
  pcc.push_back(0x0CU);
  for (std::size_t i = 0; i < 256U * 3U; ++i) {
    pcc.push_back(static_cast<std::uint8_t>(i & 0xFCU));
  }

  return pcc;
}

std::vector<std::uint8_t> BuildValidSyntheticMap(
  std::uint16_t width,
  std::uint16_t height
) {
  std::vector<std::uint8_t> map = {'T', 'L', 'E', '1'};
  PushU16Be(map, width);
  PushU16Be(map, height);
  PushU16Be(map, 9U);
  for (std::size_t i = 0; i < static_cast<std::size_t>(width) * height; ++i) {
    PushU16Be(map, static_cast<std::uint16_t>(i % 5U));
  }

  return map;
}

std::vector<std::uint8_t> BuildValidSyntheticArea(
  std::uint16_t map_width,
  std::uint16_t map_height,
  std::uint16_t water_y
) {
  std::vector<std::uint8_t> are;
  for (int i = 0; i < 4; ++i) {
    PushU16Be(are, 0U);
  }

  PushU16Be(are, static_cast<std::uint16_t>(map_width * 2U));
  PushU16Be(are, static_cast<std::uint16_t>(map_width * 16U - 336U));
  PushU16Be(are, static_cast<std::uint16_t>(map_height * 16U - 208U));
  PushU16Be(are, static_cast<std::uint16_t>((map_width / 4U) + 1U));
  PushU16Be(are, static_cast<std::uint16_t>((map_height / 4U) + 1U));
  PushU16Be(are, 0U);
  PushU16Be(are, 0U);
  PushU16Be(are, water_y);
  PushU16Be(are, 0U);  // vitamins
  PushU16Be(are, 1U);  // collectibles (1 flake)

  for (int i = 0; i < 32; ++i) {
    PushU16Be(are, 0U);
    PushU16Be(are, 0U);
  }

  are.insert(are.end(), 196U, 0U);
  // Grid table (2500 cells): cell 0 points to offset 5000 (right after grid).
  PushU16Be(are, 5000U);
  for (int i = 1; i < 2500; ++i) {
    PushU16Be(are, 0xFFFFU);
  }

  // One flake entity (type 151) + 0xFFFF list terminator.
  PushU16Be(are, 151U);
  PushU16Be(are, 16U);
  PushU16Be(are, 24U);
  PushU16Be(are, 0xFFFFU);
  return are;
}

std::vector<std::uint8_t> BuildValidSyntheticTfmx() {
  std::vector<std::uint8_t> tfx(0x230, 0);
  const std::string_view magic = "TFMX-SONG ";
  for (std::size_t i = 0; i < magic.size(); ++i) {
    tfx[i] = static_cast<std::uint8_t>(magic[i]);
  }

  // Trackstep at 0x208 (1 SFX entry at 0x200), pattern table at 0x218,
  // macro table at 0x220.
  const auto put_le32 = [&](std::size_t off, std::uint32_t v) {
    tfx[off] = static_cast<std::uint8_t>(v & 0xFFU);
    tfx[off + 1U] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    tfx[off + 2U] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    tfx[off + 3U] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
  };
  put_le32(0x1D0, 0x208U);
  put_le32(0x1D4, 0x218U);
  put_le32(0x1D8, 0x220U);
  return tfx;
}

TEST_CASE("ComputeCrc32 matches standard IEEE 802.3 test vector") {
  const std::array<std::uint8_t, 9> input = {
    '1',
    '2',
    '3',
    '4',
    '5',
    '6',
    '7',
    '8',
    '9',
  };
  REQUIRE(ComputeCrc32(input) == 0xCBF43926U);
}

TEST_CASE("BinaryReader enforces bounds and reads little/big-endian values") {
  const std::array<std::uint8_t, 6> bytes = {
    0x12U,
    0x34U,
    0x56U,
    0x78U,
    'O',
    'K',
  };
  BinaryReader reader(bytes);
  REQUIRE(reader.Remaining() == 6U);
  REQUIRE(reader.ReadU16Le() == 0x3412U);
  REQUIRE(reader.ReadU16Be() == 0x5678U);
  REQUIRE(reader.ReadAscii(2U) == "OK");
  REQUIRE(reader.Remaining() == 0U);
  REQUIRE_THROWS_AS(reader.ReadU8(), std::runtime_error);
  REQUIRE_THROWS_AS(reader.Seek(7U), std::runtime_error);
}

TEST_CASE("DecodeIco de-interleaves row-planar 16x16 tiles") {
  std::vector<std::uint8_t> raw(256, 0);
  // Row 0: plane 0 (x=0,4,8,12) = 10..13, plane 1 (x=1,5,9,13) = 20..23
  raw[0] = 10;
  raw[1] = 11;
  raw[2] = 12;
  raw[3] = 13;
  raw[4] = 20;
  raw[5] = 21;
  raw[6] = 22;
  raw[7] = 23;

  const std::vector<Tile> tiles = DecodeIco(raw);
  REQUIRE(tiles.size() == 1);
  REQUIRE(tiles[0].pixels[0] == 10);
  REQUIRE(tiles[0].pixels[1] == 20);
  REQUIRE(tiles[0].pixels[4] == 11);
  REQUIRE(tiles[0].pixels[5] == 21);

  std::vector<std::uint8_t> bad(100, 0);
  REQUIRE_THROWS_AS(DecodeIco(bad), std::runtime_error);
}

TEST_CASE("DecodeSrb handles transparency and +50 horizontal mirroring") {
  std::vector<std::uint8_t> raw(256, 0);
  // expected total frames = 2 (1 source + 1 mirror)
  raw.push_back(2);
  raw.push_back(0);
  // id=10, ox=1, oy=2, w=3, h=1, mirror=1, transp=99, reserved=0
  const std::array<std::uint8_t, 13> header = {
    10,
    0,
    1,
    0,
    2,
    0,
    3,
    0,
    1,
    0,
    1,
    99,
    0,
  };
  raw.insert(raw.end(), header.begin(), header.end());
  raw.push_back(5);
  raw.push_back(99);
  raw.push_back(7);

  const SpriteSheet sheet = DecodeSrb(raw);
  REQUIRE(sheet.Frames().size() == 2);

  REQUIRE(sheet.Frames()[0].id == 10);
  REQUIRE(sheet.Frames()[0].pixels == std::vector<std::uint8_t>{5, 0xFFU, 7});

  REQUIRE(sheet.Frames()[1].id == 60);
  REQUIRE(sheet.Frames()[1].origin_x == 1);
  REQUIRE(sheet.Frames()[1].origin_y == 2);
  REQUIRE(sheet.Frames()[1].pixels == std::vector<std::uint8_t>{7, 0xFFU, 5});

  REQUIRE(sheet.Find(10) == &sheet.Frames()[0]);
  REQUIRE(sheet.Find(60) == &sheet.Frames()[1]);
  REQUIRE(sheet.Find(11) == nullptr);
}

TEST_CASE("SpriteSheet Find is safe when default-constructed or moved-from") {
  const SpriteSheet empty;
  REQUIRE(empty.Frames().empty());
  REQUIRE(empty.Find(0) == nullptr);
  REQUIRE(empty.Find(1023) == nullptr);
  REQUIRE(empty.Find(2000) == nullptr);

  SpriteFrame frame;
  frame.id = 4;
  frame.width = 1;
  frame.height = 1;
  frame.pixels = {1U};
  SpriteSheet source({frame});
  REQUIRE(source.Find(4) != nullptr);

  const SpriteSheet moved_into(std::move(source));
  REQUIRE(moved_into.Find(4) != nullptr);
  // NOLINTNEXTLINE(bugprone-use-after-move)
  REQUIRE(source.Find(4) == nullptr);
}

TEST_CASE("MergeSpriteSheets merges disjoint IDs and rejects duplicate IDs") {
  const auto make_frame = [](std::uint16_t id, std::uint8_t pixel) {
    SpriteFrame frame;
    frame.id = id;
    frame.width = 1;
    frame.height = 1;
    frame.pixels = {pixel};
    return frame;
  };

  const SpriteSheet empty_merged = MergeSpriteSheets({});
  REQUIRE(empty_merged.Frames().empty());

  const std::array<SpriteSheet, 2> disjoint = {
    SpriteSheet({make_frame(0x06CU, 1U), make_frame(0x06EU, 2U)}),
    SpriteSheet({make_frame(0x06DU, 3U), make_frame(0x0C9U, 4U)}),
  };
  const SpriteSheet merged = MergeSpriteSheets(disjoint);
  REQUIRE(merged.Frames().size() == 4U);
  REQUIRE(merged.Find(0x06CU) != nullptr);
  REQUIRE(merged.Find(0x06CU)->pixels == std::vector<std::uint8_t>{1U});
  REQUIRE(merged.Find(0x06DU) != nullptr);
  REQUIRE(merged.Find(0x06DU)->pixels == std::vector<std::uint8_t>{3U});
  REQUIRE(merged.Find(0x06EU) != nullptr);
  REQUIRE(merged.Find(0x06EU)->pixels == std::vector<std::uint8_t>{2U});
  REQUIRE(merged.Find(0x0C9U) != nullptr);
  REQUIRE(merged.Find(0x0C9U)->pixels == std::vector<std::uint8_t>{4U});
  REQUIRE(merged.Find(0x06FU) == nullptr);

  const std::array<SpriteSheet, 2> colliding = {
    SpriteSheet({make_frame(0x06CU, 1U), make_frame(0x06DU, 2U)}),
    SpriteSheet({make_frame(0x06DU, 3U)}),
  };
  REQUIRE_THROWS_AS(MergeSpriteSheets(colliding), std::runtime_error);

  const std::array<SpriteSheet, 1> internal_dup = {
    SpriteSheet({make_frame(0x08CU, 1U), make_frame(0x08CU, 2U)}),
  };
  REQUIRE_THROWS_AS(MergeSpriteSheets(internal_dup), std::runtime_error);
}

TEST_CASE("BuildGameplayPalette6 applies exact underwater blue tint formula") {
  VgaPalette6 pal{};
  pal[0] = {63, 50, 10};
  pal[96] = {40, 40, 40};

  const VgaPalette6 composite = BuildGameplayPalette6(
    {
      .character = pal,
      .ants = pal,
      .world = pal,
      .chocos = pal,
      .gamebar = pal,
    }
  );

  // Normal band 0 copied verbatim
  REQUIRE(composite[0] == VgaColor6{63, 50, 10});
  // White flash index
  REQUIRE(composite[127] == VgaColor6{63, 63, 63});
  REQUIRE(composite[255] == VgaColor6{63, 63, 63});
  // Underwater tint on 128..191: R=(63*2)/7=18, G=(50*2)/5=20,
  // B=((10-40)*2)/3+40=20
  REQUIRE(composite[128] == VgaColor6{18, 20, 20});
  // Gamebar band (96..111 -> 224..239) stays untinted
  REQUIRE(composite[224] == VgaColor6{40, 40, 40});
}

TEST_CASE(
  "Synthetic ZIP stored and Implode extraction and FloppyArchive checks"
) {
  const std::vector<std::uint8_t> pre = BuildPreMember(
    {
      {"GAMEDATA\\TONY.BOB", {1U, 2U, 3U}},
      {"w1l1.map", {4U, 5U}},
    }
  );
  const auto stored_zip = BuildSingleMemberZip(
    "PCKELL.PRE",
    pre,
    0U,
    0U,
    static_cast<std::uint32_t>(pre.size()),
    ComputeCrc32(pre)
  );
  const FloppyArchive archive = FloppyArchive::LoadFromMemory(stored_zip);
  REQUIRE(archive.FileCount() == 2U);
  REQUIRE(archive.Contains("TONY.SRB"));
  REQUIRE(archive.Contains("W1L1.MAP"));
  REQUIRE(archive.Require("tony.bob").size() == 3U);

  // Bad CRC must be rejected.
  const auto bad_crc_zip = BuildSingleMemberZip(
    "PCKELL.PRE",
    pre,
    0U,
    0U,
    static_cast<std::uint32_t>(pre.size()),
    ComputeCrc32(pre) ^ 1U
  );
  REQUIRE_THROWS_AS(
    FloppyArchive::LoadFromMemory(bad_crc_zip),
    std::runtime_error
  );

  // Duplicate normalized names in PCKELL.PRE must be rejected.
  const std::vector<std::uint8_t> dup_pre = BuildPreMember(
    {
      {"GAMEDATA\\TONY.BOB", {1U}},
      {"tony.srb", {2U}},
    }
  );
  const auto dup_zip = BuildSingleMemberZip(
    "PCKELL.PRE",
    dup_pre,
    0U,
    0U,
    static_cast<std::uint32_t>(dup_pre.size()),
    ComputeCrc32(dup_pre)
  );
  REQUIRE_THROWS_AS(FloppyArchive::LoadFromMemory(dup_zip), std::runtime_error);

  // Hand-built 2-tree Implode stream decoding "ABCABC" via 3 literals + match.
  std::vector<std::uint8_t> imploded;
  // Length tree: 64 symbols, all bit length 6 (4 pairs of count=16, len=6).
  imploded.push_back(3U);
  imploded.insert(imploded.end(), 4U, 0xF5U);
  // Distance tree: identical 64 symbols of length 6.
  imploded.push_back(3U);
  imploded.insert(imploded.end(), 4U, 0xF5U);

  std::uint64_t bits = 0;
  int bit_count = 0;
  const auto push_bits = [&](std::uint32_t value, int count) {
    bits |= static_cast<std::uint64_t>(value) << bit_count;
    bit_count += count;
    while (bit_count >= 8) {
      imploded.push_back(static_cast<std::uint8_t>(bits & 0xFFU));
      bits >>= 8U;
      bit_count -= 8;
    }
  };
  // Literals 'A', 'B', 'C'.
  push_bits(1U, 1);
  push_bits('A', 8);
  push_bits(1U, 1);
  push_bits('B', 8);
  push_bits(1U, 1);
  push_bits('C', 8);
  // Match: flag=0, low_dist=2 (distance=3), high_dist symbol 0 -> 111111,
  // length_code symbol 1 (length=1+2=3) -> 1,1,1,1,1,0 in stream order.
  push_bits(0U, 1);
  push_bits(2U, 6);
  push_bits(0x3FU, 6);
  push_bits(0x1FU, 6);
  if (bit_count > 0) {
    imploded.push_back(static_cast<std::uint8_t>(bits & 0xFFU));
  }

  const std::array<std::uint8_t, 6> expected = {'A', 'B', 'C', 'A', 'B', 'C'};
  const auto implode_zip = BuildSingleMemberZip(
    "TEST.BIN",
    imploded,
    6U,
    0U,
    static_cast<std::uint32_t>(expected.size()),
    ComputeCrc32(expected)
  );
  const auto extracted = ExtractZipMember(implode_zip, "TEST.BIN");
  REQUIRE(
    extracted == std::vector<std::uint8_t>(expected.begin(), expected.end())
  );
}

TEST_CASE(
  "Decoders reject hostile headers, overlapping ARE lists, and truncation"
) {
  // PCC: valid synthetic decode, then oversized dimensions with tiny RLE
  // stream.
  const auto valid_pcc = BuildValidSyntheticPcc();
  const PccImage img = DecodePcc(valid_pcc);
  REQUIRE(img.width == 4);
  REQUIRE(img.height == 2);
  REQUIRE(img.pixels == std::vector<std::uint8_t>{7, 7, 7, 7, 1, 2, 3, 4});

  auto huge_pcc = valid_pcc;
  huge_pcc[8] = 0xFFU;
  huge_pcc[9] = 0x03U;  // width = 1024
  huge_pcc[10] = 0xFFU;
  huge_pcc[11] = 0x03U;  // height = 1024
  huge_pcc[66] = 0x00U;
  huge_pcc[67] = 0x04U;  // bytes_per_line = 1024
  REQUIRE_THROWS_AS(DecodePcc(huge_pcc), std::runtime_error);

  // ARE: valid synthetic decode + WaterLine() + overlapping-cell rejection.
  const auto valid_map = BuildValidSyntheticMap(24, 16);
  const TileMap map = DecodeMap(valid_map);
  const auto dry_are = BuildValidSyntheticArea(map.width, map.height, 0U);
  const AreaData dry = DecodeArea(dry_are, map.width, map.height);
  REQUIRE(dry.WaterLine() == std::nullopt);

  const auto wet_are = BuildValidSyntheticArea(map.width, map.height, 120U);
  const AreaData wet = DecodeArea(wet_are, map.width, map.height);
  REQUIRE(wet.WaterLine() == std::optional<int>(120));

  // Point every grid cell at the same entity list -> must hit overlap cap.
  auto overlap_are = wet_are;
  for (std::size_t cell = 0; cell < 16U; ++cell) {
    const std::size_t off = 0x160U + cell * 2U;
    overlap_are[off] = static_cast<std::uint8_t>(5000U >> 8U);
    overlap_are[off + 1U] = static_cast<std::uint8_t>(5000U & 0xFFU);
  }
  REQUIRE_THROWS_AS(
    DecodeArea(overlap_are, map.width, map.height),
    std::runtime_error
  );

  // TFMX: valid synthetic decode + misordered/misaligned section offsets + bad
  // subsong range.
  const auto valid_tfx = BuildValidSyntheticTfmx();
  const std::array<std::uint8_t, 4> dummy_sam = {0, 1, 2, 3};
  const TfmxBank bank = DecodeTfmx(valid_tfx, dummy_sam);
  REQUIRE(bank.sfx_entries.size() == 1U);

  auto bad_align_tfx = valid_tfx;
  bad_align_tfx[0x1D4] = 0x19U;  // misaligned pattern_table_offset
  REQUIRE_THROWS_AS(DecodeTfmx(bad_align_tfx, dummy_sam), std::runtime_error);

  auto bad_subsong_tfx = valid_tfx;
  bad_subsong_tfx[0x101] = 5U;  // subsong_start[0] = 5 > subsong_end[0] = 0
  REQUIRE_THROWS_AS(DecodeTfmx(bad_subsong_tfx, dummy_sam), std::runtime_error);

  // TileBank is vector-backed (not a 128 KB inline stack array) and rejects
  // ICOs exceeding per-range capacity.
  STATIC_REQUIRE(sizeof(TileBank) < 1024U);

  std::vector<std::uint8_t> oversize_cereal_ico(28U * 256U, 0U);
  const auto bad_bank_pre = BuildPreMember(
    {
      {"FROS_W1.ICO", oversize_cereal_ico},
    }
  );
  const auto bad_bank_zip = BuildSingleMemberZip(
    "PCKELL.PRE",
    bad_bank_pre,
    0U,
    0U,
    static_cast<std::uint32_t>(bad_bank_pre.size()),
    ComputeCrc32(bad_bank_pre)
  );
  const FloppyArchive bad_bank_archive =
    FloppyArchive::LoadFromMemory(bad_bank_zip);
  TileBank tile_bank;
  REQUIRE_THROWS_AS(
    LoadTileBankCharacterCollectibles(
      tile_bank,
      bad_bank_archive,
      WorldId::kWorld1,
      CharacterId::kTony
    ),
    std::runtime_error
  );

  // DecodePccPalette6 matches DecodePcc().palette6 without full RLE decode.
  const PccImage decoded_pcc = DecodePcc(valid_pcc);
  const VgaPalette6 fast_pal = DecodePccPalette6(valid_pcc);
  REQUIRE(fast_pal == decoded_pcc.palette6);

  // DecodeAsset prefixes errors with the asset name; BinaryReader includes
  // offset.
  try {
    (void)DecodeAsset(bad_bank_archive, "FROS_W1.ICO", DecodePcc);
    FAIL("Expected DecodeAsset to throw");
  } catch (const std::runtime_error& err) {
    REQUIRE(
      std::string_view(err.what()).find("FROS_W1.ICO") != std::string_view::npos
    );
  }

  try {
    const std::array<std::uint8_t, 2> tiny = {1U, 2U};
    BinaryReader r(tiny);
    (void)r.ReadU32Le();
    FAIL("Expected BinaryReader::ReadU32Le to throw");
  } catch (const std::runtime_error& err) {
    REQUIRE(
      std::string_view(err.what()).find("offset 0") != std::string_view::npos
    );
  }

  // Stem helpers handle world derivation and boss snake detection consistently.
  REQUIRE(TryWorldFromStem("W1L0") == WorldId::kWorld1);
  REQUIRE(TryWorldFromStem("W2L7") == WorldId::kWorld2);
  REQUIRE(TryWorldFromStem("w3l5") == WorldId::kWorld3);
  REQUIRE(TryWorldFromStem("BAD") == std::nullopt);
  REQUIRE(LevelUsesBossSnake("W2L7"));
  REQUIRE(LevelUsesBossSnake("w2l7"));
  REQUIRE_FALSE(LevelUsesBossSnake("W2L6"));

  // Prefix truncation test across all decoders: every strict prefix must
  // either succeed cleanly or throw std::runtime_error without crashing/UB.
  const auto check_exact_truncation =
    [](const std::vector<std::uint8_t>& blob, auto decode_fn) {
      for (std::size_t len = 0; len < blob.size(); ++len) {
        REQUIRE_THROWS_AS(
          decode_fn(std::span<const std::uint8_t>(blob.data(), len)),
          std::runtime_error
        );
      }
    };
  check_exact_truncation(valid_pcc, DecodePcc);
  check_exact_truncation(valid_map, DecodeMap);
  for (std::size_t len = 0; len < valid_tfx.size(); ++len) {
    try {
      (void)DecodeTfmx(
        std::span<const std::uint8_t>(valid_tfx.data(), len),
        dummy_sam
      );
    } catch (const std::runtime_error&) {
      // Expected for truncated TFX headers/tables.
    }
  }
  // Sample ARE truncation around header, grid, and entity pool boundaries.
  for (
    const std::size_t len : std::array<std::size_t, 6>{0U,
      10U,
      0x15FU,
      0x160U,
      5350U,
      wet_are.size() - 1U}
  ) {
    REQUIRE_THROWS_AS(
      DecodeArea(
        std::span<const std::uint8_t>(wet_are.data(), len),
        map.width,
        map.height
      ),
      std::runtime_error
    );
  }
}

TEST_CASE(
  "FloppyArchive decodes all 181 files from original/PCKELL.SET",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  REQUIRE(archive.FileCount() == 181);
  REQUIRE(archive.Contains("GAMEDATA\\TONY.BOB"));
  REQUIRE(archive.Contains("w1l1.map"));

  const std::vector<std::string> names = archive.ListNames();
  REQUIRE(names.size() == 181);

  std::size_t pcc_count = 0;
  std::size_t ico_count = 0;
  std::size_t ico_tiles = 0;
  std::size_t srb_count = 0;
  std::size_t srb_frames = 0;
  std::size_t map_count = 0;
  std::size_t entity_count = 0;
  std::size_t tfx_count = 0;

  for (const std::string& name : names) {
    const auto blob = archive.Require(name);
    if (name.ends_with(".PCC")) {
      const PccImage img = DecodePcc(blob);
      REQUIRE(img.width > 0);
      REQUIRE(img.height > 0);
      REQUIRE(
        img.pixels.size() == static_cast<std::size_t>(img.width) *
                               static_cast<std::size_t>(img.height)
      );
      ++pcc_count;
    } else if (name.ends_with(".ICO")) {
      const std::vector<Tile> tiles = DecodeIco(blob);
      ico_tiles += tiles.size();
      ++ico_count;
    } else if (name.ends_with(".SRB")) {
      const SpriteSheet sheet = DecodeSrb(blob);
      srb_frames += sheet.Frames().size();
      ++srb_count;
    } else if (name.ends_with(".MAP")) {
      const TileMap map = DecodeMap(blob);
      const std::string are_name = name.substr(0, name.size() - 4U) + ".ARE";
      const AreaData area =
        DecodeArea(archive.Require(are_name), map.width, map.height);
      entity_count += area.entities.size();
      ++map_count;
    } else if (name.ends_with(".TFX")) {
      const std::string sam_name = name.substr(0, name.size() - 4U) + ".SAM";
      const TfmxBank bank = DecodeTfmx(blob, archive.Require(sam_name));
      REQUIRE_FALSE(bank.sample_data.empty());
      ++tfx_count;
    }
  }

  REQUIRE(pcc_count == 77);
  REQUIRE(ico_count == 19);
  REQUIRE(ico_tiles == 1619);
  REQUIRE(srb_count == 32);
  REQUIRE(srb_frames == 462);
  REQUIRE(map_count == 22);
  REQUIRE(entity_count == 7256);
  REQUIRE(tfx_count == 3);

  // Spot-check W1L1 metadata & composite palette
  const TileMap w1l1_map = DecodeMap(archive.Require("W1L1.MAP"));
  REQUIRE(w1l1_map.width == 218);
  REQUIRE(w1l1_map.height == 47);
  REQUIRE((w1l1_map.At(0, 0) & kTileCeilingBit) != 0U);

  const AreaData w1l1_are =
    DecodeArea(archive.Require("W1L1.ARE"), w1l1_map.width, w1l1_map.height);
  REQUIRE(w1l1_are.water_y == 656);
  REQUIRE(w1l1_are.WaterLine() == std::optional<int>(656));
  REQUIRE(w1l1_are.vitamin_count == 6);
  REQUIRE(w1l1_are.collectible_count == 158);
  REQUIRE(w1l1_are.spawns[0].WorldX() == 288);
  REQUIRE(w1l1_are.spawns[0].WorldY() == 640);

  const TfmxBank ongame2 =
    DecodeTfmx(archive.Require("ONGAME2.TFX"), archive.Require("ONGAME2.SAM"));
  REQUIRE(ongame2.sfx_entries.size() == 18);
  REQUIRE(ongame2.subsong_start[4] == 34);
  REQUIRE(ongame2.subsong_end[4] == 45);

  // Shared LoadLevel loads W2L7 with boss-snake tiles and fast PCC palettes.
  const LevelAssets boss_level = LoadLevel(archive, "W2L7", CharacterId::kCoco);
  REQUIRE(boss_level.world == WorldId::kWorld2);
  REQUIRE(boss_level.tiles.At(TileBank::kSnakeBaseSlot) != nullptr);
  REQUIRE_FALSE(boss_level.character_sprites.Frames().empty());

  const std::array<std::string_view, 2> sample_stems = {"W1L0", "W2L7"};
  REQUIRE_NOTHROW(ValidateLevelAssets(archive, sample_stems));
}

TEST_CASE(
  "LoadGameplaySpriteAssets merges all 14 enemy SRB files without collisions",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const GameplaySpriteAssets sprites = LoadGameplaySpriteAssets(archive);
  const SpriteSheet& enemies = sprites.enemy_sprites;
  REQUIRE(enemies.Frames().size() == 84U);

  for (const SpriteFrame& frame : enemies.Frames()) {
    REQUIRE(frame.id >= 0x064U);
    REQUIRE(frame.id <= 0x0FFU);
    REQUIRE(enemies.Find(frame.id) == &frame);
  }

  // Verify cross-file animation sprite IDs resolve inside the unified bank:
  // A+B (0x064..0x068), D+E (0x06C..0x070), F+O (0x071..0x072 + 0x0C9),
  // G+O (0x079..0x07E + 0x095/0x0C7), F projectile (0x094/0x0C6),
  // H (0x07F..0x082), L bubbles (0x08C..0x08E), N (0x0C8), C (0x0CA..0x0CE),
  // plus mirrored left-facing frames (+50).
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
  "FloppyArchive path helpers handle UTF-8 and case-insensitive discovery"
) {
  const std::string utf8_name = "J\xC3\xBCrgen/Spiele/PCKELL.SET";
  const std::filesystem::path parsed = PathFromUtf8(utf8_name);
  REQUIRE(PathToUtf8(parsed) == utf8_name);

  const std::filesystem::path temp_dir =
    std::filesystem::temp_directory_path() / "kellogg_case_discovery_test";
  std::error_code ec;
  std::filesystem::remove_all(temp_dir, ec);
  REQUIRE(std::filesystem::create_directories(temp_dir, ec));

  const std::filesystem::path lower_file = temp_dir / "pckell.set";
  {
    std::ofstream out(lower_file, std::ios::binary);
    out << "stub";
  }

  const std::filesystem::path resolved = FloppyArchive::ResolvePath(temp_dir);
  REQUIRE(std::filesystem::equivalent(resolved, lower_file));

  const std::array<std::filesystem::path, 2> candidates = {
    temp_dir / "missing",
    temp_dir,
  };
  REQUIRE(FloppyArchive::FindDefaultDataDir(candidates) == temp_dir);

  std::filesystem::remove_all(temp_dir, ec);
}

TEST_CASE("DecodeChocosDialogsFromStartExe parses synthetic NE Data6 table") {
  // Build a minimal 6-segment NE binary with align_shift = 4 (16-byte sectors).
  constexpr std::size_t kNeOffset = 0x40U;
  constexpr std::size_t kSegTableRel = 0x40U;
  constexpr std::size_t kData6FileOff = 0x100U;
  constexpr std::size_t kDialogOff = 0x0304U;
  constexpr std::size_t kLineStride = 81U;
  constexpr std::size_t kData6Len = kDialogOff + 8U * kLineStride;

  std::vector<std::uint8_t> exe(kData6FileOff + kData6Len, 0U);
  auto write_u16 = [&](std::size_t off, std::uint16_t val) {
    exe[off] = static_cast<std::uint8_t>(val & 0xFFU);
    exe[off + 1U] = static_cast<std::uint8_t>((val >> 8U) & 0xFFU);
  };

  // DOS MZ header + e_lfanew.
  write_u16(0x00U, 0x5A4DU);
  write_u16(0x3CU, static_cast<std::uint16_t>(kNeOffset));

  // NE header.
  write_u16(kNeOffset + 0x00U, 0x454EU);
  write_u16(kNeOffset + 0x1CU, 6U);
  write_u16(kNeOffset + 0x22U, static_cast<std::uint16_t>(kSegTableRel));
  write_u16(kNeOffset + 0x32U, 4U);  // 16-byte alignment

  // Segment 6 entry (index 5).
  const std::size_t seg6_entry = kNeOffset + kSegTableRel + 5U * 8U;
  write_u16(seg6_entry + 0U, static_cast<std::uint16_t>(kData6FileOff >> 4U));
  write_u16(seg6_entry + 2U, static_cast<std::uint16_t>(kData6Len));

  auto write_pascal_line = [&](std::size_t idx, std::string_view cp437) {
    const std::size_t off = kData6FileOff + kDialogOff + idx * kLineStride;
    exe[off] = static_cast<std::uint8_t>(cp437.size());
    for (std::size_t i = 0; i < cp437.size(); ++i) {
      exe[off + 1U + i] = static_cast<std::uint8_t>(cp437[i]);
    }
  };

  write_pascal_line(0U, "@0");
  write_pascal_line(1U, "hallo t\x81r");  // CP437 0x81 = ü
  write_pascal_line(2U, "und spa\xE1!");  // CP437 0xE1 = ß
  write_pascal_line(3U, "@");
  write_pascal_line(4U, "@33");
  write_pascal_line(5U, "\x84\x94\x8E\x99\x9A");  // äöÄÖÜ
  write_pascal_line(6U, "@");
  write_pascal_line(7U, "ENDE");

  const ChocosDialogMap dialogs = DecodeChocosDialogsFromStartExe(exe);
  REQUIRE(dialogs.size() == 2U);
  REQUIRE(ChocosDialogId(0, 1) == 0);
  REQUIRE(ChocosDialogId(1, 2) == 33);
  REQUIRE(dialogs.at(0) == "hallo tür und spaß!");
  REQUIRE(dialogs.at(33) == "äöÄÖÜ");
  REQUIRE_FALSE(dialogs.contains(99));

  // Corrupt signature / missing ENDE must throw.
  std::vector<std::uint8_t> bad_magic = exe;
  bad_magic[0] = 0U;
  REQUIRE_THROWS(DecodeChocosDialogsFromStartExe(bad_magic));

  std::vector<std::uint8_t> no_end = exe;
  no_end[kData6FileOff + kDialogOff + 7U * kLineStride] = 0U;
  REQUIRE_THROWS(DecodeChocosDialogsFromStartExe(no_end));
}

TEST_CASE(
  "LoadChocosDialogAssets and LoadChocosDialogs match all 59 '?' map tiles",
  "[original_data]"
) {
  KELLOGG_REQUIRE_ORIGINAL_ARCHIVE(archive);

  const ChocosDialogAssets assets = LoadChocosDialogAssets(archive);
  for (const PccImage& tile : assets.frame) {
    REQUIRE(tile.width == 16);
    REQUIRE(tile.height == 16);
  }

  REQUIRE(assets.portrait.width == 80);
  REQUIRE(assets.portrait.height == 80);
  for (const PccImage& mouth : assets.mouth) {
    REQUIRE(mouth.width == 30);
    REQUIRE(mouth.height == 22);
  }

  for (const PccImage& hand : assets.hand) {
    REQUIRE(hand.width == 22);
    REQUIRE(hand.height == 27);
  }

  for (const PccImage& eye : assets.eyes) {
    REQUIRE(eye.width == 12);
    REQUIRE(eye.height == 4);
  }

  REQUIRE(assets.dialogs.size() == 63U);
  REQUIRE(assets.dialogs.at(0).starts_with("hallo, ich bin chocos."));

  // Verify every '?' (0x69) tile across all 22 original maps resolves to a
  // dialog in the table.
  int total_hint_tiles = 0;
  for (int lvl = 0; lvl <= kCampaignLevelCount; ++lvl) {
    const std::string stem = lvl == 0
                               ? "W1L0"
                               : "W" + std::to_string((lvl - 1) / 7 + 1) + "L" +
                                   std::to_string((lvl - 1) % 7 + 1);
    const TileMap map = DecodeMap(archive.Require(stem + ".MAP"));
    for (std::uint16_t ty = 0; ty < map.height; ++ty) {
      for (std::uint16_t tx = 0; tx < map.width; ++tx) {
        if ((map.At(tx, ty) & kTileIndexMask) != 0x0069U) {
          continue;
        }

        std::uint8_t trigger_id = 0U;
        for (std::uint16_t bit = 0; bit < 5U; ++bit) {
          const auto meta_x = static_cast<std::uint16_t>(tx + bit);
          if (meta_x < map.width && (map.At(meta_x, ty) & kTileMetaBit) != 0U) {
            trigger_id = static_cast<std::uint8_t>(
              trigger_id | static_cast<std::uint8_t>(1U << (4U - bit))
            );
          }
        }

        REQUIRE(trigger_id > 0U);
        REQUIRE(assets.dialogs.contains(ChocosDialogId(lvl, trigger_id)));
        ++total_hint_tiles;
      }
    }
  }

  REQUIRE(total_hint_tiles == 59);
}

TEST_CASE("Text encoding converts CP437 to UTF-8 and normalizes both") {
  const std::array<std::uint8_t, 8> raw = {
    'T',
    kCp437LowerUUmlaut,
    'r',
    ' ',
    kCp437LowerAUmlaut,
    kCp437LowerOUmlaut,
    kCp437SharpS,
    '!',
  };
  REQUIRE(Cp437ToUtf8(raw) == "Tür äöß!");
  REQUIRE(CountNormalizedChars("ÄÖÜß 123!") == 9);
  REQUIRE(CountNormalizedChars("äöü") == 3);

  std::size_t pos = 0;
  const std::string_view text = "Äö";
  REQUIRE(NextNormalizedChar(text, pos) == kCp437LowerAUmlaut);
  REQUIRE(NextNormalizedChar(text, pos) == kCp437LowerOUmlaut);
  REQUIRE(pos == text.size());
}

}  // namespace
}  // namespace kellogg::assets
