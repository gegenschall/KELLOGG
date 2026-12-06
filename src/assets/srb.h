#ifndef KELLOGG_ASSETS_SRB_H_
#define KELLOGG_ASSETS_SRB_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kellogg::assets {

inline constexpr std::uint8_t kTransparentPixel = 0xFFU;
inline constexpr std::uint16_t kMirrorIdOffset = 50;

struct SpriteFrame {
  std::uint16_t id = 0;
  std::uint16_t origin_x = 0;
  std::uint16_t origin_y = 0;
  std::uint16_t width = 0;
  std::uint16_t height = 0;
  // Row-major palette indices (0..127), or kTransparentPixel (0xFF).
  std::vector<std::uint8_t> pixels;
};

// Immutable set of decoded sprite frames with O(1) lookup by sprite ID.
class SpriteSheet {
 public:
  static constexpr std::size_t kIdTableSize = 1024;

  SpriteSheet() = default;
  explicit SpriteSheet(std::vector<SpriteFrame> frames);

  [[nodiscard]] const std::vector<SpriteFrame>& Frames() const noexcept {
    return frames_;
  }

  [[nodiscard]] const SpriteFrame* Find(std::uint16_t sprite_id) const noexcept;

 private:
  static constexpr std::int16_t kNoFrame = -1;

  static constexpr std::array<std::int16_t, kIdTableSize>
  MakeEmptyIndex() noexcept {
    std::array<std::int16_t, kIdTableSize> table{};
    table.fill(kNoFrame);
    return table;
  }

  std::vector<SpriteFrame> frames_;
  std::array<std::int16_t, kIdTableSize> id_index_ = MakeEmptyIndex();
};

[[nodiscard]] SpriteSheet DecodeSrb(std::span<const std::uint8_t> data);
[[nodiscard]] SpriteSheet MergeSpriteSheets(
  std::span<const SpriteSheet> sheets
);

}  // namespace kellogg::assets

#endif
