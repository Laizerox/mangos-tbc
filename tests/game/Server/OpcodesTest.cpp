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

#include "World/World.h"
#include "Server/Opcodes.h"
#include "Server/WorldSession.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

TEST_CASE("Opcodes: every server-to-client opcode is refused when a client sends it", "[protocol][opcodes]")
{
    // Accepted but unimplemented today (status LOGGEDIN, handler Handle_NULL, which only logs).
    // Harmless, but the lint pins them so a new one gets noticed in review.
    std::set<std::string> const knownUnimplemented = {"CMSG_TELEPORT_TO_UNIT", "CMSG_GROUP_CANCEL"};

    std::set<std::string> names;
    for (uint32 op = 0; op < NUM_MSG_TYPES; ++op)
    {
        OpcodeHandler const& h = opcodeTable[op];
        CAPTURE(op);
        REQUIRE(h.name != nullptr);
        std::string const name = h.name;
        CAPTURE(name);
        CHECK(names.insert(name).second);                       // no duplicate names

        bool const serverOnly = name.rfind("SMSG_", 0) == 0;
        bool const accepted = h.status != STATUS_NEVER && h.status != STATUS_UNHANDLED;
        if (serverOnly)
            CHECK_FALSE(accepted);                              // a client may never send these
        if (accepted && !knownUnimplemented.count(name))        // anything accepted has a real handler
        {
            CHECK(h.handler != &WorldSession::Handle_NULL);
            CHECK(h.handler != &WorldSession::Handle_ServerSide);
        }
    }
}
