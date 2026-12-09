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

#include "traps/Trap.h"

#include "entities/BuildingObject.h"
#include "entities/CraftedTrap.h"
#include "entities/Creature.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "entities/TrapEntity.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "modes/InputCommand.h"
#include "modes/InputManager.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "traps/TrapManager.h"
#include "traps/TrapType.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "sound/SoundEvents.h"

#include <algorithm>
#include <iomanip>
#include <istream>
#include <limits>
#include <ostream>

//! \brief Value of TrapReloadByWorkers when the trap config has no entry (1.0 means workers reload traps)
static const double DEFAULT_RELOAD_BY_WORKERS = 1.0;
//! \brief Reload price of a trap type without an own entry when the trap config has no TrapReloadCostDefault
static const double DEFAULT_RELOAD_COST = 150.0;

void TrapTileData::fireSeatsSawTriggering()
{
    if(mTrapEntity == nullptr)
        return;

    for(Seat* seat : mSeatsVision)
        mTrapEntity->seatSawTriggering(seat);
}

void TrapTileData::seatSawTriggering(Seat* seat)
{
    if(std::find(mSeatsVision.begin(), mSeatsVision.end(), seat) != mSeatsVision.end())
        return;

    mSeatsVision.push_back(seat);
    if(mTrapEntity == nullptr)
        return;

    mTrapEntity->seatSawTriggering(seat);
}

void TrapTileData::seatsSawTriggering(const std::vector<Seat*>& seats)
{
    for(Seat* seat : seats)
        seatSawTriggering(seat);
}

Trap::Trap(GameMap* gameMap) :
    Building(gameMap),
    mNbShootsBeforeDeactivation(0),
    mReloadTime(0),
    mMinDamage(0.0),
    mMaxDamage(0.0),
    mForcedTrigger(false)
{
}

GameEntityType Trap::getObjectType() const
{
    return GameEntityType::trap;
}

void Trap::addToGameMap(GameMap* gameMap)
{
    if(gameMap == nullptr)
        gameMap = getGameMap();
    gameMap->addTrap(this);
    gameMap->addActiveObject(this);
}

void Trap::removeFromGameMap(GameMap* gameMap)
{
    if(gameMap == nullptr)
        gameMap = getGameMap();

    fireEntityRemoveFromGameMap();
    setIsOnMap(false);
    gameMap->removeTrap(this);
    for(Seat* seat : gameMap->getSeats())
    {
        for(Tile* tile : mCoveredTiles)
            seat->notifyBuildingRemovedFromGameMap(this, tile);
        for(Tile* tile : mCoveredTilesDestroyed)
            seat->notifyBuildingRemovedFromGameMap(this, tile);
    }

    removeAllBuildingObjects(gameMap);
    gameMap->removeActiveObject(this);
}

void Trap::doUpkeep()
{
    Building::doUpkeep();

    // We remove trap entities if we can
    for(std::vector<BuildingObject*>::iterator it = mTrapEntitiesWaitingRemove.begin(); it != mTrapEntitiesWaitingRemove.end();)
    {
        BuildingObject* trapEntity = *it;
        if(!trapEntity->notifyRemoveAsked())
        {
            ++it;
            continue;
        }

        removeBuildingObject(trapEntity);
        it = mTrapEntitiesWaitingRemove.erase(it);
    }

    if (numCoveredTiles() <= 0)
        return;

    for(Tile* tile : mCoveredTiles)
    {
        // If the trap is deactivated, it cannot shoot
        TrapTileData* trapTileData = static_cast<TrapTileData*>(mTileData[tile]);
        if (!trapTileData->isActivated())
            continue;

        bool wasReloading = (trapTileData->getReloadTime() > 0);
        if(trapTileData->decreaseReloadTime())
            continue;

        // Tell the clients only when the reload ends, not on every turn
        if(wasReloading && !isDoor())
            fireTrapEffect(TrapEffectKind::ready, tile, 1.0);

        fireTile(tile, trapTileData);
    }
}

