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

#include "Common.h"
#include "Globals/SharedDefines.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

TEST_CASE("SharedDefines: the first school in a mask is its lowest bit", "[unit][spells]")
{
    auto [mask, school] = GENERATE(table<SpellSchoolMask, SpellSchools>({
        {SPELL_SCHOOL_MASK_NORMAL, SPELL_SCHOOL_NORMAL},
        {SPELL_SCHOOL_MASK_FIRE, SPELL_SCHOOL_FIRE},
        {SpellSchoolMask(SPELL_SCHOOL_MULTI_SHADOWFLAME), SPELL_SCHOOL_FIRE},    // fire is bit 2, shadow bit 5
        {SpellSchoolMask(SPELL_SCHOOL_MULTI_SPELLFROST), SPELL_SCHOOL_FROST},    // frost is bit 4, arcane bit 6
        {SPELL_SCHOOL_MASK_ARCANE, SPELL_SCHOOL_ARCANE},
        {SPELL_SCHOOL_MASK_NONE, SPELL_SCHOOL_NORMAL},                           // an empty mask falls back to normal
    }));
    CAPTURE(mask);
    CHECK(GetFirstSchoolInMask(mask) == school);
}

TEST_CASE("SharedDefines: a class quest sort maps to its class, any other sort to none", "[unit][quests]")
{
    CHECK(ClassByQuestSort(QUEST_SORT_WARLOCK) == CLASS_WARLOCK);
    CHECK(ClassByQuestSort(QUEST_SORT_DRUID) == CLASS_DRUID);
    CHECK(ClassByQuestSort(QUEST_SORT_COOKING) == 0);
    CHECK(ClassByQuestSort(-1) == 0);
}

TEST_CASE("SharedDefines: a gathering lock type maps to its skill, any other to none", "[unit][skills]")
{
    CHECK(SkillByLockType(LOCKTYPE_PICKLOCK) == SKILL_LOCKPICKING);
    CHECK(SkillByLockType(LOCKTYPE_HERBALISM) == SKILL_HERBALISM);
    CHECK(SkillByLockType(LOCKTYPE_MINING) == SKILL_MINING);
    CHECK(SkillByLockType(LOCKTYPE_FISHING) == SKILL_FISHING);
    CHECK(SkillByLockType(LOCKTYPE_OPEN) == SKILL_NONE);
}
