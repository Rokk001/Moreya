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

#include "rooms/RoomSpa.h"
#include "ODApplication.h"

#include "creatureaction/CreatureActionUseRoom.h"
#include "creatureaction/CreatureActionWalkToTile.h"
#include "entities/BuildingObject.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/PoolAttendantEntity.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/RoomObjectBounds.h"
#include "network/CosmeticEvent.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomTavern.h"
#include "sound/KeeperLines.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/MakeUnique.h"
#include "utils/Random.h"
#include "utils/Translation.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>

const std::string RoomSpaName = "Spa";
const std::string RoomSpaNameKey = "room.spa.name";
const RoomType RoomSpa::mRoomType = RoomType::spa;
const TileVisual RoomSpa::mRoomVisual = TileVisual::spaRoom;

namespace
{
//! \brief Mesh name of the mud on a pool tile (the name used by the navigation catalog).
const std::string& SPA_POOL_MESH = RoomObjectPath::SPA_POOL_MESH;
//! \brief Mesh name of the stone edge of the pool (the name used by the navigation catalog).
const std::string& SPA_RIM_MESH = RoomObjectPath::SPA_RIM_MESH;
//! \brief Mesh name of the pool attendant's chair.
const std::string SPA_CHAIR_MESH = "SpaChair";
//! \brief Mesh name of the springboard.
const std::string SPA_SPRINGBOARD_MESH = "SpaSpringboard";
//! \brief Particle effect script of the steam above a pool tile.
const std::string SPA_STEAM_EFFECT = "SpaSteam";
//! \brief Particle effect script of the mud splash of a landing.
const std::string SPA_SPLASH_EFFECT = "SpaMudSplash";
//! \brief Turns the steam effect of a pool tile runs before it is renewed.
const uint32_t SPA_STEAM_TURNS = 5040;
//! \brief Turns the mud splash effect of a landing runs (its duration is half a second).
const int32_t SPA_SPLASH_TURNS = 1;
//! \brief Sound family of the splash of a landing.
const std::string SOUND_SPLASH = "Rooms/Spa/Splash";
//! \brief Clip of a bather that wades through the mud (built by the renderer from the Walk and Bathe clips).
const std::string SPA_WADE_CLIP = "SpaWade";
//! \brief Clip of a bather that steps over the rim into the pool (built by the renderer, decision 902(3)).
const std::string SPA_STEP_IN_CLIP = "SpaStepIn";
//! \brief Clip of a bather that climbs over the rim out of the pool (built by the renderer, decision 902(3)).
const std::string SPA_STEP_OUT_CLIP = "SpaStepOut";
//! \brief Angles (degrees) that turn the rim piece onto the side +y, -x, -y and +x of its pool tile. The SpaPoolRim mesh
//! lies on the -y edge of its tile (meshBounds -0.575 to -0.425), and the engine turns counter-clockwise: 0 keeps it on
//! -y, 90 puts it on +x, 180 on +y, 270 on -x. The old values (+y 0, -x 90, -y 180, +x 270) put every rim piece on the
//! opposite edge, inside the pool, and left the outer edges bare (decision 837).
const double OBJECT_ANGLE_SIDE_TOP = 180.0;
const double OBJECT_ANGLE_SIDE_LEFT = 270.0;
const double OBJECT_ANGLE_SIDE_BOTTOM = 0.0;
const double OBJECT_ANGLE_SIDE_RIGHT = 90.0;
//! \brief Angle of the chair and of the springboard. Both meshes have their front on +y (the chair: backrest on -y,
//! steps on +y; the springboard: the board reaches out on +y). The chair stands at y - 1 of the pool, so 0 turns its
//! seat to the pool; the springboard stands at y + 1, so 180 lets the board reach over the pool (decision 837).
const double CHAIR_ANGLE = 0.0;
const double SPRINGBOARD_ANGLE = 180.0;
//! \brief Angle of the pool attendant on the chair: his mesh looks along -y, so 180 turns him to the pool (+y).
const double ATTENDANT_ANGLE = 180.0;
//! \brief Largest distance (tiles) at which a bather counts as standing in the middle of its block.
const double CENTRE_EPSILON = 0.01;
//! \brief Angle differences smaller than this (degrees) count as the same angle.
const double ANGLE_EPSILON = 0.5;
//! \brief Line of the room stream with who pays for the bath (0 = keeper, 1 = creature).
const std::string STREAM_TAG_PAYER = "SpaPayer";
//! \brief Line of the room stream with the number of bathers; one line per bather follows.
const std::string STREAM_TAG_BATHERS = "SpaBathers";
//! \brief Line of the room stream with the pool attendant: x, y, state, turns left, turns until his next jump, whether
//! he holds a pool tile and its x and y (everything after the turns left is optional).
const std::string STREAM_TAG_ATTENDANT = "PoolAttendant";

//! \brief Reads a value of the [Tavern] block of global.cfg.
//! \param key The key of the value.
double getTavernValue(const std::string& key)
{
    return ConfigManager::getSingleton().getTavernConfigDouble(key);
}

//! \brief The name of a bather state in the room stream.
//! \param state The state.
std::string batherStateToString(SpaBatherState state)
{
    switch(state)
    {
        case SpaBatherState::reserved:
            return "reserved";
        case SpaBatherState::jumping:
            return "jumping";
        case SpaBatherState::bathing:
            return "bathing";
        case SpaBatherState::sitting:
            return "sitting";
        case SpaBatherState::standing:
            return "standing";
        case SpaBatherState::leaving:
            return "leaving";
    }
    return "reserved";
}

//! \brief Reads the name of a bather state from the room stream.
//! \param token The name.
//! \param state Set to the state when the name is known.
//! \return False for an unknown name.
bool batherStateFromString(const std::string& token, SpaBatherState& state)
{
    if(token == "reserved")
        state = SpaBatherState::reserved;
    else if(token == "jumping")
        state = SpaBatherState::jumping;
    else if(token == "bathing")
        state = SpaBatherState::bathing;
    else if(token == "sitting")
        state = SpaBatherState::sitting;
    else if(token == "standing")
        state = SpaBatherState::standing;
    else if(token == "leaving")
        state = SpaBatherState::leaving;
    else
        return false;

    return true;
}

//! \brief Writes the line of the room stream with the pool attendant.
//! \param os The stream.
//! \param save The state of the attendant.
void writeAttendantLine(std::ostream& os, const PoolAttendantSave& save)
{
    os << STREAM_TAG_ATTENDANT << " " << save.mX << " " << save.mY << " " << PoolAttendantStateNames::toString(save.mState)
       << " " << save.mTurnsLeft << " " << save.mCannonballTurnsLeft << " " << (save.mHasPlace ? 1 : 0) << " "
       << save.mPlaceX << " " << save.mPlaceY;
    if(save.mHasClipTime)
        os << " " << save.mClipTime;
    os << std::endl;
}

//! \brief True when the block contains the tile position.
//! \param block The block.
//! \param x The x of the tile.
//! \param y The y of the tile.
bool blockContains(const SpaBlock& block, int32_t x, int32_t y)
{
    return (x >= block.mX) && (x < block.mX + block.mWidth) && (y >= block.mY) && (y < block.mY + block.mHeight);
}

//! \brief Builds, prices and loads lava spas; registered for RoomType::spa.
class RoomSpaFactory : public RoomFactory
{
    RoomType getRoomType() const override
    { return RoomSpa::mRoomType; }

    TileVisual getVisualType() const override
    { return RoomSpa::mRoomVisual; }

    const std::string& getName() const override
    { return RoomSpaName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomSpaNameKey); }

    int getCostPerTile() const override
    { return ConfigManager::getSingleton().getRoomConfigInt32("SpaCostPerTile"); }

    void checkBuildRoom(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefault(gameMap, RoomSpa::mRoomType, inputManager, inputCommand);
    }

