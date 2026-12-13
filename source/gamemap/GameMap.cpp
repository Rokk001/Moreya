/*!
 * \file   GameMap.cpp
 * \brief  The central object holding everything that is on the map
 *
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



#include "gamemap/GameMap.h"

#include "gamemap/LevelScript.h"

#include "ai/KeeperAIType.h"
#include "ai/BaseAI.h"
#include "ai/AiMind.h"
#include "creatureaction/CreatureAction.h"
#include "creaturemood/CreatureMood.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/MapLight.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/GhostBoxEntity.h"
#include "entities/Tile.h"
#include "entities/Weapon.h"
#include "entities/ItemDefinition.h"
#include "entities/ItemInstance.h"
#include "game/Campaign.h"
#include "game/CampaignLevelRules.h"
#include "game/CombatGroupManager.h"
#include "game/ItemDrops.h"
#include "game/RaidManager.h"
#include "game/CreatureRelationships.h"
#include "game/Player.h"
#include "game/Skill.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "game/Seat.h"
#include "game/WorkerAllocation.h"
#include "game/WorkerTargets.h"
#include "gamemap/LevelScriptRunner.h"
#include "gamemap/MapHandler.h"
#include "gamemap/Pathfinding.h"
#include "gamemap/TileSet.h"
#include "gamemap/DraggableTileContainer.h"
#include "goals/Goal.h"
#include "spawnconditions/SpawnCondition.h"
#include "modes/ModeManager.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/RelationshipPacket.h"
#include "network/ServerMode.h"
#include "network/ServerNotification.h"
#include "render/CreatureOverlayStatus.h"
#include "render/ODFrameListener.h"
#include "render/RenderManager.h"
#include "rooms/Room.h"
#include "rooms/RoomDungeonTemple.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomMerchant.h"
#include "rooms/RoomPortal.h"
#include "rooms/RoomTreasury.h"
#include "rooms/RoomType.h"
#include "rooms/WallTorchConfig.h"
#include "gamemap/WallCorners.h"
#include "spells/Spell.h"
#include "sound/SoundEffectsManager.h"
#include "sound/KeeperLines.h"
#include "sound/MusicRules.h"
#include "traps/Trap.h"
#include "traps/TrapType.h"
#include "traps/TrapManager.h"
#include "traps/TrapTargetRules.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/NameAliases.h"
#include "utils/Random.h"
#include "utils/ResourceManager.h"
#include "utils/Translation.h"

#include "ODApplication.h"
#include "sound/SoundEvents.h"

#include <OgreAxisAlignedBox.h>
#include <OgreEntity.h>
#include <OgreSceneNode.h>
#include <OgreTimer.h>


#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <queue>
#include <set>
#include <sstream>
#include <string>

const std::string DEFAULT_NICK = "You";
//! Highest value of the roll (0 to this value) that is compared with a chance in percent for a nemesis brawl
static const int32_t BRAWL_CHANCE_ROLL_MAX = 99;

//! \brief Definitions of the skirmish limits that are used by reference (std::min, std::max). The values are set in
//! the class, gcc needs these definitions for them.
const uint32_t GameMap::SKIRMISH_SPEED_MIN;
const uint32_t GameMap::SKIRMISH_SPEED_MAX;
const uint32_t GameMap::SKIRMISH_DURATION_MAX;
const uint32_t GameMap::SKIRMISH_PERCENT_MIN;
const uint32_t GameMap::SKIRMISH_PERCENT_MAX;
const uint32_t GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND;

using namespace std;

namespace
{
//! \brief Draws the index of an item a campaign bonus level unlocks with the server random generator.
//! \param count Number of candidates, at least 1.
uint32_t drawCampaignUnlock(uint32_t count)
{
    return static_cast<uint32_t>(Random::Uint(0, count - 1));
}

//! \brief Collects the item lines of the catalogue per quality name (Common, Rare, Epic) that a campaign
//! bonus level can unlock.
std::map<std::string, std::vector<std::string> > campaignUnlockCandidates(const GameMap& gameMap)
{
    std::map<std::string, std::vector<std::string> > candidates;
    const Quality qualities[] = { Quality::common, Quality::rare, Quality::epic };
    for(const ItemDefinition* definition : gameMap.getItemDefinitions())
    {
        for(Quality quality : qualities)
        {
            if(definition->getQuality(quality).mAvailable)
                candidates[qualityName(quality)].push_back(definition->getId());
        }
    }
    return candidates;
}

//! \brief The tile part of the mana income is capped: this many claimed tiles count at most
//! (global.cfg ManaIncomeTilesCap).
double manaIncomeTilesCap()
{
    return ConfigManager::getSingleton().getManaIncomeTilesCap();
}
//! \brief Mana each worker above the free ones costs to keep, per second (global.cfg WorkerManaUpkeepPerSecond).
double manaWorkerUpkeepPerSecond()
{
    return ConfigManager::getSingleton().getWorkerManaUpkeepPerSecond();
}

//! \brief Workers a seat holds before its living heart stops creating more. The heart sustains
//! these workers on its own, only the ones above them are paid from the mana reserves
//! (spells.cfg SummonWorkerNbHeart).
int autoWorkersTarget()
{
    return ConfigManager::getSingleton().getSpellConfigInt32("SummonWorkerNbHeart");
}
//! \brief Seconds the mana has to stay too low to pay the upkeep before the workers above the
//! free ones are doomed (global.cfg WorkerManaShortageSeconds).
double workerManaEvaluationSeconds()
{
    return ConfigManager::getSingleton().getWorkerManaShortageSeconds();
}
//! \brief Seconds the doomed workers have left, if the mana is still too low when it ends they pop
//! (global.cfg WorkerPopCountdownSeconds).
double workerPopCountdownSeconds()
{
    return ConfigManager::getSingleton().getWorkerPopCountdownSeconds();
}
//! \brief Seconds the living dungeon heart waits between two workers it creates (global.cfg AutoWorkerIntervalSeconds).
double autoWorkerIntervalSeconds()
{
    return ConfigManager::getSingleton().getAutoWorkerIntervalSeconds();
}

//! \brief Squared distance within which an enemy creature triggers the heart defence
//! (rooms.cfg DungeonHeartDefenceRange, in tiles).
int heartDefenceRangeSquared()
{
    const int range = static_cast<int>(ConfigManager::getSingleton().getRoomConfigDouble("DungeonHeartDefenceRange"));
    return range * range;
}

//! \brief True if the seat has completed a goal that is more than keeping its dungeon temple. A seat
//! whose only goal is to protect its temple does not win through its goals at once: the level script
//! wins it (campaign levels do that).
bool hasCompletedWinningGoal(Seat* seat)
{
    for(unsigned int i = 0; i < seat->numCompletedGoals(); ++i)
    {
        if(seat->getCompletedGoal(i)->getName() != "ProtectDungeonTemple")
            return true;
    }
    return false;
}

//! \brief Mana a seat gains per second: the heart plus one per claimed tile,
//! the tile part capped. The tiles of the heart area are not counted again.
//! \param numClaimedTiles The claimed tiles of the seat
//! \param numHeartTiles The tiles of the heart area of the seat
//! \param heartIncome Mana the dungeon heart produces on its own, per second (with the research of the seat)
double manaIncomePerSecond(unsigned int numClaimedTiles, unsigned int numHeartTiles, double heartIncome)
{
    const unsigned int tiles = numClaimedTiles > numHeartTiles
        ? numClaimedTiles - numHeartTiles
        : 0;
    double tilesIncome = static_cast<double>(tiles);
    if (tilesIncome > manaIncomeTilesCap())
        tilesIncome = manaIncomeTilesCap();
    tilesIncome *= ConfigManager::getSingleton().getManaPerClaimedTilePerSecond();
    return heartIncome + tilesIncome;
}

//! \brief Mana per second the workers of a seat cost together. The first four are free.
double manaUpkeepPerSecond(unsigned int numWorkers)
{
    if(numWorkers <= static_cast<unsigned int>(autoWorkersTarget()))
        return 0.0;

    return static_cast<double>(numWorkers - static_cast<unsigned int>(autoWorkersTarget()))
        * manaWorkerUpkeepPerSecond();
}
}

/*! \brief A helper class for the A* search in the GameMap::path function.
*
* This class stores the requisite information about a tile which is placed in
* the search queue for the A-star, or A*, algorithm which is used to
* calculate paths in the path function.
*
* The A* description can be found here:
* http://en.wikipedia.org/wiki/A*_search_algorithm
*/
class AstarEntry
{
public:
    AstarEntry() :
        tile    (nullptr),
        parent  (nullptr),
        g       (0.0),
        h       (0.0),
        mHasBeenProcessed (false)
    {}

    AstarEntry(Tile* tile, int x1, int y1, int x2, int y2) :
        tile    (tile),
        parent  (nullptr),
        g       (0.0),
        h       (0.0),
        mHasBeenProcessed (false)
    {
        h = computeHeuristic(x1, y1, x2, y2);
    }

    static double computeHeuristic(const int& x1, const int& y1, const int& x2, const int& y2)
    {
        return fabs(static_cast<double>(x2 - x1)) + fabs(static_cast<double>(y2 - y1));
    }

    //! \brief Sets the estimate of the remaining cost: the distance to the destination multiplied by the given
    //! factor (1 / best speed of the creature, the same unit as the cost of a step).
    void setHeuristic(const int& x1, const int& y1, const int& x2, const int& y2, double factor)
    {
        h = (fabs(static_cast<double>(x2 - x1)) + fabs(static_cast<double>(y2 - y1))) * factor;
    }

    inline double fCost() const
    { return g + h; }

    inline Tile* getTile() const
    { return tile; }

    inline bool getHasBeenProcessed() const
    { return mHasBeenProcessed; }

    inline void setHasBeenProcessed()
    { mHasBeenProcessed = true; }

    inline void setTile(Tile* newTile)
    { tile = newTile; }

    inline AstarEntry* getParent() const
    { return parent; }

    inline void setParent(AstarEntry* newParent)
    { parent = newParent; }

    inline const double& getG() const
    { return g; }

    inline void setG(const double& newG)
    { g = newG; }

private:
    Tile*       tile;
    AstarEntry* parent;
    double      g;
    double      h;
    bool        mHasBeenProcessed;
};

//! \brief An item of the A* open list: the cost of the entry when the item was pushed, the order of insertion
//! and the entry. An entry that gets a lower cost is pushed again, the older item is skipped when it comes up.
struct AstarOpenItem
{
    double mCost;
    uint32_t mSequence;
    AstarEntry* mEntry;
};

//! \brief Orders the A* open list so that the item with the lowest cost is on top. On equal cost the item
//! pushed first comes first.
struct AstarOpenItemOrder
{
    bool operator()(const AstarOpenItem& first, const AstarOpenItem& second) const
    {
        if(first.mCost != second.mCost)
            return first.mCost > second.mCost;

        return first.mSequence > second.mSequence;
    }
};


//! \brief Creates an empty map of the server or of a client with its level script, its combat groups and its raid.
GameMap::GameMap(bool isServerGameMap, NodeType nt) :
        TileContainer(isServerGameMap ? 15 : 0),
        everVisitedFlagPool(nullptr),
        mIsServerGameMap(isServerGameMap),
        mNodeType(nt),
        mGoldDensityPercent(SKIRMISH_PERCENT_DEFAULT),
        mManaRegenerationPercent(SKIRMISH_PERCENT_DEFAULT),
        mResearchLevelCap(0),
        mGameSpeedPercent(SKIRMISH_SPEED_DEFAULT),
        mGameDurationMinutes(0),
        mHeartDestroyedReward(SKIRMISH_HEART_REWARD_MANA),
        mGameDurationAnnounced(false),
        mTimeLimitSentSeconds(-1),
        mWaveCountdownSentSeconds(-1),
        mWaveCountdownToSend(-1),
        mRaidCountdownSentSeconds(-1),
        mRaidCountdownToSend(-1),
        mRaidGateClosedSent(0),
        mRaidGateClosedToSend(0),
        mRaidWaitsSent(0),
        mRaidWaitsToSend(0),
        mWallTorchesDirty(true),
        mWallTorchesVersion(0),
        mLocalPlayer(nullptr),
        mLocalPlayerNick(DEFAULT_NICK),
        mTurnNumber(-1),
        mSavedTurnNumber(0),
        mIsPaused(false),
        mTimePayDay(0),
        mLastTurnSeconds(0.0),
        mIsSandbox(false),
        mSandboxMode(*this),
        mFloodFillEnabled(false),
        mIsFOWActivated(true),
        mNumCallsTo_path(0),
        mAiManager(*this),
        mCreatureRelationships(nullptr),
        mTileSet(nullptr),
        mHighMap(nullptr),
        generator(42)
{
    mLevelScript.reset(new LevelScript());
    mCombatGroups.reset(new CombatGroupManager(*this));
    mRaid.reset(new RaidManager(*this));
    resetUniqueNumbers();
}

GameMap::~GameMap()
{
    clearAll();
}

LevelScript& GameMap::getLevelScript()
{
    return *mLevelScript;
}

const LevelScript& GameMap::getLevelScript() const
{
    return *mLevelScript;
}

//! \brief Returns the combat groups and the raid registry of the map.
CombatGroupManager& GameMap::getCombatGroups()
{
    return *mCombatGroups;
}

//! \brief Returns the combat groups and the raid registry of the map, read only.
const CombatGroupManager& GameMap::getCombatGroups() const
{
    return *mCombatGroups;
}

//! \brief Returns the raid of the map.
RaidManager& GameMap::getRaid()
{
    return *mRaid;
}

//! \brief Returns the raid of the map, read only.
const RaidManager& GameMap::getRaid() const
{
    return *mRaid;
}

std::string GameMap::serverStr()
{
    if (mIsServerGameMap)
        return std::string("SERVER - ");

    return std::string("CLIENT (" + getLocalPlayerNick() + ") - ");
}

bool GameMap::isInEditorMode() const
{
    if (isServerGameMap())
        return (ODServer::getSingleton().getServerMode() == ServerMode::ModeEditor);

    return (ODFrameListener::getSingleton().getModeManager()->getCurrentModeType() == ModeManager::EDITOR);
}

//! \brief Loads a level with shared equipment and item definitions and rebuilt holder registrations. The combat groups
//! start empty and take the raid registry and groups of the loaded file, and so does the raid. A shipped level must
//! match the checksum of the build (see MapHandler::readGameMapFromFile).
bool GameMap::loadLevel(const std::string& levelFilepath, bool strictOfficialCheck)
{
    // Relationship states of an earlier load that were never applied are dropped
    mPendingRelationshipStates.clear();
    // The raid registry and the combat groups come from the level (or saved game) that is loaded now
    mCombatGroups->clear();
    // The raid comes from the level (or saved game) that is loaded now
    mRaid->clear();

    // We reset the creature definitions
    clearClasses();
    for(std::pair<const std::string, CreatureDefinition*> it : ConfigManager::getSingleton().getCreatureDefinitions())
    {
        addClassDescription(it.second);
    }

    // We reset the weapons definitions
    clearWeapons();
    const std::vector<const Weapon*>& weapons = ConfigManager::getSingleton().getWeapons();
    for(const Weapon* def : weapons)
    {
        addWeapon(def);
    }
    clearItemDefinitions();
    for(const ItemDefinition* definition : ConfigManager::getSingleton().getItems())
        addItemDefinition(definition);

    // We add the rogue default seat (seatId = 0 and teamId = 0)
    Seat* rogueSeat = Seat::createRogueSeat(this);
    if(!addSeat(rogueSeat))
    {
        OD_LOG_ERR("Couldn't add rogue seat");
        delete rogueSeat;
    }

    if (MapHandler::readGameMapFromFile(levelFilepath, *this, strictOfficialCheck))
        setLevelFileName(levelFilepath);
        
    else
        return false;

    return true;
}

bool GameMap::createNewMap(int sizeX, int sizeY)
{
    if (!allocateMapMemory(sizeX, sizeY))
        return false;

    for (int jj = 0; jj < mMapSizeY; ++jj)
    {
        for (int ii = 0; ii < mMapSizeX; ++ii)
        {
            Tile* tile = new Tile(this, ii, jj);
            tile->setName(Tile::buildName(ii, jj));
            tile->setType(TileType::dirt);
            addTile(tile);
        }
    }

    mTurnNumber = -1;

    return true;
}


void GameMap::setProperPositions()
{
    for (int ii = 0; ii < mMapSizeX; ++ii)
    {
        for (int jj = 0; jj < mMapSizeY; ++jj)
        {
            Tile* tile = getTile(ii, jj);
            tile->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(ii), static_cast<Ogre::Real>(jj), 0.0f));
        }
    }
}


void GameMap::setAllFullnessAndNeighbors()
{
    for (int ii = 0; ii < mMapSizeX; ++ii)
    {
        for (int jj = 0; jj < mMapSizeY; ++jj)
        {
            Tile* tile = getTile(ii, jj);
            tile->setFullness(tile->getFullness());
            setTileNeighbors(tile);
        }
    }
}

//! \brief Clears map entities, definitions and ephemeral item ownership state, the combat groups and the raid.
void GameMap::clearAll()
{
    if(mNodeType == NodeType::MTILES_NODE)
    {
        clearCreatures();
        clearClasses();
        clearWeapons();
        clearItemDefinitions();
        clearTraps();

        clearMapLights();
        clearRooms();
        // NOTE : clearRenderedMovableEntities should be called after clearRooms because clearRooms will try to remove the objects from the room
        clearRenderedMovableEntities();
        clearSpells();

        processDeletionQueues();
        clearEverVisitedFlagTilesPools();
        clearTiles();
        processDeletionQueues();

        clearGoalsForAllSeats();
        mLevelScript->clear();
        mScriptEntries.clear();
        mCombatGroups->clear();
        mRaid->clear();
        // The blocks shown on marked places beyond the edge belong to the client map only
        if(!isServerGameMap() && RenderManager::getSingletonPtr() != nullptr)
            RenderManager::getSingleton().rrRefreshEdgeMarks(std::set<std::pair<int, int> >(), *this);
        clearSeats();
        mLocalPlayer = nullptr;
        clearPlayers();

        clearAiManager();
        setRelationshipsEnabled(false);

        mLocalPlayerNick = DEFAULT_NICK;
        mTurnNumber = -1;
        mSavedTurnNumber = 0;
        resetUniqueNumbers();
        mIsFOWActivated = true;
        mGoldDensityPercent = SKIRMISH_PERCENT_DEFAULT;
        mManaRegenerationPercent = SKIRMISH_PERCENT_DEFAULT;
        mResearchLevelCap = 0;
        mGameSpeedPercent = SKIRMISH_SPEED_DEFAULT;
        mGameDurationMinutes = 0;
        mHeartDestroyedReward = SKIRMISH_HEART_REWARD_MANA;
        mGameDurationAnnounced = false;
        mTimeLimitSentSeconds = -1;
        mWaveCountdownSentSeconds = -1;
        mWaveCountdownToSend = -1;
        mRaidCountdownSentSeconds = -1;
        mRaidCountdownToSend = -1;
        mRaidGateClosedSent = 0;
        mRaidGateClosedToSend = 0;
        mRaidWaitsSent = 0;
        mRaidWaitsToSend = 0;
        mWallTorches.clear();
        mWallTorchesDirty = true;
        ++mWallTorchesVersion;
        mWallTorchesSent.clear();
        mCreatureClassLimits.clear();
        mSkirmishSkillStates.clear();
        mSkirmishSkillStatesLevel.clear();
        mTimePayDay = 0;
        mLastTurnSeconds = 0.0;
        mIsSandbox = false;
        mSandboxMode.reset();

        // We check if the different vectors are empty
        if(!mActiveObjects.empty())
        {
            OD_LOG_ERR("mActiveObjects not empty size=" + Helper::toString(static_cast<uint32_t>(mActiveObjects.size())));
            for(GameEntity* entity : mActiveObjects)
            {
                OD_LOG_ERR("entity not removed=" + entity->getName());
            }
            mActiveObjects.clear();
        }
        if(!mAnimatedObjects.empty())
        {
            OD_LOG_ERR("mAnimatedObjects not empty size=" + Helper::toString(static_cast<uint32_t>(mAnimatedObjects.size())));
            for(GameEntity* entity : mAnimatedObjects)
            {
                OD_LOG_ERR("entity not removed=" + entity->getName());
            }
            mAnimatedObjects.clear();
        }
        if(!mEntitiesToDelete.empty())
        {
            OD_LOG_ERR("mEntitiesToDelete not empty size=" + Helper::toString(static_cast<uint32_t>(mEntitiesToDelete.size())));
            for(GameEntity* entity : mEntitiesToDelete)
            {
                OD_LOG_ERR("entity not removed=" + entity->getName());
            }
            mEntitiesToDelete.clear();
        }
        if(!mGameEntityClientUpkeep.empty())
        {
            OD_LOG_ERR("mGameEntityClientUpkeep not empty size=" + Helper::toString(static_cast<uint32_t>(mGameEntityClientUpkeep.size())));
            for(GameEntity* entity : mGameEntityClientUpkeep)
            {
                OD_LOG_ERR("entity not removed=" + entity->getName());
            }
            mGameEntityClientUpkeep.clear();
        }

    }
}

void GameMap::clearCreatures()
{
    // We need to work on a copy of mCreatures because removeFromGameMap will remove them from this vector
    std::vector<Creature*> creatures = mCreatures;
    for (Creature* creature : creatures)
    {
        creature->removeFromGameMap();
        creature->deleteYourself();
    }

    mCreatures.clear();
}

void GameMap::clearAiManager()
{
   mAiManager.clearAIList();
}

void GameMap::clearClasses()
{
    for (std::pair<const CreatureDefinition*,CreatureDefinition*>& def : mClassDescriptions)
    {
        if(def.second != nullptr)
            delete def.second;

        // On client side, classes are sent by network so they should be deleted
        if(!isServerGameMap())
            delete def.first;
    }
    mClassDescriptions.clear();
}

void GameMap::clearWeapons()
{
    for (std::pair<const Weapon*,Weapon*>& def : mWeapons)
    {
        if(def.second != nullptr)
            delete def.second;

        // On client side, weapons are sent by network so they should be deleted
        if(!isServerGameMap())
            delete def.first;
    }
    mWeapons.clear();
}

//! \brief Shares server catalogue lines or takes ownership of a received client line.
void GameMap::addItemDefinition(const ItemDefinition* definition)
{
    mItemDefinitions.push_back(definition);
    // The first line of an id stays the one found, as the catalogue order gives it
    mItemDefinitionIndex.insert(std::make_pair(definition->getId(), definition));
    mCreatureWeaponItems.clear();
}

//! \brief Looks the first item line with the creature class as its Creature up once per class.
const ItemDefinition* GameMap::getCreatureWeaponItem(const std::string& className) const
{
    std::map<std::string, const ItemDefinition*>::const_iterator cached = mCreatureWeaponItems.find(className);
    if(cached != mCreatureWeaponItems.end())
        return cached->second;
    const ItemDefinition* found = nullptr;
    for(const ItemDefinition* definition : mItemDefinitions)
    {
        if(!className.empty() && definition->getSlot() == "weapon" && definition->getCreature() == className)
        {
            found = definition;
            break;
        }
    }
    mCreatureWeaponItems[className] = found;
    return found;
}

