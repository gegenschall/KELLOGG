#ifndef KELLOGG_ASSETS_CHOCOS_DIALOGS_H_
#define KELLOGG_ASSETS_CHOCOS_DIALOGS_H_

#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>

namespace kellogg::assets {

inline constexpr int kChocosTriggersPerLevel = 32;

using ChocosDialogMap = std::unordered_map<int, std::string>;

[[nodiscard]] constexpr int ChocosDialogId(
  int level_number,
  std::uint8_t trigger_id
) noexcept {
  return level_number * kChocosTriggersPerLevel + static_cast<int>(trigger_id) -
         1;
}

// Extracts Chocos '?' hint dialogs from START.EXE Data6 (0x0304..ENDE),
// converting CP437 German characters to UTF-8.
[[nodiscard]] ChocosDialogMap DecodeChocosDialogsFromStartExe(
  std::span<const std::uint8_t> exe_bytes
);

}  // namespace kellogg::assets

#endif
