#ifndef KELLOGG_ASSETS_TEXT_ENCODING_H_
#define KELLOGG_ASSETS_TEXT_ENCODING_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace kellogg::assets {

inline constexpr std::uint8_t kCp437LowerAUmlaut = 0x84U;
inline constexpr std::uint8_t kCp437LowerOUmlaut = 0x94U;
inline constexpr std::uint8_t kCp437LowerUUmlaut = 0x81U;
inline constexpr std::uint8_t kCp437SharpS = 0xE1U;

// Converts a CP437 byte sequence (with German umlauts/ß) to UTF-8.
[[nodiscard]] std::string Cp437ToUtf8(std::span<const std::uint8_t> bytes);

// Decodes one character from UTF-8 or CP437, advancing `pos`.
// Normalizes ASCII letters to uppercase and German umlauts/ß to CP437 codes.
[[nodiscard]] std::uint8_t NextNormalizedChar(
  std::string_view text,
  std::size_t& pos
) noexcept;

[[nodiscard]] int CountNormalizedChars(std::string_view text) noexcept;

}  // namespace kellogg::assets

#endif
