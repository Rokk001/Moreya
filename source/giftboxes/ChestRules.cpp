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

#include "giftboxes/ChestRules.h"

namespace ChestRules
{

//! \brief Epic needs Master Tools, Rare needs Fine Tools, every other quality opens without tools.
bool canOpen(Quality quality, bool fineTools, bool masterTools)
{
    if(quality == Quality::epic)
        return masterTools;
    if(quality == Quality::rare)
        return fineTools;
    return true;
}

//! \brief Only the Common random token of a campaign level is rolled for the creature types of the level.
bool rollsForLevelCreatures(const std::string& content, bool campaignLevel)
{
    return campaignLevel && (content == "RandomCommon");
}

}
