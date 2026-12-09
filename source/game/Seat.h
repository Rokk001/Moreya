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

#ifndef SEAT_H
#define SEAT_H

#include "entities/NodeType.h"
#include "game/SeatData.h"
#include "ai/KeeperAIType.h"
#include "spells/SpellType.h"
#include "game/SeatStatistics.h"


#include <Ogre.h>
#include <OgreColourValue.h>
#include <string>
#include <vector>
#include <iosfwd>
#include <cstdint>
#include <map>
#include <utility>
#include <deque>
#include <set>

class Building;
class MerchantEntity;
class ConfigManager;
class DraggableTileContainer;
class Goal;
class ODPacket;
class GameMap;
class CreatureDefinition;
class Player;
class Skill;
class Seat;
class Tile;


enum class GiftBoxType;
enum class KeeperAIType;
enum class RoomType;
enum class SkillType;
enum class SpellType;
enum class TileVisual;
enum class TileType;
enum class TrapType;
enum class TavernPayer;
enum class SpaPayer;
enum class CasinoPayout;

//! Class used to save the last tile state notified to each seat
class TileStateNotified
{
public:
    //! \brief Initializes unknown tile knowledge and an absent own-creature sight history.
    TileStateNotified();

    TileVisual mTileVisual;
    int mSeatIdOwner;
    bool mMarkedForDigging;
    bool mVisionTurnLast;
    bool mVisionTurnCurrent;
    //! Simulation turns since this seat's own active creature last saw the tile; -1 means never.
    int64_t mOwnCreatureSightAgeTurns;
    //! Last fog state sent to this seat, used to send only changes.
    bool mEnemyFogNotified;
    bool mEverVisited;
    Building* mBuilding;
    
};

//! \brief Owns a dungeon's creatures, rooms, merchant and persistent keeper state.
class Seat : public SeatData
{
public:
    friend class GameMap;
    friend class ODClient;
    //! \brief Returns the map that owns this keeper.
    GameMap* getGameMap() const { return mGameMap; }
    // Constructors
    //! \brief Creates a seat with its configured merchant margin and shared room settings.
    Seat(GameMap* gameMap);

    //! \brief Marks a newly discovered hunt target, preventing repeated bell alarms.
    bool announceGhostTarget(const std::string& name) { return mGhostBellTargets.insert(name).second; }
    //! \brief Returns this seat's single non-creature merchant figure, if one exists.
    MerchantEntity* getMerchant() const { return mMerchant; }
    //! \brief Updates the weak reference when the figure spawns, changes owner or despawns.
    void setMerchant(MerchantEntity* merchant) { mMerchant = merchant; }
    //! \brief Deposits the whole part and retains exact fractional merchant proceeds for later deals.
    void addMerchantGold(double amount);
    //! \brief Records the seat's last twenty merchant deals for its window and brewing priorities.
    void recordMerchantDeal(const std::string& text, const std::string& potion, bool soldToBuyer);
    //! \brief Returns the approved twenty-entry deal history of the seat.
    const std::deque<std::string>& getMerchantHistory() const { return mMerchantHistory; }
    //! \brief Returns potion ids and sale direction for the same twenty deals.
    const std::deque<std::pair<std::string, bool>>& getMerchantPotionHistory() const { return mMerchantPotionHistory; }

    inline Player* getPlayer() const
    { return mPlayer; }

    //! \brief Returns the keeper's shared beer payer, using the player default until configured.
    TavernPayer getTavernPayer() const;
    //! \brief Sets the payer for every current and future tavern of this keeper.
    void setTavernPayer(TavernPayer payer);
    //! \brief Adopts only the first legacy tavern's loaded payer when no keeper value was saved.
    void loadLegacyTavernPayer(TavernPayer payer);
    //! \brief Returns the keeper's shared bath payer, using the player default until configured.
    SpaPayer getSpaPayer() const;
    //! \brief Sets the payer for every current and future spa of this keeper.
    void setSpaPayer(SpaPayer payer);
    //! \brief Adopts only the first legacy spa's loaded payer when no keeper value was saved.
    void loadLegacySpaPayer(SpaPayer payer);
    //! \brief Returns the keeper's shared casino payout, defaulting to smiles.
    CasinoPayout getCasinoPayout() const;
    //! \brief Sets the payout for every current and future casino of this keeper.
    void setCasinoPayout(CasinoPayout payout);
    //! \brief Adopts only the first legacy casino's loaded payout when no keeper value was saved.
    void loadLegacyCasinoPayout(CasinoPayout payout);

