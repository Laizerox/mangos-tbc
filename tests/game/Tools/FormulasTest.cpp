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

#include "support/scene/Scene.h"
#include "Tools/Formulas.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace MaNGOS::Test;

// Level 10: base 10 * 5 + 45 = 95 (1-60 content) or 10 * 5 + 235 = 285 (61-70 content).
// Higher mob: +5% per level, capped at 4 levels. Lower mob: * (1 - diff / ZD), ZD(10) = 7.
// Gray at level 10 means more than 5 levels below.
TEST_CASE("XP: base gain by level difference", "[unit][xp]")
{
    auto [unit, mob, content, expected] = GENERATE(table<uint32, uint32, ContentLevels, float>({
        {10, 10, CONTENT_1_60, 95.0f},
        {10, 14, CONTENT_1_60, 114.0f},           // +20%
        {10, 15, CONTENT_1_60, 114.0f},           // still capped at +20%
        {10, 10, CONTENT_61_70, 285.0f},
        {10, 14, CONTENT_61_70, 342.0f},
        {10, 8, CONTENT_1_60, 95.0f * 5 / 7},     // 95 * (1 - 2 / 7)
        {10, 5, CONTENT_1_60, 95.0f * 2 / 7},     // last level that gives XP
        {10, 4, CONTENT_1_60, 0.0f},              // gray
        {1, 1, CONTENT_1_60, 50.0f},
    }));
    CAPTURE(unit, mob, content);
    // The lower-level cases are not whole numbers, and float rounding differs in the last bits.
    CHECK_THAT(MaNGOS::XP::BaseGain(unit, mob, content), Catch::Matchers::WithinAbs(expected, 0.001f));
}

TEST_CASE("XP: gain for a kill", "[world][xp]")
{
    Scene scene;

    SECTION("same level normal mob")
    {
        auto& killer = scene.Creature("Killer").SetLevel(10).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(10).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 95u);
    }
    SECTION("higher level bonus is capped at four levels")
    {
        auto& killer = scene.Creature("Killer").SetLevel(10).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(20).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 114u);
    }
    SECTION("gray mob gives nothing")
    {
        auto& killer = scene.Creature("Killer").SetLevel(30).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(10).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 0u);
    }
    SECTION("critter gives nothing")
    {
        auto& killer = scene.Creature("Killer").SetLevel(10).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(10).SetType(CREATURE_TYPE_CRITTER).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 0u);
    }
    SECTION("elite outside a dungeon doubles")
    {
        auto& killer = scene.Creature("Killer").SetLevel(10).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(10).SetElite(CREATURE_ELITE_ELITE).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 190u);
    }
    SECTION("server rate multiplies")
    {
        scene.SetConfig(CONFIG_FLOAT_RATE_XP_KILL, 3.0f);
        auto& killer = scene.Creature("Killer").SetLevel(10).Spawn();
        auto& victim = scene.Creature("Victim").SetLevel(10).Spawn();
        CHECK(MaNGOS::XP::Gain(&killer, &victim) == 285u);
    }
}

TEST_CASE("XP: a level difference is trivial past a gap that grows with level", "[unit][xp]")
{
    auto [unit, target, trivial] = GENERATE(table<uint32, uint32, bool>({
        {4, 0, false},     // levels 0-9: more than 4 below
        {5, 0, true},
        {10, 5, false},    // levels 10-19: more than 5 below
        {10, 4, true},
        {25, 19, false},   // levels 20-29: more than 6 below
        {25, 18, true},
        {30, 23, false},   // levels 30-39: more than 7 below
        {30, 22, true},
        {40, 32, false},   // levels 40 and up: more than 8 below
        {40, 31, true},
        {10, 10, false},
        {5, 10, false},    // a higher target is never trivial
    }));
    CAPTURE(unit, target);
    CHECK(MaNGOS::XP::IsTrivialLevelDifference(unit, target) == trivial);
}

