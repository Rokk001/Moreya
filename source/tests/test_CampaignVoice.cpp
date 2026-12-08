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

#define BOOST_TEST_MODULE CampaignVoice
#include "BoostTestTargetConfig.h"

#include "sound/CampaignVoice.h"

#include <string>

//! \brief Checks the recording families of the campaign texts: the narrator family and the keeper voice family of a
//! text reference, none for a written-out text, and the sound keys that are loaded only when they are played.
BOOST_AUTO_TEST_CASE(campaign_voice_families_by_text_key)
{
    BOOST_CHECK_EQUAL(CampaignVoice::getTextKey("@campaign.w1.l1.story"), "campaign.w1.l1.story");
    BOOST_CHECK_EQUAL(CampaignVoice::getTextKey("@campaign.tutorial.step_01 rest"), "campaign.tutorial.step_01");
    BOOST_CHECK_EQUAL(CampaignVoice::getTextKey("A written text"), "");
    BOOST_CHECK_EQUAL(CampaignVoice::getTextKey("@"), "");

    BOOST_CHECK_EQUAL(CampaignVoice::getNarratorFamily("@campaign.w1.l1.story"), "Campaign/campaign.w1.l1.story");
    BOOST_CHECK_EQUAL(CampaignVoice::getKeeperFamily("@campaign.tutorial.step01"),
        "Keeper/Campaign/campaign.tutorial.step01");
    BOOST_CHECK(CampaignVoice::getNarratorFamily("Willkommen").empty());
    BOOST_CHECK(CampaignVoice::getKeeperFamily("Willkommen").empty());
    BOOST_CHECK_EQUAL(CampaignVoice::NARRATOR_VOICE, "Narrator");

    BOOST_CHECK(CampaignVoice::isCampaignSoundKey("Narrator/de/Campaign/campaign.w1.l1.story"));
    BOOST_CHECK(CampaignVoice::isCampaignSoundKey("Keeper/de/Keeper/Campaign/campaign.tutorial.step01"));
    BOOST_CHECK(!CampaignVoice::isCampaignSoundKey("Keeper/de/Keeper/GoalMet"));
}
