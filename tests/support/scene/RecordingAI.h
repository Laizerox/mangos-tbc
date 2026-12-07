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

#ifndef TEST_SUPPORT_SCENE_RECORDING_AI_H
#define TEST_SUPPORT_SCENE_RECORDING_AI_H

#include "Timeline.h"

#include "AI/BaseAI/CreatureAI.h"

#include <functional>

namespace MaNGOS::Test
{
    // The plain core CreatureAI that also writes what hits it and its death to a timeline. Every
    // call goes on to CreatureAI, so it changes no behaviour.
    class RecordingAI : public CreatureAI
    {
        public:
            RecordingAI(Creature* creature, Timeline& timeline, std::function<Milliseconds()> now)
                : CreatureAI(creature), m_timeline(timeline), m_now(std::move(now)) {}

            void SpellHit(Unit* caster, SpellEntry const* spell) override
            {
                m_timeline.Add(m_now(), Timeline::Kind::Hit, spell->Id, caster ? caster->GetName() : "", m_creature->GetName());
                CreatureAI::SpellHit(caster, spell);
            }
            void JustDied(Unit* killer) override
            {
                m_timeline.Add(m_now(), Timeline::Kind::Died, 0, killer ? killer->GetName() : "", m_creature->GetName());
                CreatureAI::JustDied(killer);
            }

        private:
            Timeline& m_timeline;
            std::function<Milliseconds()> m_now;
    };
}

#endif
