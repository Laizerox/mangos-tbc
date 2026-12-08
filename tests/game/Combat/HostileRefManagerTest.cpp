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

using namespace MaNGOS::Test;

namespace
{
    // Two bosses that both hate one rogue. The rogue's HostileRefManager holds a reference
    // for each boss's threat list.
    struct HatedScene
    {
            HatedScene()
            {
                firstBoss.getThreatManager().addThreatDirectly(&rogue, 1000.0f, false);
                secondBoss.getThreatManager().addThreatDirectly(&rogue, 400.0f, false);
            }

            Scene scene;
            TestCreature& firstBoss = scene.Creature("First boss").Spawn();
            TestCreature& secondBoss = scene.Creature("Second boss").SetPositionNear(firstBoss, 5.0f).Spawn();
            TestCreature& rogue = scene.Creature("Rogue").SetSide(Side::Raid).SetPositionNear(firstBoss, 2.0f).Spawn();
            HostileRefManager& hated = rogue.getHostileRefManager();
    };
}

TEST_CASE("HostileRefManager::addThreatPercent changes the threat in every list", "[world][threat]")
{
    HatedScene s;

    s.hated.addThreatPercent(-50);

    CHECK(s.firstBoss.getThreatManager().getThreat(&s.rogue) == 500.0f);
    CHECK(s.secondBoss.getThreatManager().getThreat(&s.rogue) == 200.0f);
}

TEST_CASE("HostileRefManager::threatTemporaryFade lowers threat no further than zero and restores it", "[world][threat]")
{
    HatedScene s;

    s.hated.threatTemporaryFade(&s.rogue, -600.0f, true);
    CHECK(s.firstBoss.getThreatManager().getThreat(&s.rogue) == 400.0f);
    CHECK(s.secondBoss.getThreatManager().getThreat(&s.rogue) == 0.0f);

    s.hated.threatTemporaryFade(&s.rogue, 0.0f, false);
    CHECK(s.firstBoss.getThreatManager().getThreat(&s.rogue) == 1000.0f);
    CHECK(s.secondBoss.getThreatManager().getThreat(&s.rogue) == 400.0f);
}

TEST_CASE("HostileRefManager::deleteReference removes one boss's threat only", "[world][threat]")
{
    HatedScene s;

    s.hated.deleteReference(&s.firstBoss);

    CHECK_FALSE(s.firstBoss.getThreatManager().HasThreat(&s.rogue, true));
    CHECK(s.secondBoss.getThreatManager().HasThreat(&s.rogue));
}

TEST_CASE("HostileRefManager::deleteReferences clears every list", "[world][threat]")
{
    HatedScene s;

    s.hated.deleteReferences();

    CHECK(s.firstBoss.getThreatManager().isThreatListEmpty());
    CHECK(s.secondBoss.getThreatManager().isThreatListEmpty());
    CHECK(s.hated.getFirst() == nullptr);
}

TEST_CASE("HostileRefManager: an offline target keeps its threat in the offline list", "[world][threat]")
{
    HatedScene s;

    s.hated.setOnlineOfflineState(false);
    CHECK_FALSE(s.firstBoss.getThreatManager().HasThreat(&s.rogue));
    CHECK(s.firstBoss.getThreatManager().HasThreat(&s.rogue, true));
    CHECK(s.firstBoss.getThreatManager().getThreat(&s.rogue, true) == 1000.0f);

    s.hated.setOnlineOfflineState(true);
    CHECK(s.firstBoss.getThreatManager().HasThreat(&s.rogue));
}

TEST_CASE("HostileRefManager: a threat redirection target is looked up by guid", "[world][threat]")
{
    HatedScene s;
    CHECK(s.hated.GetThreatRedirectionTarget() == nullptr);

    s.hated.SetThreatRedirection(s.secondBoss.GetObjectGuid());
    CHECK(s.hated.GetThreatRedirectionTarget() == &s.secondBoss);

    s.hated.ResetThreatRedirection();
    CHECK(s.hated.GetThreatRedirectionTarget() == nullptr);
}
