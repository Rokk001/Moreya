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

#include "game/CombatGroupManager.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntity.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/RaidManager.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/Pathfinding.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
#include "traps/Trap.h"
#include "utils/ConfigManager.h"
#include "utils/LogManager.h"
#include "ODApplication.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <ostream>
#include <sstream>

namespace
{
//! \brief Written instead of an empty name in the [CombatGroups] section.
const std::string NO_NAME = "-";
//! \brief The word of a seat in manual mode in a Mode line of the [CombatGroups] section.
const std::string MODE_MANUAL = "manual";
//! \brief The word of a seat in automatic mode in a Mode line of the [CombatGroups] section.
const std::string MODE_AUTOMATIC = "automatic";

//! \brief Returns the name, "-" for an empty one.
std::string nameOrDash(const std::string& name)
{
    return name.empty() ? NO_NAME : name;
}

//! \brief Returns the name read from the section, empty for "-".
std::string dashToEmpty(const std::string& token)
{
    return (token == NO_NAME) ? std::string() : token;
}

//! \brief Returns a number of the [GroupCombat] block of global.cfg.
double groupConfig(const std::string& key)
{
    return ConfigManager::getSingleton().getGroupCombatConfigDouble(key);
}

//! \brief The distance between two tiles in tiles: the largest of the x and y distance.
int32_t tileDistance(const Tile& first, const Tile& second)
{
    return std::max(std::abs(first.getX() - second.getX()), std::abs(first.getY() - second.getY()));
}

//! \brief The squared distance between two points, rounded to a whole number of squared tiles.
int32_t squaredDistance(double x1, double y1, double x2, double y2)
{
    const double dx = x1 - x2;
    const double dy = y1 - y2;
    return static_cast<int32_t>(std::lround(dx * dx + dy * dy));
}

//! \brief Seconds of one game turn.
double secondsPerTurn()
{
    return 1.0 / ODApplication::turnsPerSecond;
}

//! \brief The living, visible, not knocked out enemy creatures the creature sees.
std::vector<Creature*> visibleEnemyCreatures(Creature& creature)
{
    std::vector<Creature*> enemies;
    const std::vector<GameEntity*> objects = creature.getVisibleEnemyObjects();
    for(GameEntity* entity : objects)
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        Creature* enemy = static_cast<Creature*>(entity);
        if(!enemy->isAlive() || enemy->isKo() || enemy->isInvisible() || (enemy->getPositionTile() == nullptr))
            continue;

        enemies.push_back(enemy);
    }
    return enemies;
}

//! \brief A guard room tile an alarm runner could run to, with its squared distance to the runner.
struct GuardRoomChoice
{
    int32_t mSquaredDistance;
    Tile* mTile;
};

//! \brief Orders the guard room tiles from the nearest, then by the smaller x, then by the smaller y.
bool nearerGuardRoom(const GuardRoomChoice& first, const GuardRoomChoice& second)
{
    if(first.mSquaredDistance != second.mSquaredDistance)
        return first.mSquaredDistance < second.mSquaredDistance;
    if(first.mTile->getX() != second.mTile->getX())
        return first.mTile->getX() < second.mTile->getX();
    return first.mTile->getY() < second.mTile->getY();
}

//! \brief Joins the names with commas for the log.
std::string joinNames(const std::vector<std::string>& names)
{
    std::string text;
    for(const std::string& name : names)
    {
        if(!text.empty())
            text += ",";
        text += name;
    }
    return text;
}
}

//! \brief Creates an empty keeper group of no seat that faces +x and neither retreats nor waits for a retreat, without
//! alarm, without a chosen leader and of no hero wave.
CombatGroup::CombatGroup() :
    mId(0),
    mIsRaid(false),
    mSeatId(0),
    mRaidGroupId(0),
    mFacingX(1.0),
    mFacingY(0.0),
    mLastLeaderX(-1),
    mLastLeaderY(-1),
    mRetreating(false),
    mRetreatX(0),
    mRetreatY(0),
    mRetreatSeconds(0.0),
    mRetreatCooldown(0.0),
    mAlarm(GroupAlarm::none),
    mGatherX(0),
    mGatherY(0),
    mSearchX(0),
    mSearchY(0),
    mAlarmSeconds(0.0),
    mAlarmQuietSeconds(0.0),
    mWaveId(0)
{
}

//! \brief Creates an empty manager for the map; the first group and the first hero wave get the id 1.
CombatGroupManager::CombatGroupManager(GameMap& gameMap) :
    mGameMap(gameMap),
    mNextGroupId(1),
    mNextWaveId(1)
{
}

//! \brief Forgets the raid registry, the groups, the modes, the alarm runners, the detached raid members, the
//! registered hero waves and the transient state.
void CombatGroupManager::clear()
{
    mRaidMembers.clear();
    mRaidLeaders.clear();
    mGroups.clear();
    mNextGroupId = 1;
    mManualSeats.clear();
    mAlarmRunners.clear();
    mAlarmCooldowns.clear();
    mMemberGroup.clear();
    mPlaces.clear();
    mMembersInFight.clear();
    mTemplateFailures.clear();
    mDetachedRaidMembers.clear();
    mWaveOf.clear();
    mNextWaveId = 1;
}

//! \brief Adds or changes the entry of a raid member; a raid group id of 0 is refused.
void CombatGroupManager::registerRaidMember(const std::string& creatureName, uint32_t raidGroupId,
    const std::string& templateName)
{
    if(creatureName.empty() || (raidGroupId == 0))
    {
        OD_LOG_ERR("Invalid raid member name=" + creatureName + ", raidGroup=" + std::to_string(raidGroupId));
        return;
    }

    RaidMemberEntry& entry = mRaidMembers[creatureName];
    entry.mRaidGroupId = raidGroupId;
    entry.mTemplate = templateName;
    mTemplateFailures.erase(creatureName);
    OD_LOG_INF("Raid member registered name=" + creatureName + ", raidGroup=" + std::to_string(raidGroupId)
        + ", template=" + nameOrDash(templateName));
}

//! \brief Sets (or with an empty name removes) the named leader of a raid group.
void CombatGroupManager::setRaidLeader(uint32_t raidGroupId, const std::string& leaderName)
{
    if(raidGroupId == 0)
    {
        OD_LOG_ERR("Invalid raid group 0 for the leader " + leaderName);
        return;
    }

    if(leaderName.empty())
        mRaidLeaders.erase(raidGroupId);
    else
        mRaidLeaders[raidGroupId] = leaderName;

    OD_LOG_INF("Raid leader of raid group " + std::to_string(raidGroupId) + " is " + nameOrDash(leaderName));
}

//! \brief Adds the raid member to the detached members or removes it from them.
void CombatGroupManager::setRaidMemberDetached(const std::string& creatureName, bool detached)
{
    if(detached)
        mDetachedRaidMembers.insert(creatureName);
    else
        mDetachedRaidMembers.erase(creatureName);
}

//! \brief Looks the creature up in the detached raid members.
bool CombatGroupManager::isRaidMemberDetached(const std::string& creatureName) const
{
    return mDetachedRaidMembers.count(creatureName) > 0;
}

//! \brief Looks the creature up in the raid registry.
bool CombatGroupManager::isRaidMember(const std::string& creatureName) const
{
    return mRaidMembers.find(creatureName) != mRaidMembers.end();
}

//! \brief Returns the registered raid group of the creature or 0.
uint32_t CombatGroupManager::getRaidGroupId(const std::string& creatureName) const
{
    std::map<std::string, RaidMemberEntry>::const_iterator it = mRaidMembers.find(creatureName);
    if(it == mRaidMembers.end())
        return 0;

    return it->second.mRaidGroupId;
}

//! \brief Returns the named leader of the raid group or an empty name.
std::string CombatGroupManager::getRaidLeaderName(uint32_t raidGroupId) const
{
    std::map<uint32_t, std::string>::const_iterator it = mRaidLeaders.find(raidGroupId);
    if(it == mRaidLeaders.end())
        return std::string();

    return it->second;
}

//! \brief True when the registry gives the creature a fixed template.
bool CombatGroupManager::hasFixedSkillTemplate(const std::string& creatureName) const
{
    std::map<std::string, RaidMemberEntry>::const_iterator it = mRaidMembers.find(creatureName);
    return (it != mRaidMembers.end()) && !it->second.mTemplate.empty();
}

//! \brief Gives the creatures the next wave id; an empty list registers nothing.
void CombatGroupManager::registerWave(const std::vector<std::string>& creatureNames)
{
    if(creatureNames.empty())
        return;

    const uint32_t waveId = mNextWaveId++;
    for(const std::string& name : creatureNames)
        mWaveOf[name] = waveId;
    OD_LOG_INF("Hero wave " + std::to_string(waveId) + " registered: " + joinNames(creatureNames));
}

//! \brief Finds the group of a member through the member index.
const CombatGroup* CombatGroupManager::getGroupOf(const std::string& creatureName) const
{
    std::map<std::string, uint32_t>::const_iterator it = mMemberGroup.find(creatureName);
    if(it == mMemberGroup.end())
        return nullptr;

    for(const CombatGroup& group : mGroups)
    {
        if(group.mId == it->second)
            return &group;
    }
    return nullptr;
}

//! \brief True when the member index knows the creature.
bool CombatGroupManager::isGroupMember(const std::string& creatureName) const
{
    return mMemberGroup.find(creatureName) != mMemberGroup.end();
}

//! \brief True when the member index knows the creature and its group is gathered.
bool CombatGroupManager::isInGatheredGroup(const std::string& creatureName) const
{
    const CombatGroup* group = getGroupOf(creatureName);
    return (group != nullptr) && isGathered(*group);
}

//! \brief Raid, hero and neutral groups always; a keeper's group during an alarm or a possession.
bool CombatGroupManager::isGathered(const CombatGroup& group) const
{
    if(!isKeeperGroup(group))
        return true;

    return (group.mAlarm != GroupAlarm::none) || !group.mPossessed.empty();
}

//! \brief No raid group and a keeper's seat.
bool CombatGroupManager::isKeeperGroup(const CombatGroup& group) const
{
    return !group.mIsRaid && isKeeperSeat(mGameMap.getSeatById(group.mSeatId));
}

