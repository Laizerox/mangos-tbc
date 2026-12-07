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
#include "support/catch/Matchers.h"

#include <catch2/catch_test_macros.hpp>

using namespace MaNGOS::Test;

TEST_CASE("Map: creatures added to a map are found through the grid", "[world][maps]")
{
    Scene scene;
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(boss.IsInWorld());
    CHECK(scene.GetMap().GetCreature(raider.GetObjectGuid()) == &raider);
    CHECK(boss.CanAttack(&raider));
    CHECK(raider.CanAttack(&boss));
    CHECK_THAT(boss, IsNear(raider, 10.5f));
}
