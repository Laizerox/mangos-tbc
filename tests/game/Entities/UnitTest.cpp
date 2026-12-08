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
#include "support/world/ScopedConfig.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <set>

using namespace MaNGOS::Test;

namespace
{
    // Two test forms: a cat form that drops the weapon and sets its own attack speed, and a
    // battle stance that only changes the action bar.
    SpellShapeshiftFormEntry FormRow(uint32 form, uint32 flags, uint32 attackSpeed)
    {
        SpellShapeshiftFormEntry row {};
        row.ID = form;
        row.flags1 = flags;
        row.attackSpeed = attackSpeed;
        return row;
    }

    struct ShapeshiftScene
    {
            ScopedDbcRows<SpellShapeshiftFormEntry> forms {sSpellShapeshiftFormStore,
                {FormRow(FORM_CAT, SHAPESHIFT_FLAG_DONT_USE_WEAPON, 1000), FormRow(FORM_BATTLESTANCE, SHAPESHIFT_FLAG_STANCE, 0)}};
            Scene scene;
            TestCreature& unit = scene.Creature("Shifter").Spawn();
    };
}

TEST_CASE("Unit: with no form a unit is not shapeshifted", "[world][shapeshift]")
{
    ShapeshiftScene s;

    CHECK_FALSE(s.unit.IsShapeShifted());
    CHECK_FALSE(s.unit.IsNoWeaponShapeShift());
    CHECK_FALSE(s.unit.IsAttackSpeedOverridenShapeShift());
    CHECK_FALSE(s.unit.IsInDisallowedMountForm());
}

TEST_CASE("Unit: a form is a shapeshift unless the form row is a stance", "[world][shapeshift]")
{
    ShapeshiftScene s;

    s.unit.SetShapeshiftForm(FORM_CAT);
    CHECK(s.unit.IsShapeShifted());
    CHECK(s.unit.IsNoWeaponShapeShift());
    CHECK(s.unit.IsAttackSpeedOverridenShapeShift());

    s.unit.SetShapeshiftForm(FORM_BATTLESTANCE);
    CHECK_FALSE(s.unit.IsShapeShifted());
    CHECK_FALSE(s.unit.IsNoWeaponShapeShift());
    CHECK_FALSE(s.unit.IsAttackSpeedOverridenShapeShift());
}

TEST_CASE("Unit: a form with no row in the store is not a shapeshift", "[world][shapeshift]")
{
    ShapeshiftScene s;

    s.unit.SetShapeshiftForm(FORM_TRAVEL);
    CHECK_FALSE(s.unit.IsShapeShifted());
    CHECK_FALSE(s.unit.IsNoWeaponShapeShift());
}

TEST_CASE("Unit: stances, shadow form and stealth allow mounting, other forms do not", "[world][shapeshift]")
{
    ShapeshiftScene s;

    s.unit.SetShapeshiftForm(FORM_BATTLESTANCE);
    CHECK_FALSE(s.unit.IsInDisallowedMountForm());
    s.unit.SetShapeshiftForm(FORM_STEALTH);
    CHECK_FALSE(s.unit.IsInDisallowedMountForm());
    s.unit.SetShapeshiftForm(FORM_CAT);
    CHECK(s.unit.IsInDisallowedMountForm());
    s.unit.SetShapeshiftForm(FORM_TRAVEL);
    CHECK(s.unit.IsInDisallowedMountForm());
}

TEST_CASE("Unit: health stays within the maximum", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").SetHealth(1000).Spawn();
    REQUIRE(unit.GetMaxHealth() == 1000);

    unit.SetHealth(1500);
    CHECK(unit.GetHealth() == 1000);

    unit.SetHealth(400);
    unit.SetMaxHealth(300);
    CHECK(unit.GetHealth() == 300);

    unit.SetMaxHealth(800);
    CHECK(unit.GetHealth() == 300);
}

