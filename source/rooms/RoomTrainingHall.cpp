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

#include "rooms/RoomTrainingHall.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"

#include "ODApplication.h"
#include "entities/BuildingObject.h"
#include "gamemap/RoomObjectNavigation.h"
#include "creatureaction/CreatureActionWalkToTile.h"
#include "utils/MakeUnique.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/Tile.h"
#include "game/CreatureRelationships.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "rooms/RoomManager.h"
#include "sound/KeeperLines.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"

#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <set>

namespace
{
//! Meshes of the two wall racks of the training hall (own meshes of the training hall package)
const std::string TRAINING_SHIELD_1 = "TrainingHallShield1";
const std::string TRAINING_SHIELD_2 = "TrainingHallShield2";
//! Names of the wall racks in saves written before the training hall had its own shields
const std::string LEGACY_SHIELD_1 = "WeaponShield1";
const std::string LEGACY_SHIELD_2 = "WeaponShield2";
}

const std::string RoomTrainingHallName = "TrainingHall";
const std::string RoomTrainingHallNameKey = "room.traininghall.name";
const RoomType RoomTrainingHall::mRoomType = RoomType::trainingHall;
const TileVisual RoomTrainingHall::mRoomVisual= TileVisual::trainingHallRoom;



namespace
{
class RoomTrainingHallFactory : public RoomFactory
{
    RoomType getRoomType() const override
    { return RoomTrainingHall::mRoomType; }

    TileVisual getVisualType() const override
    { return RoomTrainingHall::mRoomVisual; }

    
    const std::string& getName() const override
    { return RoomTrainingHallName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomTrainingHallNameKey); }

    int getCostPerTile() const override
    { return ConfigManager::getSingleton().getRoomConfigInt32("TrainHallCostPerTile"); }

    void checkBuildRoom(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefault(gameMap, RoomTrainingHall::mRoomType, inputManager, inputCommand);
    }

    bool buildRoom(GameMap* gameMap, Player* player, ODPacket& packet) const override
    {
        std::vector<Tile*> tiles;
        if(!getRoomTilesDefault(tiles, gameMap, player, packet))
            return false;

        int32_t pricePerTarget = RoomManager::costPerTile(RoomTrainingHall::mRoomType);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
            return false;

        RoomTrainingHall* room = new RoomTrainingHall(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }

    void checkBuildRoomEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefaultEditor(gameMap, RoomTrainingHall::mRoomType, inputManager, inputCommand);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomTrainingHall* room = new RoomTrainingHall(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomTrainingHall(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomTrainingHall* room = new RoomTrainingHall(gameMap);
        if(!Room::importRoomFromStream(*room, is))
        {
            OD_LOG_ERR("Error while building a room from the stream");
        }
        return room;
    }

    bool buildRoomOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles, bool noFee =false) const override
    {
        int32_t pricePerTarget = RoomManager::costPerTile(RoomTrainingHall::mRoomType);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!noFee)
            if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
                return false;

        RoomTrainingHall* room = new RoomTrainingHall(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }
};

// Register the factory
static RoomRegister reg(new RoomTrainingHallFactory);
}

static const Ogre::Real OFFSET_CREATURE = 0.3;
static const Ogre::Real OFFSET_DUMMY = 0.3;

RoomTrainingHall::RoomTrainingHall(GameMap* gameMap) :
    Room(gameMap),
    nbTurnsNoChangeDummies(0),
    mTrainingGoldDue(0.0)
{
    setMeshName("Dojo");
}

void RoomTrainingHall::absorbRoom(Room *r)
{
    if(r->getType() != getType())
    {
        OD_LOG_ERR("Trying to merge incompatible rooms: " + getName() + ", type=" + RoomManager::getRoomNameFromRoomType(getType()) + ", with " + r->getName() + ", type=" + RoomManager::getRoomNameFromRoomType(r->getType()));
        return;
    }

    Room::absorbRoom(r);

    RoomTrainingHall* roomAbs = static_cast<RoomTrainingHall*>(r);
    mUnusedDummies.insert(mUnusedDummies.end(), roomAbs->mUnusedDummies.begin(), roomAbs->mUnusedDummies.end());
    roomAbs->mUnusedDummies.clear();

    OD_ASSERT_TRUE_MSG(roomAbs->mCreaturesDummies.empty(), "room=" + getName() + ", roomAbs=" + roomAbs->getName());
}

