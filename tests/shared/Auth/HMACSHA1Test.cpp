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
#include "Auth/HMACSHA1.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    std::string Hex(uint8 const* digest)
    {
        std::string out;
        char byte[3];
        for (int i = 0; i < HMACSHA1::GetLength(); ++i)
        {
            std::snprintf(byte, sizeof(byte), "%02x", digest[i]);
            out += byte;
        }
        return out;
    }

    std::vector<uint8> const SixteenByteKey = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
}

// Expected digests for "Jefe" and the 20-byte 0x0b key are RFC 2202 test cases 2 and 1.
TEST_CASE("HMACSHA1: the digest of the RFC 2202 test cases", "[unit][auth]")
{
    SECTION("a key shorter than 16 bytes")
    {
        std::string const key = "Jefe";
        HMACSHA1 hmac(key.size(), reinterpret_cast<uint8 const*>(key.data()));
        hmac.UpdateData(std::string("what do ya want for nothing?"));
        hmac.Finalize();
        CHECK(Hex(hmac.GetDigest()) == "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79");
    }
    SECTION("a key longer than 16 bytes")
    {
        std::vector<uint8> const key(20, 0x0b);
        HMACSHA1 hmac(key.size(), key.data());
        hmac.UpdateData(std::string("Hi There"));
        hmac.Finalize();
        CHECK(Hex(hmac.GetDigest()) == "b617318655057264e28bc0b6fb378c8ef146be00");
    }
}

TEST_CASE("HMACSHA1: Initialize starts over with the same 16-byte key", "[unit][auth]")
{
    HMACSHA1 hmac(SixteenByteKey.size(), SixteenByteKey.data());
    hmac.UpdateData(std::string("abc"));
    hmac.Finalize();
    std::string const first = Hex(hmac.GetDigest());

    hmac.Initialize();
    hmac.UpdateData(std::string("abc"));
    hmac.Finalize();

    CHECK(first == "03e3f38a8c3ad4419f631e2d1d5fd22d82385370");
    CHECK(Hex(hmac.GetDigest()) == first);
}

TEST_CASE("HMACSHA1: a BigNumber is hashed as its little-endian bytes", "[unit][auth]")
{
    BigNumber bn(0x0102);

    SECTION("padded to a minimum size")
    {
        HMACSHA1 hmac(SixteenByteKey.size(), SixteenByteKey.data());
        hmac.UpdateBigNumber(&bn, 4);
        hmac.Finalize();
        CHECK(Hex(hmac.GetDigest()) == "e97fa8167f0f458ddca828d12cf454e370223fc6");    // HMAC of 02 01 00 00
    }
    SECTION("ComputeHash hashes and finalizes in one call")
    {
        HMACSHA1 hmac(SixteenByteKey.size(), SixteenByteKey.data());
        CHECK(Hex(hmac.ComputeHash(&bn)) == "cc6f237dd3d0d0726429f9759da23ee223a91247");    // HMAC of 02 01
    }
}