//! \brief Fires the trap on the tile and starts the reload; the part of the last reload period that was used up is kept.
//! A trap that used up its last shot is heard running dry, a secret door that new keepers discover is heard opening up.
//! Every shot of a trap (not a door) is counted for the level script.
bool Trap::fireTile(Tile* tile, TrapTileData* trapTileData)
{
    // A trap fizzles if its owner cannot pay the mana needed to fire
    double manaToFire = getSeat()->isTrapManaFree() ? 0.0 : getManaToFire();
    if((manaToFire > 0.0) && (getSeat()->getMana() < manaToFire))
        return false;

    if(!shoot(tile))
        return false;

    if(manaToFire > 0.0)
        getSeat()->takeMana(manaToFire);

    // Doors report their own effects (a runed door only when it really fires)
    if(!isDoor())
        fireTrapEffect(TrapEffectKind::fired, tile, 1.0);

    ++getSeat()->getStatistics().mTrapsFired;
    // The level script counts the shots of the traps of a seat (condition trapfired; 0 for the traps of no keeper)
    if(!isDoor())
        getGameMap()->getLevelScript().recordSeatEvent(getSeat()->getId(), "trapfired");
    // A new period adds its time on top of the part of the last period that was already used up (zero or less)
    const double reloadTime = getResearchedReloadTime();
    trapTileData->setReloadTime(std::min(0.0, trapTileData->getReloadTime()) + reloadTime);
    if((reloadTime > 0.0) && !isDoor())
        fireTrapEffect(TrapEffectKind::reloading, tile, 1.0);
    if(!trapTileData->decreaseShoot())
    {
        // All shots used up: only a new load (crafted trap or a worker) arms the tile again
        trapTileData->setExhausted(true);
        deactivate(tile);
        if(!isDoor())
            fireTrapSound(*tile, "Trap/Exhausted");
    }

    const std::vector<Seat*>& seats = tile->getSeatsWithVision();
    const size_t nbSeatsBefore = trapTileData->mSeatsVision.size();
    trapTileData->seatsSawTriggering(seats);
    // A secret door that new keepers see is revealed with a sound
    if((getType() == TrapType::doorSecret) && (trapTileData->mSeatsVision.size() > nbSeatsBefore))
        SoundEvents::fireAtTile(*tile, "Doors/Secret/Reveal");

    for(Seat* seat : trapTileData->mSeatsVision)
        seat->setVisibleBuildingOnTile(this, tile);

    return true;
}

void Trap::fireTrapEffect(TrapEffectKind kind, Tile* tile, double fraction)
{
    if(tile == nullptr)
        return;

    const std::string& typeName = TrapManager::getTrapNameFromTrapType(getType());
    for(Seat* seat : tile->getSeatsWithVision())
    {
        if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* notification = new ServerNotification(
            ServerNotificationType::trapEffect, seat->getPlayer());
        notification->mPacket << static_cast<int32_t>(kind) << tile->getX() << tile->getY()
            << typeName << static_cast<float>(fraction);
        ODServer::getSingleton().queueServerNotification(notification);
    }
}

bool Trap::forceTrigger(Tile* tile)
{
    std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return false;

    // Only armed traps that are not reloading can be set off
    TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    if(!trapTileData->isActivated() || (trapTileData->getReloadTime() > 0))
        return false;

    mForcedTrigger = true;
    bool fired = fireTile(tile, trapTileData);
    mForcedTrigger = false;
    return fired;
}

double Trap::getManaToFire() const
{
    switch(getType())
    {
        case TrapType::cannon:
            return ConfigManager::getSingleton().getTrapConfigDouble("CannonManaToFire");
        case TrapType::fear:
            return ConfigManager::getSingleton().getTrapConfigDouble("FearManaToFire");
        case TrapType::lightning:
            return ConfigManager::getSingleton().getTrapConfigDouble("LightningManaToFire");
        case TrapType::fireburst:
            return ConfigManager::getSingleton().getTrapConfigDouble("FireburstManaToFire");
        default:
            return 0.0;
    }
}

