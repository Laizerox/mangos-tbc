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

#ifndef TEST_SUPPORT_SCENE_TIMELINE_H
#define TEST_SUPPORT_SCENE_TIMELINE_H

#include "support/world/Clock.h"

#include "Entities/ObjectGuid.h"

#include <string>
#include <vector>

namespace MaNGOS::Test
{
    // What happened in a scene, in order. Recorders write to it; matchers and views read it.
    class Timeline
    {
        public:
            enum class Kind
            {
                Hit,       // a spell landed on the target
                Died,
            };

            struct Event
            {
                    Milliseconds at;       // since the origin
                    Kind kind;
                    uint32 spell;
                    std::string source;
                    std::string target;
            };

            void Add(Milliseconds now, Kind kind, uint32 spell, std::string source, std::string target)
            {
                m_events.push_back({now - m_origin, kind, spell, std::move(source), std::move(target)});
            }

            // Times count from here on, e.g. from the pull of an encounter. Events already
            // recorded keep their times.
            void SetOrigin(Milliseconds origin) { m_origin = origin; }

            std::vector<Event> const& GetEvents() const { return m_events; }

            std::vector<Milliseconds> GetTimesOf(Kind kind, uint32 spell) const
            {
                std::vector<Milliseconds> out;
                for (Event const& e : m_events)
                    if (e.kind == kind && e.spell == spell)
                        out.push_back(e.at);
                return out;
            }

        private:
            std::vector<Event> m_events;
            Milliseconds m_origin = 0ms;
    };
}

#endif
