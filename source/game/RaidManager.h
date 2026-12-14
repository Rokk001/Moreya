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

#ifndef RAIDMANAGER_H
#define RAIDMANAGER_H

#include "ai/KeeperAIType.h"
#include "game/RaidEctoplasmLoot.h"
#include "game/RaidHerbLoot.h"
#include "game/RaidRules.h"

#include <cstdint>
#include <iosfwd>
#include <set>
#include <string>
#include <utility>
#include <vector>

class Creature;
class GameMap;
class ItemBagEntity;
class Room;
class RoomPortalWave;
class Seat;
class Tile;

//! \brief What a raid leader does about the gate.
enum class RaidLeaderState
{
    //! \brief He leads his raid group (or has not come yet).
    none,
    //! \brief His group has fallen: he runs to the gate.
    fleeing,
    //! \brief He reached the gate and left the level: the level is lost.
    escaped
};

//! \brief One member of a raid group as the level data defines it.
struct RaidMemberSpec
{
    //! \brief Creates a member of no class at level 1 without name and without fixed template.
    RaidMemberSpec() :
        mLevel(1)
    {}

    //! \brief Creature class (Knight, Wizard, ...).
    std::string mClassName;
    //! \brief Level the member comes with.
    uint32_t mLevel;
    //! \brief Name of the creature, empty when the game chooses one.
    std::string mName;
    //! \brief Fixed skill template of the member (its guild's composition), empty when it chooses itself.
    std::string mTemplate;
};

//! \brief One raid group: its composition and named leader from the level data, and what became of it in the game.
struct RaidGroupData
{
    //! \brief Creates a raid group 0 that has not come.
    RaidGroupData() :
        mRaidGroupId(0),
        mArrived(false),
        mLeaderState(RaidLeaderState::none)
    {}

    //! \brief The raid group (1 or more), the same id as in the raid registry of the combat groups.
    uint32_t mRaidGroupId;
    //! \brief Name of the named leader (one of the members), empty when the group has none.
    std::string mLeaderName;
    //! \brief The members in the order they come through the gate.
    std::vector<RaidMemberSpec> mMembers;
    //! \brief True once the group came through the gate.
    bool mArrived;
    //! \brief Names of the creatures that came through the gate (filled at the arrival).
    std::vector<std::string> mSpawned;
    //! \brief Name the named leader got in the game (his spawned creature), empty before the arrival.
    std::string mLeaderSpawned;
    //! \brief Flight of the leader.
    RaidLeaderState mLeaderState;
    //! \brief Names of the members that follow their fleeing leader to the gate (every member still standing when he
    //! started to flee).
    std::vector<std::string> mFollowers;
    //! \brief Names of the members other than the leader that escaped through the gate (they count as defeated).
    std::vector<std::string> mEscapedMembers;
};

//! \brief Server side. The raid of a level: the Moreya gate (an unclaimable, indestructible hero portal room that shows
//! the gate model), the countdown from the level start until the gate opens (on the campaign difficulty Normal, Hard and
//! Hell, each with its own length; on Easy and Medium no countdown runs and every raid group waits until the player
//! opens the gate), the early opening by the player, the raid
//! groups that come through the gate one after the other, their march to the dungeon heart of the attacked keeper with
//! the plundering of the treasuries on the way, the looting of the items fallen keeper creatures dropped and the theft
//! of the herb bundles lying in the dungeon (dropped again by a member that falls, lost with one that escapes), the flight of
//! a raid leader to the gate with the members of his group that follow him, and the defeat of the whole raid. The level data is the [Raid] section of the level file; a saved game adds the running state. Without a [Raid]
//! section nothing happens, so skirmish and multiplayer games stay as they are. Only the level that is played is
//! attacked: the raid exists only in the level file that is loaded.
class RaidManager
{
public:
    //! \brief Creates the manager of the given map (no raid).
    explicit RaidManager(GameMap& gameMap);

    //! \brief Forgets the raid and its state (a new level is loaded).
    void clear();

    //! \brief True when the level has a raid ([Raid] section with a gate).
    inline bool hasRaid() const
    { return mHasGate; }

    //! \brief True while a raid group is in the level: a group came through the gate and one of its members still
    //! stands (the raid music). False without a raid.
    bool isRaidGroupInLevel() const;

    //! \brief Once per turn on the server, before the combat groups: sets the gate up, lets the countdown run, lets
    //! the raid groups come, plunders, starts and ends the flight of the leaders and loses the level when a leader
    //! escaped. Does nothing without a raid and in a campaign bonus level.
    void update();

