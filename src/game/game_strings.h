#ifndef KELLOGG_GAME_GAME_STRINGS_H_
#define KELLOGG_GAME_GAME_STRINGS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace kellogg::game {

enum class Locale : std::uint8_t {
  kGerman = 0,
};

inline constexpr std::size_t kMainMenuItemCount = 5;
inline constexpr std::size_t kNoticeLineCount = 11;
inline constexpr std::size_t kRollingCreditCount = 12;
inline constexpr std::size_t kManualPageCount = 3;
inline constexpr std::size_t kSoundTestMusicCount = 14;
inline constexpr std::size_t kCheatLevelCount = 22;

struct PositionedLine {
  int y = 0;
  std::string_view text;
};

struct GameStrings {
  std::array<std::string_view, kMainMenuItemCount> main_menu_items;
  std::string_view options_music_on;
  std::string_view options_music_off;
  std::string_view options_sfx_on;
  std::string_view options_sfx_off;
  std::string_view options_exit;

  std::string_view highscores_header;

  std::string_view sound_test_stop_music;
  std::string_view sound_test_fx_prefix;
  std::string_view sound_test_exit;
  std::array<std::string_view, kSoundTestMusicCount> sound_test_tracks;

  std::array<PositionedLine, kNoticeLineCount> freeware_notice;
  std::array<std::span<const PositionedLine>, kRollingCreditCount>
    rolling_credits;
  std::array<std::span<const PositionedLine>, kManualPageCount> manual_pages;

  std::string_view cheat_enabled_banner;
  std::string_view extra_lives_banner;
  std::string_view pause_banner;
  std::string_view time_out_banner;
  std::string_view switch_character_prompt;
  std::string_view chocos_button_next;
  std::string_view chocos_button_end;

  std::string_view cheat_level_select_title;
  std::string_view cheat_level_select_prompt_line1;
  std::string_view cheat_level_select_prompt_line2;
  std::string_view cheat_level_select_hint;
  std::array<std::string_view, kCheatLevelCount> cheat_level_names;
};

[[nodiscard]] const GameStrings& Strings(
  Locale locale = Locale::kGerman
) noexcept;

}  // namespace kellogg::game

#endif
