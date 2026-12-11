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

#include "game/SeatData.h"

#include "game/SkillType.h"
#include "network/ODPacket.h"
#include "rooms/RoomType.h"
#include "utils/Helper.h"
#include "utils/ConfigManager.h"
#include "utils/LogManager.h"

#include <istream>
#include <ostream>
#include <cmath>

namespace
{
static const int32_t DEFAULT_MERCHANT_MARGIN = 10;
static const int32_t LAB_MODE_AUTOMATIC = 0;
static const int32_t LAB_MODE_COMBAT = 2;
//! \brief Largest number of groups, members, missing places or unassigned fighters read from one group view
static const uint32_t COMBAT_GROUPS_VIEW_MAX_ENTRIES = 10000;
//! \brief Largest number of portals read from one seat update (a map has at most a few portals)
static const uint32_t MAX_PORTALS_IN_UPDATE = 1000;
}

//! \brief Creates seat data with the specified shared room-setting defaults.
SeatData::SeatData() :
    mWorkerJobSettings(ConfigManager::getSingleton().getDefaultWorkerJobSettings()),
    mMerchantMargin(DEFAULT_MERCHANT_MARGIN),
    mMerchantMode("fair"),
    mLabMode(LAB_MODE_AUTOMATIC),
    mId(-1),
    mTeamId(-1),
    mMana(1000),
    mManaDelta(0),
    mManaIncomePerSecond(0.0),
    mManaUpkeepPerSecond(0.0),
    mManaOneOffPerSecond(0.0),
    mStartingX(0),
    mStartingY(0),
    mNumCreaturesFighters(0),
    mNumCreaturesFightersMax(0),
    mNumCreaturesWorkers(0),
    mNumCreaturesPortal(0),
    mNumClaimedTiles(0),
    mHasGoalsChanged(true),
    mGold(0),
    mInfirmaryPayer(0),
    mInfirmaryThreshold(ConfigManager::getSingleton().getRoomConfigInt32("InfirmaryDischargeDefaultPercent")),
    mInfirmaryHealOn(true),
    mGoldMax(0),
    mNbRooms(std::vector<uint32_t>(static_cast<uint32_t>(RoomType::nbRooms), 0)),
    mHadLibrary(false),
    mCurrentSkillType(SkillType::nullSkillType),
    mCurrentSkillProgress(0.0f)
{
}

//! \brief Accepts only the configured discharge percentages and step.
void SeatData::setInfirmaryThreshold(int32_t threshold)
{
    ConfigManager& config = ConfigManager::getSingleton();
    const int32_t minimum = config.getRoomConfigInt32("InfirmaryDischargeMinPercent");
    const int32_t maximum = config.getRoomConfigInt32("InfirmaryDischargeMaxPercent");
    const int32_t step = config.getRoomConfigInt32("InfirmaryDischargeStepPercent");
    if(threshold >= minimum && threshold <= maximum && (threshold - minimum) % step == 0)
        mInfirmaryThreshold = threshold;
}

void SeatData::setTeamId(int teamId)
{
    if(std::find(mAvailableTeamIds.begin(), mAvailableTeamIds.end(), teamId) == mAvailableTeamIds.end())
    {
        OD_LOG_ERR("Unknown team id=" + Helper::toString(teamId) + ", for seat id=" + Helper::toString(getId()));
    }
    if((teamId == 0) && (mId != 0))
    {
        OD_LOG_ERR("Invalid rogue team id for seat id=" + Helper::toString(getId()));
    }
    mTeamId = teamId;
}

uint32_t SeatData::getNbRooms(RoomType roomType) const
{
    uint32_t index = static_cast<uint32_t>(roomType);
    if(index >= mNbRooms.size())
    {
        OD_LOG_ERR("wrong index=" + Helper::toString(index) + ", size=" + Helper::toString(mNbRooms.size()));
        return 0;
    }

    return mNbRooms.at(index);
}

