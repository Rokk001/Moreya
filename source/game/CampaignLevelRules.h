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

#ifndef CAMPAIGNLEVELRULES_H
#define CAMPAIGNLEVELRULES_H

#include <cstdint>
#include <string>
#include <vector>

//! \brief The rules a campaign level sets in the [Info] block of its file: the keeper creature limit (CreatureLimit)
//! and the highest research level (ResearchLevelCap), and the choice of the item of a random loot bag of the level
//! (RandomLevelCommon). A level without these lines (skirmish, multiplayer) keeps the rules of the game. The
//! functions have no dependency on the game map, so that the Boost test 00-CampaignLevelRules can test them.
namespace CampaignLevelRules
{
    //! \brief The highest research level of the game without a level cap
    static const uint32_t RESEARCH_LEVEL_MAX = 3;

    //! \brief The creature limit of a seat before the Dominion research: the limit of the level when it sets one (its
    //! portals do not raise it), else the skirmish setting (or the default when the setting is 0) plus the increase
    //! of the portals of the seat.
    uint32_t baseCreatureLimit(uint32_t levelLimit, uint32_t setting, uint32_t defaultLimit, uint32_t portalIncrease);

    //! \brief True if a portal may bring one more fighter: the seat has fewer fighters than its limit. Workers are
    //! never counted.
    bool portalMaySpawn(double fighters, double maxFighters);

    //! \brief The highest research level an entry can reach: the cap of the level when it sets one below the maximum
    //! of the game, else the maximum of the game.
    uint32_t researchLevelMax(uint32_t levelCap);

    //! \brief True if research may raise an entry to that level (1 or more, at most researchLevelMax).
    bool isResearchLevelAllowed(int level, uint32_t levelCap);

    //! \brief One item line as the loot bag roll sees it: its id, slot, the creature class of a weapon line and the
    //! skill group of an armour line, and whether the line has the Common quality.
    struct ItemLine
    {
        //! \brief Creates a line without id that has no Common quality.
        ItemLine() :
            mCommon(false)
        {}

        std::string mId;
        std::string mSlot;
        std::string mCreature;
        std::string mGroup;
        bool mCommon;
    };

    //! \brief One keeper creature type of the level: its class name and its skill group.
    struct CreatureType
    {
        std::string mClassName;
        std::string mSkillGroup;
    };

    //! \brief The indices of the lines a random loot bag of the level may hold: Common weapon lines of one of the
    //! creature classes and Common armour lines of the skill group of one of them.
    std::vector<size_t> lootBagLines(const std::vector<ItemLine>& lines, const std::vector<CreatureType>& types);

    //! \brief The index of the line among count candidates for a draw in [0, 1): every candidate is equally likely.
    size_t pickLine(size_t count, double draw);
}

#endif // CAMPAIGNLEVELRULES_H
