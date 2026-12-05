#ifndef KELLOGG_WORLD_RENDER_QUEUE_H_
#define KELLOGG_WORLD_RENDER_QUEUE_H_

#include <cstdint>
#include <span>
#include <vector>

#include "assets/srb.h"

namespace kellogg::world {

// Matches original START.EXE z_layer draw passes (0 = doors, 1 = objects/
// platforms/enemies, 2 = player/debris).
enum class RenderLayer : std::uint8_t {
  kDoors = 0,
  kActors = 1,
  kPlayer = 2,
};

struct SpriteDrawCmd {
  RenderLayer layer = RenderLayer::kActors;
  const assets::SpriteFrame* frame = nullptr;
  int world_x = 0;
  int world_y = 0;
  bool white_flash = false;
};

// Lightweight z-layered sprite draw list produced by world simulation and
// consumed by GameplayScreen::Render() without knowing concrete actor types.
class RenderQueue {
 public:
  void Clear() noexcept {
    commands_.clear();
  }

  void Push(
    RenderLayer layer,
    const assets::SpriteFrame* frame,
    int world_x,
    int world_y,
    bool white_flash = false
  ) {
    if (frame == nullptr) {
      return;
    }

    commands_.push_back(
      {
        .layer = layer,
        .frame = frame,
        .world_x = world_x,
        .world_y = world_y,
        .white_flash = white_flash,
      }
    );
  }

  void Push(
    RenderLayer layer,
    const assets::SpriteSheet& sheet,
    std::uint16_t sprite_id,
    int world_x,
    int world_y,
    bool white_flash = false
  ) {
    Push(layer, sheet.Find(sprite_id), world_x, world_y, white_flash);
  }

  [[nodiscard]] std::span<const SpriteDrawCmd> Commands() const noexcept {
    return commands_;
  }

 private:
  std::vector<SpriteDrawCmd> commands_;
};

}  // namespace kellogg::world

#endif
