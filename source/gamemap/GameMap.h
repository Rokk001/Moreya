/*!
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

#ifndef GAMEMAP_H
#define GAMEMAP_H

#include "entities/GameEntity.h"
#include "gamemap/SandboxMode.h"
#include "gamemap/SelectionEntityWanted.h"
#include "gamemap/TileContainer.h"
#include "gamemap/TileDirtSync.h"
#include "ai/AIManager.h"
#include "rooms/WallTorches.h"
#include "game/CreatureRelationships.h"

#include <memory>

class LevelScript;
class CombatGroupManager;
class RaidManager;

#ifdef __MINGW32__
#ifndef mode_t
#include <sys/types.h>
#endif //mode_t
#endif //mingw32

#include <cstdint>
#include <iosfwd>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>

#include <Ogre.h>

class Building;
class Tile;
class Creature;
class CreatureRelationships;
class GameEntity;
class Player;
struct AiEvent;
class Trap;
class Seat;
class Goal;
class MapLight;
class MovableGameEntity;
class CreatureDefinition;
class Weapon;
class ItemDefinition;
class ItemInstance;
enum class Quality : int32_t;
class CreatureMood;
class RenderedMovableEntity;
class Room;
class RoomMerchant;
class Spell;
class TileSet;
class TileSetValue;

//! \brief One item a campaign bonus level unlocked that still waits for a free table at the merchant of its seat.
//! Each one is put up for sale once per map.
struct CampaignMerchantGood
{
    //! \brief Seat whose merchant sells the item
    int mSeatId;
    //! \brief Quality the item is created in
    Quality mQuality;
    //! \brief Id of the item line in config/items.cfg
    std::string mItemId;
};


enum class GameEntityType;
enum class FloodFillType;
enum class KeeperAIType;
enum class RoomType;
enum class SkillType;
enum class SpellType;
enum class TrapType;
enum class TileVisual;


typedef std::map<TileVisual,std::map<int,float>> HighMap;



enum class SelectionTileAllowed
{
    groundClaimedOwned,
    groundClaimedAllied,
    groundClaimedNotEnemy, // allied + not claimed
    groundTiles
};

/*! \brief The class which stores the entire game state on the server and a subset of this on each client.
 *
 * This class is one of the key classes in the OpenDungeons game.  The map
 * itself, consisting of tiles and rooms, as well as any creatures and items in
 * the game are managed by an instance of the game map.  The game map can also
 * be queried by other subroutines to answer basic questions like "what is the
 * sortest path between two tiles" or "what creatures are in some particular
 * tile".
 */
class GameMap: public TileContainer
{

friend class RenderManager;
friend class ODServer;
    
public:
    //! \brief Creates an empty game map with an empty level script.
    //! \param isServerGameMap True for the map of the server, false for the one of a client.
    //! \param nt The kind of tile node the map uses.
    GameMap(bool isServerGameMap, NodeType nt = NodeType::MTILES_NODE);
    virtual ~GameMap();

    std::string serverStr();

    bool refreshTilesBlock(unsigned int, unsigned int, unsigned int, unsigned int, NodeType);
    //! \brief Tells whether the game map is currently used for the map editor mode
    //! or for a standard game session.
    //! \note This function has got the noticeable role to keep the separation between the client
    //! and the server game maps clean, by not calling client related code when acting
    //! as a server game and vice versa.
    bool isInEditorMode() const;

    //! \brief Load a level file (Part of the resource paths)
    //! \returns whether the file loaded correctly
    //! \param strictOfficialCheck True (multiplayer, and the default): a changed shipped level is always rejected.
    //! False: a developer build loads a changed shipped level (single player and editor).
    bool loadLevel(const std::string& levelFilepath, bool strictOfficialCheck = true);

    //! \brief Setup the map memory to fit the given size.
    //! This methods also puts default (dirt) tiles on the new map.
    //! \returns whether the map could be created.
    bool createNewMap(int sizeX, int sizeY);

    //! \brief Set every tiles fullness and neighbors list
    //! Used when loading a map to setup the initial tile state.
    void setAllFullnessAndNeighbors();

    //! \brief set proper mPosition for all Tiles
    void setProperPositions();

    //! \brief Creates meshes for all the tiles, creatures, rooms, traps and lights stored in this GameMap.
    //! On the server it also applies the pending relationship states once the creature definitions are set up, and
    //! continues the possessions AI keepers were running when the game was saved. Before that the server reinforces
    //! the earth wall corners the loaded map already shows (reinforceWallCornersOnLoad).
    void createAllEntities();

    //! \brief Keeps the relationship states read from a saved game until createAllEntities applies them.
    //! A state can only be applied to a creature whose definition is set up, which happens after the level is read.
    void setPendingRelationshipStates(const std::vector<RelationshipCreatureState>& states);

    //! \brief Applies the pending relationship states to the creatures on the map and forgets them.
    void applyPendingRelationshipStates();

    //! \brief Destroyes meshes for all the tiles, creatures, rooms, traps and lights stored in this GameMap.
    void destroyAllEntities();

    //! \brief Clears the mesh and deletes the data structure for all the tiles, creatures, classes, and players in the GameMap.
    virtual void clearAll();

    //! \brief Clears the mesh and deletes the data structure for all the creatures in the GameMap.
    void clearCreatures();

    //! \brief Adds the address of a new creature to be stored in this GameMap.
    //! \brief Registers a fresh creature without inheriting unfinished movement or lethal-shot credit from a reused name.
    void addCreature(Creature *c);

    //! \brief Removes the creature from the game map but does not delete its data structure.
    void removeCreature(Creature *c);

    /** \brief Adds the given entity to the queue to be deleted at the end of the turn. */
    void queueEntityForDeletion(GameEntity *ge);

    /** \brief Adds the given map light to the queue to be deleted at the end of the turn. */
    void queueMapLightForDeletion(MapLight *ml);

    //! \brief Returns a pointer to the creature whose name matches name or
    //! nullptr if it is not found
    Creature* getCreature(const std::string& cName) const;

    inline bool getIsFOWActivated() const
    { return mIsFOWActivated; }

    //! \brief True if the creature relationships option is switched on for this game. When it
    //! is off, nothing about relationships exists and no relationship code does anything.
    inline bool isRelationshipsEnabled() const
    { return mCreatureRelationships != nullptr; }

    //! \brief The relationships of this game or nullptr if the option is off.
    inline CreatureRelationships* getCreatureRelationships() const
    { return mCreatureRelationships; }

    //! \brief Switches the creature relationships option on (an empty table is created with the
    //! values of config/relationships.cfg) or off (the table is deleted).
    void setRelationshipsEnabled(bool enabled);

    //! \brief Gender ("Male", "Female" or empty) of the creature with the given name. Used by the
    //! relationships to decide which pairs can become lovers.
    std::string getCreatureGender(const std::string& creatureName) const;

    //! \brief Server side. Sends the tier changes recorded since the last call to the keepers
    //! the creatures belong to.
    void sendRelationshipTierChanges();

    //! \brief Server side: every few turns, nemesis pairs that are close and idle may start a brawl.
    void checkRelationshipBrawls();

