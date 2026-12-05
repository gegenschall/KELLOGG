#include "presentation/text_encoding.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace kellogg::presentation {
namespace {

constexpr std::uint8_t kUtf8LeadC3 = 0xC3U;

constexpr std::uint8_t kCp437UpperAUmlaut = 0x8EU;
constexpr std::uint8_t kCp437UpperOUmlaut = 0x99U;
constexpr std::uint8_t kCp437UpperUUmlaut = 0x9AU;

constexpr std::uint8_t kUtf8UpperAUmlaut = 0x84U;
constexpr std::uint8_t kUtf8LowerAUmlaut = 0xA4U;
constexpr std::uint8_t kUtf8UpperOUmlaut = 0x96U;
constexpr std::uint8_t kUtf8LowerOUmlaut = 0xB6U;
constexpr std::uint8_t kUtf8UpperUUmlaut = 0x9CU;
constexpr std::uint8_t kUtf8LowerUUmlaut = 0xBCU;
constexpr std::uint8_t kUtf8SharpS = 0x9FU;

}  // namespace

std::uint8_t NextNormalizedChar(
  std::string_view text,
  std::size_t& pos
) noexcept {
  const auto byte = static_cast<std::uint8_t>(text[pos]);
  ++pos;

  if (byte == kUtf8LeadC3 && pos < text.size()) {
    const auto trail = static_cast<std::uint8_t>(text[pos]);
    switch (trail) {
      case kUtf8UpperAUmlaut:
      case kUtf8LowerAUmlaut:
        ++pos;
        return kCp437LowerAUmlaut;
      case kUtf8UpperOUmlaut:
      case kUtf8LowerOUmlaut:
        ++pos;
        return kCp437LowerOUmlaut;
      case kUtf8UpperUUmlaut:
      case kUtf8LowerUUmlaut:
        ++pos;
        return kCp437LowerUUmlaut;
      case kUtf8SharpS:
        ++pos;
        return kCp437SharpS;
      default:
        break;
    }
  }

  if (
    byte >= static_cast<std::uint8_t>('a') &&
    byte <= static_cast<std::uint8_t>('z')
  ) {
    return static_cast<std::uint8_t>(byte - ('a' - 'A'));
  }

  if (byte == kCp437UpperAUmlaut) {
    return kCp437LowerAUmlaut;
  }

  if (byte == kCp437UpperOUmlaut) {
    return kCp437LowerOUmlaut;
  }

  if (byte == kCp437UpperUUmlaut) {
    return kCp437LowerUUmlaut;
  }

  return byte;
}

int CountNormalizedChars(std::string_view text) noexcept {
  int count = 0;
  std::size_t pos = 0;
  while (pos < text.size()) {
    (void)NextNormalizedChar(text, pos);
    ++count;
  }

  return count;
}

}  // namespace kellogg::presentation