//! \brief Creates unchanged center targets or a wall rack, retaining any loaded rack.
BuildingObject* RoomTrainingHall::notifyActiveSpotCreated(ActiveSpotPlace place, Tile* tile)
{
    if(place != activeSpotCenter && getBuildingObjectFromTile(tile) != nullptr)
        return nullptr;
    Ogre::Real x = static_cast<Ogre::Real>(tile->getX());
    Ogre::Real y = static_cast<Ogre::Real>(tile->getY());
    Ogre::Real z = 0;
    switch(place)
    {
        case ActiveSpotPlace::activeSpotCenter:
        {
            y += OFFSET_DUMMY;
            mUnusedDummies.push_back(tile);
            switch(Random::Int(1, 4))
            {
                case 1:
                    return new BuildingObject(getGameMap(), *this, "TrainingDummy1", tile, x, y, z, 0.0, false);
                case 2:
                    return new BuildingObject(getGameMap(), *this, "TrainingDummy2", tile, x, y, z, 0.0, false);
                case 3:
                    return new BuildingObject(getGameMap(), *this, "TrainingDummy3", tile, x, y, z, 0.0, false);
                case 4:
                    return new BuildingObject(getGameMap(), *this, "TrainingDummy4", tile, x, y, z, 0.0, false);
                default:
                    break;
            }
        }
        case ActiveSpotPlace::activeSpotLeft:
        {
            x -= OFFSET_DUMMY;
            std::string meshName = Random::Int(1, 2) > 1 ? TRAINING_SHIELD_2 : TRAINING_SHIELD_1;
            return new BuildingObject(getGameMap(), *this, meshName, tile, x, y, z, 90.0, false);
        }
        case ActiveSpotPlace::activeSpotRight:
        {
            x += OFFSET_DUMMY;
            std::string meshName = Random::Int(1, 2) > 1 ? TRAINING_SHIELD_2 : TRAINING_SHIELD_1;
            return new BuildingObject(getGameMap(), *this, meshName, tile, x, y, z, 270.0, false);
        }
        case ActiveSpotPlace::activeSpotTop:
        {
            y += OFFSET_DUMMY;
            std::string meshName = Random::Int(1, 2) > 1 ? TRAINING_SHIELD_2 : TRAINING_SHIELD_1;
            return new BuildingObject(getGameMap(), *this, meshName, tile, x, y, z, 0.0, false);
        }
        case ActiveSpotPlace::activeSpotBottom:
        {
            y -= OFFSET_DUMMY;
            std::string meshName = Random::Int(1, 2) > 1 ? TRAINING_SHIELD_2 : TRAINING_SHIELD_1;
            return new BuildingObject(getGameMap(), *this, meshName, tile, x, y, z, 180.0, false);
        }
        default:
            break;
    }
    return nullptr;
}

//! \brief Rejects racks without their matching wall and tiles that connect room parts.
void RoomTrainingHall::filterWallActiveSpots(ActiveSpotPlace place, std::vector<Tile*>& tiles)
{
    int dx = 0;
    int dy = 0;
    switch(place)
    {
        case activeSpotLeft: dx = -1; break;
        case activeSpotRight: dx = 1; break;
        case activeSpotTop: dy = 1; break;
        case activeSpotBottom: dy = -1; break;
        default: return;
    }
    for(std::vector<Tile*>::iterator it = tiles.begin(); it != tiles.end();)
    {
        Tile* tile = *it;
        Tile* wall = getGameMap()->getTile(tile->getX() + dx, tile->getY() + dy);
        bool allowed = tile->getCoveringBuilding() == this && wall != nullptr
            && wall->isWallClaimedForSeat(getSeat()) && rackLeavesRoomConnected(tile);
        // A saved layout is restored exactly; later room edits use the placement rules.
        if(mRestoringRackLayout)
            allowed = getBuildingObjectFromTile(tile) != nullptr;
        if(allowed)
            ++it;
        else
            it = tiles.erase(it);
    }
}