//! \brief Looks up an item line in this map's authoritative catalogue; an item of an older file is found under its
//! current id.
const ItemDefinition* GameMap::getItemDefinition(const std::string& id) const
{
    // The index finds the line at once: the weapon advantages look the worn lines up for every bonus of a creature
    std::map<std::string, const ItemDefinition*>::const_iterator found = mItemDefinitionIndex.find(id);
    if(found != mItemDefinitionIndex.end())
        return found->second;
    // An item line of an older file under its former id
    const std::string current = NameAliases::resolve(id);
    if(current != id)
        return getItemDefinition(current);
    return nullptr;
}

//! \brief Releases network-owned definitions and clears all ephemeral item registration state, the campaign
//! items waiting for the merchant included.
void GameMap::clearItemDefinitions()
{
    if(!isServerGameMap())
    {
        for(const ItemDefinition* definition : mItemDefinitions)
            delete definition;
    }
    mItemDefinitions.clear();
    mItemDefinitionIndex.clear();
    mCreatureWeaponItems.clear();
    mNextEpicSerial = 1;
    mItemAuraGivers.clear();
    mCampaignMerchantGoods.clear();
}

//! \brief Queues an unlocked campaign item for the merchant of the seat; each queued item is sold once per map.
void GameMap::addCampaignMerchantGood(int seatId, Quality quality, const std::string& itemId)
{
    CampaignMerchantGood good;
    good.mSeatId = seatId;
    good.mQuality = quality;
    good.mItemId = itemId;
    mCampaignMerchantGoods.push_back(good);
}

//! \brief Creates the waiting unlocked items of the room's seat on its free tables, rolling their bonuses now.
void GameMap::stockCampaignMerchantGoods(RoomMerchant& room)
{
    if(!isServerGameMap() || mCampaignMerchantGoods.empty())
        return;

    Seat* seat = room.getSeat();
    if(seat == nullptr)
        return;

    std::vector<CampaignMerchantGood>::iterator it = mCampaignMerchantGoods.begin();
    while(it != mCampaignMerchantGoods.end())
    {
        if(it->mSeatId != seat->getId())
        {
            ++it;
            continue;
        }

        const ItemDefinition* definition = getItemDefinition(it->mItemId);
        if((definition == nullptr) || !definition->getQuality(it->mQuality).mAvailable)
        {
            OD_LOG_WRN("Campaign item unknown in the catalogue, not sold: item=" + it->mItemId + ", quality="
                + qualityName(it->mQuality));
            it = mCampaignMerchantGoods.erase(it);
            continue;
        }

        Tile* table = room.getFreeTable();
        if(table == nullptr)
            return;

        std::unique_ptr<ItemInstance> item = ItemInstance::create(*definition, it->mQuality);
        if(item.get() == nullptr)
        {
            OD_LOG_WRN("Campaign item could not be created, not sold: item=" + it->mItemId);
            it = mCampaignMerchantGoods.erase(it);
            continue;
        }

        if(it->mQuality == Quality::epic)
        {
            item->mEpicSerial = allocateEpicSerial();
            registerEpic(*item);
        }

        if(!room.addGoods(item, table))
            return;

        OD_LOG_INF("Campaign item put up for sale: item=" + it->mItemId + ", quality=" + qualityName(it->mQuality)
            + ", seat=" + Helper::toString(seat->getId()));
        it = mCampaignMerchantGoods.erase(it);
    }
}

//! \brief Reads "CampaignMerchant\t<seatId> <Quality> <itemId>" of a saved game.
bool GameMap::importCampaignMerchantInfoLine(const std::string& line)
{
    const std::string prefix = "CampaignMerchant\t";
    if(line.compare(0, prefix.size(), prefix) != 0)
        return false;

    std::istringstream input(line.substr(prefix.size()));
    int seatId = 0;
    std::string qualityText;
    std::string itemId;
    std::string trailing;
    Quality quality = Quality::poor;
    if(!(input >> seatId >> qualityText >> itemId) || (input >> trailing) || !parseQuality(qualityText, quality)
        || (quality == Quality::poor))
    {
        OD_LOG_WRN("Ignored invalid campaign merchant line: " + line);
        return true;
    }

    addCampaignMerchantGood(seatId, quality, itemId);
    return true;
}

//! \brief Writes the campaign items still waiting for a merchant table so that a loaded game sells each once.
void GameMap::exportCampaignMerchantInfo(std::ostream& os) const
{
    for(const CampaignMerchantGood& good : mCampaignMerchantGoods)
        os << "CampaignMerchant\t" << good.mSeatId << " " << qualityName(good.mQuality) << " " << good.mItemId << "\n";
}

//! \brief Selects uniformly among matching lines, gives each Epic its serial and logs it; a creature class
//! name keeps only the weapon item lines of that creature.
std::unique_ptr<ItemInstance> GameMap::rollItem(Quality quality, const std::string& slot,
    const std::string& weaponClass, const std::string& path, const std::string& creature)
{
    std::vector<const ItemDefinition*> candidates;
    for(const ItemDefinition* definition : mItemDefinitions)
    {
        if((!slot.empty() && definition->getSlot() != slot) ||
            (!weaponClass.empty() && definition->getWeaponClass() != weaponClass) ||
            (!path.empty() && definition->getPath() != path) ||
            (!creature.empty() && definition->getCreature() != creature) || !definition->getQuality(quality).mAvailable)
            continue;
        candidates.push_back(definition);
    }
    if(candidates.empty())
        return std::unique_ptr<ItemInstance>();
    const uint32_t index = Random::Uint(0, static_cast<uint32_t>(candidates.size() - 1));
    std::unique_ptr<ItemInstance> item = ItemInstance::create(*candidates[index], quality);
    if(item.get() != nullptr && quality == Quality::epic)
    {
        item->mEpicSerial = mNextEpicSerial++;
        registerEpic(*item);
        OD_LOG_INF("Created Epic item=" + item->mDefinitionId + ", serial=" + std::to_string(item->mEpicSerial));
    }
    return item;
}

//! \brief Collects the keeper creature types the level offers to its human keepers and rolls one Common weapon or
//! armour line made for one of them (CampaignLevelRules::lootBagLines); any Common item when none fits.
std::unique_ptr<ItemInstance> GameMap::rollLevelLootItem()
{
    const ConfigManager& config = ConfigManager::getSingleton();
    std::vector<CampaignLevelRules::CreatureType> types;
    for(const Seat* seat : mSeats)
    {
        if(seat->isRogueSeat() || (seat->getPlayerType() != Seat::PLAYER_TYPE_HUMAN) ||
           (seat->getFaction() == Seat::PLAYER_FACTION_CHOICE))
            continue;

        std::vector<std::string> classNames = config.getFactionSpawnPool(seat->getFaction());
        classNames.push_back(config.getFactionWorkerClass(seat->getFaction()));
        for(const std::string& className : classNames)
        {
            const CreatureDefinition* definition = getClassDescription(className);
            if(definition == nullptr)
                continue;

            // A fighter comes only when the level allows every room its spawn conditions need
            bool allowed = true;
            for(const SpawnCondition* condition : config.getCreatureSpawnConditions(definition))
            {
                RoomType roomType = RoomType::nullRoomType;
                if(!condition->getRequiredRoom(roomType))
                    continue;
                SkillType roomSkill = SkillManager::getRoomSkill(roomType);
                if((roomSkill == SkillType::nullSkillType) || seat->isSkillNotAllowed(roomSkill))
                    allowed = false;
            }
            if(!allowed)
                continue;

            CampaignLevelRules::CreatureType type;
            type.mClassName = definition->getClassName();
            type.mSkillGroup = definition->getSkillGroup();
            types.push_back(type);
        }
    }

    std::vector<CampaignLevelRules::ItemLine> lines;
    for(const ItemDefinition* definition : mItemDefinitions)
    {
        CampaignLevelRules::ItemLine line;
        line.mId = definition->getId();
        line.mSlot = definition->getSlot();
        line.mCreature = definition->getCreature();
        line.mGroup = definition->getGroup();
        line.mCommon = definition->getQuality(Quality::common).mAvailable;
        lines.push_back(line);
    }

    std::vector<size_t> candidates = CampaignLevelRules::lootBagLines(lines, types);
    if(candidates.empty())
    {
        OD_LOG_WRN("No Common weapon or armour line fits the creature types of the level, the loot bag holds any Common item");
        return rollItem(Quality::common);
    }
    size_t index = candidates[CampaignLevelRules::pickLine(candidates.size(), Random::Double(0.0, 1.0))];
    const ItemDefinition* chosen = getItemDefinition(lines[index].mId);
    if(chosen == nullptr)
        return rollItem(Quality::common);
    return ItemInstance::create(*chosen, Quality::common);
}
//! \brief Keeps the running Epic serial above every loaded Epic; Epics are not unique per map (plan
//! DROP-ITEMS-ROSTER 11.3f).
void GameMap::registerEpic(const ItemInstance& item)
{
    if(item.mQuality != Quality::epic)
        return;
    mNextEpicSerial = std::max(mNextEpicSerial, item.mEpicSerial + 1);
}

//! \brief Collects living same-seat aura sources once per turn.
void GameMap::updateItemAuraGivers()
{
    mItemAuraGivers.clear();
    for(Creature* creature : mCreatures)
    {
        if(creature->isAlive() && creature->getIsOnMap() &&
            (creature->getItemEffect("GuardWall") != 0.0 || creature->getItemEffect("Rally") != 0.0))
            mItemAuraGivers[creature->getSeat()].push_back(creature);
    }
}

//! \brief Sums a cached aura within the configured radius, ignoring departed sources.
double GameMap::getItemAura(const Creature& receiver, const std::string& effect) const
{
    const double auraRadius = ConfigManager::getSingleton().getItemSetting("ItemEffects", "ItemAuraRadius");
    const double auraRadiusSquared = auraRadius * auraRadius;
    std::map<const Seat*, std::vector<Creature*>>::const_iterator found = mItemAuraGivers.find(receiver.getSeat());
    if(found == mItemAuraGivers.end() || !receiver.getIsOnMap())
        return 0.0;
    double sum = 0.0;
    for(const Creature* source : found->second)
    {
        if(std::find(mCreatures.begin(), mCreatures.end(), source) == mCreatures.end() || !source->isAlive() ||
            !source->getIsOnMap() || source->getSeat() != receiver.getSeat())
            continue;
        const double dx = source->getPosition().x - receiver.getPosition().x;
        const double dy = source->getPosition().y - receiver.getPosition().y;
        if(dx * dx + dy * dy <= auraRadiusSquared)
            sum += source->getItemEffect(effect);
    }
    return sum;
}

void GameMap::clearRenderedMovableEntities(NodeType nt)
{
    // We need to work on a copy of mRenderedMovableEntities because removeFromGameMap will remove them from this vector
    std::vector<RenderedMovableEntity*> renderedMovableEntities = mRenderedMovableEntities;
    for (RenderedMovableEntity* obj : renderedMovableEntities)
    {
        obj->removeFromGameMap(this);
        obj->deleteYourself(this,nt);
    }

    mRenderedMovableEntities.clear();
}

void GameMap::clearPlayers()
{
    for (Player* player : mPlayers)
        delete player;

    mPlayers.clear();
}

void GameMap::resetUniqueNumbers()
{
    mUniqueNumberCreature = 0;
    mUniqueNumberMissileObj = 0;
    mUniqueNumberRoom = 0;
    mUniqueNumberRenderedMovableEntity = 0;
    mUniqueNumberTrap = 0;
    mUniqueNumberMapLight = 0;
    mUniqueFloodFillValue = 0;
}

void GameMap::addClassDescription(const CreatureDefinition *c)
{
    mClassDescriptions.push_back(std::pair<const CreatureDefinition*,CreatureDefinition*>(c, nullptr));
}

void GameMap::addWeapon(const Weapon* weapon)
{
    mWeapons.push_back(std::pair<const Weapon*,Weapon*>(weapon, nullptr));
}

const Weapon* GameMap::getWeapon(int index)
{
    if(index >= static_cast<int>(mWeapons.size()))
    {
        OD_LOG_ERR("index=" + Helper::toString(index));
        return nullptr;
    }

    std::pair<const Weapon*,Weapon*>& def = mWeapons[index];
    if(def.second != nullptr)
        return def.second;

    return def.first;
}

//! \brief Returns the equipment of that name; an equipment of an older file under its former name is found under its
//! current name (NameAliases::resolve).
const Weapon* GameMap::getWeapon(const std::string& name)
{
    for (std::pair<const Weapon*,Weapon*>& def : mWeapons)
    {
        if(def.second != nullptr)
        {
            if (def.second->getName().compare(name) == 0)
                return def.second;
        }
        else if(def.first->getName().compare(name) == 0)
            return def.first;
    }

    const std::string current = NameAliases::resolve(name);
    if(current != name)
        return getWeapon(current);
    return nullptr;
}

Weapon* GameMap::getWeaponForTuning(const std::string& name)
{
    for (std::pair<const Weapon*,Weapon*>& def : mWeapons)
    {
        if(def.second != nullptr)
        {
            if (def.second->getName().compare(name) == 0)
                return def.second;
        }
        else if(def.first->getName().compare(name) == 0)
        {
            // If the definition is not a copy, we make one because we want to keep the original so we are able
            // to save the changes if the map is saved
            def.second = new Weapon(*def.first);
            return def.second;
        }
    }

    // It is a new definition
    Weapon* def = new Weapon(name);
    mWeapons.push_back(std::pair<const Weapon*,Weapon*>(nullptr, def));
    return def;
}

uint32_t GameMap::numWeapons()
{
    return mWeapons.size();
}

void GameMap::saveLevelEquipments(std::ofstream& levelFile)
{
    for (std::pair<const Weapon*,Weapon*>& def : mWeapons)
    {
        if(def.second == nullptr)
            continue;

        Weapon::writeWeaponDiff(def.first, def.second, levelFile);
    }
}

//! \brief Registers a creature and discards unfinished crossing and lethal-shot history belonging to a reused name.
void GameMap::addCreature(Creature *cc)
{
    OD_LOG_INF(serverStr() + "Adding Creature " + cc->getName()
        + ", seatId=" + (cc->getSeat() != nullptr ? Helper::toString(cc->getSeat()->getId()) : std::string("null")));

    if(isServerGameMap())
    {
        mLevelScript->clearCreatureCrossings(cc->getName());
        mLevelScript->clearFatalShot(cc->getName());
    }
    mCreatures.push_back(cc);
}

void GameMap::removeCreature(Creature *c)
{
    OD_LOG_INF(serverStr() + "Removing Creature " + c->getName());

    std::vector<Creature*>::iterator it = std::find(mCreatures.begin(), mCreatures.end(), c);
    if(it == mCreatures.end())
    {
        OD_LOG_ERR("creature name=" + c->getName());
        return;
    }

    mCreatures.erase(it);
}

void GameMap::queueEntityForDeletion(GameEntity *ge)
{
    mEntitiesToDelete.push_back(ge);
}

//! \brief Returns the class description whose name is exactly the given name (the tuned one when the level tunes it),
//! nullptr when there is none.
static const CreatureDefinition* findClassDescriptionByName(
    std::vector<std::pair<const CreatureDefinition*,CreatureDefinition*> >& classDescriptions,
    const std::string& className)
{
    for (std::pair<const CreatureDefinition*,CreatureDefinition*>& def : classDescriptions)
    {
        if (def.second != nullptr)
        {
            if(def.second->getClassName().compare(className) == 0)
                return def.second;
        }
        else if(def.first->getClassName().compare(className) == 0)
            return def.first;
    }

    return nullptr;
}

//! \brief Looks the class up by its name; a removed class that older files may still name gives its successor.
const CreatureDefinition* GameMap::getClassDescription(const string &className)
{
    const CreatureDefinition* definition = findClassDescriptionByName(mClassDescriptions, className);
    if(definition != nullptr)
        return definition;

    const std::string successor = NameAliases::resolveCreatureClass(className);
    if(successor == className)
        return nullptr;

    return findClassDescriptionByName(mClassDescriptions, successor);
}

//! \brief The name itself for a class of this map, the successor of a removed class, else the name unchanged.
std::string GameMap::resolveClassName(const std::string& className)
{
    if(findClassDescriptionByName(mClassDescriptions, className) != nullptr)
        return className;

    const std::string successor = NameAliases::resolveCreatureClass(className);
    if((successor != className) && (findClassDescriptionByName(mClassDescriptions, successor) != nullptr))
        return successor;

    return className;
}

//! \brief resolveClassName, then, while an older file is read, the side rule of the seat (keeper and rogue seats).
std::string GameMap::resolveLoadedClassName(const std::string& className, const Seat* seat)
{
    const std::string resolved = resolveClassName(className);
    if(!mLoadingOldRosterCreatures || (seat == nullptr))
        return resolved;

    const bool heroSide = (seat->getFaction() == "Hero");
    const std::string sideClass = NameAliases::resolveOldCreatureClassForSide(resolved, heroSide);
    if((sideClass != resolved) && (getClassDescription(sideClass) != nullptr))
        return sideClass;

    return resolved;
}

CreatureDefinition* GameMap::getClassDescriptionForTuning(const std::string& name)
{
    for (std::pair<const CreatureDefinition*,CreatureDefinition*>& def : mClassDescriptions)
    {
        if(def.second != nullptr)
        {
            if (def.second->getClassName().compare(name) == 0)
                return def.second;
        }
        else if(def.first->getClassName().compare(name) == 0)
        {
            def.second = new CreatureDefinition(*def.first);
            return def.second;
        }
    }

    // An older level that tunes a removed class tunes its successor
    const std::string successor = resolveClassName(name);
    if(successor != name)
        return getClassDescriptionForTuning(successor);

    // It is a new definition
    CreatureDefinition* def = new CreatureDefinition(name);
    mClassDescriptions.push_back(std::pair<const CreatureDefinition*,CreatureDefinition*>(nullptr, def));
    return def;
}

std::vector<Creature*> GameMap::getCreaturesByAlliedSeat(const Seat* seat) const
{
    std::vector<Creature*> tempVector;

    // Loop over all the creatures in the GameMap and add them to the temp vector if their seat matches the one in parameter.
    for (Creature* creature : mCreatures)
    {
        if (seat->isAlliedSeat(creature->getSeat()) && creature->isAlive())
            tempVector.push_back(creature);
    }

    return tempVector;
}

std::vector<Creature*> GameMap::getCreaturesBySeat(const Seat* seat) const
{
    std::vector<Creature*> tempVector;

    // Loop over all the creatures in the GameMap and add them to the temp vector if their seat matches the one in parameter.
    for (Creature* creature : mCreatures)
    {
        if (creature->getSeat() == seat && creature->isAlive())
            tempVector.push_back(creature);
    }

    return tempVector;
}

Creature* GameMap::getWorkerToPickupBySeat(Seat* seat)
{
    // 1 - Take idle worker
    // 2 - Take fighting/fleeing
    // 3 - Take claimers
    // 4 - Take diggers
    // 5 - Take gold digger/depositers or all the rest
    // For each, we pickup the highest leveled available

    uint32_t idleWorkerLevel = 0;
    Creature* idleWorker = nullptr;
    uint32_t fightingWorkerLevel = 0;
    Creature* fightingWorker = nullptr;
    uint32_t claimerWorkerLevel = 0;
    Creature* claimerWorker = nullptr;
    uint32_t diggerWorkerLevel = 0;
    Creature* diggerWorker = nullptr;
    uint32_t otherWorkerLevel = 0;
    Creature* otherWorker = nullptr;
    std::vector<Creature*> creatures = getCreaturesBySeat(seat);
    for(Creature* creature : creatures)
    {
        if(!creature->getDefinition()->isWorker())
            continue;

        // Creatures in containment cannot be picked up like that
        if(creature->isInContainment())
            continue;

        if(!creature->tryPickup(seat))
            continue;

        bool isIdle = true;
        bool isFighting = false;
        bool isClaiming = false;
        bool isDigging = false;

        for(const std::unique_ptr<CreatureAction>& action : creature->getActions())
        {
            switch(action.get()->getType())
            {
                case CreatureActionType::fight:
                case CreatureActionType::flee:
                    isIdle = false;
                    isFighting = true;
                    break;

                case CreatureActionType::searchGroundTileToClaim:
                case CreatureActionType::claimGroundTile:
                    isIdle = false;
                    isClaiming = true;
                    break;

                case CreatureActionType::searchTileToDig:
                case CreatureActionType::digTile:
                    isIdle = false;
                    isDigging = true;
                    break;

                case CreatureActionType::walkToTile:
                    // We do nothing
                    break;

                default:
                    // Other
                    isIdle = false;
                    break;
            }
        }

        if(isIdle)
        {
            if(creature->getLevel() > idleWorkerLevel)
            {
                idleWorker = creature;
                idleWorkerLevel = creature->getLevel();
            }
        }
        else if(isFighting)
        {
            if(creature->getLevel() > fightingWorkerLevel)
            {
                fightingWorker = creature;
                fightingWorkerLevel = creature->getLevel();
            }
        }
        else if(isClaiming)
        {
            if(creature->getLevel() > claimerWorkerLevel)
            {
                claimerWorker = creature;
                claimerWorkerLevel = creature->getLevel();
            }
        }
        else if(isDigging)
        {
            if(creature->getLevel() > diggerWorkerLevel)
            {
                diggerWorker = creature;
                diggerWorkerLevel = creature->getLevel();
            }
        }
        else
        {
            if(creature->getLevel() > otherWorkerLevel)
            {
                otherWorker = creature;
                otherWorkerLevel = creature->getLevel();
            }
        }
    }
    if(idleWorker != nullptr)
        return idleWorker;
    else if(fightingWorker != nullptr)
        return fightingWorker;
    else if(claimerWorker != nullptr)
        return claimerWorker;
    else if(diggerWorker != nullptr)
        return diggerWorker;
    else if(otherWorker != nullptr)
        return otherWorker;

    return nullptr;
}

//! \brief Selects an owned fighter using the existing fleeing, idle, room-work and fighting priority.
Creature* GameMap::getFighterToPickupBySeat(Seat* seat)
{
    // 1 - Take fleeing fighters
    // 2 - Take idle fighters
    // 3 - Take busy (working/eating) fighters
    // 4 - Then take fighting fighters or all the rest
    // For each, we pickup the highest leveled available

    uint32_t idleFighterLevel = 0;
    Creature* idleFighter = nullptr;
    uint32_t fleeingFighterLevel = 0;
    Creature* fleeingFighter = nullptr;
    uint32_t busyFighterLevel = 0;
    Creature* busyFighter = nullptr;
    uint32_t otherFighterLevel = 0;
    Creature* otherFighter = nullptr;
    std::vector<Creature*> creatures = getCreaturesBySeat(seat);
    for(Creature* creature : creatures)
    {
        if(creature->getDefinition()->isWorker())
            continue;

        if(!creature->tryPickup(seat))
            continue;

        bool isIdle = true;
        bool isFleeing = false;
        bool isBusy = false;

        for(const std::unique_ptr<CreatureAction>& action : creature->getActions())
        {
            switch(action.get()->getType())
            {
                case CreatureActionType::flee:
                    isIdle = false;
                    isFleeing = true;
                    break;

                case CreatureActionType::searchFood:
                case CreatureActionType::searchJob:
                case CreatureActionType::useRoom:
                case CreatureActionType::crackBox:
                case CreatureActionType::harvestHerbs:
                case CreatureActionType::brewPotion:
                    isIdle = false;
                    isBusy = true;
                    break;

                case CreatureActionType::walkToTile:
                    // We do nothing
                    break;

                default:
                    // Other
                    isIdle = false;
                    break;
            }
        }

        if(isFleeing)
        {
            if(creature->getLevel() > fleeingFighterLevel)
            {
                fleeingFighter = creature;
                fleeingFighterLevel = creature->getLevel();
            }
        }
        else if(isIdle)
        {
            if(creature->getLevel() > idleFighterLevel)
            {
                idleFighter = creature;
                idleFighterLevel = creature->getLevel();
            }
        }
        else if(isBusy)
        {
            if(creature->getLevel() > busyFighterLevel)
            {
                busyFighter = creature;
                busyFighterLevel = creature->getLevel();
            }
        }
        else
        {
            if(creature->getLevel() > otherFighterLevel)
            {
                otherFighter = creature;
                otherFighterLevel = creature->getLevel();
            }
        }
    }
    if(fleeingFighter != nullptr)
        return fleeingFighter;
    else if(idleFighter != nullptr)
        return idleFighter;
    else if(busyFighter != nullptr)
        return busyFighter;
    else if(otherFighter != nullptr)
        return otherFighter;

    return nullptr;
}

