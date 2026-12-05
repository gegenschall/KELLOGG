#include "engine/tick_clock.h"

#include <catch2/catch_test_macros.hpp>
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
  REQUIRE(clock.WaitMilliseconds() == 14);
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
  REQUIRE(clock.WaitMilliseconds() == 14);

  REQUIRE(clock.Advance(250'000'000) == 1);
  REQUIRE(clock.WaitMilliseconds() == 14);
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
}

}  // namespace
}  // namespace kellogg::engine
