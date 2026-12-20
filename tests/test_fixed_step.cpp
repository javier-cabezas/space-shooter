#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "core/fixed_step.hpp"

using shooter::FixedStep;

TEST_CASE("FixedStep runs whole steps and keeps the remainder") {
    FixedStep clock(0.01);
    int ticks = 0;
    CHECK(clock.advance(0.025, [&](double) { ++ticks; }) == 2);
    CHECK(ticks == 2);
    CHECK(clock.alpha() == Catch::Approx(0.5).margin(1e-9));
    clock.advance(0.005, [&](double) { ++ticks; });
    CHECK(ticks == 3);
}

TEST_CASE("FixedStep drops the backlog after a long stall") {
    FixedStep clock(0.01, 4);
    int ticks = 0;
    CHECK(clock.advance(1.0, [&](double) { ++ticks; }) == 4);
    CHECK(clock.alpha() == 0.0);
}

TEST_CASE("FixedStep ignores negative and NaN frame times") {
    FixedStep clock(0.01);
    int ticks = 0;
    CHECK(clock.advance(-1.0, [&](double) { ++ticks; }) == 0);
    CHECK(clock.advance(std::nan(""), [&](double) { ++ticks; }) == 0);
    CHECK(clock.advance(0.01, [&](double) { ++ticks; }) == 1);
}
