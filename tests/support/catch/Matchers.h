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

#ifndef TEST_SUPPORT_CATCH_MATCHERS_H
#define TEST_SUPPORT_CATCH_MATCHERS_H

#include "support/scene/Timeline.h"

#include "Entities/Unit.h"

#include <catch2/catch_tostring.hpp>
#include <catch2/matchers/catch_matchers_templated.hpp>

#include <cmath>
#include <optional>
#include <string>

// Checks that read as behaviour: CHECK_THAT(raider, HasAura(19702)). A unit matcher asks the unit
// through its own public query, so a pass means the game state really is so.
namespace MaNGOS::Test
{
    inline std::string ToString(Milliseconds time) { return std::to_string(time.count()) + " ms"; }

    struct HasAura : Catch::Matchers::MatcherGenericBase
    {
            explicit HasAura(uint32 spellId) : m_spellId(spellId) {}
            bool match(Unit const& unit) const { return unit.HasAura(m_spellId); }
            std::string describe() const override { return "has aura " + std::to_string(m_spellId); }

        private:
            uint32 m_spellId;
    };

    struct HasHealth : Catch::Matchers::MatcherGenericBase
    {
            explicit HasHealth(uint32 health) : m_health(health) {}
            bool match(Unit const& unit) const { return unit.GetHealth() == m_health; }
            std::string describe() const override { return "has health " + std::to_string(m_health); }

        private:
            uint32 m_health;
    };

    struct HasHealthPercent : Catch::Matchers::MatcherGenericBase
    {
            explicit HasHealthPercent(float percent) : m_percent(percent) {}
            bool match(Unit const& unit) const { return std::abs(unit.GetHealthPercent() - m_percent) <= 0.5f; }
            std::string describe() const override { return "has health " + std::to_string(m_percent) + "%"; }

        private:
            float m_percent;
    };

    struct IsInCombat : Catch::Matchers::MatcherGenericBase
    {
            bool match(Unit const& unit) const { return unit.IsInCombat(); }
            std::string describe() const override { return "is in combat"; }
    };

    struct IsDead : Catch::Matchers::MatcherGenericBase
    {
            bool match(Unit const& unit) const { return !unit.IsAlive(); }
            std::string describe() const override { return "is dead"; }
    };

    struct IsAttacking : Catch::Matchers::MatcherGenericBase
    {
            explicit IsAttacking(Unit const& victim) : m_victim(victim) {}
            bool match(Unit const& unit) const { return unit.GetVictim() == &m_victim; }
            std::string describe() const override { return std::string("is attacking ") + m_victim.GetName(); }

        private:
            Unit const& m_victim;
    };

    struct IsNear : Catch::Matchers::MatcherGenericBase
    {
            IsNear(Unit const& other, float yards) : m_other(other), m_yards(yards) {}
            bool match(Unit const& unit) const { return unit.GetDistance(&m_other) <= m_yards; }
            std::string describe() const override { return "is within " + std::to_string(m_yards) + " yards of " + m_other.GetName(); }

        private:
            Unit const& m_other;
            float m_yards;
    };

    // Hits(spell).AtLeast(8).FirstWithin(3s, 6s).Every(3s, 6s): the hits of one spell on the
    // timeline meet every condition given. Times count from the timeline's origin.
    class Hits : public Catch::Matchers::MatcherGenericBase
    {
        public:
            explicit Hits(uint32 spellId) : m_spellId(spellId) {}

            Hits& AtLeast(size_t count)
            {
                m_atLeast = count;
                return *this;
            }
            Hits& FirstWithin(Milliseconds earliest, Milliseconds latest)
            {
                m_first = {earliest, latest};
                return *this;
            }
            Hits& Every(Milliseconds shortest, Milliseconds longest)
            {
                m_gap = {shortest, longest};
                return *this;
            }

            bool match(Timeline const& timeline) const
            {
                auto const times = timeline.GetTimesOf(Timeline::Kind::Hit, m_spellId);
                if (times.size() < m_atLeast)
                    return false;
                if (m_first && (times.empty() || times.front() < m_first->first || times.front() > m_first->second))
                    return false;
                if (m_gap)
                    for (size_t i = 1; i < times.size(); ++i)
                        if (times[i] - times[i - 1] < m_gap->first || times[i] - times[i - 1] > m_gap->second)
                            return false;
                return true;
            }
            std::string describe() const override
            {
                std::string out = "has hits of spell " + std::to_string(m_spellId);
                if (m_atLeast)
                    out += ", at least " + std::to_string(m_atLeast);
                if (m_first)
                    out += ", first between " + ToString(m_first->first) + " and " + ToString(m_first->second);
                if (m_gap)
                    out += ", every " + ToString(m_gap->first) + " to " + ToString(m_gap->second);
                return out;
            }

        private:
            uint32 m_spellId;
            size_t m_atLeast = 0;
            std::optional<std::pair<Milliseconds, Milliseconds>> m_first;
            std::optional<std::pair<Milliseconds, Milliseconds>> m_gap;
    };
}

// A failed check prints the unit or the timeline, not "{?}".
template<typename T>
requires std::is_base_of_v<Unit, T>
struct Catch::StringMaker<T>
{
        static std::string convert(T const& unit)
        {
            return std::string(unit.GetName()) + " (" + unit.GetObjectGuid().GetString() + ") health " + std::to_string(unit.GetHealth()) + "/"
                + std::to_string(unit.GetMaxHealth()) + (unit.IsInCombat() ? ", in combat" : "") + (unit.IsAlive() ? "" : ", dead");
        }
};

template<>
struct Catch::StringMaker<MaNGOS::Test::Timeline>
{
        static std::string convert(MaNGOS::Test::Timeline const& timeline)
        {
            std::string out = "timeline:";
            for (auto const& e : timeline.GetEvents())
                out += "\n  " + MaNGOS::Test::ToString(e.at) + " " + e.target + (e.kind == MaNGOS::Test::Timeline::Kind::Hit ? " hit" : " died")
                    + (e.spell ? " by spell " + std::to_string(e.spell) : "") + (e.source.empty() ? "" : " from " + e.source);
            return out;
        }
};

#endif
