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

#ifndef PLAYER_H
#define PLAYER_H

#include <OgrePrerequisites.h>

#include <map>
#include <string>
#include <vector>
#include <cstdint>

class Creature;
class GameMap;
class GameEntity;
class ODPacket;
class Skill;
class Seat;
class Tile;

enum class CreatureActionType;
enum class EventShortNoticeType : int32_t;
enum class GameEntityType;
enum class SpellType;

enum class PlayerEventType
{
    nullType,
    fight
};

ODPacket& operator<<(ODPacket& os, const PlayerEventType& type);
ODPacket& operator>>(ODPacket& is, PlayerEventType& type);

//! Class that represents the events where the player can zoom
class PlayerEvent
{
public:
    PlayerEvent() :
        mType(PlayerEventType::nullType),
        mTile(nullptr),
        mTimeRemain(0.0)
    {
    }

    PlayerEvent(PlayerEventType type, Tile* tile, Ogre::Real timeRemain) :
        mType(type),
        mTile(tile),
        mTimeRemain(timeRemain)
    {
    }

    inline PlayerEventType getType() const
    { return mType; }

    inline Tile* getTile() const
    { return mTile; }

    inline float getTimeRemain() const
    { return mTimeRemain; }

    inline void setTimeRemain(float timeRemain)
    { mTimeRemain = timeRemain; }

    static PlayerEvent* getPlayerEventFromPacket(GameMap* gameMap, ODPacket& is);
    static void exportPlayerEventToPacket(PlayerEvent* event, GameMap* gameMap, ODPacket& is);

protected:
    void exportToPacket(GameMap* gameMap, ODPacket& os);
    void importFromPacket(GameMap* gameMap, ODPacket& is);

private:
    PlayerEventType mType;
    Tile* mTile;
    float mTimeRemain;
};

class PlayerSpellData
{
public:
    PlayerSpellData(uint32_t cooldownNbTurnPending, float cooldownTimePendingTurn) :
        mCooldownNbTurnPending(cooldownNbTurnPending),
        mCooldownTimePendingTurn(cooldownTimePendingTurn)
    {}

    uint32_t mCooldownNbTurnPending;
    float mCooldownTimePendingTurn;
};

/*! \brief The player class contains information about a human, or computer, player in the game.
 *
 * When a new player joins a game being hosted on a server the server will
 * allocate a new Player structure and fill it in with the appropriate values.
 * Its relevant information will then be sent to the other players in the game
 * so they are aware of its presence.
 */
class Player
{
    friend class Seat;
public:
    enum class Direction
    {
        left = -1,
        right = 1
    };

    Player(GameMap* gameMap, int32_t id);

    //! \brief Squared tile distance below which two events of the same type count as the same place (the fight-marker
    //! distance of the event notifications).
    static int getMinDistEventSquared();

    inline int32_t getId() const
    { return mId; }

    const std::string& getNick() const
    { return mNickname; }

    Seat* getSeat()
    { return mSeat; }

    const Seat* getSeat() const
    { return mSeat; }

    void setNick (const std::string& nick)
    { mNickname = nick; }

    //! \brief A simple accessor function to return the number of creatures
    //! this player is holding in his/her hand that belongs to seat seat.
    //! If seat is nullptr, then returns the total number of creatures
    unsigned int numCreaturesInHand(const Seat* seat = nullptr) const;
    unsigned int numObjectsInHand() const;

    //! \brief Plays the sound of the hand of the local keeper that picks up (pickedUp) or drops gold, an item bag or a
    //! hen; other entities have no hand sound here.
    void playHandSound(const GameEntity* entity, bool pickedUp);

    /*! \brief Check to see if it is the user or another player picking up the creature and act accordingly.
     *
     * This function takes care of all of the operations required for a player to
     * pick up an object (creature, treasury, ...).  If the player is the user we need to move the creature
     * oncreen to the "hand" as well as add the creature to the list of creatures
     * in our own hand, this is done by setting moveToHand to true.  If move to
     * hand is false we just hide the creature (and stop its AI, etc.), rather than
     * making it follow the cursor.
     * On the server the hand limit of a campaign level can refuse a fighting creature (see isHandLimitPickupAllowed).
     */
    void pickUpEntity(GameEntity *entity);

