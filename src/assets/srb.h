#ifndef KELLOGG_ASSETS_SRB_H_
#define KELLOGG_ASSETS_SRB_H_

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

struct SpriteSheet {
  std::vector<SpriteFrame> frames;
};

[[nodiscard]] SpriteSheet DecodeSrb(std::span<const std::uint8_t> data);

}  // namespace kellogg::assets

#endif
