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

#include "rooms/RoomWorkshop.h"
#include "ODApplication.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"

#include "entities/BuildingObject.h"
#include "gamemap/RoomObjectNavigation.h"
#include "creatureaction/CreatureActionWalkToTile.h"
#include "utils/MakeUnique.h"
#include "entities/CraftedTrap.h"
#include "entities/Creature.h"
#include "entities/ItemEffects.h"
#include "entities/ItemBagEntity.h"
#include "giftboxes/GiftBoxItem.h"
#include "network/CosmeticEvent.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "rooms/RoomManager.h"
#include "traps/Trap.h"
#include "traps/TrapManager.h"
#include "traps/TrapType.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"
#include <sstream>

const std::string RoomWorkshopName = "Workshop";
const std::string RoomWorkshopNameKey = "room.workshop.name";
const RoomType RoomWorkshop::mRoomType = RoomType::workshop;
const TileVisual RoomWorkshop::mRoomVisual= TileVisual::workshopRoom;



namespace
{
class RoomWorkshopFactory : public RoomFactory
{
    RoomType getRoomType() const override
    { return RoomWorkshop::mRoomType; }

    TileVisual getVisualType() const override
    { return RoomWorkshop::mRoomVisual; }
    
    const std::string& getName() const override
    { return RoomWorkshopName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomWorkshopNameKey); }

    int getCostPerTile() const override
    { return ConfigManager::getSingleton().getRoomConfigInt32("WorkshopCostPerTile"); }

    void checkBuildRoom(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefault(gameMap, RoomWorkshop::mRoomType, inputManager, inputCommand);
    }

    bool buildRoom(GameMap* gameMap, Player* player, ODPacket& packet) const override
    {
        std::vector<Tile*> tiles;
        if(!getRoomTilesDefault(tiles, gameMap, player, packet))
            return false;

        int32_t pricePerTarget = RoomManager::costPerTile(RoomWorkshop::mRoomType);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
            return false;

        RoomWorkshop* room = new RoomWorkshop(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }

    void checkBuildRoomEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefaultEditor(gameMap, RoomWorkshop::mRoomType, inputManager, inputCommand);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomWorkshop* room = new RoomWorkshop(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomWorkshop(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomWorkshop* room = new RoomWorkshop(gameMap);
        if(!Room::importRoomFromStream(*room, is))
        {
            OD_LOG_ERR("Error while building a room from the stream");
        }
        return room;
    }

    //! \brief Builds a workshop and charges its configured price per tile.
    bool buildRoomOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles, bool noFee =false) const override
    {
        int32_t pricePerTarget = RoomManager::costPerTile(RoomType::workshop);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!noFee)
            if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
                return false;

        RoomWorkshop* room = new RoomWorkshop(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }
};

// Register the factory
static RoomRegister reg(new RoomWorkshopFactory);
}

static const Ogre::Real X_OFFSET_CREATURE = 0.7;
static const Ogre::Real Y_OFFSET_CREATURE = 0.0;
static const Ogre::Real X_OFFSET_SPOT = 0.0;
static const Ogre::Real Y_OFFSET_SPOT = 0.2;

RoomWorkshop::RoomWorkshop(GameMap* gameMap) :
    Room(gameMap),
    mPoints(0),
    mTrapType(TrapType::nullTrapType)
{
    setMeshName("Workshop");
}