//! \brief True without raid registry, groups, manual seats and alarm runners.
bool CombatGroupManager::isEmpty() const
{
    return mRaidMembers.empty() && mRaidLeaders.empty() && mGroups.empty() && mManualSeats.empty() &&
        mAlarmRunners.empty();
}

//! \brief Finds a group by its id.
CombatGroup* CombatGroupManager::findGroup(uint32_t groupId)
{
    for(CombatGroup& group : mGroups)
    {
        if(group.mId == groupId)
            return &group;
    }
    return nullptr;
}

//! \brief Appends a new group and gives it the next id.
size_t CombatGroupManager::addGroup(int32_t seatId, bool isRaid, uint32_t raidGroupId, uint32_t waveId)
{
    CombatGroup group;
    group.mId = mNextGroupId++;
    group.mIsRaid = isRaid;
    group.mSeatId = seatId;
    group.mRaidGroupId = raidGroupId;
    group.mWaveId = waveId;
    mGroups.push_back(group);
    OD_LOG_INF("Combat group " + std::to_string(group.mId) + " forms, seat=" + std::to_string(seatId)
        + (isRaid ? ", raidGroup=" + std::to_string(raidGroupId) : std::string())
        + ((waveId != 0) ? ", wave=" + std::to_string(waveId) : std::string()));
    return mGroups.size() - 1;
}

//! \brief Indexes every member by its group.
void CombatGroupManager::rebuildMemberIndex()
{
    mMemberGroup.clear();
    for(const CombatGroup& group : mGroups)
    {
        for(const std::string& member : group.mMembers)
            mMemberGroup[member] = group.mId;
    }
}

//! \brief Maps the skill group of the creature type to its role with the role lists of the config; the template the
//! creature follows does not change the role.
CombatGroupRules::Role CombatGroupManager::getRole(const Creature& creature) const
{
    const CreatureDefinition* definition = creature.getDefinition();
    if(definition == nullptr)
        return CombatGroupRules::Role::melee;

    // Before the first update the lists are not read yet: they are read from the config (every creature needs its role
    // for the switch share of its aggro)
    if(mRoleSettings.mTankSkillGroups.empty() && mRoleSettings.mHealerSkillGroups.empty() &&
       mRoleSettings.mSupporterSkillGroups.empty() && mRoleSettings.mRangedSkillGroups.empty())
        return CombatGroupRules::roleOf(readRoleSettings(), definition->getSkillGroup());

    return CombatGroupRules::roleOf(mRoleSettings, definition->getSkillGroup());
}

//! \brief Reads GroupTankSkillGroups, GroupHealerSkillGroups, GroupSupporterSkillGroups and GroupRangedSkillGroups.
CombatGroupRules::RoleSettings CombatGroupManager::readRoleSettings()
{
    ConfigManager& config = ConfigManager::getSingleton();
    CombatGroupRules::RoleSettings settings;
    settings.mTankSkillGroups = config.getGroupCombatConfigWords("GroupTankSkillGroups");
    settings.mHealerSkillGroups = config.getGroupCombatConfigWords("GroupHealerSkillGroups");
    settings.mSupporterSkillGroups = config.getGroupCombatConfigWords("GroupSupporterSkillGroups");
    settings.mRangedSkillGroups = config.getGroupCombatConfigWords("GroupRangedSkillGroups");
    return settings;
}

//! \brief Keeper seats: every seat except the neutral seat and the hero seats.
bool CombatGroupManager::isKeeperSeat(const Seat* seat)
{
    if(seat == nullptr)
        return false;

    return !seat->isRogueSeat() && (seat->getFaction() != "Hero");
}

//! \brief Neither a worker nor the Shadow Lord (a lone fighter who joins no group, K-D18).
bool CombatGroupManager::isGroupFighter(const Creature& creature)
{
    if(creature.getDefinition() == nullptr)
        return false;

    return !creature.getDefinition()->isWorker() && !creature.getDefinition()->isChampion();
}

//! \brief A raid member takes part while it lives on the map, is not imprisoned and was not won over by a keeper. A
//! worker and the Shadow Lord are never group members.
bool CombatGroupManager::isActiveRaidMember(const Creature& creature)
{
    if(!isGroupFighter(creature))
        return false;

    return creature.isAlive() && creature.getIsOnMap() && !creature.isInPrison() &&
        (creature.getSeat() != nullptr) && !isKeeperSeat(creature.getSeat());
}

//! \brief A keeper's fighter stays in its group while it lives, is not imprisoned, still belongs to the seat of the
//! group and is no raid member. The group is permanent (G1): a creature in the hand or possessed stays a member.
bool CombatGroupManager::canStayInKeeperGroup(const Creature& creature, int32_t seatId) const
{
    if(!creature.isAlive() || creature.isInPrison() || !isGroupFighter(creature))
        return false;

    if((creature.getSeat() == nullptr) || (creature.getSeat()->getId() != seatId))
        return false;

    return !isRaidMember(creature.getName());
}

//! \brief A hero or neutral fighter stays in its group while it lives on the map, is not imprisoned, still belongs to
//! the (hero or neutral) seat of the group and is no raid member.
bool CombatGroupManager::canStayInOtherGroup(const Creature& creature, int32_t seatId) const
{
    if(!creature.isAlive() || !creature.getIsOnMap() || creature.isInPrison() || !isGroupFighter(creature))
        return false;

    if((creature.getSeat() == nullptr) || (creature.getSeat()->getId() != seatId) || isKeeperSeat(creature.getSeat()))
        return false;

    return !isRaidMember(creature.getName());
}

//! \brief Name, role, level and experience of the creature.
CombatGroupRules::AssignCandidate CombatGroupManager::candidateOf(const Creature& creature) const
{
    CombatGroupRules::AssignCandidate candidate;
    candidate.mName = creature.getName();
    candidate.mRole = getRole(creature);
    candidate.mLevel = creature.getLevel();
    candidate.mExperience = creature.getExp();
    return candidate;
}

//! \brief Calls Creature::setFixedSkillTemplate for every raid member that does not follow its fixed template yet.
void CombatGroupManager::applyFixedTemplates(const std::map<std::string, Creature*>& creatures)
{
    for(std::map<std::string, RaidMemberEntry>::const_iterator it = mRaidMembers.begin(); it != mRaidMembers.end(); ++it)
    {
        if(it->second.mTemplate.empty())
            continue;

        std::map<std::string, Creature*>::const_iterator found = creatures.find(it->first);
        if((found == creatures.end()) || !found->second->isAlive())
            continue;

        Creature* creature = found->second;
        if(creature->getSkillTemplateName() == it->second.mTemplate)
            continue;

        if(mTemplateFailures.count(it->first) > 0)
            continue;

        if(creature->setFixedSkillTemplate(it->second.mTemplate))
        {
            OD_LOG_INF("Raid member " + it->first + " follows the fixed template " + it->second.mTemplate);
            continue;
        }

        mTemplateFailures.insert(it->first);
        OD_LOG_WRN("Raid member " + it->first + " cannot follow the template " + it->second.mTemplate
            + " (not a template of its skill group)");
    }
}

//! \brief Keeps the members that can stay (a raid member while it takes part in its raid group, a keeper's fighter by
//! canStayInKeeperGroup, a hero or neutral creature by canStayInOtherGroup) and ends the empty groups, except the empty
//! groups of a keeper in manual mode (he made them and fills them himself, G5).
void CombatGroupManager::removeLeavers(const std::map<std::string, Creature*>& byName,
    const std::map<uint32_t, std::vector<Creature*> >& raid)
{
    std::vector<CombatGroup>::iterator it = mGroups.begin();
    while(it != mGroups.end())
    {
        CombatGroup& group = *it;
        const bool keeperGroup = isKeeperGroup(group);
        std::map<uint32_t, std::vector<Creature*> >::const_iterator raidIt = raid.find(group.mRaidGroupId);
        std::vector<std::string> kept;
        for(const std::string& member : group.mMembers)
        {
            std::map<std::string, Creature*>::const_iterator found = byName.find(member);
            bool stays = false;
            if(found != byName.end())
            {
                Creature* creature = found->second;
                if(group.mIsRaid)
                {
                    stays = (raidIt != raid.end()) &&
                        (std::find(raidIt->second.begin(), raidIt->second.end(), creature) != raidIt->second.end()) &&
                        (creature->getSeat()->getId() == group.mSeatId);
                }
                else if(keeperGroup)
                    stays = canStayInKeeperGroup(*creature, group.mSeatId);
                else
                    stays = canStayInOtherGroup(*creature, group.mSeatId);
            }

            if(stays)
            {
                kept.push_back(member);
                continue;
            }
            OD_LOG_INF("Creature " + member + " leaves the combat group " + std::to_string(group.mId));
        }
        group.mMembers = kept;
        if(std::find(kept.begin(), kept.end(), group.mChosenLeader) == kept.end())
            group.mChosenLeader.clear();

        if(group.mMembers.empty() && !(keeperGroup && isManualMode(group.mSeatId)))
        {
            OD_LOG_INF("Combat group " + std::to_string(group.mId) + " breaks up");
            it = mGroups.erase(it);
            continue;
        }
        ++it;
    }
    rebuildMemberIndex();
}