    //! \brief Lets the rampaging creatures start brawls with own creatures (also when the relationships are off).
    void checkRampageBrawls();

    //! \brief Server side. Sends every tier that is not neutral to the player of the given seat.
    void sendRelationshipTiers(Seat* seat);

    //! \brief The wall torches. On the server this is the authoritative list the placement computed (see
    //! WallTorches), on a client it is exactly the list the server sent to the local player (only torches
    //! on tiles the player has seen). Keyed by WallTorches::getKey, so iteration order is stable.
    //! The clients only show the torches; the server list is also what the lit check of a room reads.
    const std::map<uint32_t, WallTorch>& getWallTorches() const
    { return mWallTorches; }

    //! \brief Server side. Follows the dirt of the floor tiles and of the rooms for the cosmetic event tileDirt.
    inline TileDirtSync& getTileDirtSync()
    { return mTileDirtSync; }

    //! \brief Client side. Counts the changes of getWallTorches(), so that a display can see cheaply
    //! whether the list changed since it last read it.
    uint32_t getWallTorchesVersion() const
    { return mWallTorchesVersion; }

    //! \brief Server side. Tells that a wall, its reinforcement, a room or a room object changed, so the
    //! torches are computed again on the next turn.
    void markWallTorchesDirty()
    { mWallTorchesDirty = true; }

    //! \brief Server side. Reinforces for the seat every earth wall corner that the claim of the tile completes
    //! (see WallCorners): the corner belongs to the seat at once, without a worker. A corner reinforced here does
    //! not look for further corners itself. Nothing happens in the editor.
    void reinforceWallCornersAfterClaim(Tile* tile, Seat* seat);

    //! \brief Server side. Reinforces every earth wall corner that the loaded level or saved game already shows
    //! (see WallCorners), each for the keeper who owns its two walls. Nothing happens in the editor.
    void reinforceWallCornersOnLoad();

    //! \brief Server side, once per turn. Computes the torches again if needed and sends the changes
    //! (the whole list the first time) to each human player: only torches on tiles the player has seen.
    void updateWallTorches();

    //! \brief Server side. Makes the next updateWallTorches send the whole list to the seat again
    //! (a client that joined or loaded).
    void resetWallTorchesSent(Seat* seat);

    //! \brief Client side. Applies a ServerNotificationType::wallTorches message to getWallTorches().
    void updateWallTorchesFromPacket(ODPacket& is);

    //! \brief Returns a vector containing all the creatures controlled by the given seat.
    std::vector<Creature*> getCreaturesByAlliedSeat(const Seat* seat) const;
    std::vector<Creature*> getCreaturesBySeat(const Seat* seat) const;

    inline const std::vector<Creature*>& getCreatures() const
    { return mCreatures; }

    Creature* getWorkerToPickupBySeat(Seat* seat);
    Creature* getFighterToPickupBySeat(Seat* seat);

    //! \brief Animated objects related functions.
    void addAnimatedObject(MovableGameEntity *a);
    void removeAnimatedObject(MovableGameEntity *a);
    MovableGameEntity* getAnimatedObject(const std::string& name) const;

    void addClientUpkeepEntity(GameEntity* entity);
    void removeClientUpkeepEntity(GameEntity* entity);

    void addActiveObject(GameEntity* a);
    void removeActiveObject(GameEntity* a);

    //! \brief Deletes the data structure for all the creature classes in the GameMap.
    void clearClasses();

    //! \brief Deletes the data structure for all the weapons in the GameMap.
    void clearWeapons();

    /*! \brief Adds the address of a new class description to be stored in this GameMap.
     *
     * The class descriptions take the form of a creature data structure with most
     * of the data members filled in.  This class structure is then copied into the
     * data structure of new creatures that are added who are of this class.  The
     * copied members include things like HP, mana, etc, that are the same for all
     * members of that class.  Creature specific things like location, etc. are
     * then filled out for the individual creature.
     */
    void addClassDescription(const CreatureDefinition *c);

    //! \brief Returns a pointer to the first class description whose 'name' or index parameter matches the query.
    //! A name of a removed creature class that older savegames and levels may still contain gives the class
    //! description of its successor (NameAliases::resolveCreatureClass).
    const CreatureDefinition* getClassDescription(int index);
    const CreatureDefinition* getClassDescription(const std::string& className);
    //! \brief Returns the class description to tune with the data of a level, creating it when the class is unknown.
    //! The tuning of a removed creature class goes to its successor.
    CreatureDefinition* getClassDescriptionForTuning(const std::string& name);

    //! \brief Returns the class name a creature of a savegame or level is loaded as: the name itself when it is a
    //! class of this map (or unknown), the successor when it names a removed class whose successor is a class of
    //! this map.
    std::string resolveClassName(const std::string& className);

    //! \brief Returns the class name a creature or ghost of a savegame or level is loaded as: resolveClassName, and
    //! while the loader reads a file written before the current creature roster also the side rule of its seat
    //! (NameAliases::resolveOldCreatureClassForSide; a keeper-side or rogue record of the class that moved to the hero
    //! side gets its successor when the map has that class).
    std::string resolveLoadedClassName(const std::string& className, const Seat* seat);

    //! \brief Set by the level loader while it reads the creatures of a file written before the current creature
    //! roster (a file without the CreatureRoster line in its [Info] block): their classes are then also mapped by
    //! the side of their seat (NameAliases::resolveOldCreatureClassForSide).
    inline void setLoadingOldRosterCreatures(bool loading)
    { mLoadingOldRosterCreatures = loading; }

    //! \brief True while the level loader reads the creatures of a file written before the current creature roster.
    inline bool isLoadingOldRosterCreatures() const
    { return mLoadingOldRosterCreatures; }

    //! \brief Returns the total number of class descriptions stored in this game map.
    unsigned int numClassDescriptions();

    void saveLevelClassDescriptions(std::ofstream& levelFile);

    void addWeapon(const Weapon* weapon);
    const Weapon* getWeapon(int index);
    const Weapon* getWeapon(const std::string& name);
    Weapon* getWeaponForTuning(const std::string& name);
    uint32_t numWeapons();
    void saveLevelEquipments(std::ofstream& levelFile);

