#include "engine/tick_clock.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdexcept>

namespace kellogg::engine {
namespace {

constexpr auto kMaxStallThreshold =
  std::chrono::floor<std::chrono::nanoseconds>(
    TickAccumulator::max() - TickDuration{1}
  );

}  // namespace

TickClock::TickClock(TickClockConfig config)
    : maximum_steps_(config.maximum_steps),
      stall_threshold_(config.stall_threshold) {
  if (config.maximum_steps <= 0) {
    throw std::invalid_argument("TickClock maximum_steps must be positive");
  }

  if (config.stall_threshold <= std::chrono::nanoseconds::zero()) {
    throw std::invalid_argument("TickClock stall_threshold must be positive");
  }

  if (config.stall_threshold > kMaxStallThreshold) {
    throw std::overflow_error(
      "TickClock stall_threshold overflows accumulator"
    );
  }
}

int TickClock::Advance(std::chrono::nanoseconds elapsed) noexcept {
  if (elapsed <= std::chrono::nanoseconds::zero()) {
    return 0;
  }

  if (elapsed >= stall_threshold_) {
    accumulator_ = TickAccumulator::zero();
    return 1;
  }

  accumulator_ += elapsed;
  const std::int64_t raw_steps =
    std::chrono::floor<TickDuration>(accumulator_).count();
  if (raw_steps <= 0) {
    return 0;
  }

  const int clamped_steps =
    static_cast<int>(std::min<std::int64_t>(raw_steps, maximum_steps_));
  if (raw_steps > maximum_steps_) {
    accumulator_ = TickAccumulator::zero();
  } else {
    accumulator_ -= TickDuration{raw_steps};
  }

  return clamped_steps;
}

void TickClock::Reset() noexcept {
  accumulator_ = TickAccumulator::zero();
}

std::chrono::milliseconds TickClock::WaitTime() const noexcept {
  if (accumulator_ >= TickDuration{1}) {
    return std::chrono::milliseconds::zero();
  }

  return std::chrono::ceil<std::chrono::milliseconds>(
    TickDuration{1} - accumulator_
  );
}

}  // namespace kellogg::engine
