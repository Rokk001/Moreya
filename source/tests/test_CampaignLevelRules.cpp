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

#define BOOST_TEST_MODULE CampaignLevelRules
#include "BoostTestTargetConfig.h"

#include "game/CampaignLevelRules.h"
#include "traps/TrapTargetRules.h"

#include <set>
#include <string>
#include <vector>

namespace
{
//! \brief Builds an item line with the Common quality.
CampaignLevelRules::ItemLine commonLine(const std::string& id, const std::string& slot, const std::string& creature,
    const std::string& group)
{
    CampaignLevelRules::ItemLine line;
    line.mId = id;
    line.mSlot = slot;
    line.mCreature = creature;
    line.mGroup = group;
    line.mCommon = true;
    return line;
}

//! \brief Builds a keeper creature type.
CampaignLevelRules::CreatureType creatureType(const std::string& className, const std::string& group)
{
    CampaignLevelRules::CreatureType type;
    type.mClassName = className;
    type.mSkillGroup = group;
    return type;
}
}

//! \brief Checks that a seat without a portal holds no portal creature, also with Dominion, so that its portals bring
//! none (no creature without a portal; workers are never counted).
BOOST_AUTO_TEST_CASE(no_creature_without_a_portal)
{
    const std::vector<uint32_t> noPortal;
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(noPortal, 0, 40), 0u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(noPortal, 6, 40), 0u);
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(0, 0, 0, 40));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalFreePlaces(0, 0, 0, 40), 0u);
}

//! \brief Checks the places of a portal by the level of the research Portal: 6 at level 1, 7 at level 2, 8 at level 3,
//! level 0 as level 1 and nothing above level 3; the level counts for every own portal, conquered ones included.
BOOST_AUTO_TEST_CASE(portal_places_by_research_level)
{
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalPlaces(1, 6), 6u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalPlaces(2, 6), 7u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalPlaces(3, 6), 8u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalPlaces(0, 6), 6u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalPlaces(4, 6), 8u);

    // Three portals at level 2 (the start portal and two conquered ones): 21 places; Dominion adds its places on top
    const std::vector<uint32_t> threePortals(3, CampaignLevelRules::portalPlaces(2, 6));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(threePortals, 0, 40), 21u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(threePortals, 4, 40), 25u);
}

//! \brief Checks that level 1 of the research Portal is never researched (the seat gets it with its first claimed
//! portal) and that levels 2 and 3 are, up to the research level cap of the level.
BOOST_AUTO_TEST_CASE(portal_research_level_one_comes_with_the_portal)
{
    BOOST_CHECK(!CampaignLevelRules::isPortalResearchLevel(1, 0));
    BOOST_CHECK(CampaignLevelRules::isPortalResearchLevel(2, 0));
    BOOST_CHECK(CampaignLevelRules::isPortalResearchLevel(3, 0));
    BOOST_CHECK(!CampaignLevelRules::isPortalResearchLevel(4, 0));
    // Wing 1 caps the research at level 1, wing 2 at level 2
    BOOST_CHECK(!CampaignLevelRules::isPortalResearchLevel(2, 1));
    BOOST_CHECK(CampaignLevelRules::isPortalResearchLevel(2, 2));
    BOOST_CHECK(!CampaignLevelRules::isPortalResearchLevel(3, 2));
}

//! \brief Checks that only a creature that came through a portal of its keeper takes a portal place: a creature that
//! joined in another way or changed sides from another keeper comes on top and counts only for the absolute limit.
BOOST_AUTO_TEST_CASE(creature_that_changed_sides_takes_no_portal_place)
{
    BOOST_CHECK(CampaignLevelRules::takesPortalPlace(1, 1));
    BOOST_CHECK(!CampaignLevelRules::takesPortalPlace(-1, 1));
    BOOST_CHECK(!CampaignLevelRules::takesPortalPlace(2, 1));

    // 3 portals at level 1 give 18 places; 12 portal creatures leave 6 free; 10 creatures won by changing sides bring
    // the keeper to 22 fighters and the portals still bring 6 more
    const std::vector<uint32_t> threePortals(3, CampaignLevelRules::portalPlaces(1, 6));
    const uint32_t limit = CampaignLevelRules::portalCreatureLimit(threePortals, 0, 40);
    BOOST_CHECK_EQUAL(limit, 18u);
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(12, limit, 22, 40));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalFreePlaces(12, limit, 22, 40), 6u);
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(17, limit, 27, 40));
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(18, limit, 28, 40));
}