TEST_CASE("Unit::ModifyHealth returns the change it made, clamped at zero and the maximum", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").SetHealth(1000).Spawn();
    unit.SetHealth(600);

    CHECK(unit.ModifyHealth(0) == 0);
    CHECK(unit.ModifyHealth(300) == 300);
    CHECK(unit.GetHealth() == 900);
    CHECK(unit.ModifyHealth(500) == 100);
    CHECK(unit.GetHealth() == 1000);
    CHECK(unit.ModifyHealth(-1200) == -1000);
    CHECK(unit.GetHealth() == 0);
}

TEST_CASE("Unit::SetHealthPercent rounds down", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").SetHealth(999).Spawn();

    unit.SetHealthPercent(50.0f);
    // 999 * 50 / 100 = 499.5
    CHECK(unit.GetHealth() == 499);
}

TEST_CASE("Unit: power stays within the maximum and ModifyPower returns the change", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Caster").Spawn();
    unit.SetMaxPower(POWER_MANA, 1000);
    unit.SetPower(POWER_MANA, 1500);
    CHECK(unit.GetPower(POWER_MANA) == 1000);

    CHECK(unit.ModifyPower(POWER_MANA, -250) == -250);
    CHECK(unit.GetPower(POWER_MANA) == 750);
    CHECK(unit.ModifyPower(POWER_MANA, 400) == 250);
    CHECK(unit.ModifyPower(POWER_MANA, -2000) == -1000);
    CHECK(unit.GetPower(POWER_MANA) == 0);

    unit.SetPower(POWER_MANA, 600);
    unit.SetMaxPower(POWER_MANA, 400);
    CHECK(unit.GetPower(POWER_MANA) == 400);
}

TEST_CASE("Unit::GetPowerPercent is zero with no maximum", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Caster").Spawn();
    unit.SetMaxPower(POWER_RAGE, 0);
    CHECK(unit.GetPowerPercent(POWER_RAGE) == 0.0f);

    unit.SetMaxPower(POWER_RAGE, 1000);
    unit.SetPower(POWER_RAGE, 250);
    CHECK(unit.GetPowerPercent(POWER_RAGE) == 25.0f);
}

TEST_CASE("Unit::ApplyAttackTimePercentMod changes the swing time, not the base attack time", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    TestCreature& unit = scene.Creature("Fighter").Spawn();
    auto swingTime = [&unit]
    {
        return unit.GetFloatValue(static_cast<uint16>(UNIT_FIELD_BASEATTACKTIME) + static_cast<uint16>(BASE_ATTACK));
    };
    unit.SetAttackTime(BASE_ATTACK, 2000);

    SECTION("25% haste")
    {
        unit.ApplyAttackTimePercentMod(BASE_ATTACK, 25.0f, true);
        // 2000 * 100 / 125
        CHECK_THAT(swingTime(), WithinAbs(1600.0, 0.01));
        CHECK(unit.GetAttackTime(BASE_ATTACK) == 2000);

        unit.ApplyAttackTimePercentMod(BASE_ATTACK, 25.0f, false);
        CHECK_THAT(swingTime(), WithinAbs(2000.0, 0.01));
    }
    SECTION("50% slow")
    {
        unit.ApplyAttackTimePercentMod(BASE_ATTACK, -50.0f, true);
        // 2000 * 150 / 100
        CHECK_THAT(swingTime(), WithinAbs(3000.0, 0.01));

        unit.ApplyAttackTimePercentMod(BASE_ATTACK, -50.0f, false);
        CHECK_THAT(swingTime(), WithinAbs(2000.0, 0.01));
    }
}

TEST_CASE("Unit::ApplyAttackTimePercentMod moves the running swing timer by the change", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Fighter").Spawn();
    unit.SetAttackTime(BASE_ATTACK, 2000);

    unit.setAttackTimer(BASE_ATTACK, 1000);
    unit.ApplyAttackTimePercentMod(BASE_ATTACK, 25.0f, true);
    // the swing got 400 ms shorter
    CHECK(unit.getAttackTimer(BASE_ATTACK) == 600);
    unit.ApplyAttackTimePercentMod(BASE_ATTACK, 25.0f, false);

    unit.setAttackTimer(BASE_ATTACK, 100);
    unit.ApplyAttackTimePercentMod(BASE_ATTACK, 25.0f, true);
    CHECK(unit.getAttackTimer(BASE_ATTACK) == 0);
}

