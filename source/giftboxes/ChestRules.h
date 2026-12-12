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

#ifndef CHESTRULES_H
#define CHESTRULES_H

#include "entities/ItemDefinition.h"

#include <string>

//! \brief The rules of a chest (an item gift box that a level file places and that is opened at the Workshop): which
//! researched tools open it and when its content is rolled for the keeper creature types of the level. The engine side
//! (GiftBoxItem, RoomWorkshop) collects the facts of the game and applies the results. This file only uses the Quality
//! enum, so that the Boost test 00-ChestRules can check the rules on their own.
namespace ChestRules
{
    //! \brief True if a Workshop of a keeper with these researched tools may open a chest of that quality: a Common
    //! chest always, a Rare chest with Fine Tools, an Epic chest with Master Tools.
    bool canOpen(Quality quality, bool fineTools, bool masterTools);

    //! \brief True if the content token of a chest is rolled for the keeper creature types of the level when it is
    //! opened: RandomCommon in a running campaign level. Other tokens (RandomRare, RandomEpic, a fixed item) and every
    //! chest outside the campaign keep the roll of the item catalogue.
    bool rollsForLevelCreatures(const std::string& content, bool campaignLevel);
}

#endif // CHESTRULES_H
