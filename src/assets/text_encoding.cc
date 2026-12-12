#include "assets/text_encoding.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace kellogg::assets {
namespace {

struct Cp437Mapping {
  std::uint8_t cp437;
  std::uint8_t normalized_cp437;
  std::string_view utf8;
};

constexpr std::uint8_t kCp437UpperAUmlaut = 0x8EU;
constexpr std::uint8_t kCp437UpperOUmlaut = 0x99U;
constexpr std::uint8_t kCp437UpperUUmlaut = 0x9AU;

// Single bidirectional table for all CP437 German characters used by START.EXE.
constexpr std::array<Cp437Mapping, 7> kGermanCp437Table = {{
  {kCp437LowerAUmlaut, kCp437LowerAUmlaut, "\xC3\xA4"},  // ä
  {kCp437UpperAUmlaut, kCp437LowerAUmlaut, "\xC3\x84"},  // Ä
  {kCp437LowerOUmlaut, kCp437LowerOUmlaut, "\xC3\xB6"},  // ö
  {kCp437UpperOUmlaut, kCp437LowerOUmlaut, "\xC3\x96"},  // Ö
  {kCp437LowerUUmlaut, kCp437LowerUUmlaut, "\xC3\xBC"},  // ü
  {kCp437UpperUUmlaut, kCp437LowerUUmlaut, "\xC3\x9C"},  // Ü
  {kCp437SharpS, kCp437SharpS, "\xC3\x9F"},              // ß
}};

}  // namespace

std::string Cp437ToUtf8(std::span<const std::uint8_t> bytes) {
  std::string out;
  out.reserve(bytes.size());
  for (const std::uint8_t ch : bytes) {
    if (
      const auto it =
        std::ranges::find(kGermanCp437Table, ch, &Cp437Mapping::cp437);
      it != kGermanCp437Table.end()
    ) {
      out += it->utf8;
    } else {
      out.push_back(static_cast<char>(ch));
    }
  }

  return out;
}

std::uint8_t NextNormalizedChar(
  std::string_view text,
  std::size_t& pos
) noexcept {
  const std::string_view tail = text.substr(pos);
  if (
    const auto it = std::ranges::find_if(
      kGermanCp437Table,
      [tail](const Cp437Mapping& entry) noexcept {
        return tail.starts_with(entry.utf8);
      }
    );
    it != kGermanCp437Table.end()
  ) {
    pos += it->utf8.size();
    return it->normalized_cp437;
  }

  const auto byte = static_cast<std::uint8_t>(text[pos]);
  ++pos;

  if (
    byte >= static_cast<std::uint8_t>('a') &&
    byte <= static_cast<std::uint8_t>('z')
  ) {
    return static_cast<std::uint8_t>(byte - ('a' - 'A'));
  }

  if (
    const auto it =
      std::ranges::find(kGermanCp437Table, byte, &Cp437Mapping::cp437);
    it != kGermanCp437Table.end()
  ) {
    return it->normalized_cp437;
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

}  // namespace kellogg::assets