    //! \brief Adds an item definition; clients own received definitions, servers share configuration definitions.
    void addItemDefinition(const ItemDefinition* definition);
    //! \brief Finds an item line sent by the server or loaded from configuration.
    const ItemDefinition* getItemDefinition(const std::string& id) const;
    //! \brief Returns all item definitions in their catalogue order.
    const std::vector<const ItemDefinition*>& getItemDefinitions() const { return mItemDefinitions; }
    //! \brief Returns the first weapon item line of a creature class (the line that names the class as its Creature),
    //! nullptr when the class has none; it carries the creature advantage of the class's own weapon.
    const ItemDefinition* getCreatureWeaponItem(const std::string& className) const;
    //! \brief Releases client definitions and resets the map-wide Epic registry and the campaign items waiting for
    //! the merchant.
    void clearItemDefinitions();
    //! \brief Rolls a matching item uniformly among the lines of the quality; an Epic may exist several times.
    //! A creature class name limits the roll to the weapon item lines of that creature.
    std::unique_ptr<ItemInstance> rollItem(Quality quality, const std::string& slot = std::string(),
        const std::string& weaponClass = std::string(), const std::string& path = std::string(),
        const std::string& creature = std::string());
    //! \brief Advances the running Epic serial past a loaded Epic; an Epic line may exist several times in a map.
    void registerEpic(const ItemInstance& item);
    //! \brief Allocates the serial of a server-created fixed Epic line.
    uint32_t allocateEpicSerial() { return mNextEpicSerial++; }
    //! \brief Campaign: an item unlocked by a bonus level is put up for sale once at the merchant of the seat in
    //! this map, as soon as the seat's merchant has a free table.
    void addCampaignMerchantGood(int seatId, Quality quality, const std::string& itemId);
    //! \brief Campaign: moves the unlocked items that wait for the seat of the room onto its free tables. An Epic
    //! waits while another instance of its line exists in the map. Server side only, called by the room upkeep.
    void stockCampaignMerchantGoods(RoomMerchant& room);
    //! \brief The unlocked campaign items that still wait for a merchant table
    const std::vector<CampaignMerchantGood>& getCampaignMerchantGoods() const { return mCampaignMerchantGoods; }
    //! \brief Reads one "CampaignMerchant" line of a saved game's Info block. Returns false if the line is another one.
    bool importCampaignMerchantInfoLine(const std::string& line);
    //! \brief Writes one "CampaignMerchant" Info line per waiting item (nothing when none waits).
    void exportCampaignMerchantInfo(std::ostream& os) const;
    //! \brief Caches living aura givers by seat at the beginning of a turn.
    void updateItemAuraGivers();
    //! \brief Returns a nearby same-seat aura sum for GuardWall or Rally.
    double getItemAura(const Creature& receiver, const std::string& effect) const;

    //! \brief Calls the deleteYourself() method on each of the rooms in the game map as well as clearing the vector of stored rooms.
    void clearRooms(NodeType nt = NodeType::MTILES_NODE);

    //! \brief Simple mutators method to add/remove the given Room to the GameMap.
    void addRoom(Room *r);
    void removeRoom(Room *r);

    //! \brief A simple accessor method to return the given Room.
    Room* getRoom(int index);

    //! \brief A simple accessor method to return the number of Rooms stored in the GameMap.
    inline const std::vector<Room*>& getRooms() const
    { return mRooms; }

    std::vector<Room*> getRoomsByType(RoomType type) const;
    std::vector<Room*> getRoomsByTypeAndSeat(RoomType type,
                        const Seat* seat);
    std::vector<const Room*> getRoomsByTypeAndSeat(RoomType type,
                          const Seat* seat) const;
    unsigned int numRoomsByTypeAndSeat(RoomType type,
                      const Seat* seat) const;
    std::vector<Room*> getReachableRooms(const std::vector<Room*> &vec,
                       Tile *startTile, const Creature* creature);
    std::vector<Building*> getReachableBuildingsPerSeat(Seat* seat,
        Tile *startTile, const Creature* creature);
    Room* getRoomByName(const std::string& name);
    Trap* getTrapByName(const std::string& name);

    //! \brief Traps related functions.
    void clearTraps(NodeType nt = NodeType::MDTC_NODE);
    void addTrap(Trap *t);
    void removeTrap(Trap *t);
    inline const std::vector<Trap*>& getTraps() const
    { return mTraps; }
    //! \brief Moves the trap with the given name one place earlier or later in the
    //! production order of the seat, skipping traps of other seats and traps that need
    //! no more crafted items. Returns false (and changes nothing) if the trap is not a
    //! pending trap of the seat, is already first/last, or this is not the server map
    //! in a running game.
    bool moveTrapProductionOrder(Seat* seat, const std::string& name, bool earlier);

    //! \brief Map Lights related functions.
    void clearMapLights();
    void addMapLight(MapLight *m);
    void removeMapLight(MapLight *m);
    MapLight* getMapLight(const std::string& name) const;
    inline const std::vector<MapLight*>& getMapLights() const
    { return mMapLights; }

    //! \brief Deletes the data structure for all the players in the GameMap.
    void clearPlayers();

    //! \brief Adds a pointer to a player structure to the players stored by this GameMap
    bool addPlayer(Player *player);

    //! \brief Assigns an ai to the chosen player
    bool assignAI(Player& player, KeeperAIType aiType);
    //! \brief Returns the manager-owned controller for the given player.
    BaseAI* getAI(const Player& player) const { return mAiManager.getAI(player); }

    //! \brief Forwards a server event to the player's AI, if any.
    void notifyAi(Player& player, const AiEvent& event);

    //! \brief The most claimed tiles (heart tiles not counted) that give mana income to a seat.
    double getManaIncomeTilesCap() const;
    //! \brief Seconds left until the next payday.
    double getTimeToPayDay() const;

    //! \brief Returns the game seconds the last turn took (the leave clock and the rampage of the creatures count them).
    inline double getLastTurnSeconds() const
    { return mLastTurnSeconds; }

    //! \brief Returns a pointer to the player structure stored by this GameMap whose name matches pName.
    Player* getPlayer(const std::string& cName) const;

    inline const std::vector<Player*>& getPlayers() const
    { return mPlayers; }

    inline const std::vector<Seat*>& getSeats() const
    { return mSeats; }

    //! \brief Returns a pointer to the player structure stored by this GameMap whose seat id matches seatId.
    Player* getPlayerBySeatId(int seatId) const;
    Player* getPlayerBySeat(Seat* seat) const;

    //! \brief A simple mutator method to clear the vector of Seats stored in the GameMap.
    void clearSeats();

    //! \brief A simple mutator method to add another Seat to the GameMap. Checks if a seat with the same
    //! id is already in the list before inserting. Returns true if the seat was inserted and false
    //! otherwise
    bool addSeat(Seat* s);

    int nextSeatId(int SeatId);
    int previousSeatId(int SeatId);

    void clearFilledSeats();
    void clearAiManager();

    Seat* getSeatById(int id) const;

    inline Seat* getSeatRogue() const
    { return getSeatById(0); }

    //! \brief Records victory once, saves campaign progress and notifies the winning human seat.
    //! \brief Defers human victory until all main goals are reached, then records it once.
    //! \param objectivesUpdated True only after this turn's required-goal observers have run.
    void addWinningSeat(Seat *s, bool objectivesUpdated = false);
    bool seatIsAWinner(Seat *s) const;

    void addGoalForAllSeats(std::unique_ptr<Goal>&& g);
    inline const std::vector<std::unique_ptr<Goal>>& getGoalsForAllSeats() const
    { return mGoalsForAllSeats; }
    void clearGoalsForAllSeats();

    //! \brief The triggers and actions of the level ([Triggers] section of the level file)
    LevelScript& getLevelScript();
    //! \brief Read-only access to the triggers and actions of the level, for code that does not change the script
    const LevelScript& getLevelScript() const;

    //! \brief The combat groups of the raid and of the keepers' creatures that form against it, with the raid
    //! registry ([CombatGroups] section of the level file). Only the server updates them.
    CombatGroupManager& getCombatGroups();
    //! \brief Read-only access to the combat groups.
    const CombatGroupManager& getCombatGroups() const;

