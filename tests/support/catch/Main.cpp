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

#include "support/world/WorldSnapshot.h"

#include "Log/Log.h"

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_case_info.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <iostream>
#include <optional>

namespace
{
    bool s_leaked = false;

    // Creates the singletons once, in the order mangosd does, and loads the default config. After
    // each test case it reports any global state the test left changed and puts it back, so
    // tests can run in any order (CI uses --order rand).
    class WorldReset : public Catch::EventListenerBase
    {
        public:
            using Catch::EventListenerBase::EventListenerBase;

            void testRunStarting(Catch::TestRunInfo const&) override
            {
                (void)sLog;
                (void)sWorld;
                // No mangosd.conf is read, so every value gets the default written in
                // LoadConfigSettings, the same as an empty config file. It logs that ConfVersion
                // is missing.
                sWorld.LoadConfigSettings();
                m_baseline.emplace();
            }

            // A Catch2 listener cannot fail a test case that has ended, so a leak fails the run.
            void testCaseEnded(Catch::TestCaseStats const& stats) override
            {
                for (std::string const& change : m_baseline->GetChanges(MaNGOS::Test::WorldSnapshot()))
                {
                    std::cerr << "LEAK: \"" << stats.testInfo->name << "\" left " << change
                              << " changed. Use a Scene or a guard.\n";
                    s_leaked = true;
                }
                m_baseline->Restore();
            }

        private:
            std::optional<MaNGOS::Test::WorldSnapshot> m_baseline;
    };
}

CATCH_REGISTER_LISTENER(WorldReset)

int main(int argc, char* argv[])
{
    int const failed = Catch::Session().run(argc, argv);
    return failed != 0 ? failed : (s_leaked ? 1 : 0);
}
