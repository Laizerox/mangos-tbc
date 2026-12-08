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

#include "Util/ByteConverter.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstring>

namespace
{
    template<size_t N>
    std::array<uint8, N> Convert(std::array<uint8, N> bytes)
    {
        ByteConverter::convert<N>(reinterpret_cast<char*>(bytes.data()));
        return bytes;
    }
}

TEST_CASE("ByteConverter::convert reverses the bytes", "[unit][util]")
{
    CHECK(Convert<2>({0x01, 0x02}) == std::array<uint8, 2> {0x02, 0x01});
    CHECK(Convert<4>({0x01, 0x02, 0x03, 0x04}) == std::array<uint8, 4> {0x04, 0x03, 0x02, 0x01});
    CHECK(Convert<8>({1, 2, 3, 4, 5, 6, 7, 8}) == std::array<uint8, 8> {8, 7, 6, 5, 4, 3, 2, 1});
}

TEST_CASE("ByteConverter::convert keeps the centre byte of an odd size", "[unit][util]")
{
    CHECK(Convert<1>({0x01}) == std::array<uint8, 1> {0x01});
    CHECK(Convert<3>({0x01, 0x02, 0x03}) == std::array<uint8, 3> {0x03, 0x02, 0x01});
    CHECK(Convert<5>({1, 2, 3, 4, 5}) == std::array<uint8, 5> {5, 4, 3, 2, 1});
}

TEST_CASE("ByteConverter::apply swaps a value by its size", "[unit][util]")
{
    uint32 value = 0x11223344u;
    ByteConverter::apply(&value);
    CHECK(value == 0x44332211u);

    uint16 small = 0xAABBu;
    ByteConverter::apply(&small);
    CHECK(small == 0xBBAAu);

    uint64 big = 0x0102030405060708ull;
    ByteConverter::apply(&big);
    CHECK(big == 0x0807060504030201ull);
}

TEST_CASE("ByteConverter::apply twice gives the value back", "[unit][util]")
{
    float value = 1.5f;
    ByteConverter::apply(&value);
    // 1.5f is 0x3FC00000, so the swapped float holds 0x0000C03F
    uint32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    CHECK(bits == 0x0000C03Fu);

    ByteConverter::apply(&value);
    CHECK(value == 1.5f);
}

TEST_CASE("EndianConvert keeps little endian, EndianConvertReverse swaps", "[unit][util]")
{
    static_assert(MANGOS_ENDIAN == MANGOS_LITTLE_ENDIAN, "the wire format is little endian; these checks assume a little-endian host");

    uint32 value = 0x11223344u;
    EndianConvert(value);
    CHECK(value == 0x11223344u);

    EndianConvertReverse(value);
    CHECK(value == 0x44332211u);

    uint8 byte = 0x7F;
    EndianConvert(byte);
    EndianConvertReverse(byte);
    CHECK(byte == 0x7F);
}