void GameMap::addAnimatedObject(MovableGameEntity *a)
{
    mAnimatedObjects.push_back(a);
}

void GameMap::removeAnimatedObject(MovableGameEntity *a)
{
    std::vector<MovableGameEntity*>::iterator it = std::find(mAnimatedObjects.begin(), mAnimatedObjects.end(), a);
    if(it == mAnimatedObjects.end())
        return;

    mAnimatedObjects.erase(it);
}

MovableGameEntity* GameMap::getAnimatedObject(const std::string& name) const
{
    for (MovableGameEntity* mge : mAnimatedObjects)
    {
        if (mge->getName().compare(name) == 0)
            return mge;
    }

    return nullptr;
}

void GameMap::addRenderedMovableEntity(RenderedMovableEntity *obj)
{
    OD_LOG_INF(serverStr() + "Adding rendered object " + obj->getName()
        + ",MeshName=" + obj->getMeshName());
    mRenderedMovableEntities.push_back(obj);
}

void GameMap::removeRenderedMovableEntity(RenderedMovableEntity *obj)
{
    OD_LOG_INF(serverStr() + "Removing rendered object " + obj->getName()
        + ",MeshName=" + obj->getMeshName());
    std::vector<RenderedMovableEntity*>::iterator it = std::find(mRenderedMovableEntities.begin(), mRenderedMovableEntities.end(), obj);
    if(it == mRenderedMovableEntities.end())
    {
        OD_LOG_ERR("obj name=" + obj->getName());
        return;
    }

    mRenderedMovableEntities.erase(it);
}

RenderedMovableEntity* GameMap::getRenderedMovableEntity(const std::string& name)
{
    for(RenderedMovableEntity* renderedMovableEntity : mRenderedMovableEntities)
    {
        if(name.compare(renderedMovableEntity->getName()) == 0)
            return renderedMovableEntity;
    }
    return nullptr;
}

void GameMap::addActiveObject(GameEntity *a)
{
    // Active objects are only used on server side
    if(!isServerGameMap())
        return;

    mActiveObjects.push_back(a);
}

void GameMap::removeActiveObject(GameEntity *a)
{
    // Active objects are only used on server side
    if(!isServerGameMap())
        return;

    std::vector<GameEntity*>::iterator it = std::find(mActiveObjects.begin(), mActiveObjects.end(), a);
    if(it == mActiveObjects.end())
    {
        OD_LOG_ERR("ActiveObject name=" + a->getName());
        return;
    }

    mActiveObjects.erase(it);
}

unsigned int GameMap::numClassDescriptions()
{
    return mClassDescriptions.size();
}

void GameMap::saveLevelClassDescriptions(std::ofstream& levelFile)
{
    for (std::pair<const CreatureDefinition*,CreatureDefinition*>& def : mClassDescriptions)
    {
        if(def.second == nullptr)
            continue;

        CreatureDefinition::writeCreatureDefinitionDiff(def.first, def.second, levelFile, ConfigManager::getSingleton().getCreatureDefinitions());
    }
}

const CreatureDefinition* GameMap::getClassDescription(int index)
{
    std::pair<const CreatureDefinition*,CreatureDefinition*>& def = mClassDescriptions[index];
    if(def.second != nullptr)
        return def.second;
    else
        return def.first;
}

void GameMap::setPendingRelationshipStates(const std::vector<RelationshipCreatureState>& states)
{
    mPendingRelationshipStates = states;
}

void GameMap::applyPendingRelationshipStates()
{
    // Taken out of the member first, so that the states are applied once even if createAllEntities runs again
    std::vector<RelationshipCreatureState> states;
    states.swap(mPendingRelationshipStates);
    for(size_t i = 0; i < states.size(); ++i)
    {
        Creature* creature = getCreature(states[i].mName);
        if(creature == nullptr)
        {
            OD_LOG_WRN("Saved relationship state of unknown creature " + states[i].mName);
            continue;
        }

        creature->setRelationshipState(states[i]);
        // Read back what the creature holds now, so that the restored state can be verified in the log
        RelationshipCreatureState restored;
        creature->getRelationshipState(restored);
        // The fields after captors are appended, so the earlier "rageTurns=N, captors=M" text stays the same
        std::string captorNames;
        for(size_t j = 0; j < restored.mCaptors.size(); ++j)
        {
            if(j > 0)
                captorNames += "|";
            captorNames += restored.mCaptors[j];
        }
        OD_LOG_INF("Restored relationship state of " + states[i].mName + ", rageTurns="
            + std::to_string(restored.mRageTurnsLeft) + ", captors=" + std::to_string(restored.mCaptors.size())
            + ", rageSeat=" + std::to_string(restored.mRageSeatId) + ", brawlOpponent=" + restored.mBrawlOpponent
            + ", brawlTurns=" + std::to_string(restored.mBrawlTurnsLeft) + ", captorNames=" + captorNames
            + ", grief=" + std::to_string(restored.mGriefMood));
    }
}

//! \brief Creates loaded entities and restores closed boxes before room-owned action continuation, and on the server
//! the saved possessions of AI keepers. The server first reinforces the wall corners the loaded map shows.
void GameMap::createAllEntities()
{
    mTileSet = ConfigManager::getSingleton().getTileSet(mTileSetName);
    mHighMap = ConfigManager::getSingleton().getHighMap(mTileSetName);
    
    if(isServerGameMap())
    {
        // The wall corners the loaded map already shows are reinforced before the rooms look for their active
        // spots, which may lie on such walls
        reinforceWallCornersOnLoad();

        // Set positions and update active spots
        for (RenderedMovableEntity* rendered : mRenderedMovableEntities)
        {
            rendered->setPosition(rendered->getPosition());
        }

        for (Room* room : mRooms)
        {
            room->updateActiveSpots(this);
        }

        for (Spell* spell : mSpells)
        {
            spell->setPosition(spell->getPosition());
        }

        for (Trap* trap : mTraps)
        {
            trap->updateActiveSpots();
        }

        for (Creature* creature : mCreatures)
        {
            //Set up definition for creature. This was previously done in createMesh for some reason.
            creature->setupDefinition(*this, *ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker());
            //Set position to update info on what tile the creature is in.
            creature->setPosition(creature->getPosition());
            //Doesn't do anything currently.
            //creature->restoreInitialEntityState();
        }

        // The neutral creatures are on the map from the start of a level: a level that was never played outfits them
        // by the outfit rule of the heroes (plan DROP-ITEMS-ROSTER 11.3d point 9); a saved game keeps their items
        if(!isInEditorMode() && getSavedTurnNumber() == 0)
        {
            for(Creature* creature : mCreatures)
            {
                if(creature->getSeat() != nullptr && creature->getSeat()->isRogueSeat())
                    ItemDrops::outfit(*creature, "neutral");
            }
        }

        // The definitions are set up now, so the saved relationship states of the creatures can be restored
        applyPendingRelationshipStates();
    }
    else
    {
        // Saved relationship states are only applied on the server
        mPendingRelationshipStates.clear();

        // On client we create meshes
        // Create OGRE entities for map tiles
        for (int jj = 0; jj < getMapSizeY(); ++jj)
        {
            for (int ii = 0; ii < getMapSizeX(); ++ii)
            {
                getTile(ii,jj)->createMesh(mNodeType);
            }
        }

        // Create OGRE entities for rendered entities
        for (RenderedMovableEntity* rendered : mRenderedMovableEntities)
        {
            rendered->createMesh(mNodeType);
            rendered->setPosition(rendered->getPosition());
        }

        // Create OGRE entities for the creatures
        for (Creature* creature : mCreatures)
        {
            creature->setupDefinition(*this, *ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker());
            creature->createMesh();
            creature->setPosition(creature->getPosition());
        }

        // Create OGRE entities for the map lights.
        for (MapLight* mapLight: mMapLights)
        {
            mapLight->createMesh();
            mapLight->setPosition(mapLight->getPosition());
        }

        // Create OGRE entities for the rooms
        for (Room* room : mRooms)
        {
            room->createMesh();
        }

        // Create OGRE entities for the rooms
        for (Trap* trap : mTraps)
        {
            trap->createMesh();
        }

        // Create OGRE entities for spells
        for (Spell* spell : mSpells)
        {
            spell->createMesh();
            spell->setPosition(spell->getPosition());
        }
    }

    // Resolve closed-box contents only after every ghost and creature exists.
    if(isServerGameMap())
        for(RenderedMovableEntity* rendered : mRenderedMovableEntities)
            if(rendered->getObjectType() == GameEntityType::ghostBoxEntity)
                rendered->restoreInitialEntityState();

    for (Room* room : mRooms)
    {
        room->restoreInitialEntityState();
    }

    // Bind all saved hunters before any room can assign fresh hunts during the first upkeep.
    if(isServerGameMap())
    {
        for(Creature* creature : mCreatures) creature->restoreGhostHuntLayout();
        for(Creature* creature : mCreatures) creature->restoreGhostHunt();
        // A possession an AI keeper was running when the game was saved goes on, before the first upkeep in which
        // the follow group would leave a leader that is not possessed yet
        for(Creature* creature : mCreatures)
            creature->restoreSavedPossession();
    }

    for (Trap* trap : mTraps)
    {
        trap->restoreInitialEntityState();
    }

    //Doesn't do anything currently
    /*
    for (Spell* spell : mSpells)
    {
        spell->restoreInitialEntityState();
    }

    for (RenderedMovableEntity* rendered : mRenderedMovableEntities)
    {
        rendered->restoreInitialEntityState();
    }*/

    OD_LOG_INF("entities created");
}


void GameMap::destroyAllEntities()
{
    // Destroy OGRE entities for map tiles
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            Tile* tile = getTile(ii,jj);
            tile->destroyMesh();
        }
    }

    // Destroy OGRE entities for the creatures
    for (Creature* creature : mCreatures)
    {
        creature->destroyMesh();
    }

    // Destroy OGRE entities for the map lights.
    for (MapLight* mapLight : mMapLights)
    {
        mapLight->destroyMesh();
    }

    // Destroy OGRE entities for the rooms
    for (Room *currentRoom : mRooms)
    {
        currentRoom->destroyMesh();
    }

    // Destroy OGRE entities for the traps
    for (Trap* trap : mTraps)
    {
        trap->destroyMesh();
    }
}

Creature* GameMap::getCreature(const std::string& cName) const
{
    for (Creature* creature : mCreatures)
    {
        if (creature->getName().compare(cName) == 0)
            return creature;
    }
    return nullptr;
}

void GameMap::setRelationshipsEnabled(bool enabled)
{
    if(!enabled)
    {
        delete mCreatureRelationships;
        mCreatureRelationships = nullptr;
        return;
    }

    if(mCreatureRelationships != nullptr)
        return;

    mCreatureRelationships = new CreatureRelationships(
        RelationshipSettings::fromConfig(ConfigManager::getSingleton().getRelationshipsConfig()));
    mCreatureRelationships->setGenderLookup(std::bind(&GameMap::getCreatureGender, this, std::placeholders::_1));
}

std::string GameMap::getCreatureGender(const std::string& creatureName) const
{
    Creature* creature = getCreature(creatureName);
    if(creature == nullptr)
        return std::string();

    return creature->getGender();
}

void GameMap::checkRelationshipBrawls()
{
    if(mCreatureRelationships == nullptr)
        return;

    const RelationshipSettings& settings = mCreatureRelationships->getSettings();
    if(!isBrawlCheckTurn(mTurnNumber, settings))
        return;

    std::vector<CreatureRelationships::Pair> pairs;
    mCreatureRelationships->getNemesisPairs(pairs);
    for(size_t i = 0; i < pairs.size(); ++i)
    {
        Creature* creatureA = getCreature(pairs[i].first);
        Creature* creatureB = getCreature(pairs[i].second);
        if((creatureA == nullptr) || (creatureB == nullptr) || (creatureA->getSeat() != creatureB->getSeat()))
            continue;

        if(!creatureA->canStartBrawl() || !creatureB->canStartBrawl())
            continue;

        Tile* tileA = creatureA->getPositionTile();
        Tile* tileB = creatureB->getPositionTile();
        double dx = static_cast<double>(tileA->getX() - tileB->getX());
        double dy = static_cast<double>(tileA->getY() - tileB->getY());
        if(!isWithinBrawlDistance(dx, dy, settings))
            continue;

        if(!brawlChanceHit(Random::Int(0, BRAWL_CHANCE_ROLL_MAX), settings))
            continue;

        if(!pathExists(creatureA, tileA, tileB))
            continue;

        creatureA->startBrawl(*creatureB);
    }
}

//! \brief Lets the rampaging creatures start brawls with own creatures. The rules are the brawl rules of the relationships
//! (check interval, chance, distance, end conditions), which apply also when the relationships are switched off.
void GameMap::checkRampageBrawls()
{
    bool anyRampage = false;
    for(Creature* creature : mCreatures)
    {
        if(creature->isRampaging())
        {
            anyRampage = true;
            break;
        }
    }
    if(!anyRampage)
        return;

    const RelationshipSettings settings = (mCreatureRelationships != nullptr) ? mCreatureRelationships->getSettings() :
        RelationshipSettings::fromConfig(ConfigManager::getSingleton().getRelationshipsConfig());
    if(!isBrawlCheckTurn(mTurnNumber, settings))
        return;

    for(Creature* rampager : mCreatures)
    {
        if(!rampager->isRampaging() || !rampager->canStartBrawl(true))
            continue;

        Tile* tileA = rampager->getPositionTile();
        std::vector<Creature*> victims;
        for(Creature* other : mCreatures)
        {
            if((other == rampager) || (other->getSeat() != rampager->getSeat()) || other->isRampaging() ||
               !other->canStartBrawl(true))
            {
                continue;
            }

            Tile* tileB = other->getPositionTile();
            double dx = static_cast<double>(tileA->getX() - tileB->getX());
            double dy = static_cast<double>(tileA->getY() - tileB->getY());
            if(isWithinBrawlDistance(dx, dy, settings))
                victims.push_back(other);
        }
        if(victims.empty())
            continue;

        if(!brawlChanceHit(Random::Int(0, BRAWL_CHANCE_ROLL_MAX), settings))
            continue;

        Creature* victim = victims[Random::Uint(0, victims.size() - 1)];
        if(!pathExists(rampager, tileA, victim->getPositionTile()))
            continue;

        rampager->startBrawl(*victim, true);
    }
}