    //! \brief Adds a goal to the vector of goals which must be completed by this seat before it can be declared a winner.
    void addGoal(Goal* g);

    /** \brief A simple accessor function to return the number of goals
     * which must be completed by this seat before it can be declared a winner.
     */
    unsigned int numUncompleteGoals();

    /** \brief A simple accessor function to allow for looping over the goals
     * which must be completed by this seat before it can be declared a winner.
     */
    Goal* getUncompleteGoal(unsigned int index);

    //! \brief A simple mutator to clear the vector of unmet goals.
    void clearUncompleteGoals();

    //! \brief A simple mutator to clear the vector of met goals.
    void clearCompletedGoals();

    /** \brief Loop over the vector of unmet goals and call the isMet() and isFailed() functions on
     * each one, if it is met move it to the completedGoals vector.
     */
    unsigned int checkAllGoals();

    /** \brief Loop over the vector of met goals and call the isUnmet() function on each one,
     * if any of them are no longer satisfied move them back to the goals vector.
     */
    unsigned int checkAllCompletedGoals();

    //! \brief A simple accessor function to return the number of goals completed by this seat.
    unsigned int numCompletedGoals();

    //! \brief A simple accessor function to allow for looping over the goals completed by this seat.
    Goal* getCompletedGoal(unsigned int index);

    //! \brief A simple accessor function to return the number of goals failed by this seat.
    unsigned int numFailedGoals();

    //! \brief A simple accessor function to allow for looping over the goals failed by this seat.
    Goal* getFailedGoal(unsigned int index);

    /** \brief See if the goals has changed since we last checked.
     *  For use with the goal window, to avoid having to update it on every frame.
     */
    inline bool getHasGoalsChanged() const
    { return mHasGoalsChanged; }

    inline void resetGoalsChanged()
    { mHasGoalsChanged = false; }

    inline bool isRogueSeat() const
    { return mId == 0; }

    //! \brief The neutral seat and the hero seats do not pay mana when their traps fire: their traps are part
    //! of the level and these seats have no mana income

    inline bool isTrapManaFree() const
    { return isRogueSeat() || (getFaction() == "Hero"); }

    inline SeatStatistics& getStatistics()
    { return mStatistics; }

    inline const SeatStatistics& getStatistics() const
    { return mStatistics; }

    //! \brief Counts a creature of victimSeat killed on behalf of this seat: nothing if the seats are
    //! allied, a hero if the victim seat plays the Hero faction, a creature otherwise.
    void recordCreatureKill(const Seat* victimSeat);

    inline uint32_t getTeamIndex() const
    { return mTeamIndex; }

    inline void setTeamIndex(uint32_t index)
    { mTeamIndex = index; }

    inline int32_t getConfigPlayerId() const
    { return mConfigPlayerId; }

    inline void setConfigPlayerId(int32_t configPlayerId)
    { mConfigPlayerId = configPlayerId; }

    inline int32_t getConfigTeamId() const
    { return mConfigTeamId; }

    inline void setConfigTeamId(int32_t configTeamId)
    { mConfigTeamId = configTeamId; }

    inline int32_t getConfigFactionIndex() const
    { return mConfigFactionIndex; }

    inline void setConfigFactionIndex(int32_t configFactionIndex)
    { mConfigFactionIndex = configFactionIndex; }

    inline const Ogre::ColourValue& getColorValue() const
    { return mColorValue; }