TEST_CASE("Unit::HandleStatModifier combines base, base percent, total and total percent", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    // Creature::UpdateEntry turns this on; the scene builds the creature without it
    unit.SetCanModifyStats(true);
    REQUIRE(unit.GetResistance(SPELL_SCHOOL_FIRE) == 0);

    CHECK(unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, BASE_VALUE, 100.0f, true));
    CHECK(unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, BASE_PCT, 50.0f, true));
    CHECK(unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, TOTAL_VALUE, 20.0f, true));
    CHECK(unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, TOTAL_PCT, -50.0f, true));

    // ((0 + 100) * 1.5 + 20) * 0.5
    CHECK(unit.GetTotalResistanceValue(SPELL_SCHOOL_FIRE) == 85.0f);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 85);

    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, TOTAL_PCT, -50.0f, false);
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, TOTAL_VALUE, 20.0f, false);
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, BASE_PCT, 50.0f, false);
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FIRE, BASE_VALUE, 100.0f, false);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 0);
}

TEST_CASE("Unit: a -100% total modifier zeroes the value and can be removed again", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FROST, BASE_VALUE, 60.0f, true);

    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FROST, TOTAL_PCT, -100.0f, true);
    CHECK(unit.GetModifierValue(UNIT_MOD_RESISTANCE_FROST, TOTAL_PCT) == 0.0f);
    CHECK(unit.GetTotalResistanceValue(SPELL_SCHOOL_FROST) == 0.0f);

    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FROST, TOTAL_PCT, -100.0f, false);
    CHECK(unit.GetModifierValue(UNIT_MOD_RESISTANCE_FROST, TOTAL_PCT) == 1.0f);
    CHECK(unit.GetTotalResistanceValue(SPELL_SCHOOL_FROST) == 60.0f);
}

TEST_CASE("Unit: auras do not push a resistance below zero", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);

    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_SHADOW, BASE_VALUE, -50.0f, true);

    CHECK(unit.GetTotalResistanceValue(SPELL_SCHOOL_SHADOW) == 0.0f);
    CHECK(unit.GetResistance(SPELL_SCHOOL_SHADOW) == 0);
}

TEST_CASE("Unit::HandleStatModifier rejects an unknown modifier group", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();

    CHECK_FALSE(unit.HandleStatModifier(UNIT_MOD_END, BASE_VALUE, 10.0f, true));
    CHECK(unit.GetModifierValue(UNIT_MOD_END, BASE_VALUE) == 0.0f);
}

TEST_CASE("Unit::ApplyCastTimePercentMod scales the cast speed field", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    TestCreature& unit = scene.Creature("Caster").Spawn();
    REQUIRE(unit.GetFloatValue(UNIT_MOD_CAST_SPEED) == 1.0f);

    unit.ApplyCastTimePercentMod(25.0f, true);
    // 1 * 100 / 125
    CHECK_THAT(unit.GetFloatValue(UNIT_MOD_CAST_SPEED), WithinAbs(0.8, 0.0001));

    unit.ApplyCastTimePercentMod(25.0f, false);
    CHECK_THAT(unit.GetFloatValue(UNIT_MOD_CAST_SPEED), WithinAbs(1.0, 0.0001));
}

TEST_CASE("Unit::HandleStatModifier stores the modifier but updates no field while stats are locked", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(false);

    CHECK_FALSE(unit.HandleStatModifier(UNIT_MOD_RESISTANCE_NATURE, BASE_VALUE, 40.0f, true));
    CHECK(unit.GetModifierValue(UNIT_MOD_RESISTANCE_NATURE, BASE_VALUE) == 40.0f);
    CHECK(unit.GetResistance(SPELL_SCHOOL_NATURE) == 0);
}

