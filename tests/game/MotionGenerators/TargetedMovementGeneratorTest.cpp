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
#include "support/catch/Matchers.h"

#include <catch2/catch_test_macros.hpp>

using namespace MaNGOS::Test;

TEST_CASE("Chase: an aggressive creature chases its target and hits it in melee", "[world][movement]")
{
    Scene scene;
    scene.AddSpell(133).SetDirectDamage(10);
    auto& boss = scene.Creature("Boss").SetLevel(63).SetHealth(500'000).SetElite(CREATURE_ELITE_WORLDBOSS).SetMelee(300.0f, 2s).Spawn();
    auto& raider = scene.Creature("Raider").SetSide(Side::Raid).SetHealth(1'000'000).SetPositionNear(boss, 25.0f).Spawn();

    REQUIRE_FALSE(boss.CanReachWithMeleeAttack(&raider));
    REQUIRE(scene.Cast(raider, 133, boss) == SPELL_CAST_OK);
    REQUIRE_THAT(boss, IsAttacking(raider));
    CHECK(boss.GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE);

    Milliseconds reachedAt = 0ms, firstHitAt = 0ms;
    scene.OnTick([&](Milliseconds)
    {
        if (reachedAt == 0ms && boss.CanReachWithMeleeAttack(&raider))
            reachedAt = scene.GetElapsed();
        if (firstHitAt == 0ms && raider.GetHealth() < 1'000'000)
            firstHitAt = scene.GetElapsed();
    });
    scene.RunFor(30s);

    // 25 yards at run speed 7 yards/s (rate 1.0), minus reach: about three seconds on a straight path.
    CHECK(reachedAt >= 2500ms);
    CHECK(reachedAt <= 4s);
    CHECK(boss.GetPositionX() > 120.0f);               // moved by the spline, did not teleport past
    CHECK(boss.GetPositionX() < 125.0f);
    CHECK(raider.GetPositionX() == 125.0f);            // the raider stood still

    // The first swing lands on arrival, then one per 2 s attack time. Hit rolls are seeded.
    CHECK(firstHitAt >= reachedAt);
    CHECK(firstHitAt <= reachedAt + 2100ms);
    uint32 const lost = 1'000'000 - raider.GetHealth();
    uint32 const maxSwings = uint32((30s - reachedAt) / 2s) + 1;
    CHECK(lost >= 5 * 300);
    CHECK(lost <= maxSwings * 300 * 2);                // every swing a crit, at most
}
