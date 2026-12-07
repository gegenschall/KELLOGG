#include "game/overworld_data.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "assets/asset_types.h"
#include "audio/audio_catalog.h"

namespace kellogg::game {
namespace {

constexpr std::array<MapPoint, 0> kTrail1 = {};
constexpr std::array<MapPoint, 7> kTrail2 = {{
  {68, 165},
  {74, 166},
  {81, 166},
  {87, 167},
  {94, 167},
  {101, 167},
  {107, 167},
}};
constexpr std::array<MapPoint, 4> kTrail3 = {{
  {119, 161},
  {122, 155},
  {125, 149},
  {128, 144},
}};
constexpr std::array<MapPoint, 4> kTrail4 = {{
  {139, 144},
  {142, 150},
  {144, 155},
  {146, 160},
}};
constexpr std::array<MapPoint, 1> kTrail5 = {{{155, 162}}};
constexpr std::array<MapPoint, 2> kTrail6 = {{{168, 158}, {173, 160}}};
constexpr std::array<MapPoint, 3> kTrail7 = {
  {{187, 163}, {192, 163}, {197, 163}}};
constexpr std::array<MapPoint, 6> kTrail8 = {{
  {211, 163},
  {215, 160},
  {217, 155},
  {218, 149},
  {218, 143},
  {220, 137},
}};
constexpr std::array<MapPoint, 4> kTrail9 = {{
  {226, 123},
  {226, 117},
  {224, 111},
  {219, 109},
}};
constexpr std::array<MapPoint, 2> kTrail10 = {{{204, 109}, {199, 109}}};
constexpr std::array<MapPoint, 3> kTrail11 = {
  {{184, 108}, {178, 110}, {172, 112}}};
constexpr std::array<MapPoint, 3> kTrail12 = {
  {{158, 113}, {153, 113}, {147, 113}}};
constexpr std::array<MapPoint, 3> kTrail13 = {
  {{132, 113}, {127, 113}, {121, 113}}};
constexpr std::array<MapPoint, 7> kTrail14 = {{
  {107, 113},
  {102, 116},
  {97, 118},
  {92, 120},
  {86, 121},
  {80, 122},
  {74, 123},
}};
constexpr std::array<MapPoint, 4> kTrail15 = {{
  {65, 116},
  {63, 110},
  {61, 104},
  {56, 99},
}};
constexpr std::array<MapPoint, 5> kTrail16 = {{
  {58, 89},
  {63, 86},
  {68, 82},
  {73, 79},
  {78, 75},
}};
constexpr std::array<MapPoint, 8> kTrail17 = {{
  {92, 73},
  {98, 72},
  {103, 72},
  {108, 71},
  {113, 70},
  {119, 68},
  {125, 67},
  {131, 65},
}};
constexpr std::array<MapPoint, 7> kTrail18 = {{
  {144, 64},
  {149, 63},
  {154, 62},
  {159, 61},
  {164, 60},
  {169, 59},
  {174, 58},
}};
constexpr std::array<MapPoint, 9> kTrail19 = {{
  {188, 57},
  {194, 57},
  {200, 60},
  {206, 64},
  {212, 67},
  {218, 67},
  {224, 66},
  {229, 63},
  {223, 61},  // Original START.EXE Data6:0x6e52 quirk: literally (223, 141)
}};
constexpr std::array<MapPoint, 1> kTrail20 = {{{245, 64}}};
constexpr std::array<MapPoint, 3> kTrail21 = {
  {{256, 65}, {255, 58}, {256, 51}}};

constexpr std::array<
  OverworldNodeSpec,
  static_cast<std::size_t>(assets::kCampaignLevelCount)>
  kNodes = {{
    {
      1,
      assets::WorldId::kWorld1,
      "W1L1",
      "NATURLEVEL 1",
      audio::MusicTrack::kNatur2,
      assets::CharacterId::kTony,
      {58, 162},
      {53, 146},
      kTrail1,
    },
    {
      2,
      assets::WorldId::kWorld1,
      "W1L2",
      "NATURLEVEL 2",
      audio::MusicTrack::kNatur1,
      std::nullopt,
      {113, 167},
      {108, 151},
      kTrail2,
    },
    {
      3,
      assets::WorldId::kWorld1,
      "W1L3",
      "NATURLEVEL 3",
      audio::MusicTrack::kNatur2,
      std::nullopt,
      {131, 137},
      {126, 121},
      kTrail3,
    },
    {
      4,
      assets::WorldId::kWorld1,
      "W1L4",
      "NATURLEVEL 4",
      audio::MusicTrack::kNatur1,
      std::nullopt,
      {147, 165},
      {142, 149},
      kTrail4,
    },
    {
      5,
      assets::WorldId::kWorld1,
      "W1L5",
      "NATURLEVEL 5",
      audio::MusicTrack::kNatur2,
      std::nullopt,
      {160, 155},
      {155, 139},
      kTrail5,
    },
    {
      6,
      assets::WorldId::kWorld1,
      "W1L6",
      "NATURLEVEL 6",
      audio::MusicTrack::kNatur1,
      std::nullopt,
      {177, 160},
      {172, 144},
      kTrail6,
    },
    {
      7,
      assets::WorldId::kWorld1,
      "W1L7",
      "KROKODIL",
      audio::MusicTrack::kEndgegner,
      assets::CharacterId::kSmacks,
      {202, 161},
      {197, 145},
      kTrail7,
    },
    {
      8,
      assets::WorldId::kWorld2,
      "W2L1",
      "JUNGELLEVEL 1",
      audio::MusicTrack::kUrwald1,
      assets::CharacterId::kCoco,
      {223, 127},
      {218, 111},
      kTrail8,
    },
    {
      9,
      assets::WorldId::kWorld2,
      "W2L2",
      "JUNGELLEVEL 2",
      audio::MusicTrack::kUrwald2,
      std::nullopt,
      {210, 106},
      {205, 90},
      kTrail9,
    },
    {
      10,
      assets::WorldId::kWorld2,
      "W2L3",
      "JUNGELLEVEL 3",
      audio::MusicTrack::kUrwald1,
      std::nullopt,
      {189, 106},
      {184, 90},
      kTrail10,
    },
    {
      11,
      assets::WorldId::kWorld2,
      "W2L4",
      "JUNGELLEVEL 4",
      audio::MusicTrack::kUrwald2,
      std::nullopt,
      {163, 111},
      {158, 95},
      kTrail11,
    },
    {
      12,
      assets::WorldId::kWorld2,
      "W2L5",
      "JUNGELLEVEL 5",
      audio::MusicTrack::kUrwald1,
      std::nullopt,
      {137, 111},
      {132, 95},
      kTrail12,
    },
    {
      13,
      assets::WorldId::kWorld2,
      "W2L6",
      "JUNGELLEVEL 6",
      audio::MusicTrack::kUrwald2,
      std::nullopt,
      {112, 111},
      {107, 95},
      kTrail13,
    },
    {
      14,
      assets::WorldId::kWorld2,
      "W2L7",
      "SCHLANGE",
      audio::MusicTrack::kEndgegner,
      assets::CharacterId::kCoco,
      {65, 121},
      {60, 105},
      kTrail14,
    },
    {
      15,
      assets::WorldId::kWorld3,
      "W3L1",
      "BURGLEVEL 1",
      audio::MusicTrack::kBurg1,
      assets::CharacterId::kToucan,
      {50, 89},
      {45, 73},
      kTrail15,
    },
    {
      16,
      assets::WorldId::kWorld3,
      "W3L2",
      "BURGLEVEL 2",
      audio::MusicTrack::kBurg2,
      std::nullopt,
      {83, 72},
      {78, 56},
      kTrail16,
    },
    {
      17,
      assets::WorldId::kWorld3,
      "W3L3",
      "BURGLEVEL 3",
      audio::MusicTrack::kBurg1,
      std::nullopt,
      {136, 63},
      {131, 47},
      kTrail17,
    },
    {
      18,
      assets::WorldId::kWorld3,
      "W3L4",
      "BURGLEVEL 4",
      audio::MusicTrack::kBurg2,
      std::nullopt,
      {179, 55},
      {174, 39},
      kTrail18,
    },
    {
      19,
      assets::WorldId::kWorld3,
      "W3L5",
      "BURGLEVEL 5",
      audio::MusicTrack::kBurg1,
      std::nullopt,
      {237, 59},
      {232, 43},
      kTrail19,
    },
    {
      20,
      assets::WorldId::kWorld3,
      "W3L6",
      "BURGLEVEL 6",
      audio::MusicTrack::kBurg2,
      std::nullopt,
      {250, 68},
      {245, 52},
      kTrail20,
    },
    {
      21,
      assets::WorldId::kWorld3,
      "W3L7",
      "ENDGEGNER",
      audio::MusicTrack::kEndgegner2,
      std::nullopt,
      {259, 44},
      {254, 28},
      kTrail21,
    },
  }};

}  // namespace

const OverworldNodeSpec& OverworldNode(int level_number) noexcept {
  const int clamped = std::clamp(level_number, 1, assets::kCampaignLevelCount);
  return kNodes[static_cast<std::size_t>(clamped - 1)];
}

std::span<const OverworldNodeSpec> AllOverworldNodes() noexcept {
  return kNodes;
}

assets::CharacterId CharacterForLevel(int level_number) noexcept {
  const int clamped = std::clamp(level_number, 1, assets::kCampaignLevelCount);
  for (int lvl = clamped; lvl >= 1; --lvl) {
    if (
      const auto& node = OverworldNode(lvl); node.forced_character.has_value()
    ) {
      return *node.forced_character;
    }
  }

  return assets::CharacterId::kTony;
}

}  // namespace kellogg::game
