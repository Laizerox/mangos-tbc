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

#include "Auth/CryptoHash.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <string>

namespace
{
    template<typename Hash>
    std::string Hex(Hash& hash)
    {
        std::string out;
        char byte[3];
        for (size_t i = 0; i < Hash::GetLength(); ++i)
        {
            std::snprintf(byte, sizeof(byte), "%02x", hash.GetDigest()[i]);
            out += byte;
        }
        return out;
    }
}

// Expected digests are the published test vectors: FIPS 180 for SHA-1, RFC 1321 for MD5.
TEST_CASE("Sha1Hash: the digest of known text", "[unit][auth]")
{
    SECTION("abc")
    {
        Sha1Hash hash;
        hash.UpdateData(std::string("abc"));
        hash.Finalize();
        CHECK(Hex(hash) == "a9993e364706816aba3e25717850c26c9cd0d89d");
    }
    SECTION("nothing")
    {
        Sha1Hash hash;
        hash.Finalize();
        CHECK(Hex(hash) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    }
}

TEST_CASE("MD5Hash: the digest of known text", "[unit][auth]")
{
    MD5Hash hash;
    hash.UpdateData(std::string("abc"));
    hash.Finalize();
    CHECK(Hex(hash) == "900150983cd24fb0d6963f7d28e17f72");
}

TEST_CASE("Sha1Hash: data in parts hashes the same as in one piece", "[unit][auth]")
{
    Sha1Hash hash;
    hash.UpdateData(std::string("a"));
    hash.UpdateData(std::vector<uint8> {'b', 'c'});
    hash.Finalize();
    CHECK(Hex(hash) == "a9993e364706816aba3e25717850c26c9cd0d89d");
}

TEST_CASE("Sha1Hash: Initialize starts over", "[unit][auth]")
{
    Sha1Hash hash;
    hash.UpdateData(std::string("not this"));
    hash.Initialize();
    hash.UpdateData(std::string("abc"));
    hash.Finalize();
    CHECK(Hex(hash) == "a9993e364706816aba3e25717850c26c9cd0d89d");
}

TEST_CASE("Sha1Hash: a copy goes on from the same state on its own", "[unit][auth]")
{
    Sha1Hash original;
    original.UpdateData(std::string("ab"));
    Sha1Hash copy(original);

    original.UpdateData(std::string("c"));
    original.Finalize();
    copy.Finalize();

    CHECK(Hex(original) == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(Hex(copy) != Hex(original));
}

TEST_CASE("Sha1Hash: BigNumbers are hashed as their little-endian bytes, in order", "[unit][auth]")
{
    BigNumber first(0x0102), second(5);
    Sha1Hash hash;
    hash.UpdateBigNumbers(&first, &second, nullptr);
    hash.Finalize();
    CHECK(Hex(hash) == "8e2120e412d857714bdb75e880b264c042681941");    // SHA-1 of 02 01 05
}