double Trap::getManaUpkeepPerSecond() const
{
    const char* key = nullptr;
    switch(getType())
    {
        case TrapType::cannon:
            key = "CannonManaUpkeepPerSecond";
            break;
        case TrapType::spike:
            key = "SpikeManaUpkeepPerSecond";
            break;
        case TrapType::boulder:
            key = "BoulderManaUpkeepPerSecond";
            break;
        case TrapType::alarm:
            key = "AlarmManaUpkeepPerSecond";
            break;
        case TrapType::fear:
            key = "FearManaUpkeepPerSecond";
            break;
        case TrapType::gas:
            key = "GasManaUpkeepPerSecond";
            break;
        case TrapType::lightning:
            key = "LightningManaUpkeepPerSecond";
            break;
        case TrapType::fireburst:
            key = "FireburstManaUpkeepPerSecond";
            break;
        case TrapType::trigger:
            key = "TriggerManaUpkeepPerSecond";
            break;
        case TrapType::freeze:
            key = "FreezeManaUpkeepPerSecond";
            break;
        default:
            return 0.0;
    }
    return ConfigManager::getSingleton().getTrapConfigDouble(key);
}

uint32_t Trap::getNbActivatedTiles() const
{
    uint32_t nbActivated = 0;
    for(Tile* tile : mCoveredTiles)
    {
        if(isActivated(tile))
            ++nbActivated;
    }
    return nbActivated;
}

//! \brief The configured damage range of one hit on a tile of this trap; false when the tile is not one of its tiles.
bool Trap::getTileDamageRange(Tile* tile, double& minDamage, double& maxDamage) const
{
    if(mTileData.find(tile) == mTileData.end())
        return false;

    minDamage = mMinDamage;
    maxDamage = mMaxDamage;
    return true;
}

//! \brief Returns whether a tile of this trap has used up its shots.
bool Trap::isTileExhausted(Tile* tile) const
{
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    return it != mTileData.end() && static_cast<const TrapTileData*>(it->second)->isExhausted();
}

//! \brief The shots an armed tile of this trap has left; 0 for a tile that is not armed, exhausted or not one of its tiles.
int32_t Trap::getTileShotsLeft(Tile* tile) const
{
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return 0;

    const TrapTileData* trapTileData = static_cast<const TrapTileData*>(it->second);
    if(!trapTileData->isActivated() || trapTileData->isExhausted())
        return 0;

    return std::max(0, trapTileData->getNbShootsBeforeDeactivation());
}

int32_t Trap::getNbNeededCraftedTrap() const
{
    int32_t nbNeededCraftedTrap = 0;
    for(Tile* tile : mCoveredTiles)
    {
        std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
        if(it == mTileData.end())
            continue;

        TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
        if (trapTileData->isActivated())
            continue;

        if(trapTileData->getCarriedCraftedTrap() != nullptr)
            continue;

        ++nbNeededCraftedTrap;
    }

    return nbNeededCraftedTrap;
}

//! \brief Removes the tile from the trap; a trap tile that is destroyed (no health left) is heard breaking apart (a door
//! has its own wrecked sound).
bool Trap::removeCoveredTile(Tile* t)
{
    const bool destroyed = !isDoor() && getIsOnServerMap() && (getHP(t) <= 0.0);
    if(!Building::removeCoveredTile(t))
        return false;

    if(destroyed)
        fireTrapSound(*t, "Trap/Destroyed");

    TrapTileData* trapTileData = static_cast<TrapTileData*>(mTileData.at(t));
    trapTileData->setRemoveTrap(true);

    return true;
}

