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

#include "rooms/RoomPortalWave.h"

#include "entities/Creature.h"
#include "game/CombatGroupManager.h"
#include "game/ItemDrops.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/PersistentObject.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/Pathfinding.h"
#include "gamemap/GameMap.h"
#include "network/ODServer.h"
#include "network/ServerGuards.h"
#include "network/ServerNotification.h"
#include "rooms/PortalWaveRules.h"
#include "rooms/RoomManager.h"
#include "sound/KeeperLines.h"
#include "spells/SpellCallToWar.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"

#include <list>
#include <vector>

const std::string RoomPortalWaveName = "PortalWave";
const std::string RoomPortalWaveNameKey = "room.portalwave.name";
const RoomType RoomPortalWave::mRoomType = RoomType::portalWave;
const TileVisual RoomPortalWave::mRoomVisual= TileVisual::portalWaveRoom;



namespace
{
class RoomPortalWaveFactory : public RoomFactory
{
    RoomType getRoomType() const override
    { return RoomPortalWave::mRoomType; }

    TileVisual getVisualType() const override
    { return RoomPortalWave::mRoomVisual; }
    
    const std::string& getName() const override
    { return RoomPortalWaveName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomPortalWaveNameKey); }

    int getCostPerTile() const override
    { return 0; }

    void checkBuildRoom(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        // Not buildable on game mode
    }

    bool buildRoom(GameMap* gameMap, Player* player, ODPacket& packet) const override
    {
        // Not buildable on game mode
        return false;
    }

    void checkBuildRoomEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefaultEditor(gameMap, RoomPortalWave::mRoomType, inputManager, inputCommand);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomPortalWave* room = new RoomPortalWave(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomPortalWave(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomPortalWave* room = new RoomPortalWave(gameMap);
        if(!Room::importRoomFromStream(*room, is))
        {
            OD_LOG_ERR("Error while building a room from the stream");
        }
        return room;
    }

    bool buildRoomOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles, bool noFee =false) const override
    {
        // Not buildable in game mode
        return false;
    }
};

// Register the factory
static RoomRegister reg(new RoomPortalWaveFactory);
}

static const double CLAIMED_VALUE_PER_TILE = 1.0;
//! About 30 seconds at 1.4 turns per second
static const int64_t HEROES_COMING_COOLDOWN_TURNS = 42;

//! \brief Creates a hero portal without waves that is no Moreya gate.
RoomPortalWave::RoomPortalWave(GameMap* gameMap) :
        Room(gameMap),
        mSpawnCountdown(0),
        mSearchFoeCountdown(0),
        mLastHeroesComingTurn(-1),
        mTurnsBetween2Waves(0),
        mPortalObject(nullptr),
        mClaimedValue(0),
        mTargetDungeon(nullptr),
        mIsFirstUpkeep(true),
        mStrategy(RoomPortalWaveStrategy::closestDungeon),
        mRangeTilesAttack(-1),
        mIsMoreyaGate(false),
        mGateRotation(0.0),
        mGateOpen(false),
        mPortcullisSink(0.0),
        mPortcullisObject(nullptr)
{
   setMeshName("");
}

RoomPortalWave::~RoomPortalWave()
{
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataSpawnable)
        delete roomPortalWaveData;

    mRoomPortalWaveDataSpawnable.clear();
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataNotSpawnable)
        delete roomPortalWaveData;

    mRoomPortalWaveDataNotSpawnable.clear();
}

void RoomPortalWave::absorbRoom(Room *r)
{
    RoomPortalWave* oldRoom = static_cast<RoomPortalWave*>(r);
    mClaimedValue += oldRoom->mClaimedValue;
    // We keep the number of creatures increased by this portal
    mTurnsBetween2Waves = oldRoom->mTurnsBetween2Waves;
    mRoomPortalWaveDataSpawnable = oldRoom->mRoomPortalWaveDataSpawnable;
    oldRoom->mRoomPortalWaveDataSpawnable.clear();
    mRoomPortalWaveDataNotSpawnable = oldRoom->mRoomPortalWaveDataNotSpawnable;
    oldRoom->mRoomPortalWaveDataNotSpawnable.clear();

    Room::absorbRoom(r);
}

bool RoomPortalWave::removeCoveredTile(Tile* t)
{
    if(mClaimedValue > CLAIMED_VALUE_PER_TILE)
        mClaimedValue -= CLAIMED_VALUE_PER_TILE;

    return Room::removeCoveredTile(t);
}

bool RoomPortalWave::isClaimable(Seat* seat) const
{
    // The hero portal is a permanent part of the map. Nobody can claim it.
    return false;
}

void RoomPortalWave::claimForSeat(Seat* seat, Tile* tile, double danceRate)
{
    // The hero portal cannot be claimed, see isClaimable
}

void RoomPortalWave::updateActiveSpots(GameMap* gameMap)
{
    if(gameMap == nullptr)
    {
        gameMap = getGameMap();
    }    
    // Room::updateActiveSpots(); <<-- Disabled on purpose.
    // We don't update the active spots the same way as only the central tile is needed.
    if (getGameMap()->isInEditorMode())
        updatePortalPosition();
    else
    {
        if(mPortalObject == nullptr)
        {
            // We check if the portal already exists (that can happen if it has
            // been restored after restoring a saved game)
            if(mBuildingObjects.empty())
                updatePortalPosition();
            else
            {
                for(std::pair<Tile* const, BuildingObject*>& p : mBuildingObjects)
                {
                    if(p.second == nullptr)
                        continue;

                    // We take the first BuildingObject. Note that we cannot use
                    // the central tile because after saving a game, the central tile may
                    // not be the same if some tiles have been destroyed
                    mPortalObject = p.second;
                    break;
                }
            }
        }
    }
}