bool SeatData::isLibraryLost() const
{
    return mHadLibrary && (getNbRooms(RoomType::library) == 0);
}

uint32_t SeatData::getNbStoredSpecials(uint32_t giftBoxType) const
{
    if(giftBoxType >= mStoredSpecials.size())
        return 0;

    return mStoredSpecials[giftBoxType];
}

//! \brief Reads a complete record, leaving its validity to the caller.
bool SeatData::readWorkerJobSettings(ODPacket& packet, WorkerJobSettings& settings)
{
    for(uint32_t& value : settings.fixed) if(!(packet >> value)) return false;
    if(!(packet >> settings.freeMode)) return false;
    for(uint32_t& value : settings.priority) if(!(packet >> value)) return false;
    for(uint32_t& value : settings.carryOrder) if(!(packet >> value)) return false;
    return static_cast<bool>(packet >> settings.goldFirst);
}

//! \brief Writes a complete worker settings record in fixed wire order.
void SeatData::writeWorkerJobSettings(ODPacket& packet, const WorkerJobSettings& settings)
{
    for(uint32_t value : settings.fixed) packet << value;
    packet << settings.freeMode;
    for(uint32_t value : settings.priority) packet << value;
    for(uint32_t value : settings.carryOrder) packet << value;
    packet << settings.goldFirst;
}

//! \brief Reads one member view: name, class, role, level, hit points and maximum hit points.
static bool readCombatGroupMemberView(ODPacket& packet, CombatGroupMemberView& member)
{
    return static_cast<bool>(packet >> member.mName >> member.mClassName >> member.mRole >> member.mLevel >> member.mHp
        >> member.mMaxHp);
}

//! \brief Writes one member view in the order readCombatGroupMemberView reads it.
static void writeCombatGroupMemberView(ODPacket& packet, const CombatGroupMemberView& member)
{
    packet << member.mName << member.mClassName << member.mRole << member.mLevel << member.mHp << member.mMaxHp;
}

//! \brief Reads the mode, the groups and the unassigned fighters; a count above the limit refuses the record.
bool SeatData::readCombatGroupsView(ODPacket& packet, CombatGroupsView& view)
{
    uint32_t nbGroups = 0;
    if(!(packet >> view.mManual >> nbGroups) || (nbGroups > COMBAT_GROUPS_VIEW_MAX_ENTRIES))
        return false;

    view.mGroups.clear();
    for(uint32_t i = 0; i < nbGroups; ++i)
    {
        CombatGroupView group;
        uint32_t nbMembers = 0;
        if(!(packet >> group.mId >> group.mLeader >> group.mGathered >> nbMembers) ||
           (nbMembers > COMBAT_GROUPS_VIEW_MAX_ENTRIES))
            return false;

        for(uint32_t j = 0; j < nbMembers; ++j)
        {
            CombatGroupMemberView member;
            if(!readCombatGroupMemberView(packet, member))
                return false;
            group.mMembers.push_back(member);
        }

        uint32_t nbMissing = 0;
        if(!(packet >> nbMissing) || (nbMissing > COMBAT_GROUPS_VIEW_MAX_ENTRIES))
            return false;
        for(uint32_t j = 0; j < nbMissing; ++j)
        {
            uint32_t place = 0;
            if(!(packet >> place))
                return false;
            group.mMissingPlaces.push_back(place);
        }
        view.mGroups.push_back(group);
    }

    uint32_t nbUnassigned = 0;
    if(!(packet >> nbUnassigned) || (nbUnassigned > COMBAT_GROUPS_VIEW_MAX_ENTRIES))
        return false;
    view.mUnassigned.clear();
    for(uint32_t i = 0; i < nbUnassigned; ++i)
    {
        CombatGroupMemberView member;
        if(!readCombatGroupMemberView(packet, member))
            return false;
        view.mUnassigned.push_back(member);
    }
    return true;
}

