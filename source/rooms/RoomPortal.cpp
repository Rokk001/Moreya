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

#include "rooms/RoomPortal.h"
#include "game/CampaignLevelRules.h"

#include "entities/BuildingObject.h"
#include "entities/Creature.h"
#include "game/ItemDrops.h"
#include "entities/CreatureDefinition.h"
#include "entities/PersistentObject.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "ODApplication.h"
#include "rooms/RoomManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

//! \brief Seconds before a taken over portal spawns its first creature when the room config has no PortalFirstSpawnSeconds
static const double DEFAULT_PORTAL_FIRST_SPAWN_SECONDS = 187.72607879924954;

//! \brief The turns of a portal cooldown bound after the research Beer of the tavern: the bound of the room config
//! times the factor of the research level of the seat (both bounds get the same factor).
//! \param seat The seat that owns the portal.
//! \param key The room config key of the bound, PortalCooldownSpawnMin or PortalCooldownSpawnMax.
//! \return The bound in turns, with its fraction.
static double getResearchedCooldown(const Seat* seat, const std::string& key)
{
    const double base = ConfigManager::getSingleton().getRoomConfigDouble(key);
    return SkillManager::getResearchValue(seat, SkillType::tavernBeer, base, ResearchEffect::PortalCooldown);
}

const std::string RoomPortalName = "Portal";
const std::string RoomPortalNameKey = "room.portal.name";
const RoomType RoomPortal::mRoomType = RoomType::portal;
const TileVisual RoomPortal::mRoomVisual= TileVisual::portalRoom;



namespace
{
class RoomPortalFactory : public RoomFactory
{
    RoomType getRoomType() const override
    { return RoomPortal::mRoomType; }

    TileVisual getVisualType() const override
    { return RoomPortal::mRoomVisual; }
    
