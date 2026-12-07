/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "Util/Timer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

TEST_CASE("WorldTimer: the difference between two times", "[unit][timer]")
{
    auto [oldTime, newTime, expected] = GENERATE(table<uint32, uint32, uint32>({
        {100, 250, 150},
        {250, 250, 0},
        {500, 400, 100},    // a step back reads as the distance, not as a wrap
    }));
    CAPTURE(oldTime, newTime);
    CHECK(WorldTimer::getMSTimeDiff(oldTime, newTime) == expected);
}

// getMSTime wraps at 2^32 ms (49.7 days). Across the wrap the difference comes out one short:
// (0xFFFFFFFF - old) + new counts to 0xFFFFFFFF, not to 2^32.
TEST_CASE("WorldTimer: the difference across the 32-bit wrap", "[unit][timer][known-bug][!shouldfail]")
{
    CHECK(WorldTimer::getMSTimeDiff(0xFFFFFFF0, 0x10) == 0x20u);    // 16 ms to the wrap, 16 ms after it
}

TEST_CASE("IntervalTimer: passes at its interval and keeps the overshoot on reset", "[unit][timer]")
{
    IntervalTimer timer;
    timer.SetInterval(1000);

    timer.Update(999);
    CHECK_FALSE(timer.Passed());
    timer.Update(501);
    CHECK(timer.Passed());
    timer.Reset();
    CHECK(timer.GetCurrent() == 500);
    CHECK_FALSE(timer.Passed());

    SECTION("a reset before the interval changes nothing")
    {
        timer.Reset();
        CHECK(timer.GetCurrent() == 500);
    }
    SECTION("a negative update stops at 0")
    {
        timer.Update(-2000);
        CHECK(timer.GetCurrent() == 0);
    }
}

TEST_CASE("IntervalTimer: with no interval it has passed at once", "[unit][timer]")
{
    IntervalTimer timer;
    CHECK(timer.Passed());
}

TEST_CASE("ShortIntervalTimer: passes at its interval and keeps the overshoot on reset", "[unit][timer]")
{
    ShortIntervalTimer timer;
    timer.SetInterval(1000);

    timer.Update(2500);
    REQUIRE(timer.Passed());
    timer.Reset();
    CHECK(timer.GetCurrent() == 1500);    // one interval taken off, not all of them
    CHECK(timer.Passed());
}

TEST_CASE("TimeTracker: counts down and passes at 0", "[unit][timer]")
{
    TimeTracker tracker(1000);

    tracker.Update(999);
    CHECK_FALSE(tracker.Passed());
    tracker.Update(1);
    CHECK(tracker.Passed());
    tracker.Update(500);
    CHECK(tracker.GetExpiry() == -500);
    tracker.Reset(2000);
    CHECK(tracker.GetExpiry() == 2000);
    CHECK_FALSE(tracker.Passed());
}

TEST_CASE("ShortTimeTracker: counts down below 0 and passes", "[unit][timer]")
{
    ShortTimeTracker tracker(100);

    tracker.Update(250);
    CHECK(tracker.Passed());
    CHECK(tracker.GetExpiry() == -150);
    tracker.Reset(50);
    CHECK_FALSE(tracker.Passed());
}

TEST_CASE("ShortTimeTracker: with no expiry it has passed at once", "[unit][timer]")
{
    ShortTimeTracker tracker;
    CHECK(tracker.Passed());
}