    //! \brief True when the new tiles together with the spa tiles of the seat they join hold a full block of
    //! SpaMinRoomSide x SpaMinRoomSide tiles.
    //! \param gameMap The map.
    //! \param seat The seat that builds.
    //! \param tiles The new tiles.
    bool hasMinimumSize(GameMap* gameMap, Seat* seat, const std::vector<Tile*>& tiles) const
    {
        SpaTileSet resulting;
        for(Tile* tile : tiles)
            resulting.insert(std::make_pair(tile->getX(), tile->getY()));

        // The own spas that border the new tiles (or each other through the new tiles) are part of the room
        std::vector<Room*> spas = gameMap->getRoomsByTypeAndSeat(RoomType::spa, seat);
        bool grown = true;
        while(grown)
        {
            grown = false;
            for(Room* spa : spas)
            {
                bool joins = false;
                bool alreadyIn = true;
                for(Tile* tile : spa->getCoveredTiles())
                {
                    const std::pair<int32_t, int32_t> position(tile->getX(), tile->getY());
                    if(resulting.find(position) == resulting.end())
                        alreadyIn = false;

                    static const int32_t SIDE_DX[] = { 1, -1, 0, 0 };
                    static const int32_t SIDE_DY[] = { 0, 0, 1, -1 };
                    static const uint32_t NB_SIDES = 4;
                    for(uint32_t i = 0; i < NB_SIDES; ++i)
                    {
                        if(resulting.find(std::make_pair(position.first + SIDE_DX[i], position.second + SIDE_DY[i])) != resulting.end())
                            joins = true;
                    }
                }

                if(alreadyIn || !joins)
                    continue;

                for(Tile* tile : spa->getCoveredTiles())
                    resulting.insert(std::make_pair(tile->getX(), tile->getY()));
                grown = true;
            }
        }

        return SpaLayout::hasSquareBlock(resulting,
            static_cast<int32_t>(ConfigManager::getSingleton().getRoomConfigUInt32("SpaMinRoomSide")));
    }

    bool buildRoom(GameMap* gameMap, Player* player, ODPacket& packet) const override
    {
        std::vector<Tile*> tiles;
        if(!getRoomTilesDefault(tiles, gameMap, player, packet))
            return false;

        // A spa needs room for a pool: the building is refused (and nothing is paid) when the room that results has no
        // full block of SpaMinRoomSide x SpaMinRoomSide tiles
        if(!hasMinimumSize(gameMap, player->getSeat(), tiles))
        {
            ServerNotification* serverNotification = new ServerNotification(ServerNotificationType::chatServer, player);
            const std::string side = Helper::toString(ConfigManager::getSingleton().getRoomConfigUInt32("SpaMinRoomSide"));
            const std::string msg = Translation::makeReference("msg.spa.size", {{"width", side}, {"height", side}});
            serverNotification->mPacket << msg << EventShortNoticeType::genericGameInfo;
            ODServer::getSingleton().queueServerNotification(serverNotification);
            gameMap->fireKeeperLine(player, SoundRelativeKeeperStatements::SpaTooSmall);
            return false;
        }

        int32_t pricePerTarget = RoomManager::costPerTile(RoomSpa::mRoomType);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
            return false;

        RoomSpa* room = new RoomSpa(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }

    void checkBuildRoomEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        checkBuildRoomDefaultEditor(gameMap, RoomSpa::mRoomType, inputManager, inputCommand);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomSpa* room = new RoomSpa(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomSpa(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomSpa* room = new RoomSpa(gameMap);
        if(!Room::importRoomFromStream(*room, is))
        {
            OD_LOG_ERR("Error while building a room from the stream");
        }
        return room;
    }

    bool buildRoomOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles, bool noFee =false) const override
    {
        int32_t pricePerTarget = RoomManager::costPerTile(RoomSpa::mRoomType);
        int32_t price = static_cast<int32_t>(tiles.size()) * pricePerTarget;
        if(!noFee)
            if(!gameMap->withdrawFromTreasuries(price, player->getSeat()))
                return false;
        RoomSpa* room = new RoomSpa(gameMap);
        return buildRoomDefault(gameMap, room, player->getSeat(), tiles);
    }
};

// Register the factory
static RoomRegister reg(new RoomSpaFactory);
}

//! \brief Reads the setting from the current owner, so capture immediately uses the new keeper's value.
SpaPayer RoomSpa::getPayer() const
{
    return getSeat() != nullptr ? getSeat()->getSpaPayer() : SpaPayer::keeper;
}

//! \brief Changes the setting shared by every room of this type belonging to the current keeper.
void RoomSpa::setPayer(SpaPayer payer)
{
    if(getSeat() != nullptr)
        getSeat()->setSpaPayer(payer);
}

//! \brief Creates a room whose payer or payout is owned by its keeper.
RoomSpa::RoomSpa(GameMap* gameMap) :
    Room(gameMap),
    mAttendant(nullptr),
    mPendingAttendant(),
    mDroppedCreature(nullptr),
    mDropBlock()
{
    setMeshName("Room");
}

bool RoomSpa::isPoolTile(const Tile* tile)
{
    if(tile == nullptr)
        return false;

    const Room* room = tile->getCoveringRoom();
    if((room == nullptr) || (room->getType() != RoomType::spa))
        return false;

    GameMap* gameMap = tile->getGameMap();
    for(int32_t dx = -1; dx <= 1; ++dx)
    {
        for(int32_t dy = -1; dy <= 1; ++dy)
        {
            const Tile* neighbour = gameMap->getTile(tile->getX() + dx, tile->getY() + dy);
            if((neighbour == nullptr) || (neighbour->getCoveringRoom() != room))
                return false;
        }
    }

    return true;
}

void RoomSpa::sendBathFinished(Creature& creature)
{
    // The post "Relaxed" is written on the client of the keeper of the creature: the cosmetic tavern event of the kind
    // relaxed carries it (no thought bubble belongs to this kind)
    RoomTavern::sendTavernEvent(creature, static_cast<int32_t>(CosmeticTavernKind::relaxed), nullptr);
}

SpaTileSet RoomSpa::getCoveredSet() const
{
    SpaTileSet covered;
    for(Tile* tile : mCoveredTiles)
        covered.insert(std::make_pair(tile->getX(), tile->getY()));

    return covered;
}

SpaTileSet RoomSpa::getPoolSet() const
{
    return SpaLayout::poolTiles(getCoveredSet());
}

bool RoomSpa::getAttendantWalk(const std::pair<int32_t, int32_t>& from, const std::pair<int32_t, int32_t>& to,
    std::vector<std::pair<int32_t, int32_t> >& path) const
{
    const SpaTileSet covered = getCoveredSet();
    return SpaLayout::rimWalk(covered, SpaLayout::poolTiles(covered), from, to, path);
}

bool RoomSpa::getAttendantRound(std::vector<std::pair<int32_t, int32_t> >& path) const
{
    path.clear();
    const SpaTileSet covered = getCoveredSet();
    const SpaTileSet pool = SpaLayout::poolTiles(covered);
    std::pair<int32_t, int32_t> chair;
    if(!SpaLayout::chairTile(pool, chair))
        return false;

    return SpaLayout::attendantRound(covered, pool, chair, path);
}

double RoomSpa::getRimStepLift(GameMap* gameMap, const Ogre::Vector3& position, double& edgeDistance, bool& onPool)
{
    edgeDistance = SpaLayout::HALF_TILE;
    onPool = false;
    if(gameMap == nullptr)
        return 0.0;

    const int32_t x = Helper::round(position.x);
    const int32_t y = Helper::round(position.y);
    Tile* tile = gameMap->getTile(x, y);
    if((tile == nullptr) || (tile->getCoveringRoom() == nullptr) || (tile->getCoveringRoom()->getType() != RoomType::spa))
        return 0.0;

    // The neighbours in the order of SpaLayout::rimStepLift: -y, +x, +y, -x
    static const int32_t SIDE_DX[] = { 0, 1, 0, -1 };
    static const int32_t SIDE_DY[] = { -1, 0, 1, 0 };
    static const int32_t NB_SIDES = 4;
    onPool = isPoolTile(tile);
    bool poolSide[NB_SIDES];
    for(int32_t side = 0; side < NB_SIDES; ++side)
        poolSide[side] = isPoolTile(gameMap->getTile(x + SIDE_DX[side], y + SIDE_DY[side]));

    return SpaLayout::rimStepLift(static_cast<double>(position.x) - static_cast<double>(x),
        static_cast<double>(position.y) - static_cast<double>(y), onPool, poolSide, edgeDistance);
}