    //! \brief The raid of the level: the Moreya gate, the countdown, the raid groups, the plundering and the escape of
    //! a raid leader ([Raid] section of the level file). Only the server updates it.
    RaidManager& getRaid();
    //! \brief Read-only access to the raid.
    const RaidManager& getRaid() const;

    //! \brief Withdraws the complete gold amount, including fractional admissions, or refuses it.
    bool withdrawFromTreasuries(double gold, Seat* seat);

    inline const std::string& getLevelFileName() const
    { return mLevelFileName; }

    inline void setLevelFileName(const std::string& levelFileName)
    { mLevelFileName = levelFileName; }

    inline const std::string& getLevelName() const
    { return mMapInfoName; }

    inline void setLevelName(const std::string& levelName)
    { mMapInfoName = levelName; }

    inline const std::string& getLevelDescription() const
    { return mMapInfoDescription; }

    inline void setLevelDescription(const std::string& levelDescription)
    { mMapInfoDescription = levelDescription; }

    inline const std::string& getLevelMusicFile() const
    { return mMapInfoMusicFile; }

    inline void setLevelMusicFile(const std::string& levelMusicFile)
    { mMapInfoMusicFile = levelMusicFile; }

    inline const std::string& getLevelFightMusicFile() const
    { return mMapInfoFightMusicFile; }

    inline void setLevelFightMusicFile(const std::string& levelFightMusicFile)
    { mMapInfoFightMusicFile = levelFightMusicFile; }

    //! \brief A sandbox level has no goals to win or lose. The player builds freely and uses the
    //! sandbox panel to call heroes.
    inline bool isSandbox() const
    { return mIsSandbox; }

    //! \brief Marks the level as a sandbox level (read from the level file or the server packet)
    inline void setSandbox(bool isSandbox)
    { mIsSandbox = isSandbox; }

    //! \brief The server side logic of the sandbox (hero toolbox and invasions)
    inline SandboxMode& getSandboxMode()
    { return mSandboxMode; }

    //! \brief Formats goal descriptions and graphical state markers for the player's objectives window.
    //! \brief Formats grouped main and optional goals with their shared status icons, retaining legacy lists.
    std::string getGoalsStringForPlayer(Player* player);

    //! \brief Loops over all the creatures and calls their individual doTurn methods,
    //! also check goals and do the upkeep.
    void doTurn(double timeSinceLastTurn);

    void doPlayerAITurn(double timeSinceLastTurn);

    //! \brief Tells whether a path exists between two tiles for the given creature.
    bool pathExists(const Creature* creature, Tile* tileStart, Tile* tileEnd);

    /*! \brief Calculates the walkable path between tileStart and one of the possibleDests. This function
     * will choose the closest tile in possibleDests and return the path between tileStart and it.
     * If a path is found, it is returned and chosenTile is set to the chosen tile. If no path is found,
     * an empty list will be returned and chosenTile will be set to nullptr
     * Note that this function will use some magic numbers to avoid computing paths that are likely to be
     * further
     */
    std::list<Tile*> findBestPath(const Creature* creature, Tile* tileStart, const std::vector<Tile*> possibleDests,
        Tile*& chosenTile);

    /*! \brief Calculates the walkable path between tiles (x1, y1) and (x2, y2).
     *
     * The search is carried out using the A-star search algorithm.
     * The path returned contains both the starting and ending tiles, and consists
     * entirely of tiles which satify the passability criterion specified by the creature
     * definition.  A "manhattan path" is used what means that successive tile is one of
     * the 4 nearest neighbors of the previous tile in the path.
     * When building the path, we check if a diagonal can be used. We consider it can
     * if the creature can go through the 4 tiles.
     * \param seat The seat is used when searching a diggable path to know
     * what tile actually diggable for the given team.
     */
    std::list<Tile*> path(int x1, int y1, int x2, int y2, const Creature* creature, Seat* seat, bool throughDiggableTiles = false);
    std::list<Tile*> path(Creature *c1, Creature *c2, const Creature* creature, Seat* seat, bool throughDiggableTiles = false);
    std::list<Tile*> path(Tile *t1, Tile *t2, const Creature* creature, Seat* seat, bool throughDiggableTiles = false);
    //! \note Returns a path for the given creature to the given destination.
    std::list<Tile*> path(const Creature* creature, Tile* destination, bool throughDiggableTiles = false);

    //! \brief The tile a runner of the seat moves to during the heart defence: the heart
    //! tile while the heart is damaged, otherwise the nearest allied fighter, and the
    //! heart tile when there is no fighter to rally.
    Tile* getHeartDefenceTargetTile(Creature& runner, Seat* seat);

    //! \brief Loops over the visibleTiles and returns any creature/room/trap in those tiles allied with the given seat
    //! (or if enemyForce is true, is not allied)
    std::vector<GameEntity*> getVisibleForce(const std::vector<Tile*>& visibleTiles, Seat* seat, bool enemyForce);

    //! \brief Loops over the visibleTiles and returns any creature in those tiles allied with the given seat.
    //! (or if enemyCreatures is true, is not allied)
    std::vector<GameEntity*> getVisibleCreatures(const std::vector<Tile*>& visibleTiles, Seat* seat, bool enemyCreatures);

    //! \brief Loops over the given tiles and returns any carryable entity in those tiles
    std::vector<GameEntity*> getCarryableEntities(Creature* carrier, const std::vector<Tile*>& tiles);

    //! \brief Checks the neighboor tiles to see if the floodfill can be used. Floodfill consists on tagging all contiguous tiles
    //! to be able to know before computing it if a path exists between 2 tiles. We do that to avoid computing paths when we
    //! already know that no path exists.
    bool doFloodFill(Seat* seat, Tile* tile);
    void refreshFloodFill(Seat* seat, Tile* tile);
    void replaceFloodFill(Seat* seat, FloodFillType floodFillType, uint32_t colorOld, uint32_t colorNew);

    //! \brief Temporarily disables the flood fill computations on this game map.
    void disableFloodFill()
    { mFloodFillEnabled = false; }

    /** \brief Re-enables the flood filling on the game map, also recomputes the painting on the
     * whole map since the passabilities may have changed since the flood filling was disabled.
     */
    void enableFloodFill();

    void setLocalPlayer(Player* player);

    inline Player* getLocalPlayer()
    { return mLocalPlayer; }

    inline const Player* getLocalPlayer() const
    { return mLocalPlayer; }

    inline const std::string& getLocalPlayerNick()
    { return mLocalPlayerNick; }

    inline void setLocalPlayerNick(const std::string& nick)
    { mLocalPlayerNick = nick; }

    //! \brief Updates the different entities animations.
    void updateAnimations(Ogre::Real timeSinceLastFrame);

    //! \brief Client side. Puts the labels back over the creatures they belong to. They
    //! are placed on the screen, so they have to follow the camera even when the game is
    //! not running.
    void updateCreatureOverlays(Ogre::Real timeSinceLastFrame);

    inline int64_t getTurnNumber() const
    { return mTurnNumber; }

    inline void setTurnNumber(int64_t turnNumber)
    { mTurnNumber = turnNumber; }

