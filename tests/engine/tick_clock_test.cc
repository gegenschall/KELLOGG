#include "engine/tick_clock.h"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <stdexcept>

namespace kellogg::engine {
namespace {

using Ms = std::chrono::milliseconds;
using Ns = std::chrono::nanoseconds;

TEST_CASE("TickClock accumulates exact 70 Hz rational steps without drift") {
  TickClock clock({.maximum_steps = 5, .stall_threshold = Ms{250}});

  int total_steps = 0;
  for (int i = 0; i < 1000; ++i) {
    total_steps += clock.Advance(Ms{1});
  }
  REQUIRE(total_steps == 70);
  REQUIRE(clock.WaitTime() == Ms{15});
}

TEST_CASE("TickClock carries fractional remainder across Advance calls") {
  TickClock clock({.maximum_steps = 5, .stall_threshold = Ms{250}});

  // 10 ms < 14.2857 ms -> 0 ticks, ~4.29 ms remaining (rounds up to 5 ms).
  REQUIRE(clock.Advance(Ms{10}) == 0);
  REQUIRE(clock.WaitTime() == Ms{5});

  // Another 5 ms brings total to 15 ms -> 1 tick with ~0.714 ms carried over
  // (~13.57 ms remaining -> rounds up to 14 ms).
  REQUIRE(clock.Advance(Ms{5}) == 1);
  REQUIRE(clock.WaitTime() == Ms{14});

  clock.Reset();
  REQUIRE(clock.WaitTime() == Ms{15});
}

TEST_CASE("TickClock distinguishes exact maximum_steps from overflow clamp") {
  TickClock clock({.maximum_steps = 5, .stall_threshold = Ms{250}});

  // Exactly 5 ticks + 5 ms remainder (5 * 14.2857 ms + 5 ms = ~76.43 ms):
  // raw_steps == maximum_steps, so remainder is preserved (~9.29 ms -> 10 ms).
  REQUIRE(clock.Advance(Ns{76'428'572}) == 5);
  REQUIRE(clock.WaitTime() == Ms{10});

  // 6 ticks' worth (~90 ms) exceeds maximum_steps -> clamped to 5 and phase
  // cleared (accumulator reset to 0, ~14.29 ms -> 15 ms).
  REQUIRE(clock.Advance(Ms{90}) == 5);
  REQUIRE(clock.WaitTime() == Ms{15});
}

TEST_CASE("TickClock caps catch-up steps and resets phase on stall") {
  TickClock clock({.maximum_steps = 3, .stall_threshold = Ms{250}});

  REQUIRE(clock.Advance(Ms{100}) == 3);
  REQUIRE(clock.WaitTime() == Ms{15});

  REQUIRE(clock.Advance(Ms{250}) == 1);
  REQUIRE(clock.WaitTime() == Ms{15});
}

TEST_CASE("TickClock ignores non-positive elapsed time and validates config") {
  TickClock clock;
  REQUIRE(clock.Advance(Ns{0}) == 0);
  REQUIRE(clock.Advance(Ms{-5}) == 0);

  REQUIRE_THROWS_AS(TickClock({.maximum_steps = 0}), std::invalid_argument);
  REQUIRE_THROWS_AS(
    TickClock({.stall_threshold = Ns{0}}),
    std::invalid_argument
  );
  REQUIRE_THROWS_AS(
    TickClock({.stall_threshold = Ns::max()}),
    std::overflow_error
  );
}

}  // namespace
}  // namespace kellogg::engine