void GameMap::sendRelationshipTierChanges()
{
    if(mCreatureRelationships == nullptr)
        return;

    std::vector<RelationshipTierChange> changes;
    mCreatureRelationships->takeTierChanges(changes);
    for(const RelationshipTierChange& change : changes)
    {
        // Both creatures belong to the same keeper. If one is already gone, the client drops
        // its pairs together with the creature.
        Creature* creature = getCreature(change.mCreatureA);
        if(creature == nullptr)
            continue;

        Seat* seat = creature->getSeat();
        if((seat == nullptr) || (seat->getPlayer() == nullptr))
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::relationshipTier, seat->getPlayer());
        writeRelationshipTier(serverNotification->mPacket, change.mCreatureA, change.mCreatureB,
            change.mNewTier, false);
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void GameMap::sendRelationshipTiers(Seat* seat)
{
    if((mCreatureRelationships == nullptr) || (seat == nullptr) || (seat->getPlayer() == nullptr))
        return;

    std::vector<RelationshipTierChange> tiers;
    mCreatureRelationships->getTiers(tiers);
    for(const RelationshipTierChange& tier : tiers)
    {
        Creature* creature = getCreature(tier.mCreatureA);
        if((creature == nullptr) || (creature->getSeat() != seat))
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::relationshipTier, seat->getPlayer());
        writeRelationshipTier(serverNotification->mPacket, tier.mCreatureA, tier.mCreatureB,
            tier.mNewTier, true);
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

namespace
{
//! \brief Lets the wall corner rule read the tiles of the server game map
class GameMapWallCorners : public WallCornerMap
{
public:
    //! \brief Reads the tiles of the given map
    explicit GameMapWallCorners(const GameMap& gameMap) :
        mGameMap(gameMap)
    {}

    //! \brief Returns what the rule needs to know about the tile (x, y): whether it is solid, whether it is an
    //! earth wall nobody has reinforced, and the keeper who owns it completely
    WallCornerTileInfo getTileInfo(int32_t x, int32_t y) const override
    {
        Tile* tile = mGameMap.getTile(x, y);
        if(tile == nullptr)
            return WallCornerTileInfo();

        // Only an earth (dirt) wall can be reinforced; rock, gold, lava and water never become corners
        bool claimed = tile->isClaimed() && (tile->getSeat() != nullptr);
        int32_t claimSeatId = claimed ? tile->getSeat()->getId() : -1;
        return WallCorners::makeTileInfo(tile->getFullness() > 0.0, tile->getType() == TileType::dirt, claimSeatId);
    }

private:
    const GameMap& mGameMap;
};
} // namespace

//! \brief Reinforces the earth wall corners of the seat that the claim of the tile completes, without letting them
//! look for further corners
void GameMap::reinforceWallCornersAfterClaim(Tile* tile, Seat* seat)
{
    if(!isServerGameMap() || isInEditorMode() || (tile == nullptr) || (seat == nullptr))
        return;

    GameMapWallCorners map(*this);
    std::vector<WallCorner> corners;
    WallCorners::findCornersAfterClaim(map, tile->getX(), tile->getY(), seat->getId(), corners);
    for(const WallCorner& corner : corners)
    {
        Tile* cornerTile = getTile(corner.mX, corner.mY);
        if(cornerTile == nullptr)
            continue;

        OD_LOG_INF(serverStr() + "Wall corner " + Tile::displayAsString(cornerTile)
            + " reinforced for seat=" + Seat::displayAsString(seat));
        cornerTile->claimTile(seat, false);
    }
}

//! \brief Reinforces the earth wall corners the loaded map already shows, all found before the first one is
//! reinforced
void GameMap::reinforceWallCornersOnLoad()
{
    if(!isServerGameMap() || isInEditorMode())
        return;

    GameMapWallCorners map(*this);
    std::vector<WallCorner> corners;
    WallCorners::findCornersOnLoad(map, getMapSizeX(), getMapSizeY(), corners);
    for(const WallCorner& corner : corners)
    {
        Tile* cornerTile = getTile(corner.mX, corner.mY);
        Seat* seat = getSeatById(corner.mSeatId);
        if((cornerTile == nullptr) || (seat == nullptr))
            continue;

        OD_LOG_INF(serverStr() + "Wall corner " + Tile::displayAsString(cornerTile)
            + " reinforced on load for seat=" + Seat::displayAsString(seat));
        cornerTile->claimTile(seat, false);
    }
}

void GameMap::updateWallTorches()
{
    if(!isServerGameMap())
        return;

    if(mWallTorchesDirty)
    {
        mWallTorchesDirty = false;

        // What the placement needs to know about each tile
        int32_t sizeX = getMapSizeX();
        int32_t sizeY = getMapSizeY();
        std::vector<WallTorchTileInfo> infos(static_cast<size_t>(sizeX) * static_cast<size_t>(sizeY));
        std::map<Room*, int32_t> roomIndices;
        for(int32_t y = 0; y < sizeY; ++y)
        {
            for(int32_t x = 0; x < sizeX; ++x)
            {
                Tile* tile = getTile(x, y);
                if(tile == nullptr)
                    continue;

                WallTorchTileInfo& info = infos[static_cast<size_t>(y) * static_cast<size_t>(sizeX) + static_cast<size_t>(x)];
                Seat* tileSeat = tile->getSeat();
                if(tile->getFullness() > 0.0)
                {
                    // Only a reinforced wall can carry a torch
                    if((tileSeat != nullptr) && (tile->getTileVisual() == TileVisual::claimedFull))
                    {
                        info.mWallSeatId = tileSeat->getId();
                        info.mWallTeamId = tileSeat->getTeamId();
                    }
                    continue;
                }

                Room* room = tile->getCoveringRoom();
                if(room != nullptr)
                {
                    // The rooms are numbered by their first tile, row by row
                    std::map<Room*, int32_t>::iterator itRoom = roomIndices.find(room);
                    if(itRoom == roomIndices.end())
                    {
                        int32_t newIndex = static_cast<int32_t>(roomIndices.size());
                        itRoom = roomIndices.insert(std::pair<Room*, int32_t>(room, newIndex)).first;
                    }
                    info.mRoomIndex = itRoom->second;
                    info.mBlocked = (room->getBuildingObjects().find(tile) != room->getBuildingObjects().end());
                }

                // No torch faces water, lava, a bridge or a door
                if((tile->getType() == TileType::water) || (tile->getType() == TileType::lava) || tile->getHasBridge())
                    continue;

                Trap* trap = tile->getCoveringTrap();
                if((trap != nullptr) && trap->isDoor())
                    continue;

                if((tileSeat != nullptr) && tile->isClaimed())
                    info.mOpenTeamId = tileSeat->getTeamId();
            }
        }

        WallTorchConfig config = WallTorchConfig::load();
        std::vector<WallTorch> placed;
        WallTorches::compute(sizeX, sizeY, infos, config.mPlacement, placed);
        mWallTorches.clear();
        for(const WallTorch& torch : placed)
            mWallTorches[WallTorches::getKey(torch.mX, torch.mY, torch.mDir, sizeX)] = torch;
    }

    int32_t sizeX = getMapSizeX();
    for(Seat* seat : mSeats)
    {
        if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
            continue;

        // The first time (or after a reset) the seat gets the whole list
        bool full = (mWallTorchesSent.find(seat) == mWallTorchesSent.end());
        std::set<uint32_t>& sent = mWallTorchesSent[seat];

        // Torches on tiles the seat has seen that it does not have yet
        std::vector<const WallTorch*> added;
        for(const std::pair<const uint32_t, WallTorch>& p : mWallTorches)
        {
            if(sent.find(p.first) != sent.end())
                continue;

            Tile* tile = getTile(p.second.mX, p.second.mY);
            if((tile == nullptr) || !seat->hasSeenTile(tile))
                continue;

            added.push_back(&p.second);
        }

        // Torches the seat has that are gone. They are only taken back while the seat sees the wall,
        // so that a change out of sight is not given away
        std::vector<uint32_t> removed;
        for(uint32_t key : sent)
        {
            if(mWallTorches.find(key) != mWallTorches.end())
                continue;

            int32_t index = static_cast<int32_t>(key / WallTorches::NB_DIRECTIONS);
            Tile* tile = getTile(index % sizeX, index / sizeX);
            if((tile == nullptr) || seat->hasVisionOnTile(tile))
                removed.push_back(key);
        }

        if(!full && added.empty() && removed.empty())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::wallTorches, seat->getPlayer());
        serverNotification->mPacket << full;
        uint32_t nbRemoved = removed.size();
        serverNotification->mPacket << nbRemoved;
        for(uint32_t key : removed)
        {
            int32_t index = static_cast<int32_t>(key / WallTorches::NB_DIRECTIONS);
            int32_t dir = static_cast<int32_t>(key % WallTorches::NB_DIRECTIONS);
            serverNotification->mPacket << (index % sizeX) << (index / sizeX) << dir;
            sent.erase(key);
        }
        uint32_t nbAdded = added.size();
        serverNotification->mPacket << nbAdded;
        for(const WallTorch* torch : added)
        {
            serverNotification->mPacket << torch->mX << torch->mY << torch->mDir << torch->mSeatId;
            sent.insert(WallTorches::getKey(torch->mX, torch->mY, torch->mDir, sizeX));
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void GameMap::resetWallTorchesSent(Seat* seat)
{
    mWallTorchesSent.erase(seat);
}

void GameMap::updateWallTorchesFromPacket(ODPacket& is)
{
    bool full;
    uint32_t nbRemoved;
    OD_ASSERT_TRUE(is >> full >> nbRemoved);
    if(full)
        mWallTorches.clear();

    int32_t sizeX = getMapSizeX();
    for(uint32_t i = 0; i < nbRemoved; ++i)
    {
        int32_t x;
        int32_t y;
        int32_t dir;
        OD_ASSERT_TRUE(is >> x >> y >> dir);
        mWallTorches.erase(WallTorches::getKey(x, y, dir, sizeX));
    }

    uint32_t nbAdded;
    OD_ASSERT_TRUE(is >> nbAdded);
    for(uint32_t i = 0; i < nbAdded; ++i)
    {
        WallTorch torch;
        OD_ASSERT_TRUE(is >> torch.mX >> torch.mY >> torch.mDir >> torch.mSeatId);
        mWallTorches[WallTorches::getKey(torch.mX, torch.mY, torch.mDir, sizeX)] = torch;
    }
    ++mWallTorchesVersion;
}

//! \brief Advances the map after refreshing the per-seat equipment aura cache.
void GameMap::doTurn(double timeSinceLastTurn)
{
    OD_LOG_INF("Computing turn " + Helper::toString(mTurnNumber) + ", timeSinceLastTurn=" + Helper::toString(timeSinceLastTurn));
    unsigned int numCallsTo_path_atStart = mNumCallsTo_path;

    mLastTurnSeconds = timeSinceLastTurn;
    updateItemAuraGivers();
    uint32_t miscUpkeepTime = doMiscUpkeep(timeSinceLastTurn);

    if(isServerGameMap())
    {
        LevelScriptRunner::doTurn(*this);
        checkGameDuration();
        if(mCreatureRelationships != nullptr)
        {
            mCreatureRelationships->doTurn(mTurnNumber);
            checkRelationshipBrawls();
            sendRelationshipTierChanges();
        }
        checkRampageBrawls();
    }

    for (Seat* seat : mSeats)
    {
        if(seat->getPlayer() == nullptr)
            continue;

        seat->getPlayer()->upkeepPlayer(timeSinceLastTurn);
    }

    if(mIsSandbox && mIsServerGameMap)
        mSandboxMode.doTurn();

    OD_LOG_INF("During this turn there were " + Helper::toString(mNumCallsTo_path - numCallsTo_path_atStart)
        + " calls to GameMap::path(), miscUpkeepTime=" + Helper::toString(miscUpkeepTime));
}

void GameMap::doPlayerAITurn(double timeSinceLastTurn)
{
    mAiManager.doTurn(timeSinceLastTurn);
}

//! \brief Updates upkeep, including payday notices for human and AI keepers. On the server the raid and then the
//! combat groups are decided before the creatures act. Every seat gets the places of its portals, its portal limit and
//! its count of portal creatures (the portal rule), and level 1 of the research Portal with its first portal.
unsigned long int GameMap::doMiscUpkeep(double timeSinceLastTurn)
{
    Tile *tempTile;
    Ogre::Timer stopwatch;
    unsigned long int timeTaken;

    // We check if it is pay day
    mTimePayDay += timeSinceLastTurn;
    if((mTimePayDay >= ConfigManager::getSingleton().getTimePayDay()))
    {
        mTimePayDay = 0;
        getLevelScript().recordEvent("Level", "payday");
        // We only notify players with a dungeon temple
        for(Player* player : getPlayers())
        {
            if(player->getHasLost())
                continue;

            // We notify the player if he owns a fighter only
            bool isCreatureSeat = false;
            for(Creature* creature : mCreatures)
            {
                if(creature->getSeat() != player->getSeat())
                    continue;

                if(creature->getDefinition()->isWorker())
                    continue;

                isCreatureSeat = true;
                break;
            }

            if(!isCreatureSeat)
                continue;

            if(!player->getIsHuman())
            {
                AiEvent event = {AiEventType::Payday, nullptr, nullptr, -1, 0.0,
                    this->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
                this->notifyAi(*player, event);
                continue;
            }

            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::chatServer, player);
            serverNotification->mPacket << Translation::makeReference("msg.payday") << EventShortNoticeType::majorGameEvent;
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }

        for(Creature* creature : mCreatures)
        {
            creature->itsPayDay();
        }
    }

    // Loop over all the filled seats in the game and check all the unfinished goals for each seat.
    // Add any seats with no remaining goals to the winningSeats vector.
    for (Seat* seat : mSeats)
    {
        if(seat->getPlayer() == nullptr)
            continue;

        // Check the previously completed goals to make sure they are still met.
        seat->checkAllCompletedGoals();

        // Check the goals and move completed ones to the completedGoals list for the seat.
        //NOTE: Once seats are placed on this list, they stay there even if goals are unmet.  We may want to change this.
        // A sandbox level has no goals: a seat without goals must not win at once
        if (!mIsSandbox && seat->checkAllGoals() == 0 && seat->numFailedGoals() == 0 && hasCompletedWinningGoal(seat))
            addWinningSeat(seat);

        // The portal rule: the seat gets level 1 of the research Portal with its first claimed portal, every own portal
        // gives places by that research and the portal limit follows from them
        grantPortalResearchLevelOne(seat);
        seat->mPortalPlaces = getPortalPlaces(seat);
        seat->mNumCreaturesFightersMax = getMaxNumberCreatures(seat);

        // Set the creatures count to 0. It will be reset by the next count in doTurn()
        seat->mNumCreaturesFighters = 0;
        seat->mNumCreaturesPortal = 0;
        seat->mNumCreaturesWorkers = 0;
    }

    // Count how many creatures the player controls
    for(Creature* creature : mCreatures)
    {
        // Check to see if the creature has died.
        if (!creature->isAlive())
            continue;

        Seat *tempSeat = creature->getSeat();
        if(tempSeat == nullptr)
            continue;

        // We only count fighters; the fighters that came through a portal of their keeper take its portal places
        if (creature->getDefinition()->isWorker())
            ++(tempSeat->mNumCreaturesWorkers);
        else
        {
            ++(tempSeat->mNumCreaturesFighters);
            if(creature->takesPortalPlace())
                ++(tempSeat->mNumCreaturesPortal);
        }
    }

    // At each upkeep, we re-compute tiles with vision
    for (Seat* seat : mSeats)
        seat->clearTilesWithVision();

    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            getTile(ii,jj)->clearVision();
        }
    }

    // Compute vision. We need to compute every seats including AI because
    // a human can be allied with an AI and they would share vision
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            getTile(ii,jj)->computeVisibleTiles();
        }
    }

    for (Creature* creature : mCreatures)
    {
        creature->computeVisibleTiles();
    }

    for (Spell* spell : mSpells)
    {
        spell->computeVisibleTiles();
    }

    // Seats that got the whole map revealed (gift box) see every tile
    for (Seat* seat : mSeats)
    {
        if(!seat->isMapRevealed())
            continue;

        for (int jj = 0; jj < getMapSizeY(); ++jj)
        {
            for (int ii = 0; ii < getMapSizeX(); ++ii)
            {
                getTile(ii,jj)->notifyVision(seat);
            }
        }
    }

    // Tiles revealed by game events (like a tortured creature) stay visible for their number of turns
    for (Seat* seat : mSeats)
        seat->applyRevealedTiles();

    for (Seat* seat : mSeats)
    {
        if(!seat->getIsDebuggingVision())
            continue;

        seat->refreshSeatVisualDebug();
    }

    // We send to each seat the list of tiles he has vision on
    for (Seat* seat : mSeats)
        seat->sendVisibleTiles();

    // The wall torches follow the tiles the seats have seen, so they are sent after the tiles
    if(isServerGameMap())
        updateWallTorches();

    // Refresh keeper work and fixed assignments before creatures act this turn.
    if(isServerGameMap())
    {
        for(Seat* seat : mSeats)
        {
            if(seat->getPlayer() == nullptr)
                continue;
            refreshWorkerTargets(*seat);
            WorkerAllocation::refreshFixed(*seat);
        }

        // The raid runs its countdown and lets its groups come before the combat groups are decided (nothing without
        // a raid)
        mRaid->update();

        // The combat groups are decided with this turn's vision, before the creatures act (the permanent groups of every
        // faction in every mode, combat system G1)
        mCombatGroups->update();
    }
    // Carry out the upkeep round of all the active objects in the game.
    // Here, we work on a copy of the active objects list because they might
    // try to remove themselves which would break the iterator
    std::vector<GameEntity*> activeObjects = mActiveObjects;
    for(GameEntity* ge : activeObjects)
        ge->doUpkeep();

    // Count the mana well tiles owned by each seat. They give extra mana each turn
    std::map<Seat*, uint32_t> nbManaWellTilesPerSeat;
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            Tile* vaultTile = getTile(ii,jj);
            if((vaultTile->getType() != TileType::manaWell) || !vaultTile->isClaimed())
                continue;

            ++nbManaWellTilesPerSeat[vaultTile->getSeat()];
        }
    }

    // Carry out the upkeep round for each seat. This means recomputing how much gold is
    // available in their treasuries, how much mana they gain/lose during this turn, etc.
    for (Seat* seat : mSeats)
    {
        if(seat->getPlayer() == nullptr)
            continue;

        seat->computeSeatBeginTurn();

        // Add the amount of mana this seat accrued this turn if the player has a dungeon temple
        if(seat->getNbRooms(RoomType::dungeonTemple) == 0)
        {
            seat->getPlayer()->notifyNoMoreDungeonTemple();
        }
        uint32_t nbManaWellTiles = 0;
        std::map<Seat*, uint32_t>::const_iterator itVault = nbManaWellTilesPerSeat.find(seat);
        if(itVault != nbManaWellTilesPerSeat.end())
            nbManaWellTiles = itVault->second;
        updateSeatMana(seat, nbManaWellTiles, timeSinceLastTurn);
        updateSeatAutoWorkers(seat, timeSinceLastTurn);
        updateSeatHeartDefense(seat);

        // Update the count on how much gold is available in all of the treasuries claimed by the given seat.
        seat->mGold = 0;
        seat->mGoldMax = 0;
        for (Room* room : getRooms())
        {
            if(room->getSeat() != seat)
                continue;

            seat->mGold += room->getTotalGoldStored();
            seat->mGoldMax += room->getTotalGoldStorage();
        }
    }

    // Determine the number of tiles claimed by each seat.
    // Begin by setting the number of claimed tiles for each seat to 0.
    for (Seat* seat : mSeats)
        seat->setNumClaimedTiles(0);

    // Now loop over all of the tiles, if the tile is claimed increment the given seats count.
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            tempTile = getTile(ii,jj);

            // Check to see if the current tile is claimed by anyone.
            if (tempTile->isClaimed())
            {
                // Increment the count of the seat who owns the tile.
                tempTile->getSeat()->incrementNumClaimedTiles();
            }
        }
    }

    timeTaken = stopwatch.getMicroseconds();
    return timeTaken;
}

//! \brief Computes the mana income and upkeep of the seat; the heart part of the income follows the mana flow research.
void GameMap::updateSeatMana(Seat* seat, uint32_t nbManaWellTiles, double timeSinceLastTurn)
{
    // The one-off mana taken this turn joins the turns of the last second, the HUD shows their
    // average per second. The mana itself was already reduced where it was taken.
    seat->mManaOneOffWindow.push_back(seat->mManaOneOffPending);
    seat->mManaOneOffPending = 0.0;
    size_t windowTurns = static_cast<size_t>(ODApplication::turnsPerSecond + 0.5);
    if (windowTurns < 1)
        windowTurns = 1;
    while (seat->mManaOneOffWindow.size() > windowTurns)
        seat->mManaOneOffWindow.erase(seat->mManaOneOffWindow.begin());
    double oneOffInWindow = 0.0;
    for (size_t i = 0; i < seat->mManaOneOffWindow.size(); ++i)
        oneOffInWindow += seat->mManaOneOffWindow[i];
    seat->mManaOneOffPerSecond = oneOffInWindow * ODApplication::turnsPerSecond
        / static_cast<double>(windowTurns);

    if (seat->getNbRooms(RoomType::dungeonTemple) == 0)
    {
        seat->mManaDelta = 0.0;
        seat->mManaIncomePerSecond = 0.0;
        seat->mManaUpkeepPerSecond = 0.0;
        return;
    }

    // The tiles of the heart area are part of the heart income and not counted again
    unsigned int numHeartTiles = 0;
    for (Room* room : getRooms())
    {
        if (room->getSeat() != seat)
            continue;
        if (room->getType() != RoomType::dungeonTemple)
            continue;
        if (room->getHP(nullptr) <= 0.0)
            continue;
        numHeartTiles += room->numCoveredTiles();
    }

    // The skirmish mana regeneration setting scales the income, not the worker upkeep
    // Each claimed mana well tile adds its bonus on top of the claimed tile income
    // The heart produces the mana of the config (rooms.cfg DungeonHeartManaPerSecond), raised by the Mana Flow research
    const double heartIncome = SkillManager::getResearchValue(seat, SkillType::keeperManaFlow,
        ConfigManager::getSingleton().getRoomConfigDouble("DungeonHeartManaPerSecond"), ResearchEffect::HeartMana);
    seat->mManaIncomePerSecond = (manaIncomePerSecond(seat->getNumClaimedTiles(), numHeartTiles, heartIncome)
        + nbManaWellTiles * ConfigManager::getSingleton().getManaWellBonusPerTile())
        * mManaRegenerationPercent / 100.0;
    // The armed traps keep draining mana as well
    double trapUpkeepPerSecond = 0.0;
    for (Trap* trap : getTraps())
    {
        if (trap->getSeat() != seat)
            continue;
        trapUpkeepPerSecond += trap->getManaUpkeepPerSecond() * trap->getNbActivatedTiles();
    }
    seat->mManaUpkeepPerSecond = manaUpkeepPerSecond(seat->getNumCreaturesWorkers()) + trapUpkeepPerSecond;
    seat->mManaDelta = (seat->mManaIncomePerSecond - seat->mManaUpkeepPerSecond)
        / ODApplication::turnsPerSecond;
    seat->mMana += seat->mManaDelta;

    // Upkeep never brings the mana below 0, running dry is what makes the workers pop
    bool shortage = false;
    if (seat->mMana < 0.0)
    {
        seat->mMana = 0.0;
        shortage = true;
    }
    updateSeatWorkerPop(seat, shortage, timeSinceLastTurn);
    const double maxMana = ConfigManager::getSingleton().getMaxManaPerSeat();
    if (seat->mMana > maxMana)
        seat->mMana = maxMana;
}

void GameMap::updateSeatWorkerPop(Seat* seat, bool shortage, double timeSinceLastTurn)
{
    if (!shortage || seat->getNumCreaturesWorkers() <= autoWorkersTarget())
    {
        // The mana covers the upkeep again or there is nothing left to pop
        seat->mManaShortageSeconds = 0.0;
        seat->mWorkerPopCountdown = -1.0;
        return;
    }

    if (seat->mWorkerPopCountdown < 0.0)
    {
        seat->mManaShortageSeconds += timeSinceLastTurn;
        if (seat->mManaShortageSeconds >= workerManaEvaluationSeconds())
            seat->mWorkerPopCountdown = workerPopCountdownSeconds();
        return;
    }

    seat->mWorkerPopCountdown -= timeSinceLastTurn;
    if (seat->mWorkerPopCountdown > 0.0)
        return;

    // Every worker above the free four is lost
    int numToPop = seat->getNumCreaturesWorkers() - autoWorkersTarget();
    std::vector<Creature*> workers;
    for (Creature* creature : mCreatures)
    {
        if (numToPop <= 0)
            break;
        if (creature->getSeat() != seat || !creature->isAlive())
            continue;
        if (!creature->getDefinition()->isWorker())
            continue;
        workers.push_back(creature);
        --numToPop;
    }
    for (Creature* worker : workers)
    {
        worker->fireRemoveEntityToSeatsWithVision(this);
        worker->removeEntityFromPositionTile();
        worker->removeFromGameMap(this);
        worker->deleteYourself(this, getNodeType());
    }

    if (seat->getPlayer() != nullptr)
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, seat->getPlayer());
        serverNotification->mPacket
            << Translation::makeReference("msg.ziv.vanished")
            << EventShortNoticeType::majorGameEvent;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        fireKeeperLine(seat->getPlayer(), SoundRelativeKeeperStatements::ZivsVanished);
    }

    seat->mManaShortageSeconds = 0.0;
    seat->mWorkerPopCountdown = -1.0;
}

void GameMap::updateSeatAutoWorkers(Seat* seat, double timeSinceLastTurn)
{
    if (seat->getNumCreaturesWorkers() >= autoWorkersTarget())
    {
        // At the target the heart is done creating and the clock starts over
        seat->mAutoWorkerTimer = 0.0;
        return;
    }

    // Only a living heart creates workers
    Room* heartRoom = nullptr;
    for (Room* room : getRooms())
    {
        if (room->getSeat() != seat)
            continue;
        if (room->getType() != RoomType::dungeonTemple)
            continue;
        if (room->getHP(nullptr) <= 0.0)
            continue;
        heartRoom = room;
        break;
    }
    if (heartRoom == nullptr)
    {
        seat->mAutoWorkerTimer = 0.0;
        return;
    }

    Tile* heartTile = static_cast<RoomDungeonTemple*>(heartRoom)->getHeartTile();
    const CreatureDefinition* classToSpawn = seat->getWorkerClassToSpawn();
    if (heartTile == nullptr || classToSpawn == nullptr)
    {
        seat->mAutoWorkerTimer = 0.0;
        return;
    }

    seat->mAutoWorkerTimer += timeSinceLastTurn;
    while (seat->mAutoWorkerTimer >= autoWorkerIntervalSeconds()
        && seat->getNumCreaturesWorkers() < autoWorkersTarget())
    {
        seat->mAutoWorkerTimer -= autoWorkerIntervalSeconds();
        Creature* newCreature = new Creature(this, classToSpawn, seat);
        newCreature->addToGameMap();
        Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(heartTile->getX()),
                                    static_cast<Ogre::Real>(heartTile->getY()),
                                    static_cast<Ogre::Real>(0.0));
        newCreature->addParticleEffect("SummonWorker", 3);
        newCreature->createMesh();
        newCreature->setPosition(spawnPosition);
        seat->notifyCreatureArrival(classToSpawn->getClassName());
        ++seat->mNumCreaturesWorkers;
    }
}

//! \brief Starts and ends the heart defence of the seat and notes whether heroes are among the enemies at the heart;
//! when it starts, a human keeper hears the alarm sting and the keeper line. Only an enemy that can walk to the heart
//! counts: a creature in range behind earth or rock (a sealed cave) is no attack on the heart.
void GameMap::updateSeatHeartDefense(Seat* seat)
{
    // Only a living heart is defended
    Room* heartRoom = nullptr;
    for (Room* room : getRooms())
    {
        if (room->getSeat() != seat)
            continue;
        if (room->getType() != RoomType::dungeonTemple)
            continue;
        if (room->getHP(nullptr) <= 0.0)
            continue;
        heartRoom = room;
        break;
    }

    Tile* heartTile = heartRoom != nullptr
        ? static_cast<RoomDungeonTemple*>(heartRoom)->getHeartTile()
        : nullptr;
    if (heartRoom == nullptr || heartTile == nullptr)
    {
        // No living heart: no defence, and a running defence ends
        seat->mHeartDefenceActive = false;
        seat->mHeartDefenceHeartDamaged = false;
        seat->mHeartAttackedByHeroes = false;
        return;
    }

    // The nearest living enemy creature in range of the heart; a hero among the enemies in range means heroes attack
    // the heart (the boss music of the keeper)
    Tile* nearestEnemyTile = nullptr;
    int nearestDistanceSquared = heartDefenceRangeSquared() + 1;
    bool heroInRange = false;
    for (Creature* creature : getCreatures())
    {
        if (creature == nullptr)
            continue;
        if (creature->getSeat() == nullptr || seat->isAlliedSeat(creature->getSeat()))
            continue;
        if (!creature->isAlive() || !creature->getIsOnMap())
            continue;
        // An enemy knocked out to death (it only lies there until it dies or is carried off) or held in a prison is no
        // threat: counting it kept every worker of the seat at the heart until it died (owner decision 791).
        if (creature->isKoDeath() || creature->isInContainment())
            continue;
        Tile* creatureTile = creature->getPositionTile();
        if (creatureTile == nullptr)
            continue;
        const int distanceSquared = Pathfinding::squaredDistanceTile(*heartTile, *creatureTile);
        // An enemy in range that has no way to the heart (walled in, for example the sealed cave of a level) does
        // not attack it: it neither starts the defence nor sounds the alarm
        if ((distanceSquared <= heartDefenceRangeSquared()) && !pathExists(creature, creatureTile, heartTile))
            continue;
        if ((distanceSquared <= heartDefenceRangeSquared()) && SandboxMode::isHeroSeat(creature->getSeat()))
            heroInRange = true;
        if (distanceSquared < nearestDistanceSquared)
        {
            nearestDistanceSquared = distanceSquared;
            nearestEnemyTile = creatureTile;
        }
    }
    seat->mHeartAttackedByHeroes = heroInRange;

    if (nearestEnemyTile == nullptr)
    {
        // No enemy in range: everyone returns to normal work
        seat->mHeartDefenceActive = false;
        seat->mHeartDefenceHeartDamaged = false;
        return;
    }

    // While an enemy is in range, a damaged heart takes the runners to itself
    seat->mHeartDefenceHeartDamaged =
        heartRoom->getHP(nullptr) < static_cast<RoomDungeonTemple*>(heartRoom)->getHeartMaxHP();

    if (!seat->mHeartDefenceActive)
    {
        // The defence starts: the alarm call sounds, not the combat music
        seat->mHeartDefenceActive = true;
        Player* owner = seat->getPlayer();
        if (owner != nullptr && owner->getIsHuman() && !owner->getHasLost())
        {
            std::vector<Seat*> seats;
            seats.push_back(seat);
            fireRelativeSound(seats, SoundInterface::UnderAttack);
            fireRelativeSound(seats, SoundRelativeKeeperStatements::HeartUnderAttack);
        }
    }
}

