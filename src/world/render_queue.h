#ifndef KELLOGG_WORLD_RENDER_QUEUE_H_
#define KELLOGG_WORLD_RENDER_QUEUE_H_

#include <cstdint>

namespace kellogg::world {

// Matches original START.EXE z_layer draw passes (0 = doors, 1 = objects/
// platforms/enemies, 2 = player/debris).
enum class RenderLayer : std::uint8_t {
  kDoors = 0,
  kActors = 1,
  kPlayer = 2,
};

// Pure sprite-sheet identifier so kellogg_world never depends on SpriteSheet,
// SpriteFrame, or UI assets. GameplayScreen resolves bank -> SpriteSheet once.
enum class SpriteBankId : std::uint8_t {
  kCharacter = 0,
  kCereal = 1,
  kDoors = 2,
  kVitamin = 3,
  kKeys = 4,
  kFlower = 5,
  kCloud = 6,
  kPlatform = 7,
  kEnemies = 8,
  kBoss = 9,
};

struct SpriteDrawCmd {
  RenderLayer layer = RenderLayer::kActors;
  SpriteBankId bank = SpriteBankId::kCharacter;
  std::uint16_t sprite_id = 0;
  int world_x = 0;
  int world_y = 0;
  bool white_flash = false;
};

}  // namespace kellogg::world

#endif
