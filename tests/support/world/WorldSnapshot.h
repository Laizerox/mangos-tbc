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

#ifndef TEST_SUPPORT_WORLD_WORLD_SNAPSHOT_H
#define TEST_SUPPORT_WORLD_WORLD_SNAPSHOT_H

#include "World/World.h"
#include "Util/Util.h"

#include <array>
#include <random>
#include <string>
#include <vector>

namespace MaNGOS::Test
{
    // Global state a test may change through public calls: every sWorld config value and the
    // server random generator. Taken once at run start, compared after each test case and put
    // back, so a test never sees what the one before it set.
    class WorldSnapshot
    {
        public:
            WorldSnapshot() : m_random(*GetRandomGenerator())
            {
                for (uint32 i = 0; i < CONFIG_UINT32_VALUE_COUNT; ++i)
                    m_uint32[i] = sWorld.getConfig(eConfigUInt32Values(i));
                for (uint32 i = 0; i < CONFIG_INT32_VALUE_COUNT; ++i)
                    m_int32[i] = sWorld.getConfig(eConfigInt32Values(i));
                for (uint32 i = 0; i < CONFIG_FLOAT_VALUE_COUNT; ++i)
                    m_float[i] = sWorld.getConfig(eConfigFloatValues(i));
                for (uint32 i = 0; i < CONFIG_BOOL_VALUE_COUNT; ++i)
                    m_bool[i] = sWorld.getConfig(eConfigBoolValues(i));
            }

            void Restore() const
            {
                for (uint32 i = 0; i < CONFIG_UINT32_VALUE_COUNT; ++i)
                    sWorld.setConfig(eConfigUInt32Values(i), m_uint32[i]);
                for (uint32 i = 0; i < CONFIG_INT32_VALUE_COUNT; ++i)
                    sWorld.setConfig(eConfigInt32Values(i), m_int32[i]);
                for (uint32 i = 0; i < CONFIG_FLOAT_VALUE_COUNT; ++i)
                    sWorld.setConfig(eConfigFloatValues(i), m_float[i]);
                for (uint32 i = 0; i < CONFIG_BOOL_VALUE_COUNT; ++i)
                    sWorld.setConfig(eConfigBoolValues(i), m_bool[i]);
                *GetRandomGenerator() = m_random;
            }

            // What differs between this snapshot and another, one line per value.
            std::vector<std::string> GetChanges(WorldSnapshot const& now) const
            {
                std::vector<std::string> out;
                auto compare = [&out](char const* kind, auto const& was, auto const& is)
                {
                    for (size_t i = 0; i < was.size(); ++i)
                        if (was[i] != is[i])
                            out.push_back(std::string(kind) + " config value " + std::to_string(i));
                };
                compare("uint32", m_uint32, now.m_uint32);
                compare("int32", m_int32, now.m_int32);
                compare("float", m_float, now.m_float);
                compare("bool", m_bool, now.m_bool);
                if (m_random != now.m_random)
                    out.push_back("random generator state");
                return out;
            }

        private:
            std::array<uint32, CONFIG_UINT32_VALUE_COUNT> m_uint32 {};
            std::array<int32, CONFIG_INT32_VALUE_COUNT> m_int32 {};
            std::array<float, CONFIG_FLOAT_VALUE_COUNT> m_float {};
            std::array<bool, CONFIG_BOOL_VALUE_COUNT> m_bool {};
            std::mt19937 m_random;
    };
}

#endif