    //! \brief The turn the level file was saved at, 0 for a level that was never played.
    //! A saved game goes on from it, so that whatever is scheduled on turn numbers keeps
    //! its timing.
    inline int64_t getSavedTurnNumber() const
    { return mSavedTurnNumber; }

    //! \brief Sets the turn the level file was saved at (see getSavedTurnNumber).
    inline void setSavedTurnNumber(int64_t turnNumber)
    { mSavedTurnNumber = turnNumber; }

    //! \brief The lines of the [Scripts] section the level was loaded with (see ScriptEntry), so that saving the
    //! level writes them again.
    inline const std::vector<std::string>& getScriptEntries() const
    { return mScriptEntries; }

    //! \brief Keeps one line of the [Scripts] section of the loaded level.
    inline void addScriptEntry(const std::string& entry)
    { mScriptEntries.push_back(entry); }

    //! \brief Forgets the lines of the [Scripts] section (a level is about to be loaded).
    inline void clearScriptEntries()
    { mScriptEntries.clear(); }

    inline bool isServerGameMap() const
    { return mIsServerGameMap; }
    
    inline bool getGamePaused() const
    {
        return mIsPaused;
    }
    void setGamePaused( bool );

    inline NodeType getNodeType()
    { return mNodeType; }
    
    //! \brief Refresh the tiles borders based a recent change on the map
    void refreshBorderingTilesOf(const std::vector<Tile*>& affectedTiles, NodeType nt = NodeType::MTILES_NODE);

    std::vector<Tile*> getBuildableTilesForPlayerInArea(int x1, int y1, int x2, int y2,
        Player* player);

    //! \brief Deposits gold without truncation and returns any amount that did not fit.
    double addGoldToSeat(double gold, int seatId);
    int addManaToSeat(int mana, int seatId);

    //! \brief Searches for a worker owned by the seat for path finding
    Creature* getWorkerForPathFinding(Seat* seat);

    //! \brief The number of fighters the seat can control: the creature limit of the level when it sets one, else the
    //! default or skirmish setting plus its portals; the Dominion research raises it, at most the absolute limit.
    uint32_t getMaxNumberCreatures(Seat* seat) const;

    //! \brief The keeper creature limit of the level (line CreatureLimit of the [Info] block of a campaign level,
    //! workers not counted), 0 when the level sets none and the default limit applies.
    inline uint32_t getLevelCreatureLimit() const
    { return mLevelCreatureLimit; }

    //! \brief Sets the keeper creature limit of the level, 0 for none.
    inline void setLevelCreatureLimit(uint32_t limit)
    { mLevelCreatureLimit = limit; }

    //! \brief The highest research level of the level (line ResearchLevelCap of the [Info] block of a campaign level),
    //! 0 when the level sets none and every research level can be reached. The client gets it with the level.
    inline uint32_t getResearchLevelCap() const
    { return mResearchLevelCap; }

    //! \brief Sets the highest research level of the level, 0 for none.
    inline void setResearchLevelCap(uint32_t cap)
    { mResearchLevelCap = cap; }

    //! \brief Rolls the item of a random loot bag of a campaign level (RandomCommon in the [ItemBags] section): one Common
    //! weapon or Common armour line made for a keeper creature type the level offers to its human keepers (the classes
    //! of their faction, a fighter only when the level allows every room its spawn conditions need). Falls back to any
    //! Common item when no line fits.
    std::unique_ptr<ItemInstance> rollLevelLootItem();

    //! \brief Skirmish game settings, chosen by the host in the seat configuration. They are
    //! only used on the server game map. The percentages scale the base value (100 = unchanged).
    //! \return The share of the normal gold that a worker gets when it digs gold, in percent
    inline uint32_t getGoldDensityPercent() const
    { return mGoldDensityPercent; }

    //! \brief The share of the normal mana income of a seat, in percent
    inline uint32_t getManaRegenerationPercent() const
    { return mManaRegenerationPercent; }

    //! \brief 0 means that the default from the configuration is used
    inline uint32_t getMaxCreaturesSetting() const
    { return mMaxCreaturesSetting; }

    //! \brief Smallest and largest value that the gold density and the mana regeneration can have, in percent
    static const uint32_t SKIRMISH_PERCENT_MIN = 10;
    static const uint32_t SKIRMISH_PERCENT_MAX = 500;
    //! \brief The gold density and the mana regeneration of a game without settings: unchanged
    static const uint32_t SKIRMISH_PERCENT_DEFAULT = 100;

    //! \brief Sets the skirmish game settings, as chosen by the host
    //! \param goldDensityPercent Gold density in percent, kept between SKIRMISH_PERCENT_MIN and SKIRMISH_PERCENT_MAX
    //! \param manaRegenerationPercent Mana regeneration in percent, kept in the same range
    //! \param maxCreaturesSetting Maximum number of creatures of a seat, 0 for the default of the configuration
    void setSkirmishSettings(uint32_t goldDensityPercent, uint32_t manaRegenerationPercent,
        uint32_t maxCreaturesSetting);

    //! \brief Availability of a room, spell, trap or door in a skirmish game (Game Settings page)
    enum class SkirmishItemState : uint32_t
    {
        notAvailable,
        availableAtStart,
        needsResearch,
        //! Only used in the packets: the page has not chosen a value, the server value is kept
        unchosen
    };

    //! \brief Highest limit that can be set for one creature type. It means no limit
    static const uint32_t SKIRMISH_CREATURE_LIMIT_NONE = 32;

    //! \brief Sent instead of a setting that the Game Settings page has not shown yet
    static const uint32_t SKIRMISH_SETTING_UNCHOSEN = 0xFFFFFFFF;

    //! \brief Smallest, largest and default game speed, in percent of the default turn rate
    static const uint32_t SKIRMISH_SPEED_MIN = 25;
    static const uint32_t SKIRMISH_SPEED_MAX = 400;
    static const uint32_t SKIRMISH_SPEED_DEFAULT = 100;

    //! \brief Longest game duration that can be set, in minutes
    static const uint32_t SKIRMISH_DURATION_MAX = 9999;

    //! \brief Game speed is a percentage of the default turn rate, duration is in minutes (0 = no limit)
    inline uint32_t getGameSpeedPercent() const
    { return mGameSpeedPercent; }

    //! \brief The factor applied to the real time speed of the game (1.0 = default speed)
    inline double getGameSpeedFactor() const
    { return static_cast<double>(mGameSpeedPercent) / static_cast<double>(SKIRMISH_SPEED_DEFAULT); }

    //! \brief The game duration in minutes of game time, 0 means no limit
    inline uint32_t getGameDurationMinutes() const
    { return mGameDurationMinutes; }

    //! \brief What the keeper that destroys a dungeon heart receives from the owner of the heart:
    //! its mana only, its mana and four specials, or its mana, rooms and land
    static const uint32_t SKIRMISH_HEART_REWARD_MANA = 0;
    static const uint32_t SKIRMISH_HEART_REWARD_SPECIALS = 1;
    static const uint32_t SKIRMISH_HEART_REWARD_ROOMS_AND_LAND = 2;

    //! \brief The reward for destroying a dungeon heart, one of the SKIRMISH_HEART_REWARD values
    inline uint32_t getHeartDestroyedReward() const
    { return mHeartDestroyedReward; }

