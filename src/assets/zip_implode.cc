#include "assets/zip_implode.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::uint32_t kCrc32Poly = 0xEDB88320U;
constexpr std::uint32_t kCrc32Init = 0xFFFFFFFFU;
constexpr std::uint32_t kByteMask = 0xFFU;
constexpr int kBitsPerByte = 8;
constexpr std::size_t kCrcTableSize = 256;

constexpr std::uint32_t kLocalHeaderSig = 0x04034B50U;
constexpr std::uint32_t kCentralDirSig = 0x02014B50U;
constexpr std::uint32_t kEndOfCentralDirSig = 0x06054B50U;
constexpr std::size_t kEocdMinSize = 22;
constexpr std::size_t kEocdSkipDiskFields = 6;
constexpr std::size_t kCdSkipVersionFields = 4;
constexpr std::size_t kCdSkipTimeFields = 4;
constexpr std::size_t kCdSkipAttrFields = 8;
constexpr std::size_t kLocalSkipFixedFields = 22;
constexpr std::size_t kEocdMaxComment = 65535;
constexpr std::size_t kMaxUncompressedSize = 16U * 1024U * 1024U;

constexpr std::uint16_t kMethodStored = 0;
constexpr std::uint16_t kMethodImplode = 6;
constexpr std::uint16_t kFlag8kDictionary = 0x0002U;
constexpr std::uint16_t kFlag3Trees = 0x0004U;

constexpr int kMaxSfBits = 16;
constexpr std::size_t kLiteralSymbols = 256;
constexpr std::size_t kLengthSymbols = 64;
constexpr std::size_t kDistanceSymbols = 64;
constexpr int kDictBits4k = 6;
constexpr int kDictBits8k = 7;
constexpr int kMinMatch2Trees = 2;
constexpr int kMinMatch3Trees = 3;
constexpr std::uint32_t kMaxShortLength = 63;
constexpr int kExtraLengthBits = 8;
constexpr std::uint8_t kCountMask = 0xF0U;
constexpr std::uint8_t kLenMask = 0x0FU;
constexpr int kHighNibbleShift = 4;

constexpr std::array<std::uint32_t, kCrcTableSize> MakeCrcTable() {
  std::array<std::uint32_t, kCrcTableSize> table{};
  for (std::size_t i = 0; i < kCrcTableSize; ++i) {
    auto value = static_cast<std::uint32_t>(i);
    for (int bit = 0; bit < kBitsPerByte; ++bit) {
      if ((value & 1U) != 0U) {
        value = (value >> 1U) ^ kCrc32Poly;
      } else {
        value >>= 1U;
      }
    }

    table[i] = value;
  }

  return table;
}

class BitReader {
 public:
  explicit BitReader(std::span<const std::uint8_t> data) : data_(data) {}

  std::uint32_t ReadBits(int count) {
    while (bit_count_ < count) {
      if (byte_pos_ >= data_.size()) {
        throw std::runtime_error("Unexpected end of compressed bit stream");
      }

      bit_buffer_ |= static_cast<std::uint64_t>(data_[byte_pos_++])
                     << bit_count_;
      bit_count_ += kBitsPerByte;
    }

    const std::uint64_t mask = (std::uint64_t{1} << count) - 1U;
    const auto result = static_cast<std::uint32_t>(bit_buffer_ & mask);
    bit_buffer_ >>= count;
    bit_count_ -= count;
    return result;
  }

 private:
  std::span<const std::uint8_t> data_;
  std::size_t byte_pos_ = 0;
  std::uint64_t bit_buffer_ = 0;
  int bit_count_ = 0;
};

struct ShannonFanoTree {
  struct Node {
    int child[2] = {-1, -1};
    int symbol = -1;
  };

  std::vector<Node> nodes;

  int Decode(BitReader& bits) const {
    int node_idx = 0;
    while (nodes[static_cast<std::size_t>(node_idx)].symbol < 0) {
      const std::uint32_t bit = bits.ReadBits(1);
      node_idx = nodes[static_cast<std::size_t>(node_idx)].child[bit];
      if (node_idx < 0) {
        throw std::runtime_error("Invalid Shannon-Fano code in Implode stream");
      }
    }

    return nodes[static_cast<std::size_t>(node_idx)].symbol;
  }
};

