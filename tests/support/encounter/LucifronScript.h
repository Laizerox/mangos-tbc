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

#ifndef TEST_SUPPORT_ENCOUNTER_LUCIFRON_SCRIPT_H
#define TEST_SUPPORT_ENCOUNTER_LUCIFRON_SCRIPT_H

#include "support/world/Clock.h"

#include "AI/ScriptDevAI/include/sc_common.h"
#include "AI/ScriptDevAI/base/CombatAI.h"
#include "AI/ScriptDevAI/scripts/eastern_kingdoms/molten_core/molten_core.h"

#include <functional>
#include <vector>

// The Lucifron boss script exactly as it ships, compiled into the test inside its own namespace.
// The headers it uses are included first, outside the namespace, so their include guards skip
// them inside it. Everything the .cpp itself defines (boss_lucifronAI, AddSC_boss_lucifron, the
// spell enum) lands in script_under_test::, so there is no clash with the copy in libgame when
// the server is built with BUILD_SCRIPTDEV=ON.
// Include this from exactly one .cpp per test executable: AddSC_boss_lucifron is not inline.
namespace script_under_test
{
#include "AI/ScriptDevAI/scripts/eastern_kingdoms/molten_core/boss_lucifron.cpp"
}

namespace MaNGOS::Test
{
    // A probe: records what the script tries to cast instead of running the spell system, to read
    // its ability timers alone. A recorder cannot do this, because it only sees casts the core
    // accepted. Like a real caster, at most one cast goes out per tick: once one succeeds, later
    // attempts in the same tick fail with CAST_FAIL_IS_CASTING and stay ready for the next.
    struct LucifronProbe : script_under_test::boss_lucifronAI
    {
            struct Cast
            {
                    Milliseconds at;
                    uint32 spell;
                    bool operator==(Cast const&) const = default;
            };

            using boss_lucifronAI::boss_lucifronAI;

            std::function<Milliseconds()> m_now;
            std::vector<Cast> m_casts;
            bool m_blocked = false;              // e.g. silenced
            uint32 m_tick = 0;                  // advanced by the test before each update
            uint32 m_lastCastTick = UINT32_MAX;

            CanCastResult DoCastSpellIfCan(Unit* /*target*/, uint32 spellId, uint32 /*flags*/ = 0) override
            {
                if (m_blocked)
                    return CAST_FAIL_STATE;
                if (m_lastCastTick == m_tick)
                    return CAST_FAIL_IS_CASTING;
                m_lastCastTick = m_tick;
                m_casts.push_back({m_now(), spellId});
                return CAST_OK;
            }

            std::vector<Milliseconds> GetTimesOf(uint32 spell) const
            {
                std::vector<Milliseconds> out;
                for (Cast const& c : m_casts)
                    if (c.spell == spell)
                        out.push_back(c.at);
                return out;
            }
    };
}

#endif