    //! \brief Sets the rules chosen on the Game Settings page
    //! \param gameSpeedPercent Game speed in percent, kept between SKIRMISH_SPEED_MIN and SKIRMISH_SPEED_MAX
    //! \param gameDurationMinutes Game duration in minutes of game time, 0 for no limit
    //! \param fogOfWar True if the fog of war is on
    //! \param heartDestroyedReward The reward for destroying a dungeon heart, kept at or below
    //! SKIRMISH_HEART_REWARD_ROOMS_AND_LAND
    void setGameRules(uint32_t gameSpeedPercent, uint32_t gameDurationMinutes, bool fogOfWar,
        uint32_t heartDestroyedReward);

    //! \brief Maximum number of creatures of the given class a seat may own.
    //! SKIRMISH_CREATURE_LIMIT_NONE if unlimited
    uint32_t getCreatureClassLimit(const std::string& className) const;

    //! \brief Sets the maximum number of creatures of the given class a seat may own
    //! \param className The class name of the creature definition
    //! \param limit The new limit. SKIRMISH_CREATURE_LIMIT_NONE or more removes the limit
    void setCreatureClassLimit(const std::string& className, uint32_t limit);

    //! \brief The state of every skill chosen on the Game Settings page. The index is the SkillType. It is
    //! filled from the level the first time it is needed.
    const std::vector<SkirmishItemState>& getSkirmishSkillStates();
    //! \brief Sets the state of one skill chosen on the Game Settings page
    //! \param type The skill to change. Invalid skill types are ignored
    //! \param state The new state. The state unchosen is ignored
    void setSkirmishSkillState(SkillType type, SkirmishItemState state);

    //! \brief Applies the states that differ from the level to every seat. To be called before the seats are initialized.
    void applySkirmishSkillStates();

    //! \brief Called on the server each turn: sends the time limit and the countdowns of the level script to the
    //! players and makes every keeper lose once a time limit of the level script or the game duration of the
    //! skirmish settings has run out. The limit of the level script wins over the game duration.
    void checkGameDuration();

    //! \brief Level script action: the time runs out after that many seconds from now, for every
    //! keeper (0 removes any time limit, also the one of the game settings). Server only.
    void setScriptTimeLimit(int64_t seconds);

    //! \brief Level script action: shows a HUD countdown of that many seconds from now. It has no
    //! effect when it ends (0 removes it). Server only.
    void setScriptCountdown(int64_t seconds);

    //! \brief Level script action: shows the HUD wave countdown of that many seconds from now. It has no
    //! effect when it ends (0 removes it). Server only.
    void setScriptWaveCountdown(int64_t seconds);

    //! Added to the seconds that sendTimeLimit sends when they are a countdown, not a time limit
    static const int32_t TIME_LIMIT_COUNTDOWN_FLAG = 0x40000000;

    //! \brief Tells the human players how many seconds are left (-1: there is no time limit), the
    //! wave countdown that checkGameDuration set and the countdown of the raid with whether the gate is still closed,
    //! and to each of them the threat of its music (MusicRules::Threat: boss while heroes attack its heart, raid while a
    //! raid group is in the level). Nothing is sent when all of them are the same as last time.
    //! \param remainingSeconds Seconds left, with TIME_LIMIT_COUNTDOWN_FLAG added for a countdown
    void sendTimeLimit(int32_t remainingSeconds);

    void logFloodFileTiles();
    void consoleSetCreatureDestination(const std::string& creatureName, int x, int y);
    void consoleToggleCreatureVisualDebug(const std::string& creatureName);
    void consoleToggleSeatVisualDebug(int seatId);
    void consoleSetLevelCreature(const std::string& creatureName, uint32_t level);
    void consoleAskToggleFOW();
    void consoleAskUnlockSkills();

    //! \brief This functions create unique names. They check that there
    //! is no entity with the same name before returning
    std::string nextUniqueNameCreature(const std::string& className);
    std::string nextUniqueNameMissileObj(const std::string& baseName);
    std::string nextUniqueNameRoom(RoomType type);
    std::string nextUniqueNameRenderedMovableEntity(const std::string& baseName);
    std::string nextUniqueNameTrap(TrapType type);
    std::string nextUniqueNameMapLight();
    inline uint32_t nextUniqueFloodFillValue()
    { return ++mUniqueFloodFillValue; }

    void addRenderedMovableEntity(RenderedMovableEntity *obj);
    void removeRenderedMovableEntity(RenderedMovableEntity *obj);
    RenderedMovableEntity* getRenderedMovableEntity(const std::string& name);
    void clearRenderedMovableEntities(NodeType nt = NodeType::MTILES_NODE);
    //! \brief Looks an entity up by its type and unique name (rendered entities, creatures, rooms, traps, spells and lights).
    //! \brief Looks up an entity by its synchronized type and unique name.
    //! \brief Resolves a typed entity identity for movement, hand and appearance notifications.
    //! \brief Includes equipment bags, merchant figures and carryable herb bundles.
    //! \brief Resolves a typed identity, checking ghost and box types before returning a shared-registry entity.
    GameEntity* getEntityFromTypeAndName(GameEntityType entityType,
        const std::string& entityName);

    //! brief Functions to add/remove/get Spells
    inline const std::vector<Spell*>& getSpells() const
    { return mSpells; }
    void addSpell(Spell *spell);
    void removeSpell(Spell *spell);
    Spell* getSpell(const std::string& name) const;
    void clearSpells();
    std::vector<Spell*> getSpellsBySeatAndType(Seat* seat, SpellType type) const;

    //! \brief Tells the game map a given player is attacking or under attack.
    //! Used on the server game map only. tile represents the tile where the fight is
    //! happening
    void playerIsFighting(Player* player, Tile* tile);

    //! \brief Deletes the entities that have been marked to delete. This function should only be called once the
    //! RenderManager has finished to render every object inside.
    void processDeletionQueues();

    void updateVisibleEntities(NodeType nt = NodeType::MTILES_NODE);

    void fireRefreshEntities();

    inline const std::vector<RenderedMovableEntity*>& getRenderedMovableEntities() const
    { return mRenderedMovableEntities; }

    inline void setTileSetName(const std::string& tileSetName)
    { mTileSetName = tileSetName; }

    inline const std::string& getTileSetName() const
    { return mTileSetName; }


    float getHeightFromTile(const Tile*) const;
    
    //! \brief getMeshForDefaultTile returns a mesh for some default dirt tile. This
    //! is used as a workaround to avoid lightning issues
    const std::string& getMeshForDefaultTile() const;

    //! \brief Returns the earth wall variants linked to earth on all four sides, used for the rock
    //! border drawn around the map.
    const std::vector<TileSetValue>& getMeshesForEnclosedEarth() const;

    //! \brief compute the integer number, which in binary decoding -e.g. 1100 -- denoted as one binary digit
    //! as whether each neighbour  - West, North, East , South , contains the same TileVisual enum type
    int computeTileSetIndex(const Tile* tile) const;
    
    //! \brief Gets tileset geometry and material, using ordinary earth for never-seen client tiles.
    const TileSetValue& getMeshForTile(const Tile* tile) ;