    //! \brief The keeper of the seat opens the gate (button of the HUD, script action raidopen with seat -1): before
    //! the countdown ends the first raid group comes at once; without a countdown (campaign difficulty Easy and Medium)
    //! the raid group that waits behind the closed gate comes at once.
    //! \param seatId The seat that asks, -1 for the level script. Only the attacked keeper may open the gate.
    //! \return True when the gate opens now.
    bool openGateEarly(int32_t seatId);

    //! \brief Sets the seconds until the next raid group comes (script action raidcountdown).
    void setSecondsToNextGroup(double seconds);

    //! \brief The whole seconds the HUD countdown shows, -1 when no raid group waits.
    int32_t getCountdownToShow() const;

    //! \brief True while the gate is closed, so that the countdown runs to the first raid group and the player may
    //! open the gate early (without a countdown: a raid group waits until he opens it); false when it shows the time
    //! to the next group.
    bool isGateClosed() const;

    //! \brief True when no countdown runs (campaign difficulty Easy and Medium) and a raid group waits behind the
    //! closed gate until the attacked keeper opens it. Before the first turn of the level the state it starts with.
    bool isWaitingForKeeper() const;

    //! \brief Sets the campaign difficulty the raid of the level is played at, instead of the difficulty of the
    //! running campaign (the raid simulation, which plays a story level outside the campaign). nbAI: the difficulty
    //! of the campaign, Normal outside the campaign.
    void setDifficulty(KeeperAIType difficulty);

    //! \brief The campaign difficulty the raid is played at: the one set by setDifficulty, else the difficulty of the
    //! running campaign level, else Normal (a level outside the campaign).
    KeeperAIType getDifficulty() const;

    //! \brief The countdown of the level for the difficulty Normal, Hard or Hell in seconds (-1: config
    //! RaidCountdownSeconds applies).
    double getLevelCountdownSeconds(KeeperAIType difficulty) const;

    //! \brief True when the creature is a raid leader that flees to the gate, or a member of his group that follows
    //! him there (it takes part in no fight).
    bool isEscaping(const std::string& creatureName) const;

    //! \brief The standing order of a raid member that has nothing else to do: a fleeing leader and the members that
    //! follow him run to the gate, the leader of a raid group loots the items fallen keeper creatures dropped, leads
    //! his group to the dungeon heart of the attacked keeper and turns aside to the treasuries on the way. Called
    //! before the orders of the level script.
    //! \return True when the order takes the turn of the creature.
    bool doCreatureOrder(Creature& creature);

    //! \brief A standing raid member that does not flee, does not fight and has a free inventory slot loots an item a
    //! fallen keeper creature dropped that it sees and can reach: on the tile of the item it takes it, else it walks
    //! there. Without such an item a member that holds no herb bundle yet steals a herb bundle it sees and can reach
    //! the same way (J7, doStealHerbs), and without a herb bundle to steal a member that holds no ectoplasm yet steals
    //! the keeper's ectoplasm the same way (wing 3 J3, doStealEctoplasm). Called by the formation of the raid members
    //! and by the raid order of the leader.
    //! \return True when the creature takes an item, a herb bundle or ectoplasm or walks to one now (this takes its
    //! turn).
    bool doLoot(Creature& creature);

    //! \brief The herb bundles the raid members hold and the herb units they carried off through the gate.
    inline const RaidHerbLoot& getHerbLoot() const
    { return mHerbLoot; }

    //! \brief The ectoplasm the raid members hold and the pieces they carried off through the gate (wing 3 J3).
    inline const RaidEctoplasmLoot& getEctoplasmLoot() const
    { return mEctoplasmLoot; }

    //! \brief A keeper creature died and dropped the item bag: raid members may loot it (RA12). Ignored without a raid,
    //! on a client and for a creature that is not a keeper's.
    void registerFallenDrop(const Creature& fallen, const ItemBagEntity& bag);

    //! \brief The tile in the middle of the gate, nullptr without a raid. A raid group retreats towards it.
    Tile* getGateTile() const;

    //! \brief The gold the raid member can carry: the gold of RaidCarryTilesSmall treasury tiles
    //! (TreasuryGoldPerTile), of RaidCarryTilesLarge tiles for a member of a class of RaidLargeMemberClasses.
    static double carryCapacity(const Creature& creature);

    //! \brief Level script condition "raid": arrived (every raid group came, or the given one), defeated (the whole
    //! raid with its leaders), escaped (a leader escaped through the gate), fleeing (a leader flees) and open (the gate
    //! is open).
    //! \param state The word of the condition.
    //! \param raidGroupId 0 for the whole raid, else the raid group.
    bool isStateMet(const std::string& state, uint32_t raidGroupId) const;

    //! \brief The raid groups with their state.
    inline const std::vector<RaidGroupData>& getGroups() const
    { return mGroups; }

    //! \brief The arrival schedule.
    inline const RaidRules::Schedule& getSchedule() const
    { return mSchedule; }