//! \brief Recreates the central model: the portal, or the Moreya gate with its portcullis when the room is a gate.
void RoomPortalWave::updatePortalPosition()
{
    // Delete all previous rooms meshes and recreate a central one.
    removeAllBuildingObjects();
    mPortalObject = nullptr;
    mPortcullisObject = nullptr;

    Tile* centralTile = getCentralTile();
    if (centralTile == nullptr)
        return;

    if(mIsMoreyaGate)
    {
        // The gate stands on the central tile; its portcullis is a separate model at the same place, kept under
        // another tile of the room, so that it can sink into the floor when the gate opens
        mPortalObject = new PersistentObject(getGameMap(), *this, "MoreyaGate",
            centralTile, static_cast<Ogre::Real>(mGateRotation), false, 1.0f, "", true);
        addBuildingObject(centralTile, mPortalObject);
        setMoreyaGateOpen(mGateOpen, mPortcullisSink);
        return;
    }

    // The hero portal reuses the portal model until it gets a model of its own
    mPortalObject = new PersistentObject(getGameMap(), *this, "PortalObject",
        centralTile, 0.0, false, 1.0f, "Idle", true);
    addBuildingObject(centralTile, mPortalObject);
}

//! \brief Makes the room the Moreya gate and shows the gate model instead of the portal.
void RoomPortalWave::setMoreyaGate(double rotationDegrees, bool open, double portcullisSink)
{
    mIsMoreyaGate = true;
    mGateRotation = rotationDegrees;
    mGateOpen = open;
    mPortcullisSink = portcullisSink;
    OD_LOG_INF("RoomPortalWave=" + getName() + " is the Moreya gate, open=" + Helper::toString(open ? 1 : 0));
    updatePortalPosition();
}

//! \brief Puts the portcullis model at the floor (closed) or portcullisSink below it (open).
void RoomPortalWave::setMoreyaGateOpen(bool open, double portcullisSink)
{
    if(!mIsMoreyaGate)
        return;

    mGateOpen = open;
    mPortcullisSink = portcullisSink;
    Tile* centralTile = getCentralTile();
    Tile* keyTile = getPortcullisKeyTile();
    if((centralTile == nullptr) || (keyTile == nullptr))
        return;

    const Ogre::Real height = open ? static_cast<Ogre::Real>(-portcullisSink) : static_cast<Ogre::Real>(0.0);
    BuildingObject* portcullis = new BuildingObject(getGameMap(), *this, "MoreyaGatePortcullis", keyTile,
        static_cast<Ogre::Real>(centralTile->getX()), static_cast<Ogre::Real>(centralTile->getY()), height,
        static_cast<Ogre::Real>(mGateRotation), false, 1.0f);
    replaceBuildingObject(keyTile, portcullis);
    mPortcullisObject = portcullis;
}

//! \brief The first covered tile that is not the central one.
Tile* RoomPortalWave::getPortcullisKeyTile()
{
    Tile* centralTile = getCentralTile();
    for(Tile* tile : getCoveredTiles())
    {
        if(tile != centralTile)
            return tile;
    }
    return nullptr;
}

//! \brief Forgets the models with the meshes of the room.
void RoomPortalWave::destroyMeshLocal(NodeType nt)
{
    Room::destroyMeshLocal();
    mPortalObject = nullptr;
    mPortcullisObject = nullptr;
}

//! \brief Room upkeep, then the waves of the portal; the Moreya gate of a raid has no waves of its own.
void RoomPortalWave::doUpkeep()
{
    // Call the super class Room::doUpkeep() function to do any generic upkeep common to all rooms.
    Room::doUpkeep();

    if (mCoveredTiles.empty())
        return;

    // The raid comes through the Moreya gate (RaidManager); the gate itself spawns, digs and attacks nothing
    if(mIsMoreyaGate)
        return;

    if(mIsFirstUpkeep)
    {
        mIsFirstUpkeep = false;
        handleFirstUpkeep();
        handleChooseTarget();
    }

    if(mSearchFoeCountdown > 0)
        --mSearchFoeCountdown;
    else
    {
        mSearchFoeCountdown = Random::Uint(10, 20);

        handleAttack();
    }

    if (mSpawnCountdown < mTurnsBetween2Waves)
    {
        ++mSpawnCountdown;
        mPortalObject->setAnimationState("Idle");
        return;
    }

    // At each new wave, we try to choose a target
    handleChooseTarget();

    // Spawns a new wave
    mSpawnCountdown = 0;

    handleSpawnWave();
}

void RoomPortalWave::handleChooseTarget()
{
    // We choose an enemy depending on the strategy
    if(!mAttackableSeats.empty())
    {
        switch(mStrategy)
        {
            case RoomPortalWaveStrategy::randomPlayer:
            {
                uint32_t kk = Random::Uint(0, mAttackableSeats.size() - 1);
                mTargetSeats.clear();
                Seat* attackedSeat = mAttackableSeats[kk];
                OD_LOG_INF("PortalWave=" + getName() + ", attacking seatId=" + Helper::toString(attackedSeat->getId()));
                mTargetSeats.push_back(attackedSeat);
                if(mTargetDungeon != nullptr)
                    mTargetDungeon->removeGameEntityListener(this);

                mTargetDungeon = nullptr;
                break;
            }
            case RoomPortalWaveStrategy::fixedTeamIds:
            case RoomPortalWaveStrategy::closestDungeon:
            default:
                mTargetSeats = mAttackableSeats;
                break;
        }
    }
}

