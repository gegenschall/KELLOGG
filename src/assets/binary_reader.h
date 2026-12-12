#ifndef KELLOGG_ASSETS_BINARY_READER_H_
#define KELLOGG_ASSETS_BINARY_READER_H_

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <span>
#include <stdexcept>
#include <string>

namespace kellogg::assets {

class BinaryReader {
 public:
  explicit BinaryReader(std::span<const std::uint8_t> data) : data_(data) {}

  [[nodiscard]] std::size_t Position() const noexcept {
    return position_;
  }

  [[nodiscard]] std::size_t Remaining() const noexcept {
    return data_.size() - position_;
  }

  void Seek(std::size_t offset) {
    if (offset > data_.size()) {
      throw std::runtime_error(
        std::format(
          "BinaryReader seek out of bounds (offset {}, size {})",
          offset,
          data_.size()
        )
      );
    }

    position_ = offset;
  }

  void Skip(std::size_t count) {
    EnsureAvailable(count);
    position_ += count;
  }

  std::uint8_t ReadU8() {
    EnsureAvailable(1);
    return data_[position_++];
  }

  std::int8_t ReadI8() {
    return static_cast<std::int8_t>(ReadU8());
  }

  std::uint16_t ReadU16Le() {
    return ReadInt<std::uint16_t, std::endian::little>();
  }

  std::uint16_t ReadU16Be() {
    return ReadInt<std::uint16_t, std::endian::big>();
  }

  std::uint32_t ReadU32Le() {
    return ReadInt<std::uint32_t, std::endian::little>();
  }

  std::span<const std::uint8_t> ReadBytes(std::size_t count) {
    EnsureAvailable(count);
    const auto slice = data_.subspan(position_, count);
    position_ += count;
    return slice;
  }

  std::string ReadAscii(std::size_t count) {
    const auto slice = ReadBytes(count);
    return {
      reinterpret_cast<const char*>(slice.data()),
      slice.size(),
    };
  }

 private:
  template <std::unsigned_integral T, std::endian Order>
  T ReadInt() {
    EnsureAvailable(sizeof(T));
    T value{};
    std::memcpy(&value, data_.data() + position_, sizeof(T));
    position_ += sizeof(T);
    if constexpr (std::endian::native != Order) {
      value = std::byteswap(value);
    }

    return value;
  }

  void EnsureAvailable(std::size_t count) const {
    if (count > Remaining()) {
      throw std::runtime_error(
        std::format(
          "Unexpected end of binary data at offset {} (needed {}, remaining "
          "{})",
          position_,
          count,
          Remaining()
        )
      );
    }
  }

  std::span<const std::uint8_t> data_;
  std::size_t position_ = 0;
};

}  // namespace kellogg::assets

#endif