    inline void setColorValue(const Ogre::ColourValue& colorValue)
    { mColorValue = colorValue; }

    inline int getGoldMined() const
    { return mGoldMined; }

    inline bool getKoCreatures() const
    { return mKoCreatures; }

    bool takeMana(double mana);

    //! \brief Adds mana to the seat's mana, clamped between 0 and the maximum per seat
    void addMana(double mana);

    inline Ogre::Vector3 getStartingPosition() const
    { return Ogre::Vector3(static_cast<Ogre::Real>(mStartingX), static_cast<Ogre::Real>(mStartingY), 0); }

    inline void addGoldMined(int quantity)
    { mGoldMined += quantity; }

    inline bool getIsDebuggingVision()
    { return mIsDebuggingVision; }

    inline const std::vector<SkillType>& getSkillDone() const
    { return mSkillDone; }

    inline const std::vector<SkillType>& getSkillPending() const
    { return mSkillPending; }

    void setPlayer(Player* player);

    void addAlliedSeat(Seat* seat);

    //! \brief Restores tile knowledge and sight ages, granting discovered legacy tiles one initial fog grace period.
    void initSeat();

    void setMapSize(GameMap* gameMapPointer,int x, int y);

    void setDraggableMapSize(int x, int y);
    
    //! \brief Returns the next fighter creature class to spawn. Classes that reached the limit set in the
    //! skirmish game settings are skipped.
    const CreatureDefinition* getNextFighterClassToSpawn(const GameMap& gameMap, const ConfigManager& configManager );

    //! \brief Announces the first actual arrival of each class, once per seat.
    void notifyCreatureArrival(const std::string& creatureClassName);

    //! \brief Returns the first (default) worker class definition.
    inline const CreatureDefinition* getWorkerClassToSpawn()
    { return mDefaultWorkerClass; }

    //! \brief True while an enemy creature is within range of the seat's living heart.
    //! Server side only, not saved with the level: the first turn after a load
    //! decides the defence state again.
    inline bool getHeartDefenceActive() const
    { return mHeartDefenceActive; }

    //! \brief True while the seat's heart has lost health during the current heart
    //! defence: the runners head to the heart instead of rallying the fighters.
    inline bool getHeartDefenceHeartDamaged() const
    { return mHeartDefenceHeartDamaged; }

    //! \brief True while a creature of a hero seat is within range of the seat's living heart: heroes attack the
    //! heart and the keeper hears the boss music. Server side only, not saved with the level.
    inline bool getHeartAttackedByHeroes() const
    { return mHeartAttackedByHeroes; }

    //! \brief The music threat (MusicRules::Threat as a number) last sent to the player of the seat.
    inline int32_t getMusicThreatSent() const
    { return mMusicThreatSent; }

    //! \brief Remembers the music threat sent to the player of the seat.
    inline void setMusicThreatSent(int32_t threat)
    { mMusicThreatSent = threat; }

    //! \brief Returns true if the given seat is allied. False otherwise
    bool isAlliedSeat(const Seat *seat) const;

    //! \brief Checks if the seat is allowed to do corresponding action
    bool canOwnedCreatureBePickedUpBy(const Seat* seat) const;
    bool canOwnedTileBeClaimedBy(const Seat* seat) const;
    bool canOwnedCreatureUseRoomFrom(const Seat* seat) const;
    bool canBuildingBeDestroyedBy(const Seat* seat) const;

    //! \brief Server side. Gives this seat vision on the whole map for the rest of the game,
    //! as done by a reveal map gift box
    inline void revealMapPermanently()
    { mIsMapRevealed = true; }

    //! \brief Server side. Returns true if the map is revealed to this seat. Called once per turn
    inline bool isMapRevealed() const
    { return mIsMapRevealed; }

    //! \brief Server side. Keeps a special box a worker delivered to the dungeon heart. The player
    //! uses it later with the button of the special. The boxes are saved with the seat.
    void addStoredSpecial(GiftBoxType type, uint32_t amount);