SpaTileSet RoomSpa::getTakenSet() const
{
    SpaTileSet taken;
    for(const RoomSpaBather& bather : mBathers)
    {
        for(int32_t dx = 0; dx < bather.mBlock.mWidth; ++dx)
        {
            for(int32_t dy = 0; dy < bather.mBlock.mHeight; ++dy)
                taken.insert(std::make_pair(bather.mBlock.mX + dx, bather.mBlock.mY + dy));
        }
    }

    // The pool tile the pool attendant holds for his jump is taken too
    int32_t attendantX = 0;
    int32_t attendantY = 0;
    if((mAttendant != nullptr) && mAttendant->getPlace(attendantX, attendantY))
        taken.insert(std::make_pair(attendantX, attendantY));

    // A place a saved room keeps for a creature is taken too
    for(std::map<std::string, RoomSpaPendingBather>::const_iterator it = mPendingBathers.begin(); it != mPendingBathers.end(); ++it)
    {
        for(int32_t dx = 0; dx < it->second.mBlock.mWidth; ++dx)
        {
            for(int32_t dy = 0; dy < it->second.mBlock.mHeight; ++dy)
                taken.insert(std::make_pair(it->second.mBlock.mX + dx, it->second.mBlock.mY + dy));
        }
    }

    return taken;
}

std::vector<RoomSpaBather>::iterator RoomSpa::findBatherOf(const Creature* creature)
{
    for(std::vector<RoomSpaBather>::iterator it = mBathers.begin(); it != mBathers.end(); ++it)
    {
        if(it->mCreature == creature)
            return it;
    }

    return mBathers.end();
}

//! \brief Uses the keeper's shared room setting for this operation.
bool RoomSpa::canPay(const Creature& creature) const
{
    const int32_t price = static_cast<int32_t>(std::floor(getTavernValue("BeerPrice") + 0.5));
    if(getPayer() == SpaPayer::keeper)
        return getSeat()->getGold() >= price;

    return creature.getGoldCarried() >= price;
}

//! \brief Uses the keeper's shared room setting for this operation.
bool RoomSpa::payForBath(Creature& creature)
{
    const int32_t price = static_cast<int32_t>(std::floor(getTavernValue("BeerPrice") + 0.5));
    if(getPayer() == SpaPayer::keeper)
        return getGameMap()->withdrawFromTreasuries(price, getSeat());

    if(creature.getGoldCarried() >= price)
    {
        creature.addGoldCarried(-price);
        getGameMap()->addGoldToSeat(price, getSeat()->getId());
        return true;
    }

    return false;
}

bool RoomSpa::canAccept(const Creature& creature) const
{
    if((getSeat() == nullptr) || (creature.getSeat() != getSeat()) || (creature.getDefinition() == nullptr))
        return false;

    if(creature.getDefinition()->isWorker() || mCoveredTiles.empty())
        return false;

    // A running pleasure buff or the lock of the spa (the relaxation) keeps the creature out
    if(!creature.canUsePleasureRoom(PleasureRoomKind::spa))
        return false;

    SpaBlock block;
    if(!SpaLayout::findFreeBlock(getPoolSet(), getTakenSet(), creature.getDefinition()->getBedDim1(),
        creature.getDefinition()->getBedDim2(), block))
        return false;

    return canPay(creature);
}

bool RoomSpa::hasOpenCreatureSpot(Creature* c)
{
    if(c == nullptr)
        return false;

    // A creature the saved room waits for has its place, whatever the others do
    if(mPendingBathers.find(c->getName()) != mPendingBathers.end())
        return true;

    return canAccept(*c);
}

//! \brief Finds a dry, reachable rim tile instead of targeting mud or room walls.
Tile* RoomSpa::getArrivalTile(const Creature& creature)
{
    Tile* start = creature.getPositionTile();
    if(start == nullptr)
        return nullptr;
    Tile* best = nullptr;
    std::size_t bestLength = 0;
    for(Tile* tile : mCoveredTiles)
    {
        if(isPoolTile(tile) || tile == getChairTile() || tile == getSpringboardTile() ||
           !creature.canGoThroughTile(tile))
            continue;
        std::list<Tile*> path = getGameMap()->path(start, tile, &creature, creature.getSeat());
        if((tile != start) && path.empty())
            continue;
        if((best == nullptr) || (path.size() < bestLength))
        {
            best = tile;
            bestLength = path.size();
        }
    }
    return best;
}

//! \brief A keeper drop on the mud or on the rim requests a complete normally priced bath at the free place nearest to
//! the drop after the drop stun, whatever the mood, a pleasure buff or the lock of the spa (Mario 2026-11-17, answer to
//! Q7). Without a free place of its size the creature leaves as from every other room.
void RoomSpa::creatureDropped(Creature& creature)
{
    Tile* tile = creature.getPositionTile();
    SpaBlock block;
    if((tile != nullptr) && canAcceptDrop(creature, *tile, block))
    {
        // The use of the room reserves the place in addCreatureUsingRoom, which runs while the action is created
        mDroppedCreature = &creature;
        mDropBlock = block;
        creature.pushAction(Utils::make_unique<CreatureActionUseRoom>(creature, *this, true));
        mDroppedCreature = nullptr;
        return;
    }
    Room::creatureDropped(creature);
}

//! \brief Admits a dropped creature like canAccept, but without the pleasure buff and the lock of the spa, and finds the
//! free place nearest to the drop.
bool RoomSpa::canAcceptDrop(const Creature& creature, const Tile& tile, SpaBlock& block) const
{
    if((getSeat() == nullptr) || (creature.getSeat() != getSeat()) || (creature.getDefinition() == nullptr))
        return false;

    if(creature.getDefinition()->isWorker() || (getCoveredTileAt(std::make_pair(tile.getX(), tile.getY())) == nullptr))
        return false;

    // A running pleasure buff or the lock of the spa does not keep a dropped creature out (answer to Q7)
    if(!SpaLayout::findDropBlock(getPoolSet(), getTakenSet(), creature.getDefinition()->getBedDim1(),
        creature.getDefinition()->getBedDim2(), std::make_pair(tile.getX(), tile.getY()), block))
        return false;

    return canPay(creature);
}

//! \brief A bath already assigned to this room survives routine needs and mood recovery.
bool RoomSpa::keepGuestUntilItLeft(Creature& creature)
{
    return findBatherOf(&creature) != mBathers.end();
}

