#ifndef KELLOGG_ASSETS_FLOPPY_ARCHIVE_H_
#define KELLOGG_ASSETS_FLOPPY_ARCHIVE_H_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace kellogg::assets {

class FloppyArchive {
 public:
  [[nodiscard]] static std::filesystem::path ResolvePath(
    const std::filesystem::path& data_dir_or_file
  );
  static FloppyArchive LoadFromFile(const std::filesystem::path& pckell_set);
  static FloppyArchive LoadFromMemory(std::span<const std::uint8_t> zip_data);

  [[nodiscard]] std::size_t FileCount() const noexcept {
    return files_.size();
  }

  [[nodiscard]] bool Contains(std::string_view name) const;
  [[nodiscard]] std::span<const std::uint8_t> Require(
    std::string_view name
  ) const;
  [[nodiscard]] std::vector<std::string> ListNames() const;

 private:
  explicit FloppyArchive(
    std::unordered_map<std::string, std::vector<std::uint8_t>> files
  );

  static std::string NormalizeName(std::string_view name);

  std::unordered_map<std::string, std::vector<std::uint8_t>> files_;
};

}  // namespace kellogg::assets

#endif