//! \brief Tests the room's existing tile adjacency with the proposed rack tile excluded.
bool RoomTrainingHall::rackLeavesRoomConnected(Tile* tile) const
{
    std::set<Tile*> remaining(mCoveredTiles.begin(), mCoveredTiles.end());
    remaining.erase(tile);
    if(remaining.empty())
        return true;
    std::vector<Tile*> toVisit(1, *remaining.begin());
    remaining.erase(remaining.begin());
    while(!toVisit.empty())
    {
        Tile* current = toVisit.back();
        toVisit.pop_back();
        for(Tile* neighbor : current->getAllNeighbors())
        {
            std::set<Tile*>::iterator it = remaining.find(neighbor);
            if(it == remaining.end())
                continue;
            remaining.erase(it);
            toVisit.push_back(neighbor);
        }
    }
    return remaining.empty();
}

//! \brief Updates work spots without rerolling the rack layout read from a save.
void RoomTrainingHall::updateActiveSpots(GameMap* gameMap)
{
    Room::updateActiveSpots(gameMap);
    mRestoringRackLayout = false;
}

//! \brief Saves rack absence or its mesh, position and facing with each room tile.
void RoomTrainingHall::exportTileDataToStream(std::ostream& os, Tile* tile, TileData* tileData) const
{
    Room::exportTileDataToStream(os, tile, tileData);
    if(getGameMap()->isInEditorMode())
        return;
    os << "\tTrainingRack ";
    std::map<Tile*, BuildingObject*>::const_iterator it = mBuildingObjects.find(tile);
    if(it == mBuildingObjects.end() || (it->second->getMeshName() != TRAINING_SHIELD_1
        && it->second->getMeshName() != TRAINING_SHIELD_2))
    {
        os << "none";
        return;
    }
    const BuildingObject& rack = *it->second;
    const Ogre::Vector3& position = rack.getPosition();
    std::streamsize precision = os.precision();
    os << std::setprecision(std::numeric_limits<Ogre::Real>::max_digits10)
        << rack.getMeshName() << " " << position.x << " " << position.y << " " << position.z
        << " " << rack.getRotationAngle();
    os.precision(precision);
}

//! \brief Restores optional rack records verbatim, without changing center target placement.
bool RoomTrainingHall::importTileDataFromStream(std::istream& is, Tile* tile, TileData* tileData)
{
    std::string data;
    std::getline(is, data);
    std::stringstream roomData(data);
    roomData >> std::ws;
    if(!Room::importTileDataFromStream(roomData, tile, tileData))
        return false;
    std::stringstream rackData(data);
    std::string tag;
    while(rackData >> tag)
    {
        if(tag == "TrainingRack")
            break;
    }
    if(tag != "TrainingRack")
        return true;
    std::string mesh;
    if(!(rackData >> mesh))
        return false;
    mRestoringRackLayout = true;
    if(mesh == "none")
        return true;
    // A save written before the training hall had its own shields names the shared wall shields
    if(mesh == LEGACY_SHIELD_1)
        mesh = TRAINING_SHIELD_1;
    else if(mesh == LEGACY_SHIELD_2)
        mesh = TRAINING_SHIELD_2;
    if(mesh != TRAINING_SHIELD_1 && mesh != TRAINING_SHIELD_2)
        return false;
    Ogre::Vector3 position;
    Ogre::Real rotation;
    if(!(rackData >> position.x >> position.y >> position.z >> rotation))
        return false;
    BuildingObject* rack = new BuildingObject(getGameMap(), *this, mesh, tile,
        position.x, position.y, position.z, rotation, false);
    // The map is still loading: the tile set that gives the height of a tile is not known before
    // GameMap::createAllEntities, which also puts every loaded rendered entity on its tile. So the rack is only
    // registered here, without addBuildingObject placing it on its tile.
    mBuildingObjects[tile] = rack;
    getGameMap()->markWallTorchesDirty();
    rack->addToGameMap();
    return true;
}