BuildingObject* RoomWorkshop::notifyActiveSpotCreated(ActiveSpotPlace place, Tile* tile)
{
    switch(place)
    {
        case ActiveSpotPlace::activeSpotCenter:
        {
            RoomWorkshopTileData* roomWorkshopTileData = static_cast<RoomWorkshopTileData*>(mTileData[tile]);
            roomWorkshopTileData->mCanHaveCraftedTrap = false;
            Ogre::Real x = static_cast<Ogre::Real>(tile->getX()) + X_OFFSET_SPOT;
            Ogre::Real y = static_cast<Ogre::Real>(tile->getY()) + Y_OFFSET_SPOT;
            Ogre::Real z = 0;
            mUnusedSpots.push_back(tile);
            int result = Random::Int(0, 3);
            if(result < 2)
                return new BuildingObject(getGameMap(), *this, "WorkshopMachine1", tile, x, y, z, 30.0, false);
            else
                return new BuildingObject(getGameMap(), *this, "WorkshopMachine2", tile, x, y, z, 30.0, false, 1.0, "Loop");
        }
        case ActiveSpotPlace::activeSpotLeft:
        {
            return new BuildingObject(getGameMap(), *this, "Chimney", *tile, 90.0, false);
        }
        case ActiveSpotPlace::activeSpotRight:
        {
            return new BuildingObject(getGameMap(), *this, "Chimney", *tile, 270.0, false);
        }
        case ActiveSpotPlace::activeSpotTop:
        {
            return new BuildingObject(getGameMap(), *this, "Grindstone", *tile, 180.0, false);
        }
        case ActiveSpotPlace::activeSpotBottom:
        {
            return new BuildingObject(getGameMap(), *this, "Anvil", *tile, 0.0, false);
        }
        default:
            break;
    }
    return nullptr;
}

//! \brief Merges trap and box work without destroying item-box entities on the transferred tiles.
void RoomWorkshop::absorbRoom(Room *r)
{
    if(r->getType() != getType())
    {
        OD_LOG_ERR("Trying to merge incompatible rooms: " + getName() + ", type=" + RoomManager::getRoomNameFromRoomType(getType()) + ", with " + r->getName() + ", type=" + RoomManager::getRoomNameFromRoomType(r->getType()));
        return;
    }

    Room::absorbRoom(r);

    RoomWorkshop* roomAbs = static_cast<RoomWorkshop*>(r);
    mUnusedSpots.insert(mUnusedSpots.end(), roomAbs->mUnusedSpots.begin(), roomAbs->mUnusedSpots.end());
    roomAbs->mUnusedSpots.clear();

    mPoints += roomAbs->mPoints;
    roomAbs->mPoints = 0;
    mCrackPoints += roomAbs->mCrackPoints;
    roomAbs->mCrackPoints = 0.0;
    if(mCrackBox == nullptr)
    {
        mCrackBox = roomAbs->mCrackBox;
        mCrackBoxName = roomAbs->mCrackBoxName;
    }
    roomAbs->mCrackBox = nullptr;

    OD_ASSERT_TRUE_MSG(roomAbs->mCreaturesSpots.empty(), "room=" + getName() + ", roomAbs=" + roomAbs->getName());
}

