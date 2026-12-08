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

TEST_CASE("CombatManager: the evade timer is evade mode, with regen only in its last 5 seconds", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    TestCreature& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    boss.SetInCombatWith(&raider);
    CombatManager& combat = boss.GetCombatManager();
    REQUIRE_FALSE(combat.IsInEvadeMode());

    combat.StartEvadeTimer();
    CHECK(combat.IsInEvadeMode());
    CHECK_FALSE(combat.IsEvadeRegen());

    combat.Update(4'999);
    CHECK_FALSE(combat.IsEvadeRegen());

    combat.Update(1);
    // 10 s - 5 s left
    CHECK(combat.IsEvadeRegen());
    CHECK(combat.GetEvadeState() == EVADE_NONE);
}

TEST_CASE("CombatManager: the evade timer does not run out of combat", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    CombatManager& combat = boss.GetCombatManager();

    combat.StartEvadeTimer();
    combat.Update(6'000);

    CHECK_FALSE(combat.IsEvadeRegen());
}

TEST_CASE("CombatManager::StopEvade stops the timer before the evade state", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    CombatManager& combat = boss.GetCombatManager();
    combat.SetEvadeState(EVADE_HOME);
    combat.StartEvadeTimer();

    combat.StopEvade();
    CHECK(combat.IsEvadingHome());

    combat.StopEvade();
    CHECK_FALSE(combat.IsInEvadeMode());
}

TEST_CASE("CombatManager: evading home orders the AI home and back", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    CombatManager& combat = boss.GetCombatManager();

    combat.SetEvadeState(EVADE_HOME);
    CHECK(combat.IsEvadingHome());
    CHECK(combat.IsEvadeRegen());
    CHECK(boss.AI()->GetAIOrder() == ORDER_EVADE);

    combat.SetEvadeState(EVADE_NONE);
    CHECK_FALSE(combat.IsInEvadeMode());
    CHECK(boss.AI()->GetAIOrder() == ORDER_NONE);
}

TEST_CASE("CombatManager: a pvp combat timer is 5 seconds, a pve one is the pursuit time", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    CombatManager& combat = boss.GetCombatManager();

    combat.TriggerCombatTimer(true);
    CHECK(combat.GetCombatTimer() == 5'000);

    // the scene builder sets no pursuit time
    combat.TriggerCombatTimer(false);
    CHECK(combat.GetCombatTimer() == 0);

    combat.TriggerCombatTimer(uint32(12'000));
    CHECK(combat.GetCombatTimer() == 12'000);

    combat.StopCombatTimer();
    CHECK(combat.GetCombatTimer() == 0);
}

TEST_CASE("CombatManager: the combat timer runs down in combat unless leashing is disabled", "[world][combat]")
{
    Scene scene;
    TestCreature& boss = scene.Creature("Boss").Spawn();
    TestCreature& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    boss.SetInCombatWith(&raider);
    CombatManager& combat = boss.GetCombatManager();
    combat.TriggerCombatTimer(uint32(3'000));

    combat.Update(1'000);
    CHECK(combat.GetCombatTimer() == 2'000);

    combat.SetLeashingDisable(true);
    combat.Update(1'000);
    CHECK(combat.GetCombatTimer() == 2'000);
}
