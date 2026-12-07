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

#include "Entities/ObjectGuid.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <vector>

TEST_CASE("ObjectGuid: a creature guid holds high, entry and counter", "[unit][guid]")
{
    ObjectGuid const guid(HIGHGUID_UNIT, 12118u, 5u);

    CHECK(guid.GetRawValue() == 0xF130002F56000005ull);    // 0xF130 << 48, 12118 = 0x2F56 << 24, 5
    CHECK(guid.GetHigh() == HIGHGUID_UNIT);
    CHECK(guid.GetEntry() == 12118u);
    CHECK(guid.GetCounter() == 5u);
    CHECK(guid.IsCreature());
    CHECK(guid.IsUnit());
    CHECK_FALSE(guid.IsPlayer());
}

TEST_CASE("ObjectGuid: a guid without an entry uses 32 bits for the counter", "[unit][guid]")
{
    ObjectGuid const player(HIGHGUID_PLAYER, 42u);
    ObjectGuid const item(HIGHGUID_ITEM, 0xFFFFFFFFu);

    CHECK(player.GetRawValue() == 42u);
    CHECK(player.IsPlayer());
    CHECK(player.GetEntry() == 0u);
    CHECK(item.GetCounter() == 0xFFFFFFFFu);
    CHECK(item.GetRawValue() == 0x40000000FFFFFFFFull);
}

TEST_CASE("ObjectGuid: counter 0 gives the empty guid for every type", "[unit][guid]")
{
    ObjectGuid const unit(HIGHGUID_UNIT, 100u, 0u);
    ObjectGuid const player(HIGHGUID_PLAYER, 0u);

    CHECK(unit.IsEmpty());
    CHECK(!unit);
    CHECK(player.IsEmpty());
    CHECK_FALSE(player.IsPlayer());    // high 0 is the player type, but empty is not a player
}

TEST_CASE("ObjectGuid: the largest counter depends on whether the type has an entry", "[unit][guid]")
{
    CHECK(ObjectGuid::GetMaxCounter(HIGHGUID_UNIT) == 0x00FFFFFFu);
    CHECK(ObjectGuid::GetMaxCounter(HIGHGUID_GAMEOBJECT) == 0x00FFFFFFu);
    CHECK(ObjectGuid::GetMaxCounter(HIGHGUID_PLAYER) == 0xFFFFFFFFu);
    CHECK(ObjectGuid::GetMaxCounter(HIGHGUID_ITEM) == 0xFFFFFFFFu);
}

TEST_CASE("ObjectGuid: each high guid maps to its object type", "[unit][guid]")
{
    auto [high, type] = GENERATE(table<HighGuid, TypeID>({
        {HIGHGUID_ITEM, TYPEID_ITEM},
        {HIGHGUID_PLAYER, TYPEID_PLAYER},
        {HIGHGUID_UNIT, TYPEID_UNIT},
        {HIGHGUID_PET, TYPEID_UNIT},
        {HIGHGUID_GAMEOBJECT, TYPEID_GAMEOBJECT},
        {HIGHGUID_TRANSPORT, TYPEID_GAMEOBJECT},
        {HIGHGUID_MO_TRANSPORT, TYPEID_GAMEOBJECT},
        {HIGHGUID_DYNAMICOBJECT, TYPEID_DYNAMICOBJECT},
        {HIGHGUID_CORPSE, TYPEID_CORPSE},
        {HIGHGUID_GROUP, TYPEID_OBJECT},
    }));
    CAPTURE(high);
    CHECK(ObjectGuid::GetTypeId(high) == type);
}

TEST_CASE("ObjectGuid: a pet is a unit and a creature-or-pet, but not a creature", "[unit][guid]")
{
    ObjectGuid const pet(HIGHGUID_PET, 3u, 7u);

    CHECK(pet.IsPet());
    CHECK(pet.IsCreatureOrPet());
    CHECK(pet.IsUnit());
    CHECK_FALSE(pet.IsCreature());
    CHECK_FALSE(ObjectGuid(HIGHGUID_GAMEOBJECT, 1u, 1u).IsUnit());
}

TEST_CASE("ObjectGuid: the debug string names the type, entry and counter", "[unit][guid]")
{
    CHECK(ObjectGuid(HIGHGUID_UNIT, 12118u, 5u).GetString() == "Creature (Entry: 12118 Counter: 5)");
    CHECK(ObjectGuid(HIGHGUID_PET, 3u, 7u).GetString() == "Pet (Petnumber: 3 Counter: 7)");
    CHECK(ObjectGuid(HIGHGUID_ITEM, 9u).GetString() == "Item (Counter: 9)");
    CHECK(ObjectGuid().GetString() == "None (Counter: 0)");
}

TEST_CASE("ObjectGuid: written as 8 bytes and read back", "[unit][guid]")
{
    ObjectGuid const guid(HIGHGUID_UNIT, 12118u, 5u);
    ByteBuffer buf;
    buf << guid;

    CHECK(buf.size() == 8);
    ObjectGuid read;
    buf >> read;
    CHECK(read == guid);
}

TEST_CASE("ObjectGuid: written packed and read back", "[unit][guid]")
{
    ObjectGuid const guid(HIGHGUID_UNIT, 12118u, 5u);
    ByteBuffer buf;
    buf << guid.WriteAsPacked();

    CHECK(buf.size() == 6);    // mask, then bytes 0, 3, 4, 6 and 7, the ones that are not 0
    ObjectGuid read;
    buf >> read.ReadAsPacked();
    CHECK(read == guid);
}

// PackedGuid::Set moves the write position back but never shrinks the buffer, so after a
// shorter guid size() still counts the old bytes. What it writes is right: operator<< copies
// up to the write position.
TEST_CASE("PackedGuid: size is the packed length after Set", "[unit][guid][known-bug][!shouldfail]")
{
    PackedGuid packed(ObjectGuid(HIGHGUID_UNIT, 12118u, 5u));
    packed.Set(ObjectGuid(HIGHGUID_PLAYER, 1u));

    CHECK(packed.size() == 2);    // mask and one byte
}

TEST_CASE("PackedGuid: writes only the new guid after Set", "[unit][guid]")
{
    PackedGuid packed(ObjectGuid(HIGHGUID_UNIT, 12118u, 5u));
    packed.Set(ObjectGuid(HIGHGUID_PLAYER, 1u));
    ByteBuffer buf;
    buf << packed;

    CHECK(buf.size() == 2);
    CHECK(buf.readPackGUID() == 1u);
}

TEST_CASE("ObjectGuidGenerator: hands out counters in order from its start", "[unit][guid]")
{
    ObjectGuidGenerator<HIGHGUID_UNIT> generator(10);

    CHECK(generator.Generate() == 10u);
    CHECK(generator.Generate() == 11u);
    CHECK(generator.GetNextAfterMaxUsed() == 12u);
}

TEST_CASE("ObjectGuid: guids order by their raw value", "[unit][guid]")
{
    GuidSet guids {ObjectGuid(HIGHGUID_UNIT, 1u, 2u), ObjectGuid(HIGHGUID_PLAYER, 5u), ObjectGuid(HIGHGUID_ITEM, 1u)};

    std::vector<ObjectGuid> const ordered(guids.begin(), guids.end());
    CHECK(ordered == std::vector<ObjectGuid> {ObjectGuid(HIGHGUID_PLAYER, 5u), ObjectGuid(HIGHGUID_ITEM, 1u), ObjectGuid(HIGHGUID_UNIT, 1u, 2u)});
}