void Trap::updateActiveSpots(GameMap* gameMap)
{
    if(gameMap == nullptr)
    {
        gameMap = getGameMap();
    }    
    // For a trap, by default, every tile is an active spot
    for(std::pair<Tile* const, TileData*>& p : mTileData)
    {
        TrapTileData* trapTileData = static_cast<TrapTileData*>(p.second);
        if(trapTileData->getTrapEntity() == nullptr)
        {
            BuildingObject* obj = notifyActiveSpotCreated(p.first);
            if(obj == nullptr)
                continue;

            addBuildingObject(p.first, obj,gameMap);
            continue;
        }

        if(trapTileData->getRemoveTrap())
        {
            trapTileData->setRemoveTrap(false);
            std::map<Tile*, BuildingObject*>::iterator it = mBuildingObjects.find(p.first);
            if(it == mBuildingObjects.end())
                continue;

            BuildingObject* trapEntity = it->second;
            if(trapEntity->notifyRemoveAsked())
                removeBuildingObject(p.first);
            else
                mTrapEntitiesWaitingRemove.push_back(trapEntity);

            continue;
        }
    }
}

BuildingObject* Trap::notifyActiveSpotCreated(Tile* tile)
{
    TrapEntity* trapEntity = getTrapEntity(tile);
    if(trapEntity == nullptr)
        return nullptr;

    TrapTileData* trapTileData = static_cast<TrapTileData*>(mTileData[tile]);
    trapTileData->setTrapEntity(trapEntity);
    trapTileData->fireSeatsSawTriggering();

    for(Seat* seat : trapTileData->mSeatsVision)
        seat->setVisibleBuildingOnTile(this, tile);

    return trapEntity;
}

void Trap::notifyActiveSpotRemoved(Tile* tile)
{
    removeBuildingObject(tile);
}

void Trap::activate(Tile* tile)
{
    if (tile == nullptr)
        return;

    TrapTileData* trapTileData = static_cast<TrapTileData*>(mTileData[tile]);
    trapTileData->setActivated(true);
    trapTileData->setExhausted(false);
    trapTileData->setNbShootsBeforeDeactivation(mNbShootsBeforeDeactivation);
    trapTileData->setReloadTime(0);
    // A trap that was empty is loaded again
    if(!isDoor() && getGameMap()->isServerGameMap() && !getGameMap()->isInEditorMode())
        fireTrapEffect(TrapEffectKind::ready, tile, 1.0);

    BuildingObject* entity = getBuildingObjectFromTile(tile);
    if (entity == nullptr)
        return;

    entity->setMeshOpacity(1.0f);
}

void Trap::deactivate(Tile* tile)
{
    if (tile == nullptr)
        return;

    TrapTileData* trapTileData = static_cast<TrapTileData*>(mTileData[tile]);
    trapTileData->setActivated(false);

    BuildingObject* entity = getBuildingObjectFromTile(tile);
    if (entity == nullptr)
        return;

    entity->setMeshOpacity(0.5f);
}

bool Trap::isActivated(Tile* tile) const
{
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if (it == mTileData.end())
        return false;

    TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    return trapTileData->isActivated();
}

bool Trap::canBeReloadedByWorker(Tile* tile, const Creature* worker) const
{
    if(isDoor() || !getGameMap()->isServerGameMap() || getGameMap()->isInEditorMode())
        return false;

    if(ConfigManager::getSingleton().getTrapConfigDoubleOrDefault("TrapReloadByWorkers", DEFAULT_RELOAD_BY_WORKERS) <= 0.0)
        return false;

    if(std::find(mCoveredTiles.begin(), mCoveredTiles.end(), tile) == mCoveredTiles.end())
        return false;

    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return false;

    const TrapTileData* trapTileData = static_cast<const TrapTileData*>(it->second);
    if(trapTileData->mHP <= 0.0)
        return false;

    // Only a tile that really used up its shots is reloaded, a newly placed trap waits for its crafted trap
    if(!trapTileData->isExhausted() || trapTileData->isActivated())
        return false;

    if(trapTileData->getCarriedCraftedTrap() != nullptr)
        return false;

    if((trapTileData->getReloadWorker() != nullptr) && (trapTileData->getReloadWorker() != worker))
        return false;

    return getGameMap()->getTurnNumber() >= trapTileData->getReloadNextTurn();
}

