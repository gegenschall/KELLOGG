#include "assets/tfmx.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::string_view kTfmxMagic = "TFMX-SONG ";
constexpr std::size_t kSubsongStartOffset = 0x100;
constexpr std::size_t kSubsongEndOffset = 0x140;
constexpr std::size_t kSubsongTempoOffset = 0x180;
constexpr std::size_t kPcPointersOffset = 0x1D0;
constexpr std::size_t kSfxTableOffset = 0x200;
constexpr std::size_t kSfxEntrySize = 8;
constexpr std::size_t kTableAlignMask = 3U;
constexpr std::uint8_t kChannelMask = 0x0FU;
constexpr unsigned kVolumeShift = 4U;

}  // namespace

TfmxBank DecodeTfmx(
  std::span<const std::uint8_t> tfx_data,
  std::span<const std::uint8_t> sam_data
) {
  if (tfx_data.size() < kTfmxMinHeaderSize) {
    throw std::runtime_error("TFX data smaller than 512-byte header");
  }

  BinaryReader reader(tfx_data);
  if (reader.ReadAscii(kTfmxMagic.size()) != kTfmxMagic) {
    throw std::runtime_error("Invalid TFX magic (expected 'TFMX-SONG ')");
  }

  TfmxBank bank;
  reader.Seek(kSubsongStartOffset);
  for (std::size_t i = 0; i < kTfmxSubsongSlots; ++i) {
    bank.subsong_start[i] = reader.ReadU16Be();
  }

  reader.Seek(kSubsongEndOffset);
  for (std::size_t i = 0; i < kTfmxSubsongSlots; ++i) {
    bank.subsong_end[i] = reader.ReadU16Be();
  }

  reader.Seek(kSubsongTempoOffset);
  for (std::size_t i = 0; i < kTfmxSubsongSlots; ++i) {
    bank.subsong_tempo[i] = reader.ReadU16Be();
  }

  // PC hybrid TFMX quirk: section pointers at 0x1D0..0x1DB are little-endian.
  reader.Seek(kPcPointersOffset);
  bank.trackstep_offset = reader.ReadU32Le();
  bank.pattern_table_offset = reader.ReadU32Le();
  bank.macro_table_offset = reader.ReadU32Le();

  if (
    bank.trackstep_offset < kSfxTableOffset ||
    bank.trackstep_offset > bank.pattern_table_offset ||
    bank.pattern_table_offset >= bank.macro_table_offset ||
    bank.macro_table_offset > tfx_data.size() ||
    ((bank.trackstep_offset - kSfxTableOffset) % kSfxEntrySize) != 0U ||
    (bank.pattern_table_offset & kTableAlignMask) != 0U ||
    (bank.macro_table_offset & kTableAlignMask) != 0U
  ) {
    throw std::runtime_error("Invalid TFX section offsets");
  }

  for (std::size_t i = 0; i < kTfmxSubsongSlots; ++i) {
    if (bank.subsong_start[i] > bank.subsong_end[i]) {
      throw std::runtime_error("Invalid TFX subsong start/end range");
    }
  }

  const std::size_t sfx_count =
    (bank.trackstep_offset - kSfxTableOffset) / kSfxEntrySize;
  bank.sfx_entries.reserve(sfx_count);
  reader.Seek(kSfxTableOffset);
  for (std::size_t i = 0; i < sfx_count; ++i) {
    const std::uint8_t note = reader.ReadU8();
    const std::uint8_t macro = reader.ReadU8();
    const std::uint8_t vol_ch = reader.ReadU8();
    const std::int8_t detune = reader.ReadI8();
    (void)reader.ReadU8();  // constant 0x03 marker
    const std::uint8_t priority = reader.ReadU8();
    const std::uint16_t duration = reader.ReadU16Be();
    bank.sfx_entries.push_back(
      {
        note,
        macro,
        static_cast<std::uint8_t>(vol_ch >> kVolumeShift),
        static_cast<std::uint8_t>(vol_ch & kChannelMask),
        detune,
        priority,
        duration,
      }
    );
  }

  bank.song_data.assign(tfx_data.begin(), tfx_data.end());
  bank.sample_data.resize(sam_data.size());
  for (std::size_t i = 0; i < sam_data.size(); ++i) {
    bank.sample_data[i] = static_cast<std::int8_t>(sam_data[i]);
  }

  return bank;
}

}  // namespace kellogg::assets
