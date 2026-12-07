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

#ifndef TEST_SUPPORT_SCENE_COMBAT_MAP_H
#define TEST_SUPPORT_SCENE_COMBAT_MAP_H

#include "support/data/SpellRow.h"

#include "AI/EventAI/CreatureEventAIMgr.h"
#include "DBScripts/ScriptMgr.h"
#include "Entities/CreatureSpellList.h"
#include "Globals/CombatCondition.h"
#include "Globals/UnitCondition.h"
#include "Maps/MapPersistentStateMgr.h"
#include "Maps/SpawnGroupDefines.h"
#include "Spells/SpellTargets.h"
#include "World/WorldStateExpression.h"

namespace MaNGOS::Test
{
    enum : uint32
    {
        TEST_MAP_ID = 13,
        TEST_DISPLAY_ID = 1,
        FACTION_TEMPLATE_MONSTER = 1,
        FACTION_TEMPLATE_RAID = 2
    };

    // The one test map: an initialised map with grids, two hostile factions, one creature model and
    // the spell shape rows, where creatures are really added. Map::Update runs creature updates,
    // the spell pipeline, auras, threat and movement as in mangosd. No database, DBC, map or vmap
    // file is read.
    class CombatMap
    {
        public:
            static constexpr uint32 MaxSpellId = 100'000;

            // Created on first use and kept until exit: Map is not built to be torn down outside
            // mangosd. It changes no config and leaves the random generator as it found it,
            // because the listener resets both after each test.
            static CombatMap& Get()
            {
                static CombatMap* world = []
                {
                    // Building the map draws random numbers. Put the generator back, so the test
                    // that happens to build it draws the same numbers as every other test.
                    std::mt19937 const saved = *GetRandomGenerator();
                    auto* built = new CombatMap();
                    *GetRandomGenerator() = saved;
                    return built;
                }();
                return *world;
            }

            Map& GetMap() { return *m_map; }

            void SetSpell(uint32 id, SpellEntry const* spell)
            {
                MANGOS_ASSERT(id < MaxSpellId);
                m_spellIndex[id] = reinterpret_cast<char*>(const_cast<SpellEntry*>(spell));
            }

        private:
            CombatMap()
            {
                (void)sLog;
                (void)sWorld;

                MapEntry map {};
                map.MapID = TEST_MAP_ID;
                map.map_type = MAP_COMMON;
                InstallDbcRows(sMapStore, {map}, [](MapEntry const& e)
                {
                    return e.MapID;
                });

                FactionTemplateEntry monster {}, raid {};
                monster.ID = FACTION_TEMPLATE_MONSTER;
                monster.faction = 1001;
                monster.factionGroupMask = FACTION_GROUP_MASK_MONSTER;
                monster.enemyGroupMask = FACTION_GROUP_MASK_PLAYER;
                raid.ID = FACTION_TEMPLATE_RAID;
                raid.faction = 1002;
                raid.factionGroupMask = FACTION_GROUP_MASK_PLAYER;
                raid.enemyGroupMask = FACTION_GROUP_MASK_MONSTER;
                InstallDbcRows(sFactionTemplateStore, {monster, raid}, [](FactionTemplateEntry const& e)
                {
                    return e.ID;
                });

                SpellShapeRows::Install();

                // One humanoid-sized model: line of sight and reach read collision data from these.
                CreatureDisplayInfoEntry display {};
                display.Displayid = TEST_DISPLAY_ID;
                display.ModelId = 1;
                display.scale = 1.0f;
                InstallDbcRows(sCreatureDisplayInfoStore, {display}, [](CreatureDisplayInfoEntry const& e)
                {
                    return e.Displayid;
                });
                CreatureModelDataEntry model {};
                model.Id = 1;
                model.Scale = 1.0f;
                model.CollisionWidth = 0.4f;
                model.CollisionHeight = 2.0f;
                InstallDbcRows(sCreatureModelDataStore, {model}, [](CreatureModelDataEntry const& e)
                {
                    return e.Id;
                });

                // An empty spell_template index, allocated the way SQLStorage::Free releases it.
                MANGOS_ASSERT(sSpellTemplate.GetMaxEntry() == 0);
                m_spellIndex = new char*[MaxSpellId]();
                sSpellTemplate.*access(SqlIndexTag {}) = m_spellIndex;
                sSpellTemplate.*access(SqlMaxEntryTag {}) = MaxSpellId;

                EnsureContainer(sObjectMgr.*access(SpawnGroupsTag {}));
                EnsureContainer(sObjectMgr.*access(SpellListsTag {}));
                EnsureContainer(sObjectMgr.*access(PetAutocastTag {}));

                // No navmesh files: same as mmap.enabled = 0 in mangosd.conf, paths are straight
                // lines. TerrainInfo::LoadMapAndVMap still calls MMapManager::loadMap for every
                // grid, and that asserts unless the map has a record, so give it an empty one.
                MMAP::MMapManager* mmaps = MMAP::MMapFactory::createOrGetMMapManager();
                mmaps->SetEnabled(false);
                (mmaps->*access(LoadedMMapsTag {})).emplace(uint32(TEST_MAP_ID), std::make_unique<MMAP::MMapData>(nullptr));

                (sMapMgr.*access(InitGridStatesTag {}))();

                m_map = new WorldMap(TEST_MAP_ID, 0, 0);
                GiveEmptyContainers(*m_map);
                m_map->Initialize(nullptr, false);
            }

            template<typename T>
            static void EnsureContainer(std::shared_ptr<T>& p)
            {
                if (!p)
                    p = std::make_shared<T>();
            }

            // Every Map copies these containers when it is built. They are null until the server
            // loads the database, and Map code uses them without a check.
            static void GiveEmptyContainers(Map& map)
            {
                MapDataContainer& data = map.GetMapDataContainer();
                if (!data.GetCreatureEventEntryAIMap())
                    data.SetEventAIContainers(std::make_shared<CreatureEventAI_Event_Map>(), std::make_shared<CreatureEventAI_Event_Map>(),
                        std::make_shared<CreatureEventAI_EventComputedData_Map>());
                for (uint32 i = 0; i < SCRIPT_TYPE_MAX; ++i)
                    if (!data.GetScriptMap(ScriptMapType(i)))
                        data.SetScriptMap(ScriptMapType(i), std::make_shared<ScriptMapMapName>());
                data.SetStringIdMaps(std::make_shared<StringIdMap>(), std::make_shared<StringIdMapByString>());
                if (!data.GetUnitConditions())
                    data.SetUnitConditions(std::make_shared<std::map<int32, UnitConditionEntry>>());
                // The two setters below are named the wrong way round in MapDataContainer.h: each
                // stores the container its parameter type says, not the one its name says.
                if (!data.GetWorldStateExpressions())
                    data.SetCombatConditions(std::make_shared<std::map<int32, WorldStateExpressionEntry>>());
                if (!data.GetCombatConditions())
                    data.SetWorldStateExpressions(std::make_shared<std::map<int32, CombatConditionEntry>>());
            }

            Map* m_map;
            char** m_spellIndex;
    };
}

#endif
