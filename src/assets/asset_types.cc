#include "assets/asset_types.h"

#include <array>
#include <cstddef>

namespace kellogg::assets {
namespace {

constexpr std::array<CharacterAssetSpec, kCharacterCount> kCharacterSpecs = {{
  {
    .display_name = "Tony",
    .palette_file = "TONY.PCC",
    .srb_file = "TONY.SRB",
    .cereal_prefix = "FROS",
    .cereal_srb_file = "FROSTIES.SRB",
  },
  {
    .display_name = "Smacks",
    .palette_file = "SMACKS.PCC",
    .srb_file = "SMACKS.SRB",
    .cereal_prefix = "SMAC",
    .cereal_srb_file = "SMACKIES.SRB",
  },
  {
    .display_name = "Toucan Sam",
    .palette_file = "TOUCAN.PCC",
    .srb_file = "TOUCAN.SRB",
    .cereal_prefix = "LOOP",
    .cereal_srb_file = "LOOPS.SRB",
  },
  {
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

}  // namespace kellogg::assets
