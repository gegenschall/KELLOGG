#include "game/game_strings.h"

#include <array>
#include <string_view>

namespace kellogg::game {
namespace {

static_assert(
  std::string_view("Ä") == "\xC3\x84",
  "Source files must be compiled with UTF-8 execution charset"
);

// Exact 1994 verbatim Manual pages & Y coordinates from START.EXE
// FUN_1008_2ab5.
constexpr std::array<PositionedLine, 12> kManualPage1De = {{
  {40, "STEUERUNG JOYSTICK:"},
  {48, "MIT DEM JOYSTICK STEUERST DU DIE"},
  {56, "FIGUR NACH LINKS UND RECHTS. MIT"},
  {64, "DEM ERSTEN KNOPF KANN DIE FIGUR"},
  {72, "SPRINGEN, MIT JOYSTICK UNTEN"},
  {80, "KANN SICH DIE FIGUR DUCKEN."},
  {88, "MIT DEM ZWEITEN KNOPF AKTIVIERST"},
  {96, "DU DIE FÄHIGKEITEN DER FIGUREN..."},
  {106, "TONY:    RENNEN"},
  {114, "SMACKS:  WASSERBLASEN"},
  {122, "COCO:    HANGELN UND KLETTERN"},
  {130, "TOUCAN:  FLIEGEN"},
}};

constexpr std::array<PositionedLine, 12> kManualPage2De = {{
  {41, "STEUERUNG TASTATUR:"},
  {49, "MIT DEN PFEILTASTEN LINKS-RECHTS"},
  {57, "BEWEGST DU DIE SPIELFIGUR IN DIE"},
  {65, "JEWEILIGE RICHTUNG. MIT PFEIL-"},
  {73, "TASTE OBEN ODER LEERTASTE KANN"},
  {81, "DIE FIGUR SPRINGEN, MIT PFEIL-"},
  {89, "TASTE NACH UNTEN KANN SICH DIE"},
  {97, "FIGUR DUCKEN."},
  {106, "MIT DER ALT-TASTE WERDEN DIE"},
  {114, "SPEZIELLEN FÄHIGKEITEN DER"},
  {122, "FIGUREN WIE VORHER ERKLÄRT"},
  {130, "AKTIVIERT."},
}};

constexpr std::array<PositionedLine, 11> kManualPage3De = {{
  {43, "SPEZIELLE FÄHIGKEITEN WERDEN"},
  {51, "MEISTENS AKTIVIERT, INDEM MAN"},
  {59, "DEN JOYSTICK IN EINE RICHTUNG"},
  {67, "DRÜCKT, ZUM BEISPIEL:"},
  {75, "RENNEN:   LINKS/RECHTS UND KNOPF"},
  {83, "KLETTERN: OBEN/UNTEN UND KNOPF"},
  {91, "FLIEGEN:  SPRINGEN UND KNOPF"},
  {102, "IM FOLGENDEN ABSCHNITT WERDEN"},
  {110, "SPIELELEMENTE ERKLÄRT, INDEM"},
  {118, "MAN DIE FRAGEZEICHEN BERÜHRT."},
  {126, "NUN VIEL SPAß BEIM SPIELEN!"},
}};

// Exact 1994 2-column rolling credits from START.EXE FUN_1008_1e67.
constexpr std::array<PositionedLine, 1> kCredit1De = {{
  {175, "           FREEGAMES #3           "},
}};
constexpr std::array<PositionedLine, 2> kCredit2De = {{
  {170, "         AGENTUR  MICHAEL CONRAD  "},
  {180, "                  UND LEO BURNETT "},
}};
constexpr std::array<PositionedLine, 3> kCredit3De = {{
  {165, "    REALISATION   RAUSER          "},
  {175, "                  ADVERTAINMENT   "},
  {185, "                  GMBH  REUTLINGEN"},
}};
constexpr std::array<PositionedLine, 1> kCredit4De = {{
  {175, "  PRODUZIERT VON  FACTOR 5        "},
}};
constexpr std::array<PositionedLine, 2> kCredit5De = {{
  {170, "     PC-PROGRAMM  M. WIEDERWACH   "},
  {180, "                  MARC KAMRADT    "},
}};
constexpr std::array<PositionedLine, 3> kCredit6De = {{
  {165, " ANIMATIONEN UND                  "},
  {175, "  ILLUSTRATIONEN  HARTWIG         "},
  {185, "                  NIEDERGASSEL    "},
}};
constexpr std::array<PositionedLine, 2> kCredit7De = {{
  {170, "          GRAFIK  S. STEINBERG    "},
  {180, "                  DETLEV HASTIK   "},
}};
constexpr std::array<PositionedLine, 2> kCredit8De = {{
  {170, "SOUNDEFFEKTE UND                  "},
  {180, "           MUSIK  RUDI STEMBER    "},
}};
constexpr std::array<PositionedLine, 3> kCredit9De = {{
  {165, "     LEVELDESIGN  A. LIEBESKIND   "},
  {175, "                  T. POTTKÄMPER   "},
  {185, "                  S. KARL         "},
}};
constexpr std::array<PositionedLine, 2> kCredit10De = {{
  {170, "  PROJEKTLEITUNG                  "},
  {180, "      UND DESIGN  TEUT WEIDEMANN  "},
}};
constexpr std::array<PositionedLine, 2> kCredit11De = {{
  {170, "PROJEKTÜBERWACHUNG                "},
  {180, "                 JULIAN EGGEBRECHT"},
}};
constexpr std::array<PositionedLine, 2> kCredit12De = {{
  {170, "  VERANTWORTLICH                  "},
  {180, "     BEI KELLOGG  UWE DITTMAR     "},
}};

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