//! \brief Checks the absolute limit of 40 fighters: it counts every fighter, also those that take no portal place, and
//! stops the portals even with free portal places; the portal limit never exceeds it.
BOOST_AUTO_TEST_CASE(absolute_limit_counts_every_fighter)
{
    const std::vector<uint32_t> fivePortals(5, CampaignLevelRules::portalPlaces(3, 6));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(fivePortals, 0, 40), 40u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalCreatureLimit(fivePortals, 6, 40), 40u);
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(10, 40, 39, 40));
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(10, 40, 40, 40));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalFreePlaces(10, 40, 38, 40), 2u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalFreePlaces(10, 40, 40, 40), 0u);
}

//! \brief Checks that a lost portal takes its places away: the creatures already there stay, the remaining portal
//! brings no new ones while the portal creatures fill its places, and the overview fills the portals in order.
BOOST_AUTO_TEST_CASE(lost_portal_sends_no_new_creatures)
{
    std::vector<uint32_t> portals(2, CampaignLevelRules::portalPlaces(1, 6));
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(11, CampaignLevelRules::portalCreatureLimit(portals, 0, 40), 11, 40));
    std::vector<uint32_t> used = CampaignLevelRules::portalPlacesUsed(portals, 9);
    BOOST_REQUIRE_EQUAL(used.size(), 2u);
    BOOST_CHECK_EQUAL(used[0], 6u);
    BOOST_CHECK_EQUAL(used[1], 3u);

    // One portal is lost with 12 portal creatures in the dungeon: 6 places are left and no new creature comes
    portals.pop_back();
    const uint32_t limit = CampaignLevelRules::portalCreatureLimit(portals, 0, 40);
    BOOST_CHECK_EQUAL(limit, 6u);
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(12, limit, 12, 40));
    BOOST_CHECK_EQUAL(CampaignLevelRules::portalFreePlaces(12, limit, 12, 40), 0u);
    used = CampaignLevelRules::portalPlacesUsed(portals, 12);
    BOOST_REQUIRE_EQUAL(used.size(), 1u);
    BOOST_CHECK_EQUAL(used[0], 6u);
    // Once fewer portal creatures than places are left, the portal brings new ones again
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(5, limit, 5, 40));
}

//! \brief Checks that research beyond the research level cap of a level is refused, and that a level without a cap
//! allows the three research levels of the game.
BOOST_AUTO_TEST_CASE(research_beyond_the_level_cap_is_refused)
{
    BOOST_CHECK_EQUAL(CampaignLevelRules::researchLevelMax(1), 1u);
    BOOST_CHECK(CampaignLevelRules::isResearchLevelAllowed(1, 1));
    BOOST_CHECK(!CampaignLevelRules::isResearchLevelAllowed(2, 1));
    BOOST_CHECK(!CampaignLevelRules::isResearchLevelAllowed(3, 1));
    BOOST_CHECK(CampaignLevelRules::isResearchLevelAllowed(2, 2));
    BOOST_CHECK(!CampaignLevelRules::isResearchLevelAllowed(3, 2));

    BOOST_CHECK_EQUAL(CampaignLevelRules::researchLevelMax(0), CampaignLevelRules::RESEARCH_LEVEL_MAX);
    BOOST_CHECK_EQUAL(CampaignLevelRules::researchLevelMax(7), CampaignLevelRules::RESEARCH_LEVEL_MAX);
    BOOST_CHECK(CampaignLevelRules::isResearchLevelAllowed(3, 0));
    BOOST_CHECK(!CampaignLevelRules::isResearchLevelAllowed(4, 0));
    BOOST_CHECK(!CampaignLevelRules::isResearchLevelAllowed(0, 0));
}