TEST_CASE("XP: the quest green range grows by one every five levels from 40", "[unit][xp]")
{
    auto [level, range] = GENERATE(table<uint32, uint32>({
        {1, 4},
        {9, 4},
        {10, 5},
        {20, 6},
        {30, 7},
        {40, 8},
        {45, 9},
        {50, 10},
        {55, 11},
        {60, 12},
        {70, 12},
    }));
    CAPTURE(level);
    CHECK(MaNGOS::XP::GetQuestGreenRange(level) == range);
}

TEST_CASE("XP: the gray level below which mobs give nothing", "[unit][xp]")
{
    auto [level, gray] = GENERATE(table<uint32, uint32>({
        {5, 0},
        {6, 1},     // 6 - 5 - 0
        {10, 4},    // 10 - 5 - 1
        {39, 31},   // 39 - 5 - 3
        {40, 31},   // 40 - 1 - 8
        {59, 47},   // 59 - 1 - 11
        {60, 51},   // 60 - 9
        {70, 61},
    }));
    CAPTURE(level);
    CHECK(MaNGOS::XP::GetGrayLevel(level) == gray);
}

TEST_CASE("XP: the color of a mob level next to a player level", "[unit][xp]")
{
    auto [mob, color] = GENERATE(table<uint32, MaNGOS::XP::XPColorChar>({
        {65, MaNGOS::XP::RED},
        {64, MaNGOS::XP::ORANGE},
        {63, MaNGOS::XP::ORANGE},
        {62, MaNGOS::XP::YELLOW},
        {58, MaNGOS::XP::YELLOW},
        {57, MaNGOS::XP::GREEN},
        {52, MaNGOS::XP::GREEN},
        {51, MaNGOS::XP::GRAY},    // the gray level of 60
    }));
    CAPTURE(mob);
    CHECK(MaNGOS::XP::GetColorCode(60, mob) == color);
}

// GetColorCode compares mob_level >= pl_level - 2 in uint32. At player level 1 the subtraction
// wraps, so a mob of the player's own level is not yellow.
TEST_CASE("XP: a mob of the player's own level is yellow at level 1", "[unit][xp][known-bug][!shouldfail]")
{
    CHECK(MaNGOS::XP::GetColorCode(1, 1) == MaNGOS::XP::YELLOW);
}

TEST_CASE("XP: the zero difference by level", "[unit][xp]")
{
    auto [level, zd] = GENERATE(table<uint32, uint32>({
        {7, 5},
        {8, 6},
        {10, 7},
        {12, 8},
        {16, 9},
        {20, 11},
        {30, 12},
        {40, 13},
        {45, 14},
        {50, 15},
        {55, 16},
        {60, 17},
        {70, 17},
    }));
    CAPTURE(level);
    CHECK(MaNGOS::XP::GetZeroDifference(level) == zd);
}

TEST_CASE("XP: the group rate by group size", "[unit][xp]")
{
    auto [count, rate] = GENERATE(table<uint32, float>({
        {1, 1.0f},
        {2, 1.0f},
        {3, 1.166f},
        {4, 1.3f},
        {5, 1.4f},
        {6, 0.7f},     // 1 - 6 * 0.05: a raid of six gets half of a group of five
        {10, 0.5f},
        {25, 0.01f},   // never below 0.01
    }));
    CAPTURE(count);
    CHECK_THAT(MaNGOS::XP::xp_in_group_rate(count, false), Catch::Matchers::WithinAbs(rate, 0.0001f));
}

TEST_CASE("Honor: a kill at a level is worth the rounded-up curve", "[unit][honor]")
{
    // ceil(count * (-0.53177 + 0.59357 * e^((level + 23.54042) / 26.07859)))
    auto [level, count, honor] = GENERATE(table<uint32, uint32, float>({
        {1, 1, 1.0f},     // 0.989
        {10, 1, 2.0f},    // 1.616
        {30, 1, 5.0f},    // 4.093
        {60, 1, 15.0f},   // 14.080
        {70, 1, 21.0f},   // 20.908
        {70, 3, 63.0f},   // 62.725
    }));
    CAPTURE(level, count);
    CHECK(MaNGOS::Honor::hk_honor_at_level(level, count) == honor);
}
