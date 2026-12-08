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
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace MaNGOS::Test;

TEST_CASE("Creature: armor is the armor modifiers plus two per point of agility", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    // Creature::UpdateEntry turns this on; the scene builds the creature without it
    unit.SetCanModifyStats(true);
    REQUIRE(unit.GetArmor() == 0);

    unit.HandleStatModifier(UNIT_MOD_ARMOR, BASE_VALUE, 1000.0f, true);
    CHECK(unit.GetArmor() == 1000);

    unit.SetCreateStat(STAT_AGILITY, 60.0f);
    unit.UpdateStats(STAT_AGILITY);
    // 1000 + 60 * 2
    CHECK(unit.GetArmor() == 1120);
    // the agility part is added only while the field is written
    CHECK(unit.GetModifierValue(UNIT_MOD_ARMOR, TOTAL_VALUE) == 0.0f);
}

TEST_CASE("Unit: the first 20 stamina give 1 health each, the rest 10", "[unit][stats]")
{
    CHECK(Unit::GetHealthBonusFromStamina(0.0f) == 0.0f);
    CHECK(Unit::GetHealthBonusFromStamina(15.0f) == 15.0f);
    CHECK(Unit::GetHealthBonusFromStamina(20.0f) == 20.0f);
    // 20 + 30 * 10
    CHECK(Unit::GetHealthBonusFromStamina(50.0f) == 320.0f);
}

TEST_CASE("Unit: the first 20 intellect give 1 mana each, the rest 15", "[unit][stats]")
{
    CHECK(Unit::GetManaBonusFromIntellect(10.0f) == 10.0f);
    CHECK(Unit::GetManaBonusFromIntellect(20.0f) == 20.0f);
    // 20 + 80 * 15
    CHECK(Unit::GetManaBonusFromIntellect(100.0f) == 1220.0f);
}

TEST_CASE("Creature: max health is create health through the health modifiers", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateHealth(1000);

    unit.HandleStatModifier(UNIT_MOD_HEALTH, TOTAL_VALUE, 200.0f, true);
    CHECK(unit.GetMaxHealth() == 1200);

    unit.HandleStatModifier(UNIT_MOD_HEALTH, TOTAL_PCT, 50.0f, true);
    // (1000 + 200) * 1.5
    CHECK(unit.GetMaxHealth() == 1800);
}

TEST_CASE("Creature: stamina above the create stamina adds health", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateHealth(1000);
    unit.SetCreateStat(STAT_STAMINA, 30.0f);

    unit.HandleStatModifier(UNIT_MOD_STAT_STAMINA, BASE_VALUE, 10.0f, true);
    // bonus(40) - bonus(30) = (20 + 200) - (20 + 100)
    CHECK(unit.GetMaxHealth() == 1100);
}

TEST_CASE("Creature: a fixed max health ignores the health modifiers", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateHealth(1000);
    unit.SetFixedMaxHealth(5000);

    unit.HandleStatModifier(UNIT_MOD_HEALTH, TOTAL_PCT, 50.0f, true);

    CHECK(unit.GetMaxHealth() == 5000);
}

TEST_CASE("Unit: max mana is create mana through the mana modifiers", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Caster").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateMana(1000);

    unit.HandleStatModifier(UNIT_MOD_MANA, TOTAL_VALUE, 500.0f, true);
    CHECK(unit.GetMaxPower(POWER_MANA) == 1500);

    unit.HandleStatModifier(UNIT_MOD_MANA, BASE_PCT, 20.0f, true);
    // 1000 * 1.2 + 500
    CHECK(unit.GetMaxPower(POWER_MANA) == 1700);
}

TEST_CASE("Unit: a creature has no create rage", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Brute").Spawn();
    unit.SetCanModifyStats(true);

    unit.HandleStatModifier(UNIT_MOD_RAGE, BASE_PCT, 50.0f, true);
    CHECK(unit.GetMaxPower(POWER_RAGE) == 0);

    unit.HandleStatModifier(UNIT_MOD_RAGE, TOTAL_VALUE, 100.0f, true);
    CHECK(unit.GetMaxPower(POWER_RAGE) == 100);
}

TEST_CASE("Creature: a warrior gets two melee attack power per strength above its create strength", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Fighter").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateStat(STAT_STRENGTH, 50.0f);
    unit.UpdateStats(STAT_STRENGTH);
    REQUIRE(unit.GetInt32Value(UNIT_FIELD_ATTACK_POWER) == 0);

    unit.HandleStatModifier(UNIT_MOD_STAT_STRENGTH, BASE_VALUE, 30.0f, true);
    // (80 - 50) * 2
    CHECK(unit.GetInt32Value(UNIT_FIELD_ATTACK_POWER) == 60);
}

TEST_CASE("Creature: attack power mods and multiplier have their own fields", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    TestCreature& unit = scene.Creature("Fighter").Spawn();
    unit.SetCanModifyStats(true);

    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_VALUE, 100.0f, true);
    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_VALUE, -30.0f, true);
    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_PCT, 10.0f, true);

    CHECK(int16(unit.GetUInt16Value(UNIT_FIELD_ATTACK_POWER_MODS, 0)) == 100);
    CHECK(int16(unit.GetUInt16Value(UNIT_FIELD_ATTACK_POWER_MODS, 1)) == -30);
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_ATTACK_POWER_MULTIPLIER), WithinAbs(0.1, 0.0001));
}

TEST_CASE("Creature: melee damage is weapon damage plus attack power / 14 through the damage modifiers", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    TestCreature& unit = scene.Creature("Fighter").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetBaseWeaponDamage(BASE_ATTACK, MINDAMAGE, 100.0f);
    unit.SetBaseWeaponDamage(BASE_ATTACK, MAXDAMAGE, 200.0f);
    unit.UpdateDamagePhysical(BASE_ATTACK);
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MINDAMAGE), WithinAbs(100.0, 0.001));
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MAXDAMAGE), WithinAbs(200.0, 0.001));

    // 140 attack power adds 140 / 14 = 10
    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_VALUE, 140.0f, true);
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MINDAMAGE), WithinAbs(110.0, 0.001));
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MAXDAMAGE), WithinAbs(210.0, 0.001));

    unit.HandleStatModifier(UNIT_MOD_DAMAGE_MAINHAND, TOTAL_PCT, 50.0f, true);
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MINDAMAGE), WithinAbs(165.0, 0.001));
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MAXDAMAGE), WithinAbs(315.0, 0.001));
}

TEST_CASE("Creature: ranged damage uses ranged attack power", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    TestCreature& unit = scene.Creature("Archer").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetBaseWeaponDamage(RANGED_ATTACK, MINDAMAGE, 50.0f);
    unit.SetBaseWeaponDamage(RANGED_ATTACK, MAXDAMAGE, 70.0f);

    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER, TOTAL_VALUE, 280.0f, true);
    unit.HandleStatModifier(UNIT_MOD_ATTACK_POWER_RANGED, TOTAL_VALUE, 70.0f, true);
    // 70 / 14 = 5; the melee attack power does not count
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MINRANGEDDAMAGE), WithinAbs(55.0, 0.001));
    CHECK_THAT(unit.GetFloatValue(UNIT_FIELD_MAXRANGEDDAMAGE), WithinAbs(75.0, 0.001));
}