    //! \brief The earth block shown on a marked place beyond the map edge: the full earth tile surrounded by full earth.
    const TileSetValue& getMeshForEdgeMark();

    void playerSelects(std::vector<GameEntity*>& entities, int tileX1, int tileY1, int tileX2,
        int tileY2, SelectionTileAllowed tileAllowed, SelectionEntityWanted entityWanted, Player* player);

    //! \brief Called on client side each time a new turn is received
    void clientUpKeep(int64_t turnNumber);

    //! \brief Updates floodfill for the given seat. If locked is true, creatures from the given seat would
    //! not be allowed to go through the tile. If locked is false, creatures from the given seat will be
    //! allowed to go through tile
    void doorLock(Tile* tileDoor, Seat* seat, bool locked);

    //! \brief Goes through all tile neighbors from startTile and replaces floodfill for all values in oldColors
    //! by newColors for each value in oldColors != Tile::NO_FLOODFILL
    //! If tileIgnored is not null, this tile won't be processed if found
    void changeFloodFillConnectedTiles(Tile* startTile, Seat* seat, const std::vector<uint32_t>& oldColors,
        const std::vector<uint32_t>& newColors, Tile* tileIgnored);

    void notifySeatsConfigured();

    const std::vector<int>& getTeamIds() const
    { return mTeamIds; }

    //! \brief Fires to the human seats in the given tile the game sound corresponding to the family
    void fireGameSound(Tile& tile, const std::string& soundFamily);

    //! \brief Fires the game sound of the family once for one build action on the tiles (a room or trap built on
    //! many tiles plays one sound, not one per tile): every human seat that sees one of the tiles hears it once, at
    //! the tile it sees that is nearest to the middle of the tiles. Only the server game map sends it.
    void fireBuildSound(const std::vector<Tile*>& tiles, const std::string& soundFamily);

    //! \brief Convenience function to send a relative sound to the human seats in the given list
    void fireRelativeSound(const std::vector<Seat*>& seats, const std::string& soundFamily);

    //! \brief Sends the keeper line of the family (SoundRelativeKeeperStatements) to the player when this is the server
    //! game map, the player is a human keeper and the same line was not sent to it within its repeat pause
    //! (KeeperLines::getRepeatPauseSeconds).
    void fireKeeperLine(Player* player, const std::string& family);

    //! \brief Sends the keeper moments that one situation triggers at once (families of SoundRelativeKeeperStatements)
    //! to the player like fireKeeperLine, but the keeper says only one line, chosen at random among the lines of the
    //! moments whose repeat pause is over.
    void fireKeeperLines(Player* player, const std::vector<std::string>& families);
    //! \brief Methods to copy from/onto other gamemaps
    //! \brief Ask server to Copy the tiles from the given source gamemap -- in most cases the draggableTileContainer, it's length number of x Tiles  starting at offsetX,  width number of y Tiles starting at offsetY, to this gamemap position of point ( xx , yy)  
    bool askServerCopyTilesWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY);
    //! \brief Ask server to copy the traps from the given source gamemap -- in most cases teh draggableTileContainer, it's length number of x Tiles  starting at offsetX,  width number of y Tiles starting at offsetY, to this gamemap position of point ( xx , yy)
    bool askServerCopyRoomsWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY);
    bool askServerCopyTrapsWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY);  
    
    //! \brief Copy the tiles from the given source gamemap, it's length number of x Tiles  starting at offsetX,  width number of y Tiles starting at offsetY, to this gamemap position of point ( xx , yy)  
    bool copyTilesWithOffsetFrom(const DraggableTileContainer* dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY);
    //! \brief The same as above, but we copy into not from Draggable Tile Container
    bool copyTilesWithOffsetInto(const DraggableTileContainer* dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY);
    //! \brief Copy the tiles from the given source gamemap, it's first  length number of x  and first  width number of y, to this gamemap position of point ( xx , yy) 
    bool copyTilesFrom(const GameMap& , unsigned int xx, unsigned int yy,  unsigned int length, unsigned int width);
    //! \brief Copy all the tiles from the given gamemap, at position of point ( xx , yy )     
    bool copyFullyTilesFrom(const GameMap& , unsigned int xx, unsigned int yy);
    virtual Ogre::Vector2 getPosition() const {return Ogre::Vector2::ZERO;} 


    //! Info needed for tracing ever visited tiles
    std::vector<bool>** everVisitedFlagPool;
    
    void clearEverVisitedFlagTilesPools();
    
    bool initializeEverVisitedFlagTilesPools(uint32_t,uint32_t,uint32_t);

protected:
    //! \brief Tells whether this game map instance is used as a reference by the server-side,
    //! or as a standard client game map.
    bool mIsServerGameMap;    
    std::vector<Seat*> mSeats;
    
    std::vector<GameEntity*> mActiveObjects;

    //! \brief Useless entities that need to be deleted. They will be deleted when processDeletionQueues is called
    std::vector<GameEntity*> mEntitiesToDelete;

    //Mutable to allow locking in const functions.
    std::vector<MovableGameEntity*> mAnimatedObjects;    
    //! \brief Entities that want to be notified for upkeep on client side
    
    std::vector<GameEntity*> mGameEntityClientUpkeep;
    