    //! \brief Returns the amount of the first stored box of this type, which useStoredSpecial consumes next.
    uint32_t getStoredSpecialAmount(GiftBoxType type) const;

    //! \brief Server side. Applies one stored special of the given type and removes it.
    //! Returns false if the seat has none of that type.
    bool useStoredSpecial(GiftBoxType type);

    //! \brief Begins one simulation visibility pass and advances recorded own-creature sight ages.
    void clearTilesWithVision();
    //! \brief Gives this seat vision on the given tiles for the given number of turns (server side).
    void revealTiles(const std::vector<Tile*>& tiles, uint32_t turns);
    //! \brief Applies the vision granted by revealTiles. Must be called after the vision is cleared
    //! and before the visible tiles are sent.
    void applyRevealedTiles();
    //! \brief Records direct sight from an active creature owned by this seat, independently of shared or scripted vision.
    void notifyOwnCreatureVision(Tile* tile);

    //! \brief Records visibility and starts the fog deadline once on first discovery from any source.
    //! \param tile The tile that is seen.
    //! \param nt Tells whether the tile belongs to the map tiles or to a draggable tile container.
    void notifyVisionOnTile(Tile* tile, NodeType nt);
    void notifyTileClaimedByEnemy(Tile* tile);
    void clearVisionForGameMap(DraggableTileContainer* dtc);
    
    //! \brief Returns true if this seat can see the given tile and false otherwise
    bool hasVisionOnTile(Tile* tile);

    //! \brief Returns remembered terrain and ownership without revealing a tile's current hidden state.
    const TileStateNotified* getKnownTileState(Tile* tile) const;

    //! \brief Returns true if this seat has been notified about the given tile at least once (server side)
    bool hasSeenTile(Tile* tile);

    //! \brief Checks if the visible tiles seen by this seat have changed and notify
    //! the players if yes
    void notifyChangedVisibleTiles();

    //! \brief Server side to toggle the tiles this seat has vision on
    void toggleSeatVisualDebug();
    void refreshSeatVisualDebug();

    //! Sends a message to the player on this seat to refresh the list of tiles he has vision on
    //! \brief Sends current visibility and changes to the delayed enemy-territory fog state.
    void sendVisibleTiles();

    //! \brief Client side to display the tile this seat has vision on
    void refreshVisualDebugEntities(const std::vector<Tile*>& tiles);
    void stopVisualDebugEntities();

    inline const std::vector<Seat*>& getAlliedSeats()
    { return mAlliedSeats; }

    void computeSeatBeginTurn();

    //! \brief Gets whether a skill is being done
    bool isSkilling() const
    { return mCurrentSkill != nullptr; }

    //! \brief Gets the current type and percentage of skill done. (0.0f-1.0f).
    //! Returns true if a skill is in progress and false otherwise
    bool getCurrentSkillProgress(SkillType& type, float& progress) const;

    //! \brief Tells whether the given skill type is in the pending queue.
    //! \return The number of the pending skill in the skill queue or 0 if not there.
    uint32_t isSkillPending(SkillType skillType) const;

    SkillType getFirstSkillPending() const;

    //! \brief Returns true if the given SkillType is already done for this player. False
    //! otherwise
    bool isSkillDone(SkillType type) const;

    //! \brief Sets how a skill is available before the game starts (skirmish Game Settings).
    //! Not allowed skills cannot be researched, done skills are available from the start and
    //! the others have to be researched.
    void setSkillAvailability(SkillType type, bool allowed, bool done);

    uint32_t getSkillLevel(SkillType type) const;

    //! \brief The highest research level an entry can reach in this level: the ResearchLevelCap of a campaign level,
    //! else 3.
    uint32_t getResearchLevelMax() const;

