#include "game/hiscore_table.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "assets/binary_reader.h"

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
  const std::uint32_t sum =
    std::accumulate(encrypted.begin(), encrypted.end(), std::uint32_t{0});
  return static_cast<std::uint16_t>(sum & kChecksumMask);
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

std::optional<HiscoreTable> HiscoreTable::Deserialize(
  std::span<const std::uint8_t> bytes
) {
  if (bytes.size() != kHiscoreFileSize) {
    return std::nullopt;
  }

  assets::BinaryReader checksum_reader(bytes.subspan(kPayloadBytes));
  const std::uint16_t stored_checksum = checksum_reader.ReadU16Le();
  if (stored_checksum != ComputeChecksum(bytes.first(kPayloadBytes))) {
    return std::nullopt;
  }

  std::array<std::uint8_t, kPayloadBytes> plain{};
  for (std::size_t i = 0; i < kPayloadBytes; ++i) {
    plain[i] = static_cast<std::uint8_t>(bytes[i] ^ XorKey(i));
  }

  assets::BinaryReader reader(plain);
  HiscoreTable table;
  for (std::size_t i = 0; i < kHiscoreEntryCount; ++i) {
    const std::size_t len =
      std::min(static_cast<std::size_t>(reader.ReadU8()), kHiscoreMaxNameLen);
    std::string name = reader.ReadAscii(kHiscoreMaxNameLen);
    name.resize(len);

    const std::uint32_t score = reader.ReadU32Le();
    const std::uint16_t total_items = reader.ReadU16Le();
    const std::uint8_t raw_level = reader.ReadU8();
    table.entries_[i] = {
      .name = std::move(name),
      .score = score,
      .total_items = total_items,
      .level_reached = std::min(raw_level, kMaxRecordedLevel),
    };
  }

  return table;
}

HiscoreTable HiscoreTable::LoadOrDefault(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    return HiscoreTable{};
  }

  std::array<std::uint8_t, kHiscoreFileSize> raw{};
  input.read(
    reinterpret_cast<char*>(raw.data()),
    static_cast<std::streamsize>(raw.size())
  );
  if (input.gcount() != static_cast<std::streamsize>(raw.size())) {
    return HiscoreTable{};
  }

  return Deserialize(raw).value_or(HiscoreTable{});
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
  if (path.has_parent_path()) {
    std::error_code dir_ec;
    std::filesystem::create_directories(path.parent_path(), dir_ec);
    if (dir_ec) {
      return false;
    }
  }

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
  const auto it =
    std::ranges::find_if(entries_, [score](const HiscoreEntry& entry) noexcept {
      return score > entry.score;
    });
  if (it == entries_.end()) {
    return kHiscoreEntryCount;
  }

  const auto rank =
    static_cast<std::size_t>(std::distance(entries_.begin(), it));
  std::move_backward(it, std::prev(entries_.end()), entries_.end());

  *it = {
    .name = SanitizeName(name),
    .score = score,
    .total_items = total_items,
    .level_reached = std::min(level_reached, kMaxRecordedLevel),
  };
  return rank;
}

void HiscoreTable::SetEntryName(std::size_t rank, std::string_view name) {
  if (rank < entries_.size()) {
    entries_[rank].name = SanitizeName(name);
  }
}

}  // namespace kellogg::game