//! \brief Spawns a wave with configured hero item rolls and the existing target/name bookkeeping. The creatures of the
//! wave are registered as one hero wave, so that they form their own groups of five (combat system H1).
void RoomPortalWave::spawnWave(RoomPortalWaveData* roomPortalWaveData, uint32_t maxCreaturesToSpawn,
    std::vector<std::string>* spawnedNames)
{
    Tile* centralTile = getCentralTile();
    if (centralTile == nullptr)
        return;

    if (mPortalObject != nullptr)
        mPortalObject->setAnimationState("Triggered", false);

    Ogre::Real xPos = static_cast<Ogre::Real>(centralTile->getX());
    Ogre::Real yPos = static_cast<Ogre::Real>(centralTile->getY());
    Ogre::Vector3 spawnPosition(xPos, yPos, 0.0f);

    // Create the wave
    uint32_t nbSpawned = 0;
    std::vector<std::string> waveNames;
    for(const std::pair<std::string, uint32_t>& p : roomPortalWaveData->mSpawnCreatureClassName)
    {
        if(maxCreaturesToSpawn <= 0)
            break;

        const CreatureDefinition* classToSpawn = getGameMap()->getClassDescription(p.first);
        if(classToSpawn == nullptr)
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", wrong creature class=" + p.first);
            continue;
        }

        Creature* newCreature = new Creature(getGameMap(), classToSpawn, getSeat(), spawnPosition);
        newCreature->setLevel(p.second);
        newCreature->setHP(newCreature->getMaxHp());

        OD_LOG_INF("RoomPortalWave name=" + getName()
            + "spawns a creature class=" + classToSpawn->getClassName()
            + ", name=" + newCreature->getName() + ", seatId=" + Helper::toString(getSeat()->getId()));

        newCreature->addToGameMap();
        ItemDrops::outfit(*newCreature, "hero");
        newCreature->createMesh();
        newCreature->setPosition(newCreature->getPosition());
        getSeat()->notifyCreatureArrival(classToSpawn->getClassName());

        if(spawnedNames != nullptr)
            spawnedNames->push_back(newCreature->getName());
        waveNames.push_back(newCreature->getName());

        --maxCreaturesToSpawn;
        ++nbSpawned;
    }

    // H1: the wave forms its own groups of five
    getGameMap()->getCombatGroups().registerWave(waveNames);

    // The sandbox (spawnedNames given) announces its own wave, one message is enough
    if((nbSpawned > 0) && (spawnedNames == nullptr))
        warnHeroesComing();
}

void RoomPortalWave::warnHeroesComing()
{
    int64_t curTurn = getGameMap()->getTurnNumber();
    if((mLastHeroesComingTurn >= 0) &&
       (curTurn - mLastHeroesComingTurn < HEROES_COMING_COOLDOWN_TURNS))
    {
        return;
    }

    mLastHeroesComingTurn = curTurn;
    for(Seat* seat : mTargetSeats)
    {
        Player* player = seat->getPlayer();
        if((player == nullptr) || !player->getIsHuman() || player->getHasLost())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, player);
        const std::string msg = Translation::makeReference("msg.heroes.coming");
        serverNotification->mPacket << msg << EventShortNoticeType::majorGameEvent;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        getGameMap()->fireKeeperLine(player, SoundRelativeKeeperStatements::HeroesComing);
    }
}

void RoomPortalWave::spawnCreatures(const std::vector<std::pair<std::string, uint32_t>>& creatures,
    std::vector<std::string>& spawnedNames)
{
    RoomPortalWaveData roomPortalWaveData;
    roomPortalWaveData.mSpawnCreatureClassName = creatures;

    uint32_t maxCreatures = ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute();
    uint32_t numCreatures = getSeat()->getNumCreaturesFighters();
    if(numCreatures >= maxCreatures)
        return;

    spawnWave(&roomPortalWaveData, maxCreatures - numCreatures, &spawnedNames);
}

void RoomPortalWave::handleAttack()
{
    // We check if new foe has claimed a tile in our border
    if(mRangeTilesAttack > 0)
    {
        for(Tile* tile : mTilesBorder)
        {
            if(!tile->isClaimed())
                continue;

            Seat* tileSeat = tile->getSeat();
            if(tileSeat == nullptr)
            {
                OD_LOG_ERR("nullptr seat claimed tile=" + Tile::displayAsString(tile));
                continue;
            }

            if(std::find(mAttackableSeats.begin(), mAttackableSeats.end(), tileSeat) != mAttackableSeats.end())
                continue;

            if(getSeat()->isAlliedSeat(tileSeat))
                continue;

            if((mStrategy == RoomPortalWaveStrategy::fixedTeamIds) &&
               (std::find(mTargetTeams.begin(), mTargetTeams.end(), tileSeat->getTeamId()) == mTargetTeams.end()))
            {
                continue;
            }

            mAttackableSeats.push_back(tileSeat);
            // Tells the player he is going to be attacked
            if((tileSeat->getPlayer() != nullptr) &&
               tileSeat->getPlayer()->getIsHuman() &&
               !tileSeat->getPlayer()->getHasLost())
            {
                ServerNotification *serverNotification = new ServerNotification(
                    ServerNotificationType::chatServer, tileSeat->getPlayer());

                const std::string msg = Translation::makeReference("msg.heroes.crush");
                serverNotification->mPacket << msg << EventShortNoticeType::majorGameEvent;
                ODServer::getSingleton().queueServerNotification(serverNotification);
            }
        }
    }

    if(!mAttackableSeats.empty())
    {
        if(!handleSearchFoe())
            handleDigging();
    }
}

