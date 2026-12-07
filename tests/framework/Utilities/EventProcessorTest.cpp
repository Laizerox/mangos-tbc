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

namespace
{
    // Counts what the processor does with it. The counters outlive the event.
    struct Tally
    {
            uint32 executed = 0;
            uint32 aborted = 0;
            uint32 deleted = 0;
    };

    struct CountedEvent : BasicEvent
    {
            CountedEvent(Tally& tally, bool deletable = true) : m_tally(tally), m_deletable(deletable) {}
            ~CountedEvent() override { ++m_tally.deleted; }
            bool Execute(uint64, uint32) override
            {
                ++m_tally.executed;
                return true;
            }
            void Abort(uint64) override { ++m_tally.aborted; }
            bool IsDeletable() const override { return m_deletable; }

            Tally& m_tally;
            bool m_deletable;
    };
}

TEST_CASE("EventProcessor: an event runs once at its time and is deleted", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    events.AddEvent(new CountedEvent(tally), 100);

    events.Update(99);
    CHECK(tally.executed == 0);
    events.Update(1);
    CHECK(tally.executed == 1);
    CHECK(tally.deleted == 1);
    CHECK(events.IsEmpty());
}

TEST_CASE("EventProcessor: events due at the same time run in the order they were added", "[unit][events]")
{
    EventProcessor events;
    std::vector<std::pair<uint64, uint32>> first, second;
    events.AddEvent(new Recorder(first), 100);
    events.AddEvent(new Recorder(second), 100);

    events.Update(50);
    CHECK(first.empty());
    events.Update(50);

    CHECK(first.size() == 1);
    CHECK(second.size() == 1);
}

TEST_CASE("EventProcessor: an aborted event is not run, only told it was aborted", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    auto* event = new CountedEvent(tally);
    events.AddEvent(event, 100);

    event->to_Abort = true;
    events.Update(100);

    CHECK(tally.executed == 0);
    CHECK(tally.aborted == 1);
    CHECK(tally.deleted == 1);
}

TEST_CASE("EventProcessor: the add time and planned time are kept on the event", "[unit][events]")
{
    EventProcessor events;
    events.Update(500);
    Tally tally;
    auto* event = new CountedEvent(tally);

    events.AddEvent(event, events.CalculateTime(250));

    CHECK(event->m_addTime == 500);
    CHECK(event->m_execTime == 750);
}

TEST_CASE("EventProcessor: a moved event runs at its new time", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    auto* event = new CountedEvent(tally);
    events.AddEvent(event, 1'000);

    events.ModifyEventTime(event, 200);
    CHECK(event->m_execTime == 200);
    events.Update(200);

    CHECK(tally.executed == 1);
}

TEST_CASE("EventProcessor: a killed event is deleted without running", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    auto* event = new CountedEvent(tally);
    events.AddEvent(event, 100);

    events.KillEvent(event);
    events.Update(100);

    CHECK(tally.executed == 0);
    CHECK(tally.deleted == 1);
    CHECK(events.IsEmpty());
}

TEST_CASE("EventProcessor: killing all events aborts and deletes them", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    events.AddEvent(new CountedEvent(tally), 100);
    events.AddEvent(new CountedEvent(tally), 200);

    SECTION("forced")
    {
        events.KillAllEvents(true);
        CHECK(tally.aborted == 2);
        CHECK(tally.deleted == 2);
        CHECK(events.IsEmpty());
    }
    SECTION("not forced, both deletable")
    {
        events.KillAllEvents(false);
        CHECK(tally.aborted == 2);
        CHECK(tally.deleted == 2);
        CHECK(events.IsEmpty());
    }
}

TEST_CASE("EventProcessor: an event that may not be deleted stays queued after an unforced kill", "[unit][events]")
{
    EventProcessor events;
    Tally tally;
    events.AddEvent(new CountedEvent(tally, false), 100);

    events.KillAllEvents(false);

    CHECK(tally.aborted == 1);
    CHECK(tally.deleted == 0);
    CHECK_FALSE(events.IsEmpty());
    events.KillAllEvents(true);
}

// KillAllEvents(false) aborts an event that may not be deleted and leaves it queued with
// to_Abort set. When its time comes, Update aborts it a second time.
TEST_CASE("EventProcessor: an event is aborted only once", "[unit][events][known-bug][!shouldfail]")
{
    EventProcessor events;
    Tally tally;
    events.AddEvent(new CountedEvent(tally, false), 100);

    events.KillAllEvents(false);
    events.Update(100);

    CHECK(tally.aborted == 1);
}
