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

#include "support/scene/Scene.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace MaNGOS::Test;

namespace
{
    // A caster on the combat map, with two spell categories: 7 is an ordinary shared category,
    // 8 locks every spell while it runs. The map updates an idle creature only every 500 to
    // 1000 ms, so each tick runs the cooldown update the way Unit::Update does for a unit that
    // updates every tick, such as a player.
    struct CooldownScene
    {
            explicit CooldownScene(uint32 seed = 7) : scene(Seed {seed})
            {
                scene.OnTick([this](Milliseconds)
                {
                    caster.UpdateCooldowns(World::GetCurrentClockTime());
                });
            }

            bool CanCast(SpellRow const& spell) const { return !caster.HasGCD(&spell.GetEntry()) && caster.IsSpellReady(spell.GetEntry()); }

            ScopedDbcRows<SpellCategoryEntry> categories {sSpellCategory, {{7, 0}, {8, uint32(SpellCategoryFlags::CooldownIsGlobal)}}};
            Scene scene;
            TestCreature& caster = scene.Creature("Caster").SetLevel(70).Spawn();
    };
}

TEST_CASE("Cooldown: a spell is ready on the first tick at or after its cooldown ends", "[world][cooldown]")
{
    auto tick = Milliseconds(GENERATE(50, 100, 300, 1'000));   // server tick lengths
    CAPTURE(tick.count());
    CooldownScene s;
    auto& fireball = s.scene.AddSpell(1001).SetRecovery(10s);

    s.caster.StartCooldown(fireball);
    Milliseconds readyAt = 0ms;
    s.scene.OnTick([&](Milliseconds)
    {
        if (readyAt == 0ms && s.CanCast(fireball))
            readyAt = s.scene.GetElapsed();
    });
    s.scene.RunFor(15s, tick);

    CHECK(readyAt >= 10s);
    CHECK(readyAt < 10s + tick);
}

TEST_CASE("Cooldown: a category cooldown blocks every spell in the category", "[world][cooldown]")
{
    CooldownScene s;
    auto& healthstone = s.scene.AddSpell(2001).SetCategory(7, 30s);
    auto& potion = s.scene.AddSpell(2002).SetCategory(7, 30s);

    s.caster.StartCooldown(healthstone);
    s.scene.RunFor(10s);
    CHECK_FALSE(s.CanCast(potion));          // never cast, still blocked
    s.scene.RunFor(19'900ms);
    CHECK_FALSE(s.CanCast(healthstone));
    s.scene.Tick(100ms);

    CHECK(s.CanCast(potion));
    CHECK(s.CanCast(healthstone));
}

TEST_CASE("Cooldown: a category flagged CooldownIsGlobal locks unrelated spells", "[world][cooldown]")
{
    CooldownScene s;
    auto& trinket = s.scene.AddSpell(3001).SetCategory(8, 5s);
    auto& unrelated = s.scene.AddSpell(3002);

    s.caster.StartCooldown(trinket);
    s.scene.RunFor(4'900ms);
    CHECK_FALSE(s.CanCast(unrelated));
    s.scene.Tick(100ms);

    CHECK(s.CanCast(unrelated));
}

TEST_CASE("Cooldown: a school lockout only blocks silenceable spells of that school", "[world][cooldown]")
{
    CooldownScene s;
    auto& fire = s.scene.AddSpell(4001).SetSchool(SPELL_SCHOOL_MASK_FIRE);
    auto& frost = s.scene.AddSpell(4002).SetSchool(SPELL_SCHOOL_MASK_FROST);
    auto& strike = s.scene.AddSpell(4003).SetSchool(SPELL_SCHOOL_MASK_NORMAL).SetSilenceable(false);

    s.caster.LockOutSpells(SPELL_SCHOOL_MASK_FIRE, 4'000);   // e.g. Counterspell on a fire cast

    CHECK_FALSE(s.CanCast(fire));
    CHECK(s.CanCast(frost));
    CHECK(s.CanCast(strike));
    s.scene.RunFor(4s, Ticks(250ms));
    CHECK(s.CanCast(fire));
}

TEST_CASE("Cooldown: a greedy caster keeps every cooldown through jittery ticks and a lag spike", "[world][cooldown]")
{
    struct Cast
    {
            Milliseconds at;
            uint32 spell;
    };

    // Two minutes of casting the nuke when ready and the filler otherwise, with one 5 s stall.
    auto fight = [](uint32 seed)
    {
        CooldownScene s(seed);
        auto& nuke = s.scene.AddSpell(5001).SetRecovery(12s).SetGlobalCooldown(133, 1500ms);
        auto& filler = s.scene.AddSpell(5002).SetGlobalCooldown(133, 1500ms);

        std::vector<Cast> casts;
        s.scene.OnTick([&](Milliseconds)
        {
            for (SpellRow* spell : {&nuke, &filler})
                if (s.CanCast(*spell))
                {
                    s.caster.StartCooldown(*spell);
                    casts.push_back({s.scene.GetElapsed(), spell->GetId()});
                    break;                       // one cast per tick
                }
        });
        s.scene.RunFor(60s, Ticks(20ms, 400ms));
        s.scene.Tick(5s);
        s.scene.RunFor(60s, Ticks(20ms, 400ms));
        return casts;
    };

    auto const casts = fight(42);

    SECTION("no two casts inside one global cooldown")
    {
        for (size_t i = 1; i < casts.size(); ++i)
            CHECK(casts[i].at - casts[i - 1].at >= 1500ms);
    }
    SECTION("the nuke keeps its cooldown and is late by at most a global cooldown and a tick")
    {
        std::vector<Milliseconds> nukes;
        for (auto const& c : casts)
            if (c.spell == 5001)
                nukes.push_back(c.at);
        REQUIRE(nukes.size() >= 9);
        for (size_t i = 1; i < nukes.size(); ++i)
        {
            Milliseconds const gap = nukes[i] - nukes[i - 1];
            CAPTURE(i, gap.count());
            CHECK(gap >= 12s);
            bool const spansStall = nukes[i - 1] < 65s && nukes[i] >= 65s;
            if (!spansStall)
                CHECK(gap <= 12s + 1500ms + 400ms);
        }
    }
    SECTION("the same seed replays the same fight, another seed does not")
    {
        auto const again = fight(42);
        auto const other = fight(7);
        REQUIRE(again.size() == casts.size());
        for (size_t i = 0; i < casts.size(); ++i)
            CHECK((again[i].at == casts[i].at && again[i].spell == casts[i].spell));
        bool differs = other.size() != casts.size();
        for (size_t i = 0; !differs && i < casts.size(); ++i)
            differs = other[i].at != casts[i].at;
        CHECK(differs);
    }
}

// WorldObject::GetExpireTime reads the spell expiry twice and never the category expiry
// (GetSpellCDExpireTime is called for catExpireTime). The first test pins the setup; the second
// holds only the one check that fails today, under [!shouldfail], so a broken setup cannot pass
// for "the known bug".
namespace
{
    // A potion with only a category cooldown, cast one second ago.
    TimePoint CategoryOnlyExpiry(CooldownScene& s, bool& found)
    {
        auto& potion = s.scene.AddSpell(6001).SetCategory(7, 30s);
        s.caster.StartCooldown(potion);
        s.scene.RunFor(1s);
        TimePoint expire;
        bool permanent = false;
        found = s.caster.GetExpireTime(potion.GetEntry(), expire, permanent) && !s.CanCast(potion);
        return expire;
    }
}

TEST_CASE("Cooldown: a category-only cooldown is found and blocks casting", "[world][cooldown]")
{
    CooldownScene s;
    bool found = false;
    CategoryOnlyExpiry(s, found);
    CHECK(found);
}

TEST_CASE("Cooldown: GetExpireTime reports a category-only cooldown's expiry", "[world][cooldown][known-bug][!shouldfail]")
{
    CooldownScene s;
    bool found = false;
    TimePoint const expire = CategoryOnlyExpiry(s, found);
    CHECK(expire == SimClock::Epoch + 30s);                 // reads as TimePoint() today
}

namespace
{
    TimePoint const Start = TimePoint(std::chrono::hours(1));

    // The category rows AddCooldown looks up: 7 ordinary, 8 a category that locks every spell.
    struct CooldownCategories
    {
            ScopedDbcRows<SpellCategoryEntry> m_rows {sSpellCategory, {{7, 0}, {8, uint32(SpellCategoryFlags::CooldownIsGlobal)}}};
    };
}

TEST_CASE("CooldownData: a spell cooldown ends at its duration", "[unit][cooldown]")
{
    CooldownData const data(Start, 100, 10'000, 0, 0);

    CHECK_FALSE(data.IsSpellCDExpired(Start + 9'999ms));
    CHECK(data.IsSpellCDExpired(Start + 10s));
    CHECK(data.IsCatCDExpired(Start));    // no category is always expired
    TimePoint expire;
    REQUIRE(data.GetSpellCDExpireTime(expire));
    CHECK(expire == Start + 10s);
}

TEST_CASE("CooldownData: no duration is expired at once", "[unit][cooldown]")
{
    CooldownData const data(Start, 100, 0, 7, 0);

    CHECK(data.IsSpellCDExpired(Start));
    CHECK(data.IsCatCDExpired(Start));    // a category with no duration never starts
}

TEST_CASE("CooldownData: a permanent cooldown never expires and has no expiry time", "[unit][cooldown]")
{
    CooldownData const data(Start, 100, 10'000, 7, 10'000, 0, true);

    CHECK_FALSE(data.IsSpellCDExpired(Start + std::chrono::hours(24)));
    CHECK_FALSE(data.IsCatCDExpired(Start + std::chrono::hours(24)));
    TimePoint expire;
    CHECK_FALSE(data.GetSpellCDExpireTime(expire));
    CHECK_FALSE(data.GetCatCDExpireTime(expire));
}

TEST_CASE("CooldownContainer: adding a spell twice keeps one cooldown with the new duration", "[unit][cooldown]")
{
    CooldownContainer cooldowns;

    cooldowns.AddCooldown(Start, 100, 10'000);
    cooldowns.AddCooldown(Start, 100, 2'000);

    CHECK(cooldowns.size() == 1);
    TimePoint expire;
    REQUIRE(cooldowns.FindBySpellId(100)->second->GetSpellCDExpireTime(expire));
    CHECK(expire == Start + 2s);
}

TEST_CASE("CooldownContainer: the first spell of a category owns the category cooldown", "[unit][cooldown]")
{
    CooldownCategories categories;
    CooldownContainer cooldowns;

    cooldowns.AddCooldown(Start, 100, 0, 7, 30'000);
    cooldowns.AddCooldown(Start + 5s, 101, 0, 7, 30'000);

    auto const owner = cooldowns.FindByCategory(7);
    REQUIRE(owner != cooldowns.end());
    CHECK(owner->second->GetSpellId() == 100);
    CHECK(cooldowns.FindBySpellId(101)->second->GetCategory() == 0);
    TimePoint expire;
    REQUIRE(owner->second->GetCatCDExpireTime(expire));
    CHECK(expire == Start + 35s);    // the second cast restarts the category on its owner
}

TEST_CASE("CooldownContainer: a CooldownIsGlobal category sets the global cooldown", "[unit][cooldown]")
{
    CooldownCategories categories;
    CooldownContainer cooldowns;

    cooldowns.AddCooldown(Start, 100, 0, 8, 5'000);

    TimePoint at = Start + 4'999ms;
    CHECK_FALSE(cooldowns.IsGlobalCooldownExpired(at));
    at = Start + 5s;
    CHECK(cooldowns.IsGlobalCooldownExpired(at));
    CHECK(cooldowns.FindByCategory(8) == cooldowns.end());    // not kept as a category
}

TEST_CASE("CooldownContainer: Update removes what has expired", "[unit][cooldown]")
{
    CooldownCategories categories;
    CooldownContainer cooldowns;
    cooldowns.AddCooldown(Start, 100, 10'000);              // spell only
    cooldowns.AddCooldown(Start, 101, 60'000, 7, 5'000);    // long spell, short category

    cooldowns.Update(Start + 5s);
    CHECK(cooldowns.size() == 2);
    CHECK(cooldowns.FindByCategory(7) == cooldowns.end());    // the category ended, the spell did not
    CHECK(cooldowns.FindBySpellId(101)->second->GetCategory() == 0);

    cooldowns.Update(Start + 10s);
    CHECK(cooldowns.FindBySpellId(100) == cooldowns.end());
    CHECK(cooldowns.size() == 1);
}

TEST_CASE("CooldownContainer: Update keeps a permanent cooldown", "[unit][cooldown]")
{
    CooldownContainer cooldowns;
    cooldowns.AddCooldown(Start, 100, 1'000, 0, 0, 0, true);

    cooldowns.Update(Start + std::chrono::hours(24));

    CHECK(cooldowns.size() == 1);
}

TEST_CASE("CooldownContainer: removing by spell or by category", "[unit][cooldown]")
{
    CooldownCategories categories;
    CooldownContainer cooldowns;
    cooldowns.AddCooldown(Start, 100, 10'000, 7, 30'000);

    SECTION("by spell drops the cooldown and its category")
    {
        cooldowns.RemoveBySpellId(100);
        CHECK(cooldowns.IsEmpty());
        CHECK(cooldowns.FindByCategory(7) == cooldowns.end());
    }
    SECTION("by category keeps the spell cooldown")
    {
        cooldowns.RemoveByCategory(7);
        CHECK(cooldowns.size() == 1);
        CHECK(cooldowns.FindByCategory(7) == cooldowns.end());
        CHECK(cooldowns.FindBySpellId(100)->second->GetCategory() == 0);
    }
}

TEST_CASE("Cooldown: a global cooldown blocks only spells of its own category", "[world][cooldown]")
{
    CooldownScene s;
    auto& bolt = s.scene.AddSpell(7001).SetGlobalCooldown(133, 1500ms);
    auto& nova = s.scene.AddSpell(7002).SetGlobalCooldown(133, 1500ms);
    auto& trinket = s.scene.AddSpell(7003).SetGlobalCooldown(0, 1500ms);

    s.caster.StartCooldown(bolt);

    CHECK_FALSE(s.CanCast(nova));
    CHECK(s.CanCast(trinket));
    s.scene.RunFor(1500ms);
    CHECK(s.CanCast(nova));
}

namespace
{
    // A caster the map does not update, like an idle creature between its 500 to 1000 ms
    // updates: nothing clears its global cooldown entry once it has run out.
    struct IdleCaster
    {
            IdleCaster() { m_caster.SetActiveObjectState(false); }

            Scene m_scene;
            TestCreature& m_caster = m_scene.Creature("Caster").Spawn();
            SpellRow& m_bolt = m_scene.AddSpell(7101).SetGlobalCooldown(133, 1500ms);
    };
}

TEST_CASE("Cooldown: a global cooldown started after the cooldown update cleared the old one holds", "[world][cooldown]")
{
    IdleCaster idle;
    idle.m_caster.StartCooldown(idle.m_bolt);
    idle.m_scene.RunFor(2s);

    idle.m_caster.UpdateCooldowns(World::GetCurrentClockTime());
    idle.m_caster.StartCooldown(idle.m_bolt);

    CHECK(idle.m_caster.HasGCD(&idle.m_bolt.GetEntry()));
}

// WorldObject::AddGCD inserts with emplace, which keeps an entry that is already there. An entry
// that ran out but was not cleared yet by UpdateCooldowns stays, so the new global cooldown is
// lost and the next cast goes out at once.
TEST_CASE("Cooldown: a global cooldown started before the cooldown update holds", "[world][cooldown][known-bug][!shouldfail]")
{
    IdleCaster idle;
    idle.m_caster.StartCooldown(idle.m_bolt);
    idle.m_scene.RunFor(2s);

    idle.m_caster.StartCooldown(idle.m_bolt);

    CHECK(idle.m_caster.HasGCD(&idle.m_bolt.GetEntry()));
}
