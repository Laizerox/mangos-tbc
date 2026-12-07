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

#include "Util/ByteBuffer.h"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <limits>
#include <vector>

TEST_CASE("ByteBuffer: scalars and strings round-trip", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint32(0xDEADBEEF) << float(1.5f) << std::string("Thrall");

    uint32 u;
    float f;
    std::string s;
    buf >> u >> f >> s;

    CHECK(u == 0xDEADBEEFu);
    CHECK(f == 1.5f);     // a round trip is bit-exact
    CHECK(s == "Thrall");
    CHECK(buf.rpos() == buf.wpos());
}

TEST_CASE("ByteBuffer: a packed GUID round-trips", "[unit][bytebuffer]")
{
    auto guid = GENERATE(0ull, 1ull, 0xF130000000000001ull, 0xFFFFFFFFFFFFFFFFull);
    ByteBuffer buf;
    buf.appendPackGUID(guid);
    CHECK(buf.readPackGUID() == guid);
}

TEST_CASE("ByteBuffer: a read past the end throws", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint8(1);
    CHECK_THROWS_AS(buf.read<uint32>(), ByteBufferException);
}

namespace
{
    std::vector<uint8> Bytes(ByteBuffer const& buf) { return std::vector<uint8>(buf.contents(), buf.contents() + buf.size()); }
}

TEMPLATE_TEST_CASE("ByteBuffer: every integer type round-trips at its limits", "[unit][bytebuffer]", uint8, uint16, uint32, uint64, int8, int16, int32, int64)
{
    ByteBuffer buf;
    buf << std::numeric_limits<TestType>::min() << std::numeric_limits<TestType>::max();

    CHECK(buf.size() == 2 * sizeof(TestType));
    CHECK(buf.read<TestType>() == std::numeric_limits<TestType>::min());
    CHECK(buf.read<TestType>() == std::numeric_limits<TestType>::max());
}

TEST_CASE("ByteBuffer: values are written little-endian", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint32(0x11223344) << uint16(0xAABB);
    CHECK(Bytes(buf) == std::vector<uint8> {0x44, 0x33, 0x22, 0x11, 0xBB, 0xAA});
}

TEST_CASE("ByteBuffer: a double round-trips exactly", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << 0.1 << -1e300;
    CHECK(buf.read<double>() == 0.1);
    CHECK(buf.read<double>() == -1e300);
}

TEST_CASE("ByteBuffer: a string is written with a 0 after it and read up to the 0", "[unit][bytebuffer]")
{
    SECTION("text")
    {
        ByteBuffer buf;
        buf << std::string("Hi") << uint8(7);
        CHECK(Bytes(buf) == std::vector<uint8> {'H', 'i', 0, 7});
        std::string text;
        buf >> text;
        CHECK(text == "Hi");
        CHECK(buf.read<uint8>() == 7);
    }
    SECTION("an empty string is one 0 byte")
    {
        ByteBuffer buf;
        buf << std::string();
        CHECK(Bytes(buf) == std::vector<uint8> {0});
    }
    SECTION("a string without its 0 is read to the end")
    {
        ByteBuffer buf;
        buf.append("abc", 3);
        std::string text;
        buf >> text;
        CHECK(text == "abc");
        CHECK(buf.rpos() == 3);
    }
    SECTION("a string that is not UTF-8 throws")
    {
        ByteBuffer buf;
        buf << std::string("a\xFF");
        std::string text;
        CHECK_THROWS_AS(buf >> text, ByteBufferException);
    }
}

TEST_CASE("ByteBuffer: a failed read leaves the read position", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint16(1);

    CHECK_THROWS_AS(buf.read<uint32>(), ByteBufferException);
    CHECK(buf.rpos() == 0);
    CHECK_THROWS_AS(buf.read_skip(3), ByteBufferException);
    CHECK(buf.rpos() == 0);
    CHECK(buf.read<uint16>() == 1);
}

