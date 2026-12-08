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

#include "Config/Config.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    // A config file with the given text in the temp folder, removed when it goes.
    class ConfigFile
    {
        public:
            explicit ConfigFile(std::string const& text) : m_path(std::filesystem::temp_directory_path() / "mangos_config_test.conf")
            {
                std::ofstream(m_path) << text;
            }
            ~ConfigFile() { std::filesystem::remove(m_path); }
            ConfigFile(ConfigFile const&) = delete;
            ConfigFile& operator=(ConfigFile const&) = delete;

            std::string GetPath() const { return m_path.string(); }

        private:
            std::filesystem::path m_path;
    };

    // Sets an environment variable and removes it when it goes.
    class ScopedEnvVar
    {
        public:
            ScopedEnvVar(std::string const& name, std::string const& value) : m_name(name)
            {
#ifdef _WIN32
                _putenv_s(name.c_str(), value.c_str());
#else
                setenv(name.c_str(), value.c_str(), 1);
#endif
            }
            ~ScopedEnvVar()
            {
#ifdef _WIN32
                _putenv_s(m_name.c_str(), "");
#else
                unsetenv(m_name.c_str());
#endif
            }
            ScopedEnvVar(ScopedEnvVar const&) = delete;
            ScopedEnvVar& operator=(ScopedEnvVar const&) = delete;

        private:
            std::string m_name;
    };
}

TEST_CASE("Config: reads keys and values, skipping comments and sections", "[unit][config]")
{
    ConfigFile const file(
        "# a comment\n"
        "[worldserver]\n"
        "  DataDir = \"./data\"\n"
        "Rate.XP.Kill=2.5\n"
        "MaxPlayerLevel = 70\n"
        "Motd = Hello # not a comment\n");
    Config config;
    REQUIRE(config.SetSource(file.GetPath(), "MangosTest_"));

    CHECK(config.GetStringDefault("DataDir") == "./data");    // quotes are trimmed
    CHECK(config.GetFloatDefault("Rate.XP.Kill", 1.0f) == 2.5f);
    CHECK(config.GetIntDefault("MaxPlayerLevel", 60) == 70);
    CHECK(config.GetStringDefault("Motd") == "Hello # not a comment");    // a comment after a value stays in it
}

TEST_CASE("Config: keys are not case-sensitive", "[unit][config]")
{
    ConfigFile const file("MaxPlayerLevel = 70\n");
    Config config;
    REQUIRE(config.SetSource(file.GetPath(), "MangosTest_"));

    CHECK(config.IsSet("maxplayerlevel"));
    CHECK(config.GetIntDefault("MAXPLAYERLEVEL", 60) == 70);
}

TEST_CASE("Config: a missing key gives the default", "[unit][config]")
{
    ConfigFile const file("A = 1\n");
    Config config;
    REQUIRE(config.SetSource(file.GetPath(), "MangosTest_"));

    CHECK_FALSE(config.IsSet("B"));
    CHECK(config.GetStringDefault("B", "none") == "none");
    CHECK(config.GetIntDefault("B", 7) == 7);
    CHECK(config.GetBoolDefault("B", true));
}

TEST_CASE("Config: true, 1 and yes in any case are true, anything else is false", "[unit][config]")
{
    ConfigFile const file("A = TRUE\nB = 1\nC = Yes\nD = on\nE = 0\n");
    Config config;
    REQUIRE(config.SetSource(file.GetPath(), "MangosTest_"));

    CHECK(config.GetBoolDefault("A", false));
    CHECK(config.GetBoolDefault("B", false));
    CHECK(config.GetBoolDefault("C", false));
    CHECK_FALSE(config.GetBoolDefault("D", true));
    CHECK_FALSE(config.GetBoolDefault("E", true));
}

TEST_CASE("Config: a line without = fails the whole file", "[unit][config]")
{
    ConfigFile const file("A = 1\nbroken line\n");
    Config config;
    CHECK_FALSE(config.SetSource(file.GetPath(), "MangosTest_"));
    CHECK_FALSE(config.IsSet("A"));
}

TEST_CASE("Config: a file that does not exist fails", "[unit][config]")
{
    Config config;
    CHECK_FALSE(config.SetSource("no/such/file.conf", "MangosTest_"));
}

TEST_CASE("Config: an environment variable overrides the file, with dots as underscores", "[unit][config]")
{
    ScopedEnvVar const rate("MangosTest_Rate_XP_Kill", "3");
    ScopedEnvVar const missing("MangosTest_Only_In_Env", "here");
    ConfigFile const file("Rate.XP.Kill = 2\n");
    Config config;
    REQUIRE(config.SetSource(file.GetPath(), "MangosTest_"));

    CHECK(config.GetIntDefault("Rate.XP.Kill", 1) == 3);
    CHECK(config.GetStringDefault("Only.In.Env", "default") == "here");    // a key missing from the file
}
