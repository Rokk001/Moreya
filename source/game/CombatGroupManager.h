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

#ifndef COMBATGROUPMANAGER_H
#define COMBATGROUPMANAGER_H

#include "game/CombatGroupRules.h"
#include "game/CombatGroupView.h"

#include <cstdint>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

class Creature;
class GameEntity;
class GameMap;
class Seat;
class Tile;

//! \brief The alarm state of a keeper's group (combat system G7, G7a): no alarm, gathering at the gathering tile, or
//! searching the enemy at the place the alarm came from.
enum class GroupAlarm : uint32_t
{
    none = 0,
    gathering = 1,
    searching = 2
};

//! \brief One permanent group of five (combat system G1): the group of a keeper's fighters, a group of five of a raid
//! group, the group of a hero wave (H1), or a group of heroes or neutral creatures that stand near each other. Members
//! are kept by creature name so that the group can be saved and loaded one to one.
struct CombatGroup
{
    //! \brief Creates an empty keeper group that faces +x, neither retreats nor has an alarm and has no chosen leader.
    CombatGroup();

    //! \brief Unique id of the group on this map.
    uint32_t mId;
    //! \brief True for a group of five of a raid group, false for every other group.
    bool mIsRaid;
    //! \brief The seat of the members.
    int32_t mSeatId;
    //! \brief The raid group of a raid's group of five, 0 for every other group.
    uint32_t mRaidGroupId;
    //! \brief Names of the members (the leader included).
    std::vector<std::string> mMembers;
    //! \brief Name of the leader, empty while there is none.
    std::string mLeader;
    //! \brief Name of the enemy the leader attacks (the group faces it), empty while there is none.
    std::string mTarget;
    //! \brief Direction the group faces (towards the enemy or the way the leader walks).
    double mFacingX;
    double mFacingY;
    //! \brief Tile of the leader at the last update (-1 before the first one).
    int32_t mLastLeaderX;
    int32_t mLastLeaderY;
    //! \brief True while the group retreats to its gathering tile.
    bool mRetreating;
    //! \brief The gathering tile of the retreat.
    int32_t mRetreatX;
    int32_t mRetreatY;
    //! \brief Seconds the current retreat lasts so far.
    double mRetreatSeconds;
    //! \brief Seconds left before the leader can order the next retreat.
    double mRetreatCooldown;
    //! \brief The leader the keeper named in manual mode (G6), empty for none.
    std::string mChosenLeader;
    //! \brief The alarm state of a keeper's group (G7).
    GroupAlarm mAlarm;
    //! \brief The gathering tile of the alarm: the tile of the leader when the alarm went off, or the guard room in
    //! which it was raised.
    int32_t mGatherX;
    int32_t mGatherY;
    //! \brief The place the alarm came from (the alarm trap or the enemy the creature met), searched after gathering.
    int32_t mSearchX;
    int32_t mSearchY;
    //! \brief Seconds the current alarm state lasts so far.
    double mAlarmSeconds;
    //! \brief Seconds the searching group has had no enemy in sight.
    double mAlarmQuietSeconds;
    //! \brief Transient: the member the keeper possesses, empty for none (A10, set at every update).
    std::string mPossessed;
    //! \brief The hero wave (one portal wave or one script spawn action, H1) the group was formed of, 0 for every
    //! other group. A group of a wave is filled only with creatures of its own wave, never by distance.
    uint32_t mWaveId;
};

//! \brief The registered raid member: its raid group and the fixed skill template it follows.
struct RaidMemberEntry
{
    //! \brief Creates a member of no raid group without a fixed template.
    RaidMemberEntry() :
        mRaidGroupId(0)
    {}

    //! \brief The raid group (1 or more).
    uint32_t mRaidGroupId;
    //! \brief Name of the fixed skill template, empty when the member chooses its template itself.
    std::string mTemplate;
};

//! \brief An own creature of a keeper that met enemies and runs to the nearest guard room of its keeper to raise the
//! alarm there (G7a, K-D20).
struct AlarmRunner
{
    //! \brief Creates a runner without name at tile 0,0.
    AlarmRunner() :
        mRoomX(0),
        mRoomY(0),
        mEnemyX(0),
        mEnemyY(0)
    {}