Creature* Trap::getReloadWorker(Tile* tile) const
{
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return nullptr;

    return static_cast<TrapTileData*>(it->second)->getReloadWorker();
}

void Trap::setReloadWorker(Tile* tile, Creature* worker)
{
    std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return;

    static_cast<TrapTileData*>(it->second)->setReloadWorker(worker);
}

void Trap::postponeReload(Tile* tile, int64_t untilTurn)
{
    std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
    if(it == mTileData.end())
        return;

    static_cast<TrapTileData*>(it->second)->setReloadNextTurn(untilTurn);
}

//! \brief Returns the configured reload price for this trap type.
int32_t Trap::getReloadPrice() const
{
    // Price per trap type (<Trap>ReloadCost), a type without an entry pays TrapReloadCostDefault
    ConfigManager& config = ConfigManager::getSingleton();
    double defaultPrice = config.getTrapConfigDoubleOrDefault("TrapReloadCostDefault", DEFAULT_RELOAD_COST);
    double price = defaultPrice;
    switch(getType())
    {
        case TrapType::cannon:
            price = config.getTrapConfigDoubleOrDefault("CannonReloadCost", defaultPrice);
            break;
        case TrapType::spike:
            price = config.getTrapConfigDoubleOrDefault("SpikeReloadCost", defaultPrice);
            break;
        case TrapType::boulder:
            price = config.getTrapConfigDoubleOrDefault("BoulderReloadCost", defaultPrice);
            break;
        case TrapType::fear:
            price = config.getTrapConfigDoubleOrDefault("FearReloadCost", defaultPrice);
            break;
        case TrapType::gas:
            price = config.getTrapConfigDoubleOrDefault("GasReloadCost", 467.2767084775086);
            break;
        case TrapType::lightning:
            price = config.getTrapConfigDoubleOrDefault("LightningReloadCost", defaultPrice);
            break;
        case TrapType::fireburst:
            price = config.getTrapConfigDoubleOrDefault("FireburstReloadCost", defaultPrice);
            break;
        case TrapType::freeze:
            price = config.getTrapConfigDoubleOrDefault("FreezeReloadCost", defaultPrice);
            break;
        case TrapType::watchBanner:
            price = config.getTrapConfigDoubleOrDefault("WatchBannerReloadCost", defaultPrice);
            break;
        case TrapType::alarm:
            price = config.getTrapConfigDoubleOrDefault("AlarmReloadCost", defaultPrice);
            break;
        case TrapType::trigger:
            price = config.getTrapConfigDoubleOrDefault("TriggerReloadCost", defaultPrice);
            break;
        default:
            break;
    }

    return static_cast<int32_t>(std::max(0.0, price));
}

//! Family of the build sound below "sounds/Spatial/Game": played once per build action (GameMap::fireBuildSound)
static const std::string TRAP_BUILD_SOUND = "BuildTrap";

//! \brief Sets the trap up on the tiles; every tile starts with the reload time of the trap. The build sound plays
//! once for all tiles of the build action.
void Trap::setupTrap(const std::string& name, Seat* seat, const std::vector<Tile*>& tiles)
{
    setIsOnMap(true);
    setName(name);
    setSeat(seat);
    std::vector<Seat*> alliedSeats = seat->getAlliedSeats();
    alliedSeats.push_back(seat);
    for(Tile* tile : tiles)
    {
        mCoveredTiles.push_back(tile);
        TrapTileData* trapTileData = createTileData(tile);
        mTileData[tile] = trapTileData;
        trapTileData->mHP = getDefaultTileHP();
        trapTileData->setReloadTime(getResearchedReloadTime());
        // Allied seats with the creator do see the trap from the start
        trapTileData->seatsSawTriggering(alliedSeats);
        tile->setCoveringBuilding(this);

        // In the editor, activate each trap tile by default
        if(getGameMap()->isInEditorMode())
            activate(tile);
    }
    // One build sound for all tiles of the build action
    getGameMap()->fireBuildSound(tiles, TRAP_BUILD_SOUND);
}

