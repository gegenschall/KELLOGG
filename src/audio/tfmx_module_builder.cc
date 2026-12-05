#include "audio/tfmx_module_builder.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "assets/tfmx.h"

namespace kellogg::audio {
namespace {

constexpr std::size_t kTfhdHeaderSize = 18;
constexpr std::size_t kAlignMask = 3U;
constexpr std::size_t kSubsongStartOffset = 0x100U;
constexpr std::size_t kSubsongEndOffset = 0x140U;
constexpr std::size_t kSubsongTempoOffset = 0x180U;
constexpr std::size_t kTrackstepPtrOffset = 0x1D0U;
constexpr std::size_t kPatternPtrOffset = 0x1D4U;
constexpr std::size_t kMacroPtrOffset = 0x1D8U;
constexpr std::uint8_t kNoteMask = 0x3FU;
constexpr std::uint8_t kChannelMask = 0x03U;
constexpr unsigned kVolumeShift = 4U;
constexpr std::uint8_t kPatternWaitOpcode = 0xF3U;
constexpr std::uint8_t kPatternWaitTicks = 0xFFU;
constexpr std::uint8_t kPatternEndOpcode = 0xF0U;
constexpr std::uint8_t kTrackEmptyHi = 0x80U;
constexpr std::uint8_t kTrackStopHi = 0xEFU;
constexpr std::uint8_t kTrackStopLo = 0xFEU;
constexpr int kTrackCount = 8;
constexpr int kTrackstepBytes = 16;
constexpr std::size_t kStepPairSize = 2U;
constexpr unsigned kShift8 = 8U;
constexpr unsigned kShift16 = 16U;
constexpr unsigned kShift24 = 24U;
constexpr std::uint8_t kByteMask = 0xFFU;

void PutBe16(
  std::vector<std::uint8_t>& buf,
  std::size_t offset,
  std::uint16_t value
) noexcept {
  buf[offset] = static_cast<std::uint8_t>((value >> kShift8) & kByteMask);
  buf[offset + 1U] = static_cast<std::uint8_t>(value & kByteMask);
}

void PutBe32(
  std::vector<std::uint8_t>& buf,
  std::size_t offset,
  std::uint32_t value
) noexcept {
  buf[offset] = static_cast<std::uint8_t>((value >> kShift24) & kByteMask);
  buf[offset + 1U] = static_cast<std::uint8_t>((value >> kShift16) & kByteMask);
  buf[offset + 2U] = static_cast<std::uint8_t>((value >> kShift8) & kByteMask);
  buf[offset + 3U] = static_cast<std::uint8_t>(value & kByteMask);
}

void PushBe32(std::vector<std::uint8_t>& buf, std::uint32_t value) {
  buf.push_back(static_cast<std::uint8_t>((value >> kShift24) & kByteMask));
  buf.push_back(static_cast<std::uint8_t>((value >> kShift16) & kByteMask));
  buf.push_back(static_cast<std::uint8_t>((value >> kShift8) & kByteMask));
  buf.push_back(static_cast<std::uint8_t>(value & kByteMask));
}

std::vector<std::uint8_t> WrapTfhd(
  std::span<const std::uint8_t> mdat,
  std::span<const std::int8_t> smpl
) {
  std::vector<std::uint8_t> out;
  out.reserve(kTfhdHeaderSize + mdat.size() + smpl.size());
  out.insert(out.end(), {'T', 'F', 'H', 'D'});
  PushBe32(out, static_cast<std::uint32_t>(kTfhdHeaderSize));
  out.push_back(0U);
  out.push_back(0U);
  PushBe32(out, static_cast<std::uint32_t>(mdat.size()));
  PushBe32(out, static_cast<std::uint32_t>(smpl.size()));
  out.insert(out.end(), mdat.begin(), mdat.end());

  const auto sample_bytes = std::as_bytes(smpl);
  for (const std::byte byte : sample_bytes) {
    out.push_back(std::to_integer<std::uint8_t>(byte));
  }

  return out;
}

}  // namespace

std::vector<std::uint8_t> WrapMusicAsTfhd(const assets::TfmxBank& bank) {
  return WrapTfhd(bank.song_data, bank.sample_data);
}

std::vector<std::uint8_t> BuildSfxModuleAsTfhd(const assets::TfmxBank& bank) {
  std::vector<std::uint8_t> mod(bank.song_data.begin(), bank.song_data.end());
  const std::size_t count =
    std::min(bank.sfx_entries.size(), kMaxSyntheticSfxSlots);

  while ((mod.size() & kAlignMask) != 0U) {
    mod.push_back(0U);
  }

  std::vector<std::uint32_t> pattern_offsets;
  pattern_offsets.reserve(count);

  for (std::size_t i = 0; i < count; ++i) {
    const assets::TfmxSfxEntry& sfx = bank.sfx_entries[i];
    pattern_offsets.push_back(static_cast<std::uint32_t>(mod.size()));
    mod.push_back(static_cast<std::uint8_t>(sfx.note & kNoteMask));
    mod.push_back(sfx.macro);
    mod.push_back(
      static_cast<std::uint8_t>(
        (sfx.volume << kVolumeShift) | (sfx.channel & kChannelMask)
      )
    );
    mod.push_back(static_cast<std::uint8_t>(sfx.detune));

    mod.push_back(kPatternWaitOpcode);
    mod.push_back(kPatternWaitTicks);
    mod.push_back(0U);
    mod.push_back(0U);

    mod.push_back(kPatternEndOpcode);
    mod.push_back(0U);
    mod.push_back(0U);
    mod.push_back(0U);
  }

  const auto pattern_table_off = static_cast<std::uint32_t>(mod.size());
  for (const std::uint32_t off : pattern_offsets) {
    PushBe32(mod, off);
  }

  const auto track_table_off = static_cast<std::uint32_t>(mod.size());
  for (std::size_t i = 0; i < count; ++i) {
    mod.push_back(static_cast<std::uint8_t>(i));
    mod.push_back(0U);

    for (int track = 1; track < kTrackCount; ++track) {
      mod.push_back(kTrackEmptyHi);
      mod.push_back(0U);
    }

    mod.push_back(kTrackStopHi);
    mod.push_back(kTrackStopLo);

    for (
      int byte_idx = static_cast<int>(kStepPairSize);
      byte_idx < kTrackstepBytes;
      ++byte_idx
    ) {
      mod.push_back(0U);
    }
  }

  for (std::size_t i = 0; i < assets::kTfmxSubsongSlots; ++i) {
    const std::size_t slot_off = i * kStepPairSize;
    if (i < count) {
      const auto first_step = static_cast<std::uint16_t>(i * kStepPairSize);
      PutBe16(mod, kSubsongStartOffset + slot_off, first_step);
      PutBe16(
        mod,
        kSubsongEndOffset + slot_off,
        static_cast<std::uint16_t>(first_step + 1U)
      );
      PutBe16(mod, kSubsongTempoOffset + slot_off, 1U);
    } else {
      PutBe16(mod, kSubsongStartOffset + slot_off, 0U);
      PutBe16(mod, kSubsongEndOffset + slot_off, 0U);
      PutBe16(mod, kSubsongTempoOffset + slot_off, 0U);
    }
  }

  PutBe32(mod, kTrackstepPtrOffset, track_table_off);
  PutBe32(mod, kPatternPtrOffset, pattern_table_off);
  PutBe32(mod, kMacroPtrOffset, bank.macro_table_offset);

  return WrapTfhd(mod, bank.sample_data);
}

}  // namespace kellogg::audio
