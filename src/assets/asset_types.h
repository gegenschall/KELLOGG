#ifndef KELLOGG_ASSETS_ASSET_TYPES_H_
#define KELLOGG_ASSETS_ASSET_TYPES_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace kellogg::assets {

inline constexpr std::size_t kCharacterCount = 4;
inline constexpr std::size_t kWorldCount = 3;
inline constexpr std::size_t kVitaminCount = 6;
inline constexpr int kCampaignLevelCount = 21;

inline constexpr std::uint8_t kKey1Bit = 0x01U;
inline constexpr std::uint8_t kKey2Bit = 0x02U;
inline constexpr std::uint8_t kKey3Bit = 0x04U;
inline constexpr std::uint8_t kAllKeysMask = kKey1Bit | kKey2Bit | kKey3Bit;

[[nodiscard]] constexpr std::uint8_t KeyBitForSlot(unsigned slot) noexcept {
  return static_cast<std::uint8_t>(1U << slot);
}

enum class CharacterId : std::uint8_t {
  kTony = 0,
  kSmacks = 1,
  kToucan = 2,
  kCoco = 3,
};

enum class WorldId : std::uint8_t {
  kWorld1 = 1,
  kWorld2 = 2,
  kWorld3 = 3,
};

struct CharacterAssetSpec {
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view srb_file;
  std::string_view cereal_prefix;
  std::string_view cereal_srb_file;
};

struct WorldAssetSpec {
  WorldId id = WorldId::kWorld1;
  std::string_view display_name;
  std::string_view palette_file;
  std::string_view tileset_file;
  std::string_view animated_tileset_file;
};

[[nodiscard]] const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept;
[[nodiscard]] const WorldAssetSpec& WorldSpec(WorldId id) noexcept;
[[nodiscard]] std::string CharacterCerealTilesetFile(
  CharacterId character,
  WorldId world
);
[[nodiscard]] std::optional<WorldId> TryWorldFromStem(
  std::string_view stem
) noexcept;
[[nodiscard]] bool AsciiEqualsIgnoreCase(
  std::string_view a,
  std::string_view b
) noexcept;
[[nodiscard]] bool LevelUsesBossSnake(std::string_view stem) noexcept;

}  // namespace kellogg::assets

#endif