//! \brief Reserves a bathing place and restores paid transitions without taking payment twice.
bool RoomSpa::addCreatureUsingRoom(Creature* creature)
{
    if(creature == nullptr)
        return false;

    // The place the creature had when the room was saved, or the first free place of its bed size
    RoomSpaBather bather(creature);
    bool fromSave = false;
    std::map<std::string, RoomSpaPendingBather>::iterator pending = mPendingBathers.find(creature->getName());
    if(pending != mPendingBathers.end())
    {
        bather.mBlock = pending->second.mBlock;
        bather.mState = pending->second.mState;
        bather.mTurnsDone = pending->second.mTurnsDone;
        bather.mTransitionTurns = pending->second.mTransitionTurns;
        bather.mJump = pending->second.mJump;
        fromSave = true;
    }
    else if((creature == mDroppedCreature) && SpaLayout::isBlockFree(getPoolSet(), getTakenSet(), mDropBlock))
    {
        // A creature the keeper dropped bathes at the place nearest to the drop
        bather.mBlock = mDropBlock;
    }
    else if(!SpaLayout::findFreeBlock(getPoolSet(), getTakenSet(), creature->getDefinition()->getBedDim1(),
        creature->getDefinition()->getBedDim2(), bather.mBlock))
    {
        return false;
    }

    if(!Room::addCreatureUsingRoom(creature))
        return false;

    if(fromSave)
    {
        mPendingBathers.erase(pending);
    }
    else
    {
        // One bath in SpaCannonballChance starts with a jump from the springboard, when it can be reached; a creature
        // dropped on the rim steps into the pool from where it landed
        Tile* springboard = getSpringboardTile();
        Tile* creatureTile = creature->getPositionTile();
        if((creature != mDroppedCreature) && !isPoolTile(creatureTile) && (springboard != nullptr) &&
           (creatureTile != nullptr) &&
           (Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getRoomConfigDouble("SpaCannonballChance")) &&
           getGameMap()->pathExists(creature, creatureTile, springboard))
        {
            bather.mJump = true;
        }
    }

    // A jump that was running when the room was saved goes on: the arc is worked out again from the springboard and the
    // place and moved to the saved turn (the saved value of a jumping bather is the number of turns that were left). A
    // save without a springboard or without turns left lands the bather in the middle of its place at once.
    if(fromSave && (bather.mState == SpaBatherState::jumping))
    {
        Tile* springboard = getSpringboardTile();
        const uint32_t turnsLeft = static_cast<uint32_t>(std::max(0.0, bather.mTurnsDone));
        if((springboard == nullptr) || (turnsLeft == 0))
        {
            creature->setPosition(getBlockCentre(bather));
        }
        else
        {
            creature->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(springboard->getX()),
                static_cast<Ogre::Real>(springboard->getY()), 0.0f));
            creature->startJump(getBlockCentre(bather));
            creature->resumeJump(turnsLeft);
        }
        bather.mTurnsDone = 0.0;
    }

    mBathers.push_back(bather);
    creature->setSpaBathing(true);
    if(fromSave && (bather.mState == SpaBatherState::bathing))
    {
        creature->setSpaBathing(true);
        creature->setAnimationState(EntityAnimation::bathe_anim, true, Ogre::Vector3::ZERO, false);
    }
    else if(fromSave && ((bather.mState == SpaBatherState::sitting) || (bather.mState == SpaBatherState::standing)))
    {
        creature->setSpaBathing(true);
        creature->setTimedAnimationState(bather.mState == SpaBatherState::sitting ? "SpaSit" : "SpaStand",
            std::max(0.001, bather.mTransitionTurns / ODApplication::turnsPerSecond), false, Ogre::Vector3::ZERO, false);
    }

    return true;
}

void RoomSpa::removeCreatureUsingRoom(Creature* creature)
{
    Room::removeCreatureUsingRoom(creature);

    std::vector<RoomSpaBather>::iterator it = findBatherOf(creature);
    if(it == mBathers.end())
        return;

    // The place goes first: the creature may be on its way out of the game (dead, removed), so it is not touched
    // here except for the end of a jump and its pleasure visit. The mood it gained stays; a bath that is broken off
    // gives the pleasure buff and closes the spa like a finished one, but no refund.
    if(it->mState == SpaBatherState::jumping)
        creature->cancelJump();

    creature->setSpaBathing(false);
    const bool done = it->mDone;
    mBathers.erase(it);
    if(!done)
        finishBrokenVisit(*creature);
}

bool RoomSpa::shouldStopUseIfHungrySleepy(Creature& creature, bool forced)
{
    std::vector<RoomSpaBather>::iterator it = findBatherOf(&creature);
    if(it == mBathers.end())
        return true;

    return it->mState == SpaBatherState::reserved;
}

bool RoomSpa::shouldNotUseIfBadMood(Creature& creature, bool forced)
{
    return false;
}

Ogre::Vector3 RoomSpa::getBlockCentre(const RoomSpaBather& bather)
{
    return Ogre::Vector3(
        static_cast<Ogre::Real>(bather.mBlock.mX) + static_cast<Ogre::Real>(bather.mBlock.mWidth - 1) * 0.5f,
        static_cast<Ogre::Real>(bather.mBlock.mY) + static_cast<Ogre::Real>(bather.mBlock.mHeight - 1) * 0.5f,
        0.0f);
}

Tile* RoomSpa::getCoveredTileAt(const std::pair<int32_t, int32_t>& position) const
{
    Tile* tile = getGameMap()->getTile(position.first, position.second);
    if((tile == nullptr) || (std::find(mCoveredTiles.begin(), mCoveredTiles.end(), tile) == mCoveredTiles.end()))
        return nullptr;

    return tile;
}

Tile* RoomSpa::getSpringboardTile() const
{
    std::pair<int32_t, int32_t> position;
    if(!SpaLayout::springboardTile(getPoolSet(), position))
        return nullptr;

    return getCoveredTileAt(position);
}

Tile* RoomSpa::getChairTile() const
{
    std::pair<int32_t, int32_t> position;
    if(!SpaLayout::chairTile(getPoolSet(), position))
        return nullptr;

    return getCoveredTileAt(position);
}

bool RoomSpa::hasBatherInPool() const
{
    for(const RoomSpaBather& bather : mBathers)
    {
        // Only a guest who is bathing in the pool counts; one that still jumps has not arrived in the mud yet
        if(!bather.mDone && (bather.mState == SpaBatherState::bathing))
            return true;
    }

    return false;
}

bool RoomSpa::findAttendantPlace(int32_t& x, int32_t& y) const
{
    SpaBlock block;
    if(!SpaLayout::findFreeBlock(getPoolSet(), getTakenSet(), 1, 1, block))
        return false;

    x = block.mX;
    y = block.mY;
    return true;
}

bool RoomSpa::isPoolPosition(int32_t x, int32_t y) const
{
    const SpaTileSet pool = getPoolSet();
    return pool.find(std::make_pair(x, y)) != pool.end();
}

void RoomSpa::playSplashAt(int32_t x, int32_t y)
{
    Tile* tile = getCoveredTileAt(std::make_pair(x, y));
    if(tile == nullptr)
        return;

    // The splash is an effect of the mud piece of the tile, like the steam
    std::map<Tile*, BuildingObject*>::iterator it = mBuildingObjects.find(tile);
    if((it != mBuildingObjects.end()) && (it->second->getMeshName() == SPA_POOL_MESH))
    {
        it->second->addParticleEffect(SPA_SPLASH_EFFECT, SPA_SPLASH_TURNS);
        it->second->fireRefresh();
    }
    playSoundAt(tile, SOUND_SPLASH);
}

bool RoomSpa::isInBlock(const Creature& creature, const SpaBlock& block)
{
    const Tile* tile = creature.getPositionTile();
    if(tile == nullptr)
        return false;

    return blockContains(block, tile->getX(), tile->getY());
}

bool RoomSpa::isBatherDisturbed(const Creature& creature)
{
    if(!creature.getIsOnMap() || !creature.isAlive() || creature.isKo() || creature.isBeingDragged())
        return true;

    return creature.isActionInList(CreatureActionType::fight) ||
        creature.isActionInList(CreatureActionType::fightFriendly) ||
        creature.isActionInList(CreatureActionType::flee);
}

//! \brief Runs arrival and exit movement while upkeep counts seated and transition time.
bool RoomSpa::useRoom(Creature& creature, bool forced)
{
    std::vector<RoomSpaBather>::iterator it = findBatherOf(&creature);
    if(it == mBathers.end())
    {
        // The bath was broken off (fight, flight): the use of the room ends
        creature.popAction();
        return true;
    }

    if(creature.getPositionTile()->getCoveringRoom() != this)
    {
        Tile* arrival = getArrivalTile(creature);
        if((arrival == nullptr) || !creature.setDestination(arrival))
        {
            creature.popAction();
            return true;
        }
        return false;
    }

    switch(it->mState)
    {
        case SpaBatherState::reserved:
            return walkToPlace(creature, *it);
        case SpaBatherState::bathing:
        {
            // The room counts the bath in doUpkeep; the bather leaves when it is over
            if(!it->mDone)
                return false;

            creature.popAction();
            return true;
        }
        case SpaBatherState::leaving:
        {
            Tile* rim = getArrivalTile(creature);
            if(rim == nullptr)
                return false;
            const Ogre::Vector3 destination(rim->getX(), rim->getY(), 0.0f);
            if((creature.getPosition() - destination).squaredLength() > CENTRE_EPSILON * CENTRE_EPSILON)
            {
                walkBather(creature, rim, destination);
                return false;
            }
            finishBath(*it);
            creature.popAction();
            return true;
        }
        default:
            // jumping is run by doUpkeep
            return false;
    }
}

