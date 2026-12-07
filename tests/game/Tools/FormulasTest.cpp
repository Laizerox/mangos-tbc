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
