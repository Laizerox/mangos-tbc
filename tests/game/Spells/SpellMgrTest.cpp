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
    // An aura in effect 0, a direct damage in effect 1, effect 2 empty.
    SpellRow& AuraAndDamage(SpellRow& row)
    {
        row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 10);
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_DAMAGE;
        row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 100);
        return row;
    }
}

TEST_CASE("SpellMgr: which effects apply an aura", "[unit][spells]")
{
    SpellRow row(1);
    AuraAndDamage(row);
    SpellEntry const* spell = &row.GetEntry();

    CHECK(IsAuraApplyEffect(spell, EFFECT_INDEX_0));
    CHECK_FALSE(IsAuraApplyEffect(spell, EFFECT_INDEX_1));
    CHECK(GetAuraEffectMask(spell) == 0b001u);
    CHECK(IsSpellAppliesAura(spell));
    CHECK_FALSE(IsSpellAppliesAura(spell, 1 << EFFECT_INDEX_1));
    CHECK(IsSpellHaveEffect(spell, SPELL_EFFECT_SCHOOL_DAMAGE));
    CHECK_FALSE(IsSpellHaveEffect(spell, SPELL_EFFECT_HEAL));
    CHECK(IsSpellHaveAura(spell, SPELL_AURA_PERIODIC_DAMAGE));
    CHECK_FALSE(IsSpellHaveAura(spell, SPELL_AURA_PERIODIC_DAMAGE, 1 << EFFECT_INDEX_1));
}

TEST_CASE("SpellMgr: IsAuraApplyEffects is true only when every queried, filled effect is an aura", "[unit][spells]")
{
    SpellRow row(1);
    AuraAndDamage(row);
    SpellEntry const* spell = &row.GetEntry();

    CHECK(IsAuraApplyEffects(spell, EFFECT_MASK_INDEX_0));
    CHECK_FALSE(IsAuraApplyEffects(spell, SpellEffectIndexMask(EFFECT_MASK_INDEX_0 | EFFECT_MASK_INDEX_1)));    // effect 1 is damage
    CHECK_FALSE(IsAuraApplyEffects(spell, EFFECT_MASK_INDEX_2));    // effect 2 is empty
    CHECK(IsAuraApplyEffects(spell, SpellEffectIndexMask(EFFECT_MASK_INDEX_0 | EFFECT_MASK_INDEX_2)));          // an empty effect does not count against
    CHECK_FALSE(IsAuraApplyEffects(nullptr, EFFECT_MASK_INDEX_0));
}

TEST_CASE("SpellMgr: an aura effect is the last one when no later effect has an aura", "[unit][spells]")
{
    SpellRow row(1);
    AuraAndDamage(row);

    CHECK(IsSpellLastAuraEffect(&row.GetEntry(), EFFECT_INDEX_0));
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_2] = SPELL_AURA_MOD_STUN;
    CHECK_FALSE(IsSpellLastAuraEffect(&row.GetEntry(), EFFECT_INDEX_0));
}

TEST_CASE("SpellMgr: a spell with a damage effect has a non-aura effect", "[unit][spells]")
{
    SpellRow row(1);
    AuraAndDamage(row);
    CHECK(IsSpellWithNonAuraEffect(&row.GetEntry()));
}

// IsSpellWithNonAuraEffect counts an empty effect slot as a non-aura effect, so a spell whose
// only effect is an aura reads as having another one. Spell::DoSpellHitOnUnit uses it to show
// "immune" for a fully diminished pure-aura spell, so that message never shows for such spells.
TEST_CASE("SpellMgr: a spell whose only effect is an aura has no non-aura effect", "[unit][spells][known-bug][!shouldfail]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 1);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STUN;

    CHECK_FALSE(IsSpellWithNonAuraEffect(&row.GetEntry()));
}