TEST_CASE("ByteBuffer: a read at a position does not move the read position", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint8(1) << uint8(2) << uint16(0x0403);

    CHECK(buf.read<uint16>(2) == 0x0403);
    CHECK(buf[1] == 2);
    CHECK(buf.rpos() == 0);
}

TEST_CASE("ByteBuffer: put overwrites in place and refuses to grow the buffer", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint32(0) << uint8(9);

    buf.put<uint32>(0, 0xCAFE);
    CHECK(buf.read<uint32>() == 0xCAFEu);
    CHECK(buf.size() == 5);
    CHECK_THROWS_AS(buf.put<uint32>(2, 1), ByteBufferException);
}

TEST_CASE("ByteBuffer: writing after moving the write position back overwrites", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint8(1) << uint8(2) << uint8(3);

    buf.wpos(1);
    buf << uint8(9);
    CHECK(Bytes(buf) == std::vector<uint8> {1, 9, 3});
    CHECK(buf.wpos() == 2);
}

TEST_CASE("ByteBuffer: appending a buffer copies it up to its write position", "[unit][bytebuffer]")
{
    ByteBuffer other;
    other << uint8(1) << uint8(2) << uint8(3);
    other.wpos(2);

    ByteBuffer buf;
    buf << uint8(0);
    buf.append(other);
    CHECK(Bytes(buf) == std::vector<uint8> {0, 1, 2});
}

TEST_CASE("ByteBuffer: resize, clear and move", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint32(1);
    buf.read<uint8>();

    SECTION("resize puts the write position at the end and the read position at the start")
    {
        buf.resize(10);
        CHECK(buf.size() == 10);
        CHECK(buf.wpos() == 10);
        CHECK(buf.rpos() == 0);
    }
    SECTION("clear empties the buffer and both positions")
    {
        buf.clear();
        CHECK(buf.empty());
        CHECK(buf.wpos() == 0);
        CHECK(buf.rpos() == 0);
    }
    SECTION("a moved-from buffer is empty")
    {
        ByteBuffer moved(std::move(buf));
        CHECK(moved.size() == 4);
        CHECK(moved.rpos() == 1);
        CHECK(buf.empty());
        CHECK(buf.rpos() == 0);
    }
}

TEST_CASE("ByteBuffer: a packed GUID is a mask byte and the bytes that are not 0", "[unit][bytebuffer]")
{
    SECTION("two bytes set")
    {
        ByteBuffer buf;
        buf.appendPackGUID(0x0000000100000002ull);
        CHECK(Bytes(buf) == std::vector<uint8> {0x11, 0x02, 0x01});    // bits 0 and 4: bytes 0 and 4
    }
    SECTION("guid 0 is only the mask")
    {
        ByteBuffer buf;
        buf.appendPackGUID(0);
        CHECK(Bytes(buf) == std::vector<uint8> {0x00});
    }
}

TEST_CASE("ByteBuffer: appendPackXYZ packs quarter yards into 11, 11 and 10 bits", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf.appendPackXYZ(1.0f, 2.0f, 0.5f);
    CHECK(buf.read<uint32>() == 8404996u);    // x 4, y 8 << 11, z 2 << 22: 4 + 16384 + 8388608
}

TEST_CASE("ByteBuffer: a bool is true for a byte that is not 0", "[unit][bytebuffer]")
{
    ByteBuffer buf;
    buf << uint8(0) << uint8(1);
    bool value = true;
    buf >> value;
    CHECK_FALSE(value);
    buf >> value;
    CHECK(value);
}

// operator>>(bool&) compares read<char>() > 0. Where char is signed (x86), the bytes 0x80 to 0xFF
// read as false.
TEST_CASE("ByteBuffer: a bool byte of 0x80 or more is true", "[unit][bytebuffer][known-bug][!shouldfail]")
{
    ByteBuffer buf;
    buf << uint8(0xFF);
    bool value = false;
    buf >> value;
    CHECK(value);
}
