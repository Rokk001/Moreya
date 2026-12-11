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

#define BOOST_TEST_MODULE RaidHerbLoot
#include "BoostTestTargetConfig.h"

#include "game/RaidHerbLoot.h"

#include <sstream>
#include <string>
#include <vector>

//! \brief Checks that a hero picks up a herb bundle and holds it (one bundle at once, as a worker carries one), carries
//! it along as he moves and carries it off through the gate, so that the herbs are lost for the keeper.
BOOST_AUTO_TEST_CASE(hero_picks_up_a_herb_bundle_and_carries_it_off)
{
    RaidHerbLoot loot;
    BOOST_CHECK(loot.mayTake("Selma"));
    BOOST_REQUIRE(loot.take("Selma", "Bloodroot", 4, 10, 12));
    BOOST_CHECK(!loot.mayTake("Selma"));
    BOOST_CHECK(!loot.take("Selma", "Ironfern", 4, 10, 12));
    BOOST_CHECK_EQUAL(loot.getHolders().size(), 1u);

    loot.moved("Selma", 30, 2);
    std::vector<RaidHerbLoot::Bundle> held = loot.getBundles("Selma");
    BOOST_REQUIRE_EQUAL(held.size(), 1u);
    BOOST_CHECK_EQUAL(held[0].mHerb, "Bloodroot");
    BOOST_CHECK_EQUAL(held[0].mCount, 4u);
    BOOST_CHECK_EQUAL(held[0].mX, 30);
    BOOST_CHECK_EQUAL(held[0].mY, 2);

    BOOST_CHECK_EQUAL(loot.carryOff("Selma"), 4u);
    BOOST_CHECK_EQUAL(loot.getUnitsCarriedOff(), 4u);
    BOOST_CHECK(loot.getHolders().empty());
    BOOST_CHECK(loot.getBundles("Selma").empty());
    BOOST_CHECK_EQUAL(loot.carryOff("Selma"), 0u);

    // Nothing to take: no member, no herb or no units
    BOOST_CHECK(!loot.take("", "Bloodroot", 4, 0, 0));
    BOOST_CHECK(!loot.take("Kuno", "", 4, 0, 0));
    BOOST_CHECK(!loot.take("Kuno", "Moonlily", 0, 0, 0));
}

//! \brief Checks that a hero who falls lets go of the herb bundle where he was last seen, so that the keeper's workers
//! can bring it back, and that the held bundles and the units carried off survive a saved game.
BOOST_AUTO_TEST_CASE(fallen_hero_drops_the_herb_bundle_and_the_loot_is_saved)
{
    RaidHerbLoot loot;
    BOOST_REQUIRE(loot.take("Reimund", "Moonlily", 2, 5, 6));
    BOOST_REQUIRE(loot.take("Kuno", "Ironfern", 4, 7, 8));
    BOOST_REQUIRE(loot.take("Gustav", "Bloodroot", 4, 1, 1));
    BOOST_CHECK_EQUAL(loot.carryOff("Gustav"), 4u);

    std::ostringstream os;
    loot.exportToStream(os);
    const std::string written = os.str();
    BOOST_CHECK(written.find("HerbBundle\tKuno\tIronfern\t4\t7\t8\n") != std::string::npos);
    BOOST_CHECK(written.find("HerbBundle\tReimund\tMoonlily\t2\t5\t6\n") != std::string::npos);
    BOOST_CHECK(written.find("HerbsCarriedOff\t4\n") != std::string::npos);

    RaidHerbLoot restored;
    BOOST_REQUIRE(restored.importBundleLine("\tKuno\tIronfern\t4\t7\t8"));
    BOOST_REQUIRE(restored.importBundleLine("\tReimund\tMoonlily\t2\t5\t6"));
    BOOST_REQUIRE(restored.importCarriedOffLine("\t4"));
    BOOST_CHECK_EQUAL(restored.getUnitsCarriedOff(), 4u);
    std::ostringstream again;
    restored.exportToStream(again);
    BOOST_CHECK_EQUAL(again.str(), written);

    std::vector<RaidHerbLoot::Bundle> dropped = restored.release("Reimund");
    BOOST_REQUIRE_EQUAL(dropped.size(), 1u);
    BOOST_CHECK_EQUAL(dropped[0].mHerb, "Moonlily");
    BOOST_CHECK_EQUAL(dropped[0].mCount, 2u);
    BOOST_CHECK_EQUAL(dropped[0].mX, 5);
    BOOST_CHECK_EQUAL(dropped[0].mY, 6);
    BOOST_CHECK(restored.mayTake("Reimund"));
    BOOST_CHECK_EQUAL(restored.getUnitsCarriedOff(), 4u);

    RaidHerbLoot broken;
    BOOST_CHECK(!broken.importBundleLine("\tMax\tIronfern\t4\t7"));
    BOOST_CHECK(!broken.importBundleLine("\tMax\tIronfern\t4\t7\t8\textra"));
    BOOST_CHECK(!broken.importCarriedOffLine("\tmany"));
    BOOST_CHECK(broken.getHolders().empty());

    restored.clear();
    BOOST_CHECK(restored.getHolders().empty());
    BOOST_CHECK_EQUAL(restored.getUnitsCarriedOff(), 0u);
}