//! \brief Assigns every cluster by CombatGroupRules::assignGroups, lets the wanted groups continue the reused groups
//! (CombatGroupRules::matchGroups), creates the groups that continue none (of the hero wave waveId) and ends the reused
//! groups that no wanted group continues.
void CombatGroupManager::assignPool(int32_t seatId, bool isRaid, uint32_t raidGroupId,
    const std::vector<std::vector<Creature*> >& clusters, const std::vector<size_t>& reused, uint32_t waveId)
{
    std::vector<std::vector<std::string> > wanted;
    for(const std::vector<Creature*>& cluster : clusters)
    {
        std::vector<CombatGroupRules::AssignCandidate> candidates;
        for(Creature* creature : cluster)
            candidates.push_back(candidateOf(*creature));

        const std::vector<std::vector<std::string> > groups = CombatGroupRules::assignGroups(candidates);
        wanted.insert(wanted.end(), groups.begin(), groups.end());
    }

    // The ids of the reused groups: indices into mGroups change when a group is added or removed
    std::vector<uint32_t> reusedIds;
    std::vector<std::vector<std::string> > existing;
    for(size_t index : reused)
    {
        reusedIds.push_back(mGroups[index].mId);
        existing.push_back(mGroups[index].mMembers);
    }

    const std::vector<int32_t> match = CombatGroupRules::matchGroups(wanted, existing);
    std::set<uint32_t> continued;
    for(size_t i = 0; i < wanted.size(); ++i)
    {
        std::vector<std::string> members = wanted[i];
        std::sort(members.begin(), members.end());
        CombatGroup* group = nullptr;
        if(match[i] >= 0)
            group = findGroup(reusedIds[static_cast<size_t>(match[i])]);
        if(group == nullptr)
            group = &mGroups[addGroup(seatId, isRaid, raidGroupId, waveId)];

        continued.insert(group->mId);
        if(group->mMembers == members)
            continue;

        group->mMembers = members;
        OD_LOG_INF("Combat group " + std::to_string(group->mId) + " has the members " + joinNames(members));
    }

    for(uint32_t groupId : reusedIds)
    {
        if(continued.count(groupId) > 0)
            continue;

        for(std::vector<CombatGroup>::iterator it = mGroups.begin(); it != mGroups.end(); ++it)
        {
            if(it->mId != groupId)
                continue;

            OD_LOG_INF("Combat group " + std::to_string(groupId) + " breaks up, its members joined other groups");
            mGroups.erase(it);
            break;
        }
    }
    rebuildMemberIndex();
}

//! \brief G10: per raid group, the living members in no group yet and the members of its incomplete groups of five are
//! assigned anew; the complete groups stay as they are. The seat of the raid group is the seat of its named leader,
//! else of its first member.
void CombatGroupManager::updateRaidGroups(const std::map<uint32_t, std::vector<Creature*> >& raid)
{
    for(std::map<uint32_t, std::vector<Creature*> >::const_iterator it = raid.begin(); it != raid.end(); ++it)
    {
        if(it->second.empty())
            continue;

        Creature* first = it->second.front();
        const std::string leaderName = getRaidLeaderName(it->first);
        std::map<std::string, Creature*> byName;
        for(Creature* member : it->second)
        {
            byName[member->getName()] = member;
            if(member->getName() == leaderName)
                first = member;
        }
        const int32_t seatId = first->getSeat()->getId();

        std::vector<Creature*> pool;
        for(Creature* member : it->second)
        {
            if((member->getSeat()->getId() == seatId) && !isGroupMember(member->getName()))
                pool.push_back(member);
        }
        if(pool.empty())
            continue;

        std::vector<size_t> reused;
        for(size_t index = 0; index < mGroups.size(); ++index)
        {
            const CombatGroup& group = mGroups[index];
            if(!group.mIsRaid || (group.mRaidGroupId != it->first) || (group.mSeatId != seatId) ||
               (group.mMembers.size() >= CombatGroupRules::GROUP_SIZE))
                continue;

            reused.push_back(index);
            for(const std::string& member : group.mMembers)
            {
                std::map<std::string, Creature*>::const_iterator found = byName.find(member);
                if(found != byName.end())
                    pool.push_back(found->second);
            }
        }

        OD_LOG_INF("Raid group " + std::to_string(it->first) + " forms groups of five, seat=" + std::to_string(seatId));
        assignPool(seatId, true, it->first, std::vector<std::vector<Creature*> >(1, pool), reused, 0);
    }
}

//! \brief G2-G5: in automatic mode the fighters of every keeper's seat that are not in a gathered group are assigned by
//! CombatGroupRules::assignGroups at every update, so that the groups follow the levels, the arrivals and the deaths
//! (the groups keep their ids where they continue); a gathered group keeps its members until it returns to work. In
//! manual mode nothing changes: new fighters stay unassigned.
void CombatGroupManager::updateKeeperGroups(const std::vector<Creature*>& creatures)
{
    std::map<int32_t, std::vector<Creature*> > fighters;
    for(Creature* creature : creatures)
    {
        if(!isKeeperSeat(creature->getSeat()))
            continue;

        const int32_t seatId = creature->getSeat()->getId();
        if(canStayInKeeperGroup(*creature, seatId))
            fighters[seatId].push_back(creature);
    }

    for(std::map<int32_t, std::vector<Creature*> >::const_iterator it = fighters.begin(); it != fighters.end(); ++it)
    {
        if(isManualMode(it->first))
            continue;

        std::vector<Creature*> pool;
        for(Creature* creature : it->second)
        {
            if(!isInGatheredGroup(creature->getName()))
                pool.push_back(creature);
        }

        std::vector<size_t> reused;
        for(size_t index = 0; index < mGroups.size(); ++index)
        {
            const CombatGroup& group = mGroups[index];
            if((group.mSeatId == it->first) && isKeeperGroup(group) && !isGathered(group))
                reused.push_back(index);
        }
        assignPool(it->first, false, 0, std::vector<std::vector<Creature*> >(1, pool), reused, 0);
    }
}

//! \brief H1: the heroes of a registered hero wave in no group yet and the members of the incomplete groups of the
//! same wave are assigned into groups of five, 1-1-3 as far as the wave allows, without looking at the distance and
//! without other waves. N1: the other heroes and the neutral creatures in no group yet (the neutral creatures and
//! heroes of a level) and the members of the incomplete groups of their seat that belong to no wave are split into
//! clusters of creatures standing near each other (GroupNeutralDistance); every cluster is assigned into groups of five.
//! Nothing changes while no new creature comes. The wave entries of creatures that are grouped, gone, dead or of a
//! keeper's or the neutral seat are dropped.
void CombatGroupManager::updateOtherGroups(const std::vector<Creature*>& creatures)
{
    std::map<int32_t, std::vector<Creature*> > arrivals;
    // The heroes of a registered wave by seat and wave
    std::map<std::pair<int32_t, uint32_t>, std::vector<Creature*> > waves;
    for(Creature* creature : creatures)
    {
        if((creature->getSeat() == nullptr) || isKeeperSeat(creature->getSeat()) || isGroupMember(creature->getName()))
            continue;

        const int32_t seatId = creature->getSeat()->getId();
        if(!canStayInOtherGroup(*creature, seatId) || (creature->getPositionTile() == nullptr))
            continue;

        std::map<std::string, uint32_t>::const_iterator wave = mWaveOf.find(creature->getName());
        if((wave != mWaveOf.end()) && !creature->getSeat()->isRogueSeat())
            waves[std::make_pair(seatId, wave->second)].push_back(creature);
        else
            arrivals[seatId].push_back(creature);
    }

    for(std::map<std::pair<int32_t, uint32_t>, std::vector<Creature*> >::const_iterator it = waves.begin();
        it != waves.end(); ++it)
    {
        const int32_t seatId = it->first.first;
        const uint32_t waveId = it->first.second;
        std::vector<Creature*> pool = it->second;
        std::vector<size_t> reused;
        for(size_t index = 0; index < mGroups.size(); ++index)
        {
            const CombatGroup& group = mGroups[index];
            if(group.mIsRaid || (group.mSeatId != seatId) || (group.mWaveId != waveId) ||
               (group.mMembers.size() >= CombatGroupRules::GROUP_SIZE))
                continue;

            std::vector<Creature*> members;
            if(!collectStandingMembers(group, members))
                continue;

            reused.push_back(index);
            pool.insert(pool.end(), members.begin(), members.end());
        }

        OD_LOG_INF("Hero wave " + std::to_string(waveId) + " forms groups of five, seat=" + std::to_string(seatId));
        assignPool(seatId, false, 0, std::vector<std::vector<Creature*> >(1, pool), reused, waveId);
    }

    const double distance = groupConfig("GroupNeutralDistance");
    for(std::map<int32_t, std::vector<Creature*> >::const_iterator it = arrivals.begin(); it != arrivals.end(); ++it)
    {
        std::vector<Creature*> pool = it->second;
        std::vector<size_t> reused;
        for(size_t index = 0; index < mGroups.size(); ++index)
        {
            const CombatGroup& group = mGroups[index];
            // A group of a hero wave takes no creature from outside its wave (H1)
            if(group.mIsRaid || (group.mSeatId != it->first) || (group.mWaveId != 0) ||
               (group.mMembers.size() >= CombatGroupRules::GROUP_SIZE))
                continue;

            // Only a group whose members all stand on the map is assigned anew
            std::vector<Creature*> members;
            if(!collectStandingMembers(group, members))
                continue;

            reused.push_back(index);
            pool.insert(pool.end(), members.begin(), members.end());
        }

        std::vector<std::pair<double, double> > positions;
        for(Creature* creature : pool)
        {
            Tile* tile = creature->getPositionTile();
            positions.push_back(std::make_pair(static_cast<double>(tile->getX()), static_cast<double>(tile->getY())));
        }
        const std::vector<std::vector<size_t> > indexClusters = CombatGroupRules::clusterByDistance(positions, distance);
        std::vector<std::vector<Creature*> > clusters;
        for(const std::vector<size_t>& indexCluster : indexClusters)
        {
            std::vector<Creature*> cluster;
            for(size_t index : indexCluster)
                cluster.push_back(pool[index]);
            clusters.push_back(cluster);
        }
        assignPool(it->first, false, 0, clusters, reused, 0);
    }

    // The wave entry is only needed until the creature is in a group of its wave
    std::map<std::string, uint32_t>::iterator entry = mWaveOf.begin();
    while(entry != mWaveOf.end())
    {
        Creature* creature = mGameMap.getCreature(entry->first);
        if((creature == nullptr) || !creature->isAlive() || isGroupMember(entry->first) ||
           (creature->getSeat() == nullptr) || isKeeperSeat(creature->getSeat()) || creature->getSeat()->isRogueSeat())
        {
            entry = mWaveOf.erase(entry);
            continue;
        }
        ++entry;
    }
}