Tile* GameMap::getHeartDefenceTargetTile(Creature& runner, Seat* seat)
{
    Room* heartRoom = nullptr;
    for (Room* room : getRooms())
    {
        if (room->getSeat() != seat)
            continue;
        if (room->getType() != RoomType::dungeonTemple)
            continue;
        if (room->getHP(nullptr) <= 0.0)
            continue;
        heartRoom = room;
        break;
    }
    Tile* heartTile = heartRoom != nullptr
        ? static_cast<RoomDungeonTemple*>(heartRoom)->getHeartTile()
        : nullptr;
    if (heartTile == nullptr)
        return nullptr;

    // A damaged heart takes the runners; otherwise they rally the nearest fighter
    Tile* runnerTile = runner.getPositionTile();
    if (!seat->getHeartDefenceHeartDamaged() && runnerTile != nullptr)
    {
        Tile* nearestFighterTile = nullptr;
        bool foundFighter = false;
        int nearestDistanceSquared = 0;
        for (Creature* creature : getCreatures())
        {
            if (creature == nullptr || creature == &runner)
                continue;
            if (creature->getSeat() == nullptr || !seat->isAlliedSeat(creature->getSeat()))
                continue;
            if (!creature->isAlive() || !creature->getIsOnMap())
                continue;
            if (creature->getDefinition()->isHeartDefenceRunner())
                continue; // fighters only
            Tile* fighterTile = creature->getPositionTile();
            if (fighterTile == nullptr)
                continue;
            const int distanceSquared = Pathfinding::squaredDistanceTile(*runnerTile, *fighterTile);
            if (!foundFighter || distanceSquared < nearestDistanceSquared)
            {
                foundFighter = true;
                nearestDistanceSquared = distanceSquared;
                nearestFighterTile = fighterTile;
            }
        }
        if (nearestFighterTile != nullptr)
            return nearestFighterTile;
    }

    // No fighter to rally, or the heart is damaged: hold the heart
    return heartTile;
}

void GameMap::updateAnimations(Ogre::Real timeSinceLastFrame)
{
    if(mIsPaused || (getTurnNumber() <= 0))
    {
        // The labels over the creatures are placed on the screen rather than in the world,
        // so they only stay over their creature for as long as something keeps putting them
        // where the camera now sees it. The camera goes on moving while the game is paused,
        // which left every label of them behind, sitting over whatever the creature had
        // been standing on. They are moved without being given any time, so nothing they
        // say changes and no mood of theirs takes its turn while the game is not running.
        updateCreatureOverlays(0.0);
        return;
    }

    // Update the animations on all AnimatedObjects
    for(MovableGameEntity* mge : mAnimatedObjects)
        mge->update(timeSinceLastFrame);
}

void GameMap::updateCreatureOverlays(Ogre::Real timeSinceLastFrame)
{
    // Only the client has them
    if(isServerGameMap())
        return;

    for(Creature* creature : mCreatures)
    {
        CreatureOverlayStatus* overlayStatus = creature->getOverlayStatus();
        if(overlayStatus == nullptr)
            continue;

        overlayStatus->update(timeSinceLastFrame);
    }
}

//! \brief Notifies allied players and AIs about a fight.
void GameMap::playerIsFighting(Player* player, Tile* tile)
{
    if (player == nullptr)
        return;

    // No need to check for inactive players
    if (player->getSeat() == nullptr)
        return;

    // Get every player's allies
    for (Player* ally : mPlayers)
    {
        // AI keepers receive fight events without client music notifications.
        if (!ally)
            continue;

        if (ally->getSeat() == nullptr || !ally->getSeat()->isAlliedSeat(player->getSeat()))
            continue;

        // Warn the ally about the battle
        ally->notifyTeamFighting(player, tile);
    }
}

std::list<Tile*> GameMap::findBestPath(const Creature* creature, Tile* tileStart, const std::vector<Tile*> possibleDests,
    Tile*& chosenTile)
{
    chosenTile = nullptr;
    std::list<Tile*> returnList;
    if(possibleDests.empty())
        return returnList;

    // We start by sorting the vector
    std::vector<Tile*> possibleDestsTmp = possibleDests;
    std::sort(possibleDestsTmp.begin(), possibleDestsTmp.end(), [this, &tileStart](Tile* tile1, Tile* tile2){
              int d1 = Pathfinding::squaredDistanceTile(*tile1, *tileStart);
              int d2 = Pathfinding::squaredDistanceTile(*tile2, *tileStart);
              return d1 < d2;
        });

    double magic = 2.0;
    for(Tile* tile : possibleDestsTmp)
    {
        if(!pathExists(creature, tileStart, tile))
            continue;

        // The first reachable tile is the best by default
        Ogre::Real dist = std::hypotf(tile->getX() - tileStart->getX(), tile->getY() - tileStart->getY());
        if(chosenTile == nullptr)
        {
            chosenTile = tile;
            returnList = path(tileStart, tile, creature, creature->getSeat(), false);
            continue;
        }

        // We compute the path only if walkableDist < (dist * magic).
        double walkableDist = static_cast<double>(returnList.size());
        if(walkableDist < (dist * magic))
            continue;

        std::list<Tile*> pathTmp = path(tileStart, tile, creature, creature->getSeat(), false);
        if(pathTmp.size() < returnList.size())
        {
            // The path is shorter
            chosenTile = tile;
            returnList = pathTmp;
        }
    }
    return returnList;
}

bool GameMap::pathExists(const Creature* creature, Tile* tileStart, Tile* tileEnd)
{
    // If floodfill is not enabled, we cannot check if the path exists so we return true
    if(!mFloodFillEnabled)
        return true;

    // We check if the tile we are heading to is walkable. We don't do the same for the start tile because it might
    //not be the case if a creature is on a door tile while it is closed
    if(creature == nullptr)
        return false;

    FloodFillType floodFill = FloodFillType::ground;
    if((creature->getMoveSpeedGround() > 0.0) &&
        (creature->getMoveSpeedWater() > 0.0) &&
        (creature->getMoveSpeedLava() > 0.0))
    {
        floodFill = FloodFillType::groundWaterLava;
    }
    // The three cases exclude each other: a creature that crosses ground, water and lava keeps
    // groundWaterLava and is not downgraded to a smaller area by the following tests
    else if((creature->getMoveSpeedGround() > 0.0) &&
        (creature->getMoveSpeedWater() > 0.0))
    {
        floodFill = FloodFillType::groundWater;
    }
    else if((creature->getMoveSpeedGround() > 0.0) &&
        (creature->getMoveSpeedLava() > 0.0))
    {
        floodFill = FloodFillType::groundLava;
    }

    if(creature->getDefinition()->isWorker())
    {
        // Workers can go on a tile if and only if the path is open for any creature. If it is closed, that
        // means that a door is closed
        for(Seat* seat : mSeats)
        {
            if(tileStart->isSameFloodFill(seat, floodFill, tileEnd))
                continue;

            return false;
        }

        return true;
    }
    else
    {
        // For fighters, we can test their seat only because if they reach a closed enemy door, they
        // will attack it
        return tileStart->isSameFloodFill(creature->getSeat(), floodFill, tileEnd);
    }
}

std::list<Tile*> GameMap::path(int x1, int y1, int x2, int y2, const Creature* creature, Seat* seat, bool throughDiggableTiles)
{
    ++mNumCallsTo_path;
    std::list<Tile*> returnList;

    // If the start tile was not found return an empty path
    Tile* start = getTile(x1, y1);
    if (start == nullptr)
        return returnList;

    // If the end tile was not found return an empty path
    Tile* destination = getTile(x2, y2);
    if (destination == nullptr)
        return returnList;

    if (creature == nullptr)
        return returnList;

    // If flood filling is enabled, we can possibly eliminate this path by checking to see if they two tiles are floodfilled differently.
    if (!throughDiggableTiles && !pathExists(creature, start, destination))
        return returnList;

    // A* only enters a tile the creature can go through (the start tile is the one exception), so a destination
    // it cannot enter (closed door of its own side, fenced room it is not in, tile held back by a building)
    // can never be reached. The flood fill cannot tell, the search would cover the whole area to find nothing.
    if(!throughDiggableTiles && (destination != start) && !creature->canGoThroughTile(destination))
        return returnList;

    // The cost of a step is its distance divided by the speed of the creature, so the estimate of the
    // remaining cost has to be divided by the best speed of the creature too. With the bare distance the
    // estimate was far too low and the search spread over the whole area around the start.
    double bestSpeed = std::max(creature->getMoveSpeedGround(),
        std::max(creature->getMoveSpeedWater(), creature->getMoveSpeedLava()));
    double heuristicFactor = (bestSpeed > 0.0) ? (1.0 / bestSpeed) : 1.0;

    AstarEntry *currentEntry = new AstarEntry(start, x1, y1, x2, y2);
    AstarEntry neighbor;

    // The entries still to process, the one with the lowest cost on top
    std::priority_queue<AstarOpenItem, std::vector<AstarOpenItem>, AstarOpenItemOrder> openList;
    uint32_t openSequence = 0;
    AstarOpenItem startItem = {currentEntry->fCost(), openSequence++, currentEntry};
    openList.push(startItem);

    // This list will contain the processed and the to process entries
    // allowing to quickly know if a tile has been processed or not (index: x * map height + y)
    const int mapSizeY = getMapSizeY();
    std::vector<AstarEntry*> processList(static_cast<size_t>(getMapSizeX()) * mapSizeY, nullptr);
    std::vector<AstarEntry*> createdEntries;
    createdEntries.push_back(currentEntry);
    processList[currentEntry->getTile()->getX() * mapSizeY + currentEntry->getTile()->getY()] = currentEntry;
    AstarEntry* destinationEntry = nullptr;
    while (true)
    {
        // if the openList is empty we failed to find a path
        if (openList.empty())
            break;

        AstarOpenItem smallestItem = openList.top();
        openList.pop();
        AstarEntry* smallestAstar = smallestItem.mEntry;

        // An older item of an entry that was processed or got a lower cost since is skipped
        if(smallestAstar->getHasBeenProcessed() || (smallestItem.mCost > smallestAstar->fCost()))
            continue;

        currentEntry = smallestAstar;
        currentEntry->setHasBeenProcessed();

        // We found the path, break out of the search loop
        if (currentEntry->getTile() == destination)
        {
            destinationEntry = currentEntry;
            break;
        }

        // Check the tiles surrounding the current square
        bool areTilesPassable[4] = {false, false, false, false};
        // Note : to disable diagonals, process tiles from 0 to 3. To allow them, process tiles from 0 to 7
        for (unsigned int i = 0; i < 8; ++i)
        {
            Tile* neighborTile = nullptr;
            switch(i)
            {
                // We process the 4 adjacent tiles
                case 0:
                    neighborTile = getTile(currentEntry->getTile()->getX() - 1, currentEntry->getTile()->getY());
                    break;
                case 1:
                    neighborTile = getTile(currentEntry->getTile()->getX() + 1, currentEntry->getTile()->getY());
                    break;
                case 2:
                    neighborTile = getTile(currentEntry->getTile()->getX(), currentEntry->getTile()->getY() - 1);
                    break;
                case 3:
                    neighborTile = getTile(currentEntry->getTile()->getX(), currentEntry->getTile()->getY() + 1);
                    break;
                // We process the 4 diagonal tiles. We only process a diagonal tile if the 2 tiles adjacent to the original one are
                // passable.
                case 4:
                    if(areTilesPassable[0] && areTilesPassable[2])
                        neighborTile = getTile(currentEntry->getTile()->getX() - 1, currentEntry->getTile()->getY() - 1);
                    break;
                case 5:

                    if(areTilesPassable[0] && areTilesPassable[3])
                        neighborTile = getTile(currentEntry->getTile()->getX() - 1, currentEntry->getTile()->getY() + 1);
                    break;
                case 6:
                    if(areTilesPassable[1] && areTilesPassable[2])
                        neighborTile = getTile(currentEntry->getTile()->getX() + 1, currentEntry->getTile()->getY() - 1);
                    break;
                case 7:
                    if(areTilesPassable[1] && areTilesPassable[3])
                        neighborTile = getTile(currentEntry->getTile()->getX() + 1, currentEntry->getTile()->getY() + 1);
                    break;
                default:
                    break;
            }
            if(neighborTile == nullptr)
                continue;

            neighbor.setTile(neighborTile);

            bool processNeighbor = false;
            // We process the tile if the creature can go through. But if it is the first tile that is
            // not passable, we also process it. That happens if a door is closed
            if((creature->canGoThroughTile(neighbor.getTile())) ||
               (neighbor.getTile() == start))
            {
                processNeighbor = true;
                // We set passability for the 4 adjacent tiles only
                if(i < 4)
                    areTilesPassable[i] = true;
             }
            else if(throughDiggableTiles && neighbor.getTile()->isDiggable(seat))
                processNeighbor = true;

            if (!processNeighbor)
                continue;

            // See if the neighbor has already been processed
            AstarEntry* neighborEntry = processList[neighbor.getTile()->getX() * mapSizeY + neighbor.getTile()->getY()];
            if ((neighborEntry != nullptr) && (neighborEntry->getHasBeenProcessed()))
                continue;

            // If the neighbor is not in the open list
            if (neighborEntry == nullptr)
            {
                double weightToParent = AstarEntry::computeHeuristic(neighbor.getTile()->getX(), neighbor.getTile()->getY(),
                    currentEntry->getTile()->getX(), currentEntry->getTile()->getY());

                if(currentEntry->getTile()->getFullness() == 0)
                    weightToParent /= creature->getMoveSpeed(currentEntry->getTile());
                else
                    weightToParent /= creature->getMoveSpeedGround();
                neighbor.setG(currentEntry->getG() + weightToParent);

                // Use the manhattan distance for the heuristic
                neighbor.setHeuristic(neighbor.getTile()->getX(), neighbor.getTile()->getY(), x2, y2, heuristicFactor);
                neighbor.setParent(currentEntry);

                AstarEntry* entry = new AstarEntry(neighbor);
                AstarOpenItem entryItem = {entry->fCost(), openSequence++, entry};
                openList.push(entryItem);
                createdEntries.push_back(entry);
                processList[neighbor.getTile()->getX() * mapSizeY + neighbor.getTile()->getY()] = entry;
            }
            else
            {
                // If this path to the given neighbor tile is a shorter path than the
                // one already given, make this the new parent.
                double weightToParent = AstarEntry::computeHeuristic(neighbor.getTile()->getX(), neighbor.getTile()->getY(),
                    currentEntry->getTile()->getX(), currentEntry->getTile()->getY());

                if(currentEntry->getTile()->getFullness() == 0)
                    weightToParent /= creature->getMoveSpeed(currentEntry->getTile());
                else
                    weightToParent /= creature->getMoveSpeedGround();

                if (currentEntry->getG() + weightToParent < neighborEntry->getG())
                {
                    neighborEntry->setG(currentEntry->getG() + weightToParent);
                    neighborEntry->setParent(currentEntry);

                    // The cost changed. The entry is pushed again with its new cost, the older item is skipped
                    AstarOpenItem neighborItem = {neighborEntry->fCost(), openSequence++, neighborEntry};
                    openList.push(neighborItem);
                }
            }
        }
    }

    if (destinationEntry != nullptr)
    {
        // Follow the parent chain back the the starting tile
        AstarEntry* curEntry = destinationEntry;
        do
        {
            if (curEntry->getTile() != nullptr)
            {
                returnList.push_front(curEntry->getTile());
                curEntry = curEntry->getParent();
            }

        } while (curEntry != nullptr);
    }

    // Clean up the memory we allocated by deleting the astarEntries. createdEntries contains all of them.
    for (AstarEntry* entry : createdEntries)
        delete entry;

    return returnList;
}

bool GameMap::addPlayer(Player* player)
{
    mPlayers.push_back(player);
    OD_LOG_INF(serverStr() + "Added player: " + player->getNick());
    return true;
}

//! \brief Forwards a server event to the player's AI, if any.
void GameMap::notifyAi(Player& player, const AiEvent& event)
{
    if(!isServerGameMap() || player.getIsHuman())
        return;
    BaseAI* ai = getAI(player);
    if(ai != nullptr)
        ai->notifyEvent(event);
}

bool GameMap::assignAI(Player& player, KeeperAIType aiType)
{
    std::string typeString = KeeperAITypes::toString(aiType);
    if (mAiManager.assignAI(player, aiType))
    {
        OD_LOG_INF("Assign AI: " + typeString + ", to player: " + player.getNick());
        return true;
    }

    OD_LOG_INF("Couldn't assign AI: " + typeString + ", to player: " + player.getNick());
    return false;
}

Player* GameMap::getPlayer(const std::string& pName) const
{
    for (Player* player : mPlayers)
    {
        if (player->getNick().compare(pName) == 0)
        {
            return player;
        }
    }

    return nullptr;
}

Player* GameMap::getPlayerBySeatId(int seatId) const
{
    for (Player* player : mPlayers)
    {
        if(player->getSeat()->getId() == seatId)
            return player;
    }
    return nullptr;
}

Player* GameMap::getPlayerBySeat(Seat* seat) const
{
    for (Player* player : mPlayers)
    {
        if(player->getSeat() == seat)
            return player;
    }
    return nullptr;
}

std::vector<GameEntity*> GameMap::getVisibleForce(const std::vector<Tile*>& visibleTiles, Seat* seat, bool enemyForce)
{
    std::vector<GameEntity*> returnList;

    // Loop over the visible tiles
    for (Tile* tile : visibleTiles)
    {
        if(tile == nullptr)
        {
            OD_LOG_ERR("unexpected null tile");
            continue;
        }

        if(enemyForce)
        {
            tile->fillWithEntities(returnList, SelectionEntityWanted::creatureAliveEnemyAttackable, seat->getPlayer());
            for(GameEntity* entity : tile->getEntitiesInTile())
            {
                if(entity->getObjectType() == GameEntityType::persistentObject
                    && entity->isAttackable(tile, seat)
                    && std::find(returnList.begin(), returnList.end(), entity) == returnList.end())
                    returnList.push_back(entity);
            }
            Building* building = tile->getCoveringBuilding();
            if((building != nullptr) &&
               (!building->getSeat()->isAlliedSeat(seat)) &&
               (building->isAttackable(tile, seat)) &&
               (std::find(returnList.begin(), returnList.end(), building) == returnList.end()))
            {
                returnList.push_back(building);
            }
        }
        else
        {
            tile->fillWithEntities(returnList, SelectionEntityWanted::creatureAliveAllied, seat->getPlayer());
            Building* building = tile->getCoveringBuilding();
            if((building != nullptr) &&
               (building->getSeat()->isAlliedSeat(seat)) &&
               (std::find(returnList.begin(), returnList.end(), building) == returnList.end()))
            {
                returnList.push_back(building);
            }
        }
    }

    return returnList;
}

//! \brief Lists the living enemy (or allied) creatures on the tiles as seen by the seat. A seat without a player (the
//! neutral seat of the traps that belong to no keeper) is judged by its own seat (TrapTargetRules), so its traps hurt
//! the keepers' creatures instead of reading a missing player.
std::vector<GameEntity*> GameMap::getVisibleCreatures(const std::vector<Tile*>& visibleTiles, Seat* seat, bool enemyCreatures)
{
    std::vector<GameEntity*> returnList;

    // Loop over the visible tiles
    for (Tile* tile : visibleTiles)
    {
        if(tile == nullptr)
        {
            OD_LOG_ERR("unexpected null tile");
            continue;
        }

        if(seat->getPlayer() == nullptr)
        {
            for(GameEntity* entity : tile->getEntitiesInTile())
            {
                if(entity->getObjectType() != GameEntityType::creature)
                    continue;
                Creature* creature = static_cast<Creature*>(entity);
                const bool hasSeat = (creature->getSeat() != nullptr);
                const bool allied = hasSeat && seat->isAlliedSeat(creature->getSeat());
                const bool wanted = enemyCreatures ?
                    TrapTargetRules::isEnemyTarget(hasSeat, allied, creature->isAlive(),
                        hasSeat && !allied && creature->isAlive() && creature->isAttackable(tile, seat)) :
                    TrapTargetRules::isAlliedCreature(hasSeat, allied, creature->isAlive());
                if(wanted && (std::find(returnList.begin(), returnList.end(), entity) == returnList.end()))
                    returnList.push_back(entity);
            }
            continue;
        }

        if(enemyCreatures)
        {
            tile->fillWithEntities(returnList, SelectionEntityWanted::creatureAliveEnemyAttackable, seat->getPlayer());
        }
        else
        {
            tile->fillWithEntities(returnList, SelectionEntityWanted::creatureAliveAllied, seat->getPlayer());
        }
    }

    return returnList;
}

std::vector<GameEntity*> GameMap::getCarryableEntities(Creature* carrier, const std::vector<Tile*>& tiles)
{
    std::vector<GameEntity*> returnList;

    // Loop over the visible tiles
    for (Tile* tile : tiles)
    {
        if(tile == nullptr)
        {
            OD_LOG_ERR("unexpected null tile");
            continue;
        }

        tile->fillWithCarryableEntities(carrier, returnList);
    }

    return returnList;
}

void GameMap::clearRooms(NodeType nt)
{
    // We need to work on a copy of mRooms because removeFromGameMap will remove them from this vector
    std::vector<Room*> rooms = mRooms;
    for (Room *tempRoom : rooms)
    {
        tempRoom->removeFromGameMap(this);
        tempRoom->deleteYourself(this);
    }

    mRooms.clear();
}

void GameMap::addRoom(Room *r)
{
    int nbTiles = r->numCoveredTiles();
    OD_LOG_INF(serverStr() + "Adding room " + r->getName() + ", nbTiles="
        + Helper::toString(nbTiles) + ", seatId=" + Helper::toString(r->getSeat()->getId()));
    for(Tile* tile : r->getCoveredTiles())
    {
        OD_LOG_INF(serverStr() + "Adding room " + r->getName() + ", tile=" + Tile::displayAsString(tile));
    }

    mRooms.push_back(r);
    markWallTorchesDirty();
}

void GameMap::removeRoom(Room *r)
{
    OD_LOG_INF(serverStr() + "Removing room " + r->getName());
    // Rooms are removed when absorbed by another room or when they have no more tile
    // In both cases, the client have enough information to do that alone so no need to notify him
    std::vector<Room*>::iterator it = std::find(mRooms.begin(), mRooms.end(), r);
    if(it == mRooms.end())
    {
        OD_LOG_ERR("Room name=" + r->getName());
        return;
    }

    mRooms.erase(it);
    markWallTorchesDirty();
}

std::vector<Room*> GameMap::getRoomsByType(RoomType type) const
{
    std::vector<Room*> returnList;
    for (Room* room : mRooms)
    {
        if (room->getType() == type  && room->getHP(nullptr) > 0.0)
            returnList.push_back(room);
    }

    return returnList;
}

std::vector<Room*> GameMap::getRoomsByTypeAndSeat(RoomType type, const Seat* seat)
{
    std::vector<Room*> returnList;
    for (Room* room : mRooms)
    {
        if (room->getType() == type && room->getSeat() == seat && room->getHP(nullptr) > 0.0)
            returnList.push_back(room);
    }

    return returnList;
}

std::vector<const Room*> GameMap::getRoomsByTypeAndSeat(RoomType type, const Seat* seat) const
{
    std::vector<const Room*> returnList;
    for (const Room* room : mRooms)
    {
        if (room->getType() == type && room->getSeat() == seat && room->getHP(nullptr) > 0.0)
            returnList.push_back(room);
    }

    return returnList;
}

unsigned int GameMap::numRoomsByTypeAndSeat(RoomType type, const Seat* seat) const
{
    int cptRooms = 0;
    for (Room* room : mRooms)
    {
        if (room->getType() == type && room->getSeat() == seat && room->getHP(nullptr) > 0.0)
            ++cptRooms;
    }
    return cptRooms;
}

