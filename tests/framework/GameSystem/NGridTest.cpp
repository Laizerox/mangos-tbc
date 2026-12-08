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

#include "Platform/Define.h"

#include <iterator>    // LinkedList.h uses std::bidirectional_iterator_tag without including it

#include "GameSystem/NGrid.h"
#include "GameSystem/GridReference.h"
#include "GameSystem/TypeContainerVisitor.h"

#include <catch2/catch_test_macros.hpp>

namespace
{
    // Stand-ins for the world and grid object types a Map stores.
    template<class Self>
    struct GridObject
    {
            GridReference<Self>& GetGridRef() { return m_gridRef; }
            bool isActiveObject() const { return m_active; }

            GridReference<Self> m_gridRef;
            bool m_active = false;
    };

    struct Wolf : GridObject<Wolf>
    {
    };
    struct Bear : GridObject<Bear>
    {
    };
    struct Tree : GridObject<Tree>
    {
    };

    using WorldTypes = TYPELIST_1(Wolf);
    using GridTypes = TYPELIST_2(Bear, Tree);

    struct CountingVisitor
    {
            void Visit(GridRefManager<Wolf>& refs) { m_wolves += Count(refs); }
            void Visit(GridRefManager<Bear>& refs) { m_bears += Count(refs); }
            void Visit(GridRefManager<Tree>& refs) { m_trees += Count(refs); }

            template<class T>
            static int Count(GridRefManager<T>& refs)
            {
                int count = 0;
                for (auto itr = refs.begin(); itr != refs.end(); ++itr)
                    ++count;
                return count;
            }

            int m_wolves = 0;
            int m_bears = 0;
            int m_trees = 0;
    };

    using TestNGrid = NGrid<4, Wolf, WorldTypes, GridTypes>;
}

TEST_CASE("GridInfo unload lock comes from the explicit lock or active locks", "[unit][framework]")
{
    GridInfo unloadable(1000, true);
    CHECK_FALSE(unloadable.getUnloadLock());

    GridInfo locked(1000, false);
    CHECK(locked.getUnloadLock());

    unloadable.incUnloadActiveLock();
    unloadable.incUnloadActiveLock();
    CHECK(unloadable.getUnloadLock());
    unloadable.decUnloadActiveLock();
    CHECK(unloadable.getUnloadLock());
    unloadable.decUnloadActiveLock();
    CHECK_FALSE(unloadable.getUnloadLock());
}

TEST_CASE("GridInfo::decUnloadActiveLock stops at zero", "[unit][framework]")
{
    GridInfo info(1000, true);

    info.decUnloadActiveLock();
    info.incUnloadActiveLock();

    CHECK(info.getUnloadLock());
}

TEST_CASE("GridInfo time tracker counts down to the expiry", "[unit][framework]")
{
    GridInfo info(1000, true);

    info.UpdateTimeTracker(600);
    CHECK(info.getTimeTracker().GetExpiry() == 400);
    CHECK_FALSE(info.getTimeTracker().Passed());

    info.UpdateTimeTracker(400);
    CHECK(info.getTimeTracker().Passed());

    info.ResetTimeTracker(250);
    CHECK(info.getTimeTracker().GetExpiry() == 250);
}

TEST_CASE("NGrid starts invalid with its id and position", "[unit][framework]")
{
    TestNGrid grid(17, 3, 5, 1000, false);

    CHECK(grid.GetGridId() == 17);
    CHECK(grid.getX() == 3);
    CHECK(grid.getY() == 5);
    CHECK(grid.GetGridState() == GRID_STATE_INVALID);
    CHECK_FALSE(grid.isGridObjectDataLoaded());
    CHECK(grid.getUnloadLock());
    CHECK(grid.getTimeTracker().GetExpiry() == 1000);
}

TEST_CASE("NGrid puts an object into the cell it is given", "[unit][framework]")
{
    TestNGrid grid(1, 0, 0, 1000);
    Bear bear;

    CHECK(grid.AddGridObject(2, 3, &bear));

    CountingVisitor counter;
    TypeContainerVisitor<CountingVisitor, TypeMapContainer<GridTypes>> visitor(counter);
    grid.Visit(2, 3, visitor);
    CHECK(counter.m_bears == 1);

    grid.Visit(3, 2, visitor);
    CHECK(counter.m_bears == 1);

    CHECK(grid.RemoveGridObject(2, 3, &bear));
    CHECK_FALSE(bear.GetGridRef().isValid());
}

TEST_CASE("NGrid visits and counts across all cells", "[unit][framework]")
{
    TestNGrid grid(1, 0, 0, 1000);
    Wolf wolfA;
    Wolf wolfB;
    Tree tree;
    tree.m_active = true;

    grid.AddWorldObject(0, 0, &wolfA);
    grid.AddWorldObject(3, 3, &wolfB);
    grid.AddGridObject(1, 2, &tree);

    CountingVisitor counter;
    TypeContainerVisitor<CountingVisitor, TypeMapContainer<WorldTypes>> visitor(counter);
    grid.Visit(visitor);

    CHECK(counter.m_wolves == 2);
    CHECK(grid.ActiveObjectsInGrid() == 3);

    grid.RemoveWorldObject(3, 3, &wolfB);
    CHECK(grid.ActiveObjectsInGrid() == 2);
}