bool Trap::hasCarryEntitySpot(GameEntity* carriedEntity)
{
    if(getNbNeededCraftedTrap() <= 0)
        return false;

    if(carriedEntity->getObjectType() != GameEntityType::craftedTrap)
        return false;

    CraftedTrap* craftedTrap = static_cast<CraftedTrap*>(carriedEntity);
    if(craftedTrap->getTrapType() != getType())
        return false;

    return true;
}

Tile* Trap::askSpotForCarriedEntity(GameEntity* carriedEntity)
{
    if(carriedEntity->getObjectType() != GameEntityType::craftedTrap)
    {
        OD_LOG_ERR("Trap=" + getName() + ", entity=" + carriedEntity->getName());
        return nullptr;
    }

    CraftedTrap* craftedTrap = static_cast<CraftedTrap*>(carriedEntity);
    if(craftedTrap->getTrapType() != getType())
    {
        OD_LOG_ERR("Trap=" + getName() + ", entity=" + carriedEntity->getName());
        return nullptr;
    }

    for(Tile* tile : mCoveredTiles)
    {
        std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
        if(it == mTileData.end())
            continue;

        TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
        if (trapTileData->isActivated())
            continue;

        if(trapTileData->getCarriedCraftedTrap() != nullptr)
            continue;

        // We can accept the craftedTrap on this tile
        trapTileData->setCarriedCraftedTrap(craftedTrap);
        return tile;
    }

    return nullptr;
}

void Trap::notifyCarryingStateChanged(Creature* carrier, GameEntity* carriedEntity)
{
    if(carriedEntity == nullptr)
        return;

    for(Tile* tile : mCoveredTiles)
    {
        std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
        if(it == mTileData.end())
            continue;

        TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
        if(trapTileData->isActivated())
            continue;
        if(trapTileData->getCarriedCraftedTrap() != carriedEntity)
            continue;

        // We check if the carrier is at the expected destination
        Tile* carrierTile = carrier->getPositionTile();
        if(carrierTile == nullptr)
        {
            OD_LOG_ERR("carrier=" + carrier->getName());
            trapTileData->setCarriedCraftedTrap(nullptr);
            return;
        }

        Tile* tileExpected = getGameMap()->getTile(tile->getX(), tile->getY());
        if(tileExpected != carrierTile)
        {
            trapTileData->setCarriedCraftedTrap(nullptr);
            return;
        }

        // The carrier has brought carried trap
        CraftedTrap* craftedTrap = trapTileData->getCarriedCraftedTrap();
        craftedTrap->removeEntityFromPositionTile();
        craftedTrap->removeFromGameMap();
        craftedTrap->deleteYourself();
        activate(tile);
        trapTileData->setCarriedCraftedTrap(nullptr);
    }
    // We couldn't find the entity in the list. That may happen if the active spot has
    // been erased between the time the carrier tried to come and the time it arrived.
    // In any case, nothing to do
}

bool Trap::isAttackable(Tile* tile, Seat* seat) const
{
    if(!Building::isAttackable(tile, seat))
        return false;

    // We check if the trap is hidden for this seat
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end())
    {
        OD_LOG_ERR("name=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return false;
    }

    TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    if(std::find(trapTileData->mSeatsVision.begin(), trapTileData->mSeatsVision.end(), seat) == trapTileData->mSeatsVision.end())
        return false;

    return true;
}

