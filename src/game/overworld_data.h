#ifndef KELLOGG_GAME_OVERWORLD_DATA_H_
#define KELLOGG_GAME_OVERWORLD_DATA_H_

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "assets/asset_types.h"
#include "audio/audio_catalog.h"

namespace kellogg::game {

inline constexpr std::size_t kOverworldLevelCount =
  static_cast<std::size_t>(assets::kCampaignLevelCount);
inline constexpr std::string_view kTutorialLevelStem = "W1L0";
inline constexpr int kWorld2UnlockLevel = 8;
inline constexpr int kWorld3UnlockLevel = 15;
inline constexpr int kWorld2OverlayX = 190;
inline constexpr int kWorld2OverlayY = 134;
inline constexpr int kWorld3OverlayX = 48;
inline constexpr int kWorld3OverlayY = 100;

struct MapPoint {
  int x = 0;
  int y = 0;
};

struct OverworldNodeSpec {
  int level_number = 1;  // 1..21
  assets::WorldId world = assets::WorldId::kWorld1;
  std::string_view code;
  std::string_view display_name;
  audio::MusicTrack music = audio::MusicTrack::kNatur2;
  std::optional<assets::CharacterId> forced_character;
  MapPoint node_pos;
  MapPoint char_icon_pos;
  std::span<const MapPoint> trail_stones;
};

[[nodiscard]] const OverworldNodeSpec& OverworldNode(int level_number) noexcept;
[[nodiscard]] std::span<const OverworldNodeSpec> AllOverworldNodes() noexcept;

// Derives the playable character for `level_number` from overworld node data
// (most recent forced_character at or before `level_number`, defaulting to
// Tony).
[[nodiscard]] assets::CharacterId CharacterForLevel(int level_number) noexcept;

}  // namespace kellogg::game

#endif
