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

#ifndef TEST_SUPPORT_WORLD_SCOPED_CONFIG_H
#define TEST_SUPPORT_WORLD_SCOPED_CONFIG_H

#include "World/World.h"

namespace MaNGOS::Test
{
    // Sets one sWorld config value and writes the old one back when it goes.
    template<typename Key, typename Value>
    class ScopedConfig
    {
        public:
            ScopedConfig(Key key, Value value) : m_key(key), m_saved(sWorld.getConfig(key)) { sWorld.setConfig(key, value); }
            ~ScopedConfig() { sWorld.setConfig(m_key, m_saved); }
            ScopedConfig(ScopedConfig const&) = delete;
            ScopedConfig& operator=(ScopedConfig const&) = delete;

        private:
            Key m_key;
            Value m_saved;
    };

    template<typename Key, typename Value>
    ScopedConfig(Key, Value) -> ScopedConfig<Key, decltype(sWorld.getConfig(Key {}))>;
}

#endif
