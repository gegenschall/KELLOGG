#include "assets/floppy_archive.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "assets/binary_reader.h"
#include "assets/zip_implode.h"

namespace kellogg::assets {
namespace {

constexpr std::size_t kMaxArchiveFileBytes = 8U * 1024U * 1024U;
constexpr std::size_t kPreNameFieldBytes = 255;
constexpr std::string_view kPreMemberName = "PCKELL.PRE";
constexpr std::string_view kGameDataPrefix = "GAMEDATA\\";
constexpr std::string_view kBobExtension = ".BOB";
constexpr std::string_view kSrbExtension = ".SRB";

}  // namespace

FloppyArchive::FloppyArchive(
  std::unordered_map<std::string, std::vector<std::uint8_t>> files
)
    : files_(std::move(files)) {}

std::filesystem::path FloppyArchive::ResolvePath(
  const std::filesystem::path& data_dir_or_file
) {
  if (std::filesystem::is_regular_file(data_dir_or_file)) {
    return data_dir_or_file;
  }

  return data_dir_or_file / "PCKELL.SET";
}

FloppyArchive FloppyArchive::LoadFromFile(
  const std::filesystem::path& pckell_set
) {
  std::ifstream stream(pckell_set, std::ios::binary | std::ios::ate);
  if (!stream) {
    throw std::runtime_error(
      "Failed to open floppy archive: " + pckell_set.string()
    );
  }

  const auto end_pos = stream.tellg();
  if (end_pos < 0) {
    throw std::runtime_error(
      "Failed to determine size of floppy archive: " + pckell_set.string()
    );
  }

  const auto file_size = static_cast<std::size_t>(end_pos);
  if (file_size > kMaxArchiveFileBytes) {
    throw std::runtime_error("Floppy archive exceeds maximum allowed size");
  }

  std::vector<std::uint8_t> bytes(file_size);
  stream.seekg(0, std::ios::beg);
  if (
    file_size > 0 && !stream.read(
                       reinterpret_cast<char*>(bytes.data()),
                       static_cast<std::streamsize>(file_size)
                     )
  ) {
    throw std::runtime_error(
      "Failed to read floppy archive: " + pckell_set.string()
    );
  }

  return LoadFromMemory(bytes);
}

FloppyArchive FloppyArchive::LoadFromMemory(
  std::span<const std::uint8_t> zip_data
) {
  const std::vector<std::uint8_t> pre_bytes =
    ExtractZipMember(zip_data, kPreMemberName);

  BinaryReader reader(pre_bytes);
  std::unordered_map<std::string, std::vector<std::uint8_t>> files;

  while (reader.Remaining() > 0) {
    const std::uint8_t name_len = reader.ReadU8();
    const auto raw_name = reader.ReadBytes(kPreNameFieldBytes);
    const std::string name = NormalizeName(
      std::string_view(reinterpret_cast<const char*>(raw_name.data()), name_len)
    );
    const std::uint32_t payload_size = reader.ReadU32Le();
    const auto payload = reader.ReadBytes(payload_size);
    if (name.empty()) {
      throw std::runtime_error("Empty filename in PCKELL.PRE");
    }

    if (!files
          .try_emplace(
            name,
            std::vector<std::uint8_t>(payload.begin(), payload.end())
          )
          .second) {
      throw std::runtime_error("Duplicate asset after normalization: " + name);
    }
  }

  return FloppyArchive(std::move(files));
}

bool FloppyArchive::Contains(std::string_view name) const {
  return files_.contains(NormalizeName(name));
}

std::span<const std::uint8_t> FloppyArchive::Require(
  std::string_view name
) const {
  const std::string normalized = NormalizeName(name);
  const auto it = files_.find(normalized);
  if (it == files_.end()) {
    throw std::runtime_error("Asset not found in PCKELL.SET: " + normalized);
  }

  return it->second;
}

std::vector<std::string> FloppyArchive::ListNames() const {
  std::vector<std::string> names;
  names.reserve(files_.size());
  for (const auto& [name, data] : files_) {
    names.push_back(name);
  }

  std::sort(names.begin(), names.end());
  return names;
}

std::string FloppyArchive::NormalizeName(std::string_view name) {
  std::string out;
  out.reserve(name.size());
  for (const char ch : name) {
    const auto uch = static_cast<unsigned char>(ch);
    out.push_back(static_cast<char>(std::toupper(uch)));
  }

  if (out.starts_with(kGameDataPrefix)) {
    out.erase(0, kGameDataPrefix.size());
  }

  if (out.ends_with(kBobExtension)) {
    out.replace(
      out.size() - kBobExtension.size(),
      kBobExtension.size(),
      kSrbExtension
    );
  }

  return out;
}

}  // namespace kellogg::assets
