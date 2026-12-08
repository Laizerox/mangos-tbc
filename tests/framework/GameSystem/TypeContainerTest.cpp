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

#include "GameSystem/GridReference.h"
#include "GameSystem/TypeContainer.h"

#include <catch2/catch_test_macros.hpp>

namespace
{
    struct Wolf
    {
            GridReference<Wolf>& GetGridRef() { return m_gridRef; }
            GridReference<Wolf> m_gridRef;
    };

    struct Bear
    {
            GridReference<Bear>& GetGridRef() { return m_gridRef; }
            GridReference<Bear> m_gridRef;
    };

    struct Fox
    {
    };

    using StoredTypes = TYPELIST_2(Wolf, Bear);
}

TEST_CASE("TypeUnorderedMapContainer finds an object by type and key", "[unit][framework]")
{
    TypeUnorderedMapContainer<StoredTypes, uint32> store;
    Wolf wolf;
    Bear bear;

    CHECK(store.insert(1u, &wolf));
    CHECK(store.insert(1u, &bear));

    CHECK(store.find(1u, (Wolf*)nullptr) == &wolf);
    CHECK(store.find(1u, (Bear*)nullptr) == &bear);
    CHECK(store.find(2u, (Wolf*)nullptr) == nullptr);
}

TEST_CASE("TypeUnorderedMapContainer::insert of the same object twice returns false", "[unit][framework]")
{
    TypeUnorderedMapContainer<StoredTypes, uint32> store;
    Bear bear;

    CHECK(store.insert(7u, &bear));
    CHECK_FALSE(store.insert(7u, &bear));
}

TEST_CASE("TypeUnorderedMapContainer ignores a type it does not store", "[unit][framework]")
{
    TypeUnorderedMapContainer<StoredTypes, uint32> store;
    Fox fox;

    CHECK_FALSE(store.insert(1u, &fox));
    CHECK(store.find(1u, (Fox*)nullptr) == nullptr);
    CHECK_FALSE(store.erase(1u, &fox));
}

TEST_CASE("TypeUnorderedMapContainer::erase removes only that type", "[unit][framework]")
{
    TypeUnorderedMapContainer<StoredTypes, uint32> store;
    Wolf wolf;
    Bear bear;
    store.insert(3u, &wolf);
    store.insert(3u, &bear);

    CHECK(store.erase(3u, &bear));

    CHECK(store.find(3u, (Bear*)nullptr) == nullptr);
    CHECK(store.find(3u, (Wolf*)nullptr) == &wolf);
    // erase reports true for a stored type even when the key is missing
    CHECK(store.erase(99u, &bear));
}

TEST_CASE("TypeUnorderedMapContainer iterates the head type", "[unit][framework]")
{
    TypeUnorderedMapContainer<StoredTypes, uint32> store;
    Wolf first;
    Wolf second;
    store.insert(1u, &first);
    store.insert(2u, &second);

    size_t count = 0;
    for (auto itr = store.begin<Wolf>(); itr != store.end<Wolf>(); ++itr)
        ++count;

    CHECK(count == 2);
}

TEST_CASE("TypeMapContainer counts each type on its own", "[unit][framework]")
{
    TypeMapContainer<StoredTypes> grid;
    Wolf wolfA;
    Wolf wolfB;
    Bear bear;

    CHECK(grid.insert(&wolfA));
    CHECK(grid.insert(&wolfB));
    CHECK(grid.insert(&bear));

    CHECK(grid.Count<Wolf>() == 2);
    CHECK(grid.Count<Bear>() == 1);
    CHECK(grid.Count<Fox>() == 0);
}

TEST_CASE("TypeMapContainer::remove unlinks the object", "[unit][framework]")
{
    TypeMapContainer<StoredTypes> grid;
    Wolf wolf;
    Bear bear;
    grid.insert(&wolf);
    grid.insert(&bear);

    CHECK(grid.remove(&wolf));

    CHECK_FALSE(wolf.GetGridRef().isValid());
    CHECK(grid.Count<Wolf>() == 0);
    CHECK(grid.Count<Bear>() == 1);
}

TEST_CASE("TypeMapContainer rejects a type it does not store", "[unit][framework]")
{
    TypeMapContainer<StoredTypes> grid;
    Fox fox;

    CHECK_FALSE(grid.insert(&fox));
    CHECK_FALSE(grid.remove(&fox));
}

TEST_CASE("An object outliving its TypeMapContainer is left unlinked", "[unit][framework]")
{
    Wolf wolf;
    {
        TypeMapContainer<StoredTypes> grid;
        grid.insert(&wolf);
        REQUIRE(wolf.GetGridRef().isValid());
    }

    CHECK_FALSE(wolf.GetGridRef().isValid());
}
