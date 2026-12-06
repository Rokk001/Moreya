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

#include "game/CombatGroupRules.h"

#include <algorithm>
#include <cmath>

namespace CombatGroupRules
{
namespace
{
//! \brief True when the word is one of the words of the list (compared exactly).
bool contains(const std::vector<std::string>& words, const std::string& word)
{
    return std::find(words.begin(), words.end(), word) != words.end();
}

//! \brief True when the first leader candidate leads before the second: higher level, then more experience, then the
//! first name.
bool leadsBefore(const LeaderCandidate& first, const LeaderCandidate& second)
{
    if(first.mLevel != second.mLevel)
        return first.mLevel > second.mLevel;
    if(first.mExperience != second.mExperience)
        return first.mExperience > second.mExperience;
    return first.mName < second.mName;
}

//! \brief Sorts formation members by their names.
bool nameBefore(const FormationMember& first, const FormationMember& second)
{
    return first.mName < second.mName;
}

//! \brief True when the first assignment candidate is stronger than the second: higher level, then more experience,
//! then the first name.
bool strongerThan(const AssignCandidate& first, const AssignCandidate& second)
{
    if(first.mLevel != second.mLevel)
        return first.mLevel > second.mLevel;
    if(first.mExperience != second.mExperience)
        return first.mExperience > second.mExperience;
    return first.mName < second.mName;
}

//! \brief Moves the strongest candidate of the pool (the pool is ordered from the strongest) into the group.
//! \return false when the pool is empty.
bool takeStrongest(std::vector<AssignCandidate>& pool, std::vector<std::string>& group)
{
    if(pool.empty())
        return false;

    group.push_back(pool.front().mName);
    pool.erase(pool.begin());
    return true;
}

//! \brief Counts the names both lists hold.
uint32_t sharedMembers(const std::vector<std::string>& first, const std::vector<std::string>& second)
{
    uint32_t shared = 0;
    for(const std::string& name : first)
    {
        if(contains(second, name))
            ++shared;
    }
    return shared;
}
}

//! \brief The roles from the front of the formation to its back.
std::vector<Role> formationOrder()
{
    std::vector<Role> order;
    order.push_back(Role::tank);
    order.push_back(Role::melee);
    order.push_back(Role::supporter);
    order.push_back(Role::ranged);
    order.push_back(Role::healer);
    return order;
}

//! \brief Returns the stable name of a role for the log and the save.
const char* roleName(Role role)
{
    switch(role)
    {
        case Role::tank:
            return "tank";
        case Role::melee:
            return "melee";
        case Role::supporter:
            return "supporter";
        case Role::ranged:
            return "ranged";
        case Role::healer:
            return "healer";
    }
    return "melee";
}

//! \brief Maps the skill group of a creature to its role (tank, healer, supporter and ranged groups, else melee).
Role roleOf(const RoleSettings& settings, const std::string& skillGroup)
{
    if(contains(settings.mTankSkillGroups, skillGroup))
        return Role::tank;
    if(contains(settings.mHealerSkillGroups, skillGroup))
        return Role::healer;
    if(contains(settings.mSupporterSkillGroups, skillGroup))
        return Role::supporter;
    if(contains(settings.mRangedSkillGroups, skillGroup))
        return Role::ranged;

    return Role::melee;
}

//! \brief Picks the named leader while he is a candidate, else the best candidate by level and experience.
int32_t chooseLeader(const std::vector<LeaderCandidate>& candidates, const std::string& namedLeader)
{
    if(!namedLeader.empty())
    {
        for(size_t i = 0; i < candidates.size(); ++i)
        {
            if(candidates[i].mName == namedLeader)
                return static_cast<int32_t>(i);
        }
    }

    int32_t best = -1;
    for(size_t i = 0; i < candidates.size(); ++i)
    {
        if((best < 0) || leadsBefore(candidates[i], candidates[static_cast<size_t>(best)]))
            best = static_cast<int32_t>(i);
    }
    return best;
}

//! \brief Puts the roles one behind the other, each role in rows of rowWidth places centred behind the leader.
std::vector<FormationPlace> formationPlaces(const std::vector<FormationMember>& members, uint32_t rowWidth)
{
    std::vector<FormationPlace> places;
    if(rowWidth == 0)
        rowWidth = 1;

    uint32_t nextRow = 1;
    const std::vector<Role> order = formationOrder();
    for(Role role : order)
    {
        std::vector<FormationMember> ofRole;
        for(const FormationMember& member : members)
        {
            if(member.mRole == role)
                ofRole.push_back(member);
        }
        if(ofRole.empty())
            continue;

        std::sort(ofRole.begin(), ofRole.end(), nameBefore);
        for(size_t start = 0; start < ofRole.size(); start += rowWidth)
        {
            const size_t inRow = std::min(static_cast<size_t>(rowWidth), ofRole.size() - start);
            for(size_t i = 0; i < inRow; ++i)
            {
                FormationPlace place;
                place.mName = ofRole[start + i].mName;
                place.mRow = nextRow;
                place.mSide = static_cast<double>(i) - static_cast<double>(inRow - 1) / 2.0;
                places.push_back(place);
            }
            ++nextRow;
        }
    }
    return places;
}

//! \brief Converts a formation place into map coordinates behind the leader.
void placePosition(double leaderX, double leaderY, double facingX, double facingY, const FormationPlace& place,
    double spacing, double& x, double& y)
{
    double length = std::sqrt(facingX * facingX + facingY * facingY);
    if(length <= 0.0)
    {
        facingX = 1.0;
        facingY = 0.0;
        length = 1.0;
    }
    const double forwardX = facingX / length;
    const double forwardY = facingY / length;
    // The side axis points to the left of the walking direction
    const double sideX = -forwardY;
    const double sideY = forwardX;
    const double back = static_cast<double>(place.mRow) * spacing;
    const double side = place.mSide * spacing;
    x = leaderX - forwardX * back + sideX * side;
    y = leaderY - forwardY * back + sideY * side;
}

//! \brief The retreat condition of the leader: enemy in sight and the group's hit points below the share.
bool shouldRetreat(double groupHp, double groupMaxHp, bool enemyInSight, double retreatHealthShare)
{
    if(!enemyInSight || (groupMaxHp <= 0.0))
        return false;

    return (groupHp / groupMaxHp) < retreatHealthShare;
}

//! \brief Keeps the options away from the enemy and sorts them by their distance to the group.
std::vector<size_t> orderRetreatOptions(const std::vector<RetreatOption>& options, int32_t groupToEnemySquared)
{
    std::vector<size_t> order;
    for(size_t i = 0; i < options.size(); ++i)
    {
        if(options[i].mSquaredDistanceToEnemy <= groupToEnemySquared)
            continue;

        std::vector<size_t>::iterator position = order.begin();
        while(position != order.end())
        {
            const RetreatOption& other = options[*position];
            const RetreatOption& option = options[i];
            if((option.mSquaredDistanceToGroup < other.mSquaredDistanceToGroup) ||
               ((option.mSquaredDistanceToGroup == other.mSquaredDistanceToGroup) &&
                ((option.mX < other.mX) || ((option.mX == other.mX) && (option.mY < other.mY)))))
                break;
            ++position;
        }
        order.insert(position, i);
    }
    return order;
}

//! \brief The retreat ends when every present member arrived or the maximum time has passed.
bool retreatFinished(uint32_t arrivedMembers, uint32_t presentMembers, double elapsedSeconds, double maxSeconds)
{
    if(elapsedSeconds >= maxSeconds)
        return true;

    return arrivedMembers >= presentMembers;
}

//! \brief Tanks and healers take their own place, every other role a damage place.
Place placeOf(Role role)
{
    if(role == Role::tank)
        return Place::tank;
    if(role == Role::healer)
        return Place::healer;

    return Place::damage;
}

//! \brief Returns the stable name of a place for the log and the checks.
const char* placeName(Place place)
{
    switch(place)
    {
        case Place::tank:
            return "tank";
        case Place::healer:
            return "healer";
        case Place::damage:
            return "damage";
    }
    return "damage";
}

//! \brief Fills group after group: the strongest tank, healer and three damage dealers left, then the missing places
//! with damage dealers, healers and tanks (in this order, the strongest first) until the group has GROUP_SIZE members.
std::vector<std::vector<std::string> > assignGroups(const std::vector<AssignCandidate>& candidates)
{
    std::vector<AssignCandidate> tanks;
    std::vector<AssignCandidate> healers;
    std::vector<AssignCandidate> damage;
    for(const AssignCandidate& candidate : candidates)
    {
        switch(placeOf(candidate.mRole))
        {
            case Place::tank:
                tanks.push_back(candidate);
                break;
            case Place::healer:
                healers.push_back(candidate);
                break;
            case Place::damage:
                damage.push_back(candidate);
                break;
        }
    }
    std::sort(tanks.begin(), tanks.end(), strongerThan);
    std::sort(healers.begin(), healers.end(), strongerThan);
    std::sort(damage.begin(), damage.end(), strongerThan);

    std::vector<std::vector<std::string> > groups;
    while(!tanks.empty() || !healers.empty() || !damage.empty())
    {
        std::vector<std::string> group;
        for(uint32_t i = 0; i < TANK_PLACES; ++i)
            takeStrongest(tanks, group);
        for(uint32_t i = 0; i < HEALER_PLACES; ++i)
            takeStrongest(healers, group);
        for(uint32_t i = 0; i < DAMAGE_PLACES; ++i)
            takeStrongest(damage, group);

        // K-D23: a place whose role is missing is filled with another role until the group is full
        while(group.size() < GROUP_SIZE)
        {
            if(takeStrongest(damage, group))
                continue;
            if(takeStrongest(healers, group))
                continue;
            if(takeStrongest(tanks, group))
                continue;
            break;
        }
        groups.push_back(group);
    }
    return groups;
}

//! \brief Counts the tanks, healers and damage dealers and lists the places below 1-1-3.
std::vector<Place> missingPlaces(const std::vector<Role>& roles)
{
    uint32_t tanks = 0;
    uint32_t healers = 0;
    uint32_t damage = 0;
    for(Role role : roles)
    {
        switch(placeOf(role))
        {
            case Place::tank:
                ++tanks;
                break;
            case Place::healer:
                ++healers;
                break;
            case Place::damage:
                ++damage;
                break;
        }
    }

    std::vector<Place> missing;
    for(uint32_t i = tanks; i < TANK_PLACES; ++i)
        missing.push_back(Place::tank);
    for(uint32_t i = healers; i < HEALER_PLACES; ++i)
        missing.push_back(Place::healer);
    for(uint32_t i = damage; i < DAMAGE_PLACES; ++i)
        missing.push_back(Place::damage);
    return missing;
}

//! \brief Greedy matching by shared members, wanted groups in their order.
std::vector<int32_t> matchGroups(const std::vector<std::vector<std::string> >& wanted,
    const std::vector<std::vector<std::string> >& existing)
{
    std::vector<int32_t> result(wanted.size(), -1);
    std::vector<bool> used(existing.size(), false);
    for(size_t i = 0; i < wanted.size(); ++i)
    {
        int32_t best = -1;
        uint32_t bestShared = 0;
        for(size_t j = 0; j < existing.size(); ++j)
        {
            if(used[j])
                continue;

            const uint32_t shared = sharedMembers(wanted[i], existing[j]);
            if(shared > bestShared)
            {
                best = static_cast<int32_t>(j);
                bestShared = shared;
            }
        }
        if(best >= 0)
        {
            result[i] = best;
            used[static_cast<size_t>(best)] = true;
        }
    }

    // The wanted groups that share no member continue the existing groups left, in their order
    size_t next = 0;
    for(size_t i = 0; i < wanted.size(); ++i)
    {
        if(result[i] >= 0)
            continue;

        while((next < existing.size()) && used[next])
            ++next;
        if(next >= existing.size())
            break;

        result[i] = static_cast<int32_t>(next);
        used[next] = true;
    }
    return result;
}

//! \brief Single linkage clustering: a creature joins every cluster in which a creature stands within maxDistance.
std::vector<std::vector<size_t> > clusterByDistance(const std::vector<std::pair<double, double> >& positions,
    double maxDistance)
{
    const double maxSquared = maxDistance * maxDistance;
    std::vector<int32_t> clusterOf(positions.size(), -1);
    std::vector<std::vector<size_t> > clusters;
    for(size_t start = 0; start < positions.size(); ++start)
    {
        if(clusterOf[start] >= 0)
            continue;

        const int32_t clusterIndex = static_cast<int32_t>(clusters.size());
        std::vector<size_t> cluster;
        std::vector<size_t> open(1, start);
        clusterOf[start] = clusterIndex;
        while(!open.empty())
        {
            const size_t current = open.back();
            open.pop_back();
            cluster.push_back(current);
            for(size_t other = 0; other < positions.size(); ++other)
            {
                if(clusterOf[other] >= 0)
                    continue;

                const double dx = positions[current].first - positions[other].first;
                const double dy = positions[current].second - positions[other].second;
                if(dx * dx + dy * dy > maxSquared)
                    continue;

                clusterOf[other] = clusterIndex;
                open.push_back(other);
            }
        }
        std::sort(cluster.begin(), cluster.end());
        clusters.push_back(cluster);
    }
    return clusters;
}

//! \brief The search ends at the place of the alarm after the end-of-fight time without an enemy in sight.
bool alarmSearchEnded(bool leaderArrived, double quietSeconds, double fightEndSeconds)
{
    return leaderArrived && (quietSeconds >= fightEndSeconds);
}
}