void RoomPortalWave::handleSpawnWave()
{
    // We start by checking that the spawnable wave list is up to date
    int64_t curTurn = getGameMap()->getTurnNumber();
    for(std::vector<RoomPortalWaveData*>::iterator it = mRoomPortalWaveDataSpawnable.begin(); it != mRoomPortalWaveDataSpawnable.end();)
    {
        RoomPortalWaveData* roomPortalWaveData = *it;
        if(roomPortalWaveData->mSpawnTurnMin > curTurn)
        {
            // Cannot spawn the wave anymore
            it = mRoomPortalWaveDataSpawnable.erase(it);
            mRoomPortalWaveDataNotSpawnable.push_back(roomPortalWaveData);
            continue;
        }

        if((roomPortalWaveData->mSpawnTurnMax != -1) &&
           (roomPortalWaveData->mSpawnTurnMax < curTurn))
        {
            it = mRoomPortalWaveDataSpawnable.erase(it);
            mRoomPortalWaveDataNotSpawnable.push_back(roomPortalWaveData);
            continue;
        }

        ++it;
    }

    // Now we check in the not spawnable list if a wave is available
    for(std::vector<RoomPortalWaveData*>::iterator it = mRoomPortalWaveDataNotSpawnable.begin(); it != mRoomPortalWaveDataNotSpawnable.end();)
    {
        RoomPortalWaveData* roomPortalWaveData = *it;
        if(roomPortalWaveData->mSpawnTurnMin > curTurn)
        {
            ++it;
            continue;
        }

        if((roomPortalWaveData->mSpawnTurnMax != -1) &&
           (roomPortalWaveData->mSpawnTurnMax < curTurn))
        {
            ++it;
            continue;
        }

        // The wave is spawnable
        it = mRoomPortalWaveDataNotSpawnable.erase(it);
        mRoomPortalWaveDataSpawnable.push_back(roomPortalWaveData);
    }

    if(mRoomPortalWaveDataSpawnable.empty())
        return;

    // Portal waves is not concerned about creature limit per seat. Only by the absolute limit
    uint32_t maxCreatures = ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute();
    uint32_t numCreatures = getSeat()->getNumCreaturesFighters();

    if(numCreatures >= maxCreatures)
        return;

    // Randomly choose a wave to spawn
    uint32_t index = Random::Uint(0, mRoomPortalWaveDataSpawnable.size() - 1);
    spawnWave(mRoomPortalWaveDataSpawnable[index], maxCreatures - numCreatures);
}

void RoomPortalWave::setupRoom(const std::string& name, Seat* seat, const std::vector<Tile*>& tiles)
{
    Room::setupRoom(name, seat, tiles);
    mClaimedValue = static_cast<double>(numCoveredTiles());
}

void RoomPortalWave::exportToStream(std::ostream& os) const
{
    Room::exportToStream(os);

    std::string teams;
    if(mTargetTeams.empty())
    {
        teams = "-";
    }
    else
    {
        for(int team : mTargetTeams)
        {
            if(teams.empty())
                teams = Helper::toString(team);
            else
                teams += "/" + Helper::toString(team);
        }
    }

    os << mClaimedValue << "\t" << mTurnsBetween2Waves << "\t" << mStrategy << "\t" << mRangeTilesAttack << "\t" << teams;
    // How far the portal is into waiting for its next wave. A level starts at 0, so it is
    // only written for a game that was running, which keeps level files as they were.
    if(mSpawnCountdown > 0)
        os << "\t" << mSpawnCountdown;
    os << "\n";
    os << "[Waves]" << "\n";
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataNotSpawnable)
    {
        os << "[Wave]" << "\n";
        os << "SpawnTurnMin\t" << roomPortalWaveData->mSpawnTurnMin << "\n";
        os << "SpawnTurnMax\t" << roomPortalWaveData->mSpawnTurnMax << "\n";
        os << "[Creatures]" << "\n";
        for(const std::pair<std::string, uint32_t>& p : roomPortalWaveData->mSpawnCreatureClassName)
        {
            os << p.first << "\t" << p.second << "\n";
        }
        os << "[/Creatures]" << "\n";
        os << "[/Wave]" << "\n";
    }
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataSpawnable)
    {
        os << "[Wave]" << "\n";
        os << "SpawnTurnMin\t" << roomPortalWaveData->mSpawnTurnMin << "\n";
        os << "SpawnTurnMax\t" << roomPortalWaveData->mSpawnTurnMax << "\n";
        os << "[Creatures]" << "\n";
        for(const std::pair<std::string, uint32_t>& p : roomPortalWaveData->mSpawnCreatureClassName)
        {
            os << p.first << "\t" << p.second << "\n";
        }
        os << "[/Creatures]" << "\n";
        os << "[/Wave]" << "\n";
    }
    os << "[/Waves]" << "\n";
}

