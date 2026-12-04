#ifndef KELLOGG_ASSETS_ZIP_IMPLODE_H_
#define KELLOGG_ASSETS_ZIP_IMPLODE_H_

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace kellogg::assets {

[[nodiscard]] std::uint32_t ComputeCrc32(std::span<const std::uint8_t> data);

[[nodiscard]] std::vector<std::uint8_t> ExtractZipMember(
  std::span<const std::uint8_t> zip_data,
  std::string_view member_name
);

}  // namespace kellogg::assets

#endif
