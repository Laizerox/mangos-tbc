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
