#include "assets/pcc.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "assets/binary_reader.h"

namespace kellogg::assets {
namespace {

constexpr std::size_t kPcxHeaderSize = 128;
constexpr std::size_t kPcxPaletteBytes = kPaletteSize * 3U;
constexpr std::size_t kPcxPaletteBlockSize = kPcxPaletteBytes + 1U;
constexpr std::uint8_t kPcxManufacturer = 0x0AU;
constexpr std::uint8_t kPcxVersion5 = 5U;
constexpr std::uint8_t kPcxRleEncoding = 1U;
constexpr std::uint8_t kPcxBitsPerPixel = 8U;
constexpr std::uint8_t kPcxPlanes = 1U;
constexpr std::uint8_t kPcxPaletteMarker = 0x0CU;
constexpr std::size_t kPcxPlanesOffset = 65;
constexpr std::size_t kPcxBytesPerLineOffset = 66;
constexpr std::uint8_t kPcxRleFlag = 0xC0U;
constexpr std::uint8_t kPcxRleCountMask = 0x3FU;
constexpr int kMaxPccDimension = 1024;

constexpr unsigned kVga6Shift = 2U;
constexpr int kVga6Max = 63;
constexpr int kRgb8Max = 255;

constexpr std::size_t kBandSize = 16;
constexpr std::size_t kCharBand0 = 0;
constexpr std::size_t kAntsBand = 16;
constexpr std::size_t kWorldBand = 32;
constexpr std::size_t kCharBand1 = 48;
constexpr std::size_t kChocosBand = 64;
constexpr std::size_t kCharBand2 = 80;
constexpr std::size_t kGamebarBand = 96;
constexpr std::size_t kHighlightBand = 112;
constexpr std::size_t kHighlightCount = 15;
constexpr std::size_t kWhiteIndex = 127;
constexpr std::size_t kUpperHalfStart = 128;
constexpr std::size_t kUnderwaterEnd = 192;

constexpr int kWaterRedMul = 2;
constexpr int kWaterRedDiv = 7;
constexpr int kWaterGreenMul = 2;
constexpr int kWaterGreenDiv = 5;
constexpr int kWaterBlueBias = 40;
constexpr int kWaterBlueMul = 2;
constexpr int kWaterBlueDiv = 3;

std::size_t ValidatePccHeaderAndPaletteOffset(
  std::span<const std::uint8_t> data,
  BinaryReader& reader
) {
  if (data.size() < kPcxHeaderSize + kPcxPaletteBlockSize) {
    throw std::runtime_error("PCC data too small for PCX v5 header + palette");
  }

  const std::uint8_t manufacturer = reader.ReadU8();
  const std::uint8_t version = reader.ReadU8();
  const std::uint8_t encoding = reader.ReadU8();
  const std::uint8_t bpp = reader.ReadU8();

  if (
    manufacturer != kPcxManufacturer || version != kPcxVersion5 ||
    encoding != kPcxRleEncoding || bpp != kPcxBitsPerPixel
  ) {
    throw std::runtime_error("Unsupported PCC/PCX header");
  }

  const std::size_t palette_marker_offset = data.size() - kPcxPaletteBlockSize;
  if (data[palette_marker_offset] != kPcxPaletteMarker) {
    throw std::runtime_error("Missing 0x0C VGA palette marker in PCC");
  }

  return palette_marker_offset;
}

VgaPalette6 ReadPccPalette6At(
  BinaryReader& reader,
  std::size_t palette_marker_offset
) {
  reader.Seek(palette_marker_offset + 1U);
  VgaPalette6 palette6{};
  for (std::size_t i = 0; i < kPaletteSize; ++i) {
    const std::uint8_t r = reader.ReadU8() >> kVga6Shift;
    const std::uint8_t g = reader.ReadU8() >> kVga6Shift;
    const std::uint8_t b = reader.ReadU8() >> kVga6Shift;
    palette6[i] = {r, g, b};
  }

  return palette6;
}

}  // namespace

RgbColor Vga6ToRgb8(VgaColor6 color) noexcept {
  const auto scale = [](std::uint8_t channel) -> std::uint8_t {
    return static_cast<std::uint8_t>(
      (static_cast<int>(channel) * kRgb8Max) / kVga6Max
    );
  };
  return {scale(color.r), scale(color.g), scale(color.b)};
}

Palette Vga6PaletteToRgb8(const VgaPalette6& palette6) noexcept {
  Palette out{};
  std::ranges::transform(palette6, out.begin(), Vga6ToRgb8);
  return out;
}

PccImage DecodePcc(std::span<const std::uint8_t> data) {
  BinaryReader reader(data);
  const std::size_t palette_marker_offset =
    ValidatePccHeaderAndPaletteOffset(data, reader);
  const std::uint16_t xmin = reader.ReadU16Le();
  const std::uint16_t ymin = reader.ReadU16Le();
  const std::uint16_t xmax = reader.ReadU16Le();
  const std::uint16_t ymax = reader.ReadU16Le();

  if (xmax < xmin || ymax < ymin) {
    throw std::runtime_error("Invalid PCC image bounds");
  }

  reader.Seek(kPcxPlanesOffset);
  const std::uint8_t planes = reader.ReadU8();
  reader.Seek(kPcxBytesPerLineOffset);
  const std::uint16_t bytes_per_line = reader.ReadU16Le();

  if (planes != kPcxPlanes) {
    throw std::runtime_error("Expected 1-plane 8-bit PCC image");
  }

  const int width = static_cast<int>(xmax - xmin) + 1;
  const int height = static_cast<int>(ymax - ymin) + 1;
  if (
    width > kMaxPccDimension || height > kMaxPccDimension ||
    bytes_per_line < static_cast<std::uint16_t>(width)
  ) {
    throw std::runtime_error("Invalid PCC dimensions or bytes_per_line");
  }

  const std::size_t encoded_bytes = palette_marker_offset - kPcxHeaderSize;
  const std::size_t required_scanline_bytes =
    static_cast<std::size_t>(bytes_per_line) * static_cast<std::size_t>(height);
  const std::size_t min_encoded_bytes =
    (required_scanline_bytes + kPcxRleCountMask - 1U) / kPcxRleCountMask;
  if (encoded_bytes < min_encoded_bytes) {
    throw std::runtime_error(
      "PCC RLE stream too short for declared dimensions"
    );
  }

  PccImage image;
  image.width = width;
  image.height = height;
  image.pixels.resize(
    static_cast<std::size_t>(width) * static_cast<std::size_t>(height)
  );

  reader.Seek(kPcxHeaderSize);
  std::vector<std::uint8_t> scanline(bytes_per_line);
  for (int y = 0; y < height; ++y) {
    std::size_t x = 0;
    while (x < bytes_per_line) {
      if (reader.Position() >= palette_marker_offset) {
        throw std::runtime_error("Truncated PCC RLE pixel stream");
      }

      const std::uint8_t byte = reader.ReadU8();
      if ((byte & kPcxRleFlag) == kPcxRleFlag) {
        const std::size_t count = byte & kPcxRleCountMask;
        if (reader.Position() >= palette_marker_offset) {
          throw std::runtime_error("Truncated PCC RLE run value");
        }

        const std::uint8_t value = reader.ReadU8();
        if (x + count > bytes_per_line) {
          throw std::runtime_error("PCC RLE run exceeds scanline width");
        }

        std::fill_n(
          scanline.begin() + static_cast<std::ptrdiff_t>(x),
          count,
          value
        );
        x += count;
      } else {
        scanline[x++] = byte;
      }
    }

    const std::size_t row_dst =
      static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
    std::copy_n(
      scanline.begin(),
      static_cast<std::size_t>(width),
      image.pixels.begin() + static_cast<std::ptrdiff_t>(row_dst)
    );
  }

  image.palette6 = ReadPccPalette6At(reader, palette_marker_offset);
  image.palette = Vga6PaletteToRgb8(image.palette6);
  return image;
}

VgaPalette6 DecodePccPalette6(std::span<const std::uint8_t> data) {
  BinaryReader reader(data);
  const std::size_t palette_marker_offset =
    ValidatePccHeaderAndPaletteOffset(data, reader);
  return ReadPccPalette6At(reader, palette_marker_offset);
}

PccImage StitchPccQuadrants(
  std::span<const PccImage, kPccQuadrantCount> quadrants
) {
  constexpr int kQuadrantGridSide = 2;
  constexpr std::size_t kQuadrantGridSideU = 2U;

  const int quad_w = quadrants[0].width;
  const int quad_h = quadrants[0].height;
  if (quad_w <= 0 || quad_h <= 0) {
    throw std::runtime_error("Cannot stitch empty PCC quadrant");
  }

  for (const PccImage& part : quadrants) {
    if (part.width != quad_w || part.height != quad_h) {
      throw std::runtime_error("PCC quadrant dimensions do not match");
    }
  }

  PccImage out;
  out.width = quad_w * kQuadrantGridSide;
  out.height = quad_h * kQuadrantGridSide;
  out.palette6 = quadrants[0].palette6;
  out.palette = quadrants[0].palette;
  out.pixels.assign(
    static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height),
    0
  );