void RoomTrainingHall::notifyActiveSpotRemoved(ActiveSpotPlace place, Tile* tile)
{
    Room::notifyActiveSpotRemoved(place, tile);

    for(std::pair<Creature* const,Tile*>& p : mCreaturesDummies)
    {
        Tile* tmpTile = p.second;
        if(tmpTile == tile)
        {
            Creature* creature = p.first;
            creature->clearActionQueue();

            // clearActionQueue should have released mCreaturesDummies[creature]. Now, we just need to release the unused dummy
            break;
        }
    }

    std::vector<Tile*>::iterator it = std::find(mUnusedDummies.begin(), mUnusedDummies.end(), tile);
    if(it == mUnusedDummies.end())
    {
        // Dummies are on center tiles only
        OD_ASSERT_TRUE_MSG(place != ActiveSpotPlace::activeSpotCenter, "name=" + getName() + ", tile=" + Tile::displayAsString(tile));
        return;
    }

    mUnusedDummies.erase(it);
}

void RoomTrainingHall::refreshCreaturesDummies()
{
    for(Creature* creature : mCreaturesUsingRoom)
        releaseInteractionPosition(creature);
    mCreaturesDummies.clear();
    mUnusedDummies.clear();
    nbTurnsNoChangeDummies = 0;

    mUnusedDummies.insert(mUnusedDummies.end(), mCentralActiveSpotTiles.begin(), mCentralActiveSpotTiles.end());

    if(mUnusedDummies.size() == 0 || mCreaturesUsingRoom.size() == 0)
        return;

    OD_ASSERT_TRUE_MSG(mUnusedDummies.size() >= mCreaturesUsingRoom.size(),
        "mUnusedDummies.size()=" + Helper::toString(static_cast<int>(mUnusedDummies.size()))
        + "mCreaturesUsingRoom.size()=" + Helper::toString(static_cast<int>(mCreaturesUsingRoom.size())));

    for(Creature* creature : mCreaturesUsingRoom)
    {
        int index = Random::Int(0, mUnusedDummies.size() - 1);
        Tile* tileDummy = mUnusedDummies[index];
        mUnusedDummies.erase(mUnusedDummies.begin() + index);
        mCreaturesDummies[creature] = tileDummy;

        // Set destination to the newly affected dummies if there was a change
        const Ogre::Vector3& creaturePosition = creature->getPosition();
        Ogre::Real wantedX = static_cast<Ogre::Real>(tileDummy->getX());
        Ogre::Real wantedY = static_cast<Ogre::Real>(tileDummy->getY()) - OFFSET_CREATURE;

        if(creaturePosition.x != wantedX ||
           creaturePosition.y != wantedY)
        {
            // We move to the good tile
            std::list<Tile*> pathToDummy = getGameMap()->path(creature, tileDummy);
            if(pathToDummy.empty())
            {
                OD_LOG_ERR("unexpected empty pathToDummy");
                continue;
            }

            std::vector<Ogre::Vector2> path;
            Creature::tileToVector2(pathToDummy, path, true, 0.0);
            // We add the last step to take account of the offset
            Ogre::Vector2 dest(wantedX, wantedY);
            path.push_back(dest);
            creature->setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
        }
    }
}

bool RoomTrainingHall::hasOpenCreatureSpot(Creature* c)
{
    // The level cap of the hall grows with its research
    if (c->getLevel() >= std::round(SkillManager::getResearchValue(getSeat(), SkillType::roomTrainingHall,
        ConfigManager::getSingleton().getRoomConfigUInt32("TrainHallMaxTrainingLevel"), ResearchEffect::LevelCap)))
        return false;

    // Training costs gold, so nobody trains when the treasury is empty (the keeper says so, with the repeat pause)
    if(getSeat()->getGold() <= 0)
    {
        if((getSeat()->getPlayer() != nullptr) && !getSeat()->getPlayer()->getHasLost())
            getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::TrainingNoGold);
        return false;
    }

    // We accept all creatures as soon as there are free dummies
    return mUnusedDummies.size() > 0;
}

