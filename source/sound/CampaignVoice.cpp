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

#include "sound/CampaignVoice.h"

namespace CampaignVoice
{

const std::string NARRATOR_VOICE = "Narrator";
const std::string CAMPAIGN_FOLDER = "Campaign";

//! \brief Takes the characters of a language key after the '@'; anything else ends the key.
std::string getTextKey(const std::string& text)
{
    if(text.size() < 2 || text[0] != '@')
        return std::string();

    std::string key;
    for(std::string::size_type index = 1; index < text.size(); ++index)
    {
        const char letter = text[index];
        const bool keyLetter = ((letter >= 'a') && (letter <= 'z')) || ((letter >= 'A') && (letter <= 'Z')) ||
            ((letter >= '0') && (letter <= '9')) || (letter == '.') || (letter == '_') || (letter == '-');
        if(!keyLetter)
            break;
        key += letter;
    }
    return key;
}

//! \brief Puts the key below the campaign folder of the keeper families.
std::string getKeeperFamily(const std::string& text)
{
    const std::string key = getTextKey(text);
    if(key.empty())
        return std::string();
    return "Keeper/" + CAMPAIGN_FOLDER + "/" + key;
}

//! \brief Puts the key below the campaign folder of the narrator.
std::string getNarratorFamily(const std::string& text)
{
    const std::string key = getTextKey(text);
    if(key.empty())
        return std::string();
    return CAMPAIGN_FOLDER + "/" + key;
}

//! \brief A campaign recording has the campaign folder as a folder of its key below the voice.
bool isCampaignSoundKey(const std::string& soundKey)
{
    return soundKey.find("/" + CAMPAIGN_FOLDER + "/") != std::string::npos;
}

}
