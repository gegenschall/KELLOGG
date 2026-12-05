#ifndef KELLOGG_ASSETS_BINARY_READER_H_
#define KELLOGG_ASSETS_BINARY_READER_H_

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>

namespace kellogg::assets {

class BinaryReader {
 public:
  explicit BinaryReader(std::span<const std::uint8_t> data) : data_(data) {}

  [[nodiscard]] std::size_t Size() const noexcept {
    return data_.size();
  }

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
    constexpr std::size_t kSize = 2;
    constexpr unsigned kShift = 8;
    EnsureAvailable(kSize);
    const std::uint16_t lo = data_[position_];
    const std::uint16_t hi = data_[position_ + 1];
    position_ += kSize;
    return static_cast<std::uint16_t>(lo | (hi << kShift));
  }

  std::uint16_t ReadU16Be() {
    constexpr std::size_t kSize = 2;
    constexpr unsigned kShift = 8;
    EnsureAvailable(kSize);
    const std::uint16_t hi = data_[position_];
    const std::uint16_t lo = data_[position_ + 1];
    position_ += kSize;
    return static_cast<std::uint16_t>((hi << kShift) | lo);
  }

  std::uint32_t ReadU32Le() {
    constexpr std::size_t kSize = 4;
    constexpr unsigned kShift8 = 8;
    constexpr unsigned kShift16 = 16;
    constexpr unsigned kShift24 = 24;
    EnsureAvailable(kSize);
    const std::uint32_t b0 = data_[position_];
    const std::uint32_t b1 = data_[position_ + 1];
    const std::uint32_t b2 = data_[position_ + 2];
    const std::uint32_t b3 = data_[position_ + 3];
    position_ += kSize;
    return b0 | (b1 << kShift8) | (b2 << kShift16) | (b3 << kShift24);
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
