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

#define BOOST_TEST_MODULE ChestRules
#include "BoostTestTargetConfig.h"

#include "game/CampaignLevelRules.h"
#include "giftboxes/ChestRules.h"

#include <set>
#include <string>
#include <vector>

namespace
{
//! \brief Builds an item line; common tells whether the line has the Common quality.
CampaignLevelRules::ItemLine itemLine(const std::string& id, const std::string& slot, const std::string& creature,
    const std::string& group, bool common)
{
    CampaignLevelRules::ItemLine line;
    line.mId = id;
    line.mSlot = slot;
    line.mCreature = creature;
    line.mGroup = group;
    line.mCommon = common;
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

//! \brief Checks that a Workshop opens a Common chest without tools, a Rare chest only with Fine Tools and an Epic
//! chest only with Master Tools.
BOOST_AUTO_TEST_CASE(rare_chest_needs_fine_tools_and_epic_needs_master_tools)
{
    BOOST_CHECK(ChestRules::canOpen(Quality::common, false, false));
    BOOST_CHECK(ChestRules::canOpen(Quality::common, true, true));

    BOOST_CHECK(!ChestRules::canOpen(Quality::rare, false, false));
    BOOST_CHECK(!ChestRules::canOpen(Quality::rare, false, true));
    BOOST_CHECK(ChestRules::canOpen(Quality::rare, true, false));

    BOOST_CHECK(!ChestRules::canOpen(Quality::epic, false, false));
    BOOST_CHECK(!ChestRules::canOpen(Quality::epic, true, false));
    BOOST_CHECK(ChestRules::canOpen(Quality::epic, false, true));
}

//! \brief Checks that only a Common chest of a campaign level is rolled for the creature types of the level, and that
//! such a chest holds a Common weapon of a creature class of the level or a Common armour piece of the skill group of
//! one of them, picked anew by every play (other draws give other items).
BOOST_AUTO_TEST_CASE(chest_opened_at_the_workshop_holds_a_common_item_for_a_creature_of_the_level)
{
    BOOST_CHECK(ChestRules::rollsForLevelCreatures("RandomCommon", true));
    BOOST_CHECK(!ChestRules::rollsForLevelCreatures("RandomCommon", false));
    BOOST_CHECK(!ChestRules::rollsForLevelCreatures("RandomRare", true));
    BOOST_CHECK(!ChestRules::rollsForLevelCreatures("RandomEpic", true));
    BOOST_CHECK(!ChestRules::rollsForLevelCreatures("GoblinHammer Common", true));

    // Wing 2 level 1 offers the worker and the Goblin; the Ghul does not come there
    std::vector<CampaignLevelRules::ItemLine> lines;
    lines.push_back(itemLine("GoblinHammer", "weapon", "Goblin", "", true));
    lines.push_back(itemLine("ZivPick", "weapon", "Kobold", "", true));
    lines.push_back(itemLine("GhulClaws", "weapon", "Ghul", "", true));
    lines.push_back(itemLine("FighterVest", "armour", "", "fighter", true));
    lines.push_back(itemLine("MageRobe", "armour", "", "mage", true));
    lines.push_back(itemLine("FighterRing", "ring", "", "fighter", true));
    lines.push_back(itemLine("GoblinRareHammer", "weapon", "Goblin", "", false));

    std::vector<CampaignLevelRules::CreatureType> types;
    types.push_back(creatureType("Goblin", "fighter"));
    types.push_back(creatureType("Kobold", "worker"));

    const std::vector<size_t> candidates = CampaignLevelRules::lootBagLines(lines, types);
    std::set<std::string> ids;
    for(size_t index : candidates)
        ids.insert(lines[index].mId);
    BOOST_CHECK_EQUAL(ids.size(), 3u);
    BOOST_CHECK(ids.count("GoblinHammer") == 1);
    BOOST_CHECK(ids.count("ZivPick") == 1);
    BOOST_CHECK(ids.count("FighterVest") == 1);
    BOOST_CHECK(ids.count("GhulClaws") == 0);
    BOOST_CHECK(ids.count("MageRobe") == 0);
    BOOST_CHECK(ids.count("FighterRing") == 0);
    BOOST_CHECK(ids.count("GoblinRareHammer") == 0);

    // Each play draws anew: three plays with other draws open the chest to three different items
    std::set<size_t> opened;
    const double plays[] = {0.1, 0.5, 0.9};
    for(double draw : plays)
    {
        const size_t pick = CampaignLevelRules::pickLine(candidates.size(), draw);
        BOOST_REQUIRE(pick < candidates.size());
        opened.insert(candidates[pick]);
    }
    BOOST_CHECK_EQUAL(opened.size(), 3u);
}