    //! \brief Hand limit of a campaign level (HL1), server side: true when this keeper may pick up the entity now.
    //! In a campaign level a keeper holds at most HandLimitFighters fighting creatures (not Zivs, not prisoners) at
    //! once and picks up no fighting creature while the cooldown after the last drop of one runs. Outside of a
    //! campaign level (skirmish, multiplayer) and on the client every pickup is allowed.
    bool isHandLimitPickupAllowed(const GameEntity* entity) const;

    //! \brief Number of fighting creatures (creatures that are not Zivs and not prisoners) in the hand.
    unsigned int numFightingCreaturesInHand() const;

    //! \brief Seconds left of the hand cooldown after the last drop of a fighting creature in a campaign level.
    inline double getHandCooldownSeconds() const
    { return mHandCooldownSeconds; }

    //! \brief Sets the seconds left of the hand cooldown (after a drop, when a saved game is loaded, on the client when
    //! the server sends it); a negative or invalid value is 0. On the server a human keeper's client is told (HL2).
    void setHandCooldownSeconds(double seconds);

    //! \brief Lets the given game seconds pass for the hand cooldown (server upkeep, and each turn on the client
    //! so that the hand shows the time left).
    void advanceHandCooldown(double seconds);

    //! \brief Tells a human keeper why the pickup of the entity was refused (hand full or cooldown) with a short
    //! message and resends the cooldown (HL2). Server side only; computer keepers get nothing.
    void notifyHandLimitRefusal(const GameEntity* entity);

    //! \brief True while the hand limit applies: a campaign level is played on the server (or the raid simulation
    //! switched it on, see setHandLimitForced).
    bool isHandLimitActive() const;

    //! \brief Debug tool only (RaidSimulation, --raid-sim-hand-limit): the hand limit applies on the server although
    //! no campaign is active, so that the headless simulation of a campaign level measures it. Off by default.
    static void setHandLimitForced(bool forced);

    //! \brief Restores ordered held entities from a save without repeating pickup effects.
    void restoreObjectsInHand(const std::vector<GameEntity*>& entities);

    //! \brief Check to see the first object in hand can be dropped on Tile t and do so if possible.
    bool isDropHandPossible(Tile *t, unsigned int index = 0);

    //! Returns the held object's index, or the hand size if it is not held.
    unsigned int getHandIndex(GameEntityType type, const std::string& name) const;

    //! \brief Drops the creature on tile t. Returns the dropped creature
    void dropHand(Tile *t, unsigned int index = 0);

    //! \brief Removes an entity from the hand without dropping it on the map.
    void removeEntityFromHand(GameEntity* entity);

    //! \brief Redeems an own worker dropped on the tile of a living own dungeon heart: the worker
    //! is removed from the game and half of the summoning price (current worker count) is paid
    //! back in mana. Returns true when the drop was redeemed.
    bool redemWorkerInHeart(GameEntity* entity, Tile* tile);

    void rotateHand(Direction d);

    //! \brief Clears all creatures that a player might have in his hand
    void clearObjectsInHand();

    //! \brief Clears all creatures that a player might have in his hand
    void notifyNoMoreDungeonTemple();

    //! \brief Called on the server when the game duration of a skirmish has run out: this player loses
    //! without a destroyed heart (no conqueror, heart position unknown).
    void notifyTimeUp();

    //! \brief Sends the debriefing counters of every seat with a player to this (human) player.
    //! Server side only. levelWon tells how the level ended for this player.
    void sendLevelStatistics(bool levelWon);

    inline bool getIsHuman() const
    { return mIsHuman; }

