#ifndef KELLOGG_WORLD_WORLD_UTILS_H_
#define KELLOGG_WORLD_WORLD_UTILS_H_

#include <algorithm>

namespace kellogg::world {

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};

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

}  // namespace kellogg::world

#endif