TEST_CASE("Unit: a stat percent modifier scales the create stat", "[world][unit]")
{
    Scene scene;
    TestCreature& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateStat(STAT_AGILITY, 40.0f);

    unit.HandleStatModifier(UNIT_MOD_STAT_AGILITY, BASE_VALUE, 20.0f, true);
    unit.HandleStatModifier(UNIT_MOD_STAT_AGILITY, TOTAL_PCT, 50.0f, true);

    // (40 + 20) * 1.5
    CHECK(unit.GetTotalStatValue(STAT_AGILITY) == 90.0f);
    CHECK(unit.GetStat(STAT_AGILITY) == 90.0f);
}

TEST_CASE("Unit: a creature's spell damage is scaled by the spell damage rate of its rank", "[world][unit]")
{
    ScopedConfig eliteRate(CONFIG_FLOAT_RATE_CREATURE_ELITE_ELITE_SPELLDAMAGE, 2.0f);
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    auto& elite = scene.Creature("Elite").SetElite(CREATURE_ELITE_ELITE).Spawn();
    auto& normal = scene.Creature("Normal").SetPositionNear(elite, 5.0f).Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(elite, 10.0f).Spawn();

    REQUIRE(scene.Cast(elite, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(raider.GetHealth() == 9'600);

    REQUIRE(scene.Cast(normal, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    // the normal rank rate stays at its default of 1
    CHECK(raider.GetHealth() == 9'400);
}

TEST_CASE("Unit: crushing blows start at 15% at 15 skill over the victim's defense", "[world][unit]")
{
    // 15% at a deficit of 15, then 2% per extra point (Unit::CalculateEffectiveCrushChance)
    Scene scene;
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& sameLevel = scene.Creature("Level 60").SetLevel(60).SetPositionNear(raider, 2.0f).Spawn();
    auto& twoAbove = scene.Creature("Level 62").SetLevel(62).SetPositionNear(raider, 2.0f).Spawn();
    auto& threeAbove = scene.Creature("Level 63").SetLevel(63).SetPositionNear(raider, 2.0f).Spawn();
    auto& fourAbove = scene.Creature("Level 64").SetLevel(64).SetPositionNear(raider, 2.0f).Spawn();

    CHECK(sameLevel.CalculateEffectiveCrushChance(&raider, BASE_ATTACK) == 0.0f);
    CHECK(twoAbove.CalculateEffectiveCrushChance(&raider, BASE_ATTACK) == 0.0f);
    CHECK(threeAbove.CalculateEffectiveCrushChance(&raider, BASE_ATTACK) == 15.0f);
    CHECK(fourAbove.CalculateEffectiveCrushChance(&raider, BASE_ATTACK) == 25.0f);
}

TEST_CASE("Unit: a world boss fights three levels above its target", "[world][unit]")
{
    Scene scene;
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetLevel(70).Spawn();
    auto& boss = scene.Creature("Boss").SetLevel(73).SetElite(CREATURE_ELITE_WORLDBOSS).SetPositionNear(raider, 2.0f).Spawn();

    CHECK(boss.GetLevelForTarget(&raider) == 73);
    // 365 weapon skill against 350 defense
    CHECK(boss.CalculateEffectiveCrushChance(&raider, BASE_ATTACK) == 15.0f);
}

TEST_CASE("Unit: glancing blows are 10% plus the defense over the attacker's weapon skill", "[world][unit]")
{
    Scene scene;
    auto& attacker = scene.Creature("Attacker").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& sameLevel = scene.Creature("Level 60").SetLevel(60).SetPositionNear(attacker, 2.0f).Spawn();
    auto& threeAbove = scene.Creature("Level 63").SetLevel(63).SetPositionNear(attacker, 2.0f).Spawn();

    CHECK(attacker.CalculateEffectiveGlanceChance(&sameLevel, BASE_ATTACK) == 10.0f);
    // 10 + (315 - 300)
    CHECK(attacker.CalculateEffectiveGlanceChance(&threeAbove, BASE_ATTACK) == 25.0f);
}

TEST_CASE("Unit: a creature has 5% base dodge, parry and block", "[world][unit]")
{
    Scene scene;
    auto& unit = scene.Creature("Target").Spawn();

    CHECK(unit.GetDodgeChance() == 5.0f);
    CHECK(unit.GetParryChance() == 5.0f);
    CHECK(unit.GetBlockChance() == 5.0f);
}

TEST_CASE("Unit: melee against a mob three levels higher misses 9%, is dodged 6.5% and parried 14%", "[world][unit]")
{
    // 300 weapon skill against 315 defense, the pre-WotLK NPC bonuses in Unit::CalculateEffective*Chance
    Scene scene;
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& boss = scene.Creature("Level 63").SetLevel(63).SetPositionNear(raider, 2.0f).Spawn();

    // 5 + 10 * 0.1 + 5 * 0.2 + 5 * 0.4
    CHECK_THAT(raider.CalculateEffectiveMissChance(&boss, BASE_ATTACK, nullptr), Catch::Matchers::WithinAbs(9.0, 0.0001));
    // 5 + 15 * 0.1
    CHECK_THAT(boss.CalculateEffectiveDodgeChance(&raider, BASE_ATTACK, nullptr), Catch::Matchers::WithinAbs(6.5, 0.0001));
    // 5 + 15 * 0.6
    CHECK_THAT(boss.CalculateEffectiveParryChance(&raider, BASE_ATTACK, nullptr), Catch::Matchers::WithinAbs(14.0, 0.0001));
}

TEST_CASE("Unit: melee against the same level misses, is dodged and parried 5%", "[world][unit]")
{
    Scene scene;
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& mob = scene.Creature("Level 60").SetLevel(60).SetPositionNear(raider, 2.0f).Spawn();

    CHECK(raider.CalculateEffectiveMissChance(&mob, BASE_ATTACK, nullptr) == 5.0f);
    CHECK(mob.CalculateEffectiveDodgeChance(&raider, BASE_ATTACK, nullptr) == 5.0f);
    CHECK(mob.CalculateEffectiveParryChance(&raider, BASE_ATTACK, nullptr) == 5.0f);
    CHECK(mob.CalculateEffectiveParryChance(&raider, RANGED_ATTACK, nullptr) == 0.0f);
}

TEST_CASE("Unit: spells miss 4% at the same level and 17% against a mob three levels higher", "[world][unit]")
{
    // 1% per level up to 2 levels, then 11% per level against NPCs (Unit::CalculateSpellMissChance)
    Scene scene;
    SpellRow& bolt = scene.AddSpell(1228).SetDirectDamage(200);
    bolt.GetEntry().AttributesEx3 = 0;    // the row default is always hit
    auto& caster = scene.Creature("Caster").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto missAgainst = [&](uint32 level)
    {
        auto& mob = scene.Creature("Mob").SetLevel(level).SetPositionNear(caster, 10.0f).Spawn();
        return caster.CalculateSpellMissChance(&mob, SPELL_SCHOOL_MASK_SHADOW, &bolt.GetEntry());
    };

    CHECK(missAgainst(60) == 4.0f);
    CHECK(missAgainst(61) == 5.0f);
    CHECK(missAgainst(62) == 6.0f);
    CHECK(missAgainst(63) == 17.0f);
    CHECK(missAgainst(64) == 28.0f);
    // never below the 1% that cannot be avoided
    CHECK(missAgainst(50) == 1.0f);
}

TEST_CASE("Unit: an always hit spell cannot miss", "[world][unit]")
{
    Scene scene;
    SpellRow& bolt = scene.AddSpell(1228).SetDirectDamage(200);
    auto& caster = scene.Creature("Caster").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& mob = scene.Creature("Mob").SetLevel(63).SetPositionNear(caster, 10.0f).Spawn();
    REQUIRE(bolt.GetEntry().HasAttribute(SPELL_ATTR_EX3_ALWAYS_HIT));

    CHECK(caster.CalculateSpellMissChance(&mob, SPELL_SCHOOL_MASK_SHADOW, &bolt.GetEntry()) == 0.0f);
}

TEST_CASE("Unit: armor reduction is armor / (armor + 85 * level + 400), level scaled above 59", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    auto& level50 = scene.Creature("Level 50").SetLevel(50).Spawn();
    auto& level70 = scene.Creature("Level 70").SetLevel(70).SetPositionNear(level50, 2.0f).Spawn();
    auto& victim = scene.Creature("Victim").SetSide(Side::Raid).SetPositionNear(level50, 2.0f).Spawn();

    SECTION("level 50: 4650 armor halves the damage")
    {
        // 85 * 50 + 400 = 4650
        victim.SetArmor(4650);
        CHECK_THAT(Unit::CalcArmorReducedDamage(&level50, &victim, 1000.0f), WithinAbs(500.0, 0.01));
    }
    SECTION("level 70 counts as 119.5: 10557.5 armor halves the damage")
    {
        // 70 + 4.5 * (70 - 59) = 119.5, and 85 * 119.5 + 400 = 10557.5
        victim.SetArmor(10558);
        CHECK_THAT(Unit::CalcArmorReducedDamage(&level70, &victim, 1000.0f), WithinAbs(500.0, 0.05));
    }
    SECTION("the reduction stops at 75%")
    {
        victim.SetArmor(1'000'000);
        CHECK_THAT(Unit::CalcArmorReducedDamage(&level70, &victim, 1000.0f), WithinAbs(250.0, 0.01));
    }
    SECTION("no armor, no reduction")
    {
        victim.SetArmor(0);
        CHECK_THAT(Unit::CalcArmorReducedDamage(&level70, &victim, 1000.0f), WithinAbs(1000.0, 0.01));
    }
}

TEST_CASE("Unit: a creature's melee crit is 5%, 1% less per level the target has over it", "[world][unit]")
{
    Scene scene;
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& sameLevel = scene.Creature("Level 60").SetLevel(60).SetPositionNear(raider, 2.0f).Spawn();
    auto& threeAbove = scene.Creature("Level 63").SetLevel(63).SetPositionNear(raider, 2.0f).Spawn();

    CHECK(raider.CalculateEffectiveCritChance(&sameLevel, BASE_ATTACK, nullptr) == 5.0f);
    // 5 + (300 - 315) * 0.2
    CHECK_THAT(raider.CalculateEffectiveCritChance(&threeAbove, BASE_ATTACK, nullptr), Catch::Matchers::WithinAbs(2.0, 0.0001));
}

TEST_CASE("Unit: magic resistance percent is resistance / attacker skill * 75%", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    auto& caster = scene.Creature("Caster").SetLevel(60).Spawn();
    auto& target = scene.Creature("Target").SetSide(Side::Raid).SetLevel(60).SetPositionNear(caster, 10.0f).Spawn();
    target.SetResistance(SPELL_SCHOOL_FIRE, 150);
    target.SetResistance(SPELL_SCHOOL_HOLY, 300);

    // 150 / 300 * 100 * 0.75
    CHECK_THAT(target.CalculateEffectiveMagicResistancePercent(&caster, SPELL_SCHOOL_MASK_FIRE), WithinAbs(37.5, 0.0001));
    // holy resistance is never used, and physical damage ignores resistances
    CHECK(target.CalculateEffectiveMagicResistancePercent(&caster, SPELL_SCHOOL_MASK_HOLY) == 0.0f);
    CHECK(target.CalculateEffectiveMagicResistancePercent(&caster, SPELL_SCHOOL_MASK_NORMAL) == 0.0f);

    target.SetResistance(SPELL_SCHOOL_FIRE, 1000);
    CHECK(target.CalculateEffectiveMagicResistancePercent(&caster, SPELL_SCHOOL_MASK_FIRE) == 75.0f);
}

TEST_CASE("Unit: a mob above the caster's level resists 0.4% per skill point of difference", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    auto& caster = scene.Creature("Caster").SetSide(Side::Raid).SetLevel(60).Spawn();
    auto& mob = scene.Creature("Level 63").SetLevel(63).SetPositionNear(caster, 10.0f).Spawn();

    // 0.4 * (315 - 300)
    CHECK_THAT(mob.CalculateEffectiveMagicResistancePercent(&caster, SPELL_SCHOOL_MASK_FIRE), WithinAbs(6.0, 0.0001));
}

TEST_CASE("Unit: a multi-school spell uses the lowest resistance of its schools", "[world][unit]")
{
    Scene scene;
    auto& caster = scene.Creature("Caster").SetLevel(60).Spawn();
    auto& target = scene.Creature("Target").SetSide(Side::Raid).SetLevel(60).SetPositionNear(caster, 10.0f).Spawn();
    SpellSchoolMask const frostfire = SpellSchoolMask(SPELL_SCHOOL_MASK_FIRE | SPELL_SCHOOL_MASK_FROST);

    target.SetResistance(SPELL_SCHOOL_FIRE, 300);
    target.SetResistance(SPELL_SCHOOL_FROST, 0);
    CHECK(target.CalculateEffectiveMagicResistancePercent(&caster, frostfire) == 0.0f);
}

TEST_CASE("Unit: a multi-school spell uses the lowest resistance even when the first school has none",
    "[world][unit][known-bug][!shouldfail]")
{
    // CalculateEffectiveMagicResistancePercent treats a resistance of 0 as "none picked yet", so a 0 in
    // the first school (fire comes before frost) is replaced by the higher frost resistance.
    Scene scene;
    auto& caster = scene.Creature("Caster").SetLevel(60).Spawn();
    auto& target = scene.Creature("Target").SetSide(Side::Raid).SetLevel(60).SetPositionNear(caster, 10.0f).Spawn();
    SpellSchoolMask const frostfire = SpellSchoolMask(SPELL_SCHOOL_MASK_FIRE | SPELL_SCHOOL_MASK_FROST);

    target.SetResistance(SPELL_SCHOOL_FIRE, 0);
    target.SetResistance(SPELL_SCHOOL_FROST, 300);
    CHECK(target.CalculateEffectiveMagicResistancePercent(&caster, frostfire) == 0.0f);
}

TEST_CASE("Unit: a partial resist roll resists a quarter, half or three quarters", "[world][unit][known-bug][!shouldfail]")
{
    // RollMagicResistanceMultiplierOutcomeAgainst returns portion / NUM_SPELL_PARTIAL_RESISTS (5) and lets the
    // 100% outcome through, so rolls come out as 20%, 40%, 60% and 80%. The code before commit 58ff90b7a
    // divided by NUM_SPELL_PARTIAL_RESISTS - 1.
    Scene scene;
    auto& caster = scene.Creature("Caster").SetLevel(60).Spawn();
    auto& target = scene.Creature("Target").SetSide(Side::Raid).SetLevel(60).SetPositionNear(caster, 10.0f).Spawn();
    target.SetResistance(SPELL_SCHOOL_FIRE, 150);
    ScopedRandomSeed seed(42);

    std::set<float> outcomes;
    for (int i = 0; i < 2'000; ++i)
        outcomes.insert(Unit::RollMagicResistanceMultiplierOutcomeAgainst(&caster, &target, SPELL_SCHOOL_MASK_FIRE, SPELL_DIRECT_DAMAGE, false));

    for (float outcome : outcomes)
    {
        CAPTURE(outcome);
        CHECK((outcome == 0.0f || outcome == 0.25f || outcome == 0.5f || outcome == 0.75f));
    }
}

TEST_CASE("Unit: with no resistance a partial resist roll resists nothing", "[world][unit]")
{
    Scene scene;
    auto& caster = scene.Creature("Caster").SetLevel(60).Spawn();
    auto& target = scene.Creature("Target").SetSide(Side::Raid).SetLevel(60).SetPositionNear(caster, 10.0f).Spawn();
    ScopedRandomSeed seed(42);

    for (int i = 0; i < 100; ++i)
        CHECK(Unit::RollMagicResistanceMultiplierOutcomeAgainst(&caster, &target, SPELL_SCHOOL_MASK_FIRE, SPELL_DIRECT_DAMAGE, false) == 0.0f);
}

TEST_CASE("Creature: shield block value is half the level plus a twentieth of strength", "[world][unit]")
{
    Scene scene;
    auto& unit = scene.Creature("Blocker").SetLevel(60).Spawn();
    unit.SetStat(STAT_STRENGTH, 0);
    CHECK(unit.GetShieldBlockValue() == 30);

    unit.SetStat(STAT_STRENGTH, 119);
    // 30 + 119 / 20, rounded down
    CHECK(unit.GetShieldBlockValue() == 35);
}

TEST_CASE("Unit: a mob's block chance drops against higher skill but never rises against lower", "[world][unit]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    auto& mob = scene.Creature("Mob").SetLevel(60).Spawn();
    auto& lower = scene.Creature("Level 55").SetSide(Side::Raid).SetLevel(55).SetPositionNear(mob, 2.0f).Spawn();
    auto& higher = scene.Creature("Level 63").SetSide(Side::Raid).SetLevel(63).SetPositionNear(mob, 2.0f).Spawn();

    CHECK(mob.CalculateEffectiveBlockChance(&lower, BASE_ATTACK, nullptr) == 5.0f);
    // 5 + (300 - 315) * 0.04
    CHECK_THAT(mob.CalculateEffectiveBlockChance(&higher, BASE_ATTACK, nullptr), WithinAbs(4.4, 0.0001));
}

namespace
{
    std::set<MeleeHitOutcome> RollOutcomes(TestCreature& attacker, TestCreature& victim, int rolls)
    {
        std::set<MeleeHitOutcome> outcomes;
        for (int i = 0; i < rolls; ++i)
            outcomes.insert(attacker.RollMeleeOutcomeAgainst(&victim, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL));
        return outcomes;
    }
}

TEST_CASE("Unit: melee against an evading target always evades", "[world][unit]")
{
    Scene scene;
    auto& mob = scene.Creature("Mob").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(mob, 2.0f).Spawn();
    mob.GetCombatManager().SetEvadeState(EVADE_HOME);
    ScopedRandomSeed seed(7);

    CHECK(RollOutcomes(raider, mob, 200) == std::set<MeleeHitOutcome> {MELEE_HIT_EVADE});
}

TEST_CASE("Unit: an always hit attacker always lands a normal hit", "[world][unit]")
{
    Scene scene;
    auto& mob = scene.Creature("Mob").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(mob, 2.0f).Spawn();
    raider.SetAlwaysHit(true);
    ScopedRandomSeed seed(7);

    CHECK(RollOutcomes(raider, mob, 200) == std::set<MeleeHitOutcome> {MELEE_HIT_NORMAL});
}

TEST_CASE("Unit: a stunned target cannot dodge, parry or block", "[world][unit]")
{
    Scene scene;
    auto& mob = scene.Creature("Mob").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(mob, 2.0f).Spawn();
    ScopedRandomSeed seed(7);

    std::set<MeleeHitOutcome> const awake = RollOutcomes(raider, mob, 2'000);
    REQUIRE(awake.count(MELEE_HIT_DODGE));

    mob.SetStunned(true);
    std::set<MeleeHitOutcome> const stunned = RollOutcomes(raider, mob, 2'000);
    CHECK_FALSE(stunned.count(MELEE_HIT_DODGE));
    CHECK_FALSE(stunned.count(MELEE_HIT_PARRY));
    CHECK_FALSE(stunned.count(MELEE_HIT_BLOCK));
    mob.SetStunned(false);
}
