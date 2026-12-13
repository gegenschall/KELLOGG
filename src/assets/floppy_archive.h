#ifndef KELLOGG_ASSETS_FLOPPY_ARCHIVE_H_
#define KELLOGG_ASSETS_FLOPPY_ARCHIVE_H_

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace kellogg::assets {

// Constructs a filesystem path from UTF-8 bytes so non-ASCII characters (e.g.
// German umlauts in Windows user profiles) are preserved across platforms.
[[nodiscard]] std::filesystem::path PathFromUtf8(std::string_view utf8);

// Formats a filesystem path as UTF-8 for error messages and logs.
[[nodiscard]] std::string PathToUtf8(const std::filesystem::path& path);

class FloppyArchive {
 public:
  [[nodiscard]] static std::filesystem::path ResolvePath(
    const std::filesystem::path& data_dir_or_file
  );
  [[nodiscard]] static std::filesystem::path FindDefaultDataDir(
    std::span<const std::filesystem::path> candidate_dirs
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

  // Decodes a named member, prefixing any thrown error with the filename.
  template <typename DecodeFn>
  [[nodiscard]] auto Decode(std::string_view name, DecodeFn&& decode) const {
    try {
      return decode(Require(name));
    } catch (const std::exception& error) {
      throw std::runtime_error(std::format("{}: {}", name, error.what()));
    }
  }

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