private:


    
    
    NodeType mNodeType;

    uint32_t mGoldDensityPercent;
    uint32_t mManaRegenerationPercent;
    uint32_t mMaxCreaturesSetting;
    //! The keeper creature limit of the level, 0 for none (see getLevelCreatureLimit)
    uint32_t mLevelCreatureLimit;
    //! The highest research level of the level, 0 for none (see getResearchLevelCap)
    uint32_t mResearchLevelCap;
    uint32_t mGameSpeedPercent;
    uint32_t mGameDurationMinutes;
    uint32_t mHeartDestroyedReward;
    bool mGameDurationAnnounced;
    //! \brief Last remaining time sent to the players, -1 when none was sent or there is no limit
    int32_t mTimeLimitSentSeconds;
    //! \brief Last wave countdown sent to the players (with the time limit), -1 when none was sent or none is shown
    int32_t mWaveCountdownSentSeconds;
    //! \brief The wave countdown that the next sendTimeLimit sends, -1 when none is shown
    int32_t mWaveCountdownToSend;
    //! \brief Last raid countdown sent to the players (with the time limit), -1 when none was sent or none is shown
    int32_t mRaidCountdownSentSeconds;
    //! \brief The raid countdown that the next sendTimeLimit sends, -1 when none is shown
    int32_t mRaidCountdownToSend;
    //! \brief Last sent and next sent: 1 while the gate is closed (countdown to the raid, the gate may be opened
    //! early), 0 when the countdown is the time to the next raid group
    int32_t mRaidGateClosedSent;
    int32_t mRaidGateClosedToSend;
    //! \brief Last sent and next sent: 1 while a raid group waits behind the closed gate until the keeper opens it (no
    //! countdown on the campaign difficulty Easy and Medium), else 0
    int32_t mRaidWaitsSent;
    int32_t mRaidWaitsToSend;
    //! \brief See getWallTorches()
    std::map<uint32_t, WallTorch> mWallTorches;
    //! \brief See getTileDirtSync()
    TileDirtSync mTileDirtSync;
    //! \brief Server side: the torches have to be computed again
    bool mWallTorchesDirty;
    //! \brief Client side: see getWallTorchesVersion()
    uint32_t mWallTorchesVersion;
    //! \brief Server side: the torches (keys) each seat has been sent
    std::map<Seat*, std::set<uint32_t> > mWallTorchesSent;
    std::map<std::string, uint32_t> mCreatureClassLimits;
    std::vector<SkirmishItemState> mSkirmishSkillStates;
    std::vector<SkirmishItemState> mSkirmishSkillStatesLevel;

    //! \brief the Local player reference. The local player will also be in the player list so this pointer
    //! should not be deleted as it will be handled like every other in the list.
    Player* mLocalPlayer;

    std::string mLocalPlayerNick;

    //! \brief The current server turn number.
    int64_t mTurnNumber;

    //! \brief The turn the level file was saved at (see getSavedTurnNumber).
    int64_t mSavedTurnNumber;

    //! \brief The lines of the [Scripts] section of the loaded level (see getScriptEntries).
    std::vector<std::string> mScriptEntries;

    //! \brief Unique numbers to ensure names are unique
    int mUniqueNumberCreature;
    int mUniqueNumberMissileObj;
    int mUniqueNumberRoom;
    int mUniqueNumberRenderedMovableEntity;
    int mUniqueNumberTrap;
    int mUniqueNumberMapLight;
    uint32_t mUniqueFloodFillValue;

    //! \brief When paused, the GameMap is not updated.
    bool mIsPaused;

    Ogre::Real mTimePayDay;

    //! \brief The game seconds the last turn took, set at the start of every turn.
    double mLastTurnSeconds;

    //! \brief Level related filenames.
    std::string mLevelFileName;

    //! \brief Map info
    std::string mMapInfoName;
    std::string mMapInfoDescription;
    std::string mMapInfoMusicFile;
    std::string mMapInfoFightMusicFile;
    //! \brief True for a sandbox level
    bool mIsSandbox;
    //! \brief The hero toolbox and invasion logic of a sandbox level
    SandboxMode mSandboxMode;

    std::vector<Creature*> mCreatures;

    //! \brief The creature definition data. We use a pair to be able to make the difference between the original
    //! data from the global creature definition file and the specific data from the level file. With this trick,
    //! we will be able to compare and write the differences in the level file.
    //! It is the same for weapons.
    std::vector<std::pair<const CreatureDefinition*,CreatureDefinition*> > mClassDescriptions;
    //! \brief True while the creatures of a file written before the current creature roster are read.
    bool mLoadingOldRosterCreatures = false;
    std::vector<std::pair<const Weapon*,Weapon*> > mWeapons;
    //! \brief Catalogue lines and ephemeral ownership records for the item system.
    std::vector<const ItemDefinition*> mItemDefinitions;
    //! \brief The item lines by id (the first line of an id), kept with mItemDefinitions.
    std::map<std::string, const ItemDefinition*> mItemDefinitionIndex;
    //! \brief The weapon item line found per creature class by getCreatureWeaponItem (nullptr: the class has none);
    //! emptied whenever the catalogue changes.
    mutable std::map<std::string, const ItemDefinition*> mCreatureWeaponItems;
    uint32_t mNextEpicSerial = 1;
    //! \brief Campaign items unlocked by bonus levels that wait for a merchant table (saved in the Info block)
    std::vector<CampaignMerchantGood> mCampaignMerchantGoods;
    std::map<const Seat*, std::vector<Creature*>> mItemAuraGivers;


    //! \brief Map Entities
    std::vector<Room*> mRooms;
    std::vector<Trap*> mTraps;
    std::vector<MapLight*> mMapLights;

    //! \brief Players and available game player slots (Seats)
    std::vector<Player*> mPlayers;
    std::vector<Seat*> mWinningSeats;

    //! \brief Common player goals
    std::vector<std::unique_ptr<Goal>> mGoalsForAllSeats;

    //! \brief Level triggers and their state (flags, triggers already fired)
    std::unique_ptr<LevelScript> mLevelScript;

    //! \brief Combat groups and raid registry
    std::unique_ptr<CombatGroupManager> mCombatGroups;

    //! \brief The raid of the level (gate, countdown, raid groups)
    std::unique_ptr<RaidManager> mRaid;

    //! \brief Tells whether the map color flood filling is enabled.
    bool mFloodFillEnabled;

    //! When true, fog of war will work normally. When false, every connected client will see the whole map
    bool mIsFOWActivated;

    //! \brief Debug member used to know how many call to pathfinding has been made within the same turn.
    unsigned int mNumCallsTo_path;

    std::vector<RenderedMovableEntity*> mRenderedMovableEntities;

    std::vector<Spell*> mSpells;

    std::vector<int> mTeamIds;

    //! AI Handling manager
    AIManager mAiManager;

    //! Relationships between the creatures. nullptr when the option is off.
    CreatureRelationships* mCreatureRelationships;

    //! Relationship states of the creatures read from a saved game, applied by createAllEntities
    std::vector<RelationshipCreatureState> mPendingRelationshipStates;

    //! Map tileset
    const TileSet* mTileSet;
    const HighMap* mHighMap;
    
    std::string mTileSetName;

    // random number generator for Tile's faces
    std::mt19937 generator;   
    //! \brief Updates different entities states.
    //! Updates active objects (creatures, rooms, ...), goals, count each team Workers, gold, mana and claimed tiles.
    //! Every pay day it counts the payday event for the level script.
    unsigned long int doMiscUpkeep(double timeSinceLastTurn);

    //! \brief Applies the per-second mana income and worker upkeep of one seat for the current
    //! turn. A seat without a living dungeon heart gains and spends nothing.
    //! \param nbManaWellTiles Number of mana well tiles the seat has claimed.
    //! \param timeSinceLastTurn Seconds since the previous turn, used by the worker countdown.
    void updateSeatMana(Seat* seat, uint32_t nbManaWellTiles, double timeSinceLastTurn);

    //! \brief Pops the workers above the free four when the seat's mana stays too low to
    //! pay their upkeep: after a period of shortage a countdown starts, and when it ends
    //! with the shortage still there, every worker above the free four is lost.
    //! \param shortage True if the mana could not pay the upkeep this turn.
    void updateSeatWorkerPop(Seat* seat, bool shortage, double timeSinceLastTurn);

    //! \brief Creates a worker at the dungeon heart of one seat, one every few seconds,
    //! until the seat has four workers. A seat without a living dungeon heart creates none.
    //! Announces the worker class only on its first successful arrival.
    void updateSeatAutoWorkers(Seat* seat, double timeSinceLastTurn);

    //! \brief Checks each turn whether an enemy creature is within range of the seat's
    //! living heart. While one is, the seat's runners defend the heart. The alarm call
    //! sounds once, when the defence starts, not the combat music. While a creature of a
    //! hero seat is in range the keeper hears the boss music (Seat::getHeartAttackedByHeroes).
    void updateSeatHeartDefense(Seat* seat);

    //! \brief Resets the unique numbers
    void resetUniqueNumbers();


};

#endif // GAMEMAP_H
