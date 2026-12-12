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

//! \brief The rules a campaign level sets in the [Info] block of its file: the highest research level
//! (ResearchLevelCap), and the choice of the item of a random loot bag of the level (RandomLevelCommon). A level
//! without these lines (skirmish, multiplayer) keeps the rules of the game. The portal rule of the creature limit
//! holds in the whole game: without a portal a keeper holds no creature, every own portal gives places by the level of
//! the research Portal, only creatures that came through a portal take a place and the absolute limit counts every
//! fighter. The functions have no dependency on the game map, so that the Boost test 00-CampaignLevelRules can test
//! them.
namespace CampaignLevelRules
{
    //! \brief The highest research level of the game without a level cap
    static const uint32_t RESEARCH_LEVEL_MAX = 3;

    //! \brief The places of a portal at the given level of the research Portal: the places at level 1 (base) and one
    //! more for each further level. Level 0 counts as level 1 (a keeper gets level 1 with its first portal), levels
    //! above RESEARCH_LEVEL_MAX count as RESEARCH_LEVEL_MAX.
    //! \param researchLevel The level of the research Portal of the seat
    //! \param placesLevelOne The places of a portal at research level 1
    uint32_t portalPlaces(uint32_t researchLevel, uint32_t placesLevelOne);

    //! \brief The number of portal creatures a seat may hold: the places of all its portals plus the extra places of
    //! the Dominion research, at most the absolute limit. Without a portal the seat holds no portal creature, also
    //! with Dominion.
    //! \param portalPlaces The places of each own portal
    //! \param dominionBonus The extra places of the Dominion research of the seat
    //! \param absoluteLimit The absolute limit of fighters of a seat
    uint32_t portalCreatureLimit(const std::vector<uint32_t>& portalPlaces, uint32_t dominionBonus,
        uint32_t absoluteLimit);

    //! \brief True if a portal may bring one more fighter: the creatures that came through a portal are below the
    //! portal limit of the seat and all its fighters (those that joined in another way included) are below the
    //! absolute limit. Workers are never counted.
    //! \param portalCreatures The living fighters of the seat that came through one of its portals
    //! \param portalLimit The portal limit of the seat (portalCreatureLimit)
    //! \param fighters All living fighters of the seat
    //! \param absoluteLimit The absolute limit of fighters of a seat
    bool portalMaySpawn(uint32_t portalCreatures, uint32_t portalLimit, uint32_t fighters, uint32_t absoluteLimit);

    //! \brief How many more creatures the portals of a seat can still bring: the free portal places, at most the room
    //! left under the absolute limit; 0 when either is used up.
    uint32_t portalFreePlaces(uint32_t portalCreatures, uint32_t portalLimit, uint32_t fighters, uint32_t absoluteLimit);

    //! \brief The used places of each portal for the overview of the room manager: the portal creatures of the seat
    //! fill the portals in their order, each up to its places; creatures beyond all places (after a lost portal) take
    //! no place of a portal.
    //! \param portalPlaces The places of each own portal
    //! \param portalCreatures The living fighters of the seat that came through a portal
    std::vector<uint32_t> portalPlacesUsed(const std::vector<uint32_t>& portalPlaces, uint32_t portalCreatures);

    //! \brief True when a creature takes a portal place of its keeper: it came through a portal of the seat it serves
    //! now. A creature that joined in another way (portalSeatId -1) or that came through the portal of another keeper
    //! takes none.
    //! \param portalSeatId The seat whose portal brought the creature, -1 when no portal brought it
    //! \param seatId The seat the creature serves now
    bool takesPortalPlace(int32_t portalSeatId, int32_t seatId);

    //! \brief True when the research Portal may be raised to the level by research: level 1 is never researched (a
    //! seat gets it with its first portal), levels 2 and 3 are, up to the research level cap of the level.
    bool isPortalResearchLevel(int level, uint32_t levelCap);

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
