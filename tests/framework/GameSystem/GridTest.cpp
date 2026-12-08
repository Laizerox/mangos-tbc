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

#include "GameSystem/Grid.h"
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

    using TestGrid = Grid<Wolf, WorldTypes, GridTypes>;
}

TEST_CASE("Grid keeps world objects and grid objects apart", "[unit][framework]")
{
    TestGrid grid;
    Wolf wolf;
    Bear bear;
    Tree tree;

    CHECK(grid.AddWorldObject(&wolf));
    CHECK(grid.AddGridObject(&bear));
    CHECK(grid.AddGridObject(&tree));

    CountingVisitor counter;
    TypeContainerVisitor<CountingVisitor, TypeMapContainer<WorldTypes>> worldVisitor(counter);
    grid.Visit(worldVisitor);
    CHECK(counter.m_wolves == 1);
    CHECK(counter.m_bears == 0);

    TypeContainerVisitor<CountingVisitor, TypeMapContainer<GridTypes>> gridVisitor(counter);
    grid.Visit(gridVisitor);
    CHECK(counter.m_bears == 1);
    CHECK(counter.m_trees == 1);
}

TEST_CASE("Grid::RemoveWorldObject and RemoveGridObject unlink the object", "[unit][framework]")
{
    TestGrid grid;
    Wolf wolf;
    Bear bear;
    grid.AddWorldObject(&wolf);
    grid.AddGridObject(&bear);

    CHECK(grid.RemoveWorldObject(&wolf));
    CHECK(grid.RemoveGridObject(&bear));

    CHECK_FALSE(wolf.GetGridRef().isValid());
    CHECK_FALSE(bear.GetGridRef().isValid());
}

TEST_CASE("Grid::ActiveObjectsInGrid counts world objects and active grid objects", "[unit][framework]")
{
    TestGrid grid;
    Wolf wolf;
    Bear activeBear;
    activeBear.m_active = true;
    Bear idleBear;
    Tree activeTree;
    activeTree.m_active = true;

    CHECK(grid.ActiveObjectsInGrid() == 0);

    grid.AddWorldObject(&wolf);
    grid.AddGridObject(&activeBear);
    grid.AddGridObject(&idleBear);
    grid.AddGridObject(&activeTree);

    // 1 world object of the active type + 2 active grid objects
    CHECK(grid.ActiveObjectsInGrid() == 3);

    grid.RemoveGridObject(&activeBear);
    CHECK(grid.ActiveObjectsInGrid() == 2);
}
