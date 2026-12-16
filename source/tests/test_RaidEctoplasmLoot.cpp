/*
 *  Copyright (C) 2011-2016  OpenDungeons Team
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#define BOOST_TEST_MODULE RaidEctoplasmLoot
#include "BoostTestTargetConfig.h"

#include "game/RaidEctoplasmLoot.h"

#include <sstream>
#include <string>
#include <vector>

//! \brief Checks that a hero picks up the keeper's ectoplasm and holds it (one piece at once, as a worker carries one),
//! carries it along as he moves and carries it off through the gate, so that it is lost for the keeper it belonged to.
BOOST_AUTO_TEST_CASE(hero_picks_up_ectoplasm_and_carries_it_off)
{
    RaidEctoplasmLoot loot;
    BOOST_CHECK(loot.mayTake("Karl"));
    BOOST_REQUIRE(loot.take("Karl", 1, 20, 14));
    BOOST_CHECK(!loot.mayTake("Karl"));
    BOOST_CHECK(!loot.take("Karl", 1, 20, 14));
    BOOST_CHECK_EQUAL(loot.getHolders().size(), 1u);

    loot.moved("Karl", 3, 40);
    std::vector<RaidEctoplasmLoot::Piece> held = loot.getPieces("Karl");
    BOOST_REQUIRE_EQUAL(held.size(), 1u);
    BOOST_CHECK_EQUAL(held[0].mSeatId, 1);
    BOOST_CHECK_EQUAL(held[0].mX, 3);
    BOOST_CHECK_EQUAL(held[0].mY, 40);

    std::vector<RaidEctoplasmLoot::Piece> gone = loot.carryOff("Karl");
    BOOST_REQUIRE_EQUAL(gone.size(), 1u);
    BOOST_CHECK_EQUAL(gone[0].mSeatId, 1);
    BOOST_CHECK_EQUAL(loot.getCarriedOff(), 1u);
    BOOST_CHECK(loot.getHolders().empty());
    BOOST_CHECK(loot.getPieces("Karl").empty());
    BOOST_CHECK(loot.carryOff("Karl").empty());
    BOOST_CHECK_EQUAL(loot.getCarriedOff(), 1u);

    // Nothing to take: no member or no keeper seat
    BOOST_CHECK(!loot.take("", 1, 0, 0));
    BOOST_CHECK(!loot.take("Korn", -1, 0, 0));
}

//! \brief Checks that a hero who falls lets go of the ectoplasm where he was last seen, so that the keeper's workers can
//! bring it back to the Ghost Room, and that the held pieces and the pieces carried off survive a saved game.
BOOST_AUTO_TEST_CASE(fallen_hero_drops_the_ectoplasm_and_the_loot_is_saved)
{
    RaidEctoplasmLoot loot;
    BOOST_REQUIRE(loot.take("Anna", 1, 5, 6));
    BOOST_REQUIRE(loot.take("Bert", 2, 7, 8));
    BOOST_REQUIRE(loot.take("Carl", 1, 1, 1));
    BOOST_CHECK_EQUAL(loot.carryOff("Carl").size(), 1u);

    std::ostringstream os;
    loot.exportToStream(os);
    const std::string written = os.str();
    BOOST_CHECK(written.find("Ectoplasm\tAnna\t1\t5\t6\n") != std::string::npos);
    BOOST_CHECK(written.find("Ectoplasm\tBert\t2\t7\t8\n") != std::string::npos);
    BOOST_CHECK(written.find("EctoplasmCarriedOff\t1\n") != std::string::npos);

    RaidEctoplasmLoot restored;
    BOOST_REQUIRE(restored.importPieceLine("\tAnna\t1\t5\t6"));
    BOOST_REQUIRE(restored.importPieceLine("\tBert\t2\t7\t8"));
    BOOST_REQUIRE(restored.importCarriedOffLine("\t1"));
    std::ostringstream again;
    restored.exportToStream(again);
    BOOST_CHECK_EQUAL(again.str(), written);

    std::vector<RaidEctoplasmLoot::Piece> dropped = restored.release("Anna");
    BOOST_REQUIRE_EQUAL(dropped.size(), 1u);
    BOOST_CHECK_EQUAL(dropped[0].mSeatId, 1);
    BOOST_CHECK_EQUAL(dropped[0].mX, 5);
    BOOST_CHECK_EQUAL(dropped[0].mY, 6);
    BOOST_CHECK(restored.mayTake("Anna"));
    BOOST_CHECK_EQUAL(restored.getCarriedOff(), 1u);

    RaidEctoplasmLoot broken;
    BOOST_CHECK(!broken.importPieceLine("\tMax\t1\t4"));
    BOOST_CHECK(!broken.importPieceLine("\tMax\t1\t4\t7\textra"));
    BOOST_CHECK(!broken.importCarriedOffLine("\tmany"));
    BOOST_CHECK(broken.getHolders().empty());

    restored.clear();
    BOOST_CHECK(restored.getHolders().empty());
    BOOST_CHECK_EQUAL(restored.getCarriedOff(), 0u);
}
