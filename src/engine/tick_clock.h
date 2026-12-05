#ifndef KELLOGG_ENGINE_TICK_CLOCK_H_
#define KELLOGG_ENGINE_TICK_CLOCK_H_

#include <cstdint>

namespace kellogg::engine {

inline constexpr std::int64_t kDefaultTickNumerator = 70;
inline constexpr std::int64_t kDefaultTickDenominator = 1;
inline constexpr int kDefaultMaximumSteps = 5;
inline constexpr std::int64_t kDefaultStallThresholdNs = 250'000'000;

struct TickClockConfig {
  std::int64_t rate_numerator = kDefaultTickNumerator;
  std::int64_t rate_denominator = kDefaultTickDenominator;
  int maximum_steps = kDefaultMaximumSteps;
  std::int64_t stall_threshold_ns = kDefaultStallThresholdNs;
};

class TickClock {
 public:
  explicit TickClock(TickClockConfig config = {});

  int Advance(std::int64_t elapsed_ns);
  void Reset();
  [[nodiscard]] std::int32_t WaitMilliseconds() const;

 private:
  std::int64_t rate_numerator_;
  std::int64_t step_units_;
  int maximum_steps_;
  std::int64_t stall_threshold_ns_;
  std::int64_t accumulator_ = 0;
};

}  // namespace kellogg::engine

#endif