//! \brief Traverses checked room tiles at the normal walking speed, never teleporting through a wall, and splits the way
//! into legs on the rim, in the mud and over the rim, so that the bather steps into and out of the pool (decision
//! 902(3)).
bool RoomSpa::walkBather(Creature& creature, Tile* target, const Ogre::Vector3& endpoint)
{
    if(creature.isMoving())
        return true;
    Tile* here = creature.getPositionTile();
    if((here == nullptr) || (target == nullptr))
        return false;
    SpaTileSet passable;
    for(Tile* tile : mCoveredTiles)
    {
        if(creature.canGoThroughTile(tile) && ((tile != getChairTile() && tile != getSpringboardTile()) || tile == here))
            passable.insert(std::make_pair(tile->getX(), tile->getY()));
    }
    const SpaTileSet pool = getPoolSet();
    std::vector<std::pair<int32_t, int32_t> > steps;
    if(!SpaLayout::rimWalk(passable, pool, std::make_pair(here->getX(), here->getY()),
        std::make_pair(target->getX(), target->getY()), steps, SpaLayout::RIM_CROSSING_COST))
        return false;

    // The next leg stays on the rim or in the mud, or is the one step over the rim
    SpaLayout::BathLeg leg = SpaLayout::BathLeg::rim;
    const std::size_t legSteps = SpaLayout::nextBathLeg(pool, std::make_pair(here->getX(), here->getY()), steps, leg);
    std::vector<Ogre::Vector2> path;
    // Starting at the tile centre prevents a diagonal from a hand drop cutting a solid corner.
    path.push_back(Ogre::Vector2(here->getX(), here->getY()));
    for(std::size_t i = 0; i < legSteps; ++i)
        path.push_back(Ogre::Vector2(steps[i].first, steps[i].second));
    // The leg that reaches the target ends at the endpoint; the other legs end in the middle of their last tile
    if(legSteps == steps.size())
        path.push_back(Ogre::Vector2(endpoint.x, endpoint.y));

    // The step clips lift the bather over the rim and let it sink into the mud behind it (see Creature::update)
    std::string walkClip = EntityAnimation::walk_anim;
    std::string endClip = EntityAnimation::idle_anim;
    switch(leg)
    {
        case SpaLayout::BathLeg::wade:
            walkClip = SPA_WADE_CLIP;
            break;
        case SpaLayout::BathLeg::stepIn:
            walkClip = SPA_STEP_IN_CLIP;
            endClip = SPA_WADE_CLIP;
            break;
        case SpaLayout::BathLeg::stepOut:
            walkClip = SPA_STEP_OUT_CLIP;
            break;
        case SpaLayout::BathLeg::rim:
            break;
    }
    creature.setWalkPath(walkClip, endClip, true, false, path, false, true);
    creature.pushAction(Utils::make_unique<CreatureActionWalkToTile>(creature));
    return true;
}

//! \brief Walks via the rim into the assigned place and starts one paid settling transition.
bool RoomSpa::walkToPlace(Creature& creature, RoomSpaBather& bather)
{
    Tile* springboard = bather.mJump ? getSpringboardTile() : nullptr;
    if(springboard != nullptr)
    {
        // Walk to the springboard. The board is furniture, so the walk may end next to it: a creature that has stopped
        // on the tile of the springboard or on a tile next to it stands there.
        const Tile* here = creature.getPositionTile();
        const bool atBoard = (here != nullptr) && (here == springboard ||
            ((std::abs(here->getX() - springboard->getX()) + std::abs(here->getY() - springboard->getY()) == 1) &&
             !isPoolTile(here) &&
             !creature.isMoving()));
        if(!atBoard)
        {
            if(!creature.isMoving() && !creature.setDestination(springboard))
            {
                creature.popAction();
                return true;
            }
            return false;
        }

        // On the springboard the creature jumps into the middle of its place; the bath is paid at the landing
        bather.mState = SpaBatherState::jumping;
        bather.mTurnsDone = 0.0;
        creature.startJump(getBlockCentre(bather));
        return false;
    }

    // Without a reachable springboard the bather simply walks to its place
    bather.mJump = false;
    const Ogre::Vector3 centre = getBlockCentre(bather);
    const Ogre::Vector3 position = creature.getPosition();
    const Ogre::Real distance = Ogre::Vector2(position.x - centre.x, position.y - centre.y).length();
    if(distance > CENTRE_EPSILON)
    {
        // On a tile of the block: the last steps lead to the middle of the block.
        Tile* anchor = getGameMap()->getTile(bather.mBlock.mX, bather.mBlock.mY);
        if(!walkBather(creature, anchor, centre))
        {
            creature.popAction();
            return true;
        }
        return false;
    }

    // In the middle of the place: the bath is paid and starts; a payment that fails now ends the visit
    if(!payForBath(creature))
    {
        creature.popAction();
        return true;
    }

    sitDown(bather);
    return false;
}

//! \brief Settles the paid guest for a random 3-5 seconds before its full seated bath.
void RoomSpa::sitDown(RoomSpaBather& bather)
{
    bather.mState = SpaBatherState::sitting;
    bather.mTransitionTurns = Random::Double(3.0, 5.0) * ODApplication::turnsPerSecond;
    bather.mTurnsDone = 0.0;
    bather.mCreature->setSpaBathing(true);
    bather.mCreature->setTimedAnimationState("SpaSit", bather.mTransitionTurns / ODApplication::turnsPerSecond,
        false, Ogre::Vector3::ZERO, false);
}

//! \brief Starts seated mood gain only after the settling transition has finished.
void RoomSpa::startBath(RoomSpaBather& bather)
{
    bather.mState = SpaBatherState::bathing;
    bather.mTurnsDone = 0.0;
    bather.mCreature->setSpaBathing(true);

    // The pleasure visit starts with the jump of the bath, SpaMoodJump; the turns of the bath add SpaMoodPerTurn
    bather.mCreature->beginPleasureVisit(PleasureRoomKind::spa);
    bather.mCreature->addSpaMood(ConfigManager::getSingleton().getRoomConfigDouble("SpaMoodJump"));
    bather.mCreature->setAnimationState(EntityAnimation::bathe_anim, true, Ogre::Vector3::ZERO, false);
}

//! \brief Charges a landing once and settles the guest before its seated bath.
bool RoomSpa::landJump(RoomSpaBather& bather)
{
    Creature* creature = bather.mCreature;
    creature->addParticleEffect(SPA_SPLASH_EFFECT, SPA_SPLASH_TURNS);
    playSoundAt(creature->getPositionTile(), SOUND_SPLASH);

    // A jumper pays when it lands. A bather in the state bathing was paid before, so a saved bath is never paid twice.
    if(!payForBath(*creature))
        return false;

    sitDown(bather);
    return true;
}

void RoomSpa::finishBath(RoomSpaBather& bather)
{
    Creature* creature = bather.mCreature;

    // The pleasure buff and the lock of the spa (the relaxation) last as long as the research level of the keeper
    // allows; a hangover ends at once and the creature carries mud out of the pool. The bath does not clean the
    // creature.
    const ConfigManager& config = ConfigManager::getSingleton();
    const double relaxTurns = getRelaxTurns();
    creature->finishPleasureVisit(PleasureRoomKind::spa, relaxTurns, relaxTurns, true);
    creature->setRelaxTurns(std::max(creature->getRelaxTurns(), relaxTurns));
    creature->setHangoverTurns(0.0);
    creature->setSpaMudTilesLeft(static_cast<int32_t>(config.getRoomConfigUInt32("SpaMudTrailTiles")));
    sendBathFinished(*creature);
    bather.mDone = true;
    creature->setSpaBathing(false);
    creature->setAnimationState(EntityAnimation::idle_anim, true);
}

double RoomSpa::getRelaxTurns() const
{
    return SkillManager::getResearchValue(getSeat(), SkillType::roomSpa,
        ConfigManager::getSingleton().getRoomConfigDouble("SpaRelaxTurns"), ResearchEffect::RelaxTime);
}

void RoomSpa::finishBrokenVisit(Creature& creature)
{
    const double relaxTurns = getRelaxTurns();
    creature.finishPleasureVisit(PleasureRoomKind::spa, relaxTurns, relaxTurns, false);
}

