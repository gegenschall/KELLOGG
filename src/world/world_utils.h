#ifndef KELLOGG_WORLD_WORLD_UTILS_H_
#define KELLOGG_WORLD_WORLD_UTILS_H_

namespace kellogg::world {

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};

}  // namespace kellogg::world

#endif