//! \brief Writes the mode, every group (id, leader, gathered, members, missing places) and the unassigned fighters.
void SeatData::writeCombatGroupsView(ODPacket& packet, const CombatGroupsView& view)
{
    packet << view.mManual << static_cast<uint32_t>(view.mGroups.size());
    for(const CombatGroupView& group : view.mGroups)
    {
        packet << group.mId << group.mLeader << group.mGathered << static_cast<uint32_t>(group.mMembers.size());
        for(const CombatGroupMemberView& member : group.mMembers)
            writeCombatGroupMemberView(packet, member);
        packet << static_cast<uint32_t>(group.mMissingPlaces.size());
        for(uint32_t place : group.mMissingPlaces)
            packet << place;
    }
    packet << static_cast<uint32_t>(view.mUnassigned.size());
    for(const CombatGroupMemberView& member : view.mUnassigned)
        writeCombatGroupMemberView(packet, member);
}

//! \brief Reads changing seat data and the infirmary and ghost settings.
//! \brief Receives changing seat data, shared room settings, the complete owner room status snapshot and the portal
//! overview (portal creatures and the places of every own portal).
bool SeatData::importFromPacketForUpdate(ODPacket& is)
{
    // We only refresh data that changes over time (gold, mana, ...)
    OD_ASSERT_TRUE(is >> mGold);
    OD_ASSERT_TRUE(is >> mGoldMax);
    OD_ASSERT_TRUE(is >> mMana);
    OD_ASSERT_TRUE(is >> mManaDelta);
    OD_ASSERT_TRUE(is >> mManaIncomePerSecond);
    OD_ASSERT_TRUE(is >> mManaUpkeepPerSecond);
    OD_ASSERT_TRUE(is >> mManaOneOffPerSecond);
    OD_ASSERT_TRUE(is >> mNumClaimedTiles);
    OD_ASSERT_TRUE(is >> mNumCreaturesFighters);
    OD_ASSERT_TRUE(is >> mNumCreaturesFightersMax);
    OD_ASSERT_TRUE(is >> mNumCreaturesWorkers);
    OD_ASSERT_TRUE(is >> mHasGoalsChanged);
    mNbRooms.clear();
    uint32_t nb;
    OD_ASSERT_TRUE(is >> nb);
    while(nb > 0)
    {
        --nb;
        uint32_t nbRoom;
        OD_ASSERT_TRUE(is >> nbRoom);
        mNbRooms.push_back(nbRoom);
    }
    OD_ASSERT_TRUE(is >> mCurrentSkillType);
    OD_ASSERT_TRUE(is >> mCurrentSkillProgress);
    OD_ASSERT_TRUE(is >> mHadLibrary);
    mStoredSpecials.clear();
    uint32_t nbSpecials;
    OD_ASSERT_TRUE(is >> nbSpecials);
    while(nbSpecials > 0)
    {
        --nbSpecials;
        uint32_t nbSpecial;
        OD_ASSERT_TRUE(is >> nbSpecial);
        mStoredSpecials.push_back(nbSpecial);
    }
    if(!importItemSettingsFromPacket(is))
        return false;
    int32_t payer = 0;
    int32_t threshold = mInfirmaryThreshold;
    bool healOn = true;
    if(!(is >> payer >> threshold >> healOn))
        return false;
    setInfirmaryPayer(payer);
    setInfirmaryThreshold(threshold);
    setInfirmaryHealOn(healOn);
    double levels = 0.0;
    uint32_t product = 0;
    bool revive = true;
    if(!(is >> levels >> product >> revive) || !std::isfinite(levels) || levels < 0.0 ||
        product > static_cast<uint32_t>(GhostProduct::crystal))
        return false;
    mEctoplasmLevels = levels;
    mGhostProduct = static_cast<GhostProduct>(product);
    mGhostRevive = revive;
    WorkerJobSettings workerSettings;
    uint32_t freeWorkers = 0;
    std::array<uint32_t, 6> counts;
    if(!readWorkerJobSettings(is, workerSettings) || !validWorkerJobSettings(workerSettings) || !(is >> freeWorkers))
        return false;
    for(uint32_t& value : counts) if(!(is >> value)) return false;
    mWorkerJobSettings = workerSettings;
    mFreeWorkers = freeWorkers;
    mWorkerJobCounts = counts;
    std::array<RoomManagerEntry, 9> roomEntries = emptyRoomManagerEntries();
    for(RoomManagerEntry& entry : roomEntries)
    {
        uint32_t dot = 0;
        if(!(is >> entry.count >> dot) || dot > static_cast<uint32_t>(RoomManagerDot::red)) return false;
        // The merchant and the portals have no status dot
        const bool noDot = (entry.type == RoomType::merchant) || (entry.type == RoomType::portal);
        if(noDot && dot != static_cast<uint32_t>(RoomManagerDot::none)) return false;
        if(!noDot && dot == static_cast<uint32_t>(RoomManagerDot::none)) return false;
        if(entry.type != RoomType::alchemyLab && dot == static_cast<uint32_t>(RoomManagerDot::yellow)) return false;
        entry.dot = static_cast<RoomManagerDot>(dot);
    }
    mRoomManagerEntries = roomEntries;
    CombatGroupsView groupsView;
    if(!readCombatGroupsView(is, groupsView))
        return false;
    mCombatGroupsView = groupsView;
    // The portal overview of the room manager: the portal creatures and the places of every own portal
    int32_t portalCreatures = 0;
    uint32_t nbPortals = 0;
    if(!(is >> portalCreatures >> nbPortals) || portalCreatures < 0 || nbPortals > MAX_PORTALS_IN_UPDATE)
        return false;
    std::vector<uint32_t> portalPlaces;
    for(uint32_t index = 0; index < nbPortals; ++index)
    {
        uint32_t places = 0;
        if(!(is >> places))
            return false;
        portalPlaces.push_back(places);
    }
    mNumCreaturesPortal = portalCreatures;
    mPortalPlaces = portalPlaces;
    return true;
}

