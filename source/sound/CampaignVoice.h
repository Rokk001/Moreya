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

#ifndef CAMPAIGNVOICE_H
#define CAMPAIGNVOICE_H

#include <string>

//! \brief The recordings of the campaign texts: the narrator reads the story texts (briefing of a level in the
//! Package.cfg of its wing) and the end texts (debriefing), the keeper voice reads the tutorial steps and the hints of
//! the tutorial window. A text that is a reference "@<key>" to the language files has its recording found by its key:
//!
//!   narrator:     sounds/Relative/Narrator/<language>/Campaign/<key>/<any name>.ogg (game data), or
//!                 sounds/Relative/Narrator/Campaign/<key>/<any name>.ogg in the language package lang-<language>
//!   keeper voice: sounds/Relative/<keeper voice>/<language>/Keeper/Campaign/<key>/<any name>.ogg (game data), or
//!                 sounds/Relative/<keeper voice>/Keeper/Campaign/<key>/<any name>.ogg in the language package
//!
//! (the folder of a key is a sound family; several files in it are variants, one plays at random). Like every voice
//! line a missing language falls back to English; without any recording the text stays silent. A written-out text
//! has no recording. The recordings are loaded only when they are played, not at the start of the game. The functions
//! have no dependency on the sound library, so that the Boost test 00-CampaignVoice can test them.
namespace CampaignVoice
{
    //! The voice folder of the narrator below "sounds/Relative"
    extern const std::string NARRATOR_VOICE;
    //! The family folder of the campaign recordings below a voice (narrator) or below "Keeper/" (keeper voice)
    extern const std::string CAMPAIGN_FOLDER;

    //! \brief The text key of a reference "@<key>" (letters, digits, '.', '_' and '-' after the '@'), empty for a
    //! written-out text.
    std::string getTextKey(const std::string& text);

    //! \brief The keeper voice family of a text: "Keeper/Campaign/<key>", empty for a written-out text.
    std::string getKeeperFamily(const std::string& text);

    //! \brief The narrator family of a text: "Campaign/<key>", empty for a written-out text.
    std::string getNarratorFamily(const std::string& text);

    //! \brief True for a sound key ("<voice>/<language>/<family>" or "<voice>/<family>") of a campaign recording: such
    //! recordings are loaded when they are played.
    bool isCampaignSoundKey(const std::string& soundKey);
}

#endif // CAMPAIGNVOICE_H
