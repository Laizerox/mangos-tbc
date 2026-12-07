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

#include "support/encounter/Encounter.h"
#include "support/encounter/LucifronScript.h"
#include "support/catch/Matchers.h"

#include <catch2/catch_test_macros.hpp>

using namespace MaNGOS::Test;
using namespace script_under_test;          // spell ids from the script

template<>
struct Catch::StringMaker<LucifronProbe::Cast>
{
        static std::string convert(LucifronProbe::Cast const& c) { return "{" + ToString(c.at) + ", spell " + std::to_string(c.spell) + "}"; }
};

namespace
{
    // The boss with a probe in place of its casts. Each tick runs the timer-and-action half of
    // UnitAI::UpdateAI as if the boss had a target the whole time.
    struct ProbedLucifron
    {
            explicit ProbedLucifron(uint32 seed) : scene(Seed {seed})
            {
                // Off the map's update list: the real UpdateAI must not run beside the probe.
                boss.SetActiveObjectState(false);
                probe.m_now = [this]
                {
                    return scene.GetElapsed();
                };
                scene.OnTick([this](Milliseconds diff)
                {
                    ++probe.m_tick;
                    probe.UpdateTimers(uint32(diff.count()), true);
                    probe.ExecuteActions();
                });
            }

            Scene scene;
            TestCreature& boss = scene.Creature("Lucifron").SetLevel(63).SetElite(CREATURE_ELITE_WORLDBOSS).SetAI<LucifronProbe>().Spawn();
            LucifronProbe& probe = boss.GetAI<LucifronProbe>();
    };

    void CheckGaps(std::vector<Milliseconds> const& times, Milliseconds shortest, Milliseconds longest)
    {
        for (size_t i = 1; i < times.size(); ++i)
        {
            CAPTURE(i, ToString(times[i] - times[i - 1]));
            CHECK(times[i] - times[i - 1] >= shortest);
            CHECK(times[i] - times[i - 1] <= longest);
        }
    }
}

TEST_CASE("Lucifron: uses each ability on its scripted schedule", "[script][lucifron]")
{
    ProbedLucifron lucifron(42);
    lucifron.scene.RunFor(2min);

    auto const doom = lucifron.probe.GetTimesOf(SPELL_IMPENDINGDOOM);
    auto const curse = lucifron.probe.GetTimesOf(SPELL_LUCIFRONCURSE);
    auto const shock = lucifron.probe.GetTimesOf(SPELL_SHADOWSHOCK);

    // Two minutes allows at least 4 dooms and curses (20-25 s) and 15 shocks (3-6 s).
    REQUIRE(doom.size() >= 4);
    REQUIRE(curse.size() >= 4);
    REQUIRE(shock.size() >= 15);

    SECTION("openers fall inside the windows set in the constructor")
    {
        CHECK(doom.front() >= 5s);
        CHECK(doom.front() <= 10s + Slack);
        CHECK(curse.front() >= 10s);
        CHECK(curse.front() <= 15s + Slack);
        CHECK(shock.front() >= 3s);
        CHECK(shock.front() <= 6s + Slack);
    }
    SECTION("repeats fall inside the windows set in ExecuteAction")
    {
        CheckGaps(doom, 20s, 25s + Slack);
        CheckGaps(curse, 20s, 25s + Slack);
        CheckGaps(shock, 3s, 6s + Slack);
    }
}

TEST_CASE("Lucifron: blocked abilities go out one per tick, in action order, once unblocked", "[script][lucifron]")
{
    ProbedLucifron lucifron(42);
    lucifron.probe.m_blocked = true;              // e.g. silenced for the first 20 seconds
    lucifron.scene.RunFor(20s);
    REQUIRE(lucifron.probe.m_casts.empty());

    lucifron.probe.m_blocked = false;
    lucifron.scene.RunFor(300ms);

    // All three timers came due while blocked and none was reset, so all three are ready.
    // ExecuteActions tries them in action order, and only one cast goes out per tick.
    REQUIRE(lucifron.probe.m_casts.size() == 3);
    CHECK(lucifron.probe.m_casts[0] == LucifronProbe::Cast {20'100ms, SPELL_IMPENDINGDOOM});
    CHECK(lucifron.probe.m_casts[1] == LucifronProbe::Cast {20'200ms, SPELL_LUCIFRONCURSE});
    CHECK(lucifron.probe.m_casts[2] == LucifronProbe::Cast {20'300ms, SPELL_SHADOWSHOCK});
}

TEST_CASE("Lucifron: a fixed seed replays the same pull", "[script][lucifron]")
{
    auto run = [](uint32 seed)
    {
        ProbedLucifron lucifron(seed);
        lucifron.scene.RunFor(90s, Ticks(30ms, 250ms));
        return lucifron.probe.m_casts;
    };

    auto const first = run(1);
    CHECK(run(1) == first);
    CHECK(run(2) != first);
}

TEST_CASE("Lucifron: fights a raider with real casts after the pull", "[script][lucifron]")
{
    Scene scene;
    Encounter fight {scene, scene.Creature("Lucifron").SetLevel(63).SetHealth(500'000).SetElite(CREATURE_ELITE_WORLDBOSS).SetAI<boss_lucifronAI>()};
    // Rows shaped like the boss's abilities: two area effects and one single-target nuke.
    fight.AddAbility(SPELL_IMPENDINGDOOM).SetPeriodicDamage(500, 5s, 15s).SetAreaAroundCaster();
    fight.AddAbility(SPELL_LUCIFRONCURSE).SetPeriodicDamage(1, 60s, 60s).SetAreaAroundCaster();
    fight.AddAbility(SPELL_SHADOWSHOCK).SetDirectDamage(800);
    auto& raider = *fight.SpawnRaid(1).front();

    REQUIRE(fight.Pull());
    REQUIRE_THAT(fight.GetBoss(), IsAttacking(raider));
    fight.RunFor(60s);

    CHECK_THAT(fight.GetTimeline(), Hits(SPELL_IMPENDINGDOOM).AtLeast(2).FirstWithin(5s, 10s + Slack));
    CHECK_THAT(fight.GetTimeline(), Hits(SPELL_LUCIFRONCURSE).AtLeast(2).FirstWithin(10s, 15s + Slack));
    CHECK_THAT(fight.GetTimeline(), Hits(SPELL_SHADOWSHOCK).AtLeast(8).FirstWithin(3s, 6s + Slack).Every(3s, 6s + Slack));
    CHECK_THAT(raider, HasAura(SPELL_LUCIFRONCURSE));

    // Every point of damage is accounted for: shocks, plus doom ticks (3 per application).
    size_t const shocks = fight.GetTimeline().GetTimesOf(Timeline::Kind::Hit, SPELL_SHADOWSHOCK).size();
    size_t const dooms = fight.GetTimeline().GetTimesOf(Timeline::Kind::Hit, SPELL_IMPENDINGDOOM).size();
    size_t const curses = fight.GetTimeline().GetTimesOf(Timeline::Kind::Hit, SPELL_LUCIFRONCURSE).size();
    uint32 const lost = 1'000'000 - raider.GetHealth();
    CHECK(lost >= shocks * 800 + (dooms - 1) * 3 * 500);
    CHECK(lost <= shocks * 800 + dooms * 3 * 500 + curses);
}
