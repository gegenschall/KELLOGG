#ifndef KELLOGG_WORLD_HOSTILE_PROJECTILES_H_
#define KELLOGG_WORLD_HOSTILE_PROJECTILES_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "world/kinematic_body.h"
#include "world/render_queue.h"
#include "world/world_step_context.h"

namespace kellogg::world {

enum class HostileProjectileKind : std::uint8_t {
  kHorizontalShot,  // Shooter Ant dart (Code3:0x781d, F.SRB 0x0094/0x00C6)
  kBouncingArc,     // Lobber Ant arc (Code3:0x78e4, G.SRB 0x0095/0x00C7)
};

struct HostileProjectile {
  HostileProjectileKind kind = HostileProjectileKind::kHorizontalShot;
  KinematicBody body{};
  int facing = 1;  // +1 right, -1 left
};

// Pool of active enemy projectiles (horizontal darts and bouncing lobbed arcs).
class HostileProjectilePool {
 public:
  void SpawnHorizontalShot(int world_x, int world_y, int facing);

  void SpawnArcProjectile(int world_x, int world_y, int facing);

  void Step(WorldStepContext& ctx) noexcept;

  void EmitSprites(RenderQueue& queue) const;

  void Clear() noexcept {
    projectiles_.clear();
  }

  [[nodiscard]] std::size_t Count() const noexcept {
    return projectiles_.size();
  }

  [[nodiscard]] const std::vector<HostileProjectile>& Items() const noexcept {
    return projectiles_;
  }

 private:
  std::vector<HostileProjectile> projectiles_;
};

}  // namespace kellogg::world

#endif
