#include "engine/tick_clock.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace kellogg::engine {
namespace {

TEST_CASE("TickClock accumulates exact 70 Hz rational steps without drift") {
  TickClock clock(
    {
      .rate_numerator = 70,
      .rate_denominator = 1,
      .maximum_steps = 5,
      .stall_threshold_ns = 250'000'000,
    }
  );

  int total_steps = 0;
  for (int i = 0; i < 1000; ++i) {
    total_steps += clock.Advance(1'000'000);
  }
  REQUIRE(total_steps == 70);
  REQUIRE(clock.WaitMilliseconds() == 15);
}

TEST_CASE("TickClock carries fractional remainder across Advance calls") {
  TickClock clock(
    {
      .rate_numerator = 70,
      .rate_denominator = 1,
      .maximum_steps = 5,
      .stall_threshold_ns = 250'000'000,
    }
  );

  // 10 ms < 14.2857 ms -> 0 ticks, ~4.29 ms remaining (rounds up to 5 ms).
  REQUIRE(clock.Advance(10'000'000) == 0);
  REQUIRE(clock.WaitMilliseconds() == 5);

  // Another 5 ms brings total to 15 ms -> 1 tick with ~0.714 ms carried over
  // (~13.57 ms remaining -> rounds up to 14 ms).
  REQUIRE(clock.Advance(5'000'000) == 1);
  REQUIRE(clock.WaitMilliseconds() == 14);

  clock.Reset();
  REQUIRE(clock.WaitMilliseconds() == 15);
}

TEST_CASE("TickClock distinguishes exact maximum_steps from overflow clamp") {
  TickClock clock(
    {
      .rate_numerator = 70,
      .rate_denominator = 1,
      .maximum_steps = 5,
      .stall_threshold_ns = 250'000'000,
    }
  );

  // Exactly 5 ticks + 5 ms remainder (5 * 14.2857 ms + 5 ms = ~76.43 ms):
  // raw_steps == maximum_steps, so remainder is preserved (~9.29 ms -> 10 ms).
  REQUIRE(clock.Advance(76'428'572) == 5);
  REQUIRE(clock.WaitMilliseconds() == 10);

  // 6 ticks' worth (~90 ms) exceeds maximum_steps -> clamped to 5 and phase
  // cleared (accumulator reset to 0, ~14.29 ms -> 15 ms).
  REQUIRE(clock.Advance(90'000'000) == 5);
  REQUIRE(clock.WaitMilliseconds() == 15);
}

TEST_CASE("TickClock caps catch-up steps and resets phase on stall") {
  TickClock clock(
    {
      .rate_numerator = 70,
      .rate_denominator = 1,
      .maximum_steps = 3,
      .stall_threshold_ns = 250'000'000,
    }
  );

  REQUIRE(clock.Advance(100'000'000) == 3);
  REQUIRE(clock.WaitMilliseconds() == 15);

  REQUIRE(clock.Advance(250'000'000) == 1);
  REQUIRE(clock.WaitMilliseconds() == 15);
}

TEST_CASE("TickClock ignores non-positive elapsed time and validates config") {
  TickClock clock;
  REQUIRE(clock.Advance(0) == 0);
  REQUIRE(clock.Advance(-5'000'000) == 0);

  REQUIRE_THROWS_AS(TickClock({.rate_numerator = 0}), std::invalid_argument);
  REQUIRE_THROWS_AS(TickClock({.rate_denominator = 0}), std::invalid_argument);
  REQUIRE_THROWS_AS(TickClock({.maximum_steps = 0}), std::invalid_argument);
  REQUIRE_THROWS_AS(
    TickClock({.stall_threshold_ns = 0}),
    std::invalid_argument
  );
  REQUIRE_THROWS_AS(
    TickClock({.rate_denominator = std::numeric_limits<std::int64_t>::max()}),
    std::overflow_error
  );
  REQUIRE_THROWS_AS(
    TickClock(
      {
        .rate_numerator = 1'000'000'000,
        .stall_threshold_ns = std::numeric_limits<std::int64_t>::max() / 2,
      }
    ),
    std::overflow_error
  );
}

}  // namespace
}  // namespace kellogg::engine