bool RoomTrainingHall::addCreatureUsingRoom(Creature* creature)
{
    if(!Room::addCreatureUsingRoom(creature))
        return false;

    int index = Random::Int(0, mUnusedDummies.size() - 1);
    Tile* tileDummy = mUnusedDummies[index];
    mUnusedDummies.erase(mUnusedDummies.begin() + index);
    mCreaturesDummies[creature] = tileDummy;

    const Ogre::Vector3& creaturePosition = creature->getPosition();
    Ogre::Real wantedX = static_cast<Ogre::Real>(tileDummy->getX());
    Ogre::Real wantedY = static_cast<Ogre::Real>(tileDummy->getY()) - OFFSET_CREATURE;
    if(creaturePosition.x != wantedX ||
       creaturePosition.y != wantedY)
    {
        // We move to the good tile
        std::list<Tile*> pathToDummy = getGameMap()->path(creature, tileDummy);
        if(pathToDummy.empty())
        {
            OD_LOG_ERR("unexpected empty pathToDummy");
            return true;
        }

        std::vector<Ogre::Vector2> path;
        Creature::tileToVector2(pathToDummy, path, true, 0.0);
        // We add the last step to take account of the offset
        Ogre::Vector2 dest(wantedX, wantedY);
        path.push_back(dest);
        creature->setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
    }

    return true;
}

void RoomTrainingHall::removeCreatureUsingRoom(Creature* c)
{
    Room::removeCreatureUsingRoom(c);
    std::map<Creature*,Tile*>::iterator it = mCreaturesDummies.find(c);
    if(it == mCreaturesDummies.end())
    {
        OD_LOG_ERR("creature=" + c->getName() + ", room=" + getName());
        return;
    }

    Tile* tileDummy = it->second;
    if(tileDummy == nullptr)
    {
        OD_LOG_ERR("unexpected null tileDummy room=" + getName());
        return;
    }
    mUnusedDummies.push_back(tileDummy);
    mCreaturesDummies.erase(c);
}

void RoomTrainingHall::doUpkeep()
{
    Room::doUpkeep();

    if (mCoveredTiles.empty())
        return;

    // Every creature in training costs gold for each second. When the treasury cannot pay, the
    // training stops until there is gold again
    if(!mCreaturesUsingRoom.empty())
    {
        double costPerSecond = ConfigManager::getSingleton().getRoomConfigDouble("TrainHallCostPerSecond");
        mTrainingGoldDue += costPerSecond * static_cast<double>(mCreaturesUsingRoom.size())
            / ODApplication::turnsPerSecond;
        int32_t goldDue = static_cast<int32_t>(mTrainingGoldDue);
        if(goldDue > 0)
        {
            if(getGameMap()->withdrawFromTreasuries(goldDue, getSeat()))
            {
                mTrainingGoldDue -= static_cast<double>(goldDue);
            }
            else
            {
                mTrainingGoldDue = 0.0;
                // clearActionQueue releases the creature from the room, so we work on a copy
                std::vector<Creature*> creatures = mCreaturesUsingRoom;
                for(Creature* creature : creatures)
                    creature->clearActionQueue();
            }
        }
    }
    else
    {
        mTrainingGoldDue = 0.0;
    }

    // We add a probability to change dummies so that creatures do not use the same during too much time
    if(mCreaturesDummies.size() > 0 && Random::Int(50,150) < ++nbTurnsNoChangeDummies)
        refreshCreaturesDummies();
}