void RoomWorkshop::notifyActiveSpotRemoved(ActiveSpotPlace place, Tile* tile)
{
    Room::notifyActiveSpotRemoved(place, tile);

    if(place != ActiveSpotPlace::activeSpotCenter)
        return;

    RoomWorkshopTileData* roomWorkshopTileData = static_cast<RoomWorkshopTileData*>(mTileData[tile]);
    roomWorkshopTileData->mCanHaveCraftedTrap = true;

    for(const std::pair<Creature* const,Tile*>& p : mCreaturesSpots)
    {
        Tile* tmpTile = p.second;
        if(tmpTile == tile)
        {
            Creature* creature = p.first;
            creature->clearActionQueue();
            // clearActionQueue should have released mCreaturesSpots[creature]. Now, we just need to release the unused spot
            break;
        }
    }

    std::vector<Tile*>::iterator itEr = std::find(mUnusedSpots.begin(), mUnusedSpots.end(), tile);
    if(itEr == mUnusedSpots.end())
    {
        OD_LOG_ERR("name=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return;
    }
    mUnusedSpots.erase(itEr);
}

//! \brief Allows workshop labour whenever a trap or item-box job has a free worker place.
bool RoomWorkshop::hasOpenCreatureSpot(Creature* c)
{
    // If there is no need, we do not allow creature to work
    if(mTrapType == TrapType::nullTrapType && mCrackBox == nullptr)
        return false;

    // We accept all creatures as soon as there are free active spots
    // We start by counting the crafted objects
    uint32_t nbCraftedItems = countCraftedItemsOnRoom();
    if(nbCraftedItems >= (getNumActiveSpots() - mCreaturesSpots.size()))
        return false;

    return !mUnusedSpots.empty();
}

bool RoomWorkshop::addCreatureUsingRoom(Creature* creature)
{
    if(!Room::addCreatureUsingRoom(creature))
        return false;

    int index = Random::Int(0, mUnusedSpots.size() - 1);
    Tile* tileSpot = mUnusedSpots[index];
    mUnusedSpots.erase(mUnusedSpots.begin() + index);
    mCreaturesSpots[creature] = tileSpot;
    const Ogre::Vector3& creaturePosition = creature->getPosition();
    Ogre::Real wantedX = -1;
    Ogre::Real wantedY = -1;
    getCreatureWantedPos(creature, tileSpot, wantedX, wantedY);
    if(creaturePosition.x != wantedX ||
       creaturePosition.y != wantedY)
    {
        // We move to the good tile
        std::list<Tile*> pathToSpot = getGameMap()->path(creature, tileSpot);
        if(pathToSpot.empty())
        {
            OD_LOG_ERR("unexpected empty pathToSpot");
            return true;
        }

        std::vector<Ogre::Vector2> path;
        Creature::tileToVector2(pathToSpot, path, true, 0.0);
        // We add the last step to take account of the offset
        Ogre::Vector2 dest(wantedX, wantedY);
        path.push_back(dest);
        creature->setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
    }

    return true;
}

void RoomWorkshop::removeCreatureUsingRoom(Creature* c)
{
    Room::removeCreatureUsingRoom(c);
    std::map<Creature*, Tile*>::iterator it = mCreaturesSpots.find(c);
    if(it == mCreaturesSpots.end())
    {
        OD_LOG_ERR("room=" + getName() + ", creature=" + c->getName());
        return;
    }

    Tile* tileSpot = it->second;
    if(tileSpot == nullptr)
    {
        OD_LOG_ERR("room=" + getName() + ", creature=" + c->getName());
        return;
    }
    mUnusedSpots.push_back(tileSpot);
    mCreaturesSpots.erase(c);
}

//! \brief Cracks researched item boxes before starting a new trap job; an opened chest of the level file is counted
//! for the level script condition "chest cracked".
void RoomWorkshop::doUpkeep()
{
    Room::doUpkeep();

    if (mCoveredTiles.empty())
        return;

    if(mTrapType == TrapType::nullTrapType)
    {
        GiftBoxItem* nextBox = nullptr;
        for(Tile* tile : mCoveredTiles)
        {
            for(GameEntity* entity : tile->getEntitiesInTile())
            {
                if(entity->getObjectType() != GameEntityType::giftBoxEntity ||
                    static_cast<GiftBoxEntity*>(entity)->getGiftBoxType() != GiftBoxType::item)
                    continue;
                GiftBoxItem* box = static_cast<GiftBoxItem*>(entity);
                if(!box->canCrack(*getSeat()))
                    continue;
                if(nextBox == nullptr || box->getName() == mCrackBoxName)
                    nextBox = box;
            }
        }
        if(nextBox == nullptr || (!mCrackBoxName.empty() && nextBox->getName() != mCrackBoxName))
            mCrackPoints = 0.0;
        mCrackBox = nextBox;
        mCrackBoxName = nextBox == nullptr ? std::string() : nextBox->getName();
        if(mCrackBox != nullptr)
        {
            if(mCrackPoints >= getNeededCrackPoints())
            {
                Tile* tile = mCrackBox->getPositionTile();
                std::unique_ptr<ItemInstance> item = mCrackBox->crack();
                if(item.get() != nullptr && tile != nullptr)
                {
                    ItemBagEntity* bag = new ItemBagEntity(getGameMap(), std::move(item));
                    bag->setSeat(getSeat());
                    bag->addToGameMap();
                    bag->createMesh();
                    bag->setPosition(tile->getPosition());
                    // A chest of the level file opened here counts for the level script condition "chest cracked"
                    if(mCrackBox->isLevelChest() && !getGameMap()->isInEditorMode())
                        getGameMap()->getLevelScript().observeChestCracked(getSeat()->getId(), mCrackBox->getName());
                    mCrackBox->removeFromGameMap();
                    mCrackBox->deleteYourself();
                    CosmeticEvent event(CosmeticEventType::boxCracked);
                    event.mObject = getName();
                    event.mPosition = tile->getPosition();
                    fireRoomCosmeticEvent(*tile, event);
                    fireRoomSound(*tile, "Workshop/Crack");
                    BuildingObject* machine = getBuildingObjectFromTile(tile);
                    if(machine == nullptr && !mCreaturesSpots.empty())
                        machine = getBuildingObjectFromTile(mCreaturesSpots.begin()->second);
                    if(machine != nullptr)
                    {
                        machine->addParticleEffect("CrackSparks", static_cast<uint32_t>(ODApplication::turnsPerSecond));
                        machine->fireRefresh();
                    }
                }
                mCrackBox = nullptr;
                mCrackBoxName.clear();
                mCrackPoints = 0.0;
            }
            return;
        }
    }

    // If we are not already working on something, we check if a trap have a need. If so,
    // we check that no reachable Workshop can supply the trap before starting crafting
    if(mTrapType == TrapType::nullTrapType)
    {
        std::vector<Trap*> orderedTraps;
        Creature* worker = getGameMap()->getWorkerForPathFinding(getSeat());
        if (worker != nullptr)
        {
            std::vector<Building*> reachableBuildings = getGameMap()->getReachableBuildingsPerSeat(getSeat(),
                mCoveredTiles[0], worker);
            for(Building* building : reachableBuildings)
            {
                if(building->getObjectType() != GameEntityType::trap)
                    continue;

                Trap* trap = static_cast<Trap*>(building);

                int32_t nbNeededCraftedTrap = trap->getNbNeededCraftedTrap();
                if(nbNeededCraftedTrap <= 0)
                    continue;

                orderedTraps.push_back(trap);
            }
        }

        if(!orderedTraps.empty())
        {
            std::map<TrapType, int> availableTraps;
            const std::vector<RenderedMovableEntity*>& renderables = getGameMap()->getRenderedMovableEntities();
            for(RenderedMovableEntity* renderable : renderables)
            {
                if(renderable->getObjectType() != GameEntityType::craftedTrap)
                    continue;

                if(renderable->getSeat() != getSeat())
                    continue;

                // If the crafted trap is being carried, it should not be counted because
                // the trap it is carried to should have booked a spot
                if(!renderable->getIsOnMap())
                    continue;

                CraftedTrap* craftedTrap = static_cast<CraftedTrap*>(renderable);
                ++availableTraps[craftedTrap->getTrapType()];
            }

            // Reachable buildings retain the order in which the trap orders were added.
            for(Trap* trap : orderedTraps)
            {
                const TrapType trapType = trap->getType();
                int32_t nbNeededCraftedTrap = trap->getNbNeededCraftedTrap();
                int& nbAvailableCraftedTrap = availableTraps[trapType];
                if(nbAvailableCraftedTrap >= nbNeededCraftedTrap)
                {
                    nbAvailableCraftedTrap -= nbNeededCraftedTrap;
                    continue;
                }

                mTrapType = trapType;
                break;
            }
        }
    }

    // If there is nothing to do, we remove the working creatures if any
    if(mTrapType == TrapType::nullTrapType)
    {
        if(mCreaturesSpots.empty())
            return;

        // We remove the creatures working here
        std::vector<Creature*> creatures;
        for(const std::pair<Creature* const,Tile*>& p : mCreaturesSpots)
            creatures.push_back(p.first);

        for(Creature* creature : creatures)
            creature->clearActionQueue();

        return;
    }

    uint32_t nbCraftedItems = countCraftedItemsOnRoom();
    if(nbCraftedItems > (getNumActiveSpots() - mCreaturesSpots.size()))
    {
        // There is no available space. We remove a creature working here if there is one.
        // If there is none, it means the Workshop is full
        if(mCreaturesSpots.size() > 0)
        {
            for(const std::pair<Creature* const,Tile*>& p : mCreaturesSpots)
            {
                Creature* creature = p.first;
                creature->clearActionQueue();
                break;
            }
        }
        else
            return;
    }

    // We check if we have enough Workshop points for the currently crafted trap
    int32_t pointsNeeded = TrapManager::getNeededWorkshopPointsPerTrap(mTrapType);
    if(mPoints < pointsNeeded)
        return;

    // We check if there is an empty tile to release the craftedTrap
    Tile* tileCraftedTrap = checkIfAvailableSpot();
    if(tileCraftedTrap == nullptr)
    {
        OD_LOG_ERR("room=" + getName());
        return;
    }

    CraftedTrap* craftedTrap = new CraftedTrap(getGameMap(), getName(), mTrapType);
    craftedTrap->setSeat(getSeat());
    getSeat()->getStatistics().mItemsMade++;
    craftedTrap->addToGameMap();
    Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(tileCraftedTrap->getX()), static_cast<Ogre::Real>(tileCraftedTrap->getY()), static_cast<Ogre::Real>(0.0));
    craftedTrap->createMesh();
    craftedTrap->setPosition(spawnPosition);
    mPoints -= pointsNeeded;
    mTrapType = TrapType::nullTrapType;
}