TEST_CASE("SpellMgr: the recovery time is the longer of the spell and category cooldowns", "[unit][spells]")
{
    SpellRow row(1);
    row.SetRecovery(10s).SetCategory(7, 30s);
    CHECK(GetSpellRecoveryTime(&row.GetEntry()) == 30'000u);
    row.SetRecovery(60s);
    CHECK(GetSpellRecoveryTime(&row.GetEntry()) == 60'000u);
}

TEST_CASE("SpellMgr: ranges and radii come from their rows, 0 without one", "[unit][spells]")
{
    SpellRangeEntry const range {1, 5.0f, 30.0f, 0};
    SpellRadiusEntry const radius {1, 8.0f};

    CHECK(GetSpellMinRange(&range) == 5.0f);
    CHECK(GetSpellMaxRange(&range) == 30.0f);
    CHECK(GetSpellRadius(&radius) == 8.0f);
    CHECK(GetSpellMaxRange(nullptr) == 0.0f);
    CHECK(GetSpellRadius(nullptr) == 0.0f);
}

TEST_CASE("SpellMgr: the duration comes from the duration row", "[world][spells]")
{
    Scene scene;    // installs the duration rows
    auto& row = scene.AddSpell(1).SetDuration(15s);
    auto& none = scene.AddSpell(2);

    CHECK(GetSpellDuration(&row.GetEntry()) == 15'000);
    CHECK(GetSpellMaxDuration(&row.GetEntry()) == 15'000);
    CHECK(GetSpellDuration(&none.GetEntry()) == 0);    // no duration row
    CHECK(GetSpellDuration(nullptr) == 0);
}

TEST_CASE("SpellMgr: a spell refreshes instead of recasting only when every effect does", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STAT;

    CHECK(IsAuraSpellRefreshInsteadOfRecast(&row.GetEntry()));    // empty effects count as refreshing
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_PERIODIC_DAMAGE;
    CHECK_FALSE(IsAuraSpellRefreshInsteadOfRecast(&row.GetEntry()));
}

TEST_CASE("SpellMgr: charm, possess and area charm auras are charm auras", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_POSSESS;
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_MOD_STUN;

    CHECK(IsCharmAura(&row.GetEntry(), EFFECT_INDEX_0));
    CHECK_FALSE(IsCharmAura(&row.GetEntry(), EFFECT_INDEX_1));
}

TEST_CASE("SpellMgr: a spell may target the dead by attribute, by being passive or by target flags", "[unit][spells]")
{
    SpellRow row(1);
    CHECK_FALSE(IsAllowingDeadTarget(&row.GetEntry()));

    SECTION("attribute")
    {
        row.GetEntry().AttributesEx2 = SPELL_ATTR_EX2_ALLOW_DEAD_TARGET;
        CHECK(IsAllowingDeadTarget(&row.GetEntry()));
    }
    SECTION("passive")
    {
        row.GetEntry().Attributes = SPELL_ATTR_PASSIVE;
        CHECK(IsAllowingDeadTarget(&row.GetEntry()));
    }
    SECTION("corpse target flag")
    {
        row.GetEntry().Targets = TARGET_FLAG_CORPSE_ALLY;
        CHECK(IsAllowingDeadTarget(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a seal is a paladin spell with a seal family flag cast on the caster", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().SpellFamilyName = SPELLFAMILY_PALADIN;
    row.GetEntry().SpellFamilyFlags = ClassFamilyMask(0x0000000000000200);    // one of the seal flags
    row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_0] = TARGET_UNIT_CASTER;

    CHECK(IsSealSpell(&row.GetEntry()));
    SECTION("cast on someone else it is the triggered effect, not the seal")
    {
        row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_0] = TARGET_UNIT_ENEMY;
        CHECK_FALSE(IsSealSpell(&row.GetEntry()));
    }
    SECTION("the same flag in another class family is no seal")
    {
        row.GetEntry().SpellFamilyName = SPELLFAMILY_MAGE;
        CHECK_FALSE(IsSealSpell(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: the trigger spell effects", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_TRIGGER_SPELL, TARGET_UNIT_CASTER, 0);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_TRIGGER_MISSILE, TARGET_UNIT_ENEMY, 0);

    CHECK(IsSpellEffectTriggerSpell(&row.GetEntry(), EFFECT_INDEX_0));
    CHECK(IsSpellEffectTriggerSpell(&row.GetEntry(), EFFECT_INDEX_1));
    CHECK_FALSE(IsSpellEffectTriggerSpell(&row.GetEntry(), EFFECT_INDEX_2));
    CHECK_FALSE(IsSpellEffectTriggerSpell(nullptr, EFFECT_INDEX_0));
}

TEST_CASE("SpellMgr: single attribute checks", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();

    CHECK_FALSE(IsPassiveSpell(&entry));
    CHECK_FALSE(IsDeathPersistentSpell(&entry));
    CHECK_FALSE(IsNonCombatSpell(&entry));
    CHECK_FALSE(IsChanneledSpell(&entry));
    CHECK_FALSE(NeedsComboPoints(&entry));

    entry.Attributes = SPELL_ATTR_PASSIVE | SPELL_ATTR_NOT_IN_COMBAT_ONLY_PEACEFUL;
    entry.AttributesEx3 = SPELL_ATTR_EX3_ALLOW_AURA_WHILE_DEAD;

    CHECK(IsPassiveSpell(&entry));
    CHECK(IsNonCombatSpell(&entry));
    CHECK(IsDeathPersistentSpell(&entry));
}

TEST_CASE("SpellMgr: a channeled spell has either channel attribute", "[unit][spells]")
{
    SpellRow row(1);

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_IS_CHANNELED;
    CHECK(IsChanneledSpell(&row.GetEntry()));

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_IS_SELF_CHANNELED;
    CHECK(IsChanneledSpell(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a finishing move needs combo points", "[unit][spells]")
{
    SpellRow row(1);

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_FINISHING_MOVE_DAMAGE;
    CHECK(NeedsComboPoints(&row.GetEntry()));

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_FINISHING_MOVE_DURATION;
    CHECK(NeedsComboPoints(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a death only spell is a ghost spell or Waiting to Resurrect", "[unit][spells]")
{
    SpellRow ghost(1);
    CHECK_FALSE(IsDeathOnlySpell(&ghost.GetEntry()));
    ghost.GetEntry().AttributesEx3 = SPELL_ATTR_EX3_ONLY_ON_GHOSTS;
    CHECK(IsDeathOnlySpell(&ghost.GetEntry()));

    SpellRow waitingToResurrect(2584);    // SPELL_WAITING_TO_RESURRECT, matched by id in IsDeathOnlySpell
    CHECK(IsDeathOnlySpell(&waitingToResurrect.GetEntry()));
}

TEST_CASE("SpellMgr: every spell breaks stealth unless it allows stealth", "[unit][spells]")
{
    SpellRow row(1);
    CHECK(isSpellBreakStealth(&row.GetEntry()));

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_ALLOW_WHILE_STEALTHED;
    CHECK_FALSE(isSpellBreakStealth(&row.GetEntry()));
}

TEST_CASE("SpellMgr: auto repeat ranged needs the ranged slot and auto repeat", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().AttributesEx2 = SPELL_ATTR_EX2_AUTO_REPEAT;
    CHECK_FALSE(IsAutoRepeatRangedSpell(&row.GetEntry()));

    row.GetEntry().Attributes = SPELL_ATTR_USES_RANGED_SLOT;
    CHECK(IsAutoRepeatRangedSpell(&row.GetEntry()));

    row.GetEntry().AttributesEx2 = 0;
    CHECK_FALSE(IsAutoRepeatRangedSpell(&row.GetEntry()));
}

TEST_CASE("SpellMgr: ranged attack power is for hunter spells that are not melee", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().SpellFamilyName = SPELLFAMILY_HUNTER;
    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_RANGED;
    CHECK(IsSpellRequiresRangedAP(&row.GetEntry()));

    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_MELEE;    // Raptor Strike, Mongoose Bite
    CHECK_FALSE(IsSpellRequiresRangedAP(&row.GetEntry()));

    row.GetEntry().SpellFamilyName = SPELLFAMILY_ROGUE;
    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_RANGED;
    CHECK_FALSE(IsSpellRequiresRangedAP(&row.GetEntry()));
}

TEST_CASE("SpellMgr: dispel spells", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_DISPEL, TARGET_UNIT_ENEMY, 1);

    CHECK(IsDispelSpell(&row.GetEntry()));
    CHECK(IsDispelOnlySpell(&row.GetEntry()));

    SECTION("a dispel with damage is not dispel only")
    {
        row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 100);
        CHECK(IsDispelSpell(&row.GetEntry()));
        CHECK_FALSE(IsDispelOnlySpell(&row.GetEntry()));
    }
    SECTION("a spell with no effect is no dispel")
    {
        SpellRow empty(2);
        CHECK_FALSE(IsDispelSpell(&empty.GetEntry()));
        CHECK_FALSE(IsDispelOnlySpell(&empty.GetEntry()));
    }
}

TEST_CASE("SpellMgr: GetSpellSchoolMask reads the school mask", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().SchoolMask = SPELL_SCHOOL_MASK_FIRE | SPELL_SCHOOL_MASK_FROST;

    CHECK(GetSpellSchoolMask(&row.GetEntry()) == SpellSchoolMask(SPELL_SCHOOL_MASK_FIRE | SPELL_SCHOOL_MASK_FROST));
}

TEST_CASE("SpellMgr: a target mode has one filter", "[unit][spells]")
{
    CHECK(IsHostileTarget(TARGET_UNIT_ENEMY));
    CHECK(IsFriendlyTarget(TARGET_UNIT_FRIEND));
    CHECK(IsFriendlyTarget(TARGET_UNIT_CASTER));
    CHECK(IsNeutralTarget(TARGET_UNIT));
    CHECK(IsScriptTarget(TARGET_UNIT_SCRIPT_NEAR_CASTER));

    CHECK_FALSE(IsFriendlyTarget(TARGET_UNIT_ENEMY));
    CHECK_FALSE(IsHostileTarget(TARGET_UNIT_FRIEND));
    CHECK_FALSE(IsNeutralTarget(TARGET_UNIT_ENEMY));
    CHECK_FALSE(IsScriptTarget(TARGET_UNIT));
}

TEST_CASE("SpellMgr: party and raid target modes are not friendly targets", "[unit][spells]")
{
    // They have their own filters, so IsPositiveEffectTargetMode reaches its unhandled branch for them.
    CHECK_FALSE(IsFriendlyTarget(TARGET_UNIT_PARTY));
    CHECK_FALSE(IsFriendlyTarget(TARGET_UNIT_RAID));
    CHECK_FALSE(IsNeutralTarget(TARGET_UNIT_PARTY));
}

TEST_CASE("SpellMgr: a target mode past the table has no filter", "[unit][spells]")
{
    CHECK_FALSE(IsHostileTarget(MAX_SPELL_TARGETS));
    CHECK_FALSE(IsFriendlyTarget(MAX_SPELL_TARGETS));
    CHECK_FALSE(IsNeutralTarget(MAX_SPELL_TARGETS));
    CHECK_FALSE(IsScriptTarget(MAX_SPELL_TARGETS));
}

TEST_CASE("SpellMgr: an effect is positive or negative if either target mode is", "[unit][spells]")
{
    CHECK(IsEffectTargetPositive(TARGET_UNIT_FRIEND, TARGET_NONE));
    CHECK(IsEffectTargetPositive(TARGET_UNIT_ENEMY, TARGET_UNIT_CASTER));
    CHECK_FALSE(IsEffectTargetPositive(TARGET_UNIT_ENEMY, TARGET_NONE));

    CHECK(IsEffectTargetNegative(TARGET_NONE, TARGET_UNIT_ENEMY));
    CHECK_FALSE(IsEffectTargetNegative(TARGET_UNIT_FRIEND, TARGET_UNIT));

    CHECK(IsEffectTargetScript(TARGET_UNIT, TARGET_UNIT_SCRIPT_NEAR_CASTER));
    CHECK_FALSE(IsEffectTargetScript(TARGET_UNIT, TARGET_NONE));
}

TEST_CASE("SpellMgr: an effect is neutral only if both target modes are", "[unit][spells]")
{
    CHECK(IsEffectTargetNeutral(TARGET_UNIT, TARGET_UNIT));
    // TARGET_NONE has the neutral filter, so an empty target B keeps the effect neutral
    CHECK(IsEffectTargetNeutral(TARGET_UNIT, TARGET_NONE));
    CHECK_FALSE(IsEffectTargetNeutral(TARGET_UNIT, TARGET_UNIT_ENEMY));
}

TEST_CASE("SpellMgr: direct damage effects and damage over time auras are damage", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 100);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 10);
    entry.EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_PERIODIC_DAMAGE;
    row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_HEAL, TARGET_UNIT_CASTER, 50);

    CHECK(IsSpellEffectDamage(entry, EFFECT_INDEX_0));
    CHECK(IsSpellEffectDamage(entry, EFFECT_INDEX_1));
    CHECK_FALSE(IsSpellEffectDamage(entry, EFFECT_INDEX_2));

    CHECK(IsSpellEffectsDamage(entry, EFFECT_MASK_INDEX_0 | EFFECT_MASK_INDEX_1));
    CHECK_FALSE(IsSpellEffectsDamage(entry));
}

TEST_CASE("SpellMgr: a non damage aura is no damage", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STUN;

    CHECK_FALSE(IsSpellEffectDamage(row.GetEntry(), EFFECT_INDEX_0));
}

TEST_CASE("SpellMgr: IsSpellEffectsDamage skips empty slots", "[unit][spells]")
{
    SpellRow empty(1);
    CHECK(IsSpellEffectsDamage(empty.GetEntry()));

    SpellRow row(2);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_WEAPON_DAMAGE, TARGET_UNIT_ENEMY, 10);
    CHECK(IsSpellEffectsDamage(row.GetEntry()));
}

TEST_CASE("SpellMgr: dummy effects and dummy auras", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_DUMMY, TARGET_UNIT_CASTER, 0);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    entry.EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_PERIODIC_DUMMY;
    row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 10);

    CHECK(IsSpellEffectDummy(entry, EFFECT_INDEX_0));
    CHECK(IsSpellEffectDummy(entry, EFFECT_INDEX_1));
    CHECK_FALSE(IsSpellEffectDummy(entry, EFFECT_INDEX_2));
}

TEST_CASE("SpellMgr: damage and heal effects can crit unless the spell cannot", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 10);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_HEAL, TARGET_UNIT_CASTER, 50);

    CHECK_FALSE(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_0));
    CHECK(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_1));
    CHECK(IsSpellAbleToCrit(&row.GetEntry()));

    row.GetEntry().AttributesEx2 = SPELL_ATTR_EX2_CANT_CRIT;
    CHECK_FALSE(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_1));
    CHECK_FALSE(IsSpellAbleToCrit(&row.GetEntry()));
    CHECK_FALSE(IsSpellAbleToCrit(nullptr));
}

TEST_CASE("SpellMgr: a mana energize crits only for a class spell with a damage class", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_ENERGIZE, TARGET_UNIT_CASTER, 1000);
    row.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = POWER_MANA;
    CHECK_FALSE(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_0));

    row.GetEntry().SpellFamilyName = SPELLFAMILY_PALADIN;
    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_MAGIC;
    CHECK(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_0));

    row.GetEntry().EffectMiscValue[EFFECT_INDEX_0] = POWER_RAGE;
    CHECK_FALSE(IsSpellEffectAbleToCrit(&row.GetEntry(), EFFECT_INDEX_0));
}

