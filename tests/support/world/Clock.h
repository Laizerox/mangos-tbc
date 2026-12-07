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

#ifndef TEST_SUPPORT_WORLD_CLOCK_H
#define TEST_SUPPORT_WORLD_CLOCK_H

#include "PrivateAccess.h"
#include "Util/Util.h"

#include <chrono>
#include <random>

namespace MaNGOS::Test
{
    using namespace std::chrono_literals;
    using Milliseconds = std::chrono::milliseconds;

    // Takes over the world clock the server reads through World::GetCurrentClockTime, and moves
    // it only when told. Starts at a fixed instant that is not 0, because TimePoint() means
    // "no cooldown" in the core. Puts the old clock back when it goes. Only one may exist at a
    // time, because there is only one world clock.
    class SimClock
    {
        public:
            static constexpr TimePoint Epoch = TimePoint(std::chrono::hours(1));

            SimClock()
                : m_savedTime(*access(WorldTimeTag {})), m_savedMs(*access(WorldMsTimeTag {})),
                  m_savedDiff(*access(WorldDiffTag {}))
            {
                MANGOS_ASSERT(!s_active && "only one SimClock may exist at a time");
                s_active = true;
                Set(Epoch, 0ms);
            }
            ~SimClock()
            {
                *access(WorldTimeTag {}) = m_savedTime;
                *access(WorldMsTimeTag {}) = m_savedMs;
                *access(WorldDiffTag {}) = m_savedDiff;
                s_active = false;
            }
            SimClock(SimClock const&) = delete;
            SimClock& operator=(SimClock const&) = delete;

            void Advance(Milliseconds diff) { Set(World::GetCurrentClockTime() + diff, diff); }
            Milliseconds GetElapsed() const { return std::chrono::duration_cast<Milliseconds>(World::GetCurrentClockTime() - Epoch); }

        private:
            static void Set(TimePoint t, Milliseconds diff)
            {
                *access(WorldTimeTag {}) = t;
                *access(WorldMsTimeTag {}) = uint32(std::chrono::duration_cast<Milliseconds>(t - TimePoint()).count());
                *access(WorldDiffTag {}) = uint32(diff.count());
            }

            static inline bool s_active = false;
            TimePoint m_savedTime;
            uint32 m_savedMs;
            uint32 m_savedDiff;
    };

    // Seeds the server generator behind urand() and roll_chance (thread_local, so this thread
    // only) and puts the old state back when it goes.
    class ScopedRandomSeed
    {
        public:
            explicit ScopedRandomSeed(uint32 seed) : m_saved(*GetRandomGenerator()) { GetRandomGenerator()->seed(seed); }
            ~ScopedRandomSeed() { *GetRandomGenerator() = m_saved; }
            ScopedRandomSeed(ScopedRandomSeed const&) = delete;
            ScopedRandomSeed& operator=(ScopedRandomSeed const&) = delete;

        private:
            std::mt19937 m_saved;
    };
}

#endif