    const std::string& getName() const override
    { return RoomPortalName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomPortalNameKey); }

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
        return checkBuildRoomDefaultEditor(gameMap, RoomPortal::mRoomType, inputManager, inputCommand);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomPortal* room = new RoomPortal(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomPortal(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomPortal* room = new RoomPortal(gameMap);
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
static RoomRegister reg(new RoomPortalFactory);
}

RoomPortal::RoomPortal(GameMap* gameMap) :
        Room(gameMap),
        mSpawnCreatureCountdown(0),
        mPortalObject(nullptr)
{
   setMeshName("");
}

//! \brief The places of the portal follow the research Portal of its owner; level 0 counts as level 1.
uint32_t RoomPortal::getNbCreatureMaxIncrease() const
{
    const uint32_t level = (getSeat() == nullptr) ? 0 : getSeat()->getSkillLevel(SkillType::roomPortal);
    return CampaignLevelRules::portalPlaces(level, ConfigManager::getSingleton().getCreaturesPerPortal());
}

//! \brief Merges another portal into this one; the places follow the research of the owner, so nothing is carried
//! over.
void RoomPortal::absorbRoom(Room *r)
{
    if(r->getType() != getType())
    {
        OD_LOG_ERR("Trying to merge incompatible rooms: " + getName() + ", type=" + RoomManager::getRoomNameFromRoomType(getType()) + ", with " + r->getName() + ", type=" + RoomManager::getRoomNameFromRoomType(r->getType()));
        return;
    }
    // The places of the merged portal follow the research Portal of the owner (getNbCreatureMaxIncrease), so the
    // number of creatures increased by this portal is no longer kept here

    Room::absorbRoom(r);
}

//! \brief The portal changes seat as it is: the new owner gets its places (and level 1 of the research Portal with its
//! first portal), the old owner loses them.
void RoomPortal::changeOwner(Seat* seat)
{
    // The portal stays the same object: it keeps its tiles, its mesh and the creatures
    // it adds to the limit of whoever holds it. Taking it over starts it again for the
    // new owner, who waits for the first creature the way a portal that has just been
    // claimed makes everyone wait, while the old owner loses what it produced and its
    // share of the creature limit with the portal. Its portal creatures stay; the old
    // owner's portals only bring no new ones while they fill the places left. A keeper
    // that conquers its first portal gets level 1 of the research Portal with it.
    Seat* oldSeat = getSeat();
    mClaimHealth = 1.0;
    setSeat(seat);

    for(Tile* tile : mCoveredTiles)
        tile->claimTile(seat);

    if(getGameMap()->isServerGameMap())
        getGameMap()->grantPortalResearchLevelOne(seat);

    mSpawnCreatureCountdown =
        ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("PortalFirstSpawnSeconds", DEFAULT_PORTAL_FIRST_SPAWN_SECONDS)
        * ODApplication::turnsPerSecond;

    if((oldSeat != nullptr) && !oldSeat->isAlliedSeat(seat))
        seat->getStatistics().mRoomsCaptured++;

    notifyOwnerChanged(oldSeat, seat);
    fireTakeoverEvent(oldSeat, seat, mCoveredTiles);
}

void RoomPortal::updateActiveSpots(GameMap* gameMap)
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

void RoomPortal::updatePortalPosition()
{
    // Delete all previous rooms meshes and recreate a central one.
    removeAllBuildingObjects();
    mPortalObject = nullptr;

    Tile* centralTile = getCentralTile();
    if (centralTile == nullptr)
        return;

    mPortalObject = new PersistentObject(getGameMap(), *this, "PortalObject",
        centralTile, 0.0, false, 1.0f, "Idle", true);
    addBuildingObject(centralTile, mPortalObject);
}

void RoomPortal::destroyMeshLocal(NodeType nt)
{
    Room::destroyMeshLocal();
    mPortalObject = nullptr;
}

//! \brief Lets the portal bring a fighter now and then while the portal creatures of the seat are below its portal
//! limit, all its fighters are below the absolute limit (the portal rule) and the level script has not switched the
//! portals off.
void RoomPortal::doUpkeep()
{
    // Call the super class Room::doUpkeep() function to do any generic upkeep common to all rooms.
    Room::doUpkeep();

    // Other keepers who see the portal learn that the owner is rich (dust over the portal)
    announceKeeperWealth(getCentralTile());

    if(mSpawnCreatureCountdown > 0.0)
    {
        mSpawnCreatureCountdown -= 1.0;
        return;
    }
    mSpawnCreatureCountdown += Random::Double(getResearchedCooldown(getSeat(), "PortalCooldownSpawnMin"),
        getResearchedCooldown(getSeat(), "PortalCooldownSpawnMax"));

    if (mCoveredTiles.empty())
        return;

    // Rogue seat cannot spawn creatures through normal portal (they won't spawn
    // anyway since there is no spawning list for rogue seat but no need to compute
    // everything in this case)
    if(getSeat()->isRogueSeat())
        return;

    // A level script can switch the portals of a seat off
    if(getGameMap()->getLevelScript().isPortalOff(getSeat()->getId()))
        return;

    if(getSeat()->getPlayer() == nullptr)
        return;

    if(getSeat()->getPlayer()->getHasLost())
        return;

    // Randomly choose to spawn a creature.
    const uint32_t portalLimit = static_cast<uint32_t>(std::max(0, getSeat()->getNumCreaturesFightersMax()));
    // Count how many creatures are controlled by this seat: those that came through its portals and all fighters
    const uint32_t portalCreatures = static_cast<uint32_t>(std::max(0, getSeat()->getNumCreaturesPortal()));
    const uint32_t numCreatures = static_cast<uint32_t>(std::max(0, getSeat()->getNumCreaturesFighters()));
    // The portal rule stops the portal: the portal creatures fill the places of the own portals (with Dominion), all
    // fighters (those that joined in another way included) reach the absolute limit; workers are not counted
    if(!CampaignLevelRules::portalMaySpawn(portalCreatures, portalLimit, numCreatures,
        ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute()))
        return;

    spawnCreature();
}

//! \brief Spawns an eligible fighter, marks it as a portal creature of its keeper and announces its first actual class
//! arrival.
void RoomPortal::spawnCreature()
{
    // We check if a creature can spawn
    const CreatureDefinition* classToSpawn = getSeat()->getNextFighterClassToSpawn(*getGameMap(), ConfigManager::getSingleton());
    if (classToSpawn == nullptr)
        return;

    Tile* centralTile = getCentralTile();
    if (centralTile == nullptr)
        return;

    if (mPortalObject != nullptr)
        mPortalObject->setAnimationState("Triggered", false);

    Ogre::Real xPos = static_cast<Ogre::Real>(centralTile->getX());
    Ogre::Real yPos = static_cast<Ogre::Real>(centralTile->getY());

    // Create a new creature and copy over the class-based creature parameters.
    Creature* newCreature = new Creature(getGameMap(), classToSpawn, getSeat(), Ogre::Vector3(xPos, yPos, 0.0f));
    // It came through a portal of its keeper: it takes one of the portal places of that keeper
    newCreature->setPortalSeatId(getSeat()->getId());

    OD_LOG_INF("RoomPortal name=" + getName()
        + " spawns a creature class=" + classToSpawn->getClassName()
        + ", name=" + newCreature->getName() + ", seatId=" + Helper::toString(getSeat()->getId()));

    newCreature->addToGameMap();
    ItemDrops::outfit(*newCreature, "portal");
    newCreature->createMesh();
    newCreature->setPosition(newCreature->getPosition());
    newCreature->fireArrivalEvent();
    getSeat()->notifyCreatureArrival(classToSpawn->getClassName());
    ++getSeat()->getStatistics().mCreaturesEntered;
}

//! \brief Sets the room up; its places follow the research Portal of its owner.
void RoomPortal::setupRoom(const std::string& name, Seat* seat, const std::vector<Tile*>& tiles)
{
    Room::setupRoom(name, seat, tiles);
    // The places of the portal follow the research Portal of its owner (getNbCreatureMaxIncrease)
}

//! \brief Saves the portal health, capacity and spawn countdown.
void RoomPortal::exportToStream(std::ostream& os) const
{
    Room::exportToStream(os);

    // The health is written as a number of tiles, as it always was
    // The places follow the research of the owner; they are written for the layout of the line and not read back
    os << (mClaimHealth * static_cast<double>(numCoveredTiles())) << "\t" << getNbCreatureMaxIncrease();
    const std::streamsize precision = os.precision();
    const std::ios::fmtflags flags = os.flags();
    os << "\tSpawnCountdown " << std::defaultfloat << std::setprecision(std::numeric_limits<double>::max_digits10) << mSpawnCreatureCountdown;
    os.flags(flags);
    os.precision(precision);
    os << "\n";
}

//! \brief Loads portal data and restores the optional spawn countdown from current saves.
bool RoomPortal::importFromStream(std::istream& is)
{
    if(!Room::importFromStream(is))
        return false;

    double claimedValue;
    if(!(is >> claimedValue))
        return false;
    // The places of older files are read and dropped: they follow the research Portal of the owner now
    uint32_t savedPlaces = 0;
    if(!(is >> savedPlaces))
        return false;

    std::string remainder;
    std::getline(is, remainder);
    std::istringstream extra(remainder);
    std::string marker;
    mSpawnCreatureCountdown = 0.0;
    if(extra >> marker)
    {
        std::string unexpected;
        if(marker != "SpawnCountdown" || !(extra >> mSpawnCreatureCountdown) || (extra >> unexpected))
            return false;
    }

    if(numCoveredTiles() > 0)
        mClaimHealth = std::min(1.0, std::max(0.0, claimedValue / static_cast<double>(numCoveredTiles())));

    return true;
}

//! \brief An own creature dropped into its portal is sacked: it leaves the dungeon.
//! \param creature The creature that was dropped on the portal
void RoomPortal::creatureDropped(Creature& creature)
{
    // Only the owner can send away its creatures. Workers are never dropped here
    if(creature.getSeat() != getSeat())
        return;

    creature.leaveDungeon();
}

void RoomPortal::restoreInitialEntityState()
{
    // We need to use seats with vision before calling Room::restoreInitialEntityState
    // because it will empty the list
    if(mPortalObject == nullptr)
    {
        OD_LOG_ERR("roomPortal=" + getName());
        return;
    }

    Tile* tilePortalObject = mPortalObject->getPositionTile();
    if(tilePortalObject == nullptr)
    {
        OD_LOG_ERR("roomPortal=" + getName() + ", mPortalObject=" + mPortalObject->getName());
        return;
    }
    TileData* tileData = mTileData[tilePortalObject];
    if(tileData == nullptr)
    {
        OD_LOG_ERR("roomPortal=" + getName() + ", tile=" + Tile::displayAsString(tilePortalObject));
        return;
    }

    // We want all players to know where the portal is
    mPortalObject->notifySeatsWithVision(getGameMap()->getSeats());

    // If there are no covered tile, the temple object is not working
    if(numCoveredTiles() == 0)
        mPortalObject->notifyRemoveAsked();

    // We want all players to know where portals are. Since portal tiles
    // cannot be destroyed, we can safely notify all the tiles at game
    // start since it won't change between saved games
    std::vector<Tile*> tilesToNotify = getCoveredTiles();
    for(Seat* seat : getGameMap()->getSeats())
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        uint32_t nbTiles = tilesToNotify.size();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::refreshTiles, seat->getPlayer());
        serverNotification->mPacket << nbTiles;
        serverNotification->mPacket << getGameMap()->getNodeType();  
        
        for(Tile* tile : tilesToNotify)
        {
            getGameMap()->tileToPacket(serverNotification->mPacket, tile);
            seat->updateTileStateForSeat(tile, true);
            tile->exportToPacketForUpdate(serverNotification->mPacket, seat, true);
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }

    Room::restoreInitialEntityState();
}