TEST_CASE("SpellMgr: GetDispellMask gives one bit per dispel type", "[unit][spells]")
{
    CHECK(GetDispellMask(DISPEL_MAGIC) == 0x02u);
    CHECK(GetDispellMask(DISPEL_POISON) == 0x10u);
    CHECK(GetDispellMask(DISPEL_ENRAGE) == 0x200u);
    // magic, curse, disease and poison
    CHECK(GetDispellMask(DISPEL_ALL) == 0x1Eu);
    // a few spells have -1 as dispel type
    CHECK(GetDispellMask(DispelType(-1)) == 0u);
}

TEST_CASE("SpellMgr: area effect target modes", "[unit][spells]")
{
    CHECK(IsAreaEffectTarget(TARGET_ENUM_UNITS_ENEMY_AOE_AT_SRC_LOC));
    CHECK(IsAreaEffectTarget(TARGET_ENUM_UNITS_PARTY_WITHIN_CASTER_RANGE));
    CHECK_FALSE(IsAreaEffectTarget(TARGET_UNIT_ENEMY));
    CHECK_FALSE(IsAreaEffectTarget(TARGET_UNIT_CASTER));

    CHECK(IsAreaEffectPositiveTarget(TARGET_ENUM_UNITS_PARTY_WITHIN_CASTER_RANGE));
    CHECK_FALSE(IsAreaEffectPositiveTarget(TARGET_ENUM_UNITS_ENEMY_AOE_AT_SRC_LOC));
}