bool RoomPortalWave::importFromStream(std::istream& is)
{
    if(!Room::importFromStream(is))
        return false;

    if(!(is >> mClaimedValue))
        return false;
    if(!(is >> mTurnsBetween2Waves))
        return false;
    if(!(is >> mStrategy))
        return false;
    if(!(is >> mRangeTilesAttack))
        return false;
    std::string teamsStr;
    if(!(is >> teamsStr))
        return false;
    mTargetTeams.clear();
    if(teamsStr != "-")
    {
        std::vector<std::string> teams = Helper::split(teamsStr, '/', true);
        for(const std::string& teamStr : teams)
        {
            int teamId = Helper::toInt(teamStr);
            if(teamId == 0)
            {
                OD_LOG_ERR("Cannot use team 0 as a target for portal wave=" + getName());
                continue;
            }
            mTargetTeams.push_back(teamId);
        }
    }

    std::string str;
    if(!(is >> str))
        return false;
    // A saved game carries how far the portal was into waiting for its next wave
    if(str != "[Waves]")
    {
        mSpawnCountdown = Helper::toUInt32(str);
        if(!(is >> str))
            return false;
    }
    if(str != "[Waves]")
    {
        OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
        return false;
    }
    while(true)
    {
        if(!(is >> str))
            return false;
        if(str == "[/Waves]")
            break;

        if(str != "[Wave]")
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
            return false;
        }

        RoomPortalWaveData* roomPortalWaveData = new RoomPortalWaveData;
        if(!(is >> str))
            return false;
        if(str != "SpawnTurnMin")
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
            delete roomPortalWaveData;
            return false;
        }
        if(!(is >> roomPortalWaveData->mSpawnTurnMin))
            return false;

        if(!(is >> str))
            return false;
        if(str != "SpawnTurnMax")
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
            delete roomPortalWaveData;
            return false;
        }
        if(!(is >> roomPortalWaveData->mSpawnTurnMax))
            return false;

        if(!(is >> str))
            return false;
        if(str != "[Creatures]")
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
            delete roomPortalWaveData;
            return false;
        }

        while(true)
        {
            if(!(is >> str))
                return false;
            if(str == "[/Creatures]")
                break;

            std::pair<std::string, uint32_t> p;
            p.first = str;
            if(!(is >> p.second))
                return false;

            roomPortalWaveData->mSpawnCreatureClassName.push_back(p);
        }

        if(!(is >> str))
            return false;
        if(str != "[/Wave]")
        {
            OD_LOG_ERR("RoomPortalWave=" + getName() + ", str=" + str);
            delete roomPortalWaveData;
            return false;
        }

        addRoomPortalWaveData(roomPortalWaveData);
    }

    return true;
}

void RoomPortalWave::restoreInitialEntityState()
{
    // We need to use seats with vision before calling Room::restoreInitialEntityState
    // because it will empty the list
    if(mPortalObject == nullptr)
    {
        OD_LOG_ERR("RoomPortalWave=" + getName());
        return;
    }

    Tile* tilePortalObject = mPortalObject->getPositionTile();
    if(tilePortalObject == nullptr)
    {
        OD_LOG_ERR("RoomPortalWave=" + getName() + ", mPortalObject=" + mPortalObject->getName());
        return;
    }
    TileData* tileData = mTileData[tilePortalObject];
    if(tileData == nullptr)
    {
        OD_LOG_ERR("RoomPortalWave=" + getName() + ", tile=" + Tile::displayAsString(tilePortalObject));
        return;
    }

    if(!tileData->mSeatsVision.empty())
        mPortalObject->notifySeatsWithVision(tileData->mSeatsVision);

    // If there are no covered tile, the temple object is not working
    if(numCoveredTiles() == 0)
        mPortalObject->notifyRemoveAsked();

    Room::restoreInitialEntityState();
}

//! \brief Adds a wave to the spawnable list when the current turn lies in its range (max -1 means no upper limit,
//! like in handleSpawnWave), otherwise to the not spawnable list.
void RoomPortalWave::addRoomPortalWaveData(RoomPortalWaveData* roomPortalWaveData)
{
    int64_t curTurn = getGameMap()->getTurnNumber();
    if((roomPortalWaveData->mSpawnTurnMin <= curTurn) &&
       ((roomPortalWaveData->mSpawnTurnMax == -1) || (roomPortalWaveData->mSpawnTurnMax >= curTurn)))
    {
        mRoomPortalWaveDataSpawnable.push_back(roomPortalWaveData);
    }
    else
    {
        mRoomPortalWaveDataNotSpawnable.push_back(roomPortalWaveData);
    }
}

void RoomPortalWave::exportWaveConfig(RoomPortalWaveConfig& config) const
{
    config.mTurnsBetween2Waves = mTurnsBetween2Waves;
    config.mStrategy = mStrategy;
    config.mRangeTilesAttack = mRangeTilesAttack;

    config.mTargetTeams.clear();
    for(int team : mTargetTeams)
        config.mTargetTeams.push_back(static_cast<int32_t>(team));

    // Same order as exportToStream so that the editor shows the waves the way the level
    // file lists them
    config.mWaves.clear();
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataNotSpawnable)
        config.mWaves.push_back(*roomPortalWaveData);

    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataSpawnable)
        config.mWaves.push_back(*roomPortalWaveData);
}

//! \brief Takes the waves the editor sent. Like the level loader, it drops target team 0, and it drops creature class
//! names the level file cannot hold (empty or with white space), so that the saved level can be read back.
void RoomPortalWave::importWaveConfig(const RoomPortalWaveConfig& config)
{
    mTurnsBetween2Waves = config.mTurnsBetween2Waves;
    mStrategy = config.mStrategy;
    mRangeTilesAttack = config.mRangeTilesAttack;

    mTargetTeams.clear();
    for(int32_t team : config.mTargetTeams)
    {
        if(!PortalWaveRules::isTargetTeamAllowed(team))
        {
            OD_LOG_ERR("Cannot use team 0 as a target for portal wave=" + getName());
            continue;
        }
        mTargetTeams.push_back(team);
    }

    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataSpawnable)
        delete roomPortalWaveData;

    mRoomPortalWaveDataSpawnable.clear();
    for(RoomPortalWaveData* roomPortalWaveData : mRoomPortalWaveDataNotSpawnable)
        delete roomPortalWaveData;

    mRoomPortalWaveDataNotSpawnable.clear();

    for(const RoomPortalWaveData& wave : config.mWaves)
    {
        RoomPortalWaveData* waveData = new RoomPortalWaveData(wave);
        waveData->mSpawnCreatureClassName.clear();
        for(const std::pair<std::string, uint32_t>& creature : wave.mSpawnCreatureClassName)
        {
            if(!PortalWaveRules::isStorableClassName(creature.first))
            {
                OD_LOG_ERR("Dropped a creature class name the level file cannot hold for portal wave=" + getName());
                continue;
            }
            waveData->mSpawnCreatureClassName.push_back(creature);
        }
        addRoomPortalWaveData(waveData);
    }
}