void RoomSpa::playSoundAt(Tile* tile, const std::string& family)
{
    if(tile == nullptr)
        return;

    for(Seat* seat : tile->getSeatsWithVision())
    {
        if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::playSpatialSound, seat->getPlayer());
        serverNotification->mPacket << family << tile->getX() << tile->getY();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void RoomSpa::doUpkeep()
{
    Room::doUpkeep();

    if(!getIsOnServerMap())
        return;

    resumeLoadedBathers();
    releaseBathersOnLostTiles();
    abortDisturbedBathers();
    upkeepBathers();
    upkeepSteam();
}

//! \brief Counts a full seated bath separately from sitting, standing and distance-based walking.
void RoomSpa::upkeepBathers()
{
    const double moodPerTurn = ConfigManager::getSingleton().getRoomConfigDouble("SpaMoodPerTurn");
    const double bathTurns = ConfigManager::getSingleton().getRoomConfigDouble("SpaBathTurns");
    std::vector<Creature*> unpaid;
    for(RoomSpaBather& bather : mBathers)
    {
        switch(bather.mState)
        {
            case SpaBatherState::sitting:
            case SpaBatherState::standing:
            {
                bather.mTransitionTurns -= 1.0;
                if(bather.mTransitionTurns > 0.0)
                    break;
                if(bather.mState == SpaBatherState::sitting)
                    startBath(bather);
                else
                {
                    bather.mState = SpaBatherState::leaving;
                    bather.mCreature->setAnimationState(EntityAnimation::idle_anim, true);
                }
                break;
            }
            case SpaBatherState::jumping:
            {
                bather.mCreature->continueJump();
                if(!bather.mCreature->isJumping() && !landJump(bather))
                    unpaid.push_back(bather.mCreature);
                break;
            }
            case SpaBatherState::bathing:
            {
                if(bather.mDone)
                    break;

                // The bath ends in the turn in which the counted turns reach SpaBathTurns
                bather.mCreature->addSpaMood(moodPerTurn);
                bather.mTurnsDone += 1.0;
                if(bather.mTurnsDone >= bathTurns)
                {
                    bather.mState = SpaBatherState::standing;
                    bather.mTransitionTurns = Random::Double(3.0, 5.0) * ODApplication::turnsPerSecond;
                    bather.mCreature->setTimedAnimationState("SpaStand", bather.mTransitionTurns / ODApplication::turnsPerSecond,
                        false, Ogre::Vector3::ZERO, false);
                }
                break;
            }
            default:
                break;
        }
    }

    // A jumper that cannot pay at the landing gives its place back and ends the visit without a bath. Clearing the
    // actions releases the places, so it is done after the loop.
    for(Creature* creature : unpaid)
        creature->clearActionQueue();
}

//! \brief Aborts disturbed visits while allowing a reserved keeper-drop bath to wait for its drop stun.
void RoomSpa::abortDisturbedBathers()
{
    // A fight, a flight, a knock-out or a hand that takes a bather away ends its bath: the mood it gained stays, it
    // gets the pleasure buff and the closed spa of a visit that gained mood, but no refund
    std::vector<RoomSpaBather>::iterator it = mBathers.begin();
    while(it != mBathers.end())
    {
        // A keeper drop starts with its ordinary stun; the reserved bath waits for recovery.
        if(!it->mDone && isBatherDisturbed(*it->mCreature) &&
           !((it->mState == SpaBatherState::reserved) && it->mCreature->isKo() && it->mCreature->isAlive() &&
             it->mCreature->getIsOnMap() && !it->mCreature->isBeingDragged()))
        {
            if(it->mState == SpaBatherState::jumping)
                it->mCreature->cancelJump();

            it->mCreature->setSpaBathing(false);
            Creature* disturbed = it->mCreature;
            it = mBathers.erase(it);
            finishBrokenVisit(*disturbed);
            continue;
        }
        ++it;
    }
}

void RoomSpa::releaseBathersOnLostTiles()
{
    std::vector<Creature*> lost;
    for(const RoomSpaBather& bather : mBathers)
    {
        for(int32_t dx = 0; dx < bather.mBlock.mWidth; ++dx)
        {
            for(int32_t dy = 0; dy < bather.mBlock.mHeight; ++dy)
            {
                if(getCoveredTileAt(std::make_pair(bather.mBlock.mX + dx, bather.mBlock.mY + dy)) == nullptr)
                {
                    if(std::find(lost.begin(), lost.end(), bather.mCreature) == lost.end())
                        lost.push_back(bather.mCreature);
                }
            }
        }
    }

    // Clearing the actions releases the places, so the bathers are handled after the loop
    for(Creature* creature : lost)
        creature->clearActionQueue();
}

void RoomSpa::resumeLoadedBathers()
{
    if(mPendingBathers.empty())
        return;

    // The creatures take their saved places again; the use of the room binds them in addCreatureUsingRoom
    std::vector<std::string> names;
    for(std::map<std::string, RoomSpaPendingBather>::iterator it = mPendingBathers.begin(); it != mPendingBathers.end(); ++it)
        names.push_back(it->first);

    for(const std::string& name : names)
    {
        Creature* creature = getGameMap()->getCreature(name);
        if((creature == nullptr) || !creature->isAlive() || !creature->getIsOnMap() || (creature->getSeat() != getSeat()))
            continue;

        if(!creature->isActionInList(CreatureActionType::useRoom))
            creature->pushAction(Utils::make_unique<CreatureActionUseRoom>(*creature, *this, false));
    }

    // A place whose creature did not come back is free again
    mPendingBathers.clear();
}

void RoomSpa::upkeepSteam()
{
    std::map<Tile*, uint32_t>::iterator it = mSteamTurnsLeft.begin();
    while(it != mSteamTurnsLeft.end())
    {
        std::map<Tile*, BuildingObject*>::iterator object = mBuildingObjects.find(it->first);
        if((object == mBuildingObjects.end()) || (object->second->getMeshName() != SPA_POOL_MESH))
        {
            mSteamTurnsLeft.erase(it++);
            continue;
        }

        if(it->second > 0)
            --it->second;

        if(it->second == 0)
        {
            object->second->addParticleEffect(SPA_STEAM_EFFECT, SPA_STEAM_TURNS);
            object->second->fireRefresh();
            it->second = SPA_STEAM_TURNS;
        }
        ++it;
    }
}

//! \brief Creates a spa without changing the keeper's shared bath payer.
void RoomSpa::setupRoom(const std::string& name, Seat* seat, const std::vector<Tile*>& tiles)
{
    Room::setupRoom(name, seat, tiles);

    // The keeper supplies the bath payer, including the default for computer keepers.
}

//! \brief Merges pool state without changing the keeper's shared payer.
void RoomSpa::absorbRoom(Room* r)
{
    if(r->getType() != getType())
    {
        OD_LOG_ERR("Trying to merge incompatible rooms: " + getName() + ", type=" + RoomManager::getRoomNameFromRoomType(getType()) + ", with " + r->getName() + ", type=" + RoomManager::getRoomNameFromRoomType(r->getType()));
        return;
    }

    // The room objects can move between pools; the payer remains shared by the keeper.
    RoomSpa* other = static_cast<RoomSpa*>(r);

    // The rim pieces of the other room go away; updateActiveSpots puts the right ones around the merged pool
    other->removeRimObjects();
    mSteamTurnsLeft.insert(other->mSteamTurnsLeft.begin(), other->mSteamTurnsLeft.end());
    other->mSteamTurnsLeft.clear();

    // The room without an attendant takes the one of the other; two attendants are one too many, so the other's goes.
    // updateActiveSpots puts the attendant on the chair of the merged pool.
    if((mAttendant == nullptr) && (other->mAttendant != nullptr))
    {
        mAttendant = other->mAttendant;
        other->mAttendant = nullptr;
        mAttendant->setRoom(this, mAttendant->getChairTile());
    }
    else
    {
        other->removeAttendant();
    }

    // The bathers of the other room go on with their bath: place, state and progress move over and their room action
    // is bound to this room, so the base class does not send them away. A bather without a room action stays with the
    // other room and is released by the base class.
    std::vector<Creature*> otherUsers = other->mCreaturesUsingRoom;
    for(Creature* bather : otherUsers)
    {
        CreatureActionUseRoom* useRoom = nullptr;
        for(const std::unique_ptr<CreatureAction>& action : bather->getActions())
        {
            if(action->getType() != CreatureActionType::useRoom)
                continue;

            CreatureActionUseRoom* candidate = static_cast<CreatureActionUseRoom*>(action.get());
            if(candidate->getRoom() == other)
                useRoom = candidate;
        }

        std::vector<RoomSpaBather>::iterator place = other->findBatherOf(bather);
        if((useRoom == nullptr) || (place == other->mBathers.end()))
            continue;

        mBathers.push_back(*place);
        other->mBathers.erase(place);
        mCreaturesUsingRoom.push_back(bather);
        other->mCreaturesUsingRoom.erase(std::find(other->mCreaturesUsingRoom.begin(), other->mCreaturesUsingRoom.end(), bather));
        useRoom->changeRoom(*this);
    }
    mPendingBathers.insert(other->mPendingBathers.begin(), other->mPendingBathers.end());
    other->mPendingBathers.clear();

    Room::absorbRoom(r);
}

//! \brief Moves the attendant while the receiving spa uses its current keeper's payer.
void RoomSpa::splitRoom(Room& newRoom, const std::vector<Tile*>& tiles)
{
    if(newRoom.getType() != getType())
        return;

    // The room that gets the tiles reads its own keeper's payer, also when the seat changes.
    RoomSpa& newSpa = static_cast<RoomSpa&>(newRoom);

    // The pool attendant goes with the chair: when its tile changes rooms, he changes owner with it
    if((mAttendant != nullptr) && (std::find(tiles.begin(), tiles.end(), mAttendant->getChairTile()) != tiles.end()))
    {
        newSpa.mAttendant = mAttendant;
        mAttendant = nullptr;
        newSpa.mAttendant->setRoom(&newSpa, newSpa.mAttendant->getChairTile());
    }
}

bool RoomSpa::removeCoveredTile(Tile* t)
{
    if(!Room::removeCoveredTile(t))
        return false;

    // A bather on the tile, or with a place on it, stops. Clearing its actions releases it from the room, so we work
    // on a copy.
    std::vector<Creature*> bathers = mCreaturesUsingRoom;
    for(Creature* bather : bathers)
    {
        std::vector<RoomSpaBather>::iterator place = findBatherOf(bather);
        const bool hasPlaceOnTile = (place != mBathers.end()) && blockContains(place->mBlock, t->getX(), t->getY());
        if((bather->getPositionTile() == t) || hasPlaceOnTile)
            bather->clearActionQueue();
    }

    return true;
}

void RoomSpa::removeFromGameMap(GameMap* gameMap)
{
    removeAttendant();
    removeRimObjects();
    mSteamTurnsLeft.clear();
    Room::removeFromGameMap(gameMap);
}

void RoomSpa::removeRimObjects()
{
    for(RoomSpaRim& rim : mRimObjects)
    {
        rim.mObject->removeFromGameMap();
        rim.mObject->deleteYourself();
    }
    mRimObjects.clear();
}

void RoomSpa::removeAttendant()
{
    if(mAttendant == nullptr)
        return;

    mAttendant->removeFromRoom();
    mAttendant = nullptr;
}

void RoomSpa::placeAttendant()
{
    // A room without a chair has no attendant; when the chair moved, he is spawned again on the new one
    Tile* chair = getChairTile();
    if(chair == nullptr)
    {
        removeAttendant();
        return;
    }

    if((mAttendant != nullptr) && (mAttendant->getChairTile() != chair))
        removeAttendant();

    if(mAttendant != nullptr)
        return;

    mAttendant = PoolAttendantEntity::spawnOnChair(getGameMap(), this, chair, static_cast<Ogre::Real>(ATTENDANT_ANGLE));
    if((mAttendant != nullptr) && mPendingAttendant.mPresent)
        mAttendant->restoreFromSave(mPendingAttendant.mSave);

    mPendingAttendant = RoomSpaPendingAttendant();
}

void RoomSpa::addPoolObject(Tile* tile, GameMap* gameMap)
{
    BuildingObject* object = new BuildingObject(gameMap, *this, SPA_POOL_MESH, *tile, 0.0, false);
    addBuildingObject(tile, object, gameMap);
    object->createMesh();

    // The steam rises from every pool tile and is renewed when it runs out
    object->addParticleEffect(SPA_STEAM_EFFECT, SPA_STEAM_TURNS);
    object->fireRefresh();
    mSteamTurnsLeft[tile] = SPA_STEAM_TURNS;
}

void RoomSpa::updateTileObject(Tile* tile, const std::string& meshName, double angle, GameMap* gameMap)
{
    std::map<Tile*, BuildingObject*>::iterator it = mBuildingObjects.find(tile);
    if(it != mBuildingObjects.end())
    {
        const bool sameAngle = std::abs(static_cast<double>(it->second->getRotationAngle()) - angle) < ANGLE_EPSILON;
        if((it->second->getMeshName() == meshName) && sameAngle)
        {
            // A pool piece that came over from another room (a takeover) has no steam timer yet
            if((meshName == SPA_POOL_MESH) && (mSteamTurnsLeft.find(tile) == mSteamTurnsLeft.end()))
                mSteamTurnsLeft[tile] = SPA_STEAM_TURNS;
            return;
        }

        removeBuildingObject(tile);
        mSteamTurnsLeft.erase(tile);
    }

    if(meshName.empty())
        return;

    if(meshName == SPA_POOL_MESH)
    {
        addPoolObject(tile, gameMap);
        return;
    }

    BuildingObject* object = new BuildingObject(gameMap, *this, meshName, *tile, angle, false);
    addBuildingObject(tile, object, gameMap);
    object->createMesh();
}

void RoomSpa::updateRimObjects(const SpaTileSet& pool, GameMap* gameMap)
{
    // Every side of a pool tile that borders a tile outside the pool gets a rim piece, turned to that side
    static const int32_t SIDE_DX[] = { 0, -1, 0, 1 };
    static const int32_t SIDE_DY[] = { 1, 0, -1, 0 };
    static const double SIDE_ANGLE[] = { OBJECT_ANGLE_SIDE_TOP, OBJECT_ANGLE_SIDE_LEFT, OBJECT_ANGLE_SIDE_BOTTOM,
        OBJECT_ANGLE_SIDE_RIGHT };
    static const uint32_t NB_SIDES = 4;
    std::vector<std::pair<Tile*, double> > wanted;
    for(SpaTileSet::const_iterator it = pool.begin(); it != pool.end(); ++it)
    {
        Tile* tile = getCoveredTileAt(*it);
        if(tile == nullptr)
            continue;

        for(uint32_t i = 0; i < NB_SIDES; ++i)
        {
            if(pool.find(std::make_pair(it->first + SIDE_DX[i], it->second + SIDE_DY[i])) == pool.end())
                wanted.push_back(std::make_pair(tile, SIDE_ANGLE[i]));
        }
    }

    // Nothing to do when the pieces already stand where they are wanted
    bool same = (wanted.size() == mRimObjects.size());
    for(std::size_t i = 0; same && (i < wanted.size()); ++i)
    {
        if((mRimObjects[i].mTile != wanted[i].first) || (mRimObjects[i].mAngle != wanted[i].second))
            same = false;
    }
    if(same)
        return;

    removeRimObjects();
    for(const std::pair<Tile*, double>& piece : wanted)
    {
        BuildingObject* object = new BuildingObject(gameMap, *this, SPA_RIM_MESH, *piece.first, piece.second, false);
        object->setSeat(getSeat());
        object->addToGameMap(gameMap);
        object->createMesh();
        object->setPosition(object->getPosition());
        mRimObjects.push_back(RoomSpaRim(piece.first, piece.second, object));
    }
}

void RoomSpa::updateActiveSpots(GameMap* gameMap)
{
    Room::updateActiveSpots(gameMap);

    // The objects are created by the server and sent to the clients like every other entity
    if(!getIsOnServerMap())
        return;

    if(gameMap == nullptr)
        gameMap = getGameMap();

    // Objects of tiles the room no longer covers go away
    std::vector<Tile*> objectsToRemove;
    for(const std::pair<Tile* const, BuildingObject*>& entry : mBuildingObjects)
    {
        if(std::find(mCoveredTiles.begin(), mCoveredTiles.end(), entry.first) == mCoveredTiles.end())
            objectsToRemove.push_back(entry.first);
    }
    for(Tile* tile : objectsToRemove)
    {
        removeBuildingObject(tile);
        mSteamTurnsLeft.erase(tile);
    }

    // A room without tiles has no pool
    if(mCoveredTiles.empty())
    {
        removeAttendant();
        removeRimObjects();
        return;
    }

    // The mud on the pool tiles, the chair above the pool and the springboard below it; the other tiles are the rim.
    // The object of a tile that has the wrong kind (a room that grew or shrank) is replaced.
    const SpaTileSet pool = getPoolSet();
    std::pair<int32_t, int32_t> chair;
    std::pair<int32_t, int32_t> springboard;
    const bool hasChair = SpaLayout::chairTile(pool, chair);
    const bool hasSpringboard = SpaLayout::springboardTile(pool, springboard);
    for(Tile* tile : mCoveredTiles)
    {
        const std::pair<int32_t, int32_t> position(tile->getX(), tile->getY());
        std::string wantedMesh;
        double angle = 0.0;
        if(pool.find(position) != pool.end())
        {
            wantedMesh = SPA_POOL_MESH;
        }
        else if(hasChair && (position == chair))
        {
            wantedMesh = SPA_CHAIR_MESH;
            angle = CHAIR_ANGLE;
        }
        else if(hasSpringboard && (position == springboard))
        {
            wantedMesh = SPA_SPRINGBOARD_MESH;
            angle = SPRINGBOARD_ANGLE;
        }

        updateTileObject(tile, wantedMesh, angle, gameMap);
    }

    updateRimObjects(pool, gameMap);
    placeAttendant();
}

//! \brief Saves seated progress and the optional transition timer alongside the existing room state.
void RoomSpa::exportToStream(std::ostream& os) const
{
    Room::exportToStream(os);
    os << STREAM_TAG_PAYER << " " << static_cast<uint32_t>(getPayer()) << std::endl;

    // <x> <y> <state> <turnsLeft> <cannonballTurnsLeft> <hasPlace> <placeX> <placeY>: the pool attendant. A loaded room
    // that has not spawned him yet writes the line it read.
    if(mAttendant != nullptr)
    {
        PoolAttendantSave save;
        mAttendant->exportSaveData(save);
        writeAttendantLine(os, save);
    }
    else if(mPendingAttendant.mPresent)
    {
        writeAttendantLine(os, mPendingAttendant.mSave);
    }

    // <creature> <x> <y> <width> <height> <state> <turnsDone> <jump>: one line for every bather, the places a loaded
    // room still waits for included. A bath that is over is not written.
    std::vector<std::string> lines;
    for(const RoomSpaBather& bather : mBathers)
    {
        if((bather.mCreature == nullptr) || bather.mDone)
            continue;

        std::ostringstream line;
        line << bather.mCreature->getName() << " " << bather.mBlock.mX << " " << bather.mBlock.mY << " "
             << bather.mBlock.mWidth << " " << bather.mBlock.mHeight << " " << batherStateToString(bather.mState) << " "
             << ((bather.mState == SpaBatherState::jumping) ? static_cast<double>(bather.mCreature->getJumpTurnsLeft()) : bather.mTurnsDone)
             << " " << (bather.mJump ? 1 : 0) << " " << bather.mTransitionTurns;
        lines.push_back(line.str());
    }
    for(std::map<std::string, RoomSpaPendingBather>::const_iterator it = mPendingBathers.begin(); it != mPendingBathers.end(); ++it)
    {
        std::ostringstream line;
        line << it->first << " " << it->second.mBlock.mX << " " << it->second.mBlock.mY << " " << it->second.mBlock.mWidth
             << " " << it->second.mBlock.mHeight << " " << batherStateToString(it->second.mState) << " "
             << it->second.mTurnsDone << " " << (it->second.mJump ? 1 : 0) << " " << it->second.mTransitionTurns;
        lines.push_back(line.str());
    }

    if(lines.empty())
        return;

    os << STREAM_TAG_BATHERS << " " << lines.size() << std::endl;
    for(const std::string& line : lines)
        os << line << std::endl;
}

//! \brief Restores all bath phases while retaining compatibility with streams without a transition timer.
bool RoomSpa::importFromStream(std::istream& is)
{
    if(!Room::importFromStream(is))
        return false;

    // The lines come after the tiles of the room, in any order, and every one of them is optional. The first word that
    // is none of them belongs to what follows in the stream: it is put back.
    bool payerRead = false;
    SpaPayer legacyPayer = SpaPayer::keeper;
    while(true)
    {
        std::streampos pos = is.tellg();
        std::string tag;
        if(!(is >> tag))
        {
            is.clear();
            is.seekg(pos);
            break;
        }

        if(tag == STREAM_TAG_PAYER)
        {
            uint32_t payer = 0;
            if(!(is >> payer) || (payer > static_cast<uint32_t>(SpaPayer::creature)))
                return false;

            legacyPayer = static_cast<SpaPayer>(payer);
            payerRead = true;
        }
        else if(tag == STREAM_TAG_ATTENDANT)
        {
            // The first four values are required, the rest is optional: a line without them gets new jump timers
            // and no pool tile for a jump
            std::string rest;
            std::getline(is, rest);
            std::istringstream line(rest);
            std::string stateToken;
            PoolAttendantSave saved;
            if(!(line >> saved.mX >> saved.mY >> stateToken >> saved.mTurnsLeft) ||
               !PoolAttendantStateNames::fromString(stateToken, saved.mState))
                return false;

            saved.mHasCannonball = static_cast<bool>(line >> saved.mCannonballTurnsLeft);
            int32_t hasPlace = 0;
            if(saved.mHasCannonball && (line >> hasPlace >> saved.mPlaceX >> saved.mPlaceY))
            {
                saved.mHasPlace = (hasPlace != 0);
                // The time the clip had really run is the last value; an older line ends before it
                saved.mHasClipTime = static_cast<bool>(line >> saved.mClipTime);
            }

            mPendingAttendant.mPresent = true;
            mPendingAttendant.mSave = saved;
        }
        else if(tag == STREAM_TAG_BATHERS)
        {
            uint32_t nbBathers = 0;
            if(!(is >> nbBathers))
                return false;

            // The rest of the tag line, then one line for every bather
            std::string rest;
            std::getline(is, rest);
            for(uint32_t i = 0; i < nbBathers; ++i)
            {
                std::getline(is, rest);
                std::istringstream line(rest);
                std::string name;
                std::string stateToken;
                RoomSpaPendingBather saved;
                if(!(line >> name >> saved.mBlock.mX >> saved.mBlock.mY >> saved.mBlock.mWidth >> saved.mBlock.mHeight >>
                     stateToken >> saved.mTurnsDone) || !batherStateFromString(stateToken, saved.mState) ||
                   (saved.mBlock.mWidth < 1) || (saved.mBlock.mHeight < 1))
                    return false;

                // The jump flag is optional
                int32_t jump = 0;
                line >> jump;
                saved.mJump = (jump != 0);
                // Older streams have no transition field and remain valid.
                line >> saved.mTransitionTurns;
                mPendingBathers[name] = saved;
            }
        }
        else
        {
            is.clear();
            is.seekg(pos);
            break;
        }
    }

    // Without the line the payer depends on the kind of seat (the seat is known now, it was read with the room): the
    // computer lets the creatures pay, a human keeper pays himself
    if(!payerRead)
    {
        legacyPayer = SpaPayer::keeper;
        if((getSeat() != nullptr) && (getSeat()->getPlayer() != nullptr) && !getSeat()->getPlayer()->getIsHuman())
            legacyPayer = SpaPayer::creature;
    }

    if(getSeat() != nullptr)
        getSeat()->loadLegacySpaPayer(legacyPayer);

    return true;
}

//! \brief Finds a bath block for the smallest size while retaining live and saved reservations.
bool RoomSpa::hasRoomManagerPlace() const
{
    SpaBlock block;
    return SpaLayout::findFreeBlock(getPoolSet(), getTakenSet(), 1, 1, block);
}
