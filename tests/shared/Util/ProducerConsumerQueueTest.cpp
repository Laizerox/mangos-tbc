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

#include "Util/ProducerConsumerQueue.h"

#include <catch2/catch_test_macros.hpp>

#include <thread>

namespace
{
    struct Counted
    {
            explicit Counted(int& deletes) : m_deletes(deletes) {}
            ~Counted() { ++m_deletes; }
            int& m_deletes;
    };
}

TEST_CASE("ProducerConsumerQueue pops in push order", "[unit][util]")
{
    ProducerConsumerQueue<int> queue;
    CHECK(queue.Empty());

    queue.Push(1);
    queue.Push(2);
    queue.Push(3);
    CHECK_FALSE(queue.Empty());

    int value = 0;
    REQUIRE(queue.Pop(value));
    CHECK(value == 1);
    REQUIRE(queue.Pop(value));
    CHECK(value == 2);
    REQUIRE(queue.Pop(value));
    CHECK(value == 3);
    CHECK(queue.Empty());
}

TEST_CASE("ProducerConsumerQueue::Pop on an empty queue leaves the value", "[unit][util]")
{
    ProducerConsumerQueue<int> queue;
    int value = 7;

    CHECK_FALSE(queue.Pop(value));
    CHECK(value == 7);
}

TEST_CASE("ProducerConsumerQueue::Cancel deletes queued pointers", "[unit][util]")
{
    int deletes = 0;
    ProducerConsumerQueue<Counted*> queue;
    queue.Push(new Counted(deletes));
    queue.Push(new Counted(deletes));

    queue.Cancel();

    CHECK(deletes == 2);
    CHECK(queue.Empty());
}

TEST_CASE("ProducerConsumerQueue::Pop after Cancel returns nothing", "[unit][util]")
{
    ProducerConsumerQueue<int> queue;
    queue.Cancel();
    queue.Push(5);

    int value = 0;
    CHECK_FALSE(queue.Pop(value));
    CHECK(value == 0);
    // The pushed value stays in the queue; nothing drains it after Cancel.
    CHECK_FALSE(queue.Empty());
}

TEST_CASE("ProducerConsumerQueue::WaitAndPop takes a value pushed by another thread", "[unit][util]")
{
    ProducerConsumerQueue<int> queue;
    int value = 0;

    std::thread consumer([&]
    {
        queue.WaitAndPop(value);
    });
    queue.Push(42);
    consumer.join();

    CHECK(value == 42);
    CHECK(queue.Empty());
}

TEST_CASE("ProducerConsumerQueue::Cancel wakes a waiting consumer", "[unit][util]")
{
    ProducerConsumerQueue<int> queue;
    int value = 9;

    std::thread consumer([&]
    {
        queue.WaitAndPop(value);
    });
    queue.Cancel();
    consumer.join();

    CHECK(value == 9);
}