//! \brief A creature works with the workshop research and Craftsman equipment factors.
bool RoomWorkshop::useRoom(Creature& creature, bool forced)
{
    std::map<Creature*, Tile*>::iterator it = mCreaturesSpots.find(&creature);
    if(it == mCreaturesSpots.end())
    {
        OD_LOG_ERR("room=" + getName() + ", creature=" + creature.getName());
        return false;
    }

    Tile* tileSpot = it->second;
    Tile* tileCreature = creature.getPositionTile();
    if(tileCreature == nullptr)
    {
        OD_LOG_ERR("room=" + getName() + ", creature=" + creature.getName() + ", pos=" + Helper::toString(creature.getPosition()));
        return false;
    }

    Ogre::Real wantedX = -1;
    Ogre::Real wantedY = -1;
    getCreatureWantedPos(&creature, tileSpot, wantedX, wantedY);

    BuildingObject* ro = getBuildingObjectFromTile(tileSpot);
    if(ro == nullptr)
    {
        OD_LOG_ERR("unexpected null building object");
        return false;
    }
    std::vector<Ogre::Vector2> approach;
    if(!RoomObjectNavigation::workApproach(creature, *ro, {wantedX, wantedY}, {-1, 1}, approach))
    {
        creature.popAction();
        return false;
    }
    if(!approach.empty())
    {
        creature.setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, approach, false, true);
        creature.pushAction(Utils::make_unique<CreatureActionWalkToTile>(creature));
        return false;
    }

    Ogre::Vector3 walkDirection(ro->getPosition().x - creature.getPosition().x - 1.0, ro->getPosition().y - creature.getPosition().y + 1.0, 0);
    walkDirection.normalise();
    creature.setAnimationState(EntityAnimation::attack_anim, false, walkDirection);

    ro->setAnimationState("Triggered", false);

    const CreatureRoomAffinity& creatureRoomAffinity = creature.getDefinition()->getRoomAffinity(getType());
    OD_ASSERT_TRUE_MSG(creatureRoomAffinity.getRoomType() == getType(), "name=" + getName() + ", creature=" + creature.getName()
        + ", creatureRoomAffinityType=" + Helper::toString(static_cast<int>(creatureRoomAffinity.getRoomType())));

    const double work = creatureRoomAffinity.getEfficiency() * SkillManager::getResearchValue(
        getSeat(), SkillType::roomWorkshop, ConfigManager::getSingleton().getRoomConfigDouble("WorkshopPointsPerWork"),
        ResearchEffect::PointsPerWork) * ItemEffects::increaseFactor(creature, "Craftsman") * getDirtOutputFactor() * creature.getHangoverWorkFactor() * creature.getRelaxWorkFactor();
    if(mCrackBox != nullptr) mCrackPoints += work;
    else mPoints += work;
    creature.jobDone(ConfigManager::getSingleton().getRoomConfigDouble("WorkshopWakefulnessPerWork"));
    uint32_t workCooldown = Random::Uint(ConfigManager::getSingleton().getRoomConfigUInt32("WorkshopCooldownWorkMin"),
        ConfigManager::getSingleton().getRoomConfigUInt32("WorkshopCooldownWorkMax"));
    creature.setJobCooldown(workCooldown);
    double workCycleTurns = 1.0 + static_cast<double>(creature.getJobCooldown());
    // Work gives experience on the training hall level
    creature.receiveExp(ConfigManager::getSingleton().getRoomConfigDouble("JobXpPerTurn") * workCycleTurns
        * SkillManager::getResearchValue(getSeat(), SkillType::roomTrainingHall, 1.0, ResearchEffect::XpPerHit) * getDirtOutputFactor());
    addUseDirt(creature, tileCreature, "WorkshopDirtPerWork");

    return false;
}

