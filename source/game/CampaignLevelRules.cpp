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

#include "game/CampaignLevelRules.h"

namespace CampaignLevelRules
{

//! \brief A level limit replaces the default and the portal increase; without it the game rule stays.
uint32_t baseCreatureLimit(uint32_t levelLimit, uint32_t setting, uint32_t defaultLimit, uint32_t portalIncrease)
{
    if(levelLimit > 0)
        return levelLimit;

    uint32_t limit = (setting > 0) ? setting : defaultLimit;
    return limit + portalIncrease;
}

//! \brief The portal stops at the limit: a seat at or above it gets no more fighters.
bool portalMaySpawn(double fighters, double maxFighters)
{
    return fighters < maxFighters;
}

//! \brief A cap of 0 or of the maximum and above leaves the maximum of the game.
uint32_t researchLevelMax(uint32_t levelCap)
{
    if((levelCap > 0) && (levelCap < RESEARCH_LEVEL_MAX))
        return levelCap;
    return RESEARCH_LEVEL_MAX;
}

//! \brief Levels below 1 and above the cap are refused.
bool isResearchLevelAllowed(int level, uint32_t levelCap)
{
    return (level >= 1) && (static_cast<uint32_t>(level) <= researchLevelMax(levelCap));
}

//! \brief Keeps a Common weapon line of one of the classes and a Common armour line of the group of one of them.
std::vector<size_t> lootBagLines(const std::vector<ItemLine>& lines, const std::vector<CreatureType>& types)
{
    std::vector<size_t> result;
    for(size_t index = 0; index < lines.size(); ++index)
    {
        const ItemLine& line = lines[index];
        if(!line.mCommon)
            continue;

        bool fits = false;
        for(const CreatureType& type : types)
        {
            if((line.mSlot == "weapon") && !line.mCreature.empty() && (line.mCreature == type.mClassName))
                fits = true;
            else if((line.mSlot == "armour") && !line.mGroup.empty() && (line.mGroup == type.mSkillGroup))
                fits = true;
        }
        if(fits)
            result.push_back(index);
    }
    return result;
}

//! \brief Maps the draw evenly onto the candidates; a draw at or above 1 takes the last one.
size_t pickLine(size_t count, double draw)
{
    if(count == 0)
        return 0;
    if(draw < 0.0)
        draw = 0.0;
    size_t index = static_cast<size_t>(draw * static_cast<double>(count));
    if(index >= count)
        index = count - 1;
    return index;
}

}