    //! \brief True while the owner has requested live merchant stock updates.
    bool getMerchantWindowOpen() const { return mMerchantWindowOpen; }
    //! \brief Updates the owner's live merchant-window subscription.
    void setMerchantWindowOpen(bool open) { mMerchantWindowOpen = open; }

    inline void setIsHuman(bool isHuman)
    { mIsHuman = isHuman; }

    inline const std::vector<GameEntity*>& getObjectsInHand()
    { return mObjectsInHand; }

    //! \brief True when the keeper line of the family may be sent to this player at the given turn, that is when it was
    //! not sent within its repeat pause (KeeperLines::getRepeatPauseSeconds); the turn is then remembered.
    bool takeKeeperLineTurn(const std::string& family, int64_t turn);

    inline bool getHasLost() const
    { return mHasLost; }

    //! \brief Remembers who destroyed this player's dungeon heart and where it stood. Called by the
    //! heart room when its health reaches 0 (the heart object is removed shortly after). Use -1 for unknown values.
    inline void recordHeartDestroyed(int32_t conquerorSeatId, int32_t heartTileX, int32_t heartTileY)
    {
        mConquerorSeatId = conquerorSeatId;
        mDefeatHeartTileX = heartTileX;
        mDefeatHeartTileY = heartTileY;
    }

    //! \brief Notify the player is fighting
    //! Should be called on the server game map for human players only. tile represents
    //! the place where the fight is happening and player is the Player actually fighting
    void notifyTeamFighting(Player* player, Tile* tile);

    //! \brief Notify the player that they are not skill anything
    //! Should be called on the server game map for human players only
    void notifyNoSkillInQueue();

    //! \brief Notify the player that he has no worker
    void notifyNoWorker();

    //! \brief Notify the player that no treasury tiles are available for gold storage
    //! Should be called on the server game map for human players only
    void notifyNoTreasuryAvailable();

    //! \brief Notify the player that a creature cannot find a bed
    void notifyCreatureCannotFindBed(Creature& creature);

    //! \brief Notifies the player that a creature cannot find food using its client profile name. hatcheryEmpty is true
    //! when the creature stands at a hatchery without a chicken left: the keeper then says that the hatchery is empty.
    void notifyCreatureCannotFindFood(Creature& creature, bool hatcheryEmpty = false);

    //! \brief Notify the player that a build or purchase failed for lack of gold
    //! Should be called on the server game map
    void notifyNotEnoughGold();

    //! \brief Notify the player that one of their creatures has died
    //! Should be called on the server game map
    void notifyCreatureKilled(Creature& creature);

    //! \brief Sends an owner creature notice whose name is resolved from the client profile; the suffix is a text
    //! reference (Translation::makeReference) whose text goes after the name.
    void notifyCreatureEvent(Creature& creature, const std::string& suffix);
    //! \brief Tells a human keeper that an infirmary cannot heal because mana is missing.
    void notifyInfirmaryEvent();
    //! \brief Sends a profile-named creature notice while preserving its original event category.
    void notifyCreatureEvent(Creature& creature, const std::string& suffix, EventShortNoticeType noticeType);

    //! \brief Notify the player that a new creature type is now attracted to the dungeon
    //! Should be called on the server game map
    void notifyNewCreatureType(const std::string& creatureClassName);

    //! \brief The kinds of dirt notice a keeper gets.
    enum class DirtEventKind
    {
        //! A creature found no toilet and relieved itself on the floor.
        relieved,
        //! A room reached dirt stage 3.
        roomFilthy
    };

    //! \brief Tells a human keeper about dirt: "<Creature> found no toilet and relieved itself." or "Your <room> is
    //! filthy.". At most one dirt notice is sent per DirtNoticeSeconds (global.cfg); the others are dropped.
    //! Should be called on the server game map.
    //! \param kind What happened.
    //! \param roomName The name of the room for roomFilthy as a text reference, for example
    //! RoomManager::getRoomNameReference() (not used for relieved).
    //! \param creature The creature for relieved (not used for roomFilthy), may be nullptr otherwise.
    void notifyDirtEvent(DirtEventKind kind, const std::string& roomName, Creature* creature);

