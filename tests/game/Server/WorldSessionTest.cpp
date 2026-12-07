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
#include "Server/WorldSession.h"
#include "Server/WorldPacket.h"

#include <catch2/catch_test_macros.hpp>

// A WorldSession without a socket, the same kind of session playerbots use.
TEST_CASE("WorldSession: a handler on a socketless session reads its payload and rejects a short one", "[protocol][session]")
{
    WorldSession session {1, nullptr, SEC_PLAYER, 1, 0, LOCALE_enUS, "TEST", 0, 0, false};

    WorldPacket ok(CMSG_REALM_SPLIT, 4);
    ok << uint32(0xFFFFFFFF);
    CHECK_NOTHROW(session.HandleRealmSplitOpcode(ok));
    CHECK(ok.rpos() == ok.size());                              // consumed exactly the payload

    WorldPacket truncated(CMSG_REALM_SPLIT, 0);
    CHECK_THROWS_AS(session.HandleRealmSplitOpcode(truncated), ByteBufferException);
}