//! \brief Accepts researched item boxes while a centre place remains available.
bool RoomWorkshop::hasCarryEntitySpot(GameEntity* entity)
{
    if(entity == nullptr || entity->getObjectType() != GameEntityType::giftBoxEntity ||
        static_cast<GiftBoxEntity*>(entity)->getGiftBoxType() != GiftBoxType::item)
        return false;
    GiftBoxItem* box = static_cast<GiftBoxItem*>(entity);
    if(!box->canCrack(*getSeat()))
        return false;
    size_t storedBoxes = 0;
    for(Tile* tile : mCoveredTiles)
        for(GameEntity* stored : tile->getEntitiesInTile())
            if(stored->getObjectType() == GameEntityType::giftBoxEntity) ++storedBoxes;
    return storedBoxes < mUnusedSpots.size() + mCreaturesSpots.size();
}

//! \brief Returns a centre spot for an accepted box.
Tile* RoomWorkshop::askSpotForCarriedEntity(GameEntity* entity)
{
    if(!hasCarryEntitySpot(entity)) return nullptr;
    if(!mUnusedSpots.empty()) return mUnusedSpots.front();
    if(!mCreaturesSpots.empty()) return mCreaturesSpots.begin()->second;
    return nullptr;
}

//! \brief Keeps delivered boxes on the floor and marks them as belonging to the workshop's keeper.
void RoomWorkshop::notifyCarryingStateChanged(Creature* carrier, GameEntity* entity)
{
    if(entity != nullptr && entity->getObjectType() == GameEntityType::giftBoxEntity && entity->getIsOnMap())
        entity->setSeat(getSeat());
}

