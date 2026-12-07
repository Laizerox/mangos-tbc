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

#include "Utilities/EventProcessor.h"

#include <catch2/catch_test_macros.hpp>

#include <utility>
#include <vector>

namespace
{
    // The processor has its own clock, moved only by Update, so ticks are plain calls.
    void Run(EventProcessor& events, uint32 totalMs, uint32 tickMs)
    {
        for (uint32 elapsed = 0; elapsed < totalMs; elapsed += tickMs)
            events.Update(tickMs);
    }

    struct Recorder : BasicEvent
    {
            explicit Recorder(std::vector<std::pair<uint64, uint32>>& log) : m_log(log) {}
            bool Execute(uint64 e_time, uint32 p_time) override
            {
                m_log.emplace_back(e_time, p_time);
                return true;
            }

            std::vector<std::pair<uint64, uint32>>& m_log;
    };

    // Re-arms itself. Anchored: next = planned time (m_execTime) + period. Relative: next = now +
    // period. Execute's e_time is the processor's current time, not the planned time, so
    // "e_time + period" is relative too. The lag-spike test below pins that down.
    struct Periodic : BasicEvent
    {
            Periodic(EventProcessor& queue, uint32 period, bool anchored, uint32& fired) : m_queue(queue), m_period(period), m_anchored(anchored), m_fired(fired) {}
            bool Execute(uint64 e_time, uint32) override
            {
                ++m_fired;
                m_queue.AddEvent(this, m_anchored ? m_execTime + m_period : e_time + m_period);
                return false;    // keep me
            }

            EventProcessor& m_queue;
            uint32 m_period;
            bool m_anchored;
            uint32& m_fired;
    };
}

TEST_CASE("EventProcessor: events fire in time order and catch up after a lag spike", "[unit][events]")
{
    EventProcessor events;

    std::vector<std::pair<uint64, uint32>> log;
    for (uint64 at : {1'000u, 100u, 250u, 5'000u})
        events.AddEvent(new Recorder(log), at);

    Run(events, 2'000, 50);
    REQUIRE(log.size() == 3);
    CHECK(log[0].first == 100);
    CHECK(log[1].first == 250);
    CHECK(log[2].first == 1'000);

    events.Update(4'000);    // the 5000 ms event is passed inside one stall
    REQUIRE(log.size() == 4);
    CHECK(log[3].first == 6'000);    // e_time is the processor's time, not the due time
    CHECK(log[3].second == 4'000);
}

TEST_CASE("EventProcessor: relative re-arming drifts with tick length, anchored re-arming does not", "[unit][events]")
{
    EventProcessor events;

    uint32 anchoredFires = 0, relativeFires = 0;
    events.AddEvent(new Periodic(events, 1'000, true, anchoredFires), 1'000);
    events.AddEvent(new Periodic(events, 1'000, false, relativeFires), 1'000);

    Run(events, 10'000, 400);    // 400 ms ticks, 1 s period, 10 s

    CHECK(anchoredFires == 10);
    CHECK(relativeFires == 8);    // each fire is up to one tick late, and it adds up
    events.KillAllEvents(true);
}