//! \brief Fills members with the creatures of the group; false when one of them does not stand on the map.
bool CombatGroupManager::collectStandingMembers(const CombatGroup& group, std::vector<Creature*>& members) const
{
    members.clear();
    for(const std::string& member : group.mMembers)
    {
        Creature* creature = mGameMap.getCreature(member);
        if((creature == nullptr) || (creature->getPositionTile() == nullptr))
            return false;

        members.push_back(creature);
    }
    return true;
}

//! \brief Runs the group rules once per turn (see the header). A detached raid member is left out of its raid group; a
//! raid member that a keeper won over leaves the raid, one turned only for a while (Defector effect) stays registered.
void CombatGroupManager::update()
{
    mRoleSettings = readRoleSettings();

    const std::vector<Creature*>& creatures = mGameMap.getCreatures();
    std::map<std::string, Creature*> byName;
    for(Creature* creature : creatures)
        byName[creature->getName()] = creature;

    applyFixedTemplates(byName);

    // The living raid members by raid group. A member won over by a keeper leaves the raid registry for good; a member
    // that is only turned for a while (a Defector effect, the boss ability Erbstreit) stays registered and comes back
    std::map<uint32_t, std::vector<Creature*> > raid;
    std::vector<std::string> wonOver;
    for(std::map<std::string, RaidMemberEntry>::const_iterator it = mRaidMembers.begin(); it != mRaidMembers.end(); ++it)
    {
        std::map<std::string, Creature*>::const_iterator found = byName.find(it->first);
        if(found == byName.end())
            continue;

        Creature* creature = found->second;
        if(creature->isAlive() && isKeeperSeat(creature->getSeat()) && !creature->isDefector())
        {
            wonOver.push_back(it->first);
            continue;
        }

        // A detached member (a raid leader fleeing to the gate) no longer takes part in its raid group
        if(isActiveRaidMember(*creature) && !isRaidMemberDetached(it->first))
            raid[it->second.mRaidGroupId].push_back(creature);
    }
    for(const std::string& name : wonOver)
    {
        OD_LOG_INF("Raid member " + name + " was won over by a keeper and leaves the raid");
        mRaidMembers.erase(name);
    }

    removeLeavers(byName, raid);

    // A10: the member the keeper possesses leads the formation of its own group, which stays as it is meanwhile
    for(CombatGroup& group : mGroups)
    {
        group.mPossessed.clear();
        for(const std::string& member : group.mMembers)
        {
            std::map<std::string, Creature*>::const_iterator found = byName.find(member);
            if((found != byName.end()) && found->second->isPossessed())
                group.mPossessed = member;
        }
    }

    updateRaidGroups(raid);
    updateKeeperGroups(creatures);
    updateOtherGroups(creatures);
    rebuildMemberIndex();

    updateAlarmRunners(creatures, byName);

    mPlaces.clear();
    mMembersInFight.clear();
    for(CombatGroup& group : mGroups)
        updateGroup(group, byName);
}

//! \brief Leader (G6), facing, alarm (G7), retreat (G9), formation places (G8) and the fight state of one group. Every
//! member chooses its target by its own aggro list; the group faces the enemy its leader attacks. A keeper's group that
//! has not gathered only gets its leader and its fight state: its members do their work. While the keeper possesses a
//! member, that member leads the formation of the group (A10).
void CombatGroupManager::updateGroup(CombatGroup& group, const std::map<std::string, Creature*>& byName)
{
    std::vector<Creature*> present;
    for(const std::string& member : group.mMembers)
    {
        std::map<std::string, Creature*>::const_iterator found = byName.find(member);
        if((found == byName.end()) || !found->second->isAlive() || !found->second->getIsOnMap() ||
           (found->second->getPositionTile() == nullptr))
            continue;

        present.push_back(found->second);
    }
    if(present.empty())
        return;

    // G6: the named raid leader while he lives (in his own group of five), the leader the keeper named in manual
    // mode, else the highest level, then the most experience
    std::vector<CombatGroupRules::LeaderCandidate> candidates;
    for(Creature* member : present)
    {
        CombatGroupRules::LeaderCandidate candidate;
        candidate.mName = member->getName();
        candidate.mLevel = member->getLevel();
        candidate.mExperience = member->getExp();
        candidates.push_back(candidate);
    }
    std::string namedLeader;
    if(group.mIsRaid)
        namedLeader = getRaidLeaderName(group.mRaidGroupId);
    else if(isKeeperGroup(group) && isManualMode(group.mSeatId))
        namedLeader = group.mChosenLeader;
    const int32_t leaderIndex = CombatGroupRules::chooseLeader(candidates, namedLeader);
    if(leaderIndex < 0)
        return;

    Creature* leader = present[static_cast<size_t>(leaderIndex)];
    if(group.mLeader != leader->getName())
    {
        OD_LOG_INF("Combat group " + std::to_string(group.mId) + " is led by " + leader->getName()
            + (group.mLeader.empty() ? std::string() : " after " + group.mLeader));
        group.mLeader = leader->getName();
    }

    // A10: the possessed member leads the formation; the keeper chooses its way and its targets
    Creature* possessed = nullptr;
    for(Creature* member : present)
    {
        if(member->getName() == group.mPossessed)
            possessed = member;
    }
    if(possessed != nullptr)
        leader = possessed;
    Tile* leaderTile = leader->getPositionTile();

    // The enemies the leader sees, else those a member sees
    std::vector<Creature*> enemies = visibleEnemyCreatures(*leader);
    for(size_t i = 0; enemies.empty() && (i < present.size()); ++i)
        enemies = visibleEnemyCreatures(*present[i]);

    // While an enemy is in sight the fight of the group goes on: the aggro lists of its members stay
    if(!enemies.empty())
    {
        for(Creature* member : present)
            mMembersInFight.insert(member->getName());
    }

    // The enemy the leader attacks by his own aggro list, when it is in sight
    double enemyX = 0.0;
    double enemyY = 0.0;
    Creature* targetCreature = nullptr;
    for(Creature* enemy : enemies)
    {
        Tile* enemyTile = enemy->getPositionTile();
        enemyX += static_cast<double>(enemyTile->getX());
        enemyY += static_cast<double>(enemyTile->getY());
        if(enemy->getName() == leader->getAggroTargetName())
            targetCreature = enemy;
    }
    if(!enemies.empty())
    {
        enemyX /= static_cast<double>(enemies.size());
        enemyY /= static_cast<double>(enemies.size());
    }

    const std::string target = (targetCreature != nullptr) ? targetCreature->getName() : std::string();
    if(target != group.mTarget)
    {
        OD_LOG_INF("Combat group " + std::to_string(group.mId) + " faces " + nameOrDash(target));
        group.mTarget = target;
    }

    // A keeper's group without alarm and possession: its members do their work, nothing to move
    if(!isGathered(group))
    {
        group.mRetreating = false;
        group.mLastLeaderX = -1;
        group.mLastLeaderY = -1;
        return;
    }

    // The group faces the enemy its leader attacks, else the enemies in sight, else the way its leader walks
    double facingX = 0.0;
    double facingY = 0.0;
    if(targetCreature != nullptr)
    {
        Tile* targetTile = targetCreature->getPositionTile();
        facingX = static_cast<double>(targetTile->getX() - leaderTile->getX());
        facingY = static_cast<double>(targetTile->getY() - leaderTile->getY());
    }
    else if(!enemies.empty())
    {
        facingX = enemyX - static_cast<double>(leaderTile->getX());
        facingY = enemyY - static_cast<double>(leaderTile->getY());
    }
    else if(group.mLastLeaderX >= 0)
    {
        facingX = static_cast<double>(leaderTile->getX() - group.mLastLeaderX);
        facingY = static_cast<double>(leaderTile->getY() - group.mLastLeaderY);
    }
    if((facingX != 0.0) || (facingY != 0.0))
    {
        group.mFacingX = facingX;
        group.mFacingY = facingY;
    }
    group.mLastLeaderX = leaderTile->getX();
    group.mLastLeaderY = leaderTile->getY();

    // G7: the alarm of a keeper's group goes on; while the keeper possesses a member the group follows it instead
    if(isKeeperGroup(group) && (group.mAlarm != GroupAlarm::none) && (possessed == nullptr))
        updateAlarm(group, *leader, present, !enemies.empty());
    const bool gatheringAfterAlarm = (group.mAlarm == GroupAlarm::gathering) && (possessed == nullptr);

    // G7 (raid plan): the leader decides the retreat from the hit points of the group; a group that gathers after an
    // alarm or follows a possessed member does not retreat
    double groupHp = 0.0;
    double groupMaxHp = 0.0;
    double groupX = 0.0;
    double groupY = 0.0;
    for(Creature* member : present)
    {
        groupHp += member->getHP();
        groupMaxHp += member->getMaxHp();
        groupX += static_cast<double>(member->getPositionTile()->getX());
        groupY += static_cast<double>(member->getPositionTile()->getY());
    }
    groupX /= static_cast<double>(present.size());
    groupY /= static_cast<double>(present.size());

    if(gatheringAfterAlarm || (possessed != nullptr))
    {
        group.mRetreating = false;
    }
    else if(group.mRetreating)
    {
        group.mRetreatSeconds += secondsPerTurn();
        Tile* gathering = mGameMap.getTile(group.mRetreatX, group.mRetreatY);
        uint32_t arrived = 0;
        for(Creature* member : present)
        {
            if((gathering != nullptr) && isAtGatheringTile(*member, *gathering))
                ++arrived;
        }
        if((gathering == nullptr) || CombatGroupRules::retreatFinished(arrived, static_cast<uint32_t>(present.size()),
            group.mRetreatSeconds, groupConfig("GroupRetreatMaxSeconds")))
        {
            group.mRetreating = false;
            group.mRetreatSeconds = 0.0;
            group.mRetreatCooldown = groupConfig("GroupRetreatCooldownSeconds");
            OD_LOG_INF("Combat group " + std::to_string(group.mId) + " gathered again after its retreat");
        }
    }
    else if(group.mRetreatCooldown > 0.0)
    {
        group.mRetreatCooldown = std::max(0.0, group.mRetreatCooldown - secondsPerTurn());
    }
    else if(CombatGroupRules::shouldRetreat(groupHp, groupMaxHp, !enemies.empty(), groupConfig("GroupRetreatHealthShare")))
    {
        int32_t retreatX = 0;
        int32_t retreatY = 0;
        // A raid group retreats towards the Moreya gate (Q20.3); every other group behind a door or to an own room
        const bool found = (group.mIsRaid && mGameMap.getRaid().hasRaid()) ?
            findRaidRetreatTile(*leader, retreatX, retreatY) :
            findRetreatTile(group, *leader, groupX, groupY, enemyX, enemyY, retreatX, retreatY);
        if(found)
        {
            group.mRetreating = true;
            group.mRetreatX = retreatX;
            group.mRetreatY = retreatY;
            group.mRetreatSeconds = 0.0;
            group.mTarget.clear();
            OD_LOG_INF("Combat group " + std::to_string(group.mId) + " retreats to " + std::to_string(retreatX) + ","
                + std::to_string(retreatY));
        }
        else
        {
            // Without a door and an own room the group stays; the search waits for the cooldown
            group.mRetreatCooldown = groupConfig("GroupRetreatCooldownSeconds");
            OD_LOG_INF("Combat group " + std::to_string(group.mId) + " finds no place to retreat to");
        }
    }

    // G7: while the group gathers after an alarm every member walks to the gathering tile
    if(gatheringAfterAlarm)
    {
        Tile* gatheringTile = findStandingTile(static_cast<double>(group.mGatherX), static_cast<double>(group.mGatherY));
        if(gatheringTile == nullptr)
            gatheringTile = leaderTile;
        for(Creature* member : present)
            mPlaces[member->getName()] = std::make_pair(gatheringTile->getX(), gatheringTile->getY());
        return;
    }

    // G6 (raid plan): the places of the formation behind the leader
    if(!group.mRetreating)
    {
        std::vector<CombatGroupRules::FormationMember> formationMembers;
        for(Creature* member : present)
        {
            if(member == leader)
                continue;

            CombatGroupRules::FormationMember formationMember;
            formationMember.mName = member->getName();
            formationMember.mRole = getRole(*member);
            formationMembers.push_back(formationMember);
        }

        const double rowWidth = groupConfig("GroupFormationRowWidth");
        const double spacing = groupConfig("GroupFormationRowSpacing");
        const std::vector<CombatGroupRules::FormationPlace> places = CombatGroupRules::formationPlaces(formationMembers,
            static_cast<uint32_t>(std::max(1.0, rowWidth)));
        for(const CombatGroupRules::FormationPlace& place : places)
        {
            double x = 0.0;
            double y = 0.0;
            CombatGroupRules::placePosition(static_cast<double>(leaderTile->getX()),
                static_cast<double>(leaderTile->getY()), group.mFacingX, group.mFacingY, place, spacing, x, y);
            Tile* placeTile = findStandingTile(x, y);
            if(placeTile == nullptr)
                placeTile = leaderTile;

            mPlaces[place.mName] = std::make_pair(placeTile->getX(), placeTile->getY());
        }
    }
}

