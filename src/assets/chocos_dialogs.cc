#include "assets/chocos_dialogs.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "assets/binary_reader.h"
#include "assets/text_encoding.h"

namespace kellogg::assets {
namespace {

constexpr std::uint16_t kMzSignature = 0x5A4DU;  // "MZ"
constexpr std::uint16_t kNeSignature = 0x454EU;  // "NE"
constexpr std::size_t kNeHeaderOffsetField = 0x3CU;
constexpr std::size_t kNeSegmentTableOffset = 0x22U;
constexpr std::size_t kNeAlignShiftOffset = 0x32U;
constexpr std::size_t kNeSegmentEntrySize = 8U;
constexpr std::size_t kNeDefaultAlignShift = 9U;
constexpr std::size_t kNeMaxAlignShift = 16U;
constexpr std::size_t kData6SegmentIndex = 5U;  // 1-based segment 6

constexpr std::size_t kDialogTableOffset = 0x0304U;
constexpr std::size_t kDialogLineStride = 81U;  // Pascal string[80]
constexpr std::size_t kDialogLineMaxLen = 80U;
constexpr std::size_t kFullSegmentLength = 0x10000U;

constexpr std::string_view kDialogTerminator = "@";
constexpr std::string_view kTableTerminator = "ENDE";

std::optional<int> ParseDialogTag(std::string_view line) noexcept {
  if (line.size() < 2U || line.front() != '@') {
    return std::nullopt;
  }

  int id = 0;
  const char* const begin = line.data() + 1;
  const char* const end = line.data() + line.size();
  const auto [ptr, ec] = std::from_chars(begin, end, id);
  if (ec != std::errc{} || ptr != end || id < 0) {
    return std::nullopt;
  }

  return id;
}

std::span<const std::uint8_t> LocateData6Segment(
  std::span<const std::uint8_t> exe_bytes
) {
  BinaryReader reader(exe_bytes);
  if (reader.ReadU16Le() != kMzSignature) {
    throw std::runtime_error("START.EXE missing MZ signature");
  }

  reader.Seek(kNeHeaderOffsetField);
  const std::size_t ne_offset = reader.ReadU16Le();
  reader.Seek(ne_offset);
  if (reader.ReadU16Le() != kNeSignature) {
    throw std::runtime_error("START.EXE missing NE signature");
  }

  reader.Seek(ne_offset + kNeSegmentTableOffset);
  const std::size_t seg_table_rel = reader.ReadU16Le();
  reader.Seek(ne_offset + kNeAlignShiftOffset);
  const std::size_t raw_shift = reader.ReadU16Le();
  const std::size_t align_shift =
    raw_shift == 0U ? kNeDefaultAlignShift : raw_shift;
  if (align_shift > kNeMaxAlignShift) {
    throw std::runtime_error("START.EXE NE alignment shift out of range");
  }

  reader.Seek(
    ne_offset + seg_table_rel + kData6SegmentIndex * kNeSegmentEntrySize
  );
  const std::size_t file_sector = reader.ReadU16Le();
  const std::size_t raw_length = reader.ReadU16Le();
  const std::size_t data_length =
    raw_length == 0U ? kFullSegmentLength : raw_length;
  reader.Seek(file_sector << align_shift);
  return reader.ReadBytes(data_length);
}

}  // namespace

ChocosDialogMap DecodeChocosDialogsFromStartExe(
  std::span<const std::uint8_t> exe_bytes
) {
  BinaryReader reader(LocateData6Segment(exe_bytes));
  reader.Seek(kDialogTableOffset);

  ChocosDialogMap dialogs;
  std::optional<int> current_id;
  std::string current_text;

  while (reader.Remaining() >= kDialogLineStride) {
    const auto record = reader.ReadBytes(kDialogLineStride);
    const std::size_t len = std::min<std::size_t>(record[0], kDialogLineMaxLen);
    const std::string line = Cp437ToUtf8(record.subspan(1U, len));
    if (line == kTableTerminator) {
      return dialogs;
    }

    if (const auto parsed_id = ParseDialogTag(line); parsed_id.has_value()) {
      current_id = *parsed_id;
      current_text.clear();
      continue;
    }

    if (line == kDialogTerminator) {
      if (current_id.has_value()) {
        dialogs.insert_or_assign(*current_id, std::move(current_text));
        current_id.reset();
        current_text.clear();
      }

      continue;
    }

    if (current_id.has_value()) {
      if (!current_text.empty() && !line.empty()) {
        current_text.push_back(' ');
      }

      current_text += line;
    }
  }

  throw std::runtime_error("START.EXE dialog table missing ENDE terminator");
}

}  // namespace kellogg::assets
