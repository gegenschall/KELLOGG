#ifndef KELLOGG_ASSETS_ASSET_LOADERS_H_
#define KELLOGG_ASSETS_ASSET_LOADERS_H_

#include <exception>
#include <format>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "assets/floppy_archive.h"
#include "assets/ico.h"
#include "assets/pcc.h"
#include "assets/srb.h"
#include "assets/tfmx.h"

namespace kellogg::assets {

// Decodes a named member from the floppy archive, prefixing any thrown error
// with the asset filename for actionable diagnostics.
template <typename DecodeFn>
[[nodiscard]] auto DecodeAsset(
  const FloppyArchive& archive,
  std::string_view name,
  DecodeFn&& decode
) {
  try {
    return decode(archive.Require(name));
  } catch (const std::exception& error) {
    throw std::runtime_error(std::format("{}: {}", name, error.what()));
  }
}

[[nodiscard]] inline PccImage LoadPcc(
  const FloppyArchive& archive,
  std::string_view name
) {
  return DecodeAsset(archive, name, DecodePcc);
}

[[nodiscard]] inline VgaPalette6 LoadPccPalette6(
  const FloppyArchive& archive,
  std::string_view name
) {
  return DecodeAsset(archive, name, DecodePccPalette6);
}

[[nodiscard]] inline SpriteSheet LoadSrb(
  const FloppyArchive& archive,
  std::string_view name
) {
  return DecodeAsset(archive, name, DecodeSrb);
}

[[nodiscard]] inline std::vector<Tile> LoadIco(
  const FloppyArchive& archive,
  std::string_view name
) {
  return DecodeAsset(archive, name, DecodeIco);
}

[[nodiscard]] inline TfmxBank LoadTfmx(
  const FloppyArchive& archive,
  std::string_view tfx_file,
  std::string_view sam_file
) {
  try {
    return DecodeTfmx(archive.Require(tfx_file), archive.Require(sam_file));
  } catch (const std::exception& error) {
    throw std::runtime_error(
      std::format("{}/{}: {}", tfx_file, sam_file, error.what())
    );
  }
}

}  // namespace kellogg::assets

#endif