//! \brief G7: a gathering group sets out when every present member arrived at the gathering tile or after
//! GroupAlarmGatherMaxSeconds (a place its leader cannot reach is searched where he stands); a searching group returns
//! to work once its leader reached the place of the alarm and no member has seen an enemy for AggroFightEndSeconds.
void CombatGroupManager::updateAlarm(CombatGroup& group, Creature& leader, const std::vector<Creature*>& present,
    bool enemyInSight)
{
    group.mAlarmSeconds += secondsPerTurn();
    Tile* leaderTile = leader.getPositionTile();
    if(group.mAlarm == GroupAlarm::gathering)
    {
        Tile* gathering = mGameMap.getTile(group.mGatherX, group.mGatherY);
        uint32_t arrived = 0;
        for(Creature* member : present)
        {
            if((gathering != nullptr) && isAtGatheringTile(*member, *gathering))
                ++arrived;
        }
        if((gathering != nullptr) && !CombatGroupRules::retreatFinished(arrived, static_cast<uint32_t>(present.size()),
            group.mAlarmSeconds, groupConfig("GroupAlarmGatherMaxSeconds")))
            return;

        Tile* search = mGameMap.getTile(group.mSearchX, group.mSearchY);
        if((search == nullptr) || !mGameMap.pathExists(&leader, leaderTile, search))
        {
            group.mSearchX = leaderTile->getX();
            group.mSearchY = leaderTile->getY();
        }
        group.mAlarm = GroupAlarm::searching;
        group.mAlarmSeconds = 0.0;
        group.mAlarmQuietSeconds = 0.0;
        OD_LOG_INF("Combat group " + std::to_string(group.mId) + " gathered after the alarm and searches the enemy at "
            + std::to_string(group.mSearchX) + "," + std::to_string(group.mSearchY));
        return;
    }

    group.mAlarmQuietSeconds = enemyInSight ? 0.0 : (group.mAlarmQuietSeconds + secondsPerTurn());
    Tile* search = mGameMap.getTile(group.mSearchX, group.mSearchY);
    const bool arrived = (search == nullptr) || isAtGatheringTile(leader, *search);
    if(!CombatGroupRules::alarmSearchEnded(arrived, group.mAlarmQuietSeconds, groupConfig("AggroFightEndSeconds")))
        return;

    group.mAlarm = GroupAlarm::none;
    group.mAlarmSeconds = 0.0;
    group.mAlarmQuietSeconds = 0.0;
    OD_LOG_INF("Combat group " + std::to_string(group.mId) + " found no enemy any more and returns to work");
}


//! \brief Tries the gathering tiles behind the own doors (nearest to the group first), then the own rooms; only tiles
//! away from the enemy that the leader can reach count.
bool CombatGroupManager::findRetreatTile(const CombatGroup& group, Creature& leader, double groupX, double groupY,
    double enemyX, double enemyY, int32_t& x, int32_t& y) const
{
    Tile* leaderTile = leader.getPositionTile();
    if(leaderTile == nullptr)
        return false;

    const int32_t groupToEnemy = squaredDistance(groupX, groupY, enemyX, enemyY);

    // Behind a door: the neighbour tile of a door tile that lies furthest from the enemy
    std::vector<CombatGroupRules::RetreatOption> doorOptions;
    for(Trap* trap : mGameMap.getTraps())
    {
        if(!trap->isDoor() || (trap->getSeat() == nullptr) || (trap->getSeat()->getId() != group.mSeatId))
            continue;

        const std::vector<Tile*> doorTiles = trap->getCoveredTiles();
        for(Tile* doorTile : doorTiles)
        {
            Tile* behind = nullptr;
            int32_t behindDistance = -1;
            for(Tile* neighbor : doorTile->getAllNeighbors())
            {
                if(neighbor->isFullTile() || (neighbor->getCoveringTrap() == trap))
                    continue;

                const int32_t distance = squaredDistance(static_cast<double>(neighbor->getX()),
                    static_cast<double>(neighbor->getY()), enemyX, enemyY);
                if(distance > behindDistance)
                {
                    behind = neighbor;
                    behindDistance = distance;
                }
            }
            if(behind == nullptr)
                continue;

            CombatGroupRules::RetreatOption option;
            option.mX = behind->getX();
            option.mY = behind->getY();
            option.mSquaredDistanceToGroup = squaredDistance(static_cast<double>(option.mX),
                static_cast<double>(option.mY), groupX, groupY);
            option.mSquaredDistanceToEnemy = behindDistance;
            doorOptions.push_back(option);
        }
    }

    const std::vector<size_t> doorOrder = CombatGroupRules::orderRetreatOptions(doorOptions, groupToEnemy);
    for(size_t index : doorOrder)
    {
        Tile* tile = mGameMap.getTile(doorOptions[index].mX, doorOptions[index].mY);
        if((tile != nullptr) && mGameMap.pathExists(&leader, leaderTile, tile))
        {
            x = doorOptions[index].mX;
            y = doorOptions[index].mY;
            return true;
        }
    }

    // Fallback: the nearest own room away from the enemy
    std::vector<CombatGroupRules::RetreatOption> roomOptions;
    for(Room* room : mGameMap.getRooms())
    {
        if((room->getSeat() == nullptr) || (room->getSeat()->getId() != group.mSeatId) || (room->numCoveredTiles() == 0))
            continue;

        Tile* roomTile = room->getCentralTile();
        if((roomTile == nullptr) || roomTile->isFullTile())
            roomTile = room->getCoveredTile(0);
        if(roomTile == nullptr)
            continue;

        CombatGroupRules::RetreatOption option;
        option.mX = roomTile->getX();
        option.mY = roomTile->getY();
        option.mSquaredDistanceToGroup = squaredDistance(static_cast<double>(option.mX), static_cast<double>(option.mY),
            groupX, groupY);
        option.mSquaredDistanceToEnemy = squaredDistance(static_cast<double>(option.mX), static_cast<double>(option.mY),
            enemyX, enemyY);
        roomOptions.push_back(option);
    }

    const std::vector<size_t> roomOrder = CombatGroupRules::orderRetreatOptions(roomOptions, groupToEnemy);
    for(size_t index : roomOrder)
    {
        Tile* tile = mGameMap.getTile(roomOptions[index].mX, roomOptions[index].mY);
        if((tile != nullptr) && mGameMap.pathExists(&leader, leaderTile, tile))
        {
            x = roomOptions[index].mX;
            y = roomOptions[index].mY;
            return true;
        }
    }

    return false;
}

//! \brief The gathering tile of a raid group's retreat: the gate tile, or a tile next to it that is no wall; only
//! when the leader can reach it.
bool CombatGroupManager::findRaidRetreatTile(Creature& leader, int32_t& x, int32_t& y) const
{
    Tile* leaderTile = leader.getPositionTile();
    Tile* gateTile = mGameMap.getRaid().getGateTile();
    if((leaderTile == nullptr) || (gateTile == nullptr))
        return false;

    Tile* gathering = findStandingTile(static_cast<double>(gateTile->getX()), static_cast<double>(gateTile->getY()));
    if((gathering == nullptr) || !mGameMap.pathExists(&leader, leaderTile, gathering))
        return false;

    x = gathering->getX();
    y = gathering->getY();
    return true;
}

