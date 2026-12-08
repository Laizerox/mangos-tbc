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

#include <catch2/catch_test_macros.hpp>

using namespace MaNGOS::Test;

namespace
{
    // A boss with one raider in melee and one at range. Threat is added directly, so no
    // threat modifier or redirection takes part.
    struct ThreatScene
    {
            Scene scene;
            TestCreature& boss = scene.Creature("Boss").Spawn();
            TestCreature& tank = scene.Creature("Tank").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
            TestCreature& mage = scene.Creature("Mage").SetSide(Side::Raid).SetPositionNear(boss, 20.0f).Spawn();
            ThreatManager& threat = boss.getThreatManager();
    };
}

TEST_CASE("ThreatManager: threat added directly is kept per target", "[world][threat]")
{
    ThreatScene s;
    REQUIRE(s.threat.isThreatListEmpty());

    s.threat.addThreatDirectly(&s.tank, 500.0f, false);
    s.threat.addThreatDirectly(&s.mage, 300.0f, false);
    s.threat.addThreatDirectly(&s.tank, 250.0f, false);

    CHECK(s.threat.getThreat(&s.tank) == 750.0f);
    CHECK(s.threat.getThreat(&s.mage) == 300.0f);
    CHECK(s.threat.GetHighestThreat() == 750.0f);
    CHECK(s.threat.getThreatList().size() == 2);
}

TEST_CASE("ThreatManager::addThreatDirectly with noNew does not add a target", "[world][threat]")
{
    ThreatScene s;

    s.threat.addThreatDirectly(&s.tank, 500.0f, true);

    CHECK_FALSE(s.threat.HasThreat(&s.tank));
    CHECK(s.threat.isThreatListEmpty());
}

TEST_CASE("ThreatManager::modifyThreatPercent scales, zeroes or removes", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.tank, 800.0f, false);

    s.threat.modifyThreatPercent(&s.tank, -50);
    CHECK(s.threat.getThreat(&s.tank) == 400.0f);

    s.threat.modifyThreatPercent(&s.tank, 25);
    CHECK(s.threat.getThreat(&s.tank) == 500.0f);

    s.threat.modifyThreatPercent(&s.tank, -100);
    CHECK(s.threat.getThreat(&s.tank) == 0.0f);
    CHECK(s.threat.HasThreat(&s.tank));

    s.threat.modifyThreatPercent(&s.tank, -101);
    CHECK_FALSE(s.threat.HasThreat(&s.tank));
}

TEST_CASE("ThreatManager: the most hated target becomes the victim", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.mage, 300.0f, false);
    s.threat.addThreatDirectly(&s.tank, 500.0f, false);

    CHECK(s.threat.getHostileTarget() == &s.tank);
}

TEST_CASE("ThreatManager: a target in melee takes over above 110% of the victim's threat", "[world][threat]")
{
    ThreatScene s;
    TestCreature& rogue = s.scene.Creature("Rogue").SetSide(Side::Raid).SetPositionNear(s.boss, 2.0f).Spawn();
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    s.threat.addThreatDirectly(&rogue, 1100.0f, false);
    CHECK(s.threat.getHostileTarget() == &s.tank);

    s.threat.addThreatDirectly(&rogue, 1.0f, false);
    CHECK(s.threat.getHostileTarget() == &rogue);
}

TEST_CASE("ThreatManager: a target at range takes over only above 130% of the victim's threat", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    s.threat.addThreatDirectly(&s.mage, 1200.0f, false);
    CHECK(s.threat.getHostileTarget() == &s.tank);

    s.threat.addThreatDirectly(&s.mage, 101.0f, false);
    CHECK(s.threat.getHostileTarget() == &s.mage);
}
