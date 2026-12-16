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

#include "ai/AiMind.h"
#include "rooms/RoomDungeonTemple.h"

#include "entities/BuildingObject.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/GiftBoxEntity.h"
#include "entities/ItemBagEntity.h"
#include "spells/Spell.h"
#include "entities/PersistentObject.h"
#include "entities/Tile.h"
#include "entities/TreasuryObject.h"
#include "ODApplication.h"
#include "game/BossRules.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "gamemap/RoomObjectBounds.h"
#include "giftboxes/GiftBoxBonus.h"
#include "modes/InputCommand.h"
#include "modes/InputManager.h"
#include "network/ODClient.h"
#include "network/ODPacket.h"
#include "network/CosmeticEvent.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomTreasury.h"
#include "rooms/TreasuryGoldLayer.h"
#include "sound/KeeperLines.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"
#include "sound/SoundEvents.h"

#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>
#include <set>

const std::string RoomDungeonTempleName = "DungeonTemple";
const std::string RoomDungeonTempleNameKey = "room.dungeontemple.name";
const RoomType RoomDungeonTemple::mRoomType = RoomType::dungeonTemple;
const TileVisual RoomDungeonTemple::mRoomVisual = TileVisual::dungeonTempleRoom;

namespace
{
//! Tiles from the centre of a heart to the edge of its whole 5x5 area (core and treasury ring).
const int HEART_AREA_RADIUS = 2;

//! \brief Distance in tiles from the heart centre to each of the four special objects
const int HEART_REWARD_SPECIAL_DISTANCE = 2;

//! \brief Number of special objects placed around a destroyed heart: one north, east, south and west
const int HEART_REWARD_NB_SPECIALS = 4;

//! \brief A dance rate large enough to hand a room tile over at once
const double HEART_REWARD_TAKE_AT_ONCE = 1000000.0;

//! \brief Upper limit of the rounds that look for a room of the loser that is still to hand over
const int HEART_REWARD_MAX_ROUNDS = 10000;

//! \brief A special that can drop when a heart is destroyed, with its weight in the draw
struct HeartRewardSpecial
{
    GiftBoxType mType;
    int mWeight;
};

//! \brief The twelve specials picked from when a heart is destroyed. The chance of a special is its weight
//! divided by the sum of all weights (100): plain supplies (gold, mana, map view) are the most common,
//! effects that change the whole dungeon at once (level up, kill creatures, stun workers) are rare.
//! \brief Draws one special of the reward pool by its weight
GiftBoxType pickHeartRewardSpecial()
{
    const HeartRewardSpecial HEART_REWARD_SPECIALS[] =
    {
        { GiftBoxType::gold, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightGold", 15.0)) },
        { GiftBoxType::mana, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightMana", 14.0)) },
        { GiftBoxType::revealMap, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightRevealMap", 12.0)) },
        { GiftBoxType::receiveWorkers, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightReceiveWorkers", 10.0)) },
        { GiftBoxType::makeHappy, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightMakeHappy", 9.0)) },
        { GiftBoxType::healAll, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightHealAll", 8.0)) },
        { GiftBoxType::makeSafe, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightMakeSafe", 7.0)) },
        { GiftBoxType::weakenWalls, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightWeakenWalls", 7.0)) },
        { GiftBoxType::levelUp, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightLevelUp", 6.0)) },
        { GiftBoxType::stunWorkers, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightStunWorkers", 6.0)) },
        { GiftBoxType::makeUnhappy, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightMakeUnhappy", 4.0)) },
        { GiftBoxType::killCreatures, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HeartRewardWeightKillCreatures", 2.0)) }
    };
    const int NB_HEART_REWARD_SPECIALS = sizeof(HEART_REWARD_SPECIALS) / sizeof(HEART_REWARD_SPECIALS[0]);

    int totalWeight = 0;
    for(int i = 0; i < NB_HEART_REWARD_SPECIALS; ++i)
        totalWeight += HEART_REWARD_SPECIALS[i].mWeight;

    int roll = Random::Int(0, totalWeight - 1);
    for(int i = 0; i < NB_HEART_REWARD_SPECIALS; ++i)
    {
        if(roll < HEART_REWARD_SPECIALS[i].mWeight)
            return HEART_REWARD_SPECIALS[i].mType;

        roll -= HEART_REWARD_SPECIALS[i].mWeight;
    }
    return HEART_REWARD_SPECIALS[NB_HEART_REWARD_SPECIALS - 1].mType;
}

//! \brief Puts four gift boxes of a random type 2 tiles north, east, south and west of the heart
//! \param gameMap The game map
//! \param winnerSeat The seat that owns the gift boxes
//! \param heartTile The tile of the destroyed heart. Nothing happens if it is nullptr
void placeHeartRewardSpecials(GameMap* gameMap, Seat* winnerSeat, Tile* heartTile)
{
    if(heartTile == nullptr)
        return;

    const int offsetX[HEART_REWARD_NB_SPECIALS] = {0, HEART_REWARD_SPECIAL_DISTANCE, 0, -HEART_REWARD_SPECIAL_DISTANCE};
    const int offsetY[HEART_REWARD_NB_SPECIALS] = {-HEART_REWARD_SPECIAL_DISTANCE, 0, HEART_REWARD_SPECIAL_DISTANCE, 0};
    for(int i = 0; i < HEART_REWARD_NB_SPECIALS; ++i)
    {
        Tile* tile = gameMap->getTile(heartTile->getX() + offsetX[i], heartTile->getY() + offsetY[i]);
        if(tile == nullptr || tile->isFullTile())
            continue;

        GiftBoxType type = pickHeartRewardSpecial();
        GiftBoxBonus* giftBox = new GiftBoxBonus(gameMap, "HeartSpecial", type, GiftBoxBonus::getDefaultAmount(type));
        giftBox->setSeat(winnerSeat);
        giftBox->addToGameMap();
        giftBox->createMesh();
        giftBox->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
            static_cast<Ogre::Real>(tile->getY()), 0.0f));
    }
}

//! \brief Every room of the loser except the dungeon heart changes to the winner, using the room's own
//! ownership change, then every other tile of the loser without a building becomes the winner's.
//! \param gameMap The game map
//! \param loserSeat The seat that lost its heart
//! \param winnerSeat The seat that destroyed the heart
void giveHeartRewardRoomsAndLand(GameMap* gameMap, Seat* loserSeat, Seat* winnerSeat)
{
    // A room can be cut in two by the hand over, so we search again until none is left
    std::set<Room*> notTaken;
    for(int nbRounds = 0; nbRounds < HEART_REWARD_MAX_ROUNDS; ++nbRounds)
    {
        Room* room = nullptr;
        for(Room* candidate : gameMap->getRooms())
        {
            if(candidate->getSeat() != loserSeat || candidate->getType() == RoomType::dungeonTemple)
                continue;
            if(candidate->numCoveredTiles() == 0 || notTaken.count(candidate) > 0)
                continue;

            room = candidate;
            break;
        }
        if(room == nullptr)
            break;

        std::vector<Tile*> tiles;
        for(uint32_t i = 0; i < room->numCoveredTiles(); ++i)
            tiles.push_back(room->getCoveredTile(i));
        notTaken.insert(room);
        for(Tile* tile : tiles)
        {
            // The room may be gone or changed after earlier tiles, we only act on tiles still in it
            if(tile->getCoveringBuilding() != room || room->getSeat() != loserSeat)
                break;

            room->claimForSeat(winnerSeat, tile, HEART_REWARD_TAKE_AT_ONCE);
        }
    }

    for(int x = 0; x < gameMap->getMapSizeX(); ++x)
    {
        for(int y = 0; y < gameMap->getMapSizeY(); ++y)
        {
            Tile* tile = gameMap->getTile(x, y);
            if(tile == nullptr || tile->getSeat() != loserSeat || tile->getCoveringBuilding() != nullptr)
                continue;

            loserSeat->notifyTileClaimedByEnemy(tile);
            tile->claimTile(winnerSeat);
        }
    }
}

//! \brief The keeper that destroys a dungeon heart receives all the mana stored by the owner of
//! the heart (up to the maximum). The skirmish setting can add four specials around the heart or the
//! rooms and the land of the owner.
//! \param gameMap The game map
//! \param loserSeat The seat that lost its heart
//! \param winnerSeat The seat that destroyed the heart. Nothing happens if it is nullptr or the same seat
//! \param heartTile The tile of the destroyed heart
void giveDestroyedHeartReward(GameMap* gameMap, Seat* loserSeat, Seat* winnerSeat, Tile* heartTile)
{
    if(winnerSeat == nullptr || winnerSeat == loserSeat || winnerSeat->isRogueSeat())
        return;

    const int mana = static_cast<int>(loserSeat->getMana());
    if(mana > 0)
    {
        gameMap->addManaToSeat(mana, winnerSeat->getId());
        gameMap->addManaToSeat(-mana, loserSeat->getId());
    }

    const uint32_t reward = gameMap->getHeartDestroyedReward();
    if(reward == GameMap::SKIRMISH_HEART_REWARD_SPECIALS)
        placeHeartRewardSpecials(gameMap, winnerSeat, heartTile);
    else if(reward >= GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND)
        giveHeartRewardRoomsAndLand(gameMap, loserSeat, winnerSeat);

    Player* winner = winnerSeat->getPlayer();
    if(winner != nullptr && winner->getIsHuman())
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, winner);
        serverNotification->mPacket << Translation::makeReference("msg.heart.enemydestroyed",
            {{"mana", Helper::toString(mana)}}) << EventShortNoticeType::majorGameEvent;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        gameMap->fireKeeperLine(winner, SoundRelativeKeeperStatements::EnemyHeartDestroyed);
    }
}

//! \brief The heart's three health-tier mesh variants. Each has its own rig and
//! a baked "Pulse" animation running at a tier-specific speed (see assets-src/DungeonHeartObject.blend).
//! Every mesh also holds the temple's pedestal the heart stands on (see tools/heart-on-temple).
//! The mesh names are RoomObjectPath::HEART_MESH_HEALTHY, HEART_MESH_DAMAGED and HEART_MESH_CRITICAL.

class DungeonHeartObject : public PersistentObject
{
public:
    //! \brief Creates the heart object; a heart hidden by the boss of its seat is created fully transparent (opacity
    //! 0), so the clients do not show it.
    DungeonHeartObject(GameMap* gameMap, RoomDungeonTemple& room, Tile* tile,
        const std::string& meshName, bool hidden) :
        PersistentObject(gameMap, room, meshName, tile, 0.0, false, hidden ? 0.0f : 1.0f, "Pulse", true),
        mRoom(room)
    {
        setSeat(room.getSeat());
    }

    bool isAttackable(Tile* tile, Seat* seat) const override
    { return mRoom.canAttackHeart(tile, seat); }

    double getHP(Tile* tile) const override
    { return mRoom.getHP(nullptr); }

    double takeDamage(GameEntity* attacker, double absoluteDamage, double physicalDamage,
        double magicalDamage, double elementDamage, Tile* tile, bool ko) override
    {
        const double damage = mRoom.takeHeartDamage(attacker, absoluteDamage,
            physicalDamage, magicalDamage, elementDamage, tile);
        if(damage > 0.0 && getHP(nullptr) <= 0.0)
            fireEntityDead();
        return damage;
    }

private:
    RoomDungeonTemple& mRoom;
};

class RoomDungeonTempleFactory : public RoomFactory
{
    TileVisual getVisualType() const override
    { return RoomDungeonTemple::mRoomVisual; }

    
    RoomType getRoomType() const override
    { return RoomDungeonTemple::mRoomType; }

    const std::string& getName() const override
    { return RoomDungeonTempleName; }

    //! \brief The name shown to the player, in the chosen language.
    std::string getNameReadable() const override
    { return Translation::tr(RoomDungeonTempleNameKey); }

    int getCostPerTile() const override
    { return 0; }

    void checkBuildRoom(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        // Not buildable in game mode
    }

    bool buildRoom(GameMap* gameMap, Player* player, ODPacket& packet) const override
    {
        // Not buildable in game mode
        return false;
    }
    
    bool buildRoomOnTiles(GameMap* gameMap, Player* player, const std::vector<Tile*>& tiles, bool noFee = false) const override
    {
        // Not buildable in game mode
        return false;
    }

    void checkBuildRoomEditor(GameMap* gameMap, const InputManager& inputManager, InputCommand& inputCommand) const override
    {
        // The heart is placed as a 5x5 block: the 3x3 core is the heart, the 16 outer tiles
        // are its treasury ring (H6). The centre is the middle of the dragged area; a single
        // click has no drag, so the centre is the hovered tile.
        std::string txt = RoomManager::getRoomReadableName(RoomDungeonTemple::mRoomType);
        inputCommand.displayText(Ogre::ColourValue::White, txt);
        if(inputManager.mCommandState == InputCommandState::infoOnly)
        {
            inputCommand.selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos,
                inputManager.mYPos);
            return;
        }

        const int centreX = (inputManager.mXPos + inputManager.mLStartDragX) / 2;
        const int centreY = (inputManager.mYPos + inputManager.mLStartDragY) / 2;

        std::vector<Tile*> buildableTiles;
        for(int x = centreX - HEART_AREA_RADIUS; x <= centreX + HEART_AREA_RADIUS; x++)
        {
            for(int y = centreY - HEART_AREA_RADIUS; y <= centreY + HEART_AREA_RADIUS; y++)
            {
                Tile* tile = gameMap->getTile(x, y);
                if(tile == nullptr)
                    continue;
                // We accept any tile if there is no building
                if(tile->getIsBuilding())
                    continue;
                buildableTiles.push_back(tile);
            }
        }

        if(buildableTiles.empty())
        {
            inputCommand.unselectAllTiles();
            inputCommand.displayTileBuildFailure(gameMap->getTile(inputManager.mXPos, inputManager.mYPos),
                nullptr);
            return;
        }

        if(inputManager.mCommandState == InputCommandState::building)
        {
            inputCommand.selectTiles(buildableTiles);
            return;
        }

        ClientNotification* clientNotification = RoomManager::createRoomClientNotificationEditor(
            RoomDungeonTemple::mRoomType);
        uint32_t nbTiles = buildableTiles.size();
        int32_t seatId = inputManager.mSeatIdSelected;
        clientNotification->mPacket << seatId;
        clientNotification->mPacket << nbTiles;

        for(Tile* tile : buildableTiles)
            gameMap->tileToPacket(clientNotification->mPacket, tile);

        ODClient::getSingleton().queueClientNotification(clientNotification);
    }

    bool buildRoomEditor(GameMap* gameMap, ODPacket& packet) const override
    {
        RoomDungeonTemple* room = new RoomDungeonTemple(gameMap);
        return buildRoomDefaultEditor(gameMap, room, packet);
    }

    //! \brief Creates an empty room of this type, for a room that has to be split in two.
    Room* createRoom(GameMap* gameMap) const override
    { return new RoomDungeonTemple(gameMap); }

    Room* getRoomFromStream(GameMap* gameMap, std::istream& is) const override
    {
        RoomDungeonTemple* room = new RoomDungeonTemple(gameMap);
        if(!Room::importRoomFromStream(*room, is))
        {
            OD_LOG_ERR("Error while building a room from the stream");
        }
        return room;
    }
};

// Register the factory
static RoomRegister reg(new RoomDungeonTempleFactory);
}

const double RoomDungeonTemple::HEART_CRITICAL_FRACTION = 0.11;

// Heart health that saves from before the share marker counted on (the HeartHealth10000 marker held
// the health on the scale of this fixed maximum, multiplied by the heart health research of the owner).
static const double LEGACY_HEART_HEALTH_SCALE = 10000.0;

// Digits written for the HeartHealthShare marker, enough to read back the same double.
static const int HEART_SHARE_PRECISION = 17;

// The treasury ring of a 5x5 heart stores a fixed amount of gold per ring tile
// (H6/R8). Unlike a treasury room this is not raised by the treasury skill:
// the ring is part of the heart, not a buildable treasury.

// Tiles from the heart tile to the edge of the 3x3 core; everything beyond it is the ring.
static const int HEART_CORE_RADIUS = 1;

RoomDungeonTemple::RoomDungeonTemple(GameMap* gameMap) :
    Room(gameMap),
    mTempleObject(nullptr),
    mHeartHP(-1.0),
    mHeartHPFactor(1.0),
    mCriticalWarningSent(false),
    mCurrentHeartTier(HeartHealthTier::healthy),
    mGoldChanged(false),
    mObjectHidden(false),
    mBossSeen(false),
    mBossMissingLogged(false)
{
    setMeshName("DungeonTemple");
}

double RoomDungeonTemple::getHP(Tile* tile) const
{
    return mHeartHP < 0.0 ? getHeartMaxHP() : mHeartHP;
}

Tile* RoomDungeonTemple::getHeartTile() const
{
    return mTempleObject != nullptr ? mTempleObject->getPositionTile() : nullptr;
}

//! \brief The factor of the heart health research of the owner (1 without the research).
double RoomDungeonTemple::getHeartHPFactor() const
{
    return SkillManager::getResearchValue(getSeat(), SkillType::keeperHeartFortitude, 1.0, ResearchEffect::HeartHP);
}

//! \brief The health of an undamaged heart: the configured value times the factor of the heart health research.
double RoomDungeonTemple::getHeartMaxHP() const
{
    return ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartHP", 15100.0) * getHeartHPFactor();
}

//! \brief The heart healing per second with the heart healing research of the owner, as the upkeep heals it.
double RoomDungeonTemple::getHeartHealPerSecond() const
{
    return SkillManager::getResearchValue(getSeat(), SkillType::keeperHeartMending,
        ConfigManager::getSingleton().getRoomConfigDouble("DungeonHeartHealPerSecond"), ResearchEffect::HeartHeal);
}

double RoomDungeonTemple::getHeartHealthFraction() const
{
    const double maxHP = getHeartMaxHP();
    if(maxHP <= 0.0)
        return 0.0;
    return std::max(0.0, std::min(1.0, getHP(nullptr) / maxHP));
}

bool RoomDungeonTemple::canAttackHeart(Tile* tile, Seat* seat) const
{
    return seat != nullptr && getSeat() != nullptr && !getSeat()->isAlliedSeat(seat)
        && mTempleObject != nullptr && tile == mTempleObject->getPositionTile()
        && getHP(nullptr) > 0.0 && !isHiddenByBoss();
}

//! \brief The boss room of the seat in the level script holds the central tile of the heart. The editor always shows
//! the heart as it is, so the level can still be built around it.
bool RoomDungeonTemple::standsInBossRoom() const
{
    if((getSeat() == nullptr) || (getGameMap() == nullptr) || !getIsOnServerMap() || getGameMap()->isInEditorMode())
        return false;

    const LevelScriptRegion* bossRoom = getGameMap()->getLevelScript().getBossRoom(getSeat()->getId());
    if(bossRoom == nullptr)
        return false;

    Tile* centre = (mTempleObject != nullptr) ? mTempleObject->getPositionTile() : getCentralTile();
    if(centre == nullptr)
        return false;

    const BossRules::Room room(bossRoom->mX1, bossRoom->mY1, bossRoom->mX2, bossRoom->mY2);
    return BossRules::containsTile(room, centre->getX(), centre->getY());
}

//! \brief A heart in a boss room of variant A (boss room variant A, the BossRoom line without the word shared).
bool RoomDungeonTemple::isHiddenByBoss() const
{
    return standsInBossRoom() && !getGameMap()->getLevelScript().isBossRoomShared(getSeat()->getId());
}

//! \brief A heart in a boss room of the variant shared (the BossRoom line ends in shared).
bool RoomDungeonTemple::isSharedWithBoss() const
{
    return standsInBossRoom() && getGameMap()->getLevelScript().isBossRoomShared(getSeat()->getId());
}

//! \brief The pool of the heart and the bosses of the seat (BossRules::sharedHealth).
BossRules::Health RoomDungeonTemple::getSharedPool(uint32_t& livingBosses) const
{
    std::vector<BossRules::Health> healths;
    collectBosses(livingBosses, healths);
    return BossRules::sharedHealth(BossRules::Health(getHP(nullptr), getHeartMaxHP()), healths);
}

//! \brief The heart and every living boss of the seat hold the share of their own maximum.
void RoomDungeonTemple::setSharedFraction(double fraction)
{
    mHeartHP = fraction * getHeartMaxHP();
    for(Creature* creature : getGameMap()->getCreatures())
    {
        if((creature->getSeat() != getSeat()) || !creature->getDefinition()->isBoss() || !creature->isAlive() ||
           creature->isKoDeath())
        {
            continue;
        }

        creature->setHP(fraction * creature->getMaxHp());
    }
}

//! \brief The pool takes the damage, then heart and bosses hold the share that is left. A hit on a boss that empties the
//! pool lets the heart fall as the last boss does (checkBossFall); a hit on the heart leaves that to takeHeartDamage.
double RoomDungeonTemple::takeSharedDamage(double damage, bool heartHit)
{
    if(!isSharedWithBoss() || (getHP(nullptr) <= 0.0))
        return 0.0;

    uint32_t livingBosses = 0;
    const BossRules::Health pool = getSharedPool(livingBosses);
    const double damageDone = BossRules::sharedDamageDone(pool, damage);
    setSharedFraction(BossRules::sharedFractionAfterDamage(pool, damage));
    if(!heartHit && (mHeartHP <= 0.0))
        fallWithBoss();
    return damageDone;
}

//! \brief Spreads the pool (the healing of the heart and of the bosses since the last turn included) over heart and
//! bosses again, so that they always hold the same share of their own maximum.
void RoomDungeonTemple::syncSharedPool()
{
    if(!getIsOnServerMap() || getGameMap()->isInEditorMode() || (getHP(nullptr) <= 0.0) || !isSharedWithBoss())
        return;

    uint32_t livingBosses = 0;
    const BossRules::Health pool = getSharedPool(livingBosses);
    if(livingBosses == 0)
        return;

    setSharedFraction(BossRules::healthFraction(pool));
}

//! \brief Lists every boss of the seat on the map (a fallen one with 0 points) and counts the living ones.
void RoomDungeonTemple::collectBosses(uint32_t& livingBosses, std::vector<BossRules::Health>& healths) const
{
    livingBosses = 0;
    healths.clear();
    if((getSeat() == nullptr) || (getGameMap() == nullptr))
        return;

    for(Creature* creature : getGameMap()->getCreatures())
    {
        if((creature->getSeat() != getSeat()) || !creature->getDefinition()->isBoss())
            continue;

        // A boss knocked out to die has fallen as well
        const bool alive = creature->isAlive() && !creature->isKoDeath();
        if(alive)
            ++livingBosses;
        healths.push_back(BossRules::Health(alive ? creature->getHP() : 0.0, creature->getMaxHp()));
    }
}

//! \brief The bosses of a hidden heart, the pool of a heart that shares its health with its bosses, else the heart
//! itself.
BossRules::Health RoomDungeonTemple::getShownHealth() const
{
    if(isHiddenByBoss())
    {
        uint32_t livingBosses = 0;
        std::vector<BossRules::Health> healths;
        collectBosses(livingBosses, healths);
        if(!healths.empty())
            return BossRules::shownHealth(healths);
    }
    else if(isSharedWithBoss())
    {
        uint32_t livingBosses = 0;
        return getSharedPool(livingBosses);
    }
    return BossRules::Health(getHP(nullptr), getHeartMaxHP());
}

//! \brief Once a boss of the seat was seen, the hidden heart falls with its last boss, and a shared heart with its last
//! boss or its empty pool: it loses all its health and the owner is told where it stood, so the existing path of a
//! lost heart ends the level for the owner.
void RoomDungeonTemple::checkBossFall()
{
    if(!getIsOnServerMap() || getGameMap()->isInEditorMode() || (getHP(nullptr) <= 0.0) || !standsInBossRoom())
        return;

    const bool shared = isSharedWithBoss();
    uint32_t livingBosses = 0;
    std::vector<BossRules::Health> healths;
    collectBosses(livingBosses, healths);
    if(livingBosses > 0)
        mBossSeen = true;
    else if(!mBossSeen && !mBossMissingLogged)
    {
        mBossMissingLogged = true;
        OD_LOG_WRN("The heart " + getName() + " stands in the boss room of seat " + Helper::toString(getSeat()->getId())
            + " but the seat has no boss");
    }

    const bool falls = shared ? BossRules::sharedHeartFalls(mBossSeen, livingBosses,
        BossRules::sharedHealth(BossRules::Health(getHP(nullptr), getHeartMaxHP()), healths)) :
        BossRules::heartFalls(mBossSeen, livingBosses);
    if(!falls)
        return;

    fallWithBoss();
}

//! \brief The heart loses all its health and the owner is told where it stood (no seat destroyed it), so the existing
//! path of a lost heart ends the level for the owner.
void RoomDungeonTemple::fallWithBoss()
{
    OD_LOG_INF("The bosses of seat " + Helper::toString(getSeat()->getId()) + " have fallen, the heart " + getName()
        + " falls with them");
    mHeartHP = 0.0;
    Player* owner = getSeat()->getPlayer();
    Tile* heartTile = getHeartTile();
    if(owner != nullptr)
        owner->recordHeartDestroyed(-1, heartTile != nullptr ? heartTile->getX() : -1,
            heartTile != nullptr ? heartTile->getY() : -1);
    fireEntityDead();
}

//! \brief Applies heart damage and reports fights, the critical health warning and the keeper line that the heart is
//! under attack. A heart that shares its health with its bosses passes the damage to the shared pool
//! (takeSharedDamage), which lowers the heart and the bosses alike.
double RoomDungeonTemple::takeHeartDamage(GameEntity* attacker, double absoluteDamage,
    double physicalDamage, double magicalDamage, double elementDamage,
    Tile* tileTakingDamage)
{
    if(attacker == nullptr || !canAttackHeart(tileTakingDamage, attacker->getSeat()))
        return 0.0;
    // Only fighters damage an enemy heart; workers leave it alone
    if(attacker->getObjectType() == GameEntityType::creature
        && static_cast<Creature*>(attacker)->getDefinition()->isWorker())
        return 0.0;

    if(mHeartHP < 0.0)
        mHeartHP = getHeartMaxHP();
    const double damage = std::max(0.0, absoluteDamage)
        + std::max(0.0, physicalDamage - getPhysicalDefense())
        + std::max(0.0, magicalDamage - getMagicalDefense())
        + std::max(0.0, elementDamage - getElementDefense());
    double damageDone = 0.0;
    if(isSharedWithBoss())
        damageDone = takeSharedDamage(damage, true);
    else
    {
        damageDone = std::min(mHeartHP, damage);
        mHeartHP -= damageDone;
    }
    if(mHeartHP <= 0.0)
    {
        // The heart object is removed shortly after death: keep what the defeat notification needs on the owner.
        attacker->getSeat()->getStatistics().mKeepersDefeated++;
        Player* owner = getSeat()->getPlayer();
        if(owner != nullptr)
        {
            Tile* heartTile = mTempleObject->getPositionTile();
            owner->recordHeartDestroyed(attacker->getSeat()->getId(),
                heartTile != nullptr ? heartTile->getX() : -1,
                heartTile != nullptr ? heartTile->getY() : -1);
        }
        if(!getGameMap()->isInEditorMode())
            giveDestroyedHeartReward(getGameMap(), getSeat(), attacker->getSeat(), mTempleObject->getPositionTile());
        fireEntityDead();
    }
    else if(!mCriticalWarningSent && !getGameMap()->isInEditorMode()
        && mHeartHP <= HEART_CRITICAL_FRACTION * getHeartMaxHP())
    {
        // Warn the owner once, at the first hit after the heart is already at or
        // below 11 % of its durability. The killing hit sends nothing (defeat handles it).
        mCriticalWarningSent = true;
        Player* owner = getSeat()->getPlayer();
        if(owner != nullptr && owner->getIsHuman() && !owner->getHasLost())
        {
            ServerNotification* serverNotification = new ServerNotification(
                ServerNotificationType::chatServer, owner);
            serverNotification->mPacket << Translation::makeReference("msg.heart.critical")
                << EventShortNoticeType::majorGameEvent;
            ODServer::getSingleton().queueServerNotification(serverNotification);
            getGameMap()->fireKeeperLine(owner, SoundRelativeKeeperStatements::HeartCritical);
        }
        else if(owner != nullptr && !owner->getHasLost())
        {
            AiEvent event = {AiEventType::HeartCritical, tileTakingDamage, nullptr, -1, 0.0,
                getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            getGameMap()->notifyAi(*owner, event);
        }
    }
    else if(!getGameMap()->isInEditorMode())
    {
        // Every other hit tells the owner that the heart is under attack; the repeat pause of the keeper lines keeps
        // it from speaking at every hit
        Player* owner = getSeat()->getPlayer();
        if(owner != nullptr && owner->getIsHuman() && !owner->getHasLost())
            getGameMap()->fireKeeperLine(owner, SoundRelativeKeeperStatements::HeartUnderAttack);
    }
    if(getSeat()->getPlayer() != nullptr)
        getGameMap()->playerIsFighting(getSeat()->getPlayer(), tileTakingDamage);
    return damageDone;
}

bool RoomDungeonTemple::removeCoveredTile(Tile* tile)
{
    // The floor of a heart is never released in game mode, not even when the heart is
    // destroyed: the platform stays as a ruin (see doUpkeep).
    if(!getGameMap()->isInEditorMode())
        return false;

    // A ring tile deleted in the editor releases its gold, like a treasury tile.
    RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(mTileData[tile]);
    if(!roomTreasuryTileData->mMeshOfTile.empty())
        removeBuildingObject(tile);

    if(roomTreasuryTileData->mGoldInTile > 0)
    {
        double value = roomTreasuryTileData->mGoldInTile;
        OD_LOG_INF("Room " + getName()
            + ", tile=" + Tile::displayAsString(tile) + " releases gold amount = "
            + Helper::toString(value));
        TreasuryObject* obj = new TreasuryObject(getGameMap(), value);
        obj->addToGameMap();
        Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(tile->getX()),
                                    static_cast<Ogre::Real>(tile->getY()), 0.0f);
        obj->createMesh();
        obj->setPosition(spawnPosition);
    }

    roomTreasuryTileData->mMeshOfTile.clear();
    roomTreasuryTileData->mGoldInTile = 0;
    return Room::removeCoveredTile(tile);
}

//! \brief Handles the heart object and the health: scales it when a research level was reached and heals a living heart.
//! A heart hidden by the boss of its seat falls with its last boss first; a heart that shares its health with its
//! bosses falls with them or its empty pool and spreads the healing over the pool.
void RoomDungeonTemple::doUpkeep()
{
    checkBossFall();
    if(getHP(nullptr) <= 0.0 && mTempleObject != nullptr && mTempleObject->notifyRemoveAsked())
    {
        // The heart is destroyed: only the heart object is released. The floor tiles stay
        // covered by this room as an inert ruin, so the platform keeps its look. The room
        // no longer counts as a dungeon temple because getHP() is 0 (see
        // GameMap::getRoomsByType and Seat::computeSeatBeginTurn), which starts the
        // existing last-temple defeat path.
        removeAllBuildingObjects();
        mTempleObject = nullptr;
    }
    // When the research of the heart health reached a new level, the current health grows with the maximum
    const double heartHPFactor = getHeartHPFactor();
    if(heartHPFactor != mHeartHPFactor)
    {
        if(mHeartHP > 0.0)
            mHeartHP = std::min(mHeartHP * heartHPFactor / mHeartHPFactor, getHeartMaxHP());
        mHeartHPFactor = heartHPFactor;
    }

    // A living heart heals up to its maximum; a destroyed one (0) never does
    if(mHeartHP > 0.0 && mHeartHP < getHeartMaxHP())
    {
        const double healPerSecond = SkillManager::getResearchValue(getSeat(), SkillType::keeperHeartMending,
            ConfigManager::getSingleton().getRoomConfigDouble("DungeonHeartHealPerSecond"), ResearchEffect::HeartHeal);
        mHeartHP = std::min(getHeartMaxHP(),
            mHeartHP + healPerSecond / ODApplication::turnsPerSecond);
        // Healing above the critical level re-arms the warning for the next drop below it
        if(mHeartHP > HEART_CRITICAL_FRACTION * getHeartMaxHP())
            mCriticalWarningSent = false;
    }
    // A heart that shares its health with its bosses spreads the healing of both over the pool again
    syncSharedPool();
    Room::doUpkeep();

    // Refresh the gold meshes of the ring tiles that changed since the last upkeep
    if(mGoldChanged)
    {
        for(std::pair<Tile* const, TileData*>& p : mTileData)
        {
            if(!isTreasuryTile(p.first))
                continue;
            RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(p.second);
            updateTreasuryMeshesForTile(p.first, roomTreasuryTileData);
        }
        mGoldChanged = false;
    }

    // If the room just got removed (no more covered tiles), there is nothing
    // left to check a heart tier for.
    if(numCoveredTiles() == 0)
        return;

    checkHeartHealthTier();

    // Other keepers who see the heart learn that the owner is rich (dust over the heart)
    announceKeeperWealth(getHeartTile());
}

//! \brief Writes the room and the health of the heart as its share (0 to 1) of the maximum of the owner.
void RoomDungeonTemple::exportToStream(std::ostream& os) const
{
    Room::exportToStream(os);
    if(!getGameMap()->isInEditorMode())
    {
        const std::streamsize oldPrecision = os.precision(HEART_SHARE_PRECISION);
        os << "HeartHealthShare " << getHeartHealthFraction() << '\n';
        os.precision(oldPrecision);
    }
}

//! \brief Reads the room and the health of the heart; the health is limited to the maximum of the owner.
//! Saves before the share marker hold the health on the scale of the former maximum (HeartHealth10000).
bool RoomDungeonTemple::importFromStream(std::istream& is)
{
    if(!Room::importFromStream(is))
        return false;
    // Old maps and saves have no room-level health record: their heart starts
    // undamaged, without interpreting the following room as health.
    mHeartHPFactor = getHeartHPFactor();
    mHeartHP = getHeartMaxHP();
    is >> std::ws;
    if(is.peek() == 'H')
    {
        std::string marker;
        double value;
        if(!(is >> marker >> value) || !std::isfinite(value) || value < 0.0)
            return false;
        if(marker == "HeartHealthShare")
            mHeartHP = std::min(1.0, std::max(0.0, value)) * getHeartMaxHP();
        else if(marker == "HeartHealth10000")
            mHeartHP = std::min(1.0, value / (LEGACY_HEART_HEALTH_SCALE * getHeartHPFactor())) * getHeartMaxHP();
        else if(marker == "HeartHealth")
        {
            // Saves from when the heart had 10000 health per room tile: keep the same share of
            // the fixed maximum.
            const double oldHPPerTile = 10000.0;
            const double oldMaxHP = oldHPPerTile * static_cast<double>(numCoveredTiles());
            mHeartHP = oldMaxHP > 0.0
                ? std::min(1.0, value / oldMaxHP) * getHeartMaxHP() : 0.0;
        }
        else if(marker == "HeartHP")
        {
            // Saves written before the heart had its own health: the value was measured against
            // the durability of the floor tiles. Keep the same share of the new maximum.
            const double floorDurability = Building::getHP(nullptr);
            mHeartHP = floorDurability > 0.0
                ? std::min(1.0, value / floorDurability) * getHeartMaxHP() : 0.0;
        }
        else
            return false;
    }
    return true;
}

Tile* RoomDungeonTemple::getRingCenterTile() const
{
    Tile* center = getHeartTile();
    if(center == nullptr)
        center = getCentralTile();
    return center;
}

bool RoomDungeonTemple::isTreasuryTile(Tile* tile) const
{
    if(tile == nullptr)
        return false;

    Tile* center = getRingCenterTile();
    if(center == nullptr)
        return false;

    // The 3x3 core (Chebyshev distance <= 1 from the heart) is the heart itself;
    // only the outer ring of a 5x5 heart stores gold.
    const int dx = tile->getX() - center->getX();
    const int dy = tile->getY() - center->getY();
    if(dx >= -HEART_CORE_RADIUS && dx <= HEART_CORE_RADIUS
        && dy >= -HEART_CORE_RADIUS && dy <= HEART_CORE_RADIUS)
        return false;

    for(Tile* covered : mCoveredTiles)
    {
        if(covered == tile)
            return true;
    }
    return false;
}

//! \brief Returns the heart-ring storage from its configured gold capacity per tile.
int RoomDungeonTemple::getTotalGoldStorage() const
{
    int numTreasuryTiles = 0;
    for(Tile* tile : mCoveredTiles)
    {
        if(isTreasuryTile(tile))
            numTreasuryTiles++;
    }
    return numTreasuryTiles * static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartGoldPerTile", 1000.0));
}

//! \brief Sums exact gold held in the heart's treasury ring.
double RoomDungeonTemple::getTotalGoldStored() const
{
    double totalGold = 0;
    for(const std::pair<Tile* const, TileData*>& p : mTileData)
    {
        if(!isTreasuryTile(p.first))
            continue;
        RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(p.second);
        totalGold += roomTreasuryTileData->mGoldInTile;
    }
    return totalGold;
}

//! \brief Returns the gold a ring tile can still take, 0 for a core tile or a tile with no hit points left.
double RoomDungeonTemple::getGoldSpaceInTile(Tile* tile) const
{
    if(!isTreasuryTile(tile))
        return 0.0;
    std::map<Tile*, TileData*>::const_iterator it = mTileData.find(tile);
    if(it == mTileData.end() || it->second->mHP <= 0)
        return 0.0;
    const RoomTreasuryTileData* data = static_cast<const RoomTreasuryTileData*>(it->second);
    return std::max(0.0, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartGoldPerTile", 1000.0)) - data->mGoldInTile);
}

//! \brief Deposits exact gold into treasury ring tiles.
//! \brief Deposits unchanged gold into the ring and reports one cosmetic burst at the actual heart.
double RoomDungeonTemple::depositGold(double gold, Tile* tile)
{
    double goldDeposited = 0.0, goldToDeposit = gold, emptySpace = 0.0;

    // Start by trying to deposit the gold in the requested tile, if it is part of the ring.
    // The core tiles of the heart are never filled.
    if(isTreasuryTile(tile))
    {
        RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(mTileData[tile]);
        emptySpace = std::max(0.0, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartGoldPerTile", 1000.0)) - roomTreasuryTileData->mGoldInTile);
        goldDeposited = std::min(emptySpace, goldToDeposit);
        roomTreasuryTileData->mGoldInTile += goldDeposited;
        goldToDeposit -= goldDeposited;
    }

    // If there is still gold left, fill the remaining ring tiles.
    for(std::pair<Tile* const, TileData*>& p : mTileData)
    {
        if(goldToDeposit <= 0)
            break;

        if(!isTreasuryTile(p.first))
            continue;
        if(p.second->mHP <= 0)
            continue;

        RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(p.second);
        emptySpace = std::max(0.0, static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartGoldPerTile", 1000.0)) - roomTreasuryTileData->mGoldInTile);
        goldDeposited = std::min(emptySpace, goldToDeposit);
        roomTreasuryTileData->mGoldInTile += goldDeposited;
        goldToDeposit -= goldDeposited;
    }

    // Return the amount we were actually able to deposit
    // (i.e. the amount we wanted to deposit minus the amount we were unable to deposit).
    double wasDeposited = gold - goldToDeposit;
    // If we couldn't deposit anything, we do not notify
    if(wasDeposited == 0)
        return wasDeposited;

    mGoldChanged = true;

    // Tells the client to play a deposit gold sound. For now, we only send it to the players
    // with vision on tile
    fireRoomSound(*tile, "Treasury/DepositGold");

    Tile* heartTile = getHeartTile();
    if(heartTile != nullptr)
    {
        CosmeticEvent delivery(CosmeticEventType::goldDelivery);
        delivery.mObject = getName();
        delivery.mPosition = Ogre::Vector3(static_cast<Ogre::Real>(heartTile->getX()),
            static_cast<Ogre::Real>(heartTile->getY()), 0.0f);
        const std::vector<Seat*>& heartViewers = heartTile->getSeatsWithVision();
        for(Seat* seat : tile->getSeatsWithVision())
        {
            if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman() ||
                std::find(heartViewers.begin(), heartViewers.end(), seat) == heartViewers.end())
                continue;

            ODServer::getSingleton().sendCosmeticEvent(seat->getPlayer(), delivery);
        }
    }

    return wasDeposited;
}

//! \brief Withdraws exact gold from the treasury ring.
double RoomDungeonTemple::withdrawGold(double gold)
{
    double withdrawalAmount = 0;
    for(std::pair<Tile* const, TileData*>& p : mTileData)
    {
        if(withdrawalAmount >= gold)
            break;

        if(!isTreasuryTile(p.first))
            continue;

        RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(p.second);
        if(roomTreasuryTileData->mGoldInTile <= 0)
            continue;

        // Check to see if the current ring tile has enough gold to fill the amount we still
        // need to pick up.
        double goldStillNeeded = gold - withdrawalAmount;
        if(roomTreasuryTileData->mGoldInTile >= goldStillNeeded)
        {
            withdrawalAmount += goldStillNeeded;
            roomTreasuryTileData->mGoldInTile -= goldStillNeeded;
        }
        else
        {
            // There is not enough to satisfy the request so take everything there is and move
            // on to the next tile.
            withdrawalAmount += roomTreasuryTileData->mGoldInTile;
            roomTreasuryTileData->mGoldInTile = 0;
        }
    }

    if(withdrawalAmount > 0)
        mGoldChanged = true;

    return withdrawalAmount;
}

//! \brief Replaces changed ring pile meshes without a client-visible empty state.
void RoomDungeonTemple::updateTreasuryMeshesForTile(Tile* tile, RoomTreasuryTileData* roomTreasuryTileData)
{
    double gold = roomTreasuryTileData->mGoldInTile;
    OD_ASSERT_TRUE_MSG(gold >= 0, "room=" + getName() + ", gold=" + Helper::toString(gold));

    // If the tile was and is empty, nothing to do
    if(roomTreasuryTileData->mMeshOfTile.empty() && (gold == 0))
        return;

    // If the tile was not empty but is now, we remove it
    if(gold == 0)
    {
        roomTreasuryTileData->mMeshOfTile.clear();
        removeBuildingObject(tile);
        return;
    }

    // The pile of a ring tile blends into the piles of the ring tiles next to it, so the fill step of the
    // tiles around this one decides its name (-1: not a ring tile)
    int around[3][3];
    for(int i = 0; i < 3; ++i)
    {
        for(int j = 0; j < 3; ++j)
            around[i][j] = -1;
    }
    for(const std::pair<Tile* const, TileData*>& p : mTileData)
    {
        const int offsetX = p.first->getX() - tile->getX();
        const int offsetY = p.first->getY() - tile->getY();
        if((offsetX < -1) || (offsetX > 1) || (offsetY < -1) || (offsetY > 1) || !isTreasuryTile(p.first))
            continue;

        RoomTreasuryTileData* neighbourData = static_cast<RoomTreasuryTileData*>(p.second);
        around[offsetX + 1][offsetY + 1] = TreasuryGoldLayer::levelForGold(neighbourData->mGoldInTile,
            static_cast<int>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DungeonHeartGoldPerTile", 1000.0)));
    }

    // If the mesh has not changed we do not need to do anything.
    std::string newMeshName = TreasuryGoldLayer::meshName(TreasuryGoldLayer::ringPileShape(tile->getX(),
        tile->getY(), around));
    if(roomTreasuryTileData->mMeshOfTile.compare(newMeshName) == 0)
        return;

    // If the mesh changed, keep the existing gold stack visible until its replacement is created.

    if(gold > 0)
    {
        // The pile fills its tile exactly so it joins the piles next to it
        BuildingObject* ro = new BuildingObject(getGameMap(), *this, newMeshName, tile,
            static_cast<double>(tile->getX()), static_cast<double>(tile->getY()), 0.0, 0.0, false);
        replaceBuildingObject(tile, ro);
    }

    roomTreasuryTileData->mMeshOfTile = newMeshName;
}

void RoomDungeonTemple::splitRoom(Room& newRoom, const std::vector<Tile*>& tiles)
{
    // The tiles took a copy of their gold with them. This room counts the gold of every ring
    // tile it holds data for, not only the ones it still covers, so leaving the copy behind
    // would have the same gold counted by both rooms.
    for(Tile* tile : tiles)
    {
        std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
        if(it == mTileData.end())
            continue;

        RoomTreasuryTileData* roomTreasuryTileData = static_cast<RoomTreasuryTileData*>(it->second);
        roomTreasuryTileData->mGoldInTile = 0;
        roomTreasuryTileData->mMeshOfTile.clear();
    }

    mGoldChanged = true;
}

RoomTreasuryTileData* RoomDungeonTemple::createTileData(Tile* tile)
{
    return new RoomTreasuryTileData;
}

void RoomDungeonTemple::updateActiveSpots(GameMap* gameMap)
{
    if(gameMap == nullptr)
    {
        gameMap = getGameMap();
    }
    // Room::updateActiveSpots(); <<-- Disabled on purpose.
    // We don't update the active spots the same way as only the central tile is needed.
    if (getGameMap()->isInEditorMode())
        updateTemplePosition();
    else
    {
        // A destroyed heart (ruin) has no temple object and must not get a new one
        if(mTempleObject == nullptr && getHP(nullptr) > 0.0)
        {
            // We check if the temple already exists (that can happen if it has
            // been restored after restoring a saved game)
            if(mBuildingObjects.empty())
                updateTemplePosition();
            else
            {
                for(std::pair<Tile* const, BuildingObject*>& p : mBuildingObjects)
                {
                    if(p.second == nullptr)
                        continue;

                    // We take the first BuildingObject. Note that we cannot use
                    // the central tile because after saving a game, the central tile may
                    // not be the same if some tiles have been destroyed
                    mTempleObject = p.second;
                    break;
                }
            }
        }
    }
}

void RoomDungeonTemple::updateTemplePosition()
{
    // Only the server game map should load objects.
    if (!getIsOnServerMap())
        return;

    // Delete all previous rooms meshes and recreate a central one.
    removeAllBuildingObjects();
    mTempleObject = nullptr;

    Tile* centralTile = getCentralTile();
    if (centralTile == nullptr)
        return;

    mCurrentHeartTier = computeHeartHealthTier();
    mObjectHidden = isHiddenByBoss();
    mTempleObject = new DungeonHeartObject(getGameMap(), *this, centralTile,
        getMeshNameForHeartTier(mCurrentHeartTier), mObjectHidden);
    addBuildingObject(centralTile, mTempleObject);
}

HeartHealthTier RoomDungeonTemple::computeHeartHealthTier() const
{
    if(numCoveredTiles() == 0)
        return HeartHealthTier::critical;

    return computeHeartHealthTierFromFraction(getHeartHealthFraction());
}

const std::string& RoomDungeonTemple::getMeshNameForHeartTier(HeartHealthTier tier)
{
    switch(tier)
    {
        case HeartHealthTier::damaged:
            return RoomObjectPath::HEART_MESH_DAMAGED;
        case HeartHealthTier::critical:
            return RoomObjectPath::HEART_MESH_CRITICAL;
        case HeartHealthTier::healthy:
        default:
            return RoomObjectPath::HEART_MESH_HEALTHY;
    }
}

//! \brief Replaces only the heart object when its health tier or its hidden state changes, preserving the gold ring.
void RoomDungeonTemple::checkHeartHealthTier()
{
    if(!getIsOnServerMap())
        return;

    if(mTempleObject == nullptr)
        return;

    // A destroyed heart is only waiting for its object to be released (see doUpkeep): do not
    // swap it for the critical-tier object in the meantime
    if(getHP(nullptr) <= 0.0)
        return;

    // A heart that the boss room of its seat hides keeps its object fully transparent
    HeartHealthTier tier = computeHeartHealthTier();
    const bool hidden = isHiddenByBoss();
    if((tier == mCurrentHeartTier) && (hidden == mObjectHidden))
        return;

    // The heart's health tier or its hidden state changed: rebuild only its object with the
    // matching mesh/rig/animation and opacity, keeping its tile and every ring pile.
    Tile* tile = mTempleObject->getPositionTile();
    BuildingObject* replacement = new DungeonHeartObject(getGameMap(), *this, tile,
        getMeshNameForHeartTier(tier), hidden);
    replaceBuildingObject(tile, replacement);
    mTempleObject = replacement;
    mCurrentHeartTier = tier;
    mObjectHidden = hidden;
}

void RoomDungeonTemple::destroyMeshLocal(NodeType nt)
{
    Room::destroyMeshLocal();
    mTempleObject = nullptr;
}

//! \brief Preserves temple cargo rules while excluding the new workshop-only item boxes.
bool RoomDungeonTemple::hasCarryEntitySpot(GameEntity* carriedEntity)
{
    if(carriedEntity->getObjectType() == GameEntityType::giftBoxEntity &&
        static_cast<GiftBoxEntity*>(carriedEntity)->getGiftBoxType() == GiftBoxType::item)
        return false;
    switch(carriedEntity->getObjectType())
    {
        case GameEntityType::giftBoxEntity:
            return true;
        case GameEntityType::itemBagEntity:
            return canBreakManaCrystal(*carriedEntity);
        case GameEntityType::treasuryObject:
            // A 5x5 heart has space for more gold while one ring tile has room; a 3x3 heart
            // never accepts gold (it has no ring)
            for(Tile* tile : mCoveredTiles)
            {
                if(getGoldSpaceInTile(tile) > 0.0)
                    return true;
            }
            return false;
        default:
            return false;
    }
}

//! \brief Returns a destination for accepted gifts or treasury deposits.
Tile* RoomDungeonTemple::askSpotForCarriedEntity(GameEntity* carriedEntity)
{
    switch(carriedEntity->getObjectType())
    {
        case GameEntityType::giftBoxEntity:
            return getCentralTile();
        case GameEntityType::itemBagEntity:
            return canBreakManaCrystal(*carriedEntity) ? getCentralTile() : nullptr;
        case GameEntityType::treasuryObject:
        {
            if(!hasCarryEntitySpot(carriedEntity))
                return nullptr;
            // Gold carriers name their own ring tile (the nearest with room); this is the fallback.
            // The deposit is handled by the covering room and fills the whole ring
            for(Tile* tile : mCoveredTiles)
            {
                if(getGoldSpaceInTile(tile) > 0.0)
                    return tile;
            }
            return nullptr;
        }
        default:
            OD_LOG_ERR("room=" + getName() + ", entity=" + carriedEntity->getName());
            return nullptr;
    }
}

//! \brief Applies delivered gifts (an opened gift box is heard), stores specials, and leaves gold to the treasury.
void RoomDungeonTemple::notifyCarryingStateChanged(Creature* carrier, GameEntity* carriedEntity)
{
    // The carried entity was removed, died or was picked up on the way: the carry has already let it go
    if(carriedEntity == nullptr || carrier == nullptr)
        return;

    // A gold delivery is deposited through the covering room (the treasury ring), the same
    // way a treasury room handles it: the TreasuryObject handles itself
    if(carriedEntity->getObjectType() == GameEntityType::treasuryObject)
        return;

    // We check if the carrier is at the expected destination. If not on the wanted tile,
    // we don't accept the entity
    // Note that if the wanted tile were to move during the transport, the carried entity
    // will be dropped at its original destination and will become available again so there
    // should be no problem
    Tile* carrierTile = carrier->getPositionTile();
    if(carrierTile != getCentralTile())
        return;

    switch(carriedEntity->getObjectType())
    {
        case GameEntityType::giftBoxEntity:
        {
            GiftBoxEntity* giftBox = static_cast<GiftBoxEntity*>(carriedEntity);
            // The box is opened at the heart
            SoundEvents::fireAtCreature(*carrier, "Game/GiftBoxOpen");
            Player* owner = getSeat()->getPlayer();
            if((giftBox->getGiftBoxType() != GiftBoxType::skill) && (owner != nullptr))
            {
                // The special is kept as a button, the player decides when to use it
                GiftBoxBonus* bonus = static_cast<GiftBoxBonus*>(giftBox);
                getSeat()->addStoredSpecial(bonus->getGiftBoxType(), bonus->getAmount());
                if(owner->getIsHuman())
                {
                    ServerNotification* serverNotification = new ServerNotification(
                        ServerNotificationType::chatServer, owner);
                    const std::string msg = Translation::makeReference("msg.special.received",
                        {{"special", GiftBoxBonus::getDisplayNameReference(bonus->getGiftBoxType())}});
                    serverNotification->mPacket << msg << EventShortNoticeType::majorGameEvent;
                    ODServer::getSingleton().queueServerNotification(serverNotification);
                }
            }
            else
            {
                // We apply the gift box effect
                giftBox->applyEffect();
            }
            giftBox->removeEntityFromPositionTile();
            giftBox->removeFromGameMap();
            giftBox->deleteYourself();
            return;
        }
        case GameEntityType::itemBagEntity:
        {
            // The worker breaks the mana crystal on the heart; while the mana would not fit, the crystal stays whole
            // and is carried to the treasury later
            if(!canBreakManaCrystal(*carriedEntity))
                return;
            ItemBagEntity* bag = static_cast<ItemBagEntity*>(carriedEntity);
            getSeat()->addMana(ConfigManager::getSingleton().getRoomConfigDouble("GhostEctoplasmMana"));
            Spell::fireSpellEffect(*carrierTile, "SoulCrystalBreak", "");
            bag->takeItem();
            bag->removeEntityFromPositionTile();
            bag->removeFromGameMap();
            bag->deleteYourself();
            return;
        }
        default:
            OD_LOG_ERR("room=" + getName() + ", entity=" + carriedEntity->getName());
            return;
    }
}

//! \brief A mana crystal is taken only while the keeper's free mana holds the crystal's whole mana.
bool RoomDungeonTemple::canBreakManaCrystal(GameEntity& carriedEntity) const
{
    if(carriedEntity.getObjectType() != GameEntityType::itemBagEntity || getSeat() == nullptr)
        return false;
    const ItemInstance* item = static_cast<ItemBagEntity&>(carriedEntity).getItem();
    if(item == nullptr || item->mGhostItem != GhostItem::manaCrystal)
        return false;
    const ConfigManager& config = ConfigManager::getSingleton();
    return config.getMaxManaPerSeat() - getSeat()->getMana() >= config.getRoomConfigDouble("GhostEctoplasmMana");
}

void RoomDungeonTemple::restoreInitialEntityState()
{
    // A destroyed heart (ruin) has no temple object, only its floor has to be restored
    if(mTempleObject == nullptr && getHP(nullptr) <= 0.0)
    {
        Room::restoreInitialEntityState();
        return;
    }

    // We need to use seats with vision before calling Room::restoreInitialEntityState
    // because it will empty the list
    if(mTempleObject == nullptr)
    {
        OD_LOG_ERR("roomDungeonTemple=" + getName());
        return;
    }

    Tile* tileTempleObject = mTempleObject->getPositionTile();
    if(tileTempleObject == nullptr)
    {
        OD_LOG_ERR("roomDungeonTemple=" + getName() + ", mTempleObject=" + mTempleObject->getName());
        return;
    }
    TileData* tileData = mTileData[tileTempleObject];
    if(tileData == nullptr)
    {
        OD_LOG_ERR("roomDungeonTemple=" + getName() + ", tile=" + Tile::displayAsString(tileTempleObject));
        return;
    }

    if(!tileData->mSeatsVision.empty())
        mTempleObject->notifySeatsWithVision(tileData->mSeatsVision);

    // If there are no covered tile, the temple object is not working
    if(numCoveredTiles() == 0)
        mTempleObject->notifyRemoveAsked();

    Room::restoreInitialEntityState();
}