//! \brief The tile under the position when it is no wall, else a neighbour that is no wall.
Tile* CombatGroupManager::findStandingTile(double x, double y) const
{
    Tile* tile = mGameMap.getTile(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
    if(tile == nullptr)
        return nullptr;

    if(!tile->isFullTile())
        return tile;

    for(Tile* neighbor : tile->getAllNeighbors())
    {
        if(!neighbor->isFullTile())
            return neighbor;
    }
    return nullptr;
}

//! \brief True while the creature is a member of a group with an enemy in sight.
bool CombatGroupManager::isInFight(const std::string& creatureName) const
{
    return mMembersInFight.find(creatureName) != mMembersInFight.end();
}

//! \brief True for every member of a group whose possessed member is another creature.
bool CombatGroupManager::followsPossessed(const Creature& creature) const
{
    const CombatGroup* group = getGroupOf(creature.getName());
    return (group != nullptr) && !group->mPossessed.empty() && (group->mPossessed != creature.getName());
}

//! \brief Looks the creature up among the alarm runners.
bool CombatGroupManager::isAlarmRunner(const std::string& creatureName) const
{
    for(std::map<int32_t, AlarmRunner>::const_iterator it = mAlarmRunners.begin(); it != mAlarmRunners.end(); ++it)
    {
        if(it->second.mName == creatureName)
            return true;
    }
    return false;
}

//! \brief True while the group of the creature retreats.
bool CombatGroupManager::isRetreating(const Creature& creature) const
{
    const CombatGroup* group = getGroupOf(creature.getName());
    return (group != nullptr) && group->mRetreating;
}

//! \brief Every member of a gathered group that does not retreat keeps its place, except the possessed member and the
//! leader of a raid group, of heroes or of neutral creatures. While the keeper possesses a member every other member
//! follows it; the leader of a keeper's group keeps the formation too (he gathers with it and walks to the place of the
//! alarm).
bool CombatGroupManager::shouldKeepFormation(const Creature& creature) const
{
    const CombatGroup* group = getGroupOf(creature.getName());
    if((group == nullptr) || group->mRetreating || !isGathered(*group))
        return false;

    if(group->mPossessed == creature.getName())
        return false;

    if(!group->mPossessed.empty() || isKeeperGroup(*group))
        return true;

    return group->mLeader != creature.getName();
}

//! \brief The tile of the place computed at the last update (the gathering tile while a keeper's group gathers after
//! an alarm), nullptr for the leader.
Tile* CombatGroupManager::getFormationTile(const Creature& creature) const
{
    std::map<std::string, std::pair<int32_t, int32_t> >::const_iterator it = mPlaces.find(creature.getName());
    if(it == mPlaces.end())
        return nullptr;

    return mGameMap.getTile(it->second.first, it->second.second);
}

//! \brief The place of the alarm for the leader of a keeper's group that searches the enemy and follows no possessed
//! member.
Tile* CombatGroupManager::getLeaderDestination(const Creature& creature) const
{
    const CombatGroup* group = getGroupOf(creature.getName());
    if((group == nullptr) || (group->mLeader != creature.getName()) || !isKeeperGroup(*group) ||
       (group->mAlarm != GroupAlarm::searching) || !group->mPossessed.empty() || group->mRetreating)
        return nullptr;

    return mGameMap.getTile(group->mSearchX, group->mSearchY);
}

//! \brief The guard room of an alarm runner, else the gathering tile of the retreat of the creature's group.
Tile* CombatGroupManager::getRetreatTile(const Creature& creature) const
{
    for(std::map<int32_t, AlarmRunner>::const_iterator it = mAlarmRunners.begin(); it != mAlarmRunners.end(); ++it)
    {
        if(it->second.mName == creature.getName())
            return mGameMap.getTile(it->second.mRoomX, it->second.mRoomY);
    }

    const CombatGroup* group = getGroupOf(creature.getName());
    if((group == nullptr) || !group->mRetreating)
        return nullptr;

    return mGameMap.getTile(group->mRetreatX, group->mRetreatY);
}

//! \brief Compares the distance to the place with GroupFormationTolerance.
bool CombatGroupManager::isAtFormationPlace(const Creature& creature, const Tile& place) const
{
    Tile* tile = creature.getPositionTile();
    if(tile == nullptr)
        return false;

    return static_cast<double>(tileDistance(*tile, place)) <= groupConfig("GroupFormationTolerance");
}

//! \brief Compares the distance to the gathering tile with GroupGatherRadius.
bool CombatGroupManager::isAtGatheringTile(const Creature& creature, const Tile& gathering) const
{
    Tile* tile = creature.getPositionTile();
    if(tile == nullptr)
        return false;

    return static_cast<double>(tileDistance(*tile, gathering)) <= groupConfig("GroupGatherRadius");
}

//! \brief G7a, K-D20: a runner that fell, was picked up, possessed or imprisoned stops; a runner that reached its guard
//! room raises the alarm there. A keeper's seat with a guard room and without alarm, runner or alarm cooldown gets a
//! new runner: the first own creature (no Shadow Lord, no raid member) that sees an enemy creature and can reach a
//! guard room of its keeper runs to the nearest one. Meeting an enemy alone alerts no other group.
void CombatGroupManager::updateAlarmRunners(const std::vector<Creature*>& creatures,
    const std::map<std::string, Creature*>& byName)
{
    for(std::map<int32_t, double>::iterator it = mAlarmCooldowns.begin(); it != mAlarmCooldowns.end();)
    {
        it->second -= secondsPerTurn();
        if(it->second <= 0.0)
            it = mAlarmCooldowns.erase(it);
        else
            ++it;
    }

    std::vector<int32_t> ended;
    for(std::map<int32_t, AlarmRunner>::const_iterator it = mAlarmRunners.begin(); it != mAlarmRunners.end(); ++it)
    {
        const AlarmRunner& runner = it->second;
        std::map<std::string, Creature*>::const_iterator found = byName.find(runner.mName);
        Creature* creature = (found != byName.end()) ? found->second : nullptr;
        Tile* room = mGameMap.getTile(runner.mRoomX, runner.mRoomY);
        if((creature == nullptr) || (room == nullptr) || !creature->isAlive() || creature->isKo() ||
           !creature->getIsOnMap() || creature->isInHand() || creature->isPossessed() || creature->isInPrison() ||
           (creature->getSeat() == nullptr) || (creature->getSeat()->getId() != it->first))
        {
            OD_LOG_INF("Alarm runner " + runner.mName + " of seat " + std::to_string(it->first) + " stops running");
            ended.push_back(it->first);
            continue;
        }

        if(!isAtGatheringTile(*creature, *room))
            continue;

        OD_LOG_INF("Alarm runner " + runner.mName + " raises the alarm in the guard room at "
            + std::to_string(runner.mRoomX) + "," + std::to_string(runner.mRoomY));
        ended.push_back(it->first);
        Tile* enemyTile = mGameMap.getTile(runner.mEnemyX, runner.mEnemyY);
        raiseAlarm(it->first, room, (enemyTile != nullptr) ? *enemyTile : *room);
    }
    for(int32_t seatId : ended)
        mAlarmRunners.erase(seatId);

    // The guard rooms of the keepers
    std::map<int32_t, std::vector<Tile*> > guardTiles;
    for(Room* room : mGameMap.getRoomsByType(RoomType::guardRoom))
    {
        if(!isKeeperSeat(room->getSeat()) || (room->numCoveredTiles() == 0))
            continue;

        Tile* tile = room->getCentralTile();
        if((tile == nullptr) || tile->isFullTile())
            tile = room->getCoveredTile(0);
        if(tile != nullptr)
            guardTiles[room->getSeat()->getId()].push_back(tile);
    }
    if(guardTiles.empty())
        return;

    // A seat in an alarm, with a runner or within the cooldown of its last alarm chooses no runner
    std::set<int32_t> busy;
    for(const CombatGroup& group : mGroups)
    {
        if((group.mAlarm != GroupAlarm::none) && isKeeperGroup(group))
            busy.insert(group.mSeatId);
    }
    for(std::map<int32_t, AlarmRunner>::const_iterator it = mAlarmRunners.begin(); it != mAlarmRunners.end(); ++it)
        busy.insert(it->first);
    for(std::map<int32_t, double>::const_iterator it = mAlarmCooldowns.begin(); it != mAlarmCooldowns.end(); ++it)
        busy.insert(it->first);

    for(Creature* creature : creatures)
    {
        if(creature->getSeat() == nullptr)
            continue;

        const int32_t seatId = creature->getSeat()->getId();
        std::map<int32_t, std::vector<Tile*> >::const_iterator rooms = guardTiles.find(seatId);
        if((rooms == guardTiles.end()) || (busy.count(seatId) > 0))
            continue;

        if(!creature->isAlive() || creature->isKo() || !creature->getIsOnMap() || creature->isInHand() ||
           creature->isPossessed() || creature->isInPrison() || (creature->getDefinition() == nullptr) ||
           creature->getDefinition()->isChampion() || isRaidMember(creature->getName()))
            continue;

        Tile* tile = creature->getPositionTile();
        if(tile == nullptr)
            continue;

        const std::vector<Creature*> enemies = visibleEnemyCreatures(*creature);
        if(enemies.empty())
            continue;

        // One try per seat and turn: the path search is costly
        busy.insert(seatId);
        Tile* enemyTile = nullptr;
        int32_t enemyDistance = -1;
        for(Creature* enemy : enemies)
        {
            const int32_t distance = Pathfinding::squaredDistanceTile(*tile, *enemy->getPositionTile());
            if((enemyDistance < 0) || (distance < enemyDistance))
            {
                enemyTile = enemy->getPositionTile();
                enemyDistance = distance;
            }
        }

        std::vector<GuardRoomChoice> choices;
        for(Tile* roomTile : rooms->second)
        {
            GuardRoomChoice choice;
            choice.mSquaredDistance = Pathfinding::squaredDistanceTile(*tile, *roomTile);
            choice.mTile = roomTile;
            choices.push_back(choice);
        }
        std::sort(choices.begin(), choices.end(), nearerGuardRoom);
        for(const GuardRoomChoice& choice : choices)
        {
            if(!mGameMap.pathExists(creature, tile, choice.mTile))
                continue;

            AlarmRunner runner;
            runner.mName = creature->getName();
            runner.mRoomX = choice.mTile->getX();
            runner.mRoomY = choice.mTile->getY();
            runner.mEnemyX = enemyTile->getX();
            runner.mEnemyY = enemyTile->getY();
            mAlarmRunners[seatId] = runner;
            OD_LOG_INF("Creature " + runner.mName + " met an enemy at " + std::to_string(runner.mEnemyX) + ","
                + std::to_string(runner.mEnemyY) + " and runs to the guard room at " + std::to_string(runner.mRoomX)
                + "," + std::to_string(runner.mRoomY));
            break;
        }
    }
}

//! \brief Every keeper's group of the seat with members gathers (G7): a group without alarm at the guard room or at its
//! leader; a group that gathers keeps its gathering tile unless the alarm comes from a guard room; a searching group
//! searches the new place, after a guard room alarm it gathers there first. The cooldown keeps the seat from choosing
//! the next runner at once.
void CombatGroupManager::raiseAlarm(int32_t seatId, const Tile* gatherTile, const Tile& searchTile)
{
    if(!isKeeperSeat(mGameMap.getSeatById(seatId)))
        return;

    OD_LOG_INF("Alarm in the dungeon of seat " + std::to_string(seatId) + ", the enemy is at "
        + std::to_string(searchTile.getX()) + "," + std::to_string(searchTile.getY()));
    mAlarmCooldowns[seatId] = groupConfig("AggroFightEndSeconds");
    Tile* roomTile = (gatherTile != nullptr) ?
        findStandingTile(static_cast<double>(gatherTile->getX()), static_cast<double>(gatherTile->getY())) : nullptr;
    for(CombatGroup& group : mGroups)
    {
        if((group.mSeatId != seatId) || group.mMembers.empty() || !isKeeperGroup(group))
            continue;

        group.mSearchX = searchTile.getX();
        group.mSearchY = searchTile.getY();
        group.mAlarmQuietSeconds = 0.0;
        if((roomTile == nullptr) && (group.mAlarm != GroupAlarm::none))
            continue;

        Tile* gathering = roomTile;
        if(gathering == nullptr)
        {
            // At the leader, else at the first member on the map
            Creature* leader = mGameMap.getCreature(group.mLeader);
            gathering = (leader != nullptr) ? leader->getPositionTile() : nullptr;
            for(size_t i = 0; (gathering == nullptr) && (i < group.mMembers.size()); ++i)
            {
                Creature* member = mGameMap.getCreature(group.mMembers[i]);
                if(member != nullptr)
                    gathering = member->getPositionTile();
            }
        }
        if(gathering == nullptr)
            continue;

        group.mAlarm = GroupAlarm::gathering;
        group.mGatherX = gathering->getX();
        group.mGatherY = gathering->getY();
        group.mAlarmSeconds = 0.0;
        group.mRetreating = false;
        OD_LOG_INF("Combat group " + std::to_string(group.mId) + " gathers at " + std::to_string(group.mGatherX) + ","
            + std::to_string(group.mGatherY));
    }
}

//! \brief Looks the seat up in the manual seats.
bool CombatGroupManager::isManualMode(int32_t seatId) const
{
    return mManualSeats.count(seatId) > 0;
}

//! \brief Only a keeper's seat has a mode; the chosen leaders count only in manual mode and are dropped with it.
bool CombatGroupManager::setManualMode(int32_t seatId, bool manual)
{
    if(!isKeeperSeat(mGameMap.getSeatById(seatId)))
    {
        OD_LOG_WRN("Refused group mode for seat " + std::to_string(seatId) + ": no keeper's seat");
        return false;
    }

    if(manual)
    {
        mManualSeats.insert(seatId);
    }
    else
    {
        mManualSeats.erase(seatId);
        for(CombatGroup& group : mGroups)
        {
            if(group.mSeatId == seatId)
                group.mChosenLeader.clear();
        }
    }
    OD_LOG_INF("The groups of seat " + std::to_string(seatId) + " are set " + (manual ? MODE_MANUAL : MODE_AUTOMATIC));
    return true;
}

//! \brief Moves an own fighter (manual mode) into a group of the seat with a free place or out of its group.
bool CombatGroupManager::moveMember(int32_t seatId, const std::string& creatureName, uint32_t groupId)
{
    if(!isManualMode(seatId))
    {
        OD_LOG_WRN("Refused group move of " + creatureName + ": seat " + std::to_string(seatId) + " is not in manual mode");
        return false;
    }

    Creature* creature = mGameMap.getCreature(creatureName);
    if((creature == nullptr) || !canStayInKeeperGroup(*creature, seatId))
    {
        OD_LOG_WRN("Refused group move of " + creatureName + ": no fighter of seat " + std::to_string(seatId));
        return false;
    }

    CombatGroup* target = nullptr;
    if(groupId != 0)
    {
        target = findGroup(groupId);
        if((target == nullptr) || (target->mSeatId != seatId) || !isKeeperGroup(*target))
        {
            OD_LOG_WRN("Refused group move of " + creatureName + ": no group " + std::to_string(groupId) + " of seat "
                + std::to_string(seatId));
            return false;
        }
        if(std::find(target->mMembers.begin(), target->mMembers.end(), creatureName) != target->mMembers.end())
            return true;

        if(target->mMembers.size() >= CombatGroupRules::GROUP_SIZE)
        {
            OD_LOG_WRN("Refused group move of " + creatureName + ": group " + std::to_string(groupId) + " is full");
            return false;
        }
    }

    for(CombatGroup& group : mGroups)
    {
        std::vector<std::string>::iterator it = std::find(group.mMembers.begin(), group.mMembers.end(), creatureName);
        if(it == group.mMembers.end())
            continue;

        group.mMembers.erase(it);
        if(group.mChosenLeader == creatureName)
            group.mChosenLeader.clear();
    }

    if(target != nullptr)
    {
        target->mMembers.push_back(creatureName);
        std::sort(target->mMembers.begin(), target->mMembers.end());
    }
    rebuildMemberIndex();
    OD_LOG_INF("Creature " + creatureName + " moved to the combat group " + std::to_string(groupId));
    return true;
}

//! \brief Adds an empty group of the seat (manual mode).
uint32_t CombatGroupManager::createGroup(int32_t seatId)
{
    if(!isManualMode(seatId))
    {
        OD_LOG_WRN("Refused new group: seat " + std::to_string(seatId) + " is not in manual mode");
        return 0;
    }

    return mGroups[addGroup(seatId, false, 0, 0)].mId;
}

//! \brief Removes a group of the seat (manual mode); its members become unassigned.
bool CombatGroupManager::removeGroup(int32_t seatId, uint32_t groupId)
{
    if(!isManualMode(seatId))
    {
        OD_LOG_WRN("Refused group removal: seat " + std::to_string(seatId) + " is not in manual mode");
        return false;
    }

    for(std::vector<CombatGroup>::iterator it = mGroups.begin(); it != mGroups.end(); ++it)
    {
        if((it->mId != groupId) || (it->mSeatId != seatId) || !isKeeperGroup(*it))
            continue;

        OD_LOG_INF("Combat group " + std::to_string(groupId) + " removed by its keeper");
        mGroups.erase(it);
        rebuildMemberIndex();
        return true;
    }

    OD_LOG_WRN("Refused group removal: no group " + std::to_string(groupId) + " of seat " + std::to_string(seatId));
    return false;
}

//! \brief Names a member of a group of the seat as its leader (manual mode).
bool CombatGroupManager::setChosenLeader(int32_t seatId, uint32_t groupId, const std::string& creatureName)
{
    CombatGroup* group = findGroup(groupId);
    if(!isManualMode(seatId) || (group == nullptr) || (group->mSeatId != seatId) || !isKeeperGroup(*group) ||
       (std::find(group->mMembers.begin(), group->mMembers.end(), creatureName) == group->mMembers.end()))
    {
        OD_LOG_WRN("Refused leader " + creatureName + " for group " + std::to_string(groupId) + " of seat "
            + std::to_string(seatId));
        return false;
    }

    group->mChosenLeader = creatureName;
    OD_LOG_INF("The keeper names " + creatureName + " leader of the combat group " + std::to_string(groupId));
    return true;
}

//! \brief Name, class, role, level and health of the creature.
CombatGroupMemberView CombatGroupManager::memberView(const Creature& creature) const
{
    CombatGroupMemberView view;
    view.mName = creature.getName();
    if(creature.getDefinition() != nullptr)
        view.mClassName = creature.getDefinition()->getClassName();
    view.mRole = static_cast<uint32_t>(getRole(creature));
    view.mLevel = creature.getLevel();
    view.mHp = creature.getHP();
    view.mMaxHp = creature.getMaxHp();
    return view;
}

//! \brief The mode, the keeper's groups of the seat with their missing places, and its fighters in no group.
CombatGroupsView CombatGroupManager::buildView(const Seat& seat) const
{
    CombatGroupsView view;
    const int32_t seatId = seat.getId();
    view.mManual = isManualMode(seatId);
    if(!isKeeperSeat(&seat))
        return view;

    std::set<std::string> grouped;
    for(const CombatGroup& group : mGroups)
    {
        if((group.mSeatId != seatId) || !isKeeperGroup(group))
            continue;

        CombatGroupView groupView;
        groupView.mId = group.mId;
        groupView.mLeader = group.mLeader;
        groupView.mGathered = isGathered(group);
        std::vector<CombatGroupRules::Role> roles;
        for(const std::string& member : group.mMembers)
        {
            Creature* creature = mGameMap.getCreature(member);
            if(creature == nullptr)
                continue;

            groupView.mMembers.push_back(memberView(*creature));
            roles.push_back(getRole(*creature));
            grouped.insert(member);
        }
        const std::vector<CombatGroupRules::Place> missing = CombatGroupRules::missingPlaces(roles);
        for(CombatGroupRules::Place place : missing)
            groupView.mMissingPlaces.push_back(static_cast<uint32_t>(place));
        view.mGroups.push_back(groupView);
    }

    const std::vector<Creature*> creatures = mGameMap.getCreaturesBySeat(&seat);
    for(Creature* creature : creatures)
    {
        if((grouped.count(creature->getName()) == 0) && canStayInKeeperGroup(*creature, seatId))
            view.mUnassigned.push_back(memberView(*creature));
    }
    return view;
}

//! \brief The line formats of the section, one per kind of line.
std::string CombatGroupManager::getStreamFormat()
{
    return "RaidGroup RaidGroupId LeaderName | RaidMember CreatureName RaidGroupId Template | NextGroupId Id | "
        "Mode SeatId manual|automatic | AlarmRunner SeatId CreatureName RoomX RoomY EnemyX EnemyY | "
        "Group Id IsRaid SeatId RaidGroupId Leader Target FacingX FacingY LastLeaderX LastLeaderY Retreating RetreatX "
        "RetreatY RetreatSeconds RetreatCooldown NbMembers Member... ChosenLeader Alarm GatherX GatherY SearchX SearchY "
        "AlarmSeconds AlarmQuietSeconds WaveId";
}

//! \brief Writes the raid registry, and in a saved game the modes, the alarm runners and the groups, as tab separated
//! lines. A level without raid writes no section; a saved game writes it while there is anything to write. The aggro
//! lists are saved with every creature.
void CombatGroupManager::exportToStream(std::ostream& os, bool isGameSave) const
{
    const bool hasRegistry = !mRaidMembers.empty() || !mRaidLeaders.empty();
    if(!hasRegistry && (!isGameSave || isEmpty()))
        return;

    // The numbers are written with all their digits, so that a saved game continues exactly
    const std::streamsize oldPrecision = os.precision(17);
    os << "\n[CombatGroups]\n";
    os << "# " << getStreamFormat() << "\n";
    for(std::map<uint32_t, std::string>::const_iterator it = mRaidLeaders.begin(); it != mRaidLeaders.end(); ++it)
        os << "RaidGroup\t" << it->first << "\t" << nameOrDash(it->second) << "\n";

    for(std::map<std::string, RaidMemberEntry>::const_iterator it = mRaidMembers.begin(); it != mRaidMembers.end(); ++it)
        os << "RaidMember\t" << it->first << "\t" << it->second.mRaidGroupId << "\t" << nameOrDash(it->second.mTemplate) << "\n";

    if(isGameSave)
    {
        os << "NextGroupId\t" << mNextGroupId << "\n";
        for(int32_t seatId : mManualSeats)
            os << "Mode\t" << seatId << "\t" << MODE_MANUAL << "\n";
        for(std::map<int32_t, AlarmRunner>::const_iterator it = mAlarmRunners.begin(); it != mAlarmRunners.end(); ++it)
        {
            os << "AlarmRunner\t" << it->first << "\t" << it->second.mName << "\t" << it->second.mRoomX << "\t"
                << it->second.mRoomY << "\t" << it->second.mEnemyX << "\t" << it->second.mEnemyY << "\n";
        }
        for(const CombatGroup& group : mGroups)
        {
            os << "Group\t" << group.mId << "\t" << (group.mIsRaid ? 1 : 0) << "\t" << group.mSeatId << "\t"
                << group.mRaidGroupId << "\t" << nameOrDash(group.mLeader) << "\t" << nameOrDash(group.mTarget) << "\t"
                << group.mFacingX << "\t" << group.mFacingY << "\t" << group.mLastLeaderX << "\t" << group.mLastLeaderY
                << "\t" << (group.mRetreating ? 1 : 0) << "\t" << group.mRetreatX << "\t" << group.mRetreatY << "\t"
                << group.mRetreatSeconds << "\t" << group.mRetreatCooldown << "\t" << group.mMembers.size();
            for(const std::string& member : group.mMembers)
                os << "\t" << member;
            // Written after the members, so that a Group line of an older save (without them) still loads
            os << "\t" << nameOrDash(group.mChosenLeader) << "\t" << static_cast<uint32_t>(group.mAlarm) << "\t"
                << group.mGatherX << "\t" << group.mGatherY << "\t" << group.mSearchX << "\t" << group.mSearchY << "\t"
                << group.mAlarmSeconds << "\t" << group.mAlarmQuietSeconds;
            // The hero wave follows the alarm fields, so that a Group line of an older save (without it) still loads
            os << "\t" << group.mWaveId;
            os << "\n";
        }
    }

    os << "[/CombatGroups]\n";
    os.precision(oldPrecision);
}

//! \brief Reads the lines written by exportToStream; an unknown or broken line refuses the section. The Aggro lines of
//! older saves (the aggro of the enemy tanks, replaced by the aggro list of every creature) are read and dropped; a
//! Group line of an older save without the alarm fields gets no chosen leader and no alarm, one without the hero wave
//! belongs to no wave. The next wave id follows the highest wave id of the groups.
bool CombatGroupManager::importFromStream(std::istream& is)
{
    std::string token;
    while(is >> token)
    {
        if(token == "[/CombatGroups]")
        {
            rebuildMemberIndex();
            return true;
        }

        std::string rest;
        std::getline(is, rest);
        std::stringstream line(rest);
        if(token == "RaidGroup")
        {
            uint32_t raidGroupId = 0;
            std::string leader;
            if(!(line >> raidGroupId >> leader) || (raidGroupId == 0))
            {
                OD_LOG_ERR("Invalid RaidGroup line=" + rest);
                return false;
            }
            if(!dashToEmpty(leader).empty())
                mRaidLeaders[raidGroupId] = leader;
            continue;
        }

        if(token == "RaidMember")
        {
            std::string name;
            uint32_t raidGroupId = 0;
            std::string templateName;
            if(!(line >> name >> raidGroupId >> templateName) || (raidGroupId == 0))
            {
                OD_LOG_ERR("Invalid RaidMember line=" + rest);
                return false;
            }
            RaidMemberEntry& entry = mRaidMembers[name];
            entry.mRaidGroupId = raidGroupId;
            entry.mTemplate = dashToEmpty(templateName);
            continue;
        }

        if(token == "NextGroupId")
        {
            uint32_t nextId = 0;
            if(!(line >> nextId))
            {
                OD_LOG_ERR("Invalid NextGroupId line=" + rest);
                return false;
            }
            mNextGroupId = std::max(mNextGroupId, nextId);
            continue;
        }

        if(token == "Mode")
        {
            int32_t seatId = 0;
            std::string mode;
            if(!(line >> seatId >> mode) || ((mode != MODE_MANUAL) && (mode != MODE_AUTOMATIC)))
            {
                OD_LOG_ERR("Invalid Mode line=" + rest);
                return false;
            }
            if(mode == MODE_MANUAL)
                mManualSeats.insert(seatId);
            else
                mManualSeats.erase(seatId);
            continue;
        }

        if(token == "AlarmRunner")
        {
            int32_t seatId = 0;
            AlarmRunner runner;
            if(!(line >> seatId >> runner.mName >> runner.mRoomX >> runner.mRoomY >> runner.mEnemyX >> runner.mEnemyY))
            {
                OD_LOG_ERR("Invalid AlarmRunner line=" + rest);
                return false;
            }
            mAlarmRunners[seatId] = runner;
            continue;
        }

        if(token == "Group")
        {
            CombatGroup group;
            int32_t isRaid = 0;
            int32_t retreating = 0;
            uint32_t nbMembers = 0;
            std::string leader;
            std::string target;
            if(!(line >> group.mId >> isRaid >> group.mSeatId >> group.mRaidGroupId >> leader >> target >> group.mFacingX
                >> group.mFacingY >> group.mLastLeaderX >> group.mLastLeaderY >> retreating >> group.mRetreatX
                >> group.mRetreatY >> group.mRetreatSeconds >> group.mRetreatCooldown >> nbMembers))
            {
                OD_LOG_ERR("Invalid Group line=" + rest);
                return false;
            }
            for(uint32_t i = 0; i < nbMembers; ++i)
            {
                std::string member;
                if(!(line >> member))
                {
                    OD_LOG_ERR("Group line with too few members=" + rest);
                    return false;
                }
                group.mMembers.push_back(member);
            }
            std::string chosenLeader;
            if(line >> chosenLeader)
            {
                uint32_t alarm = 0;
                if(!(line >> alarm >> group.mGatherX >> group.mGatherY >> group.mSearchX >> group.mSearchY
                    >> group.mAlarmSeconds >> group.mAlarmQuietSeconds) ||
                   (alarm > static_cast<uint32_t>(GroupAlarm::searching)))
                {
                    OD_LOG_ERR("Invalid alarm fields of the Group line=" + rest);
                    return false;
                }
                group.mChosenLeader = dashToEmpty(chosenLeader);
                group.mAlarm = static_cast<GroupAlarm>(alarm);
                // The hero wave is optional (older saves): a group without it belongs to no wave
                uint32_t waveId = 0;
                if(line >> waveId)
                    group.mWaveId = waveId;
            }
            group.mIsRaid = (isRaid != 0);
            group.mRetreating = (retreating != 0);
            group.mLeader = dashToEmpty(leader);
            group.mTarget = dashToEmpty(target);
            if(group.mId >= mNextGroupId)
                mNextGroupId = group.mId + 1;
            if(group.mWaveId >= mNextWaveId)
                mNextWaveId = group.mWaveId + 1;
            mGroups.push_back(group);
            continue;
        }

        if(token == "Aggro")
        {
            std::string name;
            std::string tank;
            int64_t turnsLeft = 0;
            if(!(line >> name >> tank >> turnsLeft))
            {
                OD_LOG_ERR("Invalid Aggro line=" + rest);
                return false;
            }
            continue;
        }

        OD_LOG_ERR("Unknown line in [CombatGroups]: " + token + rest);
        return false;
    }

    OD_LOG_ERR("Missing [/CombatGroups]");
    return false;
}