//! \brief A creature trains; the experience per hit follows the training hall research.
bool RoomTrainingHall::useRoom(Creature& creature, bool forced)
{
    std::map<Creature*,Tile*>::iterator it = mCreaturesDummies.find(&creature);
    if(it == mCreaturesDummies.end())
    {
        OD_LOG_ERR("creature=" + creature.getName() + ", room=" + getName());
        return false;
    }

    Tile* tileSpot = it->second;
    Tile* tileCreature = creature.getPositionTile();
    if(tileCreature == nullptr)
    {
        OD_LOG_ERR("room=" + getName() + ", creature=" + creature.getName() + ", pos=" + Helper::toString(creature.getPosition()));
        return false;
    }

    Ogre::Real wantedX = static_cast<Ogre::Real>(tileSpot->getX());
    Ogre::Real wantedY = static_cast<Ogre::Real>(tileSpot->getY()) - OFFSET_CREATURE;

    BuildingObject* ro = getBuildingObjectFromTile(tileSpot);
    if(ro == nullptr)
    {
        OD_LOG_ERR("unexpected null building object");
        return false;
    }
    std::vector<Ogre::Vector2> approach;
    if(!RoomObjectNavigation::workApproach(creature, *ro, {wantedX, wantedY}, {0, 0}, approach))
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

    Ogre::Vector3 walkDirection(ro->getPosition().x - creature.getPosition().x, ro->getPosition().y - creature.getPosition().y, 0);
    walkDirection.normalise();
    creature.setAnimationState(EntityAnimation::attack_anim, false, walkDirection);
    ro->setAnimationState("Triggered", false);
    const CreatureRoomAffinity& creatureRoomAffinity = creature.getDefinition()->getRoomAffinity(getType());
    OD_ASSERT_TRUE_MSG(creatureRoomAffinity.getRoomType() == getType(), "name=" + getName() + ", creature=" + creature.getName()
        + ", creatureRoomAffinityType=" + Helper::toString(static_cast<int>(creatureRoomAffinity.getRoomType())));

    // We add a bonus per wall active spots
    double coef = 1.0 + static_cast<double>(mNumActiveSpots - mCentralActiveSpotTiles.size()) * ConfigManager::getSingleton().getRoomConfigDouble("TrainHallBonusWallActiveSpot");
    double expReceived = creatureRoomAffinity.getEfficiency() * SkillManager::getResearchValue(
        getSeat(), SkillType::roomTrainingHall, ConfigManager::getSingleton().getRoomConfigDouble("TrainHallXpPerAttack"),
        ResearchEffect::XpPerHit);
    expReceived *= coef;
    // A dirty hall teaches less
    expReceived *= getDirtOutputFactor();
    // A creature with a hangover learns less, a relaxed creature (after a lava spa bath) learns more
    expReceived *= creature.getHangoverWorkFactor() * creature.getRelaxWorkFactor();

    // A higher level friend training in the same room teaches the creature
    if(getGameMap()->isRelationshipsEnabled() && creature.canHaveRelationships())
    {
        std::vector<std::pair<std::string, uint32_t> > trainees;
        for(Creature* other : mCreaturesUsingRoom)
        {
            if((other != &creature) && (other->getSeat() == creature.getSeat()) && other->canHaveRelationships())
                trainees.push_back(std::pair<std::string, uint32_t>(other->getName(), other->getLevel()));
        }
        expReceived *= getGameMap()->getCreatureRelationships()->mentoringFactor(creature.getName(),
            creature.getLevel(), trainees);
    }

    creature.receiveExp(expReceived);
    creature.jobDone(ConfigManager::getSingleton().getRoomConfigDouble("TrainHallWakefulnessPerAttack"));
    creature.setJobCooldown(Random::Uint(ConfigManager::getSingleton().getRoomConfigUInt32("TrainHallCooldownHitMin"),
        ConfigManager::getSingleton().getRoomConfigUInt32("TrainHallCooldownHitMax")));
    addUseDirt(creature, tileCreature, "TrainHallDirtPerHit");

    // Creatures of the same keeper training at the same time grow closer
    if(getGameMap()->isRelationshipsEnabled())
    {
        for(Creature* other : mCreaturesUsingRoom)
        {
            if(other != &creature)
                Creature::reportRelationshipEvent(RelationshipEvent::trainingTogether, creature, *other);
        }
    }

    return false;
}