    //! \brief Tells whether the entry may be queued for the given research level. The same rules are used
    //! by the server queue validation, the client research buttons and the AI list building.
    //! - Level 1: every parent is at level 1 (done or queued earlier); a parent the level does not allow counts as fulfilled.
    //! - Level 2: the entry has level 1 and at least half (rounded up) of the allowed entries of its tab have level 1.
    //! - Level 3: the entry has level 2 and every allowed entry of its tab has level 1.
    //! \param type The research entry
    //! \param level The level to reach (1 to 3)
    //! \param queuedBefore The (entry, level) pairs queued earlier in the same queue; they count as done
    //! \return True if the entry may be queued
    bool canResearchLevel(SkillType type, int level, const std::vector<std::pair<SkillType, int> >& queuedBefore) const;

    //! \brief The (entry, level) pairs a queue reaches: each entry of the queue gets the level after its current one
    //! \param queue The research queue
    std::vector<std::pair<SkillType, int> > getQueuedLevels(const std::vector<SkillType>& queue) const;

    void setResearchLevels(const std::map<SkillType, uint32_t>& levels);

    //! \brief Called when the skill entity reaches its destination. From there, the
    //! skilled thing is available
    //! Returns true if the type was inserted and false otherwise. The player is told about the new
    //! skill unless notify is false (the caller then sends its own notice)
    bool addSkill(SkillType type, bool notify = true);

    //! \brief Returns true if the level does not allow the skill to be researched
    bool isSkillNotAllowed(SkillType type) const;

    //! \brief Returns true if the level withholds the free level one start of the skill (section [SkillNotFree]
    //! of the seat): the seat does not start with it and its level 1 costs the full research points
    bool isSkillNotFree(SkillType type) const;

    //! \brief Research points the seat needs to raise the skill to the given level: Skill::getNeededSkillPoints,
    //! with the full level 1 cost when the level withholds the free level one start of the skill
    int32_t getSkillCost(SkillType type, uint32_t level) const;

    //! \brief Server side function. Called when a fresh grimoire is brought to the dungeon
    //! temple. When enough points are gathered, the corresponding skill will become available
    void addSkillPoints(int32_t points);

    //! \brief Server side function. Adds fractional skill points: the whole part goes to
    //! addSkillPoints(int32_t), the fraction is kept in mSkillPointsRemainder for the next call
    void addSkillPoints(double points);

    //! \brief Used on both client and server side. On server side, the skill tree's validity
    //! will be checked. If ok, it will be sent to the client. If not, the skill tree will not
    //! be changed. Note that the order of the skill matters as the first skills in the
    //! given vector can needed for the next ones
    void setSkillTree(const std::vector<SkillType>& skills);

    //! \brief Used on both client and server side
    void setSkillsDone(const std::vector<SkillType>& skills);

    inline bool getGuiSkillNeedsRefresh() const
    { return mGuiSkillNeedsRefresh; }

    inline void guiSkillRefreshed()
    { mGuiSkillNeedsRefresh = false; }

    //! Called when a tile is notified to the seat player. That allows to save the state
    //! Used on server side only
    void updateTileStateForSeat(Tile* tile, bool hideSeatId);

    //! Called when a tile is marked and notified to a player. That allows to save the state
    //! Note that the tile is marked depending on what the player knows about it, not
    //! on its real state.
    //! Used on server side only
    void tileMarkedDiggingNotifiedToPlayer(Tile* tile, bool isDigSet);

    //! \brief Tells whether the place beyond the map edge is marked for digging by this seat. Such a place has no
    //! tile; it behaves like an undiscovered tile that is never discovered (see EdgePlaces.h).
    bool isEdgePlaceMarked(int x, int y) const;

    //! \brief Marks or unmarks a place beyond the map edge for digging. Places that are not markable are ignored.
    //! eturn true if the mark changed
    bool setEdgePlaceMarked(int x, int y, bool isDigSet);

    //! \brief The places beyond the map edge this seat has marked for digging.
    const std::set<std::pair<int, int> >& getEdgeDigMarks() const
    { return mEdgeDigMarks; }

    //! \brief Tells whether the tile is diggable by dig-capable creatures. It relies
    //! on the tile state the client knows, not on the real tile state
    //! Called on server side only
    bool isTileDiggableForClient(Tile* tile) const;

