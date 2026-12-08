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

#ifndef TEST_SUPPORT_WORLD_PRIVATE_ACCESS_H
#define TEST_SUPPORT_WORLD_PRIVATE_ACCESS_H

#include "Entities/Creature.h"
#include "Globals/ObjectMgr.h"
#include "Maps/MapManager.h"
#include "MotionGenerators/MoveMap.h"
#include "Server/DBCStores.h"
#include "Server/SQLStorages.h"
#include "World/World.h"

namespace MaNGOS::Test
{
    // Every private member the tests read or write, in one place, each with the reason no public way
    // works. Access goes through explicit template instantiation, which may name a private member
    // without a change to the class.
    template<typename Tag, typename Tag::type Member>
    struct Expose
    {
            friend typename Tag::type access(Tag) { return Member; }
    };

    // The Unit constructor leaves it uninitialised and only combat start resets it. XP::Gain
    // reads it, so a creature that never fought gives a random XP cut.
    struct DamageByOthersTag
    {
            using type = uint32 Unit::*;
            friend type access(DamageByOthersTag);
    };
    template struct Expose<DamageByOthersTag, &Unit::m_damageByOthers>;

    // Only Creature::Create sets the template, and it needs ObjectMgr and the database.
    struct CreatureInfoTag
    {
            using type = CreatureInfo const* Creature::*;
            friend type access(CreatureInfoTag);
    };
    template struct Expose<CreatureInfoTag, &Creature::m_creatureInfo>;

    // Only Creature::AIM_Initialize sets the AI, and it picks it from the database.
    struct UnitAiTag
    {
            using type = std::unique_ptr<UnitAI> Creature::*;
            friend type access(UnitAiTag);
    };
    template struct Expose<UnitAiTag, &Creature::m_ai>;

    // The world clock. Only World::Update moves it, from the wall clock.
    struct WorldTimeTag
    {
            using type = TimePoint*;
            friend type access(WorldTimeTag);
    };
    struct WorldMsTimeTag
    {
            using type = uint32*;
            friend type access(WorldMsTimeTag);
    };
    struct WorldDiffTag
    {
            using type = uint32*;
            friend type access(WorldDiffTag);
    };
    template struct Expose<WorldTimeTag, &World::m_currentTime>;
    template struct Expose<WorldMsTimeTag, &World::m_currentMSTime>;
    template struct Expose<WorldDiffTag, &World::m_currentDiff>;

    // DBC stores only fill from a .dbc file.
    template<typename T>
    struct DbcCountTag
    {
            using type = uint32 DBCStorage<T>::*;
            friend type access(DbcCountTag);
    };
    template<typename T>
    struct DbcIndexTag
    {
            using type = T** DBCStorage<T>::*;
            friend type access(DbcIndexTag);
    };
#define TEST_EXPOSE_DBC(T)                                          \
    template struct Expose<DbcCountTag<T>, &DBCStorage<T>::nCount>; \
    template struct Expose<DbcIndexTag<T>, &DBCStorage<T>::indexTable>
    TEST_EXPOSE_DBC(MapEntry);
    TEST_EXPOSE_DBC(FactionTemplateEntry);
    TEST_EXPOSE_DBC(SpellCategoryEntry);
    TEST_EXPOSE_DBC(SpellRangeEntry);
    TEST_EXPOSE_DBC(SpellDurationEntry);
    TEST_EXPOSE_DBC(SpellCastTimesEntry);
    TEST_EXPOSE_DBC(SpellRadiusEntry);
    TEST_EXPOSE_DBC(CreatureDisplayInfoEntry);
    TEST_EXPOSE_DBC(CreatureModelDataEntry);
    TEST_EXPOSE_DBC(SpellShapeshiftFormEntry);
#undef TEST_EXPOSE_DBC

    // spell_template is an SQLStorage, which only fills from the database.
    struct SqlIndexTag
    {
            using type = char** SQLStorage::*;
            friend type access(SqlIndexTag);
    };
    struct SqlMaxEntryTag
    {
            using type = uint32 SQLStorageBase::*;
            friend type access(SqlMaxEntryTag);
    };
    template struct Expose<SqlIndexTag, &SQLStorage::m_Index>;
    template struct Expose<SqlMaxEntryTag, &SQLStorageBase::m_maxEntry>;

    // Every Map copies these containers out of ObjectMgr when it is built. Only the database
    // loaders create them, and Map code uses them without a null check.
    struct SpawnGroupsTag
    {
            using type = std::shared_ptr<SpawnGroupEntryContainer> ObjectMgr::*;
            friend type access(SpawnGroupsTag);
    };
    struct SpellListsTag
    {
            using type = std::shared_ptr<CreatureSpellListContainer> ObjectMgr::*;
            friend type access(SpellListsTag);
    };
    struct PetAutocastTag
    {
            using type = std::shared_ptr<PetAutocastSpellMap> ObjectMgr::*;
            friend type access(PetAutocastTag);
    };
    template struct Expose<SpawnGroupsTag, &ObjectMgr::m_spawnGroupContainer>;
    template struct Expose<SpellListsTag, &ObjectMgr::m_spellListContainer>;
    template struct Expose<PetAutocastTag, &ObjectMgr::m_petAutocastContainer>;

    // MMapManager::loadMap asserts unless the map has a record, and only a .mmap file makes one.
    struct LoadedMMapsTag
    {
            using type = std::unordered_map<uint32, std::unique_ptr<MMAP::MMapData>> MMAP::MMapManager::*;
            friend type access(LoadedMMapsTag);
    };
    template struct Expose<LoadedMMapsTag, &MMAP::MMapManager::loadedMMaps>;

    // Map::Update runs each grid through this state machine. Only MapManager::Initialize sets
    // it up, and that also creates every continent.
    struct InitGridStatesTag
    {
            using type = void (MapManager::*)();
            friend type access(InitGridStatesTag);
    };
    template struct Expose<InitGridStatesTag, &MapManager::InitStateMachine>;
}

#endif
