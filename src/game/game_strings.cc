#include "game/game_strings.h"

#include <array>
#include <string_view>

namespace kellogg::game {
namespace {

constexpr std::array<std::string_view, 12> kManualPage1De = {
  "STEUERUNG JOYSTICK:",
  "MIT DEM JOYSTICK STEUERST DU",
  "DIE FIGUR NACH LINKS UND RECHTS.",
  "MIT DEM ERSTEN KNOPF KANN DIE",
  "FIGUR SPRINGEN, MIT JOYSTICK",
  "UNTEN KANN SICH DIE FIGUR DUCKEN.",
  "MIT DEM ZWEITEN KNOPF AKTIVIERST",
  "DU DIE FÄHIGKEITEN DER FIGUREN...",
  "TONY:    RENNEN",
  "SMACKS:  WASSERBLASEN",
  "COCO:    HANGELN UND KLETTERN",
  "TOUCAN:  FLIEGEN",
};

constexpr std::array<std::string_view, 11> kManualPage2De = {
  "STEUERUNG TASTATUR:",
  "MIT DEN PFEILTASTEN LINKS-RECHTS",
  "BEWEGST DU DIE SPIELFIGUR IN DIE",
  "JEWEILIGE RICHTUNG. MIT PFEIL-",
  "TASTE OBEN ODER LEERTASTE KANN",
  "DIE FIGUR SPRINGEN, MIT PFEIL-",
  "TASTE NACH UNTEN KANN SICH DIE",
  "FIGUR DUCKEN.",
  "MIT DER ALT-TASTE WERDEN DIE",
  "SPEZIELLEN FÄHIGKEITEN DER",
  "FIGUREN WIE VORHER ERKLÄRT AKTIVIERT.",
};

constexpr std::array<std::string_view, 11> kManualPage3De = {
  "SPEZIELLE FÄHIGKEITEN WERDEN",
  "MEISTENS AKTIVIERT, INDEM MAN",
  "DEN JOYSTICK IN EINE RICHTUNG",
  "DRÜCKT, ZUM BEISPIEL:",
  "RENNEN:   LINKS/RECHTS UND KNOPF",
  "KLETTERN: OBEN/UNTEN UND KNOPF",
  "FLIEGEN:  SPRINGEN UND KNOPF",
  "IM FOLGENDEN ABSCHNITT WERDEN",
  "SPIELELEMENTE ERKLÄRT, INDEM",
  "MAN DIE FRAGEZEICHEN BERÜHRT.",
  "NUN VIEL SPAß BEIM SPIELEN!",
};

constexpr GameStrings kGermanStrings{
  .main_menu_items =
    {
      "HIGHSCORES",
      "ANLEITUNG",
      "OPTIONEN",
      "START",
      "QUIT",
    },
  .options_music_on = "MUSIK EIN",
  .options_music_off = "MUSIK AUS",
  .options_sfx_on = "EFFEKTE EIN",
  .options_sfx_off = "EFFEKTE AUS",
  .options_exit = "EXIT",

  .highscores_title = "HIGHSCORES",
  .highscores_header = "  NAME      SCORE  ITEMS LEV",

  .sound_test_title = "SOUND TEST",
  .sound_test_stop_music = "STOP MUSIK",
  .sound_test_fx_prefix = "FX ",
  .sound_test_exit = "EXIT",
  .sound_test_tracks =
    {
      "URWALD 1",
      "URWALD 2",
      "TONY",
      "GAME OVER",
      "NATUR1",
      "NATUR2",
      "BURG1",
      "BURG2",
      "ENDGEGNER",
      "ENDGEGNER 2",
      "SCORE",
      "SMACKS",
      "TOUCAN-SAM",
      "COCO",
    },

  .freeware_notice =
    {
      "DIESES SPIEL IST INNERHALB",
      "DEUTSCHLANDS FREI KOPIERBAR.",
      "GIB ES DEINEN FREUNDEN!",
      "KOMMERZIELLE VERWERTUNG NUR MIT",
      "GENEHMIGUNG DER KELLOGG",
      "(DEUTSCHLAND) GMBH, BREMEN.",
      "TONY, SMACKS, COCO UND",
      "TOUCAN SAM SIND EINGETRAGENE",
      "WARENZEICHEN DER",
      "KELLOGG COMPANY, USA",
      "FÜR FRAGEN: HOTLINE 07121-930983",
    },

  .rolling_credits = {{
    {"", "FREEGAMES #3", ""},
    {"AGENTUR", "MICHAEL CONRAD", "UND LEO BURNETT"},
    {"REALISATION", "RAUSER ADVERTAINMENT", "GMBH REUTLINGEN"},
    {"PRODUZIERT VON", "FACTOR 5", ""},
    {"PC-PROGRAMM", "M. WIEDERWACH", "MARC KAMRADT"},
    {"ANIMATIONEN UND", "ILLUSTRATIONEN", "HARTWIG NIEDERGASSEL"},
    {"GRAFIK", "S. STEINBERG", "DETLEV HASTIK"},
    {"SOUNDEFFEKTE UND", "MUSIK", "RUDI STEMBER"},
    {"LEVELDESIGN", "A. LIEBESKIND", "T. POTTKÄMPER / S. KARL"},
    {"PROJEKTLEITUNG", "UND DESIGN", "TEUT WEIDEMANN"},
    {"PROJEKTÜBERWACHUNG", "JULIAN EGGEBRECHT", ""},
    {"VERANTWORTLICH", "BEI KELLOGG", "UWE DITTMAR"},
  }},

  .manual_pages =
    {
      kManualPage1De,
      kManualPage2De,
      kManualPage3De,
    },

  .cheat_enabled_banner = "CHEAT-MODE AKTIV",
  .extra_lives_banner = "6 LEBEN AKTIV",
  .press_key_hint = "- TASTE DRÜCKEN -",
  .overworld_hint = "LINKS/RECHTS: LEVEL   SPACE: START",
  .level_preview_hint = "PFEILE: KAMERA   ESC: ZURÜCK",
};

}  // namespace

const GameStrings& Strings(Locale locale) noexcept {
  switch (locale) {
    case Locale::kGerman:
      return kGermanStrings;
  }

  return kGermanStrings;
}

}  // namespace kellogg::game
