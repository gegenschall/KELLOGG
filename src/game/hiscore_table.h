#ifndef KELLOGG_GAME_HISCORE_TABLE_H_
#define KELLOGG_GAME_HISCORE_TABLE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "assets/asset_types.h"

namespace kellogg::game {

inline constexpr std::size_t kHiscoreEntryCount = 8;
inline constexpr std::size_t kHiscoreMaxNameLen = 8;
inline constexpr std::size_t kHiscoreFileSize = 130;
inline constexpr std::uint8_t kMaxRecordedLevel =
  static_cast<std::uint8_t>(assets::kCampaignLevelCount);

struct HiscoreEntry {
  std::string name;
  std::uint32_t score = 0;
  std::uint16_t total_items = 0;
  std::uint8_t level_reached = 1;
};

// Binary-compatible HISCORE.DAT manager (8 records, XOR key, 16-bit checksum).
class HiscoreTable {
 public:
  HiscoreTable();

  [[nodiscard]] static std::optional<HiscoreTable> Deserialize(
    std::span<const std::uint8_t> bytes
  );
  [[nodiscard]] static HiscoreTable LoadOrDefault(
    const std::filesystem::path& path
  );

  [[nodiscard]] std::array<std::uint8_t, kHiscoreFileSize> Serialize() const;
  bool SaveToFile(const std::filesystem::path& path) const;

  [[nodiscard]] const std::array<HiscoreEntry, kHiscoreEntryCount>&
  Entries() const noexcept {
    return entries_;
  }

  [[nodiscard]] bool Qualifies(std::uint32_t score) const noexcept;
  std::size_t Insert(
    std::string_view name,
    std::uint32_t score,
    std::uint16_t total_items,
    std::uint8_t level_reached
  );
  void SetEntryName(std::size_t rank, std::string_view name);

 private:
  std::array<HiscoreEntry, kHiscoreEntryCount> entries_{};
};

}  // namespace kellogg::game

#endif