bool RoomPortalWave::handleSearchFoe()
{
    if(mPortalObject == nullptr)
    {
        OD_LOG_ERR("room=" + getName());
        return false;
    }

    Tile* tileStart = mPortalObject->getPositionTile();
    if(tileStart == nullptr)
    {
        OD_LOG_ERR("room=" + getName());
        return false;
    }

    std::vector<Creature*> creatures = getGameMap()->getCreaturesBySeat(getSeat());
    if(creatures.empty())
        return false;

    // We randomly pick a creature to test for path
    uint32_t index = Random::Uint(0, creatures.size() - 1);
    Creature* creature = creatures[index];

    std::vector<Room*> dungeonTemples = getGameMap()->getRoomsByType(RoomType::dungeonTemple);

    // First, we check if a dungeon temple is reachable by ground. If yes, we cast a call to war
    // if not, we search the closest and try to go there
    std::vector<std::pair<Tile*,Ogre::Real>> tileDungeons;
    for(Room* room : dungeonTemples)
    {
        // We check if the strategy allows us to attack the dungeon
        if(std::find(mTargetSeats.begin(), mTargetSeats.end(), room->getSeat()) == mTargetSeats.end())
            continue;

        Tile* tile = room->getCentralTile();
        if(tile == nullptr)
            continue;

        if(!getGameMap()->pathExists(creature, tileStart, tile))
            continue;

        std::vector<std::pair<Tile*, Ogre::Real>>::iterator it = tileDungeons.begin();
        Ogre::Real templeDist = Pathfinding::squaredDistanceTile(*tileStart, *tile);
        while(it != tileDungeons.end())
        {
            if(templeDist < it->second)
                break;

            ++it;
        }
        tileDungeons.insert(it, std::pair<Tile*,Ogre::Real>(tile, templeDist));
    }

    // If we cannot reach a dungeon temple. We need to dig.
    if(tileDungeons.empty())
        return false;

    // We found an accessible tile. Let's go there
    // If there is already a call to war, we don't cast another one
    for(Spell* spell : getGameMap()->getSpells())
    {
        if(spell->getSpellType() != SpellType::callToWar)
            continue;

        // There is a call to war. We do not cast another one but there is no need to dig
        return true;
    }

    // No call to war. We cast it at the closest dungeon (they are sorted in tileDungeons)
    Tile* tile = tileDungeons[0].first;
    SpellCallToWar* spell = new SpellCallToWar(getGameMap());
    spell->setSeat(getSeat());
    spell->addToGameMap();
    Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(tile->getX()),
                                static_cast<Ogre::Real>(tile->getY()),
                                static_cast<Ogre::Real>(0.0));
    spell->createMesh();
    spell->setPosition(spawnPosition);
    return true;
}

bool RoomPortalWave::handleDigging()
{
    // No need to try digging if no worker
    Creature* creature = getGameMap()->getWorkerForPathFinding(getSeat());
    if(creature == nullptr)
        return false;

    if(mPortalObject == nullptr)
    {
        OD_LOG_ERR("room=" + getName());
        return false;
    }

    Tile* tileStart = mPortalObject->getPositionTile();
    if(tileStart == nullptr)
    {
        OD_LOG_ERR("room=" + getName());
        return false;
    }

    // We check that the dungeon is still alive.
    if(mTargetDungeon != nullptr)
    {
        if(mTargetDungeon->numCoveredTiles() == 0)
        {
            mTargetDungeon->removeGameEntityListener(this);
            mTargetDungeon = nullptr;
        }
    }

    // We check if our current path is valid
    bool isPathValid = true;
    std::vector<Tile*> tilesToMark;
    uint32_t nbTilesToDig = 0;
    for(Tile* tile : mMarkedTilesToEnemy)
    {
        if(creature->canGoThroughTile(tile))
            continue;

        if(tile->getMarkedForDigging(getSeat()->getPlayer()))
        {
            ++nbTilesToDig;
            continue;
        }

        if(tile->isDiggable(getSeat()))
        {
            ++nbTilesToDig;
            tilesToMark.push_back(tile);
            continue;
        }

        // We hit a non diggable tile. we need to find another way
        isPathValid = false;
        break;
    }

    if(isPathValid &&
       (nbTilesToDig > 0) &&
       (mTargetDungeon != nullptr))
    {
        // The currently marked tile path is valid. No need to change
        // we check if we already killed the given dungeon. If no, nothing to do. If yes, we go somewhere else
        getSeat()->getPlayer()->markTilesForDigging(true, tilesToMark, false);
        return true;
    }

    // We sort the dungeon temples by distance. We will try to reach the closest accessible one
    std::vector<std::pair<Room*,Ogre::Real>> tileDungeons;
    std::vector<Room*> dungeonTemples = getGameMap()->getRoomsByType(RoomType::dungeonTemple);
    for(Room* room : dungeonTemples)
    {
        // We check if the strategy allows us to attack the dungeon
        if(std::find(mTargetSeats.begin(), mTargetSeats.end(), room->getSeat()) == mTargetSeats.end())
            continue;

        Tile* tile = room->getCentralTile();
        if(tile == nullptr)
            continue;

        std::vector<std::pair<Room*, Ogre::Real>>::iterator it = tileDungeons.begin();
        Ogre::Real templeDist = Pathfinding::squaredDistanceTile(*tileStart, *tile);
        while(it != tileDungeons.end())
        {
            if(templeDist < it->second)
                break;

            ++it;
        }
        tileDungeons.insert(it, std::pair<Room*,Ogre::Real>(room, templeDist));
    }

    if(tileDungeons.empty())
    {
        // No reachable enemy dungeon
        return false;
    }

    bool isWayFound = false;
    tilesToMark.clear();
    for(std::pair<Room*,Ogre::Real>& p : tileDungeons)
    {
        mMarkedTilesToEnemy.clear();
        Tile* tileDungeon = p.first->getCentralTile();
        if(tileDungeon == nullptr)
            continue;

        if(!findBestDiggablePath(tileStart, tileDungeon, creature, mMarkedTilesToEnemy) &&
           mMarkedTilesToEnemy.empty())
        {
            continue;
        }

        if(mTargetDungeon != nullptr)
            mTargetDungeon->removeGameEntityListener(this);

        mTargetDungeon = p.first;
        mTargetDungeon->addGameEntityListener(this);
        OD_LOG_INF("PortalWave=" + getName()+ " wants to attack dungeon=" + mTargetDungeon->getName());
        isWayFound = true;
        for(Tile* tile : mMarkedTilesToEnemy)
            tilesToMark.push_back(tile);

        break;
    }

    if(!isWayFound)
        return false;

    getSeat()->getPlayer()->markTilesForDigging(true, tilesToMark, false);

    return true;
}

