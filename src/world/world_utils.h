#ifndef KELLOGG_WORLD_WORLD_UTILS_H_
#define KELLOGG_WORLD_WORLD_UTILS_H_

#include <algorithm>
#include <cstdint>

namespace kellogg::world {

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};

[[nodiscard]] constexpr std::uint16_t CyclingSpriteId(
  std::uint16_t first,
  std::uint32_t count,
  std::uint32_t tick,
  std::uint32_t period
) noexcept {
  return static_cast<std::uint16_t>(first + ((tick / period) % count));
}

template <typename T>
[[nodiscard]] constexpr T Approach(T value, T target, T step) noexcept {
  if (value < target) {
    return std::min(static_cast<T>(value + step), target);
  }

  if (value > target) {
    return std::max(static_cast<T>(value - step), target);
  }

  return value;
}

template <typename T>
[[nodiscard]] constexpr T ApproachZero(T value, T step) noexcept {
  return Approach(value, T{0}, step);
}

}  // namespace kellogg::world

#endif