    //! \brief Writes the [Raid] section: the level data always, the running state only in a saved game. Writes
    //! nothing without a raid.
    void exportToStream(std::ostream& os, bool isGameSave) const;

    //! \brief Reads the lines of a [Raid] section up to [/Raid] (the opening tag is already read).
    //! \return false on a line that cannot be read.
    bool importFromStream(std::istream& is);

    //! \brief The format of the lines of the [Raid] section, written as a comment above them.
    static std::string getStreamFormat();

    //! \brief The word a leader state is saved as (none, fleeing, escaped).
    static const char* leaderStateName(RaidLeaderState state);

    //! \brief Reads a saved leader state word. False for an unknown word.
    static bool parseLeaderState(const std::string& text, RaidLeaderState& state);

private:
    //! \brief Countdown of the level for the difficulty the raid is played at, else of the config.
    double countdownSeconds() const;
    //! \brief Sets the countdown of the level for the difficulty Normal (also any difficulty but Hard and Hell), Hard
    //! or Hell in seconds (-1: config RaidCountdownSeconds applies).
    void setLevelCountdownSeconds(KeeperAIType difficulty, double seconds);
    //! \brief True when no countdown runs because the raid is played at the campaign difficulty Easy or Medium.
    bool opensByKeeper() const;
    //! \brief Starts the arrival schedule: with the countdown of the difficulty, or without countdown on Easy and
    //! Medium.
    void startSchedule();
    //! \brief Interval of the level, else of the config.
    double intervalSeconds() const;
    //! \brief Escape share of the level, else of the config.
    double escapeShare() const;

    //! \brief Lets the seconds pass on the schedule: a raid group whose countdown ended comes through the gate, the
    //! portcullis of the gate model sinks when the gate opens and rises again when the gate closes behind a raid group
    //! while the next one waits for the keeper (no countdown).
    void advanceSchedule(double seconds);

    //! \brief Finds the hero portal room on the gate tile and lets it show the gate with the portcullis down or sunk.
    void setUpGate();

    //! \brief The hero portal room that is the gate, nullptr when there is none.
    RoomPortalWave* getGateRoom() const;

    //! \brief Lets the raid group with the given index come through the gate: creates its members, registers them
    //! with their fixed templates and their leader in the raid registry of the combat groups and tells the players.
    void spawnGroup(uint32_t index);

    //! \brief Every raid member standing on a tile of a treasury (or a dungeon heart) of a keeper that is an enemy of
    //! the raid takes gold from it until it carries what it can carry (carryCapacity).
    void plunder();

    //! \brief Starts the flight of the leaders whose groups have fallen (the standing members follow them) and ends it
    //! at the gate for the leaders and their followers; a leader who fell during his flight ends it (endFlight).
    void updateLeaders();

    //! \brief RA8b: the fleeing leader of the group fell before the gate; his followers that did not escape stop
    //! fleeing, rejoin their raid group and fight again, and the leader state goes back to none.
    void endFlight(RaidGroupData& group);

    //! \brief Gives a fleeing leader and his followers that did not escape yet their running speed again. The speed of
    //! a creature is not part of a saved game, so a flight that was saved goes on at running speed after loading.
    void restoreFlightSpeed();

    //! \brief The leader reached the gate: he leaves the map with what he carries and the level is lost.
    void escape(RaidGroupData& group, Creature& leader);

    //! \brief A member that follows its fleeing leader reached the gate: it leaves the map with the gold and the items it
    //! carries (they are lost for the keeper) and counts as defeated; the level is not lost by it.
    void escapeMember(RaidGroupData& group, Creature& member);

    //! \brief Forgets the loot bags that are no longer on the map (taken, carried off or gone).
    void forgetMissingLoot();

    //! \brief J7: the member takes a herb bundle that lies on its tile (the bundle leaves the floor, the member holds
    //! it as it holds plundered gold), else walks to the nearest herb bundle it sees and can reach. Only a member that
    //! may hold one more bundle (RaidHerbLoot::mayTake).
    //! \return True when the member takes a bundle or walks to one now (this takes its turn).
    bool doStealHerbs(Creature& creature, Tile* myTile);

    //! \brief Remembers the tile of every standing member that holds herb bundles, and drops the bundles of a member
    //! that fell (dead, imprisoned or won over) on the tile it fell on, so that the keeper's workers can carry them
    //! back to the Alchemy Lab.
    void dropHerbsOfFallen();

    //! \brief Wing 3 J3: the member takes a piece of a keeper's ectoplasm that lies on its tile (the item bag leaves the
    //! floor, the member holds it as it holds a herb bundle; the level script counts it as ectoplasm stolen for that
    //! keeper), else walks to the nearest ectoplasm it sees and can reach. Only a member that may hold one more piece
    //! (RaidEctoplasmLoot::mayTake).
    //! \return True when the member takes ectoplasm or walks to it now (this takes its turn).
    bool doStealEctoplasm(Creature& creature, Tile* myTile);