//! \brief Sends owner-only changing seat data, room settings, the complete room status snapshot and the portal
//! overview.
void SeatData::exportToPacketForUpdate(ODPacket& os) const
{
    os << mGold;
    os << mGoldMax;
    os << mMana;
    os << mManaDelta;
    os << mManaIncomePerSecond;
    os << mManaUpkeepPerSecond;
    os << mManaOneOffPerSecond;
    os << mNumClaimedTiles;
    os << mNumCreaturesFighters;
    os << mNumCreaturesFightersMax;
    os << mNumCreaturesWorkers;
    os << mHasGoalsChanged;
    uint32_t nb = mNbRooms.size();
    os << nb;
    for(uint32_t nbRoom : mNbRooms)
        os << nbRoom;

    os << mCurrentSkillType;
    os << mCurrentSkillProgress;
    os << mHadLibrary;
    uint32_t nbSpecials = mStoredSpecials.size();
    os << nbSpecials;
    for(uint32_t nbSpecial : mStoredSpecials)
        os << nbSpecial;
    exportItemSettingsToPacket(os);
    os << getInfirmaryPayer() << mInfirmaryThreshold << mInfirmaryHealOn;
    os << mEctoplasmLevels << static_cast<uint32_t>(mGhostProduct) << mGhostRevive;
    writeWorkerJobSettings(os, mWorkerJobSettings);
    os << mFreeWorkers;
    for(uint32_t value : mWorkerJobCounts) os << value;
    for(const RoomManagerEntry& entry : mRoomManagerEntries) os << entry.count << static_cast<uint32_t>(entry.dot);
    writeCombatGroupsView(os, mCombatGroupsView);
    // The portal overview of the room manager: the portal creatures and the places of every own portal
    os << static_cast<int32_t>(mNumCreaturesPortal) << static_cast<uint32_t>(mPortalPlaces.size());
    for(uint32_t places : mPortalPlaces)
        os << places;
}

