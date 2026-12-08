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

#include "support/data/SpellRow.h"

#include <catch2/catch_test_macros.hpp>

using namespace MaNGOS::Test;

TEST_CASE("SpellEntry::HasAttribute reads the field of the attribute's set", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.Attributes = SPELL_ATTR_PASSIVE;

    CHECK(entry.HasAttribute(SPELL_ATTR_PASSIVE));
    CHECK_FALSE(entry.HasAttribute(SPELL_ATTR_EX_IS_CHANNELED));
    // SpellRow sets SPELL_ATTR_EX3_ALWAYS_HIT on every row
    CHECK(entry.HasAttribute(SPELL_ATTR_EX3_ALWAYS_HIT));

    entry.AttributesServerside = SPELL_ATTR_SS_IGNORE_EVADE;
    CHECK(entry.HasAttribute(SPELL_ATTR_SS_IGNORE_EVADE));
}

TEST_CASE("SpellEntry::GetAllEffectsMechanicMask has bit mechanic and skips empty effects", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.Mechanic = MECHANIC_CHARM;    // 1 -> 0x0002
    row.SetEffect(EFFECT_INDEX_0, SPELL_EFFECT_APPLY_AURA, TARGET_UNIT_ENEMY, 0);
    entry.EffectMechanic[EFFECT_INDEX_0] = MECHANIC_STUN;    // 12 -> 0x1000
    // a mechanic on an empty effect slot is ignored
    entry.EffectMechanic[EFFECT_INDEX_2] = MECHANIC_ROOT;

    CHECK(entry.GetAllEffectsMechanicMask() == 0x1002u);
    // GetAllSpellMechanicMask in SpellMgr.h uses bit mechanic - 1 and counts every slot
    CHECK(GetAllSpellMechanicMask(&entry) == 0x0841u);
}

TEST_CASE("SpellEntry::CanBeUsedInForm needs the form in Stances and not in StancesNot", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.Stances = 1 << (FORM_CAT - 1);

    CHECK(entry.CanBeUsedInForm(FORM_CAT));
    CHECK_FALSE(entry.CanBeUsedInForm(FORM_BEAR));

    entry.StancesNot = 1 << (FORM_CAT - 1);
    CHECK_FALSE(entry.CanBeUsedInForm(FORM_CAT));
}

TEST_CASE("SpellEntry::IsFitToFamily needs the family and a shared flag", "[unit][spells]")
{
    SpellRow row(1);
    SpellEntry& entry = row.GetEntry();
    entry.SpellFamilyName = SPELLFAMILY_MAGE;
    entry.SpellFamilyFlags = ClassFamilyMask(0x0000000000000021);

    CHECK(entry.IsFitToFamilyMask(0x0000000000000001));
    CHECK_FALSE(entry.IsFitToFamilyMask(0x0000000000000002));
    CHECK(entry.IsFitToFamily(SPELLFAMILY_MAGE, 0x0000000000000020));
    CHECK_FALSE(entry.IsFitToFamily(SPELLFAMILY_PRIEST, 0x0000000000000020));
    CHECK(entry.IsFitToFamily(SPELLFAMILY_MAGE, ClassFamilyMask(0x0000000000000001)));
}