    //! \brief Remembers the tile of every standing member that holds ectoplasm, and drops the ectoplasm of a member
    //! that fell (dead, imprisoned or won over) on the tile it fell on, as an item of the keeper it was taken from, so
    //! that the keeper's workers can carry it back to the Ghost Room.
    void dropEctoplasmOfFallen();

    //! \brief The member leaves through the gate with its ectoplasm: the pieces are lost for their keepers and the level
    //! script counts them as ectoplasm carried off for each keeper. Returns the pieces carried off.
    uint32_t carryOffEctoplasm(const std::string& member);

    //! \brief True while a raid member stands: alive (unconscious included), on the map or in a keeper's hand, not
    //! imprisoned and not won over by a keeper (a member turned only for a while by a Defector effect still stands).
    //! Dead, imprisoned, converted and escaped members have fallen.
    bool isStanding(const std::string& creatureName) const;

    //! \brief True while a standing raid member is on a tile of the gate room: the gate does not close again on it.
    bool isRaidMemberInGate() const;

    //! \brief True when the creature stands on the gate (a tile of the gate room or near the gate tile).
    bool isAtGate(const Creature& creature) const;

    //! \brief The raid group a spawned member belongs to, nullptr for any other creature.
    const RaidGroupData* findGroupOfSpawned(const std::string& creatureName) const;

    //! \brief The rooms of keepers hostile to the raid that hold gold: treasuries and dungeon hearts.
    std::vector<Room*> plunderableRooms() const;

    //! \brief Sends a chat message to the attacked keeper (to every human keeper when no seat is attacked). The text is a
    //! text reference (Translation::makeReference) that each client shows in its own language.
    void tellKeepers(const std::string& text) const;

    //! \brief Sends the keeper line of the family (SoundRelativeKeeperStatements) to the keepers tellKeepers tells.
    void speakToKeepers(const std::string& family) const;

    GameMap& mGameMap;
    //! \brief True when the level has a gate (and so a raid).
    bool mHasGate;
    //! \brief The tile in the middle of the gate (the central tile of its hero portal room).
    int32_t mGateX;
    int32_t mGateY;
    //! \brief Rotation of the gate model in degrees (0: its front faces -Y).
    double mGateRotation;
    //! \brief Seat of the raid (a hero seat).
    int32_t mRaidSeatId;
    //! \brief Seat whose dungeon the raid attacks (-1: every human keeper loses on an escape, no heart is attacked).
    int32_t mTargetSeatId;
    //! \brief Seconds from the level start to the first group on the campaign difficulty Normal (and outside the
    //! campaign), negative: config RaidCountdownSeconds.
    double mCountdownSeconds;
    //! \brief Seconds from the level start to the first group on the campaign difficulty Hard, negative: config
    //! RaidCountdownSeconds.
    double mCountdownHardSeconds;
    //! \brief Seconds from the level start to the first group on the campaign difficulty Hell, negative: config
    //! RaidCountdownSeconds.
    double mCountdownHellSeconds;
    //! \brief Difficulty set by setDifficulty, nbAI: the difficulty of the campaign. Not saved: a saved game keeps the
    //! difficulty of its campaign level, and the started schedule keeps whether a countdown runs.
    KeeperAIType mDifficulty;
    //! \brief Seconds between two groups, negative: config RaidWaveIntervalSeconds.
    double mIntervalSeconds;
    //! \brief Fallen share before a leader flees, negative: config RaidLeaderEscapeShare.
    double mEscapeShare;
    //! \brief The raid groups in the order of their arrival.
    std::vector<RaidGroupData> mGroups;
    //! \brief True once the schedule was started at the level start.
    bool mStarted;
    //! \brief The arrival schedule.
    RaidRules::Schedule mSchedule;
    //! \brief True once a leader escaped and the level was lost.
    bool mLost;
    //! \brief The rooms each raid member already plundered: (creature name, room name).
    std::set<std::pair<std::string, std::string> > mPlundered;
    //! \brief Names of the item bags fallen keeper creatures dropped that raid members may loot.
    std::set<std::string> mLoot;
    //! \brief The herb bundles the raid members hold and the herb units carried off through the gate (J7).
    RaidHerbLoot mHerbLoot;
    //! \brief The ectoplasm the raid members hold and the pieces carried off through the gate (wing 3 J3).
    RaidEctoplasmLoot mEctoplasmLoot;
    //! \brief Transient: true once the gate room shows the gate model in this game.
    bool mGateShown;
    //! \brief Transient: true once the bonus level message was logged.
    bool mBonusLogged;
};

#endif // RAIDMANAGER_H