std::vector<Room*> GameMap::getReachableRooms(const std::vector<Room*>& vec,
                                              Tile* startTile,
                                              const Creature* creature)
{
    std::vector<Room*> returnVector;

    for (unsigned int i = 0; i < vec.size(); ++i)
    {
        Room* room = vec[i];
        Tile* coveredTile = room->getCoveredTile(0);
        if (pathExists(creature, startTile, coveredTile))
        {
            returnVector.push_back(room);
        }
    }

    return returnVector;
}

std::vector<Building*> GameMap::getReachableBuildingsPerSeat(Seat* seat,
       Tile *startTile, const Creature* creature)
{
    std::vector<Building*> returnList;
    for (Room* room : mRooms)
    {
        if (room->getSeat() != seat)
            continue;

        if (room->getHP(nullptr) <= 0.0)
            continue;

        if(!pathExists(creature, startTile, room->getCoveredTile(0)))
            continue;

        returnList.push_back(room);
    }

    for (Trap* trap : mTraps)
    {
        if (trap->getSeat() != seat)
            continue;

        if (trap->getHP(nullptr) <= 0.0)
            continue;

        if(!pathExists(creature, startTile, trap->getCoveredTile(0)))
            continue;

        returnList.push_back(trap);
    }

    return returnList;
}

Room* GameMap::getRoomByName(const std::string& name)
{
    for (Room* room : mRooms)
    {
        if(room->getName().compare(name) == 0)
            return room;
    }

    return nullptr;
}

Trap* GameMap::getTrapByName(const std::string& name)
{
    for (Trap* trap : mTraps)
    {
        if(trap->getName().compare(name) == 0)
            return trap;
    }

    return nullptr;
}

void GameMap::clearTraps(NodeType nt)
{
    // We need to work on a copy of mTraps because removeFromGameMap will remove them from this vector
    std::vector<Trap*> traps = mTraps;
    for (Trap* trap : traps)
    {
        trap->removeFromGameMap(this);
        trap->deleteYourself(this, nt);
    }

    mTraps.clear();
}

void GameMap::addTrap(Trap *trap)
{
    int nbTiles = trap->numCoveredTiles();
    OD_LOG_INF(serverStr() + "Adding trap " + trap->getName() + ", nbTiles="
        + Helper::toString(nbTiles) + ", seatId=" + Helper::toString(trap->getSeat()->getId()));

    mTraps.push_back(trap);
}

bool GameMap::moveTrapProductionOrder(Seat* seat, const std::string& name, bool earlier)
{
    if(seat == nullptr || !isServerGameMap() || isInEditorMode())
        return false;
    std::vector<Trap*>::iterator selected = mTraps.begin();
    while(selected != mTraps.end() && !((*selected)->getName() == name &&
        (*selected)->getSeat() == seat && (*selected)->getNbNeededCraftedTrap() > 0))
    {
        ++selected;
    }
    if(selected == mTraps.end())
        return false;
    std::vector<Trap*>::iterator adjacent = selected;
    while(earlier ? adjacent != mTraps.begin() : adjacent + 1 != mTraps.end())
    {
        if(earlier)
            --adjacent;
        else
            ++adjacent;
        if((*adjacent)->getSeat() != seat || (*adjacent)->getNbNeededCraftedTrap() <= 0)
            continue;
        std::iter_swap(selected, adjacent);
        return true;
    }
    return false;
}

void GameMap::removeTrap(Trap *t)
{
    OD_LOG_INF(serverStr() + "Removing trap " + t->getName());
    std::vector<Trap*>::iterator it = std::find(mTraps.begin(), mTraps.end(), t);
    if(it == mTraps.end())
    {
        OD_LOG_ERR("Trap name=" + t->getName());
        return;
    }

    mTraps.erase(it);
}

//! \brief Withdraws exact gold from the keeper's storage or leaves it untouched if short.
bool GameMap::withdrawFromTreasuries(double gold, Seat* seat)
{
    // Check to see if there is enough gold available in all of the treasuries owned by the given seat.
    double available = 0.0;
    for(const Room* room : getRooms())
        if(room->getSeat() == seat)
            available += room->getTotalGoldStored();
    if (available < gold)
    {
        if(seat->getPlayer() != nullptr)
            seat->getPlayer()->notifyNotEnoughGold();

        return false;
    }

    // Loop over the treasuries withdrawing gold until the full amount has been withdrawn.
    double goldStillNeeded = gold;
    for (Room* room : getRooms())
    {
        if(room->getSeat() != seat)
            continue;

        double goldTaken = room->withdrawGold(goldStillNeeded);
        goldStillNeeded -= goldTaken;
        if(goldStillNeeded <= 0)
            break;
    }

    seat->mGold = available - gold;
    return true;
}

void GameMap::clearMapLights()
{
    // We need to work on a copy of mMapLights because removeFromGameMap will remove them from this vector
    std::vector<MapLight*> mapLights = mMapLights;
    for (MapLight* mapLight : mapLights)
    {
        mapLight->removeFromGameMap();
        mapLight->deleteYourself();
    }

    mMapLights.clear();
}

void GameMap::addMapLight(MapLight *m)
{
    OD_LOG_INF(serverStr() + "Adding MapLight " + m->getName());
    mMapLights.push_back(m);
}

void GameMap::removeMapLight(MapLight *m)
{
    OD_LOG_INF(serverStr() + "Removing MapLight " + m->getName());

    std::vector<MapLight*>::iterator it = std::find(mMapLights.begin(), mMapLights.end(), m);
    if(it == mMapLights.end())
    {
        OD_LOG_ERR("MapLight name=" + m->getName());
        return;
    }

    mMapLights.erase(it);
}

MapLight* GameMap::getMapLight(const std::string& name) const
{
    for (MapLight* mapLight : mMapLights)
    {
        if (mapLight->getName() == name)
            return mapLight;
    }

    return nullptr;
}

void GameMap::clearSeats()
{
    for (Seat* seat : mSeats)
    {
        delete seat;
    }
    mSeats.clear();
}

bool GameMap::addSeat(Seat *s)
{
    if(s == nullptr)
    {
        OD_LOG_ERR("unexpected null seat");
        return false;
    }

    for(Seat* seat : mSeats)
    {
        if(seat->getId() == s->getId())
        {
            OD_LOG_ERR("Duplicated seat id=" + Helper::toString(seat->getId()));
            return false;
        }
    }
    mSeats.push_back(s);
    // We set the Seat color value
    const Ogre::ColourValue& colorValue = ConfigManager::getSingleton().getColorFromId(s->getColorId());
    s->setColorValue(colorValue);

    // Add the goals for all seats to this seat.
    for (std::unique_ptr<Goal>& goal : mGoalsForAllSeats)
    {
        s->addGoal(goal.get());
    }
    return true;
}

Seat* GameMap::getSeatById(int id) const
{
    for (Seat* seat : mSeats)
    {
        if (seat->getId() == id)
            return seat;
    }

    return nullptr;
}

//! \brief Defers human victory until all main goals are reached, then records and announces it once.
void GameMap::addWinningSeat(Seat *s, bool objectivesUpdated)
{
    Player* requestingPlayer = getPlayerBySeat(s);
    if(requestingPlayer != nullptr && requestingPlayer->getIsHuman())
    {
        // The original script deadline must win over a grouped victory in its expiry turn.
        if(objectivesUpdated && mLevelScript->hasMainObjectives(s->getId()))
            checkGameDuration();
        if(requestingPlayer->getHasLost())
            return;
        mLevelScript->requestVictory(s->getId());
        if((mLevelScript->hasMainObjectives(s->getId()) && !objectivesUpdated) ||
           !mLevelScript->areMainObjectivesReached(s->getId()))
            return;
    }

    // Make sure the seat has not already been added.
    if(std::find(mWinningSeats.begin(), mWinningSeats.end(), s) != mWinningSeats.end())
        return;

    mWinningSeats.push_back(s);

    Player* player = getPlayerBySeat(s);
    if (player && player->getIsHuman())
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, player);
        serverNotification->mPacket << Translation::makeReference("msg.won") << EventShortNoticeType::majorGameEvent;
        ODServer::getSingleton().queueServerNotification(serverNotification);

        // The numbers of the level at the moment of the victory (the campaign menu shows them)
        player->sendLevelStatistics(true);

        // In a campaign, the progress is saved and the player is told how to go on. The first completion
        // of a bonus level unlocks items drawn from the catalogue for the merchant of later levels.
        if(Campaign::getSingleton().onLevelWon(campaignUnlockCandidates(*this), &drawCampaignUnlock))
        {
            ServerNotification* campaignNotification = new ServerNotification(
                ServerNotificationType::campaignVictory, player);
            campaignNotification->mPacket << getGoalsStringForPlayer(player);
            ODServer::getSingleton().queueServerNotification(campaignNotification);
        }
    }

    std::vector<Seat*> seats;
    seats.push_back(s);
    fireRelativeSound(seats, SoundRelativeKeeperStatements::Victory);

}

bool GameMap::seatIsAWinner(Seat *s) const
{
    if(std::find(mWinningSeats.begin(), mWinningSeats.end(), s) != mWinningSeats.end())
        return true;

    return false;
}

void GameMap::addGoalForAllSeats(std::unique_ptr<Goal>&& g)
{
    // Add the goal to each of the empty seats currently in the game.
    for (Seat* seat : mSeats)
        seat->addGoal(g.get());

    mGoalsForAllSeats.emplace_back(std::move(g));
}

void GameMap::clearGoalsForAllSeats()
{
    for (Seat* seat : mSeats)
    {
        seat->clearUncompleteGoals();
        seat->clearCompletedGoals();
    }

    mGoalsForAllSeats.clear();
}

bool GameMap::doFloodFill(Seat* seat, Tile* tile)
{
    if (!mFloodFillEnabled)
        return false;

    if(tile->isFloodFillFilled(seat))
        return false;

    bool hasChanged = false;
    // If a neigboor is colored with the same colors, we color the tile
    for(Tile* neigh : tile->getAllNeighbors())
    {
        // TODO: check if this can be optimized with Tile::isFloodFillPossible
        switch(tile->getType())
        {
            case TileType::dirt:
            case TileType::gold:
            case TileType::rock:           
            case TileType::manaWell:
            {
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::ground, neigh);
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundWater, neigh);
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundLava, neigh);
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundWaterLava, neigh);
                break;
            }
            case TileType::water:
            {
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundWater, neigh);
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundWaterLava, neigh);
                break;
            }
            case TileType::lava:
            {
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundLava, neigh);
                hasChanged |= tile->updateFloodFillFromTile(seat, FloodFillType::groundWaterLava, neigh);
                break;
            }
            default:
                continue;
        }

        // If the tile is fully filled, no need to continue
        if(tile->isFloodFillFilled(seat))
            return true;
    }

    return hasChanged;
}

void GameMap::replaceFloodFill(Seat* seat, FloodFillType floodFillType, uint32_t colorOld, uint32_t colorNew)
{
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            Tile* tile = getTile(ii,jj);
            if(tile->getFloodFillValue(seat, floodFillType) == colorOld)
                tile->replaceFloodFill(seat, floodFillType, colorNew);
        }
    }
}

void GameMap::refreshFloodFill(Seat* seat, Tile* tile)
{
    std::vector<uint32_t> colors(static_cast<uint32_t>(FloodFillType::nbValues), Tile::NO_FLOODFILL);

    // If the tile has opened a new place, we use the same floodfillcolor for all the areas
    for(uint32_t i = 0; i < colors.size(); ++i)
    {
        FloodFillType type = static_cast<FloodFillType>(i);
        if(!tile->isFloodFillPossible(seat, type))
            continue;

        for(Tile* neigh : tile->getAllNeighbors())
        {
            uint32_t neighColor = neigh->getFloodFillValue(seat, type);
            if(neighColor == Tile::NO_FLOODFILL)
                continue;

            colors[i] = neighColor;
            break;
        }
    }

    // Now, we fill floodfill if no color was found on any neighboor tile
    // That might happen if a tile surrounded by water is dug
    for(uint32_t i = 0; i < colors.size(); ++i)
    {
        FloodFillType type = static_cast<FloodFillType>(i);
        if(colors[i] != Tile::NO_FLOODFILL)
            continue;

        if(!tile->isFloodFillPossible(seat, type))
            continue;

        colors[i] = nextUniqueFloodFillValue();
    }

    // Now, we update the tile and its neighboors
    for(uint32_t i = 0; i < colors.size(); ++i)
    {
        const uint32_t& color = colors[i];
        FloodFillType type = static_cast<FloodFillType>(i);
        if(color == Tile::NO_FLOODFILL)
            continue;

        tile->replaceFloodFill(seat, type, color);
        for(Tile* neigh : tile->getAllNeighbors())
        {
            uint32_t neighColor = neigh->getFloodFillValue(seat, type);
            if(neighColor == Tile::NO_FLOODFILL)
                continue;
            if(neighColor == color)
                continue;

            replaceFloodFill(seat, type, neighColor, color);
        }
    }
}



void GameMap::clearEverVisitedFlagTilesPools()
{
    if(everVisitedFlagPool!=nullptr)
    {
        for(int ii = 0; ii < mMapSizeX; ++ii)
        {
            delete [] everVisitedFlagPool[ii];

        }
        delete [] everVisitedFlagPool;
        everVisitedFlagPool = nullptr;
    }
    
}


bool GameMap::initializeEverVisitedFlagTilesPools(uint32_t xx , uint32_t yy, uint32_t nbSeats)
{



    everVisitedFlagPool = new std::vector<bool>* [xx];
    if(!everVisitedFlagPool)
    {
        OD_LOG_ERR("Failed to allocate map memory");
        exit(0);
        return false;
    }

    for(int ii = 0; ii < xx; ++ii)
    {
        everVisitedFlagPool[ii] = new std::vector<bool> [yy];
        if(!everVisitedFlagPool[ii])
        {
            OD_LOG_ERR("Failed to allocate map memory");
            return false;
        }        
        for(int jj = 0; jj < yy; ++jj)
        {
            everVisitedFlagPool[ii][jj].resize(nbSeats);
        }
    }

    return true;
}



void GameMap::enableFloodFill()
{
    // Carry out a flood fill of the whole level to make sure everything is good.
    // Start by setting the flood fill color for every tile on the map to -1.
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            getTile(ii,jj)->resetFloodFill();
        }
    }

    // The algorithm used to find a path is efficient when the path exists but not if it doesn't.
    // To improve path finding, we tag the contiguous tiles to know if a path exists between 2 tiles or not.
    // Because creatures can go through ground, water or lava, we process all of theses.
    // Note : when a tile is digged, floodfill will have to be refreshed.
    mFloodFillEnabled = true;

    // To optimize floodfilling, we start by tagging the dirt tiles with fullness = 0
    // because they are walkable for most creatures. When we will have tagged all
    // thoses, we will deal with water/lava remaining (there can be some left if
    // surrounded by not passable tiles).
    FloodFillType currentType = FloodFillType::ground;
    // We do the floodfill for the rogue seat. Then, once it is done, we copy for the other seats.
    // If there are locked doors, floodfill will be refreshed when they are added
    Seat* rogueSeat = getSeatRogue();
    while(true)
    {
        int yy = 0;

        bool isTileFound;
        isTileFound = false;
        while(!isTileFound && (yy < getMapSizeY()))
        {
            for(int xx = 0; xx < getMapSizeX(); ++xx)
            {
                Tile* tile = getTile(xx, yy);
                if(tile->getFullness() > 0.0)
                    continue;

                if(currentType == FloodFillType::ground)
                {
                    if(((tile->getType() == TileType::dirt) ||
                        (tile->getType() == TileType::gold) ||
                        (tile->getType() == TileType::manaWell) ||
                        (tile->getType() == TileType::rock)) &&
                       (tile->getFloodFillValue(rogueSeat, FloodFillType::ground) == Tile::NO_FLOODFILL))
                    {
                        isTileFound = true;
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::ground) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::ground, nextUniqueFloodFillValue());
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundWater) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundWater, nextUniqueFloodFillValue());
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundLava) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundLava, nextUniqueFloodFillValue());
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundWaterLava) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundWaterLava, nextUniqueFloodFillValue());
                        break;
                    }
                }
                else if(currentType == FloodFillType::groundWater)
                {
                    if((tile->getType() == TileType::water) &&
                       (tile->getFloodFillValue(rogueSeat, FloodFillType::groundWater) == Tile::NO_FLOODFILL))
                    {
                        isTileFound = true;
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundWater) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundWater, nextUniqueFloodFillValue());
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundWaterLava) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundWaterLava, nextUniqueFloodFillValue());
                        break;
                    }
                }
                else if(currentType == FloodFillType::groundLava)
                {
                    if((tile->getType() == TileType::lava) &&
                       (tile->getFloodFillValue(rogueSeat, FloodFillType::groundLava) == Tile::NO_FLOODFILL))
                    {
                        isTileFound = true;
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundLava) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundLava, nextUniqueFloodFillValue());
                        if(tile->getFloodFillValue(rogueSeat, FloodFillType::groundWaterLava) == Tile::NO_FLOODFILL)
                            tile->replaceFloodFill(rogueSeat, FloodFillType::groundWaterLava, nextUniqueFloodFillValue());
                        break;
                    }
                }
            }

            if(!isTileFound)
                ++yy;
        }

        // If there are no more walkable tiles, we go for water. Then, for lava. After that, floodfill should be complete
        if(!isTileFound)
        {
            switch(currentType)
            {
                case FloodFillType::ground:
                {
                    // There are no more ground tiles. We go for water tiles
                    currentType = FloodFillType::groundWater;
                    isTileFound = true;
                    break;
                }
                case FloodFillType::groundWater:
                {
                    // There are no more ground tiles. We go for water tiles
                    currentType = FloodFillType::groundLava;
                    isTileFound = true;
                    break;
                }
                case FloodFillType::groundLava:
                {
                    // There are no more tiles. We can stop
                    break;
                }
                default:
                    OD_LOG_ERR("Unexpected enum value=" + Tile::toString(currentType));
                    break;
            }
        }

        if(!isTileFound)
            break;

        while(yy < getMapSizeY())
        {
            int nbTiles = 0;
            for(int xx = 0; xx < getMapSizeX(); ++xx)
            {
                Tile* tile = getTile(xx, yy);
                if(doFloodFill(rogueSeat, tile))
                    ++nbTiles;
            }

            // For optimization purposes, if a tile has changed, we go on the other side
            if(nbTiles > 0)
            {
                for(int xx = getMapSizeX() - 1; xx >= 0; --xx)
                {
                    Tile* tile = getTile(xx, yy);
                    if(doFloodFill(rogueSeat, tile))
                        ++nbTiles;
                }
            }

            // If at least one tile as been changed, we go back to the previous line
            if((nbTiles > 0) && (yy > 0))
                --yy;
            else
                ++yy;
        }
    }

    // We copy floodfill for all seats
    for(int xx = 0; xx < getMapSizeX(); ++xx)
    {
        for(int yy = 0; yy < getMapSizeY(); ++yy)
        {
            Tile* tile = getTile(xx, yy);
            if(tile == nullptr)
                continue;

            tile->copyFloodFillToOtherSeats(rogueSeat);
        }
    }
}

std::list<Tile*> GameMap::path(Creature *c1, Creature *c2, const Creature* creature, Seat* seat, bool throughDiggableTiles)
{
    return path(c1->getPositionTile()->getX(), c1->getPositionTile()->getY(),
                c2->getPositionTile()->getX(), c2->getPositionTile()->getY(), creature, seat, throughDiggableTiles);
}

std::list<Tile*> GameMap::path(Tile *t1, Tile *t2, const Creature* creature, Seat* seat, bool throughDiggableTiles)
{
    return path(t1->getX(), t1->getY(), t2->getX(), t2->getY(), creature, seat, throughDiggableTiles);
}

std::list<Tile*> GameMap::path(const Creature* creature, Tile* destination, bool throughDiggableTiles)
{
    if (destination == nullptr)
        return std::list<Tile*>();

    Tile* positionTile = creature->getPositionTile();
    if (positionTile == nullptr)
        return std::list<Tile*>();

    return path(positionTile->getX(), positionTile->getY(),
                destination->getX(), destination->getY(),
                creature, creature->getSeat(), throughDiggableTiles);
}

void GameMap::processDeletionQueues()
{
    for(GameEntity* entity : mEntitiesToDelete)
        delete entity;

    mEntitiesToDelete.clear();
}

void GameMap::refreshBorderingTilesOf(const std::vector<Tile*>& affectedTiles, NodeType nt)
{
    // Add the tiles which border the affected region to the affectedTiles vector since they may need to have their meshes changed.
    std::vector<Tile*> borderTiles = tilesBorderedByRegion(affectedTiles);

    borderTiles.insert(borderTiles.end(), affectedTiles.begin(), affectedTiles.end());

    // Loop over all the affected tiles and force them to examine their neighbors.  This allows
    // them to switch to a mesh with fewer polygons if some are hidden by the neighbors, etc.
    for (Tile* tile : borderTiles)
        tile->refreshMesh( nt, this);
}

std::vector<Tile*> GameMap::getBuildableTilesForPlayerInArea(int x1, int y1, int x2, int y2,
    Player* player)
{
    std::vector<Tile*> tiles = rectangularRegion(x1, y1, x2, y2);
    for (std::vector<Tile*>::iterator it = tiles.begin(); it != tiles.end();)
    {
        Tile* tile = *it;
        if (!tile->isBuildableUpon(player->getSeat()))
        {
            it = tiles.erase(it);
            continue;
        }

        ++it;
    }
    return tiles;
}