    //! \brief Tells a human keeper that creatures are thirsty and there is no tavern: "Your creatures are thirsty
    //! and you have no tavern.". Called when a creature of the keeper has thirst 100. Nothing is sent while the
    //! keeper has a tavern; at most one notice is sent per TavernNoticeSeconds (global.cfg), the others are dropped.
    //! Should be called on the server game map.
    void notifyTavernEvent();

    void fireEvents();

    //! \brief Called on client side to update the current list of events. Note that
    //! the time remaining of PlayerEvent class is not relevant on client side
    void updateEvents(const std::vector<PlayerEvent*>& events);

    //! \brief Get the next event. After index. If index > events size, the first one is
    //! sent. When the function returns, index is set to the index of the returned event
    //! and it returns the PlayerEvent if any (nullptr is none).
    //! Note that on client side, PlayerEvent::mTimeRemain is not relevant
    const PlayerEvent* getNextEvent(uint32_t& index) const;

    //! \brief Marks the tiles for digging and send the refresh event to concerned player if human
    void markTilesForDigging(bool marked, const std::vector<Tile*>& tiles, bool asyncMsg);

    //! \brief Marks or unmarks places beyond the map edge for digging (human players only). Such a place behaves like
    //! an undiscovered tile that is never discovered: it reveals nothing and gives no dig work. The player is told
    //! about the places whose mark changed.
    void markEdgePlacesForDigging(bool marked, const std::vector<std::pair<int, int> >& places, bool asyncMsg);

    //! \brief Tells the client of this player that the given places beyond the map edge are (un)marked.
    void notifyEdgePlacesMarked(bool marked, const std::vector<std::pair<int, int> >& places, bool asyncMsg);

    //! \brief Gets the spell cooldown in turns for the given spell
    uint32_t getSpellCooldownTurns(SpellType spellType) const;

    //! \brief Gets the spell cooldown as a smooth value 0 being no cooldown and 1
    //! max cooldown for the given spell
    float getSpellCooldownSmooth(SpellType spellType) const;
    float getSpellCooldownSmoothTime(SpellType spellType) const;

    void setSpellCooldownTurns(SpellType spellType, uint32_t cooldown);

    //! \brief Called each turn, it should handle Player upkeep on server side
    void upkeepPlayer(double timeSinceLastUpkeep);

    //! \brief Decreases cooldown for all spells. Used on both server and client sides
    void decreaseSpellCooldowns();

    //! \brief Called each time a frame is displayed. Called on client side
    void frameStarted(float timeSinceLastFrame);

    //! \brief Called when a worker picks up a new action
    void notifyWorkerAction(Creature& worker, CreatureActionType actionType);
    void notifyWorkerStopsAction(Creature& worker, CreatureActionType actionType);

    //! \brief Name of the creature the player currently possesses, empty if none.
    //! Used on both server and client sides.
    inline const std::string& getPossessedCreatureName() const
    { return mPossessedCreatureName; }

    //! \brief Remembers the name of the creature the player possesses, an empty name means none
    inline void setPossessedCreatureName(const std::string& name)
    { mPossessedCreatureName = name; }

    //! \brief True if the player currently possesses a creature
    inline bool isPossessing() const
    { return !mPossessedCreatureName.empty(); }

    //! \brief Returns how many workers are doing the given action
    uint32_t getNbWorkersDoing(CreatureActionType actionType) const;

    //! \brief Returns how many known tiles this player has marked for digging
    uint32_t getNbMarkedTiles() const;


private:
    //! \brief Sends the seconds left of the hand cooldown to the client of a human keeper (server side only, HL2).
    void notifyHandCooldown();

    //! \brief Shared part of the defeat: chat messages, sounds, defeat sequence and statistics
    //! \param hasTeamLost true when no dungeon temple of the team is left, so the whole team has lost
    void notifyDefeat(bool hasTeamLost);