void Trap::restoreInitialEntityState()
{
    // We restore the vision if we need to
    for(std::pair<Tile* const, TileData*>& p : mTileData)
    {
        TrapTileData* trapTileData = static_cast<TrapTileData*>(p.second);
        if(trapTileData->mSeatsVision.empty())
            continue;

        for(Seat* seat : p.second->mSeatsVision)
            seat->setVisibleBuildingOnTile(this, p.first);

        trapTileData->seatsSawTriggering(trapTileData->mSeatsVision);
        TrapEntity* trapEntity = trapTileData->getTrapEntity();
        if(trapEntity == nullptr)
        {
            OD_LOG_ERR("tile=" + Tile::displayAsString(p.first));
            continue;
        }

        trapEntity->notifySeatsWithVision(trapTileData->mSeatsVision);
        for(Seat* seat : trapTileData->mSeatsVision)
            seat->setVisibleBuildingOnTile(this, p.first);
    }
}

std::string Trap::getTrapStreamFormat()
{
    return "typeTrap\tname\tseatId\tnumTiles\t\tSubsequent Lines: tileX\ttileY\tisActivated(0/1)\t\tSubsequent Lines: optional specific data";
}

void Trap::exportHeadersToStream(std::ostream& os) const
{
    os << getType() << "\t";
}

//! \brief Saves trap tile data and preserves fractional reload time without changing stream formatting.
void Trap::exportTileDataToStream(std::ostream& os, Tile* tile, TileData* tileData) const
{
    TrapTileData* trapTileData = static_cast<TrapTileData*>(tileData);
    os << "\t" << (trapTileData->isActivated() ? 1 : 0);
    if(getGameMap()->isInEditorMode())
        return;

    os << "\t" << trapTileData->mHP;
    const std::streamsize precision = os.precision();
    const std::ios_base::fmtflags flags = os.flags();
    os << "\t" << std::defaultfloat << std::setprecision(std::numeric_limits<double>::max_digits10)
       << trapTileData->getReloadTime();
    os.flags(flags);
    os.precision(precision);
    os << "\t" << trapTileData->getNbShootsBeforeDeactivation();
    os << "\t" << trapTileData->mClaimedValue;

    // We only save enemy seats that have vision on the building
    std::vector<Seat*> seatsToSave;
    for(Seat* seat : trapTileData->mSeatsVision)
    {
        if(getSeat()->isAlliedSeat(seat))
            continue;

        seatsToSave.push_back(seat);
    }
    uint32_t nbSeatsVision = seatsToSave.size();
    os << "\t" << nbSeatsVision;
    for(Seat* seat : seatsToSave)
        os << "\t" << seat->getId();

    // Appended later: whether the tile used up its shots (old saves end before it)
    os << "\t" << (trapTileData->isExhausted() ? 1 : 0);
}

//! \brief Reads the data of a tile of the trap, including the reload time (a fraction of a turn is kept).
bool Trap::importTileDataFromStream(std::istream& is, Tile* tile, TileData* tileData)
{
    TrapTileData* trapTileData = static_cast<TrapTileData*>(tileData);
    int isTrapActiv;
    if(!(is >> isTrapActiv))
        return false;

    if(is.eof())
    {
        // Default initialization
        trapTileData->mHP = getDefaultTileHP();
        mCoveredTiles.push_back(tile);
        tile->setCoveringBuilding(this);
        if(isTrapActiv != 0)
            activate(tile);

        return true;
    }

    // We read saved trap state
    double tileHealth;
    double reloadTime;
    int32_t nbShootsBeforeDeactivation;
    int32_t nbSeatsVision;
    if(!(is >> tileHealth))
        return false;
    if(!(is >> reloadTime))
        return false;
    if(!(is >> nbShootsBeforeDeactivation))
        return false;
    if(!(is >> trapTileData->mClaimedValue))
        return false;
    if(!(is >> nbSeatsVision))
        return false;

    if(isTrapActiv != 0)
        activate(tile);

    trapTileData->mHP = tileHealth;
    if(trapTileData->mHP > 0.0)
    {
        mCoveredTiles.push_back(tile);
        tile->setCoveringBuilding(this);
    }
    else
    {
        mCoveredTilesDestroyed.push_back(tile);
    }
    trapTileData->setNbShootsBeforeDeactivation(nbShootsBeforeDeactivation);
    trapTileData->setReloadTime(reloadTime);
    trapTileData->setIsWorking(tileHealth > 0.0);

    GameMap* gameMap = getGameMap();
    while(nbSeatsVision > 0)
    {
        --nbSeatsVision;
        int seatId;
        if(!(is >> seatId))
            return false;

        Seat* seat = gameMap->getSeatById(seatId);
        if(seat == nullptr)
        {
            OD_LOG_ERR("trap=" + getName() + ", seatId=" + Helper::toString(seatId));
            continue;
        }
        trapTileData->seatSawTriggering(seat);
    }

    // Optional: saves from before the worker reload end here
    int exhausted;
    if((is >> exhausted) && (exhausted != 0) && !trapTileData->isActivated())
        trapTileData->setExhausted(true);

    return true;
}

