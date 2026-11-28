/*!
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

#include "ai/KeeperAIType.h"

#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

namespace KeeperAITypes
{
KeeperAIType fromString(const std::string& type)
{
    for(uint32_t i = 0; i < static_cast<uint32_t>(KeeperAIType::nbAI); ++i)
    {
        KeeperAIType t = static_cast<KeeperAIType>(i);
        if(type.compare(toString(t)) == 0)
            return t;
    }
    OD_LOG_ERR("Asked wrong value for AI type=" + type);
    return KeeperAIType::nbAI;
}

//! \brief Returns the stable name of an AI level and logs invalid values.
const std::string& toString(KeeperAIType type)
{
    if(type >= KeeperAIType::nbAI)
        OD_LOG_ERR("Wrong enum value=" + Helper::toString(static_cast<uint32_t>(type)));
    return nameOf(type);
}

//! \brief Returns the name displayed for an AI level in the chosen language: the text "ui.ai.<stable name>" of the
//! language files ("ui.ai.wrong" for an invalid value).
std::string toDisplayableString(KeeperAIType type)
{
    if(type < KeeperAIType::nbAI)
        return Translation::tr("ui.ai." + nameOf(type));
    OD_LOG_ERR("Wrong enum value=" + KeeperAITypes::toString(type));
    return Translation::tr("ui.ai.wrong");
}
} //namespace KeeperAITypes