    std::string mName;
    //! \brief The tile of the guard room the runner runs to.
    int32_t mRoomX;
    int32_t mRoomY;
    //! \brief The tile where the runner met the enemy.
    int32_t mEnemyX;
    int32_t mEnemyY;
};

//! \brief Server side. The permanent groups of five of every faction in every mode (combat system G1-G11, H1, H2, N1):
//! the keepers' groups (automatic or manual per keeper seat), the groups of five of the raid groups (raid registry: which
//! creature belongs to which raid group, its named leader and fixed skill templates, set by the level data and the level
//! script), the groups of five of every hero wave (H1), the groups of heroes and of neutral creatures that stand near
//! each other, the leader, the formation, the retreat, the alarm (alarm trap or guard room) that makes the keepers'
//! groups gather and search the enemy, and the commands of the keeper's group window. Every member chooses its target itself by its own aggro list (Creature,
//! AggroRules). Workers and the Shadow Lord (a lone fighter, K-D18) are in no group.
class CombatGroupManager
{
public:
    //! \brief Creates the manager of the given map.
    explicit CombatGroupManager(GameMap& gameMap);

    //! \brief Forgets the raid registry, every group, the modes and the alarm runners (a new level is loaded).
    void clear();

    //! \brief Registers a creature as a member of a raid group. A raid group is split into groups of five. The member
    //! follows the fixed skill template when one is given (raid members get the template of their guild's
    //! composition), otherwise it chooses its template itself.
    //! \param creatureName The name of the creature (it may be spawned later).
    //! \param raidGroupId The raid group, 1 or more.
    //! \param templateName The name of a template of the creature's skill group, empty for none.
    void registerRaidMember(const std::string& creatureName, uint32_t raidGroupId, const std::string& templateName);

    //! \brief Names the leader of a raid group. He leads his own group of five as long as he lives.
    void setRaidLeader(uint32_t raidGroupId, const std::string& leaderName);

    //! \brief Takes a raid member out of its raid group or lets it take part again (a raid leader who flees to the gate
    //! and every member that follows him leave their groups). Set again by the raid when a game is loaded.
    void setRaidMemberDetached(const std::string& creatureName, bool detached);

    //! \brief True when the raid member was taken out of its raid group.
    bool isRaidMemberDetached(const std::string& creatureName) const;

    //! \brief True when the creature is registered as a raid member.
    bool isRaidMember(const std::string& creatureName) const;

    //! \brief Returns the raid group of a registered raid member, 0 for any other creature.
    uint32_t getRaidGroupId(const std::string& creatureName) const;

    //! \brief Registers the creatures spawned together by one hero portal wave or one level script spawn action as
    //! one hero wave (H1, K-D17): heroes of a wave form their own groups of five, 1-1-3 as far as the wave allows
    //! (K-D23), and are not mixed by distance with other waves or groups. Creatures of a keeper's seat or of the
    //! neutral seat (N1: grouped by distance) are ignored when the groups are formed.
    void registerWave(const std::vector<std::string>& creatureNames);

    //! \brief Returns the named leader of a raid group, empty when it has none.
    std::string getRaidLeaderName(uint32_t raidGroupId) const;

    //! \brief True when the creature is a raid member with a fixed skill template.
    bool hasFixedSkillTemplate(const std::string& creatureName) const;

    //! \brief Returns the registered raid members by creature name.
    inline const std::map<std::string, RaidMemberEntry>& getRaidMembers() const
    { return mRaidMembers; }

    //! \brief Returns the named leaders by raid group.
    inline const std::map<uint32_t, std::string>& getRaidLeaders() const
    { return mRaidLeaders; }

    //! \brief Returns the current groups.
    inline const std::vector<CombatGroup>& getGroups() const
    { return mGroups; }

    //! \brief Returns the group of the creature, nullptr when it is in none.
    const CombatGroup* getGroupOf(const std::string& creatureName) const;

    //! \brief True when the creature is a member of a group.
    bool isGroupMember(const std::string& creatureName) const;

    //! \brief True when the creature is a member of a gathered group (see isGathered): it keeps the formation, retreats
    //! with its group and does not flee on its own.
    bool isInGatheredGroup(const std::string& creatureName) const;

    //! \brief True when the group acts as a closed group (G8): a raid group, a group of heroes or of neutral creatures
    //! always; a keeper's group while it gathers or searches after an alarm (G7) or while the keeper possesses one of
    //! its members (A10). A keeper's group without either lets its members do their work.
    bool isGathered(const CombatGroup& group) const;

