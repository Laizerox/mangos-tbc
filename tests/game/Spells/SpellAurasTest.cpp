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
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace MaNGOS::Test;

TEST_CASE("Aura: a periodic damage spell ticks every period until it expires", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(19702).SetPeriodicDamage(500, 3s, 15s);
    auto& boss = scene.Creature("Boss").SetLevel(63).SetHealth(500'000).SetElite(CREATURE_ELITE_WORLDBOSS).Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 19702, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);                                  // the cast lands and the aura is applied
    REQUIRE_THAT(raider, HasAura(19702));
    CHECK_THAT(raider, IsInCombat());
    CHECK_THAT(boss, IsInCombat());

    std::vector<Milliseconds> ticks;
    uint32 lastHealth = raider.GetHealth();
    scene.OnTick([&](Milliseconds)
    {
        if (raider.GetHealth() < lastHealth)
        {
            CHECK(lastHealth - raider.GetHealth() == 500);
            ticks.push_back(scene.GetElapsed());
            lastHealth = raider.GetHealth();
        }
    });
    scene.RunFor(20s);

    REQUIRE(ticks.size() == 5);                         // 15 s / 3 s
    for (size_t i = 1; i < ticks.size(); ++i)
        CHECK(ticks[i] - ticks[i - 1] == 3s);
    CHECK_THAT(raider, HasHealth(10'000 - 5 * 500));
    CHECK_THAT(raider, !HasAura(19702));
}

namespace
{
    SpellRow& FireResistanceAura(Scene& scene, uint32 id, int32 amount, uint32 auraType)
    {
        SpellRow& row = scene.AddSpell(id).SetDuration(60s);
        row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, amount);
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = auraType;
        row.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = SPELL_SCHOOL_MASK_FIRE;
        return row;
    }
}

TEST_CASE("Aura: a resistance aura adds its amount until it is removed", "[world][spells]")
{
    Scene scene;
    FireResistanceAura(scene, 1201, 60, SPELL_AURA_MOD_RESISTANCE);
    auto& unit = scene.Creature("Target").Spawn();
    // Creature::UpdateEntry turns this on; the scene builds the creature without it
    unit.SetCanModifyStats(true);

    REQUIRE(scene.Cast(unit, 1201, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(unit, HasAura(1201));
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 60);

    unit.RemoveAurasDueToSpell(1201);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 0);
}

TEST_CASE("Aura: only the strongest exclusive resistance aura counts", "[world][spells]")
{
    Scene scene;
    FireResistanceAura(scene, 1201, 60, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE);
    FireResistanceAura(scene, 1202, 40, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);

    REQUIRE(scene.Cast(unit, 1202, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 40);

    REQUIRE(scene.Cast(unit, 1201, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(unit, HasAura(1201) && HasAura(1202));
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 60);

    unit.RemoveAurasDueToSpell(1201);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 40);

    unit.RemoveAurasDueToSpell(1202);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 0);
}

TEST_CASE("Aura: a weaker exclusive resistance aura changes nothing", "[world][spells]")
{
    Scene scene;
    FireResistanceAura(scene, 1201, 60, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE);
    FireResistanceAura(scene, 1202, 40, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);

    REQUIRE(scene.Cast(unit, 1201, unit) == SPELL_CAST_OK);
    REQUIRE(scene.Cast(unit, 1202, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 60);

    unit.RemoveAurasDueToSpell(1202);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 60);

    unit.RemoveAurasDueToSpell(1201);
    CHECK(unit.GetResistance(SPELL_SCHOOL_FIRE) == 0);
}

namespace
{
    SpellRow& SelfAura(Scene& scene, uint32 id, uint32 auraType, int32 amount, int32 miscValue)
    {
        SpellRow& row = scene.AddSpell(id).SetDuration(60s);
        row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, amount);
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = auraType;
        row.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = miscValue;
        return row;
    }
}

TEST_CASE("Aura: a resistance percent aura scales the total, a base percent aura only the base", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1203, SPELL_AURA_MOD_RESISTANCE_PCT, 50, SPELL_SCHOOL_MASK_FROST);
    SelfAura(scene, 1204, SPELL_AURA_MOD_BASE_RESISTANCE_PCT, 50, SPELL_SCHOOL_MASK_FROST);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FROST, BASE_VALUE, 100.0f, true);
    unit.HandleStatModifier(UNIT_MOD_RESISTANCE_FROST, TOTAL_VALUE, 20.0f, true);
    REQUIRE(unit.GetResistance(SPELL_SCHOOL_FROST) == 120);

    SECTION("total percent")
    {
        REQUIRE(scene.Cast(unit, 1203, unit) == SPELL_CAST_OK);
        scene.Tick(100ms);
        // (100 + 20) * 1.5
        CHECK(unit.GetResistance(SPELL_SCHOOL_FROST) == 180);
    }
    SECTION("base percent")
    {
        REQUIRE(scene.Cast(unit, 1204, unit) == SPELL_CAST_OK);
        scene.Tick(100ms);
        // 100 * 1.5 + 20
        CHECK(unit.GetResistance(SPELL_SCHOOL_FROST) == 170);
    }
}

