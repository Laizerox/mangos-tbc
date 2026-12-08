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
