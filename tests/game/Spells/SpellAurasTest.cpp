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