bool RoomPortalWave::findBestDiggablePath(Tile* tileStart, Tile* tileDest, Creature* creature, std::vector<Tile*>& tiles)
{
    if(!creature->canGoThroughTile(tileStart) &&
       !tileStart->isDiggable(creature->getSeat()))
    {
        return false;
    }

    // The way is searched by the pathfinding allowed through diggable tiles, as the keeper
    // AI does when it digs towards gold. The wall following search this replaces did not
    // always end: around some layouts of rock, water and claimed walls it went round the
    // same tiles forever, growing its list of tiles to dig until the game ran out of
    // memory, while every creature in the game stood still waiting for the turn to end.
    std::list<Tile*> path = getGameMap()->path(tileStart, tileDest, creature, creature->getSeat(), true);
    if(path.empty())
        return false;

    for(Tile* tile : path)
    {
        // Tiles the creature can walk on do not need to be dug
        if(creature->canGoThroughTile(tile))
            continue;

        if(!tile->isDiggable(creature->getSeat()))
        {
            OD_LOG_ERR("room=" + getName() + ", tile=" + Tile::displayAsString(tile));
            tiles.clear();
            return false;
        }

        tiles.push_back(tile);
    }

    return true;
}

void RoomPortalWave::handleFirstUpkeep()
{
    // We check the dungeons is in range
    Tile* myTile = getCentralTile();
    if(myTile == nullptr)
    {
        OD_LOG_ERR("nullptr tile room=" + getName());
        return;
    }

    if(mRangeTilesAttack <= 0)
    {
        // We take all dungeons
        std::vector<Room*> dungeonTemples = getGameMap()->getRoomsByType(RoomType::dungeonTemple);
        for(Room* room : dungeonTemples)
        {
            Seat* roomSeat = room->getSeat();
            if(roomSeat->isAlliedSeat(getSeat()))
                continue;

            if((mStrategy == RoomPortalWaveStrategy::fixedTeamIds) &&
               (std::find(mTargetTeams.begin(), mTargetTeams.end(), roomSeat->getTeamId()) == mTargetTeams.end()))
            {
                continue;
            }

            if(std::find(mAttackableSeats.begin(), mAttackableSeats.end(), roomSeat) == mAttackableSeats.end())
            {
                mAttackableSeats.push_back(roomSeat);
            }
        }
        return;
    }

    double squaredRange = static_cast<double>(mRangeTilesAttack) * static_cast<double>(mRangeTilesAttack);
    std::vector<Room*> dungeonTemples = getGameMap()->getRoomsByType(RoomType::dungeonTemple);
    for(Room* room : dungeonTemples)
    {
        Seat* roomSeat = room->getSeat();
        if(roomSeat->isAlliedSeat(getSeat()))
            continue;

        if((mStrategy == RoomPortalWaveStrategy::fixedTeamIds) &&
           (std::find(mTargetTeams.begin(), mTargetTeams.end(), roomSeat->getTeamId()) == mTargetTeams.end()))
        {
            continue;
        }

        Tile* centralTile = room->getCentralTile();
        double dist = Pathfinding::squaredDistanceTile(*centralTile, *myTile);
        if(dist > squaredRange)
            continue;

        if(std::find(mAttackableSeats.begin(), mAttackableSeats.end(), roomSeat) == mAttackableSeats.end())
        {
            mAttackableSeats.push_back(roomSeat);
        }
    }

    // We only keep the tiles on the border. That means that if a player starts with claimed
    // tiles in range of the portal (but not its dungeon heart), it will not get attacked until
    // he starts claiming tiles on the portal's border. That is acceptable and will avoid to
    // check all the tiles in range to focus on the border only (which will cover 99% of the
    // real cases).
    int32_t index = 0;
    while(true)
    {
        int32_t x = index;
        double yDouble = std::sqrt(squaredRange - static_cast<double>(x * x));
        int32_t y = Helper::round(yDouble);
        // If x > y, we should have read all tiles
        if(x > y)
            break;

        Tile* tile;
        // Tile north-west
        tile = getGameMap()->getTile(myTile->getX() + x, myTile->getY() + y);
        if(tile != nullptr)
            mTilesBorder.push_back(tile);
        // Tile north-east
        tile = getGameMap()->getTile(myTile->getX() - x, myTile->getY() + y);
        if((x != 0) && (tile != nullptr))
            mTilesBorder.push_back(tile);
        // Tile south-west
        tile = getGameMap()->getTile(myTile->getX() + x, myTile->getY() - y);
        if(tile != nullptr)
            mTilesBorder.push_back(tile);
        // Tile south-east
        tile = getGameMap()->getTile(myTile->getX() - x, myTile->getY() - y);
        if((x != 0) && (tile != nullptr))
            mTilesBorder.push_back(tile);
        // Tile east-north
        tile = getGameMap()->getTile(myTile->getX() - y, myTile->getY() + x);
        if((x != y) && (tile != nullptr))
            mTilesBorder.push_back(tile);
        // Tile east-south
        tile = getGameMap()->getTile(myTile->getX() - y, myTile->getY() - x);
        if((x != 0) && (x != y) && (tile != nullptr))
            mTilesBorder.push_back(tile);
        // Tile west-north
        tile = getGameMap()->getTile(myTile->getX() + y, myTile->getY() + x);
        if((x != y) && (tile != nullptr))
            mTilesBorder.push_back(tile);
        // Tile west-south
        tile = getGameMap()->getTile(myTile->getX() + y, myTile->getY() - x);
        if((x != 0) && (x != y) && (tile != nullptr))
            mTilesBorder.push_back(tile);

        ++index;
    }
}

