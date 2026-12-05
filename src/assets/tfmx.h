#ifndef KELLOGG_ASSETS_TFMX_H_
#define KELLOGG_ASSETS_TFMX_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kellogg::assets {

inline constexpr std::size_t kTfmxSubsongSlots = 32;
inline constexpr std::size_t kTfmxMinHeaderSize = 0x200;

struct TfmxSfxEntry {
  std::uint8_t note = 0;
  std::uint8_t macro = 0;
  std::uint8_t volume = 0;
  std::uint8_t channel = 0;
  std::int8_t detune = 0;
  std::uint8_t priority = 0;
  std::uint16_t duration = 0;
};

struct TfmxBank {
  std::array<std::uint16_t, kTfmxSubsongSlots> subsong_start{};
  std::array<std::uint16_t, kTfmxSubsongSlots> subsong_end{};
  std::array<std::uint16_t, kTfmxSubsongSlots> subsong_tempo{};
  std::uint32_t trackstep_offset = 0;
  std::uint32_t pattern_table_offset = 0;
  std::uint32_t macro_table_offset = 0;
  std::vector<TfmxSfxEntry> sfx_entries;
  std::vector<std::uint8_t> song_data;
  std::vector<std::int8_t> sample_data;
};

[[nodiscard]] TfmxBank DecodeTfmx(
  std::span<const std::uint8_t> tfx_data,
  std::span<const std::uint8_t> sam_data
);

}  // namespace kellogg::assets

#endif
