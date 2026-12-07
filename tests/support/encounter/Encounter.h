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

#ifndef TEST_SUPPORT_ENCOUNTER_ENCOUNTER_H
#define TEST_SUPPORT_ENCOUNTER_ENCOUNTER_H

#include "support/scene/Scene.h"

#include <vector>

namespace MaNGOS::Test
{
    // How late an ability can come when others fall due on the same tick, at 100 ms ticks.
    inline constexpr Milliseconds Slack = 400ms;

    // A boss fight on a scene: the boss, the raid and the timeline. Timeline times count from
    // the pull.
    class Encounter
    {
        public:
            static constexpr uint32 PullSpellId = 99'999;

            Encounter(Scene& scene, CreatureBuilder boss) : m_scene(scene), m_boss(boss.Spawn()) {}

            TestCreature& GetBoss() { return m_boss; }

            // A spell row for one of the boss's abilities, shaped like the real spell.
            SpellRow& AddAbility(uint32 id) { return m_scene.AddSpell(id); }

            // `count` raiders on the raid side, 10 yards from the boss, 1000000 health each, with
            // their hits recorded.
            std::vector<TestCreature*> const& SpawnRaid(size_t count)
            {
                for (size_t i = 0; i < count; ++i)
                    m_raid.push_back(&m_scene.Creature("Raider " + std::to_string(m_raid.size() + 1))
                            .SetSide(Side::Raid)
                            .SetHealth(1'000'000)
                            .SetPosition(m_boss.GetPositionX() + 10.0f, m_boss.GetPositionY() + 2.0f * float(m_raid.size()))
                            .SetRecordingAI()
                            .Spawn());
                return m_raid;
            }

            // The first raider hits the boss for 1 with an instant spell. True when the boss is in
            // combat one tick later. Timeline times count from here.
            bool Pull()
            {
                MANGOS_ASSERT(!m_raid.empty() && "call SpawnRaid() before Pull()");
                if (!m_pullRow)
                    m_pullRow = &m_scene.AddSpell(PullSpellId).SetDirectDamage(1);
                if (m_scene.Cast(*m_raid.front(), PullSpellId, m_boss) != SPELL_CAST_OK)
                    return false;
                m_scene.Tick(100ms);
                m_scene.GetTimeline().SetOrigin(m_scene.GetElapsed());
                return m_boss.IsInCombat();
            }

            void RunFor(Milliseconds time) { m_scene.RunFor(time); }
            MaNGOS::Test::Timeline const& GetTimeline() { return m_scene.GetTimeline(); }

        private:
            Scene& m_scene;
            TestCreature& m_boss;
            std::vector<TestCreature*> m_raid;
            SpellRow* m_pullRow = nullptr;
    };
}

#endif
