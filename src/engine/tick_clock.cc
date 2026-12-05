#include "engine/tick_clock.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace kellogg::engine {
namespace {

constexpr std::int64_t kNanosecondsPerSecond = 1'000'000'000;
constexpr std::int64_t kNanosecondsPerMillisecond = 1'000'000;

}  // namespace

TickClock::TickClock(TickClockConfig config)
    : rate_numerator_(config.rate_numerator),
      step_units_(0),
      maximum_steps_(config.maximum_steps),
      stall_threshold_ns_(config.stall_threshold_ns) {
  if (config.rate_numerator <= 0 || config.rate_denominator <= 0) {
    throw std::invalid_argument("TickClock rate must be positive");
  }

  if (config.maximum_steps <= 0) {
    throw std::invalid_argument("TickClock maximum_steps must be positive");
  }

  if (config.stall_threshold_ns <= 0) {
    throw std::invalid_argument(
      "TickClock stall_threshold_ns must be positive"
    );
  }

  if (
    config.rate_denominator >
    std::numeric_limits<std::int64_t>::max() / kNanosecondsPerSecond
  ) {
    throw std::overflow_error("TickClock step duration overflows int64");
  }

  step_units_ = kNanosecondsPerSecond * config.rate_denominator;
  if (
    config.stall_threshold_ns >
    std::numeric_limits<std::int64_t>::max() / config.rate_numerator
  ) {
    throw std::overflow_error("TickClock stall threshold overflows int64");
  }
}

int TickClock::Advance(std::int64_t elapsed_ns) {
  if (elapsed_ns <= 0) {
    return 0;
  }

  if (elapsed_ns >= stall_threshold_ns_) {
    accumulator_ = 0;
    return 1;
  }

  accumulator_ += elapsed_ns * rate_numerator_;
  const std::int64_t raw_steps = accumulator_ / step_units_;
  if (raw_steps <= 0) {
    return 0;
  }

  const int clamped_steps =
    static_cast<int>(std::min<std::int64_t>(raw_steps, maximum_steps_));
  if (raw_steps > maximum_steps_) {
    accumulator_ = 0;
  } else {
    accumulator_ -= raw_steps * step_units_;
  }

  return clamped_steps;
}

void TickClock::Reset() {
  accumulator_ = 0;
}

std::int32_t TickClock::WaitMilliseconds() const {
  if (accumulator_ >= step_units_) {
    return 0;
  }

  const std::int64_t remaining_units = step_units_ - accumulator_;
  const std::int64_t remaining_ns =
    (remaining_units + rate_numerator_ - 1) / rate_numerator_;
  constexpr std::int64_t kMaxWaitNs =
    std::numeric_limits<std::int64_t>::max() - (kNanosecondsPerMillisecond - 1);
  const std::int64_t clamped_ns = std::min(remaining_ns, kMaxWaitNs);
  const std::int64_t wait_ms =
    (clamped_ns + kNanosecondsPerMillisecond - 1) / kNanosecondsPerMillisecond;
  return static_cast<std::int32_t>(std::clamp<std::int64_t>(
    wait_ms,
    0,
    std::numeric_limits<std::int32_t>::max()
  ));
}

}  // namespace kellogg::engine