//! \brief Applies the matching tool-research effort factor without changing the configured crack values.
double RoomWorkshop::getNeededCrackPoints() const
{
    if(mCrackBox == nullptr) return 0.0;
    const Quality quality = mCrackBox->getItemQuality();
    const double base = ConfigManager::getSingleton().getRoomConfigDouble("WorkshopPointsPerCrack" + qualityName(quality));
    if(quality == Quality::rare)
        return SkillManager::getResearchValue(getSeat(), SkillType::trapFineTools, base, "CrackTime");
    if(quality == Quality::epic)
        return SkillManager::getResearchValue(getSeat(), SkillType::trapMasterTools, base, "CrackTime");
    return base;
}

uint32_t RoomWorkshop::countCraftedItemsOnRoom()
{
    uint32_t nbItems = 0;
    for(Tile* t : mCoveredTiles)
    {
        nbItems += t->countEntitiesOnTile(GameEntityType::craftedTrap);
    }

    return nbItems;
}

Tile* RoomWorkshop::checkIfAvailableSpot()
{
    for(std::pair<Tile* const, TileData*>& p : mTileData)
    {
        // If the tile contains no crafted trap, we can add a new one
        RoomWorkshopTileData* roomWorkshopTileData = static_cast<RoomWorkshopTileData*>(p.second);
        if(!roomWorkshopTileData->mCanHaveCraftedTrap)
            continue;

        uint32_t nbItems = p.first->countEntitiesOnTile(GameEntityType::skillEntity);
        if(nbItems > 0)
            continue;

        return p.first;
    }

    return nullptr;
}