//! \brief Sends full seat data (the forbidden and the withheld free skills included) followed by shared room settings.
void SeatData::exportToPacket(ODPacket& os) const
{
    os << mId << mTeamId << mPlayerType << mFaction << mStartingX
       << mStartingY;
    os << mColorId;
    os << mGold << mGoldMax;
    os << mMana << mManaDelta << mManaIncomePerSecond << mManaUpkeepPerSecond << mManaOneOffPerSecond << mNumClaimedTiles;
    os << mNumCreaturesFighters << mNumCreaturesFightersMax;
    os << mNumCreaturesWorkers;
    os << mHasGoalsChanged;
    for(const uint32_t& nbRooms : mNbRooms)
    {
        os << nbRooms;
    }
    os << mCurrentSkillType;
    os << mCurrentSkillProgress;
    uint32_t nb;
    nb  = mAvailableTeamIds.size();
    os << nb;
    for(int teamId : mAvailableTeamIds)
        os << teamId;

    nb = mSkillNotAllowed.size();
    os << nb;
    for(SkillType resType : mSkillNotAllowed)
        os << resType;

    nb = mSkillNotFree.size();
    os << nb;
    for(SkillType resType : mSkillNotFree)
        os << resType;
    exportItemSettingsToPacket(os);
}

//! \brief Receives full seat data (the forbidden and the withheld free skills included) and its trailing room-setting values.
bool SeatData::importFromPacket(ODPacket& is)
{
    is >> mId >> mTeamId >> mPlayerType;
    is >> mFaction >> mStartingX >> mStartingY;
    is >> mColorId;
    is >> mGold >> mGoldMax;
    is >> mMana >> mManaDelta >> mManaIncomePerSecond >> mManaUpkeepPerSecond >> mManaOneOffPerSecond >> mNumClaimedTiles;
    is >> mNumCreaturesFighters >> mNumCreaturesFightersMax;
    is >> mNumCreaturesWorkers;
    is >> mHasGoalsChanged;
    for(uint32_t& nbRooms : mNbRooms)
    {
        is >> nbRooms;
    }
    is >> mCurrentSkillType;
    is >> mCurrentSkillProgress;
    uint32_t nb;
    is >> nb;
    while(nb > 0)
    {
        --nb;
        int teamId;
        is >> teamId;
        mAvailableTeamIds.push_back(teamId);
    }

    is >> nb;
    while(nb > 0)
    {
        --nb;
        SkillType resType;
        is >> resType;
        mSkillNotAllowed.push_back(resType);
    }

    is >> nb;
    while(nb > 0)
    {
        --nb;
        SkillType resType;
        is >> resType;
        mSkillNotFree.push_back(resType);
    }

    return importItemSettingsFromPacket(is);
}

//! \brief Adopts the complete room-settings record only when its values are well formed.
bool SeatData::importItemSettingsFromPacket(ODPacket& packet)
{
    int32_t margin = 0;
    int32_t labMode = LAB_MODE_AUTOMATIC;
    std::string mode;
    if(!(packet >> margin >> mode >> labMode) || margin < 0 || (mode != "fair" && mode != "profit") ||
        labMode < LAB_MODE_AUTOMATIC || labMode > LAB_MODE_COMBAT)
        return false;
    mMerchantMargin = margin;
    mMerchantMode = mode;
    mLabMode = labMode;
    return true;
}

//! \brief Sends the shared merchant/laboratory values in their documented order.
void SeatData::exportItemSettingsToPacket(ODPacket& packet) const
{
    packet << mMerchantMargin << mMerchantMode << mLabMode;
}

std::string SeatData::displayAsString(const SeatData* seat)
{
    if(seat == nullptr)
        return "[id nullptr]";

    return "[id=" + Helper::toString(seat->getId()) + "]";
}