    //! \brief Called for each seat when a building is removed from the gamemap. That allows
    //! the seats to clear the pointers to the building that they may have
    void notifyBuildingRemovedFromGameMap(Building* building, Tile* tile);

    //! \brief Server side. Tells whether the workers of this seat have something to clean: a pile on a tile
    //! of the seat, or a room of the seat that needs cleaning (dirty enough).
    bool hasDirtToClean() const;

    void setVisibleBuildingOnTile(Building* building, Tile* tile);

    //! \brief Used on both server and client sides.
    void setPlayerSettings(bool koCreatures);

    /*! \brief Exports the tile data to the packet so that the client
     * associated to the seat have the needed information to display the
     * tile correctly
     */
    void exportTileToPacket(ODPacket& os, Tile* tile,
        bool hideSeatId) ;

    static bool sortForMapSave(Seat* s1, Seat* s2);

    static Seat* createRogueSeat(GameMap* gameMap);

    //! brief Loads seat data, optional room settings, first-arrival history and saved own-creature sight ages.
    bool importSeatFromStream(std::istream& is);
    //! brief Saves seat data, room settings, first-arrival history and own-creature sight ages.
    bool exportSeatToStream(std::ostream& os) const;
    static void loadFromLine(const std::string& line, Seat *s);

    static const std::string getFactionFromLine(const std::string& line);

    static const std::string PLAYER_TYPE_HUMAN;
    static const std::string PLAYER_TYPE_AI;
    static const std::string PLAYER_TYPE_INACTIVE;
    static const std::string PLAYER_TYPE_CHOICE;

    static const int32_t PLAYER_TYPE_INACTIVE_ID;
    static const int32_t PLAYER_ID_HUMAN_MIN;

    static const std::string PLAYER_FACTION_CHOICE;

    //! \brief Converts PlayerID used in the GUI into keeper AI enum
    static KeeperAIType playerIdToAIType(int32_t playerId);
    static int32_t aITypeToPlayerId(KeeperAIType type);

    //! \brief Returns the AI level loaded or selected for this seat.
    KeeperAIType getAiLevel() const { return mAiLevel; }
    //! \brief Records the selected AI level.
    void setAiLevel(KeeperAIType level) { mAiLevel = level; }
    //! \brief Takes the saved AI state for its first turn.
    std::vector<std::string> takeAiStateLoaded();

private:
    //! \brief The game map this seat belongs to
    KeeperAIType mAiLevel = KeeperAIType::nbAI;
    std::vector<std::pair<SpellType, uint32_t>> mSpellCooldownsLoaded;
    std::vector<std::string> mAiStateLoaded;
    GameMap* mGameMap;

    //! \brief The player sitting on this seat
    Player* mPlayer;
    TavernPayer mTavernPayer;
    SpaPayer mSpaPayer;
    CasinoPayout mCasinoPayout;
    bool mTavernPayerSet;
    bool mSpaPayerSet;
    bool mCasinoPayoutSet;

    //! \brief Counters shown in the level debriefing (server side, not saved)
    SeatStatistics mStatistics;

    //! \brief The total amount of gold coins mined by workers under this seat's control.
    int mGoldMined;

    //! \brief Seconds accumulated towards the next worker the living dungeon heart
    //! creates for this seat. Server side only, not saved with the level.
    double mAutoWorkerTimer;

    //! \brief Seconds the seat's mana has been too low to pay the upkeep of the workers
    //! above the free four. Server side only, not saved with the level.
    double mManaShortageSeconds;

    //! \brief Mana taken in one go (spells, trap shots, possession, champion, mana losses) since
    //! the last turn. Server side only, moved into mManaOneOffWindow by GameMap::updateSeatMana.
    double mManaOneOffPending;

    //! \brief The one-off mana taken in each of the last turns covering one second, used for
    //! the per second average shown on the HUD. Server side only.
    std::vector<double> mManaOneOffWindow;