TEST_CASE("Aura: a base resistance aura adds to the base value", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1205, SPELL_AURA_MOD_BASE_RESISTANCE, 40, SPELL_SCHOOL_MASK_NATURE);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);

    REQUIRE(scene.Cast(unit, 1205, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);

    CHECK(unit.GetModifierValue(UNIT_MOD_RESISTANCE_NATURE, BASE_VALUE) == 40.0f);
    CHECK(unit.GetResistance(SPELL_SCHOOL_NATURE) == 40);
}

TEST_CASE("Aura: a stat aura raises one stat, or every stat with misc value -1", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1206, SPELL_AURA_MOD_STAT, 20, STAT_AGILITY);
    SelfAura(scene, 1207, SPELL_AURA_MOD_STAT, 15, -1);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateStat(STAT_AGILITY, 40.0f);
    unit.SetCreateStat(STAT_SPIRIT, 10.0f);
    unit.UpdateStats(STAT_AGILITY);
    unit.UpdateStats(STAT_SPIRIT);

    SECTION("one stat")
    {
        REQUIRE(scene.Cast(unit, 1206, unit) == SPELL_CAST_OK);
        scene.Tick(100ms);
        CHECK(unit.GetStat(STAT_AGILITY) == 60.0f);
        CHECK(unit.GetStat(STAT_SPIRIT) == 10.0f);
    }
    SECTION("every stat")
    {
        REQUIRE(scene.Cast(unit, 1207, unit) == SPELL_CAST_OK);
        scene.Tick(100ms);
        CHECK(unit.GetStat(STAT_AGILITY) == 55.0f);
        CHECK(unit.GetStat(STAT_SPIRIT) == 25.0f);
    }
}

namespace
{
    // A creature whose max health comes from the health modifiers: 1000 at full health.
    TestCreature& HealthTarget(Scene& scene)
    {
        auto& unit = scene.Creature("Target").Spawn();
        unit.SetCanModifyStats(true);
        unit.SetCreateHealth(1000);
        unit.UpdateMaxHealth();
        unit.SetHealth(1000);
        return unit;
    }
}

TEST_CASE("Aura: an increase health aura raises the max but not the current health", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1208, SPELL_AURA_MOD_INCREASE_HEALTH, 500, 0);
    auto& unit = HealthTarget(scene);
    unit.SetHealth(600);

    REQUIRE(scene.Cast(unit, 1208, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetMaxHealth() == 1500);
    CHECK(unit.GetHealth() == 600);

    unit.RemoveAurasDueToSpell(1208);
    CHECK(unit.GetMaxHealth() == 1000);
    CHECK(unit.GetHealth() == 600);
}

TEST_CASE("Aura: an increase max health aura keeps the health percentage", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1209, SPELL_AURA_MOD_INCREASE_MAX_HEALTH, 1000, 0);
    auto& unit = HealthTarget(scene);
    unit.SetHealth(500);

    REQUIRE(scene.Cast(unit, 1209, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetMaxHealth() == 2000);
    CHECK(unit.GetHealth() == 1000);

    unit.RemoveAurasDueToSpell(1209);
    CHECK(unit.GetMaxHealth() == 1000);
    CHECK(unit.GetHealth() == 500);
}

TEST_CASE("Aura: an increase health percent aura scales the max health", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1210, SPELL_AURA_MOD_INCREASE_HEALTH_PERCENT, 20, 0);
    auto& unit = HealthTarget(scene);

    REQUIRE(scene.Cast(unit, 1210, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetMaxHealth() == 1200);
    CHECK(unit.GetHealth() == 1000);
}