    //! \brief Player ID is only used during seat configuration phase
    //! During the game, one should use the seat ID to identify a player because
    //! every AI player has an id = 0.
    //! ID is unique only for human players
    int32_t mId;

    GameMap* mGameMap;
    Seat *mSeat;

    //! \brief The nickname used in chat, etc.
    std::string mNickname;

    //! \brief The creature the player has got in hand.
    std::vector<GameEntity*> mObjectsInHand;

    //! True: player is human. False: player is a computer/inactive.
    bool mIsHuman;

    //! \brief This counter tells for how much time is left before considering
    //! the player should be notified again that he has not queued a skill.
    float mNoSkillInQueueTime;

    //! \brief This counter tells for how much time is left before considering
    //! the player should be notified again that he has no worker.
    float mNoWorkerTime;

    //! \brief This counter tells for how much time is left before considering
    //! the player should be notified again that he has no free space to store gold.
    float mNoTreasuryAvailableTime;

    //! \brief This counter tells how much time is left before considering
    //! the player should be notified again that a creature cannot find place in a dormitory.
    float mCreatureCannotFindBed;

    //! \brief This counter tells how much time is left before considering
    //! the player should be notified again that a creature cannot find place in a hatchery.
    float mCreatureCannotFindFood;

    //! \brief Time left before the player is told again that gold is missing for a purchase.
    float mNotEnoughGoldTime;

    //! \brief Seconds left before the player gets another dirt notice (see notifyDirtEvent).
    float mDirtNoticeTime;

    //! \brief Seconds left before the player gets another notice that creatures are thirsty and there is no
    //! tavern (see notifyTavernEvent).
    float mTavernNoticeTime;

    //! \brief Time left before the player is told again that a creature has died.
    float mCreatureKilledTime;

    //! \brief The turn each keeper line family was last sent to this player (see takeKeeperLineTurn).
    std::map<std::string, int64_t> mKeeperLineTurns;

    bool mHasLost;
    //! \brief Server-side subscription to live merchant stock, reset with a new player.
    bool mMerchantWindowOpen = false;

    //! \brief Seat id that dealt the final blow to the heart, and the heart centre tile. -1 if unknown.
    //! Filled on the server by recordHeartDestroyed and sent with the playerDefeated notification.
    int32_t mConquerorSeatId;
    int32_t mDefeatHeartTileX;
    int32_t mDefeatHeartTileY;

    //! \brief List of tiles there is an event on. Used on client and server
    std::vector<PlayerEvent*> mEvents;

    //! \brief Cooldown for every spells. Used on client and server.
    //! the first value is the cooldown in turn. The second is the smooth time (set to
    //! 1 turn duration at each refresh)
    //! Note that the second value is used on client side only
    std::vector<PlayerSpellData> mSpellsCooldown;

    //! \brief Used to know what the workers are doing. That will help to change
    //! probability to choose the action to do
    std::vector<uint32_t> mWorkersActions;

    //! \brief The creature the player possesses. Empty if none
    std::string mPossessedCreatureName;

    //! \brief Seconds left of the hand cooldown after the last drop of a fighting creature in a campaign level (HL1).
    //! Server side only; saved with the seat ([HandCooldown]).
    double mHandCooldownSeconds;

    //! \brief Whether this owner is viewing laboratory information.
    bool mLabWindowOpen = false;
public:
    //! \brief Returns whether owner-only laboratory updates have been requested.
    bool getLabWindowOpen() const { return mLabWindowOpen; }
    //! \brief Enables or stops continuing owner-only laboratory updates.
    void setLabWindowOpen(bool open) { mLabWindowOpen = open; }
private:

    //! \brief A simple mutator function to put the given entity into the player's hand,
    //! note this should NOT be called directly for creatures on the map,
    //! for that you should use the correct function like pickUpEntity() instead.
    void addEntityToHand(GameEntity *entity);
};

#endif // PLAYER_H
