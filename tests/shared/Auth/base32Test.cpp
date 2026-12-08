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

#include "Auth/base32.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

namespace
{
    // Decodes into a 64-byte buffer. Returns the bytes, or "error" for -1.
    std::string Decode(char const* encoded)
    {
        char out[64] = {};
        int const count = base32_decode(encoded, out, sizeof(out));
        return count < 0 ? "error" : std::string(out, count);
    }
}

// The pairs are from RFC 4648, section 10, without the "=" padding.
TEST_CASE("base32: decodes the RFC 4648 test vectors", "[unit][auth]")
{
    auto [encoded, decoded] = GENERATE(table<char const*, std::string>({
        {"", ""},
        {"MY", "f"},
        {"MZXQ", "fo"},
        {"MZXW6", "foo"},
        {"MZXW6YQ", "foob"},
        {"MZXW6YTB", "fooba"},
        {"MZXW6YTBOI", "foobar"},
    }));
    CAPTURE(encoded);
    CHECK(Decode(encoded) == decoded);
}

TEST_CASE("base32: lower case, spaces, hyphens and mistyped digits are accepted", "[unit][auth]")
{
    CHECK(Decode("mzxw6ytboi") == "foobar");
    CHECK(Decode("MZXW-6YTB OI\n") == "foobar");
    CHECK(Decode("MZXW6YTB0I") == "foobar");    // 0 is read as O
}

TEST_CASE("base32: any other character is an error", "[unit][auth]")
{
    CHECK(Decode("MZ!W6") == "error");
    CHECK(Decode("MZXW6YTBOI======") == "error");    // RFC 4648 padding is not accepted
}

TEST_CASE("base32: a small buffer cuts the result without a terminator", "[unit][auth]")
{
    char out[3] = {'x', 'x', 'x'};
    CHECK(base32_decode("MZXW6YTBOI", out, sizeof(out)) == 3);
    CHECK(std::string(out, 3) == "foo");
}