void RoomWorkshop::getCreatureWantedPos(Creature* creature, Tile* tileSpot,
    Ogre::Real& wantedX, Ogre::Real& wantedY)
{
    wantedX = static_cast<Ogre::Real>(tileSpot->getX());
    wantedX += X_OFFSET_CREATURE;
    wantedY = static_cast<Ogre::Real>(tileSpot->getY());
    wantedY += Y_OFFSET_CREATURE;
}

//! \brief Writes the optional stable box name and fractional cracking progress after trap work.
void RoomWorkshop::exportToStream(std::ostream& os) const
{
    Room::exportToStream(os);
    os << mPoints << "\t";
    os << mTrapType << "\tCrack " << (mCrackBoxName.empty() ? "none" : mCrackBoxName) << ' ' << mCrackPoints << "\n";
}

//! \brief Accepts both legacy trap-only work records and the optional saved box job.
bool RoomWorkshop::importFromStream(std::istream& is)
{
    if(!Room::importFromStream(is))
        return false;
    if(!(is >> mPoints))
        return false;
    if(!(is >> mTrapType))
        return false;

    std::string tail;
    std::getline(is, tail);
    std::stringstream extra(tail);
    std::string tag;
    if(extra >> tag)
    {
        if(tag != "Crack" || !(extra >> mCrackBoxName >> mCrackPoints))
            return false;
        if(mCrackBoxName == "none") mCrackBoxName.clear();
    }

    return true;
}

RoomWorkshopTileData* RoomWorkshop::createTileData(Tile* tile)
{
    return new RoomWorkshopTileData;
}

//! \brief Indicates a finished-trap backlog only while trap or box work needs this workshop's places.
RoomManagerDot RoomWorkshop::getRoomManagerDot() const
{
    uint32_t finished = 0;
    for(Tile* tile : mCoveredTiles) finished += tile->countEntitiesOnTile(GameEntityType::craftedTrap);
    const bool hasWorkPlaces = !mUnusedSpots.empty() || !mCreaturesSpots.empty();
    bool working = mTrapType != TrapType::nullTrapType || mCrackBox != nullptr;
    // An order or delivered box is work even between completion and the next upkeep assignment.
    for(Trap* trap : getGameMap()->getTraps())
        if(trap->getSeat() == getSeat() && trap->getNbNeededCraftedTrap() > 0) working = true;
    for(Tile* tile : mCoveredTiles)
        for(GameEntity* entity : tile->getEntitiesInTile())
            if(entity->getObjectType() == GameEntityType::giftBoxEntity &&
                static_cast<GiftBoxEntity*>(entity)->getGiftBoxType() == GiftBoxType::item &&
                static_cast<GiftBoxItem*>(entity)->canCrack(*getSeat())) working = true;
    return workshopRoomManagerDot(working, hasWorkPlaces ? getNumActiveSpots() : 0, finished);
}