    //! \brief Seconds left until the workers above the free four pop, or a negative
    //! value while that countdown is not running. Server side only, not saved with the level.
    double mWorkerPopCountdown;

    //! \brief True while an enemy creature is within range of the seat's living heart.
    //! Server side only, not saved with the level.
    bool mHeartDefenceActive;

    //! \brief True while the seat's heart has lost health during the current heart
    //! defence, so the runners head to the heart instead of rallying the fighters.
    //! Server side only, not saved with the level.
    bool mHeartDefenceHeartDamaged;

    //! \brief True while a creature of a hero seat is within range of the seat's living heart (the boss music).
    //! Server side only, not saved with the level.
    bool mHeartAttackedByHeroes;

    //! \brief The music threat (MusicRules::Threat) last sent to the player of the seat with the time limit.
    //! Server side only, not saved with the level: the first turn after a load sends it again.
    int32_t mMusicThreatSent;

    //! \brief The actual color that this color index translates into.
    Ogre::ColourValue mColorValue;

    //! \brief Currently unmet goals, the first Seat to empty this wins.
    std::vector<Goal*> mUncompleteGoals;

    //! \brief Currently met goals.
    std::vector<Goal*> mCompletedGoals;

    //! \brief Currently failed goals which cannot possibly be met in the future.
    std::vector<Goal*> mFailedGoals;

    //! \brief Contains all the seats allied with the current one, not including it. Used on server side only.
    std::vector<Seat*> mAlliedSeats;

    //! \brief The creatures the current seat is allowed to spawn (when following the conditions). CreatureDefinition
    //! are managed by the configuration manager and should NOT be deleted. The boolean will be set to false at beginning
    //! if the spawning conditions are not empty and are met, we will set it to true and force spawning of the related creature
    std::vector<std::pair<const CreatureDefinition*, bool> > mSpawnPool;

    //! Creature classes whose first arrival has already been announced.
    std::vector<std::string> mAnnouncedCreatureClasses;

    //! \brief The default workers spawned in temples.
    const CreatureDefinition* mDefaultWorkerClass;

    //! \brief List of all the tiles in the gamemap (used for human players seats only). The first vector stores the X position.
    //! The second vector stores the Y position. TileStateNotified contains information about the tile
    //! state (last tile state notified, vision last turn for this seat, vision for current turn, ...
    std::map<Tile*,TileStateNotified> mTilesStates;
    std::map<Tile*,TileStateNotified> mDraggableTilesStates;    

    //! \brief Tiles revealed by an outside source (like a tortured creature or the Reveal Enemy spell) with the number
    //! of turns left. Saved in the [RevealedTiles] block, so a running reveal goes on after loading.
    std::vector<std::pair<Tile*, uint32_t> > mRevealedTiles;

    //! \brief The revealed tiles of a loaded game (x, y and turns left); the tiles are looked up when the seat starts
    //! (initSeat), after the map is loaded.
    std::vector<std::pair<std::pair<int, int>, uint32_t> > mRevealedTilesLoaded;

    //! \brief The seconds left of the hand cooldown of a campaign level in a loaded game ([HandCooldown] block, 0 when
    //! the save has none); given to the player when the seat starts (initSeat).
    double mHandCooldownLoaded = 0.0;

    //! \brief The notified state of the tile, whether it belongs to the game map or to the
    //! draggable container, or nullptr if it belongs to neither. Never inserts anything:
    //! both maps are filled once, when their container is sized, and a tile missing from
    //! both is a tile of a container this seat was never told about.
    TileStateNotified* getTileStateNotified(Tile* tile);

    std::map<std::pair<int, int>, TileStateNotified> mTilesStateLoaded;
    //! Places beyond the map edge marked for digging; they have no tile and are never discovered.
    std::set<std::pair<int, int> > mEdgeDigMarks;
    //! Whether a saved sight-age section exists; legacy discovered tiles receive one initial grace period.
    bool mHasSavedOwnCreatureSightAges = false;

    std::vector<Tile*> mVisualDebugEntityTiles;

