#ifndef KELLOGG_AUDIO_TFMX_MODULE_BUILDER_H_
#define KELLOGG_AUDIO_TFMX_MODULE_BUILDER_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/tfmx.h"

namespace kellogg::audio {

// Maximum embedded SFX slots addressable in a synthesized TFMX SFX module
// (subsong slots 0..30; slot 31 is reserved by libtfmxaudiodecoder).
inline constexpr std::size_t kMaxSyntheticSfxSlots = 31;

// Wraps a decoded TFMX bank's song and sample blobs in an in-memory TFHD
// container suitable for tfmxdec_init().
[[nodiscard]] std::vector<std::uint8_t> WrapMusicAsTfhd(
  const assets::TfmxBank& bank
);

// Synthesizes a valid in-memory TFHD module reusing the bank's macro table and
// sample data where subsong `i` triggers embedded SFX descriptor `i`.
[[nodiscard]] std::vector<std::uint8_t> BuildSfxModuleAsTfhd(
  const assets::TfmxBank& bank
);

}  // namespace kellogg::audio

#endif