ShannonFanoTree ReadShannonFanoTree(
  BinaryReader& reader,
  std::size_t expected_symbols
) {
  const std::size_t pair_count = static_cast<std::size_t>(reader.ReadU8()) + 1U;
  std::vector<int> lengths;
  lengths.reserve(expected_symbols);

  for (std::size_t i = 0; i < pair_count; ++i) {
    const std::uint8_t packed = reader.ReadU8();
    const std::size_t repeat =
      static_cast<std::size_t>((packed & kCountMask) >> kHighNibbleShift) + 1U;
    const int bit_length = static_cast<int>(packed & kLenMask) + 1;
    if (bit_length > kMaxSfBits) {
      throw std::runtime_error("Invalid Shannon-Fano bit length");
    }

    for (std::size_t r = 0; r < repeat; ++r) {
      lengths.push_back(bit_length);
    }
  }

  if (lengths.size() != expected_symbols) {
    throw std::runtime_error("Shannon-Fano tree symbol count mismatch");
  }

  // PKWARE APPNOTE 4.4.4 canonical Shannon-Fano assignment:
  // Sort by (length DESC, symbol DESC) and assign bit-reversed canonical codes.
  struct Entry {
    int symbol = 0;
    int length = 0;
  };

  std::vector<Entry> entries;
  entries.reserve(expected_symbols);
  for (std::size_t i = 0; i < expected_symbols; ++i) {
    entries.push_back({static_cast<int>(i), lengths[i]});
  }

  std::sort(
    entries.begin(),
    entries.end(),
    [](const Entry& lhs, const Entry& rhs) {
      if (lhs.length != rhs.length) {
        return lhs.length > rhs.length;
      }

      return lhs.symbol > rhs.symbol;
    }
  );

  ShannonFanoTree tree;
  tree.nodes.emplace_back();

  std::uint32_t code = 0;
  std::uint32_t code_increment = 0;
  int last_length = 0;

  for (const Entry& entry : entries) {
    code += code_increment;
    if (entry.length != last_length) {
      last_length = entry.length;
      code_increment = std::uint32_t{1} << (kMaxSfBits - last_length);
    }

    // PKWARE APPNOTE 4.4.4: codes are bit-reversed 16-bit values, so bit 15
    // is transmitted first and bit (16 - len) last.
    int node_idx = 0;
    for (int bit_pos = 0; bit_pos < entry.length; ++bit_pos) {
      const std::uint32_t bit = (code >> (kMaxSfBits - 1 - bit_pos)) & 1U;
      int next_idx = tree.nodes[static_cast<std::size_t>(node_idx)].child[bit];
      if (next_idx < 0) {
        next_idx = static_cast<int>(tree.nodes.size());
        tree.nodes[static_cast<std::size_t>(node_idx)].child[bit] = next_idx;
        tree.nodes.emplace_back();
      }

      node_idx = next_idx;
    }

    if (tree.nodes[static_cast<std::size_t>(node_idx)].symbol >= 0) {
      throw std::runtime_error("Duplicate Shannon-Fano leaf in Implode tree");
    }

    tree.nodes[static_cast<std::size_t>(node_idx)].symbol = entry.symbol;
  }

  return tree;
}

std::vector<std::uint8_t> DecompressImplode(
  std::span<const std::uint8_t> compressed,
  std::size_t uncompressed_size,
  std::uint16_t flags
) {
  BinaryReader header_reader(compressed);
  const bool has_literal_tree = (flags & kFlag3Trees) != 0U;
  const int low_distance_bits =
    (flags & kFlag8kDictionary) != 0U ? kDictBits8k : kDictBits4k;
  const int min_match = has_literal_tree ? kMinMatch3Trees : kMinMatch2Trees;

  ShannonFanoTree literal_tree;
  if (has_literal_tree) {
    literal_tree = ReadShannonFanoTree(header_reader, kLiteralSymbols);
  }

  const ShannonFanoTree length_tree =
    ReadShannonFanoTree(header_reader, kLengthSymbols);
  const ShannonFanoTree distance_tree =
    ReadShannonFanoTree(header_reader, kDistanceSymbols);

  BitReader bits(compressed.subspan(header_reader.Position()));
  std::vector<std::uint8_t> output;
  output.reserve(uncompressed_size);

  while (output.size() < uncompressed_size) {
    if (bits.ReadBits(1) == 1U) {
      const std::uint32_t literal =
        has_literal_tree ? static_cast<std::uint32_t>(literal_tree.Decode(bits))
                         : bits.ReadBits(kBitsPerByte);
      output.push_back(static_cast<std::uint8_t>(literal));
    } else {
      const std::uint32_t low_dist = bits.ReadBits(low_distance_bits);
      const auto high_dist =
        static_cast<std::uint32_t>(distance_tree.Decode(bits));
      const std::size_t distance =
        static_cast<std::size_t>((high_dist << low_distance_bits) | low_dist) +
        1U;

      auto length_code = static_cast<std::uint32_t>(length_tree.Decode(bits));
      if (length_code == kMaxShortLength) {
        length_code += bits.ReadBits(kExtraLengthBits);
      }

      const std::size_t length = static_cast<std::size_t>(length_code) +
                                 static_cast<std::size_t>(min_match);

      if (length > uncompressed_size - output.size()) {
        throw std::runtime_error("Implode match exceeds uncompressed size");
      }

      for (std::size_t i = 0; i < length; ++i) {
        if (distance > output.size()) {
          output.push_back(0);
        } else {
          output.push_back(output[output.size() - distance]);
        }
      }
    }
  }

  return output;
}