  .highscores_header = "   NAME      SCORE  ITEMS LEV",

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

  .freeware_notice = {{
    {40, "DIESES SPIEL IST INNERHALB"},
    {48, "DEUTSCHLANDS FREI KOPIERBAR."},
    {56, "GIB ES DEINEN FREUNDEN!"},
    {68, "KOMMERZIELLE VERWERTUNG NUR MIT"},
    {76, "GENEHMIGUNG DER KELLOGG"},
    {84, "(DEUTSCHLAND) GMBH, BREMEN."},
    {96, "TONY, SMACKS, COCO UND"},
    {104, "TOUCAN SAM SIND EINGETRAGENE"},
    {112, "WARENZEICHEN DER"},
    {120, "KELLOGG COMPANY, USA"},
    {128, "FÜR FRAGEN: HOTLINE 07121-930983"},
  }},

  .rolling_credits =
    {
      kCredit1De,
      kCredit2De,
      kCredit3De,
      kCredit4De,
      kCredit5De,
      kCredit6De,
      kCredit7De,
      kCredit8De,
      kCredit9De,
      kCredit10De,
      kCredit11De,
      kCredit12De,
    },

  .manual_pages =
    {
      kManualPage1De,
      kManualPage2De,
      kManualPage3De,
    },

  .cheat_enabled_banner = "CHEAT-MODE AKTIV",
  .extra_lives_banner = "6 LEBEN AKTIV",
  .pause_banner = "PAUSE",
  .time_out_banner = "TIME OUT",
  .switch_character_prompt = "FIGUR WÄHLEN",
  .chocos_button_next = "- BUTTON WEITER -",
  .chocos_button_end = "- BUTTON ENDE -",

  // START.EXE Code1 (1000:07e7..089b) and Data6:0x0010 (22 level names).
  .cheat_level_select_title = "WILLKOMMEN IM KELLOGGS CHEAT-MODE",
  .cheat_level_select_prompt_line1 = "BENUTZE DIE PFEILTASTEN, UM EINEN",
  .cheat_level_select_prompt_line2 = "ANDEREN LEVEL ZU WÄHLEN.",
  .cheat_level_select_hint = "LEERTASTE: START - ESC: ZURÜCK",
  .cheat_level_names =
    {
      "ANLEITUNGSLEVEL",
      "NATURLEVEL 1",
      "NATURLEVEL 2",
      "NATURLEVEL 3",
      "NATURLEVEL 4",
      "NATURLEVEL 5",
      "NATURLEVEL 6",
      "KROKODIL",
      "JUNGELLEVEL 1",
      "JUNGELLEVEL 2",
      "JUNGELLEVEL 3",
      "JUNGELLEVEL 4",
      "JUNGELLEVEL 5",
      "JUNGELLEVEL 6",
      "SCHLANGE",
      "BURGLEVEL 1",
      "BURGLEVEL 2",
      "BURGLEVEL 3",
      "BURGLEVEL 4",
      "BURGLEVEL 5",
      "BURGLEVEL 6",
      "ENDGEGNER",
    },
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
