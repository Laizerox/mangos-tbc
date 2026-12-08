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

#include "Auth/SRP6.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace
{
    // SHA1("TEST:TEST") in upper-case hex, the way AccountMgr::CalculateShaPassHash writes it.
    char const* const PASS_HASH = "3D0D99423E31FCC67A6745EC89D70D700344BC76";
    char const* const SALT = "AD3E06E53D6A3E8DD8E5B0B9F27E2C8F2E1B7C9D0A4F3E2D1C0B9A8F7E6D5C4B";

    std::string Hex(BigNumber const& bn)
    {
        char const* text = bn.AsHexStr();
        std::string const out(text);
        OPENSSL_free(const_cast<char*>(text));
        return out;
    }
}

TEST_CASE("SRP6: the fixed prime and generator", "[unit][auth]")
{
    SRP6 srp;
    CHECK(Hex(srp.GetPrime()) == "894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7");
    CHECK(srp.GetGeneratorModulo().AsDword() == 7u);
}

// v = g^x mod N, x = SHA1(salt as little-endian bytes, then the password hash bytes), read as
// little-endian. The expected value was worked out from that formula outside the server.
TEST_CASE("SRP6: the password verifier for a known salt", "[unit][auth]")
{
    SRP6 srp;
    REQUIRE(srp.CalculateVerifier(PASS_HASH, SALT));
    CHECK(Hex(srp.GetVerifier()) == "1A7D09CC7F689137DF97FA28443B3B8EE6420DCAD989F24812DAFF99F1D052CB");
    CHECK(Hex(srp.GetSalt()) == SALT);
}

TEST_CASE("SRP6: a salt that is zero or not hex is refused", "[unit][auth]")
{
    SRP6 srp;
    CHECK_FALSE(srp.CalculateVerifier(PASS_HASH, "0"));
    CHECK_FALSE(srp.CalculateVerifier(PASS_HASH, "xyz"));
    CHECK_FALSE(srp.SetSalt("0"));
    CHECK_FALSE(srp.SetVerifier(""));
}

TEST_CASE("SRP6: ProofVerifier matches the stored verifier", "[unit][auth]")
{
    SRP6 srp;
    REQUIRE(srp.CalculateVerifier(PASS_HASH, SALT));

    CHECK(srp.ProofVerifier("1A7D09CC7F689137DF97FA28443B3B8EE6420DCAD989F24812DAFF99F1D052CB"));
    CHECK_FALSE(srp.ProofVerifier("1A7D09CC7F689137DF97FA28443B3B8EE6420DCAD989F24812DAFF99F1D052CC"));
}

// ProofVerifier compares only strlen(stored) characters, so an empty stored verifier, or any
// prefix of the real one, matches every password.
TEST_CASE("SRP6: ProofVerifier refuses an empty or shortened verifier", "[unit][auth][known-bug][!shouldfail]")
{
    SRP6 srp;
    REQUIRE(srp.CalculateVerifier(PASS_HASH, SALT));

    CHECK_FALSE(srp.ProofVerifier(""));
}

TEST_CASE("SRP6: a client public ephemeral of 0 or a multiple of N is refused", "[unit][auth]")
{
    SRP6 srp;
    REQUIRE(srp.CalculateVerifier(PASS_HASH, SALT));
    srp.CalculateHostPublicEphemeral();

    std::vector<uint8> zero(32, 0);
    CHECK_FALSE(srp.CalculateSessionKey(zero.data(), int(zero.size())));
    std::vector<uint8> n = srp.GetPrime().AsByteArray(32);
    CHECK_FALSE(srp.CalculateSessionKey(n.data(), int(n.size())));
    std::vector<uint8> one = BigNumber(1).AsByteArray(32);
    CHECK(srp.CalculateSessionKey(one.data(), int(one.size())));
}

// Proof returns false when the client proof matches; AuthSocket reads it with "!". The header
// comment says the opposite.
TEST_CASE("SRP6: Proof is false for a matching client proof", "[unit][auth]")
{
    SRP6 srp;
    REQUIRE(srp.CalculateVerifier(PASS_HASH, SALT));
    srp.CalculateHostPublicEphemeral();
    std::vector<uint8> a = BigNumber(1).AsByteArray(32);
    REQUIRE(srp.CalculateSessionKey(a.data(), int(a.size())));
    srp.HashSessionKey();
    srp.CalculateProof("TEST");

    std::vector<uint8> proof = srp.GetProof().AsByteArray(20);
    CHECK_FALSE(srp.Proof(proof.data(), 20));
    proof[0] ^= 1;
    CHECK(srp.Proof(proof.data(), 20));
}
