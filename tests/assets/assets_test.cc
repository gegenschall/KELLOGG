#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"
#include "assets/zip_implode.h"

namespace kellogg::assets {
namespace {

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

  const TileSet set = DecodeIco(raw);
  REQUIRE(set.tiles.size() == 1);
  REQUIRE(set.tiles[0].pixels[0] == 10);
  REQUIRE(set.tiles[0].pixels[1] == 20);
  REQUIRE(set.tiles[0].pixels[4] == 11);
  REQUIRE(set.tiles[0].pixels[5] == 21);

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
  "FloppyArchive decodes all 181 files from original/PCKELL.SET",
  "[original_data]"
) {
  const std::filesystem::path pckell_set =
    std::filesystem::path(KELLOGG_ORIGINAL_DIR) / "PCKELL.SET";
  REQUIRE(std::filesystem::exists(pckell_set));

  const FloppyArchive archive = FloppyArchive::LoadFromFile(pckell_set);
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
      const TileSet ts = DecodeIco(blob);
      ico_tiles += ts.tiles.size();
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
  REQUIRE(w1l1_are.vitamin_count == 6);
  REQUIRE(w1l1_are.collectible_count == 158);
  REQUIRE(w1l1_are.spawns[0].WorldX() == 288);
  REQUIRE(w1l1_are.spawns[0].WorldY() == 640);

  const TfmxBank ongame2 =
    DecodeTfmx(archive.Require("ONGAME2.TFX"), archive.Require("ONGAME2.SAM"));
  REQUIRE(ongame2.sfx_entries.size() == 18);
  REQUIRE(ongame2.subsong_start[4] == 34);
  REQUIRE(ongame2.subsong_end[4] == 45);
}

}  // namespace
}  // namespace kellogg::assets