std::size_t FindEndOfCentralDir(std::span<const std::uint8_t> zip_data) {
  if (zip_data.size() < kEocdMinSize) {
    throw std::runtime_error("ZIP archive is too small");
  }

  const std::size_t max_search =
    std::min(zip_data.size() - kEocdMinSize, kEocdMaxComment);
  const std::size_t min_offset = zip_data.size() - kEocdMinSize - max_search;
  for (std::size_t offset = zip_data.size() - kEocdMinSize;; --offset) {
    BinaryReader reader(zip_data.subspan(offset, kEocdMinSize));
    if (reader.ReadU32Le() == kEndOfCentralDirSig) {
      return offset;
    }

    if (offset == min_offset) {
      break;
    }
  }

  throw std::runtime_error("ZIP end-of-central-directory record not found");
}

}  // namespace

std::uint32_t ComputeCrc32(std::span<const std::uint8_t> data) {
  static constexpr auto kTable = MakeCrcTable();
  std::uint32_t crc = kCrc32Init;
  for (const std::uint8_t byte : data) {
    crc = kTable[(crc ^ byte) & kByteMask] ^ (crc >> kBitsPerByte);
  }

  return crc ^ kCrc32Init;
}

std::vector<std::uint8_t> ExtractZipMember(
  std::span<const std::uint8_t> zip_data,
  std::string_view member_name
) {
  const std::size_t eocd_offset = FindEndOfCentralDir(zip_data);
  BinaryReader eocd(zip_data.subspan(eocd_offset));
  (void)eocd.ReadU32Le();
  eocd.Skip(kEocdSkipDiskFields);
  const std::uint16_t entry_count = eocd.ReadU16Le();
  const std::uint32_t cd_size = eocd.ReadU32Le();
  const std::uint32_t cd_offset = eocd.ReadU32Le();

  if (
    static_cast<std::size_t>(cd_offset) > zip_data.size() ||
    static_cast<std::size_t>(cd_size) >
      zip_data.size() - static_cast<std::size_t>(cd_offset)
  ) {
    throw std::runtime_error("ZIP central directory out of bounds");
  }

  BinaryReader cd(zip_data.subspan(cd_offset, cd_size));
  for (std::uint16_t i = 0; i < entry_count; ++i) {
    if (cd.ReadU32Le() != kCentralDirSig) {
      throw std::runtime_error("Invalid ZIP central directory signature");
    }

    cd.Skip(kCdSkipVersionFields);
    const std::uint16_t flags = cd.ReadU16Le();
    const std::uint16_t method = cd.ReadU16Le();
    cd.Skip(kCdSkipTimeFields);
    const std::uint32_t expected_crc = cd.ReadU32Le();
    const std::uint32_t comp_size = cd.ReadU32Le();
    const std::uint32_t uncomp_size = cd.ReadU32Le();
    const std::uint16_t name_len = cd.ReadU16Le();
    const std::uint16_t extra_len = cd.ReadU16Le();
    const std::uint16_t comment_len = cd.ReadU16Le();
    cd.Skip(kCdSkipAttrFields);
    const std::uint32_t local_offset = cd.ReadU32Le();
    const std::string name = cd.ReadAscii(name_len);
    cd.Skip(static_cast<std::size_t>(extra_len) + comment_len);

    if (name != member_name) {
      continue;
    }

    if (uncomp_size > kMaxUncompressedSize) {
      throw std::runtime_error("ZIP member exceeds maximum supported size");
    }

    BinaryReader local(zip_data);
    local.Seek(local_offset);
    if (local.ReadU32Le() != kLocalHeaderSig) {
      throw std::runtime_error("Invalid ZIP local file header signature");
    }

    local.Skip(kLocalSkipFixedFields);
    const std::uint16_t local_name_len = local.ReadU16Le();
    const std::uint16_t local_extra_len = local.ReadU16Le();
    local.Skip(static_cast<std::size_t>(local_name_len) + local_extra_len);

    const auto payload = local.ReadBytes(comp_size);
    std::vector<std::uint8_t> output;
    if (method == kMethodStored) {
      if (comp_size != uncomp_size) {
        throw std::runtime_error("Stored ZIP member size mismatch");
      }

      output.assign(payload.begin(), payload.end());
    } else if (method == kMethodImplode) {
      output = DecompressImplode(payload, uncomp_size, flags);
    } else {
      throw std::runtime_error(
        "Unsupported ZIP compression method: " + std::to_string(method)
      );
    }

    if (ComputeCrc32(output) != expected_crc) {
      throw std::runtime_error("ZIP member CRC-32 verification failed");
    }

    return output;
  }

  throw std::runtime_error("ZIP member not found: " + std::string(member_name));
}

}  // namespace kellogg::assets
