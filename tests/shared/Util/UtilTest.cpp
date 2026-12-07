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

#include "Common.h"
#include "Util/Util.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

TEST_CASE("StrSplit: splits on any separator character and drops empty parts", "[unit][util]")
{
    auto [text, separators, expected] = GENERATE(table<std::string, std::string, Tokens>({
        {"a b c", " ", {"a", "b", "c"}},
        {"  a   b ", " ", {"a", "b"}},                       // runs and edges give no empty part
        {"a,b;c", ",;", {"a", "b", "c"}},                    // each character is a separator
        {"abc", " ", {"abc"}},
        {"", " ", {}},
        {"   ", " ", {}},
    }));
    CAPTURE(text, separators);
    CHECK(StrSplit(text, separators) == expected);
}

TEST_CASE("GetUInt32ValueFromArray: reads one token as a number, 0 past the end", "[unit][util]")
{
    Tokens const tokens = StrSplit("7 1065353216 x", " ");

    CHECK(GetUInt32ValueFromArray(tokens, 0) == 7u);
    CHECK(GetUInt32ValueFromArray(tokens, 2) == 0u);    // not a number
    CHECK(GetUInt32ValueFromArray(tokens, 3) == 0u);    // past the end
    CHECK(GetFloatValueFromArray(tokens, 1) == 1.0f);   // 0x3F800000 is the bit pattern of 1.0f
}

TEST_CASE("stripLineInvisibleChars: turns each run of blanks into one space", "[unit][util]")
{
    auto [text, expected] = GENERATE(table<std::string, std::string>({
        {"a  b\t\tc\n", "a b c "},
        {"\t\n a", " a"},
        {"a\7b", "a b"},                                     // bell counts as invisible
        {"abc", "abc"},
        {"", ""},
    }));
    CAPTURE(text);
    stripLineInvisibleChars(text);
    CHECK(text == expected);
}

TEST_CASE("secsToTimeString: writes days, hours, minutes and seconds that are not zero", "[unit][util]")
{
    SECTION("long text")
    {
        CHECK(secsToTimeString(0) == "0 Second(s).");
        CHECK(secsToTimeString(61) == "1 Minute(s) 1 Second(s).");
        CHECK(secsToTimeString(3600) == "1 Hour(s) ");
        CHECK(secsToTimeString(90061) == "1 Day(s) 1 Hour(s) 1 Minute(s) 1 Second(s).");   // 86400 + 3600 + 60 + 1
    }
    SECTION("short text")
    {
        CHECK(secsToTimeString(59, true) == "59s");
        CHECK(secsToTimeString(90061, true) == "1d1h1m1s");
        CHECK(secsToTimeString(86400, true) == "1d");
    }
    SECTION("hours only")
    {
        CHECK(secsToTimeString(7260, false, true) == "2 Hour(s) ");    // the 1 minute is dropped
        CHECK(secsToTimeString(120, false, true) == "0 Hour(s) ");     // hours are written even when 0
    }
}

TEST_CASE("TimeStringToSecs: adds up each number with its unit", "[unit][util]")
{
    auto [text, expected] = GENERATE(table<std::string, uint32>({
        {"1d2h3m4s", 93784u},    // 86400 + 7200 + 180 + 4
        {"90m", 5400u},
        {"2h30", 7200u},         // a number with no unit after it is dropped
        {"30", 0u},
        {"1x", 0u},              // an unknown unit makes the whole string invalid
        {"", 0u},
    }));
    CAPTURE(text);
    CHECK(TimeStringToSecs(text) == expected);
}

TEST_CASE("ApplyModUInt32Var: adds or takes away a value and stops at 0", "[unit][util]")
{
    auto [start, value, apply, expected] = GENERATE(table<uint32, int32, bool, uint32>({
        {10, 5, true, 15},
        {10, 5, false, 5},
        {3, 5, false, 0},
        {3, -5, true, 0},
    }));
    CAPTURE(start, value, apply);
    uint32 var = start;
    ApplyModUInt32Var(var, value, apply);
    CHECK(var == expected);
}

TEST_CASE("ApplyModFloatVar: adds or takes away a value and stops at 0", "[unit][util]")
{
    float var = 1.5f;
    ApplyModFloatVar(var, 2.0f, true);
    CHECK(var == 3.5f);
    ApplyModFloatVar(var, 5.0f, false);
    CHECK(var == 0.0f);
}

TEST_CASE("ApplyPercentModFloatVar: applying and removing a percentage gives the start back", "[unit][util]")
{
    SECTION("+50% then removed")
    {
        float var = 100.0f;
        ApplyPercentModFloatVar(var, 50.0f, true);
        CHECK(var == 150.0f);
        ApplyPercentModFloatVar(var, 50.0f, false);
        CHECK(var == 100.0f);
    }
    SECTION("-100% is treated as -99.99%, so the value never becomes 0 and can be restored")
    {
        float var = 100.0f;
        ApplyPercentModFloatVar(var, -100.0f, true);
        CHECK(var > 0.0f);
        CHECK(var < 0.011f);    // 100 * 0.01 / 100 = 0.01
    }
}

TEST_CASE("utf8length: counts characters, not bytes", "[unit][util]")
{
    std::string ascii = "abc";
    std::string umlauts = "\xC3\xA4\xC3\xB6";    // "äö", two bytes each
    std::string broken = "a\xFF";

    CHECK(utf8length(ascii) == 3);
    CHECK(utf8length(umlauts) == 2);
    CHECK(utf8length(broken) == 0);
    CHECK(broken.empty());                        // an invalid string is cleared
}

TEST_CASE("utf8limit: cuts to a byte count without splitting a character", "[unit][util]")
{
    SECTION("a cut between characters keeps the byte count")
    {
        std::string text = "abc";
        CHECK(utf8limit(text, 2) == 2);
        CHECK(text == "ab");
    }
    SECTION("a cut inside a character drops the whole character")
    {
        std::string text = "a\xC3\xA4";           // "aä"
        CHECK(utf8limit(text, 2) == 1);
        CHECK(text == "a");
    }
    SECTION("a string that fits is left as it is")
    {
        std::string text = "abc";
        utf8limit(text, 10);
        CHECK(text == "abc");
    }
}

TEST_CASE("utf8truncate: keeps the first characters", "[unit][util]")
{
    std::string text = "\xC3\xA4\xC3\xB6\xC3\xBC";    // "äöü"
    utf8truncate(text, 2);
    CHECK(text == "\xC3\xA4\xC3\xB6");
}