bool RoomPortalWave::notifyRemovedFromGameMap(GameEntity* entity)
{
    if(entity->getObjectType() == GameEntityType::room)
    {
        Room* room = static_cast<Room*>(entity);
        if(mTargetDungeon == room)
            mTargetDungeon = nullptr;

        return false;
    }

    return true;
}

ODPacket& operator<<(ODPacket& os, const RoomPortalWaveConfig& config)
{
    int32_t strategy = static_cast<int32_t>(config.mStrategy);
    os << config.mTurnsBetween2Waves << strategy << config.mRangeTilesAttack;

    uint32_t nb = static_cast<uint32_t>(config.mTargetTeams.size());
    os << nb;
    for(int32_t team : config.mTargetTeams)
        os << team;

    nb = static_cast<uint32_t>(config.mWaves.size());
    os << nb;
    for(const RoomPortalWaveData& wave : config.mWaves)
    {
        os << wave.mSpawnTurnMin << wave.mSpawnTurnMax;
        uint32_t nbCreatures = static_cast<uint32_t>(wave.mSpawnCreatureClassName.size());
        os << nbCreatures;
        for(const std::pair<std::string, uint32_t>& p : wave.mSpawnCreatureClassName)
            os << p.first << p.second;
    }

    return os;
}

//! \brief Reads a wave portal configuration. The editor client sends it, so an unknown strategy or a count above
//! the limits of ServerGuards marks the packet as failed, and the reading stops at the first failed read.
ODPacket& operator>>(ODPacket& is, RoomPortalWaveConfig& config)
{
    int32_t strategy = 0;
    is >> config.mTurnsBetween2Waves >> strategy >> config.mRangeTilesAttack;
    if(!is)
        return is;
    if((strategy < 0) || (strategy > static_cast<int32_t>(RoomPortalWaveStrategy::fixedTeamIds)))
    {
        is.markInvalid();
        return is;
    }
    config.mStrategy = static_cast<RoomPortalWaveStrategy>(strategy);

    uint32_t nb = 0;
    is >> nb;
    if(!is || !ServerGuards::isCountAllowed(nb, ServerGuards::MAX_PORTAL_TARGET_TEAMS))
    {
        is.markInvalid();
        return is;
    }
    config.mTargetTeams.clear();
    while(nb > 0)
    {
        --nb;
        int32_t team;
        if(!(is >> team))
            return is;
        config.mTargetTeams.push_back(team);
    }

    is >> nb;
    if(!is || !ServerGuards::isCountAllowed(nb, ServerGuards::MAX_PORTAL_WAVES))
    {
        is.markInvalid();
        return is;
    }
    config.mWaves.clear();
    while(nb > 0)
    {
        --nb;
        RoomPortalWaveData wave;
        is >> wave.mSpawnTurnMin >> wave.mSpawnTurnMax;
        uint32_t nbCreatures = 0;
        is >> nbCreatures;
        if(!is || !ServerGuards::isCountAllowed(nbCreatures, ServerGuards::MAX_PORTAL_WAVE_CREATURES))
        {
            is.markInvalid();
            return is;
        }
        while(nbCreatures > 0)
        {
            --nbCreatures;
            std::pair<std::string, uint32_t> p;
            if(!(is >> p.first >> p.second))
                return is;
            wave.mSpawnCreatureClassName.push_back(p);
        }
        config.mWaves.push_back(wave);
    }

    return is;
}

std::ostream& operator<<(std::ostream& os, const RoomPortalWaveStrategy& type)
{
    os << static_cast<int32_t>(type);
    return os;
}

std::istream& operator>>(std::istream& is, RoomPortalWaveStrategy& type)
{
    int32_t tmp;
    OD_ASSERT_TRUE(is >> tmp);
    type = static_cast<RoomPortalWaveStrategy>(tmp);
    return is;
}
