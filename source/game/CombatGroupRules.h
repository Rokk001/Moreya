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

#ifndef COMBATGROUPRULES_H
#define COMBATGROUPRULES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

//! \brief The decisions of the group combat: the role of a member, the automatic assignment of the permanent groups of
//! five, the leader, the places of the formation, the choice of the retreat and the end of an alarm; the target choice is
//! the aggro of every creature (AggroRules). The engine side (CombatGroupManager) collects the facts of the game and
//! applies the results. This file only depends on the standard library so that its rules can be checked on their own.
namespace CombatGroupRules
{
//! \brief The largest number of members of a group (combat system K-D12): one tank, one healer, three damage dealers.
const uint32_t GROUP_SIZE = 5;
//! \brief The tank places of a complete group.
const uint32_t TANK_PLACES = 1;
//! \brief The healer places of a complete group.
const uint32_t HEALER_PLACES = 1;
//! \brief The damage places of a complete group (melee, supporter and ranged members).
const uint32_t DAMAGE_PLACES = 3;

//! \brief The role of a group member. The order of the values is the order of the formation from the front: tanks,
//! melee fighters, supporters (in the middle of the group, so that their auras reach everyone), ranged fighters and
//! casters, healers.
enum class Role
{
    tank = 0,
    melee = 1,
    supporter = 2,
    ranged = 3,
    healer = 4
};

//! \brief The roles in the order of the formation from the front.
std::vector<Role> formationOrder();

//! \brief Returns the name of a role ("tank", "melee", "supporter", "ranged", "healer").
const char* roleName(Role role);

//! \brief The config lists the role rule reads (GroupTankSkillGroups, GroupHealerSkillGroups,
//! GroupSupporterSkillGroups, GroupRangedSkillGroups).
struct RoleSettings
{
    //! \brief Skill groups whose creatures are tanks.
    std::vector<std::string> mTankSkillGroups;
    //! \brief Skill groups whose creatures are healers.
    std::vector<std::string> mHealerSkillGroups;
    //! \brief Skill groups whose creatures are supporters.
    std::vector<std::string> mSupporterSkillGroups;
    //! \brief Skill groups whose creatures are ranged fighters or casters.
    std::vector<std::string> mRangedSkillGroups;
};

//! \brief The role of a creature from its skill group alone; the role is fixed per group and the template the
//! creature follows does not change it. A tank skill group gives a tank, a healer skill group a healer, a supporter
//! skill group a supporter, a ranged skill group a ranged fighter; every other skill group, and a creature without
//! one, is a melee fighter.
//! \param skillGroup The skill group of the creature type ("none" or empty when it has none).
Role roleOf(const RoleSettings& settings, const std::string& skillGroup);

//! \brief A member that can lead a group.
struct LeaderCandidate
{
    //! \brief Creates a candidate of level 0 without experience.
    LeaderCandidate() :
        mLevel(0),
        mExperience(0.0)
    {}

    std::string mName;
    uint32_t mLevel;
    //! \brief Experience gathered towards the next level.
    double mExperience;
};

//! \brief Chooses the leader of a group: the named leader while he is a candidate (the named leader of a raid group),
//! otherwise the candidate with the highest level, on equal level the one with more experience, on equal experience
//! the first name in alphabetical order.
//! \return The index of the leader in the candidates, -1 when there is none.
int32_t chooseLeader(const std::vector<LeaderCandidate>& candidates, const std::string& namedLeader);

//! \brief A member that gets a place in the formation (the leader gets none, he stands in front).
struct FormationMember
{
    //! \brief Creates a melee member.
    FormationMember() :
        mRole(Role::melee)
    {}

    std::string mName;
    Role mRole;
};

//! \brief The place of a member in the formation behind the leader.
struct FormationPlace
{
    //! \brief Creates the place in the first row in the middle.
    FormationPlace() :
        mRow(1),
        mSide(0.0)
    {}

    std::string mName;
    //! \brief Row behind the leader, 1 is the first row.
    uint32_t mRow;
    //! \brief Place in the row counted from its middle in places (negative: left of the walking direction).
    double mSide;
};

//! \brief The places of the formation: the roles in the formation order (tanks, melee, supporters, ranged, healers),
//! each role starting a new row behind the
//! rows of the roles before it; inside a role the members in the order of their names, rowWidth places per row,
//! every row centred behind the leader.
std::vector<FormationPlace> formationPlaces(const std::vector<FormationMember>& members, uint32_t rowWidth);

//! \brief The position of a formation place: rows go back against the facing of the group, places go sideways.
//! \param facingX The facing of the group (need not be normalised; a zero facing counts as facing +x).
void placePosition(double leaderX, double leaderY, double facingX, double facingY, const FormationPlace& place,
    double spacing, double& x, double& y);

//! \brief True when the leader orders the retreat: an enemy is in sight and the hit points of the group are below the
//! configured share of its maximum hit points.
bool shouldRetreat(double groupHp, double groupMaxHp, bool enemyInSight, double retreatHealthShare);

//! \brief A gathering tile the group could retreat to.
struct RetreatOption
{
    //! \brief Creates an option at tile 0,0.
    RetreatOption() :
        mX(0),
        mY(0),
        mSquaredDistanceToGroup(0),
        mSquaredDistanceToEnemy(0)
    {}

