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

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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
