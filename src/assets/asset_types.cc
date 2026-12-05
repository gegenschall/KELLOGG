#include "assets/asset_types.h"

#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace kellogg::assets {
namespace {

constexpr std::string_view kBossSnakeStem = "W2L7";

constexpr std::array<CharacterAssetSpec, kCharacterCount> kCharacterSpecs = {{
  {
    .id = CharacterId::kTony,
    .display_name = "Tony",
    .palette_file = "TONY.PCC",
    .srb_file = "TONY.SRB",
    .cereal_prefix = "FROS",
    .cereal_srb_file = "FROSTIES.SRB",
  },
  {
    .id = CharacterId::kSmacks,
    .display_name = "Smacks",
    .palette_file = "SMACKS.PCC",
    .srb_file = "SMACKS.SRB",
    .cereal_prefix = "SMAC",
    .cereal_srb_file = "SMACKIES.SRB",
  },
  {
    .id = CharacterId::kToucan,
    .display_name = "Toucan Sam",
    .palette_file = "TOUCAN.PCC",
    .srb_file = "TOUCAN.SRB",
    .cereal_prefix = "LOOP",
    .cereal_srb_file = "LOOPS.SRB",
  },
  {
    .id = CharacterId::kCoco,
    .display_name = "Coco",
    .palette_file = "COCO.PCC",
    .srb_file = "COCO.SRB",
    .cereal_prefix = "COCO",
    .cereal_srb_file = "COCOPOPS.SRB",
  },
}};

constexpr std::array<WorldAssetSpec, kWorldCount> kWorldSpecs = {{
  {
    .id = WorldId::kWorld1,
    .display_name = "World 1 (Nature)",
    .palette_file = "W1.PCC",
    .tileset_file = "W1.ICO",
    .animated_tileset_file = "W1ANI.ICO",
  },
  {
    .id = WorldId::kWorld2,
    .display_name = "World 2 (Jungle)",
    .palette_file = "W2.PCC",
    .tileset_file = "W2.ICO",
    .animated_tileset_file = "W2ANI.ICO",
  },
  {
    .id = WorldId::kWorld3,
    .display_name = "World 3 (Castle)",
    .palette_file = "W3.PCC",
    .tileset_file = "W3.ICO",
    .animated_tileset_file = "W3ANI.ICO",
  },
}};

constexpr std::array<AudioBankSpec, kAudioBankCount> kAudioBankSpecs = {{
  {
    .id = AudioBankId::kTitel,
    .stem = "TITEL",
    .tfx_file = "TITEL.TFX",
    .sam_file = "TITEL.SAM",
  },
  {
    .id = AudioBankId::kTitel2,
    .stem = "TITEL2",
    .tfx_file = "TITEL2.TFX",
    .sam_file = "TITEL2.SAM",
  },
  {
    .id = AudioBankId::kOngame2,
    .stem = "ONGAME2",
    .tfx_file = "ONGAME2.TFX",
    .sam_file = "ONGAME2.SAM",
  },
}};

bool AsciiEqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) {
    return false;
  }

  for (std::size_t i = 0; i < a.size(); ++i) {
    const auto ca = std::toupper(static_cast<unsigned char>(a[i]));
    const auto cb = std::toupper(static_cast<unsigned char>(b[i]));
    if (ca != cb) {
      return false;
    }
  }

  return true;
}

}  // namespace

const CharacterAssetSpec& CharacterSpec(CharacterId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  if (index < kCharacterSpecs.size()) {
    return kCharacterSpecs[index];
  }

  return kCharacterSpecs[0];
}

const WorldAssetSpec& WorldSpec(WorldId id) noexcept {
  const auto raw = static_cast<std::size_t>(id);
  if (raw >= 1U && raw <= kWorldSpecs.size()) {
    return kWorldSpecs[raw - 1U];
  }

  return kWorldSpecs[0];
}

const AudioBankSpec& AudioSpec(AudioBankId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  if (index < kAudioBankSpecs.size()) {
    return kAudioBankSpecs[index];
  }

  return kAudioBankSpecs[0];
}

std::string CharacterCerealTilesetFile(CharacterId character, WorldId world) {
  const auto& c = CharacterSpec(character);
  const auto& w = WorldSpec(world);
  return std::string(c.cereal_prefix) + "_W" +
         std::to_string(static_cast<unsigned>(w.id)) + ".ICO";
}

std::optional<WorldId> TryWorldFromStem(std::string_view stem) noexcept {
  if (stem.size() < 2U) {
    return std::nullopt;
  }

  if (stem[0] != 'W' && stem[0] != 'w') {
    return std::nullopt;
  }

  switch (stem[1]) {
    case '1':
      return WorldId::kWorld1;
    case '2':
      return WorldId::kWorld2;
    case '3':
      return WorldId::kWorld3;
    default:
      return std::nullopt;
  }
}

bool LevelUsesBossSnake(std::string_view stem) noexcept {
  return AsciiEqualsIgnoreCase(stem, kBossSnakeStem);
}

}  // namespace kellogg::assets
