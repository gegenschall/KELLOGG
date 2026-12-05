#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>

#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/level.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"

namespace {

constexpr std::uint8_t kTargetCount = 7;

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(
  const std::uint8_t* data,
  std::size_t size
) {
  if (size < 2U) {
    return 0;
  }

  const std::uint8_t selector = data[0] % kTargetCount;
  const std::span<const std::uint8_t> payload(data + 1, size - 1U);

  try {
    switch (selector) {
      case 0:
        (void)kellogg::assets::DecodePcc(payload);
        break;
      case 1:
        (void)kellogg::assets::DecodeSrb(payload);
        break;
      case 2:
        (void)kellogg::assets::DecodeIco(payload);
        break;
      case 3:
        (void)kellogg::assets::DecodeMap(payload);
        break;
      case 4: {
        if (payload.size() >= 4U) {
          const auto w = static_cast<std::uint16_t>(
            payload[0] | (static_cast<std::uint16_t>(payload[1]) << 8U)
          );
          const auto h = static_cast<std::uint16_t>(
            payload[2] | (static_cast<std::uint16_t>(payload[3]) << 8U)
          );
          (void)kellogg::assets::DecodeArea(payload.subspan(4), w, h);
        }
        break;
      }
      case 5: {
        const std::size_t split = payload.size() / 2U;
        (void)kellogg::assets::DecodeTfmx(
          payload.subspan(0, split),
          payload.subspan(split)
        );
        break;
      }
      case 6:
        (void)kellogg::assets::FloppyArchive::LoadFromMemory(payload);
        break;
      default:
        break;
    }
  } catch (const std::exception&) {
    // Expected for malformed fuzz inputs.
  }

  return 0;
}