    //! \brief True when there is neither a raid member, a group, a manual seat nor an alarm runner.
    bool isEmpty() const;

    //! \brief Once per turn on the server: fixed templates, the groups of five of the raid groups, the keepers' groups
    //! (automatic optimization or manual), the groups of heroes and neutral creatures, the alarm runners, then per group
    //! the leader, the facing, the alarm, the retreat, the formation places and whether the group is in a fight.
    void update();

    //! \brief True when the creature is a member of a group in which a member has an enemy in sight: the fight of the
    //! group goes on, so the aggro lists of its members stay (end of a fight, AggroFightEndSeconds).
    bool isInFight(const std::string& creatureName) const;

    //! \brief True when the group of the creature retreats.
    bool isRetreating(const Creature& creature) const;

    //! \brief True when the creature keeps its place in the formation instead of doing its own jobs: every member of
    //! a gathered group that does not retreat, except the possessed member and the leader of a raid group, of heroes or
    //! of neutral creatures, who walks where his orders lead him. The leader of a keeper's group walks to the place of
    //! the alarm (getLeaderDestination).
    bool shouldKeepFormation(const Creature& creature) const;

    //! \brief The tile of the creature's place in the formation (while its keeper's group gathers after an alarm: the
    //! gathering tile), nullptr when it has none (the leader stands where he is or walks to getLeaderDestination).
    Tile* getFormationTile(const Creature& creature) const;

    //! \brief The tile the leader of a keeper's group walks to while it searches the enemy after an alarm (the place
    //! the alarm came from), nullptr for every other creature.
    Tile* getLeaderDestination(const Creature& creature) const;

    //! \brief The tile the creature runs to without fighting: the gathering tile of the retreat of its group, or the
    //! guard room of an alarm runner; nullptr when it does neither.
    Tile* getRetreatTile(const Creature& creature) const;

    //! \brief True when the creature stands near enough to its place in the formation (GroupFormationTolerance).
    bool isAtFormationPlace(const Creature& creature, const Tile& place) const;

    //! \brief True when the creature has arrived at a gathering tile (GroupGatherRadius).
    bool isAtGatheringTile(const Creature& creature, const Tile& gathering) const;

    //! \brief True when the creature belongs to the group of a creature the keeper possesses and follows it (A10).
    bool followsPossessed(const Creature& creature) const;

    //! \brief True when the creature runs to a guard room to raise the alarm (G7a): it neither fights nor flees.
    bool isAlarmRunner(const std::string& creatureName) const;

    //! \brief An alarm goes off in the dungeon of the seat (G7, G7a): every group of that keeper gathers (at its leader,
    //! or at the guard room when gatherTile is given) and then searches the enemy at the search tile. A group that is
    //! already in an alarm searches the new place. Unassigned creatures do not gather.
    //! \param gatherTile The guard room tile the alarm was raised in, nullptr to gather at the leader.
    //! \param searchTile The place the alarm came from.
    void raiseAlarm(int32_t seatId, const Tile* gatherTile, const Tile& searchTile);

    //! \brief The role of a creature from the skill group of its type (rules of CombatGroupRules::roleOf with the
    //! lists of the [GroupCombat] block of global.cfg, read at every update and, before the first update, at every
    //! call).
    CombatGroupRules::Role getRole(const Creature& creature) const;

    //! \brief Reads the role lists of the [GroupCombat] block of global.cfg.
    static CombatGroupRules::RoleSettings readRoleSettings();

    //! \brief True when the seat is a keeper's seat (not the neutral seat and not a hero seat).
    static bool isKeeperSeat(const Seat* seat);

    //! \brief True when the creature can be a group member at all: no worker and not the Shadow Lord (K-D18).
    static bool isGroupFighter(const Creature& creature);

    //! \brief True when the keeper's seat sets its groups by hand (manual mode), false in automatic mode (the default,
    //! also of every AI keeper).
    bool isManualMode(int32_t seatId) const;

    //! \brief Window command (W3): sets the mode of a keeper's seat. Switching to automatic mode drops the chosen
    //! leaders; the next update optimizes the groups.
    //! \return false when the seat is not a keeper's seat.
    bool setManualMode(int32_t seatId, bool manual);

