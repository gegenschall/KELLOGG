#ifndef KELLOGG_ENGINE_TICK_CLOCK_H_
#define KELLOGG_ENGINE_TICK_CLOCK_H_

#include <chrono>
#include <cstdint>
#include <ratio>
#include <type_traits>

namespace kellogg::engine {

inline constexpr int kTickRateHz = 70;
using TickDuration =
  std::chrono::duration<std::int64_t, std::ratio<1, kTickRateHz>>;
using TickAccumulator =
  std::common_type_t<std::chrono::nanoseconds, TickDuration>;

inline constexpr int kDefaultMaximumSteps = 5;
inline constexpr std::chrono::milliseconds kDefaultStallThreshold{250};

struct TickClockConfig {
  int maximum_steps = kDefaultMaximumSteps;
  std::chrono::nanoseconds stall_threshold = kDefaultStallThreshold;
};

class TickClock {
 public:
  explicit TickClock(TickClockConfig config = {});

  int Advance(std::chrono::nanoseconds elapsed) noexcept;
  void Reset() noexcept;
  [[nodiscard]] std::chrono::milliseconds WaitTime() const noexcept;

 private:
  int maximum_steps_;
  std::chrono::nanoseconds stall_threshold_;
  TickAccumulator accumulator_{0};
};

}  // namespace kellogg::engine

#endif
