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

//! \brief Checks that the creature limit of a level replaces the default and the portal increase and stops the portal
//! at the limit, while a level without a limit keeps the default with its portals (skirmish and multiplayer).
BOOST_AUTO_TEST_CASE(level_creature_limit_stops_the_portal)
{
    // Level limit 6 with three portals (5 each): the limit stays 6
    const uint32_t limit = CampaignLevelRules::baseCreatureLimit(6, 0, 10, 15);
    BOOST_CHECK_EQUAL(limit, 6u);
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(5.0, static_cast<double>(limit)));
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(6.0, static_cast<double>(limit)));
    BOOST_CHECK(!CampaignLevelRules::portalMaySpawn(7.0, static_cast<double>(limit)));

    // Without a level limit: the default (or the skirmish setting) plus the portals, as before
    BOOST_CHECK_EQUAL(CampaignLevelRules::baseCreatureLimit(0, 0, 10, 5), 15u);
    BOOST_CHECK_EQUAL(CampaignLevelRules::baseCreatureLimit(0, 20, 10, 5), 25u);
    BOOST_CHECK(CampaignLevelRules::portalMaySpawn(14.0, 15.0));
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