    //! \brief Index of the team in the gamemap (from 0 to N). Must be set when the seat is added to the gamemap
    //! and never changed after
    uint32_t mTeamIndex;

    bool mIsDebuggingVision;

    //! \brief True if the whole map is visible for the rest of the game. Only used on server
    //! side and not saved: a reveal is lost when the game is saved and loaded
    bool mIsMapRevealed;

    //! \brief Server side. The stored special boxes (gift box type and amount), in the order received.
    //! The counts per type are mirrored in SeatData::mStoredSpecials for the clients.
    std::vector<std::pair<int32_t, uint32_t> > mStoredSpecialBoxes;

    //! \brief Counter for skill points
    int32_t mSkillPoints;

    //! \brief Fraction (0 <= value < 1) of skill points not yet added to mSkillPoints; saved with the seat
    double mSkillPointsRemainder;

    //! \brief Currently researched Skill. This pointer is external and should not be deleted
    const Skill* mCurrentSkill;

    //! \brief true when the Skill tree Gui needs to be refreshed. Used by the game mode
    //! to know when to update its corresponding window.
    bool mGuiSkillNeedsRefresh;

    //! \brief Skills already done. This is used on both client and server side and should be updated
    std::vector<SkillType> mSkillDone;

    std::map<SkillType, uint32_t> mResearchLevels;

    //! \brief Skills pending. Used on both client and server side and should be updated.
    std::vector<SkillType> mSkillPending;

    //! \brief During seat configuration, we save temporary player id here
    int32_t mConfigPlayerId;
    int32_t mConfigTeamId;
    int32_t mConfigFactionIndex;

    //! \brief Names already announced by this keeper's ghost-room bells.
    std::set<std::string> mGhostBellTargets;
    //! \brief Weak reference to this seat's one merchant, owned by the map.
    MerchantEntity* mMerchant = nullptr;
    //! \brief Fractional gold already earned from merchant deals, persisted with the seat.
    double mMerchantGoldRemainder = 0.0;
    //! \brief Text records use transport names resolved to profile names by the client.
    std::deque<std::string> mMerchantHistory;
    //! \brief Potion sale records correspond one for one with the retained history.
    std::deque<std::pair<std::string, bool>> mMerchantPotionHistory;

    //! \brief Should the creatures fight to death or ko enemy creatures
    bool mKoCreatures;

    //! \brief Server side function. Sets mCurrentSkill to the first entry in mSkillPending. If the pending
    //! list in empty, mCurrentSkill will be set to null
    //! researchedType is the currently researched type if any (nullSkillType if none)
    void setNextSkill(SkillType researchedType);
    void completeResearch(SkillType type);

    //! \brief The level an entry has once the queued entries are done: the higher of its own level and its queued level
    //! \param type The research entry
    //! \param queuedBefore The (entry, level) pairs queued earlier in the same queue
    uint32_t getQueuedSkillLevel(SkillType type, const std::vector<std::pair<SkillType, int> >& queuedBefore) const;

    //! \brief Why an entry may not be queued for the given level, see canResearchLevel
    //! \return A short reason text or nullptr if the entry may be queued
    const char* getResearchGateFailure(SkillType type, int level, const std::vector<std::pair<SkillType, int> >& queuedBefore) const;

    //! \brief Adds the free level one skills (skills.cfg) that the level neither forbids nor withholds
    //! ([SkillNotFree]) to the given done list
    //! \param skills The done list to extend
    void addFreeLevelOneSkills(std::vector<SkillType>& skills) const;

    //! Fills mTilesStateLoaded with the tiles of the given tileVisual is the given istream.
    //! Returns 0 if the seat end tile has been reached, 1 if the read success and -1 if there is an error
    int readTilesVisualInitialStates(TileVisual tileVisual, std::istream& is);

    //! exports the tiles of the corresponding TileVisual this seat have seen
    void exportTilesVisualInitialStates(TileVisual tileVisual, std::ostream& os) const;
};

#endif // SEAT_H
