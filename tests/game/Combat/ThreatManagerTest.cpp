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

TEST_CASE("ThreatManager: a fixated target is the victim whatever its threat", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.tank, 10000.0f, false);
    s.threat.addThreatDirectly(&s.mage, 10.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    s.threat.FixateTarget(&s.mage);
    CHECK(s.threat.getHostileTarget() == &s.mage);

    SECTION("fixating another target releases the first")
    {
        s.threat.FixateTarget(&s.tank);
        CHECK(s.threat.getHostileTarget() == &s.tank);
        CHECK(s.threat.getThreatList().back()->getTarget() == &s.mage);
    }
}

TEST_CASE("ThreatManager: a suppressed victim gives way to a normal target", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    s.threat.addThreatDirectly(&s.mage, 100.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    s.threat.SetTargetSuppressed(&s.tank);

    CHECK(s.threat.getHostileTarget() == &s.mage);
}

TEST_CASE("ThreatManager::setCurrentVictimByTarget keeps the victim until the 110% rule breaks", "[world][threat]")
{
    ThreatScene s;
    TestCreature& rogue = s.scene.Creature("Rogue").SetSide(Side::Raid).SetPositionNear(s.boss, 2.0f).Spawn();
    s.threat.addThreatDirectly(&s.tank, 1050.0f, false);
    s.threat.addThreatDirectly(&rogue, 1000.0f, false);

    s.threat.setCurrentVictimByTarget(&rogue);
    CHECK(s.threat.getHostileTarget() == &rogue);

    s.threat.addThreatDirectly(&s.tank, 51.0f, false);
    CHECK(s.threat.getHostileTarget() == &s.tank);
}

TEST_CASE("ThreatManager: a fade lowers threat until it is reset", "[world][threat]")
{
    ThreatScene s;
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    HostileReference* ref = s.threat.getThreatList().front();

    ref->setFadeoutThreatReduction(-400.0f);
    CHECK(s.threat.getThreat(&s.tank) == 600.0f);

    s.threat.addThreatDirectly(&s.tank, 100.0f, false);
    ref->resetFadeoutThreatReduction();
    CHECK(s.threat.getThreat(&s.tank) == 1100.0f);
}

TEST_CASE("ThreatManager::DeleteOutOfRangeReferences drops targets beyond 60 yards", "[world][threat]")
{
    ThreatScene s;
    TestCreature& straggler = s.scene.Creature("Straggler").SetSide(Side::Raid).SetPositionNear(s.boss, 80.0f).Spawn();
    s.threat.addThreatDirectly(&s.mage, 100.0f, false);
    s.threat.addThreatDirectly(&straggler, 100.0f, false);

    s.threat.DeleteOutOfRangeReferences();

    CHECK(s.threat.HasThreat(&s.mage));
    CHECK_FALSE(s.threat.HasThreat(&straggler, true));
}

TEST_CASE("ThreatManager::addThreat ignores threat to the owner itself", "[world][threat]")
{
    ThreatScene s;

    s.threat.addThreat(&s.boss, 500.0f);

    CHECK(s.threat.isThreatListEmpty());
}

TEST_CASE("ThreatManager::addThreat lists a no-threat unit with zero threat", "[world][threat]")
{
    ThreatScene s;
    s.tank.SetNoThreatState(true);

    s.threat.addThreat(&s.tank, 500.0f);

    CHECK(s.threat.HasThreat(&s.tank));
    CHECK(s.threat.getThreat(&s.tank) == 0.0f);
}

TEST_CASE("ThreatManager::addThreat moves the whole threat to a redirection target", "[world][threat]")
{
    // 2.x Misdirection: the full threat goes to the target, the caster is only listed
    ThreatScene s;
    s.mage.getHostileRefManager().SetThreatRedirection(s.tank.GetObjectGuid());

    s.threat.addThreat(&s.mage, 600.0f);

    CHECK(s.threat.getThreat(&s.tank) == 600.0f);
    CHECK(s.threat.HasThreat(&s.mage));
    CHECK(s.threat.getThreat(&s.mage) == 0.0f);
}

TEST_CASE("ThreatManager::addThreat from a no-threat spell adds no new target", "[world][threat]")
{
    ThreatScene s;
    SpellRow& noThreat = s.scene.AddSpell(1001);
    noThreat.GetEntry().AttributesEx = SPELL_ATTR_EX_NO_THREAT;

    s.threat.addThreat(&s.mage, 600.0f, false, SPELL_SCHOOL_MASK_FIRE, &noThreat.GetEntry(), false);
    CHECK_FALSE(s.threat.HasThreat(&s.mage));

    SECTION("a target already listed still gains the threat")
    {
        s.threat.addThreatDirectly(&s.mage, 100.0f, false);
        s.threat.addThreat(&s.mage, 600.0f, false, SPELL_SCHOOL_MASK_FIRE, &noThreat.GetEntry(), false);
        CHECK(s.threat.getThreat(&s.mage) == 700.0f);
    }
}

TEST_CASE("ThreatManager: a taunt makes the taunter the victim until the aura ends", "[world][threat]")
{
    ThreatScene s;
    TestCreature& rogue = s.scene.Creature("Rogue").SetSide(Side::Raid).SetPositionNear(s.boss, 2.0f).Spawn();
    SpellRow& taunt = s.scene.AddSpell(1101).SetDuration(5s);
    taunt.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
    taunt.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_TAUNT;
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    s.threat.addThreatDirectly(&rogue, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    s.tank.getThreatManager().addThreatDirectly(&s.boss, 1.0f, false);
    rogue.getThreatManager().addThreatDirectly(&s.boss, 1.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    REQUIRE(s.scene.Cast(rogue, 1101, s.boss) == SPELL_CAST_OK);
    s.scene.Tick(100ms);
    REQUIRE_THAT(s.boss, HasAura(1101));
    CHECK(s.threat.getHostileTarget() == &rogue);

    s.scene.RunFor(6s);
    REQUIRE_THAT(s.boss, !HasAura(1101));
    CHECK(s.threat.getHostileTarget() == &s.tank);
}

TEST_CASE("ThreatManager: a detaunt from the boss puts its target behind the others until the aura ends", "[world][threat]")
{
    ThreatScene s;
    TestCreature& rogue = s.scene.Creature("Rogue").SetSide(Side::Raid).SetPositionNear(s.boss, 2.0f).Spawn();
    SpellRow& detaunt = s.scene.AddSpell(1102).SetDuration(5s);
    detaunt.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
    detaunt.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_DETAUNT;
    s.threat.addThreatDirectly(&s.tank, 1000.0f, false);
    s.threat.addThreatDirectly(&rogue, 100.0f, false);
    // The raiders are creatures too: one with nothing on its own threat list leaves combat and
    // takes its threat off the boss.
    s.tank.getThreatManager().addThreatDirectly(&s.boss, 1.0f, false);
    rogue.getThreatManager().addThreatDirectly(&s.boss, 1.0f, false);
    REQUIRE(s.threat.getHostileTarget() == &s.tank);

    REQUIRE(s.scene.Cast(s.boss, 1102, s.tank) == SPELL_CAST_OK);
    s.scene.Tick(100ms);
    REQUIRE_THAT(s.tank, HasAura(1102));
    CHECK(s.threat.getHostileTarget() == &rogue);

    s.scene.RunFor(6s);
    REQUIRE_THAT(s.tank, !HasAura(1102));
    CHECK(s.threat.getHostileTarget() == &s.tank);
}

TEST_CASE("ThreatManager: a threat modifier aura scales the threat of its schools only", "[world][threat]")
{
    ThreatScene s;
    SpellRow& fireThreat = s.scene.AddSpell(1103).SetDuration(60s);
    fireThreat.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 50);
    fireThreat.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_THREAT;
    fireThreat.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = SPELL_SCHOOL_MASK_FIRE;
    REQUIRE(s.scene.Cast(s.mage, 1103, s.mage) == SPELL_CAST_OK);
    s.scene.Tick(100ms);
    REQUIRE_THAT(s.mage, HasAura(1103));

    s.threat.addThreat(&s.mage, 100.0f, false, SPELL_SCHOOL_MASK_FIRE, nullptr, false);
    // 100 * 150%
    CHECK(s.threat.getThreat(&s.mage) == 150.0f);

    s.threat.addThreat(&s.mage, 100.0f, false, SPELL_SCHOOL_MASK_SHADOW, nullptr, false);
    CHECK(s.threat.getThreat(&s.mage) == 250.0f);

    s.mage.RemoveAurasDueToSpell(1103);
    s.threat.addThreat(&s.mage, 100.0f, false, SPELL_SCHOOL_MASK_FIRE, nullptr, false);
    CHECK(s.threat.getThreat(&s.mage) == 350.0f);
}
