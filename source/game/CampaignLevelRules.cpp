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

#include <algorithm>

namespace CampaignLevelRules
{

//! \brief Level 1 (and 0) gives the base places, every further level one more, capped at the highest level.
uint32_t portalPlaces(uint32_t researchLevel, uint32_t placesLevelOne)
{
    uint32_t level = researchLevel;
    if(level < 1)
        level = 1;
    if(level > RESEARCH_LEVEL_MAX)
        level = RESEARCH_LEVEL_MAX;
    return placesLevelOne + (level - 1);
}

//! \brief Sums the places of the portals, adds Dominion only when there is a portal and caps at the absolute limit.
uint32_t portalCreatureLimit(const std::vector<uint32_t>& portalPlaces, uint32_t dominionBonus, uint32_t absoluteLimit)
{
    if(portalPlaces.empty())
        return 0;

    uint32_t limit = dominionBonus;
    for(uint32_t places : portalPlaces)
        limit += places;
    return std::min(limit, absoluteLimit);
}

//! \brief The portal stops at its own limit and at the absolute limit of all fighters.
bool portalMaySpawn(uint32_t portalCreatures, uint32_t portalLimit, uint32_t fighters, uint32_t absoluteLimit)
{
    return (portalCreatures < portalLimit) && (fighters < absoluteLimit);
}

//! \brief The smaller of the free portal places and the room under the absolute limit.
uint32_t portalFreePlaces(uint32_t portalCreatures, uint32_t portalLimit, uint32_t fighters, uint32_t absoluteLimit)
{
    const uint32_t freePortal = (portalCreatures < portalLimit) ? portalLimit - portalCreatures : 0;
    const uint32_t freeAbsolute = (fighters < absoluteLimit) ? absoluteLimit - fighters : 0;
    return std::min(freePortal, freeAbsolute);
}

//! \brief Fills the portals in order with the portal creatures.
std::vector<uint32_t> portalPlacesUsed(const std::vector<uint32_t>& portalPlaces, uint32_t portalCreatures)
{
    std::vector<uint32_t> used;
    uint32_t left = portalCreatures;
    for(uint32_t places : portalPlaces)
    {
        const uint32_t taken = std::min(places, left);
        used.push_back(taken);
        left -= taken;
    }
    return used;
}

//! \brief Only the keeper whose portal brought the creature gives it a place.
bool takesPortalPlace(int32_t portalSeatId, int32_t seatId)
{
    return (portalSeatId >= 0) && (portalSeatId == seatId);
}

//! \brief Refuses level 1 and everything the level cap does not allow.
bool isPortalResearchLevel(int level, uint32_t levelCap)
{
    return (level >= 2) && isResearchLevelAllowed(level, levelCap);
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
