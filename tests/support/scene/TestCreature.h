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

#ifndef TEST_SUPPORT_SCENE_TEST_CREATURE_H
#define TEST_SUPPORT_SCENE_TEST_CREATURE_H

#include "CombatMap.h"

#include "AI/BaseAI/CreatureAI.h"

namespace MaNGOS::Test
{
    // A real Creature on the combat map, made without ObjectMgr or the database. Only the
    // creature builder makes one; a test holds a reference that its Scene owns.
    class TestCreature : public Creature
    {
        public:
            TestCreature(uint32 lowGuid, CreatureInfo const& info, uint32 level, uint32 health, float x, float y)
            {
                // A subclass may call the protected Object::_Create.
                Object::_Create(lowGuid, lowGuid, info.Entry, HIGHGUID_UNIT);
                this->*access(CreatureInfoTag {}) = &info;
                SetMap(&CombatMap::Get().GetMap());
                SetName(info.Name);
                SetLevel(level);
                this->*access(DamageByOthersTag {}) = 0;
                setFaction(info.Faction);
                SetObjectScale(1.0f);
                SetNativeDisplayId(TEST_DISPLAY_ID);
                SetUInt32Value(UNIT_FIELD_DISPLAYID, TEST_DISPLAY_ID);
                SetFloatValue(UNIT_FIELD_BOUNDINGRADIUS, 0.4f);
                SetFloatValue(UNIT_FIELD_COMBATREACH, 1.5f);
                SetFloatValue(UNIT_MOD_CAST_SPEED, 1.0f);
                SetMaxHealth(health);
                SetHealth(health);
                Relocate(x, y, 0.0f, 0.0f);
                SetRespawnCoord(x, y, 0.0f, 0.0f);
                GetMotionMaster()->Initialize();
                SetAI(std::make_unique<CreatureAI>(this));   // the plain core AI: threat, target selection, melee
                SetActiveObjectState(true);                  // updated by Map::Update without a player nearby
                GetMap()->Add(static_cast<Creature*>(this));
            }
            ~TestCreature() override
            {
                if (IsInWorld())
                    GetMap()->Remove(static_cast<Creature*>(this), false);
                this->*access(CreatureInfoTag {}) = nullptr;
            }

            void SetAI(std::unique_ptr<UnitAI> ai) { this->*access(UnitAiTag {}) = std::move(ai); }

            template<typename T>
            T& GetAI()
            {
                T* ai = dynamic_cast<T*>(AI());
                MANGOS_ASSERT(ai && "the creature runs another AI");
                return *ai;
            }

            // The cooldowns a finished cast of this spell starts: the global cooldown, then the
            // spell and category cooldowns, through the virtual Creature::AddCooldown.
            void StartCooldown(SpellRow const& spell)
            {
                AddGCD(spell.GetEntry());
                AddCooldown(spell.GetEntry());
            }
            using WorldObject::GetExpireTime;
            using WorldObject::UpdateCooldowns;
    };
}

#endif