TEST_CASE("Aura: a percent stat aura does nothing on a creature", "[world][spells]")
{
    // only players have base stats (Aura::HandleModPercentStat)
    Scene scene;
    SelfAura(scene, 1211, SPELL_AURA_MOD_PERCENT_STAT, 50, STAT_AGILITY);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateStat(STAT_AGILITY, 40.0f);
    unit.UpdateStats(STAT_AGILITY);

    REQUIRE(scene.Cast(unit, 1211, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(unit, HasAura(1211));
    CHECK(unit.GetStat(STAT_AGILITY) == 40.0f);
}

TEST_CASE("Aura: a speed aura raises the run speed rate and gives it back on removal", "[world][spells]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    SelfAura(scene, 1212, SPELL_AURA_MOD_INCREASE_SPEED, 40, 0);
    auto& unit = scene.Creature("Runner").Spawn();
    REQUIRE(unit.GetSpeedRate(MOVE_RUN) == 1.0f);

    REQUIRE(scene.Cast(unit, 1212, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(unit.GetSpeedRate(MOVE_RUN), WithinAbs(1.4, 0.0001));

    unit.RemoveAurasDueToSpell(1212);
    CHECK_THAT(unit.GetSpeedRate(MOVE_RUN), WithinAbs(1.0, 0.0001));
}

TEST_CASE("Aura: a slow multiplies the run speed after the speed bonus", "[world][spells]")
{
    using Catch::Matchers::WithinAbs;
    Scene scene;
    SelfAura(scene, 1212, SPELL_AURA_MOD_INCREASE_SPEED, 40, 0);
    SpellRow& slow = scene.AddSpell(1213).SetDuration(60s);
    slow.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, -50);
    slow.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_DECREASE_SPEED;
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 1213, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1213));
    CHECK_THAT(raider.GetSpeedRate(MOVE_RUN), WithinAbs(0.5, 0.0001));

    REQUIRE(scene.Cast(raider, 1212, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    // 1.4 * 0.5
    CHECK_THAT(raider.GetSpeedRate(MOVE_RUN), WithinAbs(0.7, 0.0001));
}

namespace
{
    SpellRow& RootSpell(Scene& scene, uint32 id, SpellSchoolMask school)
    {
        SpellRow& row = scene.AddSpell(id).SetDuration(60s).SetSchool(school);
        row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_ROOT;
        return row;
    }
}

TEST_CASE("Aura: a frost root roots and freezes until it is removed", "[world][spells]")
{
    Scene scene;
    RootSpell(scene, 1214, SPELL_SCHOOL_MASK_FROST);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 1214, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1214));
    CHECK(raider.IsImmobilizedState());
    CHECK(raider.HasAuraState(AURA_STATE_FROZEN));

    raider.RemoveAurasDueToSpell(1214);
    CHECK_FALSE(raider.IsImmobilizedState());
    CHECK_FALSE(raider.HasAuraState(AURA_STATE_FROZEN));
}

TEST_CASE("Aura: a root of another school does not freeze", "[world][spells]")
{
    Scene scene;
    RootSpell(scene, 1215, SPELL_SCHOOL_MASK_NATURE);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 1215, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1215));
    CHECK(raider.IsImmobilizedState());
    CHECK_FALSE(raider.HasAuraState(AURA_STATE_FROZEN));
}

namespace
{
    SpellRow& EnemyAura(Scene& scene, uint32 id, uint32 auraType, SpellSchoolMask school = SPELL_SCHOOL_MASK_SHADOW)
    {
        SpellRow& row = scene.AddSpell(id).SetDuration(60s).SetSchool(school);
        row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = auraType;
        return row;
    }
}

TEST_CASE("Aura: a frost stun stuns and freezes until it is removed", "[world][spells]")
{
    Scene scene;
    EnemyAura(scene, 1216, SPELL_AURA_MOD_STUN, SPELL_SCHOOL_MASK_FROST);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 1216, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1216));
    CHECK(raider.IsStunned());
    CHECK(raider.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_STUNNED));
    CHECK(raider.HasAuraState(AURA_STATE_FROZEN));

    raider.RemoveAurasDueToSpell(1216);
    CHECK_FALSE(raider.IsStunned());
    CHECK_FALSE(raider.HasAuraState(AURA_STATE_FROZEN));
}