  for (std::size_t i = 0; i < quadrants.size(); ++i) {
    const int dst_x = (i % kQuadrantGridSideU == 1U) ? quad_w : 0;
    const int dst_y = (i >= kQuadrantGridSideU) ? quad_h : 0;
    const PccImage& src = quadrants[i];
    for (int row = 0; row < quad_h; ++row) {
      const std::size_t src_off =
        static_cast<std::size_t>(row) * static_cast<std::size_t>(quad_w);
      const std::size_t dst_off = static_cast<std::size_t>(dst_y + row) *
                                    static_cast<std::size_t>(out.width) +
                                  static_cast<std::size_t>(dst_x);
      std::copy_n(
        src.pixels.begin() + static_cast<std::ptrdiff_t>(src_off),
        quad_w,
        out.pixels.begin() + static_cast<std::ptrdiff_t>(dst_off)
      );
    }
  }

  return out;
}

VgaPalette6 BuildGameplayPalette6(
  const GameplayPaletteSources& sources
) noexcept {
  VgaPalette6 pal{};

  auto copy_band = [&](
                     std::size_t dst,
                     const VgaPalette6& src,
                     std::size_t src_start,
                     std::size_t count
                   ) {
    std::copy_n(
      src.begin() + static_cast<std::ptrdiff_t>(src_start),
      count,
      pal.begin() + static_cast<std::ptrdiff_t>(dst)
    );
  };

  copy_band(kCharBand0, sources.character, kCharBand0, kBandSize);
  copy_band(kAntsBand, sources.ants, kAntsBand, kBandSize);
  copy_band(kWorldBand, sources.world, kWorldBand, kBandSize);
  copy_band(kCharBand1, sources.character, kCharBand1, kBandSize);
  copy_band(kChocosBand, sources.chocos, kChocosBand, kBandSize);
  copy_band(kCharBand2, sources.character, kCharBand2, kBandSize);
  copy_band(kGamebarBand, sources.gamebar, kGamebarBand, kBandSize);
  copy_band(kHighlightBand, sources.character, kCharBand0, kHighlightCount);
  pal[kWhiteIndex] = {kVga6Max, kVga6Max, kVga6Max};

  for (std::size_t i = kUpperHalfStart; i < kPaletteSize; ++i) {
    const VgaColor6 base = pal[i - kUpperHalfStart];
    if (i < kUnderwaterEnd) {
      const int r = std::clamp(
        (static_cast<int>(base.r) * kWaterRedMul) / kWaterRedDiv,
        0,
        kVga6Max
      );
      const int g = std::clamp(
        (static_cast<int>(base.g) * kWaterGreenMul) / kWaterGreenDiv,
        0,
        kVga6Max
      );
      const int b = std::clamp(
        ((static_cast<int>(base.b) - kWaterBlueBias) * kWaterBlueMul) /
            kWaterBlueDiv +
          kWaterBlueBias,
        0,
        kVga6Max
      );
      pal[i] = {
        static_cast<std::uint8_t>(r),
        static_cast<std::uint8_t>(g),
        static_cast<std::uint8_t>(b),
      };
    } else {
      pal[i] = base;
    }
  }

  return pal;
}

}  // namespace kellogg::assets