    int32_t mX;
    int32_t mY;
    //! \brief Squared distance in tiles from the centre of the group.
    int32_t mSquaredDistanceToGroup;
    //! \brief Squared distance in tiles from the centre of the enemies in sight.
    int32_t mSquaredDistanceToEnemy;
};

//! \brief The order in which the options are tried: only options that lie further away from the enemy than the
//! group itself (away from the enemy), the nearest to the group first, then the smaller x, then the smaller y.
//! \param groupToEnemySquared Squared distance in tiles between the centre of the group and that of the enemies.
//! \return The indices of the options to try.
std::vector<size_t> orderRetreatOptions(const std::vector<RetreatOption>& options, int32_t groupToEnemySquared);

//! \brief True when the retreat is over: every present member has arrived at the gathering tile or the retreat lasted
//! the configured maximum. The gathering after an alarm ends by the same rule.
bool retreatFinished(uint32_t arrivedMembers, uint32_t presentMembers, double elapsedSeconds, double maxSeconds);

//! \brief The place a role takes in a group of five (K-D12): a tank place, a healer place or one of the three damage
//! places (melee fighters, supporters and ranged fighters).
enum class Place
{
    tank = 0,
    healer = 1,
    damage = 2
};

//! \brief Returns the place of a role: tanks and healers their own place, every other role a damage place.
Place placeOf(Role role);

//! \brief Returns the name of a place ("tank", "healer", "damage").
const char* placeName(Place place);

//! \brief A creature the automatic assignment puts into a group.
struct AssignCandidate
{
    //! \brief Creates a melee candidate of level 0 without experience.
    AssignCandidate() :
        mRole(Role::melee),
        mLevel(0),
        mExperience(0.0)
    {}

    std::string mName;
    Role mRole;
    uint32_t mLevel;
    //! \brief Experience gathered towards the next level.
    double mExperience;
};

//! \brief The automatic assignment of the groups of five (G2, G3, G4, K-D12, K-D14, K-D23). The candidates of each
//! place are ordered from the strongest (higher level, then more experience, then the first name). Group after group
//! is filled up to GROUP_SIZE before the next one starts: the strongest tank, the strongest healer and the three
//! strongest damage dealers left; a place whose role is missing is filled with another role so that the group reaches
//! GROUP_SIZE (damage dealers first, then healers, then tanks, each the strongest left). The creatures left over form
//! the last, incomplete group.
//! \return The groups, each a list of candidate names in the order they were put in.
std::vector<std::vector<std::string> > assignGroups(const std::vector<AssignCandidate>& candidates);

//! \brief The places a group misses against the complete composition 1-1-3 (K-D23), the tank place first, then the
//! healer place, then each missing damage place. A complete group of other roles (for example two tanks) still misses
//! the place of the role it lacks.
std::vector<Place> missingPlaces(const std::vector<Role>& roles);

//! \brief Gives each wanted group the existing group it continues, so that groups keep their ids when their members
//! change: wanted groups in their order take the unused existing group with which they share the most members (on
//! equal share the one listed first); a wanted group that shares no member with an unused existing group takes the
//! first unused existing group, if any.
//! \return Per wanted group the index of its existing group, -1 for a new group.
std::vector<int32_t> matchGroups(const std::vector<std::vector<std::string> >& wanted,
    const std::vector<std::vector<std::string> >& existing);

//! \brief Splits creatures into the clusters of creatures standing near each other (N1, H1): two creatures are in the
//! same cluster when a chain of creatures leads from one to the other in which each one stands at most maxDistance
//! tiles (straight line) from the next.
//! \return The clusters, each a list of indices into the positions in increasing order; the clusters are ordered by
//! their first index.
std::vector<std::vector<size_t> > clusterByDistance(const std::vector<std::pair<double, double> >& positions,
    double maxDistance);

//! \brief True when the search of a group after an alarm is over (G7): its leader has reached the place the alarm
//! came from and no member has had an enemy in sight for the end-of-fight time (V1).
bool alarmSearchEnded(bool leaderArrived, double quietSeconds, double fightEndSeconds);
}

#endif // COMBATGROUPRULES_H