TEST_CASE("Aura: a stun that breaks on damage makes the boss turn to another target", "[world][spells]")
{
    Scene scene;
    EnemyAura(scene, 1217, SPELL_AURA_MOD_STUN).GetEntry().AuraInterruptFlags = AURA_INTERRUPT_FLAG_DAMAGE;
    auto& boss = scene.Creature("Boss").Spawn();
    auto& tank = scene.Creature("Tank").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    auto& healer = scene.Creature("Healer").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    ThreatManager& threat = boss.getThreatManager();
    threat.addThreatDirectly(&tank, 1000.0f, false);
    threat.addThreatDirectly(&healer, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    tank.getThreatManager().addThreatDirectly(&boss, 1.0f, false);
    healer.getThreatManager().addThreatDirectly(&boss, 1.0f, false);
    REQUIRE(threat.getHostileTarget() == &tank);

    REQUIRE(scene.Cast(boss, 1217, tank) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(tank, HasAura(1217));

    CHECK(threat.getHostileTarget() == &healer);
}

TEST_CASE("Aura: a silence stops a silenceable cast", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1218).SetCastTime(3s).SetDirectDamage(100);
    EnemyAura(scene, 1219, SPELL_AURA_MOD_SILENCE);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    REQUIRE(scene.Cast(boss, 1218, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE(boss.IsNonMeleeSpellCasted(false));

    REQUIRE(scene.Cast(raider, 1219, boss) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(boss, HasAura(1219));
    CHECK(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_SILENCED));
    CHECK_FALSE(boss.IsNonMeleeSpellCasted(false));
    scene.RunFor(4s);
    CHECK_THAT(raider, HasHealth(10'000));
}

TEST_CASE("Aura: pacify and pacify-silence set their unit flags until removed", "[world][spells]")
{
    Scene scene;
    EnemyAura(scene, 1220, SPELL_AURA_MOD_PACIFY);
    EnemyAura(scene, 1221, SPELL_AURA_MOD_PACIFY_SILENCE);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();

    SECTION("pacify")
    {
        REQUIRE(scene.Cast(raider, 1220, boss) == SPELL_CAST_OK);
        scene.Tick(100ms);
        CHECK(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PACIFIED));
        CHECK_FALSE(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_SILENCED));

        boss.RemoveAurasDueToSpell(1220);
        CHECK_FALSE(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PACIFIED));
    }
    SECTION("pacify and silence")
    {
        REQUIRE(scene.Cast(raider, 1221, boss) == SPELL_CAST_OK);
        scene.Tick(100ms);
        CHECK(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_PACIFIED));
        CHECK(boss.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_SILENCED));
    }
}

TEST_CASE("Aura: a feared victim stays the victim", "[world][spells]")
{
    // 2.3.0: fear no longer suppresses threat (Aura::HandleModFear)
    Scene scene;
    EnemyAura(scene, 1222, SPELL_AURA_MOD_FEAR);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& tank = scene.Creature("Tank").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    auto& healer = scene.Creature("Healer").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    ThreatManager& threat = boss.getThreatManager();
    threat.addThreatDirectly(&tank, 1000.0f, false);
    threat.addThreatDirectly(&healer, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    tank.getThreatManager().addThreatDirectly(&boss, 1.0f, false);
    healer.getThreatManager().addThreatDirectly(&boss, 1.0f, false);

    REQUIRE(scene.Cast(boss, 1222, tank) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(tank, HasAura(1222));
    CHECK(tank.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_FLEEING));
    CHECK(threat.getHostileTarget() == &tank);

    tank.RemoveAurasDueToSpell(1222);
    CHECK_FALSE(tank.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_FLEEING));
}

TEST_CASE("Aura: a confused victim is passed over until it gains threat after the confuse", "[world][spells]")
{
    Scene scene;
    EnemyAura(scene, 1223, SPELL_AURA_MOD_CONFUSE).SetDuration(5s);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& tank = scene.Creature("Tank").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    auto& healer = scene.Creature("Healer").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    ThreatManager& threat = boss.getThreatManager();
    threat.addThreatDirectly(&tank, 1000.0f, false);
    threat.addThreatDirectly(&healer, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    tank.getThreatManager().addThreatDirectly(&boss, 1.0f, false);
    healer.getThreatManager().addThreatDirectly(&boss, 1.0f, false);

    REQUIRE(scene.Cast(boss, 1223, tank) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(tank, HasAura(1223));
    CHECK(tank.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_CONFUSED));
    CHECK(threat.getHostileTarget() == &healer);

    scene.RunFor(6s);
    REQUIRE_THAT(tank, !HasAura(1223));
    CHECK_FALSE(tank.HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_CONFUSED));
    // the suppression stays until the target's threat changes (HostileReference::addThreat)
    CHECK(threat.getHostileTarget() == &healer);

    threat.addThreatDirectly(&tank, 1.0f, false);
    CHECK(threat.getHostileTarget() == &tank);
}

