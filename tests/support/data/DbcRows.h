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

#ifndef TEST_SUPPORT_DATA_DBC_ROWS_H
#define TEST_SUPPORT_DATA_DBC_ROWS_H

#include "support/world/PrivateAccess.h"

#include <algorithm>
#include <vector>

namespace MaNGOS::Test
{
    // Rows that stay until the process exits, for stores that the shared test map and everything
    // on it keep pointers into. The index is allocated the way DBCStorage::Clear frees it, so the
    // store's own destructor cleans up at exit.
    template<typename T, typename IdOf>
    void InstallDbcRows(DBCStorage<T>& store, std::vector<T> const& rows, IdOf idOf)
    {
        MANGOS_ASSERT(store.GetNumRows() == 0 && "store already loaded or holds rows");
        uint32 maxId = 0;
        for (auto const& r : rows)
            maxId = std::max(maxId, uint32(idOf(r)));
        T** index = reinterpret_cast<T**>(new char[(maxId + 1) * sizeof(T*)]());
        for (auto const& r : rows)
            index[idOf(r)] = new T(r);
        store.*access(DbcIndexTag<T> {}) = index;
        store.*access(DbcCountTag<T> {}) = maxId + 1;
    }

    // Rows for one scope. Puts back whatever the store held before, so they can nest.
    template<typename T>
    class ScopedDbcRows
    {
        public:
            ScopedDbcRows(DBCStorage<T>& store, std::vector<T> rows)
                : m_store(store), m_rows(std::move(rows)),
                  m_savedIndex(store.*access(DbcIndexTag<T> {})), m_savedCount(store.*access(DbcCountTag<T> {}))
            {
                uint32 maxId = 0;
                for (auto const& r : m_rows)
                    maxId = std::max(maxId, r.ID);
                m_index.assign(maxId + 1, nullptr);
                for (auto& r : m_rows)
                    m_index[r.ID] = &r;
                m_store.*access(DbcIndexTag<T> {}) = m_index.data();
                m_store.*access(DbcCountTag<T> {}) = uint32(m_index.size());
            }
            ~ScopedDbcRows()
            {
                m_store.*access(DbcIndexTag<T> {}) = m_savedIndex;
                m_store.*access(DbcCountTag<T> {}) = m_savedCount;
            }
            ScopedDbcRows(ScopedDbcRows const&) = delete;
            ScopedDbcRows& operator=(ScopedDbcRows const&) = delete;

        private:
            DBCStorage<T>& m_store;
            std::vector<T> m_rows;
            std::vector<T*> m_index;
            T** m_savedIndex;
            uint32 m_savedCount;
    };
}

#endif
