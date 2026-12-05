#include "game/hiscore_table.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace kellogg::game {
namespace {

constexpr std::size_t kRecordBytes = 16;
constexpr std::size_t kPayloadBytes = kHiscoreEntryCount * kRecordBytes;
constexpr std::size_t kXorPeriod = 32;
constexpr int kXorSubtrahend = 0x38;
constexpr std::uint8_t kByteMask = 0xFFU;
constexpr std::uint32_t kChecksumMask = 0xFFFFU;
constexpr unsigned kShift8 = 8U;
constexpr unsigned kShift16 = 16U;
constexpr unsigned kShift24 = 24U;
constexpr std::size_t kNameOffset = 1;
constexpr std::size_t kScoreOffset = 9;
constexpr std::size_t kItemsOffset = 13;
constexpr std::size_t kLevelOffset = 15;

struct DefaultRow {
  std::string_view name;
  std::uint32_t score;
  std::uint16_t items;
  std::uint8_t level;
};

constexpr std::array<DefaultRow, kHiscoreEntryCount> kDefaultRows = {{
  {"MATTHIAS", 100000U, 5000U, 20U},
  {"JAN", 80000U, 4000U, 17U},
  {"MARC", 60000U, 3000U, 14U},
  {"MICHAEL", 40000U, 2000U, 12U},
  {"URTE", 20000U, 1000U, 10U},
  {"PETER", 10000U, 700U, 8U},
  {"ANTONY", 5000U, 400U, 6U},
  {"BORIS", 2500U, 200U, 4U},
}};

std::uint8_t XorKey(std::size_t index) noexcept {
  const int raw = static_cast<int>(index % kXorPeriod) - kXorSubtrahend;
  return static_cast<std::uint8_t>(raw & static_cast<int>(kByteMask));
}

std::uint16_t ComputeChecksum(
  std::span<const std::uint8_t> encrypted
) noexcept {
  std::uint32_t sum = 0;
  for (const std::uint8_t byte : encrypted) {
    sum += byte;
  }

  return static_cast<std::uint16_t>(sum & kChecksumMask);
}

std::uint16_t ReadLe16(
  const std::array<std::uint8_t, kPayloadBytes>& buf,
  std::size_t off
) noexcept {
  return static_cast<std::uint16_t>(
    static_cast<std::uint16_t>(buf[off]) |
    static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(buf[off + 1U]) << kShift8
    )
  );
}

std::uint32_t ReadLe32(
  const std::array<std::uint8_t, kPayloadBytes>& buf,
  std::size_t off
) noexcept {
  return static_cast<std::uint32_t>(buf[off]) |
         (static_cast<std::uint32_t>(buf[off + 1U]) << kShift8) |
         (static_cast<std::uint32_t>(buf[off + 2U]) << kShift16) |
         (static_cast<std::uint32_t>(buf[off + 3U]) << kShift24);
}

void WriteLe16(
  std::array<std::uint8_t, kPayloadBytes>& buf,
  std::size_t off,
  std::uint16_t value
) noexcept {
  buf[off] = static_cast<std::uint8_t>(value & kByteMask);
  buf[off + 1U] = static_cast<std::uint8_t>((value >> kShift8) & kByteMask);
}

void WriteLe32(
  std::array<std::uint8_t, kPayloadBytes>& buf,
  std::size_t off,
  std::uint32_t value
) noexcept {
  buf[off] = static_cast<std::uint8_t>(value & kByteMask);
  buf[off + 1U] = static_cast<std::uint8_t>((value >> kShift8) & kByteMask);
  buf[off + 2U] = static_cast<std::uint8_t>((value >> kShift16) & kByteMask);
  buf[off + 3U] = static_cast<std::uint8_t>((value >> kShift24) & kByteMask);
}

std::string SanitizeName(std::string_view raw) {
  std::string out;
  out.reserve(kHiscoreMaxNameLen);

  for (const char ch : raw) {
    if (out.size() >= kHiscoreMaxNameLen) {
      break;
    }

    const auto uch = static_cast<unsigned char>(ch);
    out.push_back(static_cast<char>(std::toupper(uch)));
  }

  return out;
}

}  // namespace

HiscoreTable::HiscoreTable() {
  for (std::size_t i = 0; i < kHiscoreEntryCount; ++i) {
    entries_[i] = {
      .name = std::string(kDefaultRows[i].name),
      .score = kDefaultRows[i].score,
      .total_items = kDefaultRows[i].items,
      .level_reached = kDefaultRows[i].level,
    };
  }
}

HiscoreTable HiscoreTable::Defaults() {
  return HiscoreTable{};
}

