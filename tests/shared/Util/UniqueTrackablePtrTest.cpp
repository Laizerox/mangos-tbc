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

#include "Util/UniqueTrackablePtr.h"

#include <catch2/catch_test_macros.hpp>

namespace
{
    // Counts its own destructions, so a test can see when the owner lets go.
    struct Counted
    {
            explicit Counted(int& destroyed, int value = 0) : m_destroyed(destroyed), m_value(value) {}
            virtual ~Counted() { ++m_destroyed; }

            int& m_destroyed;
            int m_value;
    };

    struct DerivedCounted : Counted
    {
            using Counted::Counted;
    };
}

TEST_CASE("unique_trackable_ptr: owns its object and destroys it on reset", "[unit][util]")
{
    int destroyed = 0;
    auto owner = MaNGOS::make_unique_trackable<Counted>(destroyed, 5);

    REQUIRE(owner);
    CHECK(owner->m_value == 5);
    owner.reset();
    CHECK_FALSE(owner);
    CHECK(destroyed == 1);
}

TEST_CASE("unique_trackable_ptr: a weak pointer sees the object until the owner lets go", "[unit][util]")
{
    int destroyed = 0;
    auto owner = MaNGOS::make_unique_trackable<Counted>(destroyed, 5);
    MaNGOS::unique_weak_ptr<Counted> weak = owner;

    CHECK_FALSE(weak.expired());
    {
        auto strong = weak.lock();
        REQUIRE(strong);
        CHECK(strong->m_value == 5);
    }
    owner = nullptr;

    CHECK(weak.expired());
    CHECK_FALSE(weak.lock());
    CHECK(destroyed == 1);
}

TEST_CASE("unique_trackable_ptr: a locked reference keeps the object alive past the owner", "[unit][util]")
{
    int destroyed = 0;
    auto owner = MaNGOS::make_unique_trackable<Counted>(destroyed);
    MaNGOS::unique_weak_ptr<Counted> weak = owner;
    {
        auto strong = weak.lock();
        owner.reset();
        CHECK(destroyed == 0);
        CHECK(strong);
    }
    CHECK(destroyed == 1);
}

TEST_CASE("unique_trackable_ptr: a move hands over the object and leaves the source empty", "[unit][util]")
{
    int destroyed = 0;
    auto first = MaNGOS::make_unique_trackable<Counted>(destroyed, 7);
    MaNGOS::unique_weak_ptr<Counted> weak = first;

    MaNGOS::unique_trackable_ptr<Counted> second = std::move(first);

    CHECK_FALSE(first);
    REQUIRE(second);
    CHECK(second->m_value == 7);
    CHECK_FALSE(weak.expired());    // the weak pointer follows the object, not the holder
    CHECK(destroyed == 0);
}

TEST_CASE("unique_trackable_ptr: reset with a new object destroys the old one", "[unit][util]")
{
    int destroyed = 0;
    MaNGOS::unique_trackable_ptr<Counted> owner(new Counted(destroyed, 1));

    owner.reset(new Counted(destroyed, 2));

    CHECK(destroyed == 1);
    CHECK(owner->m_value == 2);
}

TEST_CASE("unique_trackable_ptr: a custom deleter is called", "[unit][util]")
{
    int destroyed = 0, deleterCalls = 0;
    {
        MaNGOS::unique_trackable_ptr<Counted> owner(new Counted(destroyed), [&deleterCalls](Counted*& object)
        {
            ++deleterCalls;
            delete object;
        });
    }
    CHECK(deleterCalls == 1);
    CHECK(destroyed == 1);
}

TEST_CASE("unique_trackable_ptr: a derived object converts to its base, and a weak pointer casts back", "[unit][util]")
{
    int destroyed = 0;
    MaNGOS::unique_trackable_ptr<Counted> base = MaNGOS::make_unique_trackable<DerivedCounted>(destroyed, 3);
    MaNGOS::unique_weak_ptr<Counted> weakBase = base;

    MaNGOS::unique_weak_ptr<DerivedCounted> weakDerived = MaNGOS::dynamic_pointer_cast<DerivedCounted>(weakBase);

    auto strong = weakDerived.lock();
    REQUIRE(strong);
    CHECK(strong->m_value == 3);
}