    //! \brief Window command (W4, manual mode only): moves an own fighter into a group of the seat that has a free place,
    //! or with group 0 out of its group (unassigned).
    //! \return false when the command is refused.
    bool moveMember(int32_t seatId, const std::string& creatureName, uint32_t groupId);

    //! \brief Window command (W4, manual mode only): creates an empty group of the seat.
    //! \return The id of the new group, 0 when the command is refused.
    uint32_t createGroup(int32_t seatId);

    //! \brief Window command (W4, manual mode only): removes a group of the seat; its members become unassigned.
    //! \return false when the command is refused.
    bool removeGroup(int32_t seatId, uint32_t groupId);

    //! \brief Window command (G6, W4, manual mode only): names a member of a group of the seat as its leader.
    //! \return false when the command is refused.
    bool setChosenLeader(int32_t seatId, uint32_t groupId, const std::string& creatureName);

    //! \brief The groups of a keeper's seat as its client gets them with the seat update (K3 shows them).
    CombatGroupsView buildView(const Seat& seat) const;

    //! \brief Writes the [CombatGroups] section: the raid registry always, the modes, the alarm runners and the groups
    //! only in a saved game. Writes nothing when there is nothing to write.
    void exportToStream(std::ostream& os, bool isGameSave) const;

    //! \brief Reads the lines of a [CombatGroups] section up to [/CombatGroups] (the opening tag is already read).
    //! \return false on a line that cannot be read.
    bool importFromStream(std::istream& is);

    //! \brief The format of the lines of the [CombatGroups] section, written as a comment above them.
    static std::string getStreamFormat();

private:
    //! \brief Gives the fixed skill templates to the registered raid members that do not follow them yet.
    void applyFixedTemplates(const std::map<std::string, Creature*>& creatures);

    //! \brief Removes the members that can no longer be in their group (dead, gone, another seat, a raid member that
    //! left its raid group, a worker, the Shadow Lord) and the empty groups (except the empty groups a keeper made in
    //! manual mode).
    void removeLeavers(const std::map<std::string, Creature*>& byName,
        const std::map<uint32_t, std::vector<Creature*> >& raid);

    //! \brief Puts the raid members that are in no group yet into the groups of five of their raid group (G10).
    void updateRaidGroups(const std::map<uint32_t, std::vector<Creature*> >& raid);

    //! \brief Optimizes the groups of every keeper's seat in automatic mode (G2-G4); in manual mode nothing changes (G5).
    void updateKeeperGroups(const std::vector<Creature*>& creatures);

    //! \brief Puts the heroes of a registered wave that are in no group yet into the groups of five of their wave
    //! (H1), and the other heroes and the neutral creatures that are in no group yet into groups with those standing
    //! near them (N1).
    void updateOtherGroups(const std::vector<Creature*>& creatures);

    //! \brief Fills groups from a pool: the pool's creatures and the members of the given incomplete groups are
    //! assigned anew (CombatGroupRules::assignGroups per cluster); the groups keep their ids where they continue.
    //! \param clusters The pool split into clusters, each assigned on its own.
    //! \param reused The indices in mGroups of the groups whose members are in the pool.
    //! \param waveId The hero wave of the pool (H1), 0 for none; new groups get it.
    void assignPool(int32_t seatId, bool isRaid, uint32_t raidGroupId,
        const std::vector<std::vector<Creature*> >& clusters, const std::vector<size_t>& reused, uint32_t waveId);

    //! \brief Ends the alarm runners that cannot run on, raises the alarm of a runner that reached its guard room and
    //! chooses a new runner per keeper's seat that has a guard room (G7a).
    void updateAlarmRunners(const std::vector<Creature*>& creatures, const std::map<std::string, Creature*>& byName);

    //! \brief Leader, facing, alarm, retreat, formation places and the fight state of one group.
    void updateGroup(CombatGroup& group, const std::map<std::string, Creature*>& byName);

    //! \brief The alarm of a keeper's group: gathering, then searching, then back to work (G7).
    void updateAlarm(CombatGroup& group, Creature& leader, const std::vector<Creature*>& present, bool enemyInSight);

    //! \brief Chooses the gathering tile of a retreat: behind the next own door, else at the nearest own room
    //! away from the enemy. False when there is none.
    bool findRetreatTile(const CombatGroup& group, Creature& leader, double groupX, double groupY, double enemyX,
        double enemyY, int32_t& x, int32_t& y) const;