TEST_CASE("SpellMgr: a spell is area of effect if any effect has an area target", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 100);
    CHECK_FALSE(IsAreaOfEffectSpell(&row.GetEntry()));

    SECTION("area in target B of the last effect")
    {
        row.GetEntry().EffectImplicitTargetB[EFFECT_INDEX_2] = TARGET_ENUM_UNITS_ENEMY_AOE_AT_DEST_LOC;
        CHECK(IsAreaOfEffectSpell(&row.GetEntry()));
    }
    SECTION("area in target A of the second effect")
    {
        row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_1] = TARGET_ENUM_UNITS_FRIEND_AOE_AT_SRC_LOC;
        CHECK(IsAreaOfEffectSpell(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a passive stacks with its ranks only when it applies no aura", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_LEARN_SPELL, TARGET_UNIT_CASTER, 0);
    CHECK_FALSE(IsPassiveSpellStackableWithRanks(&row.GetEntry()));

    row.GetEntry().Attributes = SPELL_ATTR_PASSIVE;
    CHECK(IsPassiveSpellStackableWithRanks(&row.GetEntry()));

    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AREA_AURA_PARTY, TARGET_UNIT_CASTER, 0);
    CHECK_FALSE(IsPassiveSpellStackableWithRanks(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a spell ignores line of sight by attribute or by id", "[unit][spells]")
{
    SpellRow plain(1);
    CHECK_FALSE(IsIgnoreLosSpell(&plain.GetEntry()));

    plain.GetEntry().AttributesEx2 = SPELL_ATTR_EX2_IGNORE_LINE_OF_SIGHT;
    CHECK(IsIgnoreLosSpell(&plain.GetEntry()));

    SpellRow magicWings(24742);    // listed by id in IsIgnoreLosSpell
    CHECK(IsIgnoreLosSpell(&magicWings.GetEntry()));

    SECTION("the always line of sight attribute wins")
    {
        plain.GetEntry().AttributesEx5 = SPELL_ATTR_EX5_ALWAYS_LINE_OF_SIGHT;
        magicWings.GetEntry().AttributesEx5 = SPELL_ATTR_EX5_ALWAYS_LINE_OF_SIGHT;
        CHECK_FALSE(IsIgnoreLosSpell(&plain.GetEntry()));
        CHECK_FALSE(IsIgnoreLosSpell(&magicWings.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a cast with range index 13 ignores line of sight", "[unit][spells]")
{
    SpellRow row(1);
    CHECK_FALSE(IsIgnoreLosSpellCast(&row.GetEntry()));

    row.GetEntry().rangeIndex = 13;
    CHECK(IsIgnoreLosSpellCast(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a mechanic mask has bit mechanic - 1", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.Mechanic = MECHANIC_CHARM;                          // 1 -> 0x001
    entry.EffectMechanic[EFFECT_INDEX_1] = MECHANIC_ROOT;     // 7 -> 0x040
    entry.EffectMechanic[EFFECT_INDEX_2] = MECHANIC_STUN;     // 12 -> 0x800

    CHECK(GetAllSpellMechanicMask(&entry) == 0x841u);
    CHECK(GetSpellMechanicMask(&entry, EFFECT_MASK_INDEX_1) == 0x041u);
    CHECK(GetSpellMechanicMask(&entry, 0) == 0x001u);

    SpellRow none(2);
    CHECK(GetAllSpellMechanicMask(&none.GetEntry()) == 0u);
}

TEST_CASE("SpellMgr: an effect mechanic falls back to the spell mechanic", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    CHECK(GetEffectMechanic(&entry, EFFECT_INDEX_0) == MECHANIC_NONE);

    entry.Mechanic = MECHANIC_STUN;
    entry.EffectMechanic[EFFECT_INDEX_1] = MECHANIC_ROOT;

    CHECK(GetEffectMechanic(&entry, EFFECT_INDEX_0) == MECHANIC_STUN);
    CHECK(GetEffectMechanic(&entry, EFFECT_INDEX_1) == MECHANIC_ROOT);
}

TEST_CASE("SpellMgr: allowed mechanics come from mechanic immunity auras", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    entry.EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MECHANIC_IMMUNITY;
    entry.EffectMiscValue[EFFECT_INDEX_0] = MECHANIC_STUN;    // 12 -> 0x800
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    entry.EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_MECHANIC_IMMUNITY_MASK;
    entry.EffectMiscValue[EFFECT_INDEX_1] = 0x041;            // already a mask: charm and root

    CHECK(GetAllowedMechanicMask(&entry) == 0x841u);

    SECTION("an empty effect slot is skipped")
    {
        entry.Effect[EFFECT_INDEX_1] = SPELL_EFFECT_NONE;
        CHECK(GetAllowedMechanicMask(&entry) == 0x800u);
    }
}

TEST_CASE("SpellMgr: most auras are removed on stacking", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STAT;
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_PERIODIC_DAMAGE;

    CHECK_FALSE(IsAuraRemoveOnStacking(&row.GetEntry(), EFFECT_INDEX_0));
    CHECK(IsAuraRemoveOnStacking(&row.GetEntry(), EFFECT_INDEX_1));
}

TEST_CASE("SpellMgr: a spell with damage only is not binary", "[unit][spells]")
{
    SpellRow empty(1);
    CHECK_FALSE(IsBinarySpell(empty.GetEntry()));

    SpellRow fireball(2);
    fireball.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 500);
    CHECK_FALSE(IsBinarySpell(fireball.GetEntry()));

    SpellRow dummy(3);
    dummy.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_DUMMY, TARGET_UNIT_ENEMY, 0);
    CHECK_FALSE(IsBinarySpell(dummy.GetEntry()));
}

TEST_CASE("SpellMgr: a spell with no damage or only auras is binary", "[unit][spells]")
{
    SpellRow stun(1);
    stun.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
    stun.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STUN;
    CHECK(IsBinarySpell(stun.GetEntry()));

    SpellRow dot(2);
    dot.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 50);
    dot.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_PERIODIC_DAMAGE;
    CHECK(IsBinarySpell(dot.GetEntry()));
}

TEST_CASE("SpellMgr: damage with a side effect on the same target is binary", "[unit][spells]")
{
    // Frostbolt shape: damage and a slow on the same enemy
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 500);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, -40);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_MOD_DECREASE_SPEED;

    CHECK(IsBinarySpell(row.GetEntry()));

    SECTION("the damage effect alone is not binary")
    {
        CHECK_FALSE(IsBinarySpell(row.GetEntry(), EFFECT_MASK_INDEX_0));
    }
    SECTION("the side effect on another target is not binary")
    {
        row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_1] = TARGET_UNIT_CASTER;
        CHECK_FALSE(IsBinarySpell(row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a spell with a damage class is resistable", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_NONE;
    CHECK_FALSE(IsResistableSpell(&row.GetEntry()));

    row.GetEntry().DmgClass = SPELL_DAMAGE_CLASS_MAGIC;
    CHECK(IsResistableSpell(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a channeled delayed spell is a listed channel", "[unit][spells]")
{
    SpellRow fumping(39238);    // listed by id in IsChanneledDelayedSpell
    CHECK_FALSE(IsChanneledDelayedSpell(&fumping.GetEntry()));

    fumping.GetEntry().AttributesEx = SPELL_ATTR_EX_IS_CHANNELED;
    CHECK(IsChanneledDelayedSpell(&fumping.GetEntry()));

    SpellRow other(1);
    other.GetEntry().AttributesEx = SPELL_ATTR_EX_IS_CHANNELED;
    CHECK_FALSE(IsChanneledDelayedSpell(&other.GetEntry()));
}

TEST_CASE("SpellMgr: area aura and persistent aura effects", "[unit][spells]")
{
    CHECK(IsAreaAuraEffect(SPELL_EFFECT_APPLY_AREA_AURA_PARTY));
    CHECK(IsAreaAuraEffect(SPELL_EFFECT_APPLY_AREA_AURA_OWNER));
    CHECK_FALSE(IsAreaAuraEffect(SPELL_EFFECT_APPLY_AURA));
    CHECK(IsPersistentAuraEffect(SPELL_EFFECT_PERSISTENT_AREA_AURA));
    CHECK_FALSE(IsPersistentAuraEffect(SPELL_EFFECT_APPLY_AREA_AURA_PARTY));

    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 10);
    CHECK_FALSE(HasAreaAuraEffect(&row.GetEntry()));
    CHECK_FALSE(HasPersistentAuraEffect(&row.GetEntry()));

    row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_PERSISTENT_AREA_AURA, TARGET_LOCATION_CASTER_SRC, 10);
    CHECK(HasPersistentAuraEffect(&row.GetEntry()));
    CHECK_FALSE(HasAreaAuraEffect(&row.GetEntry()));
}

TEST_CASE("SpellMgr: a spell is only self targeting when every effect hits the caster", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_HEAL, TARGET_UNIT_CASTER, 50);
    CHECK(IsOnlySelfTargeting(&row.GetEntry()));

    SECTION("an enemy in target A")
    {
        row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_UNIT_ENEMY, 10);
        CHECK_FALSE(IsOnlySelfTargeting(&row.GetEntry()));
    }
    SECTION("an enemy in target B")
    {
        row.GetEntry().EffectImplicitTargetB[EFFECT_INDEX_1] = TARGET_UNIT_ENEMY;
        CHECK_FALSE(IsOnlySelfTargeting(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: target modes that start at the caster", "[unit][spells]")
{
    CHECK(IsCasterSourceTarget(TARGET_UNIT_CASTER));
    CHECK(IsCasterSourceTarget(TARGET_ENUM_UNITS_ENEMY_IN_CONE_24));
    CHECK_FALSE(IsCasterSourceTarget(TARGET_UNIT_ENEMY));
    CHECK_FALSE(IsCasterSourceTarget(TARGET_NONE));
}

TEST_CASE("SpellMgr: point and unit target modes", "[unit][spells]")
{
    CHECK(IsPointEffectTarget(TARGET_LOCATION_DATABASE));
    CHECK(IsPointEffectTarget(TARGET_LOCATION_CASTER_SRC));
    CHECK_FALSE(IsPointEffectTarget(TARGET_UNIT_ENEMY));

    CHECK(IsUnitTargetTarget(TARGET_UNIT_ENEMY));
    CHECK(IsUnitTargetTarget(TARGET_UNIT_FRIEND));
    CHECK_FALSE(IsUnitTargetTarget(TARGET_UNIT_CASTER));
    CHECK_FALSE(IsUnitTargetTarget(TARGET_LOCATION_DATABASE));
}

TEST_CASE("SpellMgr: a spell with script unit target", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_DUMMY, TARGET_UNIT_ENEMY, 0);
    CHECK_FALSE(IsSpellWithScriptUnitTarget(&row.GetEntry()));

    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_DUMMY, TARGET_UNIT_SCRIPT_NEAR_CASTER, 0);
    CHECK(IsSpellWithScriptUnitTarget(&row.GetEntry()));

    SECTION("an empty effect slot is skipped")
    {
        row.GetEntry().Effect[EFFECT_INDEX_1] = SPELL_EFFECT_NONE;
        CHECK_FALSE(IsSpellWithScriptUnitTarget(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a spell with caster source targets only", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_SCHOOL_DAMAGE, TARGET_ENUM_UNITS_ENEMY_IN_CONE_24, 10);
    CHECK(IsSpellWithCasterSourceTargetsOnly(&row.GetEntry()));

    SECTION("a unit target in target B")
    {
        row.GetEntry().EffectImplicitTargetB[EFFECT_INDEX_1] = TARGET_UNIT_ENEMY;
        CHECK_FALSE(IsSpellWithCasterSourceTargetsOnly(&row.GetEntry()));
    }
    SECTION("an effect with no target at all")
    {
        row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_DUMMY, TARGET_NONE, 0);
        CHECK_FALSE(IsSpellWithCasterSourceTargetsOnly(&row.GetEntry()));
    }
}

TEST_CASE("SpellMgr: single unit target modes are checked at cast, caster modes are not", "[unit][spells]")
{
    CHECK(IsCheckCastTarget(TARGET_UNIT_ENEMY));
    CHECK(IsCheckCastTarget(TARGET_UNIT_FRIEND));
    CHECK_FALSE(IsCheckCastTarget(TARGET_UNIT_CASTER));
    CHECK_FALSE(IsCheckCastTarget(TARGET_UNIT_ENEMY_NEAR_CASTER));
    CHECK_FALSE(IsCheckCastTarget(TARGET_UNIT_SCRIPT_NEAR_CASTER));
    CHECK_FALSE(IsCheckCastTarget(TARGET_ENUM_UNITS_ENEMY_AOE_AT_SRC_LOC));
}

TEST_CASE("SpellMgr: HasSpellTarget looks at target A only", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_2, SPELL_EFFECT_DUMMY, TARGET_UNIT_FRIEND, 0);
    row.GetEntry().EffectImplicitTargetB[EFFECT_INDEX_0] = TARGET_UNIT_ENEMY;

    CHECK(HasSpellTarget(&row.GetEntry(), TARGET_UNIT_FRIEND));
    CHECK_FALSE(HasSpellTarget(&row.GetEntry(), TARGET_UNIT_ENEMY));
}

TEST_CASE("SpellMgr: a spell requires a target when any mode is a unit target", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    CHECK_FALSE(IsSpellRequireTarget(&row.GetEntry()));
    CHECK_FALSE(HasMissingTargetFromClient(&row.GetEntry()));

    row.GetEntry().EffectImplicitTargetB[EFFECT_INDEX_2] = TARGET_UNIT_ENEMY;
    CHECK(IsSpellRequireTarget(&row.GetEntry()));
    // the client only sends a target when effect 0 target A asks for one
    CHECK(HasMissingTargetFromClient(&row.GetEntry()));

    row.GetEntry().EffectImplicitTargetA[EFFECT_INDEX_0] = TARGET_UNIT_ENEMY;
    CHECK_FALSE(HasMissingTargetFromClient(&row.GetEntry()));
}

TEST_CASE("SpellMgr: AI autocasts a spell unless it is passive or marked not to", "[unit][spells]")
{
    SpellRow row(1);
    CHECK(IsAutocastable(&row.GetEntry()));

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_NO_AUTOCAST_AI;
    CHECK_FALSE(IsAutocastable(&row.GetEntry()));

    row.GetEntry().AttributesEx = 0;
    row.GetEntry().Attributes = SPELL_ATTR_PASSIVE;
    CHECK_FALSE(IsAutocastable(&row.GetEntry()));
}

TEST_CASE("SpellMgr: auras are removed on evade unless they fly, charm or are marked to stay", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_STAT;
    CHECK(IsSpellRemovedOnEvade(&row.GetEntry()));

    SECTION("fly aura")
    {
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_FLY;
        CHECK_FALSE(IsSpellRemovedOnEvade(&row.GetEntry()));
    }
    SECTION("possess aura")
    {
        row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MOD_POSSESS;
        CHECK_FALSE(IsSpellRemovedOnEvade(&row.GetEntry()));
    }
    SECTION("stays after combat")
    {
        row.GetEntry().AttributesEx = SPELL_ATTR_EX_AURA_STAYS_AFTER_COMBAT;
        CHECK_FALSE(IsSpellRemovedOnEvade(&row.GetEntry()));
    }
    SECTION("listed by id")
    {
        SpellRow innerFire(588);    // Inner Fire (Rank 1)
        CHECK_FALSE(IsSpellRemovedOnEvade(&innerFire.GetEntry()));
    }
}

TEST_CASE("SpellMgr: a root immunity on the caster that purges ignores root", "[unit][spells]")
{
    SpellRow row(1);
    row.SetEffect(EFFECT_INDEX_1, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_CASTER, 0);
    row.GetEntry().EffectApplyAuraName[EFFECT_INDEX_1] = SPELL_AURA_MECHANIC_IMMUNITY;
    row.GetEntry().EffectMiscValue[EFFECT_INDEX_1] = MECHANIC_ROOT;
    CHECK_FALSE(IsIgnoreRootSpell(&row.GetEntry()));

    row.GetEntry().AttributesEx = SPELL_ATTR_EX_IMMUNITY_PURGES_EFFECT;
    CHECK(IsIgnoreRootSpell(&row.GetEntry()));

    row.GetEntry().EffectMiscValue[EFFECT_INDEX_1] = MECHANIC_STUN;
    CHECK_FALSE(IsIgnoreRootSpell(&row.GetEntry()));
}

TEST_CASE("SpellMgr: removing all movement and control loss is a charm immunity in effect 0 only", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.EffectApplyAuraName[EFFECT_INDEX_0] = SPELL_AURA_MECHANIC_IMMUNITY;
    entry.EffectMiscValue[EFFECT_INDEX_0] = MECHANIC_CHARM;    // 1
    entry.AttributesEx = SPELL_ATTR_EX_IMMUNITY_PURGES_EFFECT;
    CHECK(IsSpellRemoveAllMovementAndControlLossEffects(&entry));

    entry.EffectApplyAuraName[EFFECT_INDEX_2] = SPELL_AURA_MOD_STAT;
    CHECK_FALSE(IsSpellRemoveAllMovementAndControlLossEffects(&entry));
}

TEST_CASE("SpellMgr: an outdoor passive is recast outdoors", "[unit][spells]")
{
    SpellRow row(1);
    row.GetEntry().Attributes = SPELL_ATTR_ONLY_OUTDOORS;
    CHECK_FALSE(IsNeedCastSpellAtOutdoor(&row.GetEntry()));

    row.GetEntry().Attributes = SPELL_ATTR_ONLY_OUTDOORS | SPELL_ATTR_PASSIVE;
    CHECK(IsNeedCastSpellAtOutdoor(&row.GetEntry()));
}