TrapTileData* Trap::createTileData(Tile* tile)
{
    return new TrapTileData();
}

bool Trap::isTileVisibleForSeat(Tile* tile, Seat* seat) const
{
    if(getGameMap()->isInEditorMode())
        return true;

    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end())
    {
        OD_LOG_ERR("trap=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return false;
    }

    const TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    if(std::find(trapTileData->mSeatsVision.begin(), trapTileData->mSeatsVision.end(), seat) == trapTileData->mSeatsVision.end())
        return false;

    return true;
}

bool Trap::isClaimable(Seat* seat) const
{
    return !getSeat()->isAlliedSeat(seat);
}

void Trap::claimForSeat(Seat* seat, Tile* tile, double danceRate)
{
    std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
    if(it == mTileData.end())
    {
        OD_LOG_ERR("trap=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return;
    }

    TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    if(danceRate < trapTileData->mClaimedValue)
    {
        trapTileData->mClaimedValue -= danceRate;
        return;
    }

    trapTileData->mHP = 0.0;
    tile->claimTile(seat);
}

//! \brief True when the entity is a creature that the Invisibility spell hides from its enemies.
bool Trap::isHiddenBySpell(GameEntity* entity)
{
    return (entity != nullptr) && (entity->getObjectType() == GameEntityType::creature) &&
        static_cast<Creature*>(entity)->isSpellInvisible();
}

bool Trap::sortForMapSave(Trap* t1, Trap* t2)
{
    // We sort room by seat id then meshName
    int seatId1 = t1->getSeat()->getId();
    int seatId2 = t2->getSeat()->getId();
    if(seatId1 != seatId2)
        return seatId1 < seatId2;

    if(t1->getType() != t2->getType())
        return static_cast<uint32_t>(t1->getType()) < static_cast<uint32_t>(t2->getType());

    return t1->getName().compare(t2->getName()) < 0;
}

bool Trap::shouldSetCoveringTileDirty(Seat* seat, Tile* tile)
{
    std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
    if(it == mTileData.end())
    {
        OD_LOG_ERR("trap=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return true;
    }

    TrapTileData* trapTileData = static_cast<TrapTileData*>(it->second);
    if(std::find(trapTileData->mSeatsVision.begin(), trapTileData->mSeatsVision.end(), seat) == trapTileData->mSeatsVision.end())
        return false;

    return true;
}

void Trap::fireTrapSound(Tile& tile, const std::string& soundFamily)
{
    std::string sound = "Traps/" + soundFamily;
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

//! \brief Reads the trap from the saved lines and remembers if that failed, so that the caller can refuse the trap.
bool Trap::importTrapFromStream(Trap& trap, std::istream& is)
{
    const bool imported = trap.importFromStream(is);
    trap.setImportFailed(!imported);
    return imported;
}

//! \brief Reads the trap type's configured health for each new tile.
double Trap::getDefaultTileHP() const
{
    return ConfigManager::getSingleton().getTrapConfigDouble(
        TrapManager::getTrapNameFromTrapType(getType()) + "HP");
}