    //! \brief Chooses the gathering tile of the retreat of a raid group: towards the Moreya gate (Q20.3), the gate tile
    //! or a walkable tile next to it that the leader can reach. False when there is none.
    bool findRaidRetreatTile(Creature& leader, int32_t& x, int32_t& y) const;

    //! \brief Collects the creatures of the group into members; false when one of them does not stand on the map
    //! (such a group is not assigned anew).
    bool collectStandingMembers(const CombatGroup& group, std::vector<Creature*>& members) const;

    //! \brief A walkable tile at or around the given position, nullptr when there is none.
    Tile* findStandingTile(double x, double y) const;

    //! \brief True when the creature can be (or stay) a member of a keeper's group of the given seat: alive, of that
    //! seat, a group fighter, not imprisoned and no raid member. A creature in the hand or possessed stays a member.
    bool canStayInKeeperGroup(const Creature& creature, int32_t seatId) const;

    //! \brief True when the creature can be (or stay) a member of a group of heroes or neutral creatures of the seat.
    bool canStayInOtherGroup(const Creature& creature, int32_t seatId) const;

    //! \brief True when the creature takes part in its raid group (no worker, alive, on the map, not imprisoned, not
    //! won over by a keeper).
    static bool isActiveRaidMember(const Creature& creature);

    //! \brief True when the group is a keeper's group (no raid group, the seat is a keeper's seat).
    bool isKeeperGroup(const CombatGroup& group) const;

    //! \brief The assignment candidate of a creature: name, role, level and experience.
    CombatGroupRules::AssignCandidate candidateOf(const Creature& creature) const;

    //! \brief The view of one creature for the keeper's client.
    CombatGroupMemberView memberView(const Creature& creature) const;

    //! \brief Returns the group with that id, nullptr when there is none.
    CombatGroup* findGroup(uint32_t groupId);

    //! \brief Creates a group with the next id (of the hero wave waveId, 0 for none) and returns its index in mGroups.
    size_t addGroup(int32_t seatId, bool isRaid, uint32_t raidGroupId, uint32_t waveId);

    //! \brief Rebuilds the member index from the groups.
    void rebuildMemberIndex();

    GameMap& mGameMap;
    //! \brief The registered raid members by creature name.
    std::map<std::string, RaidMemberEntry> mRaidMembers;
    //! \brief The named leaders by raid group.
    std::map<uint32_t, std::string> mRaidLeaders;
    //! \brief The current groups.
    std::vector<CombatGroup> mGroups;
    //! \brief The id the next new group gets.
    uint32_t mNextGroupId;
    //! \brief The keepers' seats in manual mode; every other seat is in automatic mode.
    std::set<int32_t> mManualSeats;
    //! \brief The alarm runner of a keeper's seat, by seat id.
    std::map<int32_t, AlarmRunner> mAlarmRunners;
    //! \brief Transient: seconds after an alarm of a seat before a new runner of that seat is chosen, by seat id.
    std::map<int32_t, double> mAlarmCooldowns;
    //! \brief Transient: the group id of every member, rebuilt at every update.
    std::map<std::string, uint32_t> mMemberGroup;
    //! \brief Transient: the formation tile of every member that has a place, rebuilt at every update.
    std::map<std::string, std::pair<int32_t, int32_t> > mPlaces;
    //! \brief Transient: the members of the groups in which a member has an enemy in sight, rebuilt at every update.
    std::set<std::string> mMembersInFight;
    //! \brief Transient: raid members whose fixed template could not be given (logged once).
    std::set<std::string> mTemplateFailures;
    //! \brief Raid members taken out of their raid group (a fleeing raid leader); the raid sets them again on a load.
    std::set<std::string> mDetachedRaidMembers;
    //! \brief Transient: the role lists of the config, read at every update.
    CombatGroupRules::RoleSettings mRoleSettings;
    //! \brief The hero wave of every registered creature that is in no group yet (H1), by creature name; an entry
    //! is dropped when the creature joins a group or leaves the map.
    std::map<std::string, uint32_t> mWaveOf;
    //! \brief The id the next registered wave gets (above every wave id of a group).
    uint32_t mNextWaveId;
};

#endif // COMBATGROUPMANAGER_H