//! \brief Checks that a random loot bag of a level holds only a Common weapon of a creature class of the level or a
//! Common armour piece of the skill group of one of them, and that different draws (plays) give different items.
BOOST_AUTO_TEST_CASE(loot_bag_holds_a_common_item_for_a_creature_of_the_level)
{
    std::vector<CampaignLevelRules::ItemLine> lines;
    lines.push_back(commonLine("GhulClaws", "weapon", "Ghul", ""));
    lines.push_back(commonLine("OrkAxe", "weapon", "Ork", ""));
    lines.push_back(commonLine("LichStaff", "weapon", "Lich", ""));
    lines.push_back(commonLine("WarriorMail", "armour", "", "warrior"));
    lines.push_back(commonLine("MageRobe", "armour", "", "mage"));
    lines.push_back(commonLine("WarriorRing", "ring", "", "warrior"));
    CampaignLevelRules::ItemLine rareOnly = commonLine("GhulRareClaws", "weapon", "Ghul", "");
    rareOnly.mCommon = false;
    lines.push_back(rareOnly);

    std::vector<CampaignLevelRules::CreatureType> types;
    types.push_back(creatureType("Ghul", "warrior"));
    types.push_back(creatureType("Ork", "tank"));

    const std::vector<size_t> candidates = CampaignLevelRules::lootBagLines(lines, types);
    std::set<std::string> ids;
    for(size_t index : candidates)
        ids.insert(lines[index].mId);
    BOOST_CHECK_EQUAL(ids.size(), 3u);
    BOOST_CHECK(ids.count("GhulClaws") == 1);
    BOOST_CHECK(ids.count("OrkAxe") == 1);
    BOOST_CHECK(ids.count("WarriorMail") == 1);
    BOOST_CHECK(ids.count("LichStaff") == 0);
    BOOST_CHECK(ids.count("MageRobe") == 0);
    BOOST_CHECK(ids.count("WarriorRing") == 0);
    BOOST_CHECK(ids.count("GhulRareClaws") == 0);

    // Every draw picks a candidate, and two plays with other draws get other items
    std::set<size_t> picked;
    const double draws[] = {0.0, 0.34, 0.67, 0.999, 1.0};
    for(double draw : draws)
    {
        const size_t pick = CampaignLevelRules::pickLine(candidates.size(), draw);
        BOOST_REQUIRE(pick < candidates.size());
        picked.insert(candidates[pick]);
    }
    BOOST_CHECK_EQUAL(picked.size(), candidates.size());
    BOOST_CHECK(CampaignLevelRules::pickLine(candidates.size(), 0.0) != CampaignLevelRules::pickLine(candidates.size(), 0.5));

    // No creature type of the level: no line fits
    BOOST_CHECK(CampaignLevelRules::lootBagLines(lines, std::vector<CampaignLevelRules::CreatureType>()).empty());
}

//! \brief Checks that a trap that belongs to no keeper aims at a keeper creature (an enemy of its neutral seat) and
//! spares dead, unattackable and allied creatures.
BOOST_AUTO_TEST_CASE(unowned_trap_aims_at_keeper_creatures)
{
    // A living, attackable keeper creature that is not allied with the neutral seat of the trap
    BOOST_CHECK(TrapTargetRules::isEnemyTarget(true, false, true, true));
    BOOST_CHECK(!TrapTargetRules::isEnemyTarget(true, false, false, true));
    BOOST_CHECK(!TrapTargetRules::isEnemyTarget(true, false, true, false));
    BOOST_CHECK(!TrapTargetRules::isEnemyTarget(true, true, true, true));
    BOOST_CHECK(!TrapTargetRules::isEnemyTarget(false, false, true, true));
    BOOST_CHECK(TrapTargetRules::isAlliedCreature(true, true, true));
    BOOST_CHECK(!TrapTargetRules::isAlliedCreature(true, false, true));
}