std::optional<HiscoreTable> HiscoreTable::Deserialize(
  std::span<const std::uint8_t> bytes
) {
  if (bytes.size() != kHiscoreFileSize) {
    return std::nullopt;
  }

  const auto stored_checksum = static_cast<std::uint16_t>(
    static_cast<std::uint16_t>(bytes[kPayloadBytes]) |
    static_cast<std::uint16_t>(
      static_cast<std::uint16_t>(bytes[kPayloadBytes + 1U]) << kShift8
    )
  );
  if (stored_checksum != ComputeChecksum(bytes.first(kPayloadBytes))) {
    return std::nullopt;
  }

  std::array<std::uint8_t, kPayloadBytes> plain{};
  for (std::size_t i = 0; i < kPayloadBytes; ++i) {
    plain[i] = static_cast<std::uint8_t>(bytes[i] ^ XorKey(i));
  }

  HiscoreTable table;
  for (std::size_t i = 0; i < kHiscoreEntryCount; ++i) {
    const std::size_t base = i * kRecordBytes;
    const std::size_t len =
      std::min(static_cast<std::size_t>(plain[base]), kHiscoreMaxNameLen);
    std::string name;
    name.reserve(len);
    for (std::size_t c = 0; c < len; ++c) {
      name.push_back(static_cast<char>(plain[base + kNameOffset + c]));
    }

    const std::uint8_t raw_level = plain[base + kLevelOffset];
    table.entries_[i] = {
      .name = std::move(name),
      .score = ReadLe32(plain, base + kScoreOffset),
      .total_items = ReadLe16(plain, base + kItemsOffset),
      .level_reached = std::min(raw_level, kMaxRecordedLevel),
    };
  }

  return table;
}

HiscoreTable HiscoreTable::LoadOrDefault(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    return Defaults();
  }

  std::array<std::uint8_t, kHiscoreFileSize> raw{};
  input.read(
    reinterpret_cast<char*>(raw.data()),
    static_cast<std::streamsize>(raw.size())
  );
  if (input.gcount() != static_cast<std::streamsize>(raw.size())) {
    return Defaults();
  }

  const auto parsed = Deserialize(raw);
  return parsed.has_value() ? *parsed : Defaults();
}

std::array<std::uint8_t, kHiscoreFileSize> HiscoreTable::Serialize() const {
  std::array<std::uint8_t, kPayloadBytes> plain{};

  for (std::size_t i = 0; i < kHiscoreEntryCount; ++i) {
    const std::size_t base = i * kRecordBytes;
    const HiscoreEntry& entry = entries_[i];
    const std::size_t len = std::min(entry.name.size(), kHiscoreMaxNameLen);
    plain[base] = static_cast<std::uint8_t>(len);

    for (std::size_t c = 0; c < len; ++c) {
      plain[base + kNameOffset + c] = static_cast<std::uint8_t>(entry.name[c]);
    }

    WriteLe32(plain, base + kScoreOffset, entry.score);
    WriteLe16(plain, base + kItemsOffset, entry.total_items);
    plain[base + kLevelOffset] =
      std::min(entry.level_reached, kMaxRecordedLevel);
  }

  std::array<std::uint8_t, kHiscoreFileSize> out{};
  for (std::size_t i = 0; i < kPayloadBytes; ++i) {
    out[i] = static_cast<std::uint8_t>(plain[i] ^ XorKey(i));
  }

  const std::uint16_t checksum =
    ComputeChecksum(std::span<const std::uint8_t>(out.data(), kPayloadBytes));
  out[kPayloadBytes] = static_cast<std::uint8_t>(checksum & kByteMask);
  out[kPayloadBytes + 1U] =
    static_cast<std::uint8_t>((checksum >> kShift8) & kByteMask);
  return out;
}

bool HiscoreTable::SaveToFile(const std::filesystem::path& path) const {
  std::filesystem::path tmp_path = path;
  tmp_path += ".tmp";

  const auto bytes = Serialize();
  {
    std::ofstream output(tmp_path, std::ios::binary | std::ios::trunc);
    if (!output) {
      return false;
    }

    output.write(
      reinterpret_cast<const char*>(bytes.data()),
      static_cast<std::streamsize>(bytes.size())
    );
    output.close();
    if (output.fail()) {
      std::error_code remove_ec;
      std::filesystem::remove(tmp_path, remove_ec);
      return false;
    }
  }

  std::error_code rename_ec;
  std::filesystem::rename(tmp_path, path, rename_ec);
  if (rename_ec) {
    std::error_code remove_ec;
    std::filesystem::remove(tmp_path, remove_ec);
    return false;
  }

  return true;
}

bool HiscoreTable::Qualifies(std::uint32_t score) const noexcept {
  return score > entries_.back().score;
}

std::size_t HiscoreTable::Insert(
  std::string_view name,
  std::uint32_t score,
  std::uint16_t total_items,
  std::uint8_t level_reached
) {
  std::size_t rank = kHiscoreEntryCount;
  for (std::size_t i = 0; i < kHiscoreEntryCount; ++i) {
    if (score > entries_[i].score) {
      rank = i;
      break;
    }
  }

  if (rank >= kHiscoreEntryCount) {
    return kHiscoreEntryCount;
  }

  for (std::size_t i = kHiscoreEntryCount - 1U; i > rank; --i) {
    entries_[i] = std::move(entries_[i - 1U]);
  }

  entries_[rank] = {
    .name = SanitizeName(name),
    .score = score,
    .total_items = total_items,
    .level_reached = std::min(level_reached, kMaxRecordedLevel),
  };
  return rank;
}

}  // namespace kellogg::game
