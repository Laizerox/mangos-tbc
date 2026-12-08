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

#include "Auth/BigNumber.h"

#include <openssl/crypto.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace
{
    // AsHexStr and AsDecStr hand out an OpenSSL buffer the caller must free.
    std::string Hex(BigNumber const& bn)
    {
        char const* text = bn.AsHexStr();
        std::string const out(text);
        OPENSSL_free(const_cast<char*>(text));
        return out;
    }

    std::string Dec(BigNumber const& bn)
    {
        char const* text = bn.AsDecStr();
        std::string const out(text);
        OPENSSL_free(const_cast<char*>(text));
        return out;
    }
}

TEST_CASE("BigNumber: set from a 32 and a 64 bit value", "[unit][auth]")
{
    BigNumber dword;
    dword.SetDword(0xDEADBEEF);
    CHECK(dword.AsDword() == 0xDEADBEEFu);

    BigNumber qword;
    qword.SetQword(0x0000000100000002ull);
    CHECK(Hex(qword) == "0100000002");
}

// SetQword adds to the value instead of replacing it: it shifts whatever the number held.
TEST_CASE("BigNumber: SetQword replaces an earlier value", "[unit][auth][known-bug][!shouldfail]")
{
    BigNumber bn(5);
    bn.SetQword(1);
    CHECK(Hex(bn) == "01");    // reads 0500000001
}

TEST_CASE("BigNumber: hex and decimal text", "[unit][auth]")
{
    BigNumber bn;
    REQUIRE(bn.SetHexStr("1F") == 2);    // characters read

    CHECK(Hex(bn) == "1F");
    CHECK(Dec(bn) == "31");
}

TEST_CASE("BigNumber: binary is read and written little-endian", "[unit][auth]")
{
    uint8 const bytes[] = {0x01, 0x02};
    BigNumber bn;
    bn.SetBinary(bytes, 2);

    CHECK(bn.AsDword() == 0x0201u);
    CHECK(bn.GetNumBytes() == 2);
    CHECK(bn.AsByteArray() == std::vector<uint8> {0x01, 0x02});
    CHECK(bn.AsByteArray(0, false) == std::vector<uint8> {0x02, 0x01});
    CHECK(bn.AsByteArray(4) == std::vector<uint8> {0x01, 0x02, 0x00, 0x00});    // padded at the high end
}

TEST_CASE("BigNumber: arithmetic", "[unit][auth]")
{
    BigNumber seven(7), five(5), two(2);

    CHECK((seven + five).AsDword() == 12u);
    CHECK((seven - five).AsDword() == 2u);
    CHECK((seven * five).AsDword() == 35u);
    CHECK((seven / two).AsDword() == 3u);
    CHECK((seven % five).AsDword() == 2u);
    CHECK(BigNumber(2).Exp(BigNumber(10)).AsDword() == 1024u);
    CHECK(BigNumber(4).ModExp(BigNumber(13), BigNumber(497)).AsDword() == 445u);    // 4^13 = 67108864, mod 497
    CHECK(seven.AsDword() == 7u);                                                    // the operators copy
}

TEST_CASE("BigNumber: zero and copies", "[unit][auth]")
{
    BigNumber zero;
    CHECK(zero.isZero());

    BigNumber original(9);
    BigNumber copy(original);
    copy += BigNumber(1);
    CHECK(original.AsDword() == 9u);
    CHECK(copy.AsDword() == 10u);
}
