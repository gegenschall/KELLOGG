#include "assets/srb.h"

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::size_t kDevPathHeaderSize = 256;
constexpr std::uint16_t kMaxSpriteDimension = 1024;
constexpr std::uint8_t kMaxOpaqueIndex = 127;

SpriteFrame MirrorHorizontally(const SpriteFrame& frame) {
  SpriteFrame mirrored = frame;
  mirrored.id = static_cast<std::uint16_t>(frame.id + kMirrorIdOffset);
  const auto width = static_cast<std::size_t>(frame.width);
  for (std::size_t y = 0; y < frame.height; ++y) {
    const std::size_t row = y * width;
    for (std::size_t x = 0; x < width; ++x) {
      mirrored.pixels[row + x] = frame.pixels[row + (width - 1U - x)];
    }
  }

  return mirrored;
}

}  // namespace

SpriteSheet::SpriteSheet(std::vector<SpriteFrame> frames)
    : frames_(std::move(frames)) {
  id_index_.fill(kNoFrame);
  for (std::size_t i = 0; i < frames_.size(); ++i) {
    const std::uint16_t id = frames_[i].id;
    if (id < kIdTableSize && id_index_[id] == kNoFrame) {
      id_index_[id] = static_cast<std::int16_t>(i);
    }
  }
}

const SpriteFrame* SpriteSheet::Find(std::uint16_t sprite_id) const noexcept {
  if (sprite_id >= kIdTableSize) {
    return nullptr;
  }

  const std::int16_t index = id_index_[sprite_id];
  if (index < 0 || static_cast<std::size_t>(index) >= frames_.size()) {
    return nullptr;
  }

  return &frames_[static_cast<std::size_t>(index)];
}

SpriteSheet DecodeSrb(std::span<const std::uint8_t> data) {
  BinaryReader reader(data);
  reader.Skip(kDevPathHeaderSize);
  const std::uint16_t expected_total_frames = reader.ReadU16Le();

  std::vector<SpriteFrame> frames;
  frames.reserve(expected_total_frames);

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
      SpriteFrame mirrored = MirrorHorizontally(frame);
      frames.push_back(std::move(frame));
      frames.push_back(std::move(mirrored));
    } else {
      frames.push_back(std::move(frame));
    }
  }

  if (frames.size() != expected_total_frames) {
    throw std::runtime_error("SRB decoded frame count mismatch");
  }

  return SpriteSheet(std::move(frames));
}

SpriteSheet MergeSpriteSheets(std::span<const SpriteSheet> sheets) {
  std::size_t total_frames = 0;
  for (const SpriteSheet& sheet : sheets) {
    total_frames += sheet.Frames().size();
  }

  std::vector<SpriteFrame> merged;
  merged.reserve(total_frames);
  std::unordered_set<std::uint16_t> seen_ids;
  seen_ids.reserve(total_frames);

  for (const SpriteSheet& sheet : sheets) {
    for (const SpriteFrame& frame : sheet.Frames()) {
      if (!seen_ids.insert(frame.id).second) {
        throw std::runtime_error(
          std::format(
            "Duplicate sprite ID 0x{:03X} when merging sprite sheets",
            frame.id
          )
        );
      }

      merged.push_back(frame);
    }
  }

  return SpriteSheet(std::move(merged));
}

}  // namespace kellogg::assets