//! \brief Displays authoritative goal states with graphical marks, including after victory.
std::string GameMap::getGoalsStringForPlayer(Player* player)
{
    bool playerIsAWinner = seatIsAWinner(player->getSeat());
    std::stringstream tempSS("");
    Seat* seat = player->getSeat();
    seat->resetGoalsChanged();
    const std::string openGoalMark = "[image='GoalStatus/Open'] ";
    const std::string reachedGoalMark = "[image='GoalStatus/Reached'] ";
    const std::string failedGoalMark = "[image='GoalStatus/Failed'] ";
    const LevelScript& script = getLevelScript();
    std::vector<std::string> mainObjectives;
    std::vector<std::string> optionalObjectives;
    std::set<std::string> groupedIds;
    bool hasGroups = false;
    for(const LevelScriptTrigger& trigger : script.getTriggers())
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType != LevelScriptActionType::objective ||
               action.mObjectiveGroup == LevelScriptObjectiveGroup::legacy ||
               (action.mSeatId >= 0 && action.mSeatId != seat->getId()))
                continue;
            hasGroups = true;
            if(action.mObjectiveGroup == LevelScriptObjectiveGroup::conditionalMain && trigger.mTimesFired == 0)
                continue;
            if(!groupedIds.insert(action.mObjectiveId).second)
                continue;
            const LevelScriptObjectiveState state = script.getObjectiveState(seat->getId(), action.mObjectiveId);
            const std::string& mark = state == LevelScriptObjectiveState::reached ? reachedGoalMark :
                (state == LevelScriptObjectiveState::failed ? failedGoalMark : openGoalMark);
            if(action.mObjectiveGroup == LevelScriptObjectiveGroup::optional)
                optionalObjectives.push_back(mark + action.mText);
            else
                mainObjectives.push_back(mark + action.mText);
        }
    }
    if(hasGroups)
    {
        if(playerIsAWinner && script.areMainObjectivesReached(seat->getId()))
            tempSS << Translation::makeReference("goal.victory") << "\n";
        tempSS << Translation::makeReference("goal.main") << "\n";
        for(const std::string& objective : mainObjectives)
            tempSS << objective << "\n";
        tempSS << "\n" << Translation::makeReference("goal.optional") << "\n";
        for(const std::string& objective : optionalObjectives)
            tempSS << objective << "\n";
        return tempSS.str();
    }

    if (playerIsAWinner)
    {
        tempSS << Translation::makeReference("goal.victory") << "\n";
    }
    if (seat->numFailedGoals() > 0)
    {
        // Loop over the list of completed goals for the seat we are sitting in an print them.
        for (unsigned int i = 0; i < seat->numFailedGoals(); ++i)
        {
            Goal *tempGoal = seat->getFailedGoal(i);
            tempSS << failedGoalMark << tempGoal->getDescription(*seat) << "\n";
        }
    }

    if (seat->numUncompleteGoals() > 0)
    {
        // Loop over the list of unmet goals for the seat we are sitting in an print them.
        for (unsigned int i = 0; i < seat->numUncompleteGoals(); ++i)
        {
            Goal *tempGoal = seat->getUncompleteGoal(i);
            tempSS << openGoalMark << tempGoal->getDescription(*seat) << "\n";
        }
    }

    if (seat->numCompletedGoals() > 0)
    {
        // Loop over the list of completed goals for the seat we are sitting in an print them.
        for (unsigned int i = 0; i < seat->numCompletedGoals(); ++i)
        {
            Goal *tempGoal = seat->getCompletedGoal(i);
            tempSS << reachedGoalMark << tempGoal->getDescription(*seat) << "\n";
        }
    }

    std::vector<std::string> scriptObjectives;
    std::vector<std::string> scriptObjectiveIds;
    for(const LevelScriptTrigger& trigger : script.getTriggers())
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if((action.mType != LevelScriptActionType::objective && action.mType != LevelScriptActionType::hint) ||
               (action.mSeatId >= 0 && action.mSeatId != seat->getId()) ||
               (action.mObjectiveId.empty()
                   ? std::find(scriptObjectives.begin(), scriptObjectives.end(), action.mText) != scriptObjectives.end()
                   : std::find(scriptObjectiveIds.begin(), scriptObjectiveIds.end(), action.mObjectiveId) != scriptObjectiveIds.end()))
                continue;
            scriptObjectiveIds.push_back(action.mObjectiveId);
            if(action.mType == LevelScriptActionType::hint)
                scriptObjectives.push_back(Translation::makeReference("goal.hint", {{"text", action.mText}}));
            else if(action.mObjectiveId.empty())
                scriptObjectives.push_back(action.mText);
            else
            {
                const LevelScriptObjectiveState state = script.getObjectiveState(seat->getId(), action.mObjectiveId);
                std::string stateMark = openGoalMark;
                if(state == LevelScriptObjectiveState::reached)
                    stateMark = reachedGoalMark;
                else if(state == LevelScriptObjectiveState::failed)
                    stateMark = failedGoalMark;
                scriptObjectives.push_back(stateMark + action.mText);
            }
        }
    }
    if(!scriptObjectives.empty())
    {
        for(const std::string& objective : scriptObjectives)
            tempSS << objective << "\n";
    }

    return tempSS.str();
}

//! \brief The cap of the claimed tiles that count for the mana income (see manaIncomePerSecond).
double GameMap::getManaIncomeTilesCap() const
{
    return manaIncomeTilesCap();
}

//! \brief Seconds left until the next payday: the payday period minus the time since the last payday.
double GameMap::getTimeToPayDay() const
{
    return std::max(0.0, static_cast<double>(ConfigManager::getSingleton().getTimePayDay()) - mTimePayDay);
}

//! \brief Deposits exact gold into the keeper's rooms and returns any overflow.
double GameMap::addGoldToSeat(double gold, int seatId)
{
    Seat* seat = getSeatById(seatId);
    if(seat == nullptr)
        return gold;

    for (Room* room : getRooms())
    {
        if(room->getSeat() != seat)
            continue;

        if(room->numCoveredTiles() == 0)
            continue;

        Tile* tile = room->getCoveredTile(0);
        gold -= room->depositGold(gold, tile);
        if(gold <= 0)
            break;
    }

    seat->mGold = 0.0;
    for(const Room* room : getRooms())
        if(room->getSeat() == seat)
            seat->mGold += room->getTotalGoldStored();
    return gold;
}

int GameMap::addManaToSeat(int mana, int seatId)
{
    Seat* seat = getSeatById(seatId);
    if(seat == nullptr)
        return mana;

    seat->mMana += mana;
    double maxMana = ConfigManager::getSingleton().getMaxManaPerSeat();
    if (seat->mMana > maxMana)
        seat->mMana = maxMana;

    return mana;
}

int GameMap::nextSeatId(int SeatId)
{
    int firstSeatId = -1;
    bool useNext = false;
    for(Seat* seat : mSeats)
    {
        if(useNext)
            return seat->getId();

        if(firstSeatId == -1)
            firstSeatId = seat->getId();

        if(seat->getId() == SeatId)
            useNext = true;
    }

    // If we reach here, that means that we have to last seat id. We return the first one we could find
    return firstSeatId;
}

int GameMap::previousSeatId(int SeatId)
{
    int previousId = -1;
    int lastSeatId = -1;
    for(Seat* seat : mSeats)
    {
        if(seat->getId() == SeatId)
            previousId = lastSeatId;

        lastSeatId = seat->getId();
    }

    // The first seat id, or one we do not know, wraps around to the last one
    if(previousId == -1)
        return lastSeatId;

    return previousId;
}

std::string GameMap::nextUniqueNameCreature(const std::string& className)
{
    std::string ret;
    do
    {
        ++mUniqueNumberCreature;
        ret = className + Helper::toString(mUniqueNumberCreature);
    } while(getCreature(ret) != nullptr);
    return ret;
}

std::string GameMap::nextUniqueNameRoom(RoomType type)
{
    std::string ret;
    do
    {
        ++mUniqueNumberRoom;
        ret = RoomManager::getRoomNameFromRoomType(type) + "_" + Helper::toString(mUniqueNumberRoom);
    } while(getRoomByName(ret) != nullptr);
    return ret;
}

std::string GameMap::nextUniqueNameRenderedMovableEntity(const std::string& baseName)
{
    std::string ret;
    do
    {
        ++mUniqueNumberRenderedMovableEntity;
        ret = RenderedMovableEntity::RENDEREDMOVABLEENTITY_PREFIX + baseName + "_" + Helper::toString(mUniqueNumberRenderedMovableEntity);
    } while(getRenderedMovableEntity(ret) != nullptr);
    return ret;
}

std::string GameMap::nextUniqueNameTrap(TrapType type)
{
    std::string ret;
    do
    {
        ++mUniqueNumberTrap;
        ret = TrapManager::getTrapNameFromTrapType(type) + "_" + Helper::toString(mUniqueNumberTrap);
    } while(getTrapByName(ret) != nullptr);
    return ret;
}

std::string GameMap::nextUniqueNameMapLight()
{
    std::string ret;
    do
    {
        ++mUniqueNumberMapLight;
        ret = MapLight::MAPLIGHT_NAME_PREFIX + Helper::toString(mUniqueNumberMapLight);
    } while(getMapLight(ret) != nullptr);
    return ret;
}

//! \brief Looks up an entity by its synchronized type and unique name.
//! \brief Resolves entity identities, including equipment bags, merchants and herb bundles.
GameEntity* GameMap::getEntityFromTypeAndName(GameEntityType entityType,
    const std::string& entityName)
{
    switch(entityType)
    {
        case GameEntityType::creature:
            return getCreature(entityName);

        case GameEntityType::ghostEntity:
        case GameEntityType::ghostBoxEntity:
        {
            RenderedMovableEntity* entity=getRenderedMovableEntity(entityName);
            return entity!=nullptr && entity->getObjectType()==entityType?entity:nullptr;
        }

        case GameEntityType::buildingObject:
        case GameEntityType::chickenEntity:
        case GameEntityType::craftedTrap:
        case GameEntityType::missileObject:
        case GameEntityType::persistentObject:
        case GameEntityType::smallSpiderEntity:
        case GameEntityType::trapEntity:
        case GameEntityType::treasuryObject:
        case GameEntityType::skillEntity:
        case GameEntityType::giftBoxEntity:
        case GameEntityType::lavaRock:
        case GameEntityType::infirmaryShamanEntity:
        case GameEntityType::itemBagEntity:
        case GameEntityType::merchantEntity:
        case GameEntityType::herbBundleEntity:
        case GameEntityType::dirtPileEntity:
        case GameEntityType::innkeeperEntity:
        case GameEntityType::poolAttendantEntity:
            return getRenderedMovableEntity(entityName);

        case GameEntityType::spell:
            return getSpell(entityName);

        case GameEntityType::mapLight:
            return getMapLight(entityName);

        case GameEntityType::room:
            return getRoomByName(entityName);

        case GameEntityType::trap:
            return getTrapByName(entityName);

        default:
            break;
    }

    return nullptr;
}

void GameMap::logFloodFileTiles()
{
    for(int yy = 0; yy < getMapSizeY(); ++yy)
    {
        for(int xx = 0; xx < getMapSizeX(); ++xx)
        {
            Tile* tile = getTile(xx, yy);
            tile->logFloodFill();
        }
    }
}

void GameMap::consoleSetCreatureDestination(const std::string& creatureName, int x, int y)
{
    Creature* creature = getCreature(creatureName);
    if(creature == nullptr)
        return;
    Tile* tile = getTile(x, y);
    if(tile == nullptr)
        return;
    if(creature->getPositionTile() == nullptr)
        return;
    creature->clearActionQueue();
    creature->setDestination(tile);
}

void GameMap::consoleToggleCreatureVisualDebug(const std::string& creatureName)
{
    Creature* creature = getCreature(creatureName);
    if(creature == nullptr)
        return;

    bool enable = !creature->getHasVisualDebuggingEntities();
    if(enable)
        creature->computeVisualDebugEntities();
    else
        creature->stopComputeVisualDebugEntities();
}

void GameMap::consoleToggleSeatVisualDebug(int seatId)
{
    Seat* seat = getSeatById(seatId);
    if(seat == nullptr)
        return;

    seat->toggleSeatVisualDebug();
    seat->refreshSeatVisualDebug();
}

void GameMap::consoleSetLevelCreature(const std::string& creatureName, uint32_t level)
{
    Creature* creature = getCreature(creatureName);
    if(creature == nullptr)
        return;

    creature->setLevel(level);
}

void GameMap::consoleAskToggleFOW()
{
    mIsFOWActivated = !mIsFOWActivated;
}

void GameMap::consoleAskUnlockSkills()
{
    for(Seat* seat : getSeats())
    {
        for(uint32_t i = 0; i < static_cast<uint32_t>(SkillType::countSkill); ++i)
        {
            SkillType skill = static_cast<SkillType>(i);
            if(skill == SkillType::nullSkillType)
                continue;

            if(seat->isSkillDone(skill))
                continue;

            seat->addSkill(skill);
        }
    }
}

Creature* GameMap::getWorkerForPathFinding(Seat* seat)
{
    for (Creature* creature : mCreatures)
    {
        if(creature->getSeat() != seat)
            continue;

        if (creature->getDefinition()->isWorker())
            return creature;
    }
    return nullptr;
}

void GameMap::updateVisibleEntities(NodeType nt )
{
    // Notify what happened to entities on visible tiles
    for (int jj = 0; jj < getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < getMapSizeX(); ++ii)
        {
            Tile* tile = getTile(ii,jj);
            tile->notifyEntitiesSeatsWithVision(nt);
        }
    }
}

void GameMap::fireRefreshEntities()
{
    // Notify changes on visible tiles
    for(Seat* seat : mSeats)
        seat->notifyChangedVisibleTiles();

    for(Creature* creature : mCreatures)
    {
        creature->fireCreatureRefreshIfNeeded();
    }
}

void GameMap::addSpell(Spell *spell)
{
    OD_LOG_INF(serverStr() + "Adding spell " + spell->getName()
        + ",MeshName=" + spell->getMeshName());
    mSpells.push_back(spell);
}

void GameMap::removeSpell(Spell *spell)
{
    OD_LOG_INF(serverStr() + "Removing spell " + spell->getName()
        + ",MeshName=" + spell->getMeshName());
    std::vector<Spell*>::iterator it = std::find(mSpells.begin(), mSpells.end(), spell);
    if(it == mSpells.end())
    {
        OD_LOG_ERR("spell name=" + spell->getName());
        return;
    }

    mSpells.erase(it);
}

Spell* GameMap::getSpell(const std::string& name) const
{
    for(Spell* spell : mSpells)
    {
        if(name.compare(spell->getName()) == 0)
            return spell;
    }
    return nullptr;
}

void GameMap::clearSpells()
{
    // We need to work on a copy of mSpells because removeFromGameMap will remove them from this vector
    std::vector<Spell*> spells = mSpells;
    for (Spell* spell : spells)
    {
        spell->removeFromGameMap();
        spell->deleteYourself();
    }

    mSpells.clear();
}

std::vector<Spell*> GameMap::getSpellsBySeatAndType(Seat* seat, SpellType type) const
{
    std::vector<Spell*> ret;
    for (Spell* spell : mSpells)
    {
        if(spell->getSeat() != seat)
            continue;

        if(spell->getSpellType() != type)
            continue;

        ret.push_back(spell);
    }

    return ret;
}

const std::string& GameMap::getMeshForDefaultTile() const
{
    // 0 means tile not linked to any neighboor
    return mTileSet->getTileValues(TileVisual::dirtFull).at(0).at(0).getMeshName();
}

const std::vector<TileSetValue>& GameMap::getMeshesForEnclosedEarth() const
{
    // 15 (binary 1111) means linked to the neighbours on all four sides
    return mTileSet->getTileValues(TileVisual::dirtFull).at(15);
}


//! brief Computes the tile set index of a tile from the neighbours it links to. A missing neighbour outside
//! the map counts as linked for earth, because the rock border around the map is made of enclosed earth; the
//! edge tiles then use the same flat earth shape as the border and the map edge shows no step.
int GameMap::computeTileSetIndex(const Tile* tile) const
{
    const TileVisual visual = !isServerGameMap() && !tile->getEverVisible() ?
        TileVisual::dirtFull : tile->getTileVisual();
    const bool linksToBorder = visual == TileVisual::dirtFull;
    int index = 0;
    for(int i = 0; i < 4; ++i)
    {
        int diffX;
        int diffY;
        switch(i)
        {
            case 0:
                diffX = 0;
                diffY = -1;
                break;
            case 1:
                diffX = 1;
                diffY = 0;
                break;
            case 2:
                diffX = 0;
                diffY = 1;
                break;
            case 3:
            default:
                diffX = -1;
                diffY = 0;
                break;
        }
        const Tile* t = getTile(tile->getX() + diffX, tile->getY() + diffY);
        if(t == nullptr)
        {
            if(linksToBorder)
                index |= (1 << i);
            continue;
        }

        if(mTileSet->areLinked(tile, t))
            index |= (1 << i);
    }
    return index;
}


//! \brief Selects terrain geometry, treating never-seen client tiles as ordinary full earth.
const TileSetValue& GameMap::getMeshForTile(const Tile* tile)
{
    const TileVisual visual = !isServerGameMap() && !tile->getEverVisible() ?
        TileVisual::dirtFull : tile->getTileVisual();
    int index = computeTileSetIndex(tile);

    int upper_bound = mTileSet->getTileValues(visual).at(index).size() - 1;
    std::uniform_int_distribution<int> distribution(0 , upper_bound);

    int random_number = distribution(generator);
    return mTileSet->getTileValues(visual).at(index).at(random_number) ;
}

//! \brief The earth block of a place beyond the map edge: the tile set value of an undiscovered tile whose four
//! neighbours are all earth too (every link bit set), so it looks like any other undiscovered earth.
const TileSetValue& GameMap::getMeshForEdgeMark()
{
    const int allNeighboursLinked = 15;
    return mTileSet->getTileValues(TileVisual::dirtFull).at(allNeighboursLinked).at(0);
}

//! \brief The places of every own portal of the seat (portals it claimed or conquered), in the order of the rooms of
//! the map: each by the level of the research Portal of the seat (CampaignLevelRules::portalPlaces).
std::vector<uint32_t> GameMap::getPortalPlaces(const Seat* seat) const
{
    std::vector<uint32_t> places;
    std::vector<const Room*> portals = getRoomsByTypeAndSeat(RoomType::portal, seat);
    for(const Room* room : portals)
    {
        const RoomPortal* roomPortal = static_cast<const RoomPortal*>(room);
        places.push_back(roomPortal->getNbCreatureMaxIncrease());
    }
    return places;
}

//! \brief The number of portal creatures the seat can hold (the portal rule, CampaignLevelRules): the places of its
//! portals, then the extra places of the Dominion research, at most the absolute limit; 0 without a portal. Creatures
//! that joined in another way take no portal place, only the absolute limit counts them (RoomPortal::doUpkeep).
uint32_t GameMap::getMaxNumberCreatures(Seat* seat) const
{
    // The Dominion research raises the limit further, up to the absolute limit
    const uint32_t dominionBonus = static_cast<uint32_t>(std::max(0.0, SkillManager::getResearchValue(seat,
        SkillType::keeperDominion, 0.0, ResearchEffect::CreatureLimit)));

    return CampaignLevelRules::portalCreatureLimit(getPortalPlaces(seat), dominionBonus,
        ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute());
}

//! \brief Gives the seat level 1 of the research Portal once it holds a portal: level 1 is not researched, it comes with
//! the first portal the seat claims or conquers. It stays when the portal is lost.
void GameMap::grantPortalResearchLevelOne(Seat* seat)
{
    if(seat->isRogueSeat() || seat->isSkillDone(SkillType::roomPortal))
        return;
    if(getRoomsByTypeAndSeat(RoomType::portal, seat).empty())
        return;

    OD_LOG_INF("seatId=" + Helper::toString(seat->getId()) + " claimed its first portal: research Portal level 1");
    seat->addSkill(SkillType::roomPortal, false);
}

//! \brief Sets the gold density and the mana regeneration of a skirmish or multiplayer game; the creature limit
//! follows the portals (the portal rule), so there is no setting for it.
void GameMap::setSkirmishSettings(uint32_t goldDensityPercent, uint32_t manaRegenerationPercent)
{
    mGoldDensityPercent = std::min<uint32_t>(std::max<uint32_t>(goldDensityPercent, SKIRMISH_PERCENT_MIN), SKIRMISH_PERCENT_MAX);
    mManaRegenerationPercent = std::min<uint32_t>(std::max<uint32_t>(manaRegenerationPercent, SKIRMISH_PERCENT_MIN), SKIRMISH_PERCENT_MAX);
}

void GameMap::setGameRules(uint32_t gameSpeedPercent, uint32_t gameDurationMinutes, bool fogOfWar,
    uint32_t heartDestroyedReward)
{
    // The game turn ranges from 25 % to 400 % of its default rate
    mGameSpeedPercent = std::min<uint32_t>(std::max<uint32_t>(gameSpeedPercent, SKIRMISH_SPEED_MIN), SKIRMISH_SPEED_MAX);
    mGameDurationMinutes = std::min<uint32_t>(gameDurationMinutes, SKIRMISH_DURATION_MAX);
    mIsFOWActivated = fogOfWar;
    mHeartDestroyedReward = std::min<uint32_t>(heartDestroyedReward, SKIRMISH_HEART_REWARD_ROOMS_AND_LAND);
}

uint32_t GameMap::getCreatureClassLimit(const std::string& className) const
{
    std::map<std::string, uint32_t>::const_iterator it = mCreatureClassLimits.find(className);
    if(it == mCreatureClassLimits.end())
        return SKIRMISH_CREATURE_LIMIT_NONE;

    return it->second;
}

void GameMap::setCreatureClassLimit(const std::string& className, uint32_t limit)
{
    if(limit >= SKIRMISH_CREATURE_LIMIT_NONE)
        mCreatureClassLimits.erase(className);
    else
        mCreatureClassLimits[className] = limit;
}

const std::vector<GameMap::SkirmishItemState>& GameMap::getSkirmishSkillStates()
{
    if(!mSkirmishSkillStates.empty())
        return mSkirmishSkillStates;

    mSkirmishSkillStates.assign(static_cast<uint32_t>(SkillType::countSkill), SkirmishItemState::needsResearch);
    // The level gives the choices shown first. They are read from the first seat that is configured
    for(Seat* seat : mSeats)
    {
        if(seat->isRogueSeat())
            continue;

        for(SkillType skillType : seat->getSkillNotAllowed())
            mSkirmishSkillStates[static_cast<uint32_t>(skillType)] = SkirmishItemState::notAvailable;
        for(SkillType skillType : seat->getSkillDone())
            mSkirmishSkillStates[static_cast<uint32_t>(skillType)] = SkirmishItemState::availableAtStart;

        break;
    }
    mSkirmishSkillStatesLevel = mSkirmishSkillStates;
    return mSkirmishSkillStates;
}

void GameMap::setSkirmishSkillState(SkillType type, SkirmishItemState state)
{
    if(type == SkillType::nullSkillType || type >= SkillType::countSkill)
        return;
    if(state == SkirmishItemState::unchosen)
        return;

    getSkirmishSkillStates();
    mSkirmishSkillStates[static_cast<uint32_t>(type)] = state;
}

void GameMap::applySkirmishSkillStates()
{
    if(mSkirmishSkillStates.empty())
        return;

    for(Seat* seat : mSeats)
    {
        if(seat->isRogueSeat())
            continue;

        // Index 0 is nullSkillType, it is no skill
        for(uint32_t i = 1; i < static_cast<uint32_t>(SkillType::countSkill); ++i)
        {
            // What the host did not change stays as the level defines it for each seat
            if(mSkirmishSkillStates[i] == mSkirmishSkillStatesLevel[i])
                continue;

            seat->setSkillAvailability(static_cast<SkillType>(i),
                mSkirmishSkillStates[i] != SkirmishItemState::notAvailable,
                mSkirmishSkillStates[i] == SkirmishItemState::availableAtStart);
        }
    }
}

void GameMap::setScriptTimeLimit(int64_t seconds)
{
    if(seconds <= 0)
    {
        mLevelScript->setTimeLimitSeconds(LevelScript::TIME_LIMIT_REMOVED);
        return;
    }

    int64_t elapsedSeconds = static_cast<int64_t>(static_cast<double>(mTurnNumber) / ODApplication::turnsPerSecond);
    mLevelScript->setTimeLimitSeconds(elapsedSeconds + seconds);
    // A new limit can run out again, even after an earlier one did
    mGameDurationAnnounced = false;
}

void GameMap::setScriptCountdown(int64_t seconds)
{
    if(seconds <= 0)
    {
        mLevelScript->setCountdownSeconds(LevelScript::COUNTDOWN_NOT_SET);
        return;
    }

    int64_t elapsedSeconds = static_cast<int64_t>(static_cast<double>(mTurnNumber) / ODApplication::turnsPerSecond);
    mLevelScript->setCountdownSeconds(elapsedSeconds + seconds);
}

void GameMap::setScriptWaveCountdown(int64_t seconds)
{
    if(seconds <= 0)
    {
        mLevelScript->setWaveCountdownSeconds(LevelScript::COUNTDOWN_NOT_SET);
        return;
    }

    int64_t elapsedSeconds = static_cast<int64_t>(static_cast<double>(mTurnNumber) / ODApplication::turnsPerSecond);
    mLevelScript->setWaveCountdownSeconds(elapsedSeconds + seconds);
}

