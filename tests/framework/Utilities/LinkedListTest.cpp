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

#include "Platform/Define.h"

#include <iterator>    // LinkedList.h uses std::bidirectional_iterator_tag without including it

#include "Utilities/LinkedList.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace
{
    struct Node : LinkedListElement
    {
            explicit Node(int value) : m_value(value) {}
            int m_value;
    };

    std::vector<int> Values(LinkedListHead& list)
    {
        std::vector<int> out;
        for (LinkedListElement* e = list.getFirst(); e; e = e->next())
            out.push_back(static_cast<Node*>(e)->m_value);
        return out;
    }
}

TEST_CASE("LinkedList: an empty list has no first or last element", "[unit][framework]")
{
    LinkedListHead list;

    CHECK(list.isEmpty());
    CHECK(list.getFirst() == nullptr);
    CHECK(list.getLast() == nullptr);
    CHECK(list.getSize() == 0);
}

TEST_CASE("LinkedList: elements are kept in the order they are put at the front or back", "[unit][framework]")
{
    LinkedListHead list;
    Node one(1), two(2), three(3);

    list.insertLast(&two);
    list.insertFirst(&one);
    list.insertLast(&three);

    CHECK(Values(list) == std::vector<int> {1, 2, 3});
    CHECK(list.getFirst() == &one);
    CHECK(list.getLast() == &three);
    CHECK_FALSE(one.hasPrev());
    CHECK_FALSE(three.hasNext());
    CHECK(two.prev() == &one);
    CHECK(list.getSize() == 3);    // counted, because incSize was never called
}

TEST_CASE("LinkedList: an element can be put before or after another", "[unit][framework]")
{
    LinkedListHead list;
    Node one(1), three(3), two(2), four(4);
    list.insertLast(&one);
    list.insertLast(&three);

    three.insertBefore(&two);
    three.insertAfter(&four);

    CHECK(Values(list) == std::vector<int> {1, 2, 3, 4});
}

TEST_CASE("LinkedList: delink takes an element out and keeps its neighbours joined", "[unit][framework]")
{
    LinkedListHead list;
    Node one(1), two(2), three(3);
    list.insertLast(&one);
    list.insertLast(&two);
    list.insertLast(&three);

    two.delink();

    CHECK_FALSE(two.isInList());
    CHECK(Values(list) == std::vector<int> {1, 3});
    two.delink();    // a second delink does nothing
    CHECK(Values(list) == std::vector<int> {1, 3});
}

TEST_CASE("LinkedList: an element leaves the list when it is destroyed", "[unit][framework]")
{
    LinkedListHead list;
    Node one(1);
    list.insertLast(&one);
    {
        Node two(2);
        list.insertLast(&two);
        CHECK(Values(list) == std::vector<int> {1, 2});
    }
    CHECK(Values(list) == std::vector<int> {1});
}

TEST_CASE("LinkedList: once incSize has been called, getSize returns the kept count", "[unit][framework]")
{
    LinkedListHead list;
    Node one(1), two(2);
    list.insertLast(&one);
    list.insertLast(&two);

    list.incSize();    // the owner counts only one of the two inserts

    CHECK(list.getSize() == 1);
    list.decSize();
    CHECK(list.getSize() == 2);    // back to 0 kept, so it counts again
}
