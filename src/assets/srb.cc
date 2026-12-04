#include "assets/srb.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::size_t kDevPathHeaderSize = 256;
constexpr std::uint16_t kMaxSpriteDimension = 1024;
constexpr std::uint8_t kMaxOpaqueIndex = 127;

}  // namespace

SpriteSheet DecodeSrb(std::span<const std::uint8_t> data) {
  BinaryReader reader(data);
  reader.Skip(kDevPathHeaderSize);
  const std::uint16_t expected_total_frames = reader.ReadU16Le();

  SpriteSheet sheet;
  sheet.frames.reserve(expected_total_frames);

  while (reader.Remaining() > 0) {
    const std::uint16_t id = reader.ReadU16Le();
    const std::uint16_t origin_x = reader.ReadU16Le();
    const std::uint16_t origin_y = reader.ReadU16Le();
    const std::uint16_t width = reader.ReadU16Le();
    const std::uint16_t height = reader.ReadU16Le();
    const std::uint8_t mirror_flag = reader.ReadU8();
    const std::uint8_t transparent_color = reader.ReadU8();
    const std::uint8_t reserved = reader.ReadU8();

    if (
      width == 0 || height == 0 || width > kMaxSpriteDimension ||
      height > kMaxSpriteDimension
    ) {
      throw std::runtime_error("Invalid SRB sprite frame dimensions");
    }
    if (mirror_flag > 1U || reserved != 0U) {
      throw std::runtime_error("Unexpected SRB frame flags");
    }

    const std::size_t pixel_count =
      static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    const auto raw_pixels = reader.ReadBytes(pixel_count);

    SpriteFrame frame;
    frame.id = id;
    frame.origin_x = origin_x;
    frame.origin_y = origin_y;
    frame.width = width;
    frame.height = height;
    frame.pixels.resize(pixel_count);

    for (std::size_t i = 0; i < pixel_count; ++i) {
      const std::uint8_t value = raw_pixels[i];
      if (value == transparent_color) {
        frame.pixels[i] = kTransparentPixel;
      } else {
        if (value > kMaxOpaqueIndex) {
          throw std::runtime_error("SRB opaque pixel exceeds 0..127 range");
        }
        frame.pixels[i] = value;
      }
    }

    if (mirror_flag == 1U) {
      SpriteFrame mirrored;
      mirrored.id = static_cast<std::uint16_t>(id + kMirrorIdOffset);
      mirrored.origin_x = origin_x;
      mirrored.origin_y = origin_y;
      mirrored.width = width;
      mirrored.height = height;
      mirrored.pixels.resize(pixel_count);
      for (std::size_t y = 0; y < height; ++y) {
        const std::size_t row = y * static_cast<std::size_t>(width);
        for (std::size_t x = 0; x < width; ++x) {
          mirrored.pixels[row + x] =
            frame.pixels[row + (static_cast<std::size_t>(width) - 1U - x)];
        }
      }
      sheet.frames.push_back(std::move(frame));
      sheet.frames.push_back(std::move(mirrored));
    } else {
      sheet.frames.push_back(std::move(frame));
    }
  }

  if (sheet.frames.size() != expected_total_frames) {
    throw std::runtime_error("SRB decoded frame count mismatch");
  }

  return sheet;
}

}  // namespace kellogg::assets