TEST_CASE("Aura: an increase energy aura raises the max power of its type", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1224, SPELL_AURA_MOD_INCREASE_ENERGY, 200, POWER_MANA);
    auto& unit = scene.Creature("Caster").Spawn();
    unit.SetCanModifyStats(true);
    unit.SetCreateMana(1000);
    unit.UpdateMaxPower(POWER_MANA);
    REQUIRE(unit.GetMaxPower(POWER_MANA) == 1000);

    REQUIRE(scene.Cast(unit, 1224, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK(unit.GetMaxPower(POWER_MANA) == 1200);

    unit.RemoveAurasDueToSpell(1224);
    CHECK(unit.GetMaxPower(POWER_MANA) == 1000);
}

namespace
{
    SpellRow& HealOverTime(Scene& scene, uint32 id, int32 perTick, uint32 target)
    {
        SpellRow& row = scene.AddSpell(id).SetPeriodicDamage(perTick, 3s, 15s);
        row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_0] = target;
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_HEAL;
        return row;
    }
}

TEST_CASE("Aura: a heal over time ticks every period until it expires", "[world][spells]")
{
    Scene scene;
    HealOverTime(scene, 1225, 500, TARGET_UNIT_CASTER);
    auto& unit = scene.Creature("Target").Spawn();
    unit.SetHealth(4'000);

    REQUIRE(scene.Cast(unit, 1225, unit) == SPELL_CAST_OK);
    scene.RunFor(16s);

    // 15 s / 3 s = 5 ticks of 500
    CHECK_THAT(unit, HasHealth(6'500));
    CHECK_THAT(unit, !HasAura(1225));
}

TEST_CASE("Aura: heal over time threat is half the healing, split over the units that hate the target", "[world][spells]")
{
    Scene scene;
    HealOverTime(scene, 1226, 600, TARGET_UNIT_CASTER);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& add = scene.Creature("Add").SetPositionNear(boss, 5.0f).Spawn();
    auto& healer = scene.Creature("Healer").SetSide(Side::Raid).SetPositionNear(boss, 20.0f).Spawn();
    boss.getThreatManager().addThreatDirectly(&healer, 100.0f, false);
    add.getThreatManager().addThreatDirectly(&healer, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    healer.getThreatManager().addThreatDirectly(&boss, 1.0f, false);
    healer.SetInCombatWith(&boss);
    healer.SetHealth(5'000);

    REQUIRE(scene.Cast(healer, 1226, healer) == SPELL_CAST_OK);
    scene.RunFor(3'100ms);
    REQUIRE_THAT(healer, HasHealth(5'600));

    // 100 + 600 * 0.5 / 2 haters
    CHECK(boss.getThreatManager().getThreat(&healer) == 250.0f);
    CHECK(add.getThreatManager().getThreat(&healer) == 250.0f);
}

TEST_CASE("Aura: a periodic energize restores its power type every period", "[world][spells]")
{
    Scene scene;
    SpellRow& energize = HealOverTime(scene, 1227, 150, TARGET_UNIT_CASTER);
    energize.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_ENERGIZE;
    energize.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = POWER_MANA;
    auto& unit = scene.Creature("Caster").Spawn();

    SECTION("with a mana pool")
    {
        unit.SetMaxPower(POWER_MANA, 1000);
        unit.SetPower(POWER_MANA, 100);
        REQUIRE(scene.Cast(unit, 1227, unit) == SPELL_CAST_OK);
        scene.RunFor(16s);
        // 100 + 5 ticks of 150
        CHECK(unit.GetPower(POWER_MANA) == 850);
    }
    SECTION("without a mana pool nothing happens")
    {
        unit.SetMaxPower(POWER_MANA, 0);
        REQUIRE(scene.Cast(unit, 1227, unit) == SPELL_CAST_OK);
        scene.RunFor(16s);
        CHECK(unit.GetPower(POWER_MANA) == 0);
    }
}

TEST_CASE("Aura: a school absorb shield soaks damage of its school until it breaks", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);    // shadow, the row default
    SelfAura(scene, 1229, SPELL_AURA_SCHOOL_ABSORB, 300, SPELL_SCHOOL_MASK_SHADOW);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1229, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1229));

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(10'000));
    CHECK_THAT(raider, HasAura(1229));

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    // the last 100 of the shield, then 100 damage
    CHECK_THAT(raider, HasHealth(9'900));
    CHECK_THAT(raider, !HasAura(1229));
}

TEST_CASE("Aura: a school absorb shield ignores other schools", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    SelfAura(scene, 1230, SPELL_AURA_SCHOOL_ABSORB, 300, SPELL_SCHOOL_MASK_FIRE);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1230, raider) == SPELL_CAST_OK);
    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);

    CHECK_THAT(raider, HasHealth(9'800));
    CHECK_THAT(raider, HasAura(1230));
}

TEST_CASE("Aura: a damage taken percent aura scales spell damage of its school", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    scene.AddSpell(1231).SetDirectDamage(200).SetSchool(SPELL_SCHOOL_MASK_FIRE);
    SelfAura(scene, 1232, SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, -50, SPELL_SCHOOL_MASK_SHADOW);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1232, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'900));

    REQUIRE(scene.Cast(boss, 1231, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'700));
}

TEST_CASE("Aura: a school immunity stops spell damage of its school", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    scene.AddSpell(1231).SetDirectDamage(200).SetSchool(SPELL_SCHOOL_MASK_FIRE);
    SelfAura(scene, 1233, SPELL_AURA_SCHOOL_IMMUNITY, 0, SPELL_SCHOOL_MASK_SHADOW);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1233, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(raider, HasAura(1233));

    scene.Cast(boss, 1228, raider);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(10'000));

    REQUIRE(scene.Cast(boss, 1231, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'800));
}

TEST_CASE("Aura: a damage done percent aura scales the caster's spell damage of its school", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    scene.AddSpell(1231).SetDirectDamage(200).SetSchool(SPELL_SCHOOL_MASK_FIRE);
    SelfAura(scene, 1234, SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, 50, SPELL_SCHOOL_MASK_SHADOW);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(boss, 1234, boss) == SPELL_CAST_OK);
    scene.Tick(100ms);

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'700));

    REQUIRE(scene.Cast(boss, 1231, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'500));
}

TEST_CASE("Aura: an area damage avoidance aura cuts area spell damage only", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    scene.AddSpell(1235).SetDirectDamage(200).SetAreaAroundCaster(30.0f);
    SelfAura(scene, 1236, SPELL_AURA_MOD_AOE_DAMAGE_AVOIDANCE, -50, 0);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1236, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);

    REQUIRE(scene.Cast(boss, 1235, boss) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'900));

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);
    CHECK_THAT(raider, HasHealth(9'700));
}

TEST_CASE("Aura: a mana leech drains no more than the target has and gives it to the caster", "[world][spells]")
{
    Scene scene;
    SpellRow& drain = scene.AddSpell(1237).SetPeriodicDamage(100, 3s, 15s);
    drain.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_MANA_LEECH;
    drain.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = POWER_MANA;
    drain.GetEntry().EffectMultipleValue[EFFECT_INDEX_0] = 1.0f;
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    for (TestCreature* unit : {&boss, &raider})
    {
        unit->SetPowerType(POWER_MANA);
        unit->SetMaxPower(POWER_MANA, 1000);
    }
    boss.SetPower(POWER_MANA, 0);
    raider.SetPower(POWER_MANA, 250);

    REQUIRE(scene.Cast(boss, 1237, raider) == SPELL_CAST_OK);
    scene.RunFor(16s);

    // ticks drain 100, 100, 50, then nothing is left
    CHECK(raider.GetPower(POWER_MANA) == 0);
    CHECK(boss.GetPower(POWER_MANA) == 250);
}

TEST_CASE("Aura: reflect chance adds the any-school and the matching school auras", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1238, SPELL_AURA_REFLECT_SPELLS, 30, 0);
    SelfAura(scene, 1239, SPELL_AURA_REFLECT_SPELLS_SCHOOL, 20, SPELL_SCHOOL_MASK_FIRE);
    auto& unit = scene.Creature("Target").Spawn();
    REQUIRE(scene.Cast(unit, 1238, unit) == SPELL_CAST_OK);
    REQUIRE(scene.Cast(unit, 1239, unit) == SPELL_CAST_OK);
    scene.Tick(100ms);

    CHECK(unit.GetReflectChance(SPELL_SCHOOL_MASK_FIRE) == 50.0f);
    CHECK(unit.GetReflectChance(SPELL_SCHOOL_MASK_SHADOW) == 30.0f);
}

TEST_CASE("Aura: a full reflect sends a magic damage spell back to its caster", "[world][spells]")
{
    Scene scene;
    scene.AddSpell(1228).SetDirectDamage(200);
    SelfAura(scene, 1238, SPELL_AURA_REFLECT_SPELLS, 100, 0);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetPositionNear(boss, 10.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1238, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);

    REQUIRE(scene.Cast(boss, 1228, raider) == SPELL_CAST_OK);
    scene.RunFor(1s);

    CHECK_THAT(raider, HasHealth(10'000));
    CHECK_THAT(boss, HasHealth(9'800));
}

TEST_CASE("Aura: melee damage taken auras add a flat amount, then scale melee but not ranged hits", "[world][spells]")
{
    Scene scene;
    SelfAura(scene, 1240, SPELL_AURA_MOD_MELEE_DAMAGE_TAKEN, 50, 0);
    SelfAura(scene, 1241, SPELL_AURA_MOD_MELEE_DAMAGE_TAKEN_PCT, -20, 0);
    auto& boss = scene.Creature("Boss").Spawn();
    auto& tank = scene.Creature("Tank").SetSide(Side::Raid).SetPositionNear(boss, 2.0f).Spawn();
    REQUIRE(scene.Cast(tank, 1240, tank) == SPELL_CAST_OK);
    REQUIRE(scene.Cast(tank, 1241, tank) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(tank, HasAura(1240) && HasAura(1241));

    // (1000 + 50) * 0.8
    CHECK(tank.MeleeDamageBonusTaken(&boss, 1000, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL) == 840);
    CHECK(tank.MeleeDamageBonusTaken(&boss, 1000, RANGED_ATTACK, SPELL_SCHOOL_MASK_NORMAL) == 1000);
    // the flat part can be left out
    CHECK(tank.MeleeDamageBonusTaken(&boss, 1000, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL, nullptr, EFFECT_INDEX_0, DIRECT_DAMAGE, 1, false) == 800);
}

TEST_CASE("Aura: a damage done versus creature type aura adds to melee hits on that type only", "[world][spells]")
{
    Scene scene;
    // creature type masks are 1 << (type - 1)
    SelfAura(scene, 1242, SPELL_AURA_MOD_DAMAGE_DONE_CREATURE, 30, 1 << (CREATURE_TYPE_HUMANOID - 1));
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).Spawn();
    auto& humanoid = scene.Creature("Humanoid").SetType(CREATURE_TYPE_HUMANOID).SetPositionNear(raider, 2.0f).Spawn();
    auto& beast = scene.Creature("Beast").SetType(CREATURE_TYPE_BEAST).SetPositionNear(raider, 2.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1242, raider) == SPELL_CAST_OK);
    scene.Tick(100ms);

    CHECK(raider.MeleeDamageBonusDone(&humanoid, 1000, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL) == 1030);
    CHECK(raider.MeleeDamageBonusDone(&beast, 1000, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL) == 1000);
}

TEST_CASE("Aura: an attacker attack power bonus on the target adds AP / 14 per second of swing", "[world][spells]")
{
    // Hunter's Mark shape: the aura sits on the target and helps everyone who hits it
    Scene scene;
    SpellRow& mark = scene.AddSpell(1243).SetDuration(60s);
    mark.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 140);
    mark.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MELEE_ATTACK_POWER_ATTACKER_BONUS;
    auto& boss = scene.Creature("Boss").Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetMelee(100.0f, 2s).SetPositionNear(boss, 2.0f).Spawn();
    REQUIRE(scene.Cast(raider, 1243, boss) == SPELL_CAST_OK);
    scene.Tick(100ms);
    REQUIRE_THAT(boss, HasAura(1243));

    // 140 / 14 * 2.0 s
    CHECK(raider.MeleeDamageBonusDone(&boss, 1000, BASE_ATTACK, SPELL_SCHOOL_MASK_NORMAL) == 1020);
}