//! \brief Sends the time limit, the wave countdown and the raid countdown with the state of the gate, and to each
//! human player the threat of its music, to every human player when one of them changed.
void GameMap::sendTimeLimit(int32_t remainingSeconds)
{
    // The threat of the music of a keeper: heroes at its heart (boss), else a raid group in the level (raid)
    const bool raidGroupInLevel = mRaid->isRaidGroupInLevel();
    bool musicThreatChanged = false;
    for(Player* player : getPlayers())
    {
        if(!player->getIsHuman() || (player->getSeat() == nullptr))
            continue;

        const int32_t threat = static_cast<int32_t>(MusicRules::getThreat(
            player->getSeat()->getHeartAttackedByHeroes(), raidGroupInLevel));
        if(threat != player->getSeat()->getMusicThreatSent())
            musicThreatChanged = true;
    }

    if((remainingSeconds == mTimeLimitSentSeconds) && (mWaveCountdownToSend == mWaveCountdownSentSeconds) &&
       (mRaidCountdownToSend == mRaidCountdownSentSeconds) && (mRaidGateClosedToSend == mRaidGateClosedSent) &&
       (mRaidWaitsToSend == mRaidWaitsSent) && !musicThreatChanged)
        return;

    mTimeLimitSentSeconds = remainingSeconds;
    mWaveCountdownSentSeconds = mWaveCountdownToSend;
    mRaidCountdownSentSeconds = mRaidCountdownToSend;
    mRaidGateClosedSent = mRaidGateClosedToSend;
    mRaidWaitsSent = mRaidWaitsToSend;
    for(Player* player : getPlayers())
    {
        if(!player->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::timeLimit, player);
        serverNotification->mPacket << remainingSeconds;
        serverNotification->mPacket << mWaveCountdownToSend;
        serverNotification->mPacket << mRaidCountdownToSend;
        serverNotification->mPacket << mRaidGateClosedToSend;
        serverNotification->mPacket << mRaidWaitsToSend;
        // Appended last: a client reads it only when the packet goes on (older recorded packets end before it)
        int32_t musicThreat = static_cast<int32_t>(MusicRules::Threat::none);
        if(player->getSeat() != nullptr)
        {
            musicThreat = static_cast<int32_t>(MusicRules::getThreat(
                player->getSeat()->getHeartAttackedByHeroes(), raidGroupInLevel));
            player->getSeat()->setMusicThreatSent(musicThreat);
        }
        serverNotification->mPacket << musicThreat;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Applies existing deadlines without turning a completed grouped campaign into a later defeat. The countdown
//! of the raid is sent with them.
void GameMap::checkGameDuration()
{
    // The wave countdown of the script is shown beside the other displays, whatever else runs;
    // sendTimeLimit below sends it together with the time limit
    const int64_t waveCountdown = mLevelScript->getWaveCountdownSeconds();
    double waveCountdownLeft = -1.0;
    if(waveCountdown >= 0)
    {
        waveCountdownLeft = static_cast<double>(waveCountdown)
            - static_cast<double>(mTurnNumber) / ODApplication::turnsPerSecond;
    }
    mWaveCountdownToSend = (waveCountdownLeft > 0.0) ? static_cast<int32_t>(std::ceil(waveCountdownLeft)) : -1;

    // The countdown of the raid (to the first group while the gate is closed, then to the next group) is sent the
    // same way
    mRaidCountdownToSend = mRaid->getCountdownToShow();
    mRaidGateClosedToSend = mRaid->isGateClosed() ? 1 : 0;
    mRaidWaitsToSend = mRaid->isWaitingForKeeper() ? 1 : 0;

    // The limit of a script action wins over the game duration of the game settings.
    // Both count game time, not real time, so the game speed does not change them.
    const int64_t scriptLimit = mLevelScript->getTimeLimitSeconds();
    double endTurn = -1.0;
    if(scriptLimit >= 0)
        endTurn = static_cast<double>(scriptLimit) * ODApplication::turnsPerSecond;
    else if((scriptLimit == LevelScript::TIME_LIMIT_NOT_SET) && (mGameDurationMinutes > 0))
        endTurn = static_cast<double>(mGameDurationMinutes) * 60.0 * ODApplication::turnsPerSecond;

    if(endTurn < 0.0)
    {
        // Without a limit, a countdown of the script is shown until it ends
        const int64_t countdown = mLevelScript->getCountdownSeconds();
        double countdownLeft = -1.0;
        if(countdown >= 0)
        {
            countdownLeft = static_cast<double>(countdown)
                - static_cast<double>(mTurnNumber) / ODApplication::turnsPerSecond;
        }
        if(countdownLeft > 0.0)
            sendTimeLimit(static_cast<int32_t>(std::ceil(countdownLeft)) | TIME_LIMIT_COUNTDOWN_FLAG);
        else
            sendTimeLimit(-1);
        return;
    }

    double secondsLeft = (endTurn - static_cast<double>(mTurnNumber)) / ODApplication::turnsPerSecond;
    sendTimeLimit(secondsLeft > 0.0 ? static_cast<int32_t>(std::ceil(secondsLeft)) : 0);

    if(mGameDurationAnnounced)
        return;

    if(static_cast<double>(mTurnNumber) < endTurn)
        return;

    mGameDurationAnnounced = true;
    for(Player* player : getPlayers())
    {
        if(!player->getIsHuman())
            continue;
        if(seatIsAWinner(player->getSeat()) && mLevelScript->hasMainObjectives(player->getSeat()->getId()))
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, player);
        if(scriptLimit >= 0)
        {
            serverNotification->mPacket << Translation::makeReference("msg.time.level")
                << EventShortNoticeType::majorGameEvent;
        }
        else
        {
            serverNotification->mPacket << Translation::makeReference("msg.time.game",
                {{"minutes", Helper::toString(mGameDurationMinutes)}}) << EventShortNoticeType::majorGameEvent;
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
        fireKeeperLine(player, SoundRelativeKeeperStatements::TimeUp);
    }

    // When the time runs out every keeper loses, there is no winner
    for(Seat* seat : mSeats)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(seatIsAWinner(seat) && mLevelScript->hasMainObjectives(seat->getId()))
            continue;

        seat->getPlayer()->notifyTimeUp();
    }
}

void GameMap::playerSelects(std::vector<GameEntity*>& entities, int tileX1, int tileY1, int tileX2,
    int tileY2, SelectionTileAllowed tileAllowed, SelectionEntityWanted entityWanted, Player* player)
{
    std::vector<Tile*> tiles = rectangularRegion(tileX1, tileY1, tileX2, tileY2);
    for(Tile* tile : tiles)
    {
        switch(tileAllowed)
        {
            case SelectionTileAllowed::groundClaimedOwned:
            {
                if(tile->isFullTile())
                    continue;

                if(tile->getSeat() == nullptr)
                    continue;

                if(!tile->isClaimed())
                    continue;

                if(player->getSeat() != tile->getSeat())
                    continue;

                break;
            }
            case SelectionTileAllowed::groundClaimedAllied:
            {
                if(tile->isFullTile())
                    continue;

                if(tile->getSeat() == nullptr)
                    continue;

                if(!tile->isClaimed())
                    continue;

                if(!player->getSeat()->isAlliedSeat(tile->getSeat()))
                    continue;

                break;
            }
            case SelectionTileAllowed::groundClaimedNotEnemy:
            {
                if(tile->isFullTile())
                    continue;

                if(tile->getSeat() == nullptr)
                    continue;

                if(tile->isClaimed() && !player->getSeat()->isAlliedSeat(tile->getSeat()))
                    continue;

                break;
            }
            case SelectionTileAllowed::groundTiles:
            {
                if(tile->isFullTile())
                    continue;

                break;
            }
            default:
            {
                static bool logMsg = false;
                if(!logMsg)
                {
                    logMsg = true;
                    OD_LOG_ERR("Wrong SelectionTileAllowed int=" + Helper::toString(static_cast<uint32_t>(tileAllowed)));
                }
                continue;
            }
        }

        if(entityWanted == SelectionEntityWanted::tiles)
        {
            entities.push_back(tile);
            continue;
        }

        tile->fillWithEntities(entities, entityWanted, player);
    }
}

void GameMap::addClientUpkeepEntity(GameEntity* entity)
{
    // GameEntityClientUpkeep objects are only used on client side
    if(isServerGameMap())
        return;

    mGameEntityClientUpkeep.push_back(entity);
}

void GameMap::removeClientUpkeepEntity(GameEntity* entity)
{
    std::vector<GameEntity*>::iterator it = std::find(mGameEntityClientUpkeep.begin(), mGameEntityClientUpkeep.end(), entity);
    if(it == mGameEntityClientUpkeep.end())
        return;

    mGameEntityClientUpkeep.erase(it);
}

//! \brief Client turn: the turn number, the spell cooldowns and the hand cooldown of a campaign level shown at the
//! hand (HL2) of the local player, then the client upkeep of the entities.
void GameMap::clientUpKeep(int64_t turnNumber)
{
    mTurnNumber = turnNumber;
    mLocalPlayer->decreaseSpellCooldowns();
    mLocalPlayer->advanceHandCooldown(1.0 / ODApplication::turnsPerSecond);

    for(GameEntity* entity : mGameEntityClientUpkeep)
    {
        entity->clientUpkeep();
    }
}

void GameMap::doorLock(Tile* tileDoor, Seat* seat, bool locked)
{
    if(!locked)
    {
        // When a door is unlocked, we check all its neighboors to find a floodfill value for each possible
        // tile type and set the same for all neighboor tiles
        std::vector<uint32_t> colors(static_cast<uint32_t>(FloodFillType::nbValues), Tile::NO_FLOODFILL);

        for(uint32_t i = 0; i < colors.size(); ++i)
        {
            FloodFillType type = static_cast<FloodFillType>(i);
            colors[i] = tileDoor->getFloodFillValue(seat, type);
        }

        // Now, we check all neighboors and replace floodfill values if different
        for(uint32_t i = 0; i < colors.size(); ++i)
        {
            if(colors[i] == Tile::NO_FLOODFILL)
                continue;

            FloodFillType type = static_cast<FloodFillType>(i);
            for(Tile* neigh : tileDoor->getAllNeighbors())
            {
                uint32_t neighColor = neigh->getFloodFillValue(seat, type);
                if(neighColor == Tile::NO_FLOODFILL)
                    continue;

                if(neighColor == colors[i])
                    continue;

                replaceFloodFill(seat, type, neighColor, colors[i]);
            }
        }

        return;
    }

    // We save the list of the creatures that are on the same floodfill as the door tile. Then, we will check if the path
    // is still valid
    std::vector<Creature*> creatures;
    for(Seat* alliedSeat : getSeats())
    {
        if((alliedSeat != seat) &&
           (!alliedSeat->isAlliedSeat(seat)))
        {
            continue;
        }

        std::vector<Creature*> alliedCreatures = getCreaturesBySeat(seat);
        for(Creature* creature : alliedCreatures)
        {
            if(!pathExists(creature, tileDoor, creature->getPositionTile()))
                continue;

            creatures.push_back(creature);
        }
    }

    std::vector<uint32_t> colors(static_cast<uint32_t>(FloodFillType::nbValues), Tile::NO_FLOODFILL);
    Tile* tileChange = nullptr;
    uint32_t nbTilesNotFull = 0;
    for(Tile* neigh : tileDoor->getAllNeighbors())
    {
        // We look for the second not full tile and replace its floodfillvalues (the second is better than
        // the first in case a door is placed next to the gamemap border)
        if(neigh->isFullTile())
            continue;

        ++nbTilesNotFull;
        if(nbTilesNotFull >= 2)
        {
            tileChange = neigh;
            break;
        }
    }

    // If there is no tile to change, leaving
    if(tileChange == nullptr)
        return;

    // We only change tiles floodfilled like tileChange. That will avoid changing floodfill on tiles closed by
    // another closed door or something
    std::vector<uint32_t> colorsToChange(static_cast<uint32_t>(FloodFillType::nbValues), Tile::NO_FLOODFILL);
    for(uint32_t i = 0; i < colors.size(); ++i)
    {
        FloodFillType type = static_cast<FloodFillType>(i);
        uint32_t tileChangeColor = tileChange->getFloodFillValue(seat, type);
        if(tileChangeColor == Tile::NO_FLOODFILL)
            continue;

        colorsToChange[i] = tileChangeColor;
        colors[i] = nextUniqueFloodFillValue();
    }

    changeFloodFillConnectedTiles(tileChange, seat, colorsToChange, colors, tileDoor);

    // We check if a creature from the given seat has a path through the door and stop it if there is
    for(Creature* creature : creatures)
        creature->checkWalkPathValid();
}

void GameMap::changeFloodFillConnectedTiles(Tile* startTile, Seat* seat, const std::vector<uint32_t>& oldColors,
    const std::vector<uint32_t>& newColors, Tile* tileIgnored)
{
    std::vector<Tile*> tiles;
    tiles.push_back(startTile);

    while(!tiles.empty())
    {
        // std::vector<Tile*> tiles_sorted  = tiles;
        // std::sort(tiles_sorted.begin(),tiles_sorted.end());
        // for(int ii = 0; ii < tiles_sorted.size() - 1; ++ii)
        //     OD_ASSERT_TRUE(tiles_sorted[ii+1] != tiles_sorted[ii]);

        
        Tile* tile = tiles.back();
        tiles.pop_back();

        // We add the neighboor tiles if they are floodfilled as startTile
        for(Tile* neigh : tile->getAllNeighbors())
        {
            // We check if the tile should not be processed
            if(neigh == tileIgnored)
                continue;

            for(uint32_t i = 0; i < newColors.size(); ++i)
            {
                if(newColors[i] == Tile::NO_FLOODFILL)
                    continue;

                FloodFillType type = static_cast<FloodFillType>(i);
                uint32_t neighColor = neigh->getFloodFillValue(seat, type);
                if(neighColor == Tile::NO_FLOODFILL)
                    continue;

                if((neighColor == oldColors[i]) &&
                   (std::find(tiles.begin(), tiles.end(), neigh) == tiles.end()))
                {
                    tiles.push_back(neigh);
                    break;
                }
            }
        }

        // We replace floodillcolor for the current tile
        for(uint32_t i = 0; i < newColors.size(); ++i)
        {
            FloodFillType type = static_cast<FloodFillType>(i);
            if(newColors[i] == Tile::NO_FLOODFILL)
                continue;

            if(tile->getFloodFillValue(seat, type) == oldColors[i])
                tile->replaceFloodFill(seat, type, newColors[i]);
        }
    }
}

void GameMap::notifySeatsConfigured()
{
    mTeamIds.clear();
    // We always add the rogue team id
    mTeamIds.push_back(0);

    for(Seat* seat : mSeats)
    {
        if(seat->isRogueSeat())
            continue;

        uint32_t teamIndex = 0;
        for(int teamId : mTeamIds)
        {
            if(teamId == seat->getTeamId())
                break;

            ++teamIndex;
        }

        // If the team id was not in the list, save it
        if(teamIndex == mTeamIds.size())
            mTeamIds.push_back(seat->getTeamId());

        seat->setTeamIndex(teamIndex);
    }

    uint32_t nbTeams = mTeamIds.size();
    for(int xxx = 0; xxx < getMapSizeX(); ++xxx)
    {
        for(int yyy = 0; yyy < getMapSizeY(); ++yyy)
        {
            Tile* tile = getTile(xxx, yyy);
            if(tile == nullptr)
                continue;

            tile->setTeamsNumber(nbTeams);
        }
    }
    // Now that team ids are set and tiles are configured, we can compute floodfill
    enableFloodFill();
    
}

void GameMap::fireGameSound(Tile& tile, const std::string& soundFamily)
{
    std::string sound = "Game/" + soundFamily;
    for(Seat* seat : tile.getSeatsWithVision())
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playSpatialSound, seat->getPlayer());
        serverNotification->mPacket << sound << tile.getX() << tile.getY();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

namespace
{
//! \brief Orders the tiles of a build action by their squared distance to the middle; equal distances keep their order
struct NearerBuildTile
{
    //! \brief True if the first tile is nearer to the middle than the second
    bool operator()(const std::pair<double, Tile*>& first, const std::pair<double, Tile*>& second) const
    {
        return first.first < second.first;
    }
};
}

//! \brief One sound per human seat for the whole build action, at its seen tile nearest to the middle of the tiles.
void GameMap::fireBuildSound(const std::vector<Tile*>& tiles, const std::string& soundFamily)
{
    if(!isServerGameMap() || tiles.empty())
        return;

    double middleX = 0.0;
    double middleY = 0.0;
    for(Tile* tile : tiles)
    {
        middleX += static_cast<double>(tile->getX());
        middleY += static_cast<double>(tile->getY());
    }
    middleX /= static_cast<double>(tiles.size());
    middleY /= static_cast<double>(tiles.size());

    // The tiles from the middle outwards; a seat hears the sound at the first tile it sees
    std::vector<std::pair<double, Tile*>> order;
    for(Tile* tile : tiles)
    {
        const double dx = static_cast<double>(tile->getX()) - middleX;
        const double dy = static_cast<double>(tile->getY()) - middleY;
        order.push_back(std::make_pair(dx * dx + dy * dy, tile));
    }
    std::stable_sort(order.begin(), order.end(), NearerBuildTile());

    const std::string sound = "Game/" + soundFamily;
    std::set<Seat*> served;
    for(const std::pair<double, Tile*>& entry : order)
    {
        Tile* tile = entry.second;
        for(Seat* seat : tile->getSeatsWithVision())
        {
            if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman() || (served.count(seat) != 0))
                continue;

            served.insert(seat);
            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::playSpatialSound, seat->getPlayer());
            serverNotification->mPacket << sound << tile->getX() << tile->getY();
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }
    }
}

void GameMap::fireRelativeSound(const std::vector<Seat*>& seats, const std::string& soundFamily)
{
    for(Seat* seat : seats)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playRelativeSound, seat->getPlayer());
        serverNotification->mPacket << soundFamily;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Sends the keeper line to a human keeper unless its repeat pause (in game turns) is still running.
void GameMap::fireKeeperLine(Player* player, const std::string& family)
{
    // Only the server sends keeper lines; a query of a room on a client map stays silent
    if(!isServerGameMap() || (player == nullptr) || !player->getIsHuman() || (player->getSeat() == nullptr))
        return;

    if(!player->takeKeeperLineTurn(family, getTurnNumber()))
        return;

    std::vector<Seat*> seats;
    seats.push_back(player->getSeat());
    fireRelativeSound(seats, family);
}

//! \brief Sends the keeper moments that one situation triggers at once as one relative sound
//! (KeeperLines::joinMoments), so that the keeper says only one line, chosen at random among the lines of the moments
//! whose repeat pause is over; every moment that may speak starts its repeat pause.
void GameMap::fireKeeperLines(Player* player, const std::vector<std::string>& families)
{
    // Only the server sends keeper lines; a query of a room on a client map stays silent
    if(!isServerGameMap() || (player == nullptr) || !player->getIsHuman() || (player->getSeat() == nullptr))
        return;

    std::vector<std::string> dueFamilies;
    for(const std::string& family : families)
    {
        if(player->takeKeeperLineTurn(family, getTurnNumber()))
            dueFamilies.push_back(family);
    }
    if(dueFamilies.empty())
        return;

    std::vector<Seat*> seats;
    seats.push_back(player->getSeat());
    fireRelativeSound(seats, KeeperLines::joinMoments(dueFamilies));
}



bool GameMap::askServerCopyTilesWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY)
{
    bool isNull = false;
    for(unsigned int pp =0 ; pp < length ;  pp++)
        for(unsigned int qq =0  ; qq < width;  qq++)
        {
            Tile* lhs;
            Tile* rhs;
            lhs = getTile(pp + offsetX,qq + offsetY);
            rhs = dtc.getTile( xx+pp, yy+qq);
            if(lhs!=nullptr && rhs!=nullptr)
            {
                ClientNotification *clientNotification = new ClientNotification(
                    ClientNotificationType::editorAskChangeTile);
                clientNotification->mPacket << lhs->getX() << lhs->getY();
                clientNotification->mPacket << rhs->getType();
                clientNotification->mPacket << rhs->getFullness();
                clientNotification->mPacket << ((rhs->getSeat()==nullptr ) ? -1 : rhs->getSeat()->getId());
                clientNotification->mPacket << rhs->getGoldDensity();
                ODClient::getSingleton().queueClientNotification(clientNotification);
            }
            else
                isNull = true;
        }
    
    return isNull;
}


bool GameMap::askServerCopyRoomsWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY)
{
    
    ClientNotification *clientNotification = new ClientNotification(ClientNotificationType::editorAskCopyRoom);
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}








bool GameMap::askServerCopyTrapsWithOffsetFrom(const DraggableTileContainer& dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY)
{
    ClientNotification *clientNotification = new ClientNotification(ClientNotificationType::editorAskCopyTrap);
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}




bool GameMap::copyTilesWithOffsetFrom(const DraggableTileContainer* dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY)
{
    bool isNull = false;
    for(unsigned int pp =0 ; pp < length ;  pp++)
        for(unsigned int qq =0  ; qq < width;  qq++)
        {
            Tile* lhs;
            Tile* rhs;
            lhs = getTile(pp + offsetX,qq + offsetY);
            rhs = dtc->getTile( xx+pp, yy+qq);
            if(lhs!=nullptr && rhs!=nullptr)
            {
                lhs->transfer(rhs);
            }
            else
                isNull = true;
        }
    return isNull;
}

bool GameMap::copyTilesWithOffsetInto(const DraggableTileContainer* dtc, unsigned int xx, unsigned yy,  unsigned int length, unsigned int width, unsigned int offsetX, unsigned int offsetY)
{
    bool isNull = false;
    for(unsigned int pp =0 ; pp < length ;  pp++)
        for(unsigned int qq =0  ; qq < width;  qq++)
        {
            Tile* lhs;
            Tile* rhs;
            rhs = getTile(pp + offsetX,qq + offsetY);
            lhs = dtc->getTile( xx+pp, yy+qq);
            if(lhs!=nullptr && rhs!=nullptr)
            {
                lhs->transfer(rhs);
            }
            else
                isNull = true;
        }
    return isNull;
}


bool GameMap::refreshTilesBlock(unsigned int startX, unsigned int startY, unsigned int endX, unsigned int endY, NodeType nt)
{
    bool isNull = false;
    
    for(unsigned int ii  = startX; ii < endX ; ++ii)
        for(unsigned int jj = startY; jj < endY ; ++jj)
        {
            Tile* lhs;
            lhs = getTile(ii, jj);
            if(lhs!=nullptr )
                lhs->refreshMesh(nt);
            else
                isNull = true;         
        }
    return isNull;
}

float GameMap::getHeightFromTile(const Tile* tile) const
{
    if (tile->getHasBridge())
        return 0.0;
    
    TileVisual tv = tile->getTileVisual();
    int index = computeTileSetIndex(tile);
    return mHighMap->at(tv).at(index);
}

void GameMap::setLocalPlayer(Player* pp){

    mLocalPlayer = pp;

}

void GameMap::setGamePaused(bool paused)
{
  if(!mIsPaused && paused)
       ODClient::getSingletonPtr()->pause();
   else if(mIsPaused && !paused)
       ODClient::getSingletonPtr()->resume();
    mIsPaused = paused;


}
