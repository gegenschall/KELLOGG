#ifndef KELLOGG_ASSETS_GAME_IDS_H_
#define KELLOGG_ASSETS_GAME_IDS_H_

#include <cstddef>
#include <cstdint>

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

enum class BossId : std::uint8_t {
  kNone = 0,
  kKrokodil = 1,
  kSchlange = 2,
  kDragon = 3,
};

}  // namespace kellogg::assets

#endif
