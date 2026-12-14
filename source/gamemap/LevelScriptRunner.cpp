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

#include "gamemap/LevelScriptRunner.h"

#include "entities/Creature.h"
#include "game/ItemDrops.h"
#include "entities/GameEntityType.h"
#include "entities/HerbBundleEntity.h"
#include "entities/MissileBoulder.h"
#include "entities/MissileStone.h"
#include "entities/MissileObject.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/CreatureDefinition.h"
#include "creatureaction/CreatureActionWalkToTile.h"
#include "creaturemood/CreatureMood.h"
#include "entities/Tile.h"
#include "game/Campaign.h"
#include "game/CombatGroupManager.h"
#include "game/RaidManager.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "giftboxes/GiftBoxItem.h"
#include "goals/Goal.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "ODApplication.h"
#include "rooms/Room.h"
#include "rooms/FencedRoom.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomType.h"
#include "sound/KeeperLines.h"
#include "spells/Spell.h"
#include "spells/SpellCallToWar.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "traps/TrapDoor.h"
#include "traps/TrapManager.h"
#include "traps/TrapType.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/MakeUnique.h"
#include "utils/Translation.h"

#include <algorithm>
#include <cstdlib>
#include <list>
#include <set>
#include <vector>

namespace
{

//! \brief Scale that turns a ratio into percent (creature health condition)
static const double PERCENT_SCALE = 100.0;

//! \brief Fullness of a solid tile in percent
static const double TILE_FULLNESS_SOLID = 100.0;

//! \brief Amount of gold a creature steals at once when its definition gives none
static const int32_t DEFAULT_STEAL_GOLD_AMOUNT = 200;

//! \brief Distance in tiles inside which a creature counts as near the heart and stays to fight
static const int32_t NEAR_HEART_DISTANCE = 4;

//! \brief Distance in tiles inside which a creature counts as arrived at the tile it walks to
static const int32_t ARRIVED_DISTANCE = 2;

//! \brief Converts level seconds to game turns.
int64_t secondsToTurns(int64_t seconds)
{
    return static_cast<int64_t>(static_cast<double>(seconds) * ODApplication::turnsPerSecond);
}

//! \brief True if the creature belongs to the seat; seat -1 matches every creature.
bool isSeatMatching(const Creature* creature, int32_t seatId)
{
    if(seatId < 0)
        return true;

    return (creature->getSeat() != nullptr) && (creature->getSeat()->getId() == seatId);
}

//! Seat -1 matches every tile, seat 0 the tiles that nobody claimed
bool isTileOwnerMatching(const Tile* tile, int32_t seatId)
{
    if(seatId < 0)
        return true;

    if(tile->getSeat() == nullptr)
        return seatId == 0;

    return tile->getSeat()->getId() == seatId;
}

//! The tile kinds of the level scripts (see LevelScript.h)
bool isTileOfKind(const Tile* tile, const std::string& kind)
{
    TileVisual visual = tile->getTileVisual();
    if(kind == "rock")
        return visual == TileVisual::dirtFull;
    if(kind == "path")
        return (visual == TileVisual::dirtGround) || (visual == TileVisual::goldGround) || (visual == TileVisual::gemGround);
    if(kind == "gold")
        return visual == TileVisual::goldFull;
    if(kind == "gems")
        return visual == TileVisual::gemFull;
    if(kind == "claimed")
        return visual == TileVisual::claimedGround;
    if(kind == "wall")
        return visual == TileVisual::claimedFull;
    if(kind == "water")
        return visual == TileVisual::waterGround;
    if(kind == "lava")
        return visual == TileVisual::lavaGround;
    if(kind == "impenetrable")
        return (visual == TileVisual::rockFull) || (visual == TileVisual::rockGround);
    if(kind == "manawell")
        return tile->getType() == TileType::manaWell;

    Room* room = tile->getCoveringRoom();
    if(room == nullptr)
        return false;

    RoomType roomType = RoomManager::getRoomTypeFromRoomName(kind);
    return (roomType != RoomType::nullRoomType) && (room->getType() == roomType);
}

//! \brief Matches an exact class, every class when empty, or nonworkers for the @fighters filter.
bool isClassMatching(const Creature* creature, const std::string& className)
{
    if(className == "@fighters")
        return !creature->getDefinition()->isWorker();
    return className.empty() || (creature->getDefinition()->getClassName() == className);
}

//! \brief True if the level made guards of the seat (-1: of any seat) and none of them stands any more: each is dead,
//! gone from the map, imprisoned or won over by another seat (condition guards cleared, levelScriptGuardStands).
bool areGuardsCleared(GameMap& gameMap, const LevelScript& script, int32_t seatId)
{
    bool anyGuard = false;
    for(const std::pair<const std::string, int32_t>& guard : script.getGuards())
    {
        if((seatId >= 0) && (guard.second != seatId))
            continue;

        anyGuard = true;
        const Creature* creature = gameMap.getCreature(guard.first);
        const bool exists = (creature != nullptr) && (creature->getIsOnMap() || creature->isInHand());
        const int32_t seatNow = ((creature != nullptr) && (creature->getSeat() != nullptr)) ?
            creature->getSeat()->getId() : -1;
        if(levelScriptGuardStands(exists, exists && creature->isAlive(), exists && creature->isInPrison(), seatNow,
            guard.second))
        {
            return false;
        }
    }
    return anyGuard;
}

//! Presentation-only ground checks use actual built surfaces rather than diggable-path heuristics.
//! \brief Checks an open dry surface, physical doors and arena fences without requiring any living creature.
bool isDryGroundPassable(Seat* seat, Tile* start, Tile* tile)
{
    if(seat == nullptr || tile == nullptr || tile->getFullness() != 0.0)
        return false;
    if((tile->getType() == TileType::water || tile->getType() == TileType::lava) && !tile->getHasBridge())
        return false;
    Trap* trap = tile->getCoveringTrap();
    if(trap != nullptr && trap->isDoor())
    {
        if(trap->appearsAsWallForSeat(tile, seat) || !static_cast<TrapDoor*>(trap)->isGroundPassageOpen(tile))
            return false;
    }
    Room* room = tile->getCoveringRoom();
    if(room != nullptr)
    {
        if(room->getType() == RoomType::arena)
        {
            const std::vector<Tile*>& interior = static_cast<FencedRoom*>(room)->getActualRoomTiles();
            if(std::find(interior.begin(), interior.end(), tile) != interior.end() &&
               std::find(interior.begin(), interior.end(), start) == interior.end())
                return false;
        }
        return true;
    }
    // These are the ordinary dry surfaces accepted by Tile::getCreatureSpeedDefault.
    return tile->getType() == TileType::dirt || tile->getType() == TileType::gold ||
        tile->getType() == TileType::rock || tile->getType() == TileType::manaWell;
}

//! \brief Finds actual cardinal ground connectivity; no digging, damage, swimming or flying is assumed.
bool areGroundPointsConnected(GameMap& gameMap, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    Tile* start = gameMap.getTile(cond.mX1, cond.mY1);
    Tile* end = gameMap.getTile(cond.mX2, cond.mY2);
    if(!isDryGroundPassable(seat, start, start) || !isDryGroundPassable(seat, start, end))
        return false;
    std::set<Tile*> visited;
    std::vector<Tile*> pending;
    visited.insert(start);
    pending.push_back(start);
    for(size_t index = 0; index < pending.size(); ++index)
    {
        Tile* tile = pending[index];
        if(tile == end)
            return true;
        for(Tile* neighbor : tile->getAllNeighbors())
        {
            if(visited.count(neighbor) != 0 || !isDryGroundPassable(seat, start, neighbor))
                continue;
            visited.insert(neighbor);
            pending.push_back(neighbor);
        }
    }
    return false;
}

//! \brief True if the item bag with the name of the condition (any item bag for "any") lies on open ground that the
//! seat sees now (condition lootbag seen).
bool isItemBagSeen(GameMap& gameMap, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    if(seat == nullptr)
        return false;

    for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
    {
        if((entity->getObjectType() != GameEntityType::itemBagEntity) || !entity->getIsOnMap())
            continue;
        if((cond.mName != "any") && (entity->getName() != cond.mName))
            continue;
        Tile* tile = entity->getPositionTile();
        if((tile != nullptr) && !tile->isFullTile() && seat->hasVisionOnTile(tile))
            return true;
    }
    return false;
}

//! \brief True if the chest with the name of the condition (any chest for "any": an item gift box) lies on open ground
//! that the seat sees now (condition chest seen); a chest in a hand or carried by a worker lies on no ground.
bool isChestSeen(GameMap& gameMap, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    if(seat == nullptr)
        return false;

    for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
    {
        if((entity->getObjectType() != GameEntityType::giftBoxEntity) || !entity->getIsOnMap() ||
           (static_cast<GiftBoxEntity*>(entity)->getGiftBoxType() != GiftBoxType::item))
            continue;
        if((cond.mName != "any") && (entity->getName() != cond.mName))
            continue;
        Tile* tile = entity->getPositionTile();
        if((tile != nullptr) && !tile->isFullTile() && seat->hasVisionOnTile(tile))
            return true;
    }
    return false;
}

//! \brief The chests of the level file that are not opened yet: on the ground, in a hand or carried by a worker
//! (condition chest cracked all).
uint32_t countUnopenedLevelChests(GameMap& gameMap)
{
    uint32_t count = 0;
    for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
    {
        if((entity->getObjectType() != GameEntityType::giftBoxEntity) ||
           (static_cast<GiftBoxEntity*>(entity)->getGiftBoxType() != GiftBoxType::item))
            continue;
        if(static_cast<GiftBoxItem*>(entity)->isLevelChest())
            ++count;
    }
    return count;
}

//! \brief True if a herb bundle (of the herb of the condition, any herb for "any") lies on open ground that the seat
//! sees now (condition herb seen).
bool isHerbBundleSeen(GameMap& gameMap, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    if(seat == nullptr)
        return false;

    for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
    {
        if((entity->getObjectType() != GameEntityType::herbBundleEntity) || !entity->getIsOnMap())
            continue;
        if((cond.mName != "any") && (static_cast<HerbBundleEntity*>(entity)->getHerb() != cond.mName))
            continue;
        Tile* tile = entity->getPositionTile();
        if((tile != nullptr) && !tile->isFullTile() && seat->hasVisionOnTile(tile))
            return true;
    }
    return false;
}

//! \brief Gives the human keepers Summon champion now when the campaign offers it in the played level (the last
//! Heartstone shard was just found in a level with Champion=1): a forbidden spell is allowed and the spell is added,
//! as the make action does. Nothing happens while the campaign does not offer it.
void grantSummonChampion(GameMap& gameMap)
{
    if(!Campaign::getSingleton().isLevelChampionAvailable())
        return;

    for(Seat* seat : gameMap.getSeats())
    {
        if(seat->isRogueSeat() || (seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman() ||
           seat->isSkillDone(SkillType::spellSummonChampion))
        {
            continue;
        }

        if(seat->isSkillNotAllowed(SkillType::spellSummonChampion))
            seat->setSkillAvailability(SkillType::spellSummonChampion, true, false);

        seat->addSkill(SkillType::spellSummonChampion);
        OD_LOG_INF("Level script: the complete Heartstone offers Summon champion to seat "
            + Helper::toString(seat->getId()));
    }
}

//! \brief Counts the rooms of the type of the condition, of any owner, that have a tile the seat sees now; with a
//! region only the rooms that have a tile in it (condition roomseen).
int64_t countRoomsSeen(GameMap& gameMap, const LevelScript& script, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    if(seat == nullptr)
        return 0;

    RoomType roomType = RoomManager::getRoomTypeFromRoomName(cond.mName);
    if(roomType == RoomType::nullRoomType)
    {
        OD_LOG_ERR("Level script: unknown room name=" + cond.mName);
        return 0;
    }
    const LevelScriptRegion* region = nullptr;
    if(!cond.mName2.empty())
    {
        region = script.getRegion(cond.mName2);
        if(region == nullptr)
        {
            OD_LOG_ERR("Level script: unknown region name=" + cond.mName2);
            return 0;
        }
    }

    int64_t count = 0;
    for(Room* room : gameMap.getRoomsByType(roomType))
    {
        bool inRegion = (region == nullptr);
        bool seen = false;
        for(Tile* tile : room->getCoveredTiles())
        {
            inRegion = inRegion || region->contains(tile->getX(), tile->getY());
            seen = seen || seat->hasVisionOnTile(tile);
        }
        if(inRegion && seen)
            ++count;
    }
    return count;
}

//! \brief Counts the skills the seat has researched (or got from the level file) that match the kinds of the
//! condition (condition researched).
int64_t countSkillsResearched(GameMap& gameMap, const LevelScriptCondition& cond)
{
    Seat* seat = gameMap.getSeatById(cond.mSeatId);
    if(seat == nullptr)
        return 0;

    int64_t count = 0;
    for(uint32_t index = 1; index < static_cast<uint32_t>(SkillType::countSkill); ++index)
    {
        SkillType type = static_cast<SkillType>(index);
        if(seat->isSkillDone(type) && levelScriptSkillMatches(cond.mName, Skills::toString(type)))
            ++count;
    }
    return count;
}

//! \brief Evaluates gameplay conditions, living captivity and read-only objective presentation predicates, the
//! state of the raid and the conditions of the tutorial and the campaign hints and goals (the chests seen and cracked
//! included).
//! \param gameMap The server game map.
//! \param script The level script (flags, timers, regions).
//! \param cond The condition to test.
//! \return True if the condition holds now.
bool isConditionMet(GameMap& gameMap, const LevelScript& script, const LevelScriptCondition& cond)
{
    switch(cond.mType)
    {
        case LevelScriptConditionType::time:
            return gameMap.getTurnNumber() >= secondsToTurns(cond.mNumber);
        case LevelScriptConditionType::region:
        {
            LevelScriptRegion area(cond.mName, cond.mX1, cond.mY1, cond.mX2, cond.mY2);
            if(!cond.mName.empty())
            {
                const LevelScriptRegion* region = script.getRegion(cond.mName);
                if(region == nullptr)
                {
                    OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                    return false;
                }
                area = *region;
            }
            int64_t numInArea = 0;
            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive())
                    continue;

                if(!isSeatMatching(creature, cond.mSeatId) || !isClassMatching(creature, cond.mName2))
                    continue;

                Tile* tile = creature->getPositionTile();
                if(tile == nullptr)
                    continue;

                if(area.contains(tile->getX(), tile->getY()))
                    ++numInArea;
            }
            return levelScriptCompare(numInArea, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::creatures:
        {
            int64_t count = 0;
            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive())
                    continue;

                if(isSeatMatching(creature, cond.mSeatId) && isClassMatching(creature, cond.mName2))
                    ++count;
            }
            return levelScriptCompare(count, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::room:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            RoomType roomType = RoomManager::getRoomTypeFromRoomName(cond.mName);
            if(roomType == RoomType::nullRoomType)
            {
                OD_LOG_ERR("Level script: unknown room name=" + cond.mName);
                return false;
            }
            return levelScriptCompare(static_cast<int64_t>(seat->getNbRooms(roomType)), cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::creaturesAtHeart:
        {
            int64_t count = 0;
            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive() || !creature->getIsOnMap() || !isSeatMatching(creature, cond.mSeatId))
                    continue;
                Tile* tile = creature->getPositionTile();
                if(tile == nullptr)
                    continue;
                Room* room = tile->getCoveringRoom();
                if(room != nullptr && room->getType() == RoomType::dungeonTemple && room->getSeat() != nullptr &&
                   room->getSeat()->getId() == cond.mSeatId)
                    ++count;
            }
            return levelScriptCompare(count, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::objectiveState:
            return static_cast<int64_t>(script.getObjectiveState(cond.mSeatId, cond.mName)) == cond.mNumber;
        case LevelScriptConditionType::groundConnected:
            return areGroundPointsConnected(gameMap, cond);
        case LevelScriptConditionType::roomFootprintClaimed:
        case LevelScriptConditionType::groundFootprintClaimed:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;
            for(int32_t x = std::min(cond.mX1, cond.mX2); x <= std::max(cond.mX1, cond.mX2); ++x)
            {
                for(int32_t y = std::min(cond.mY1, cond.mY2); y <= std::max(cond.mY1, cond.mY2); ++y)
                {
                    Tile* tile = gameMap.getTile(x, y);
                    if(tile == nullptr || tile->getFullness() != 0.0 || tile->getSeat() != seat ||
                       tile->getClaimedPercentage() < 1.0 || !tile->isClaimedForSeat(seat))
                        return false;
                    Room* room = tile->getCoveringRoom();
                    if((room != nullptr && room->getSeat() != seat) ||
                       (cond.mType == LevelScriptConditionType::roomFootprintClaimed && room == nullptr))
                        return false;
                }
            }
            return true;
        }
        case LevelScriptConditionType::trapGone:
            return gameMap.getTrapByName(cond.mName) == nullptr;
        case LevelScriptConditionType::minedInRegion:
            return script.getRegion(cond.mName) != nullptr &&
                levelScriptCompare(script.getGoldMinedInRegion(cond.mSeatId, cond.mName), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::killedInRegion:
            return script.wasCreatureKilledInRegion(cond.mName, cond.mName2);
        case LevelScriptConditionType::spawnCleared:
            return script.areSpawnsCleared(cond.mName, cond.mNumber, cond.mSeatId);
        case LevelScriptConditionType::triggerFired:
            for(const LevelScriptTrigger& trigger : script.getTriggers())
            {
                if(trigger.mName == cond.mName)
                    return (trigger.mTimesFired > 0) == (cond.mNumber != 0);
            }
            return false;
        case LevelScriptConditionType::goalMet:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;
            for(unsigned int i = 0; i < seat->numUncompleteGoals(); ++i)
            {
                Goal* goal = seat->getUncompleteGoal(i);
                if(goal->getName() == cond.mName &&
                   (cond.mName2.empty() || goal->getArguments() == cond.mName2) &&
                   !goal->isFailed(*seat, gameMap) && goal->isMet(*seat, gameMap))
                    return true;
            }
            for(unsigned int i = 0; i < seat->numCompletedGoals(); ++i)
            {
                Goal* goal = seat->getCompletedGoal(i);
                if(goal->getName() == cond.mName &&
                   (cond.mName2.empty() || goal->getArguments() == cond.mName2) &&
                   !goal->isFailed(*seat, gameMap) && goal->isMet(*seat, gameMap))
                    return true;
            }
            return false;
        }
        case LevelScriptConditionType::goal:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            for(unsigned int i = 0; i < seat->numCompletedGoals(); ++i)
            {
                if(seat->getCompletedGoal(i)->getName() == cond.mName)
                    return true;
            }
            return false;
        }
        case LevelScriptConditionType::flag:
        {
            int64_t reference = cond.mName2.empty() ? cond.mNumber : script.getFlag(cond.mName2);
            return levelScriptCompare(script.getFlag(cond.mName), cond.mCompare, reference);
        }
        case LevelScriptConditionType::timer:
            return levelScriptCompare(script.getTimerTurns(cond.mName), cond.mCompare, secondsToTurns(cond.mNumber));
        case LevelScriptConditionType::boulderInRegion:
        {
            const LevelScriptRegion* region = script.getRegion(cond.mName);
            if(region == nullptr)
            {
                OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                return false;
            }

            int64_t numBoulders = 0;
            for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
            {
                if(entity->getObjectType() != GameEntityType::missileObject)
                    continue;

                if(static_cast<MissileObject*>(entity)->getMissileType() != MissileObjectType::boulder)
                    continue;

                Tile* tile = entity->getPositionTile();
                if((tile != nullptr) && region->contains(tile->getX(), tile->getY()))
                    ++numBoulders;
            }
            return levelScriptCompare(numBoulders, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::possessedInRegion:
        {
            const LevelScriptRegion* region = script.getRegion(cond.mName);
            if(region == nullptr)
            {
                OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                return false;
            }

            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive() || !creature->isPossessed() || !isSeatMatching(creature, cond.mSeatId) ||
                   !isClassMatching(creature, cond.mName2))
                {
                    continue;
                }

                Tile* tile = creature->getPositionTile();
                if((tile != nullptr) && region->contains(tile->getX(), tile->getY()))
                    return true;
            }
            return false;
        }
        case LevelScriptConditionType::tileKinds:
        case LevelScriptConditionType::tilesTagged:
        {
            const LevelScriptRegion* region = script.getRegion(cond.mName);
            if(region == nullptr)
            {
                OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                return false;
            }

            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            Player* player = (seat != nullptr) ? seat->getPlayer() : nullptr;
            if((cond.mType == LevelScriptConditionType::tilesTagged) && (player == nullptr))
                return false;

            int64_t numTiles = 0;
            int64_t numDiggable = 0;
            for(int32_t x = std::min(region->mX1, region->mX2); x <= std::max(region->mX1, region->mX2); ++x)
            {
                for(int32_t y = std::min(region->mY1, region->mY2); y <= std::max(region->mY1, region->mY2); ++y)
                {
                    Tile* tile = gameMap.getTile(x, y);
                    if(tile == nullptr)
                        continue;

                    if(cond.mType == LevelScriptConditionType::tileKinds)
                    {
                        if(isTileOwnerMatching(tile, cond.mSeatId) && isTileOfKind(tile, cond.mName2))
                            ++numTiles;
                    }
                    else
                    {
                        if(tile->isDiggable(seat))
                        {
                            ++numDiggable;
                            if(tile->getMarkedForDigging(player))
                                ++numTiles;
                        }
                    }
                }
            }
            if((cond.mType == LevelScriptConditionType::tilesTagged) && (cond.mNumber < 0))
                return (numDiggable > 0) && (numTiles == numDiggable);

            return levelScriptCompare(numTiles, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::creatureEvent:
        {
            if(cond.mName2 == "created")
            {
                // The creature (or the party) is there: it was placed by the level or created by an action
                int64_t numCreated = (gameMap.getCreature(cond.mName) != nullptr) ? 1 : 0;
                std::vector<std::string> members = script.getPartyMemberNames(cond.mName);
                for(const std::string& member : members)
                {
                    if(gameMap.getCreature(member) != nullptr)
                        ++numCreated;
                }
                return levelScriptCompare(numCreated, cond.mCompare, cond.mNumber);
            }
            return levelScriptCompare(script.getEventCount(cond.mName, cond.mName2), cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::playerSlaps:
            return levelScriptCompare(script.getSlaps(cond.mSeatId), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::roomFurniture:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            RoomType roomType = RoomManager::getRoomTypeFromRoomName(cond.mName);
            if(roomType == RoomType::nullRoomType)
            {
                OD_LOG_ERR("Level script: unknown room name=" + cond.mName);
                return false;
            }

            int64_t numObjects = 0;
            for(Room* room : gameMap.getRoomsByTypeAndSeat(roomType, seat))
                numObjects += static_cast<int64_t>(room->getBuildingObjects().size());

            return levelScriptCompare(numObjects, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::dungeonBreached:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive() || !creature->getIsOnMap() || (creature->getSeat() == nullptr))
                    continue;

                if(creature->getSeat()->isRogueSeat() || creature->getSeat()->isAlliedSeat(seat))
                    continue;

                Tile* tile = creature->getPositionTile();
                if((tile != nullptr) && tile->isClaimedForSeat(seat))
                    return true;
            }
            return false;
        }
        case LevelScriptConditionType::portalActive:
            return script.isPortalOff(cond.mSeatId) == (cond.mNumber == 0);
        case LevelScriptConditionType::creatureAlive:
        {
            Creature* creature = gameMap.getCreature(cond.mName);
            bool isAlive = (creature != nullptr) && creature->isAlive();
            return isAlive == (cond.mNumber != 0);
        }
        case LevelScriptConditionType::creatureReached:
        {
            Creature* creature = gameMap.getCreature(cond.mName);
            if((creature == nullptr) || !creature->isAlive() || (creature->getPositionTile() == nullptr))
                return false;

            Tile* tile = creature->getPositionTile();
            if(!cond.mName2.empty())
            {
                const LevelScriptRegion* region = script.getRegion(cond.mName2);
                if(region == nullptr)
                {
                    OD_LOG_ERR("Level script: unknown region name=" + cond.mName2);
                    return false;
                }
                return region->contains(tile->getX(), tile->getY());
            }

            Room* room = tile->getCoveringRoom();
            return (room != nullptr) && (room->getType() == RoomType::dungeonTemple) &&
                (room->getSeat() != nullptr) && (room->getSeat()->getId() == cond.mSeatId);
        }
        case LevelScriptConditionType::shotKilled:
            return script.wasShotKilled(cond.mSeatId, cond.mName);
        case LevelScriptConditionType::attackedRegion:
            return script.wasRegionAttacked(cond.mSeatId, static_cast<int32_t>(cond.mNumber), cond.mName);
        case LevelScriptConditionType::crossedRegion:
            return script.wasRegionCrossed(cond.mSeatId, cond.mName, cond.mName2, cond.mAfterTrigger);
        case LevelScriptConditionType::raidState:
            return gameMap.getRaid().isStateMet(cond.mName, static_cast<uint32_t>(cond.mNumber));
        case LevelScriptConditionType::cameraUsed:
            return script.getEventCount(LevelScript::seatTag(cond.mSeatId), "camera:" + cond.mName) > 0;
        case LevelScriptConditionType::menuOpened:
            return script.getEventCount(LevelScript::seatTag(cond.mSeatId), "menu:" + cond.mName) > 0;
        case LevelScriptConditionType::tutorialContinued:
            return script.getEventCount(LevelScript::seatTag(cond.mSeatId), "continue:" + cond.mName) > 0;
        case LevelScriptConditionType::creaturesAte:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId),
                cond.mName2.empty() ? std::string("ate") : "ate:" + cond.mName2), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::trapFired:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId), "trapfired"),
                cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::bagFound:
            return script.isBagFound(cond.mSeatId, cond.mName);
        case LevelScriptConditionType::bagSeen:
            return isItemBagSeen(gameMap, cond);
        case LevelScriptConditionType::chestSeen:
            return isChestSeen(gameMap, cond);
        case LevelScriptConditionType::chestCracked:
            if(cond.mName == "all")
                return script.areAllChestsCracked(cond.mSeatId, countUnopenedLevelChests(gameMap));
            return script.isChestCracked(cond.mSeatId, cond.mName);
        case LevelScriptConditionType::potionsBrewed:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId),
                cond.mName2.empty() ? std::string("brewed") : "brewed:" + cond.mName2), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::skillsResearched:
            return levelScriptCompare(countSkillsResearched(gameMap, cond), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::herbSeen:
            return isHerbBundleSeen(gameMap, cond);
        case LevelScriptConditionType::roomSeen:
            return levelScriptCompare(countRoomsSeen(gameMap, script, cond), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::prisonSkeletons:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId), "prisonskeleton"),
                cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::ectoplasmPressed:
        case LevelScriptConditionType::ectoplasmStolen:
        case LevelScriptConditionType::ectoplasmCarriedOff:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId), "ectoplasm" + cond.mName),
                cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::prisonersTurned:
            return levelScriptCompare(script.getEventCount(LevelScript::seatTag(cond.mSeatId),
                cond.mName2.empty() ? std::string("turned") : "turned:" + cond.mName2), cond.mCompare, cond.mNumber);
        case LevelScriptConditionType::guardsCleared:
            return areGuardsCleared(gameMap, script, cond.mSeatId);
        case LevelScriptConditionType::deliveredStone:
            for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
            {
                if(entity->getObjectType() != GameEntityType::missileObject ||
                   static_cast<MissileObject*>(entity)->getMissileType() != MissileObjectType::stone)
                    continue;
                const MissileStone* stone = static_cast<MissileStone*>(entity);
                if(stone->getMissionIdentity() == cond.mName && stone->isDelivered())
                    return true;
            }
            return false;
        case LevelScriptConditionType::carryingStone:
            return script.getStoneCarriers().count(cond.mName) != 0;
        case LevelScriptConditionType::stoneInRegion:
        {
            const LevelScriptRegion* region = script.getRegion(cond.mName);
            if(region == nullptr)
            {
                OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                return false;
            }

            int64_t numStones = 0;
            for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
            {
                if(entity->getObjectType() != GameEntityType::missileObject)
                    continue;

                if(static_cast<MissileObject*>(entity)->getMissileType() != MissileObjectType::stone)
                    continue;

                Tile* tile = entity->getPositionTile();
                if((tile != nullptr) && region->contains(tile->getX(), tile->getY()))
                    ++numStones;
            }
            return levelScriptCompare(numStones, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::seatDefeated:
        {
            Player* player = gameMap.getPlayerBySeatId(cond.mSeatId);
            return (player != nullptr) && player->getHasLost();
        }
        case LevelScriptConditionType::heldCreature:
        {
            Creature* creature = gameMap.getCreature(cond.mName);
            if(creature == nullptr)
                return false;
            Seat* owner = creature->getSeat();
            Seat* jailer = creature->getSeatPrison();
            return levelScriptCreatureHeld(cond.mSeatId, owner != nullptr ? owner->getId() : -1,
                jailer != nullptr ? jailer->getId() : -1, creature->isAlive());
        }
        case LevelScriptConditionType::ownsCreature:
        {
            Creature* creature = gameMap.getCreature(cond.mName);
            return (creature != nullptr) && creature->isAlive() && isSeatMatching(creature, cond.mSeatId);
        }
        case LevelScriptConditionType::creatureHealth:
        {
            Creature* creature = gameMap.getCreature(cond.mName);
            if((creature == nullptr) || !creature->isAlive() || (creature->getMaxHp() <= 0.0))
                return false;

            int64_t percent = static_cast<int64_t>(PERCENT_SCALE * creature->getHP() / creature->getMaxHp());
            return levelScriptCompare(percent, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::spellKnown:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            SkillType skillType = Skills::fromString(cond.mName);
            return (seat != nullptr) && (skillType != SkillType::nullSkillType) && seat->isSkillDone(skillType);
        }
        case LevelScriptConditionType::trapsBuilt:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            // any, trap, door, one trap name or a comma list of them (levelScriptTrapMatches)
            int64_t numTiles = 0;
            for(Trap* trap : gameMap.getTraps())
            {
                if((trap->getSeat() == seat) &&
                   levelScriptTrapMatches(cond.mName, TrapManager::getTrapNameFromTrapType(trap->getType()), trap->isDoor()))
                    numTiles += static_cast<int64_t>(trap->numCoveredTiles());
            }
            return levelScriptCompare(numTiles, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::roomTiles:
        case LevelScriptConditionType::largestRoom:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            RoomType roomType = RoomManager::getRoomTypeFromRoomName(cond.mName);
            if(roomType == RoomType::nullRoomType)
            {
                OD_LOG_ERR("Level script: unknown room name=" + cond.mName);
                return false;
            }

            int64_t numTiles = 0;
            for(Room* room : gameMap.getRoomsByTypeAndSeat(roomType, seat))
            {
                int64_t roomTiles = static_cast<int64_t>(room->numCoveredTiles());
                if(cond.mType == LevelScriptConditionType::roomTiles)
                    numTiles += roomTiles;
                else
                    numTiles = std::max(numTiles, roomTiles);
            }
            return levelScriptCompare(numTiles, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::gold:
        case LevelScriptConditionType::mana:
        case LevelScriptConditionType::kills:
        case LevelScriptConditionType::goldMined:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            int64_t amount = 0;
            if(cond.mType == LevelScriptConditionType::gold)
                amount = static_cast<int64_t>(seat->getGold());
            else if(cond.mType == LevelScriptConditionType::mana)
                amount = static_cast<int64_t>(seat->getMana());
            else if(cond.mType == LevelScriptConditionType::kills)
                amount = static_cast<int64_t>(seat->getStatistics().mCreaturesKilled);
            else
                amount = static_cast<int64_t>(seat->getGoldMined());

            return levelScriptCompare(amount, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::happyCreatures:
        case LevelScriptConditionType::angryCreatures:
        case LevelScriptConditionType::creaturesAtLevel:
        {
            int64_t count = 0;
            for(Creature* creature : gameMap.getCreatures())
            {
                if(!creature->isAlive())
                    continue;

                if(!isSeatMatching(creature, cond.mSeatId))
                    continue;

                CreatureMoodLevel mood = creature->getMoodValue();
                if(cond.mType == LevelScriptConditionType::happyCreatures)
                {
                    if(mood == CreatureMoodLevel::Happy)
                        ++count;
                }
                else if(cond.mType == LevelScriptConditionType::angryCreatures)
                {
                    if((mood == CreatureMoodLevel::Angry) || (mood == CreatureMoodLevel::Furious))
                        ++count;
                }
                else if((static_cast<int32_t>(creature->getLevel()) >= cond.mX1) && isClassMatching(creature, cond.mName2))
                {
                    ++count;
                }
            }
            return levelScriptCompare(count, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::creaturesLost:
        case LevelScriptConditionType::creaturesPickedUp:
        case LevelScriptConditionType::creaturesDropped:
        case LevelScriptConditionType::creaturesSlapped:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            if(seat == nullptr)
                return false;

            const SeatStatistics& statistics = seat->getStatistics();
            int64_t amount = 0;
            if(cond.mType == LevelScriptConditionType::creaturesLost)
                amount = static_cast<int64_t>(statistics.mCreaturesLost);
            else if(cond.mType == LevelScriptConditionType::creaturesPickedUp)
                amount = static_cast<int64_t>(statistics.mCreaturesPickedUp);
            else if(cond.mType == LevelScriptConditionType::creaturesDropped)
                amount = static_cast<int64_t>(statistics.mCreaturesDropped);
            else
                amount = static_cast<int64_t>(statistics.mCreaturesSlapped);

            return levelScriptCompare(amount, cond.mCompare, cond.mNumber);
        }
        case LevelScriptConditionType::claimed:
        {
            Seat* seat = gameMap.getSeatById(cond.mSeatId);
            const LevelScriptRegion* region = script.getRegion(cond.mName);
            if(seat == nullptr)
                return false;

            if(region == nullptr)
            {
                OD_LOG_ERR("Level script: unknown region name=" + cond.mName);
                return false;
            }

            int64_t numTiles = 0;
            int64_t numClaimed = 0;
            for(int32_t x = std::min(region->mX1, region->mX2); x <= std::max(region->mX1, region->mX2); ++x)
            {
                for(int32_t y = std::min(region->mY1, region->mY2); y <= std::max(region->mY1, region->mY2); ++y)
                {
                    Tile* tile = gameMap.getTile(x, y);
                    if(tile == nullptr)
                        continue;

                    ++numTiles;
                    if(tile->isClaimedForSeat(seat))
                        ++numClaimed;
                }
            }
            if(cond.mNumber < 0)
                return (numTiles > 0) && (numClaimed == numTiles);

            return numClaimed >= cond.mNumber;
        }
    }
    return false;
}

//! \brief The players an action is meant for: the player of the seat or, with seat -1,
//! every human player that did not lose.
std::vector<Player*> getTargetPlayers(GameMap& gameMap, int32_t seatId)
{
    std::vector<Player*> players;
    if(seatId >= 0)
    {
        Player* player = gameMap.getPlayerBySeatId(seatId);
        if((player != nullptr) && player->getIsHuman())
            players.push_back(player);

        return players;
    }

    for(Player* player : gameMap.getPlayers())
    {
        if(player->getIsHuman() && !player->getHasLost())
            players.push_back(player);
    }
    return players;
}

//! \brief Sends a chat message to the players an action is meant for. The text is a text reference or, for the text of a
//! level file, "@<key>" or a plain text; every client shows it in its own language.
void sendMessage(GameMap& gameMap, int32_t seatId, const std::string& text)
{
    for(Player* player : getTargetPlayers(gameMap, seatId))
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, player);
        serverNotification->mPacket << text << EventShortNoticeType::majorGameEvent;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief The highest step of the tutorialstep actions of the script: the number of steps the tutorial window shows.
int64_t getTutorialStepCount(const LevelScript& script)
{
    int64_t total = 0;
    for(const LevelScriptTrigger& trigger : script.getTriggers())
    {
        for(const LevelScriptAction& action : trigger.mActions)
        {
            if(action.mType == LevelScriptActionType::tutorialStep)
                total = std::max(total, action.mNumber);
        }
    }
    return total;
}

//! \brief Changes the tutorial window of the seat by a tutorial action: a step or a hint opens it with its text, its
//! "Continue" button, arrow, tile area to mark and glowing HUD button; a tick marks the shown step as done (without
//! glow, arrow and area); closing a hint marks it done and closes the window (the client shows the green tick before it
//! disappears).
void changeTutorialWindow(LevelScript& script, int32_t seatId, const LevelScriptAction& action)
{
    LevelScriptTutorialState state = script.getTutorialState(seatId);
    switch(action.mType)
    {
        case LevelScriptActionType::tutorialStep:
        case LevelScriptActionType::tutorialHint:
        {
            const bool step = (action.mType == LevelScriptActionType::tutorialStep);
            state = LevelScriptTutorialState();
            state.mShown = true;
            state.mStep = step ? action.mNumber : 0;
            state.mTotal = step ? std::max(action.mNumber, getTutorialStepCount(script)) : 0;
            state.mContinue = (action.mY2 != 0);
            state.mHintId = step ? std::string() : action.mObjectiveId;
            state.mVoice = step ? std::string() : action.mParty;
            state.mText = action.mText;
            state.mGlow = action.mGlow;
            state.mArrow = (action.mX2 != 0);
            state.mArrowX = state.mArrow ? action.mX : 0;
            state.mArrowY = state.mArrow ? action.mY : 0;
            state.mArea = action.mArea;
            state.mAreaX1 = state.mArea ? action.mAreaX1 : 0;
            state.mAreaY1 = state.mArea ? action.mAreaY1 : 0;
            state.mAreaX2 = state.mArea ? action.mAreaX2 : 0;
            state.mAreaY2 = state.mArea ? action.mAreaY2 : 0;
            break;
        }
        case LevelScriptActionType::tutorialTick:
            if(!state.mShown || (state.mStep != action.mNumber))
                return;
            state.mDone = true;
            state.mContinue = false;
            state.mGlow.clear();
            state.mArrow = false;
            state.mArea = false;
            break;
        case LevelScriptActionType::tutorialHintClose:
            if(!state.mShown || (state.mStep != 0) || (state.mHintId != action.mObjectiveId))
                return;
            state.mDone = true;
            state.mShown = false;
            state.mContinue = false;
            state.mGlow.clear();
            state.mArrow = false;
            state.mArea = false;
            break;
        default:
            return;
    }
    script.setTutorialState(seatId, state);
}
//! \brief Spawns the existing group unchanged and optionally observes actual instances for a goal condition.
//! Announces each class only after its first successful arrival for the receiving human seat. The creatures of one
//! spawn action are registered as one hero wave (combat system H1: heroes form their own groups of five).
void spawnCreatures(GameMap& gameMap, const LevelScriptAction& action,
    const std::string& sourceTrigger = "", int64_t sourceAction = -1)
{
    Seat* seat = gameMap.getSeatById(action.mSeatId);
    if(seat == nullptr)
    {
        OD_LOG_ERR("Level script: spawn on unknown seat id=" + Helper::toString(action.mSeatId));
        return;
    }

    Tile* tile = gameMap.getTile(action.mX, action.mY);
    if(tile == nullptr)
    {
        OD_LOG_ERR("Level script: spawn on unknown tile " + Helper::toString(action.mX) + "," + Helper::toString(action.mY));
        return;
    }

    Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(tile->getX()), static_cast<Ogre::Real>(tile->getY()), 0.0f);
    uint32_t maxCreatures = ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute();
    uint32_t numCreatures = seat->getNumCreaturesFighters();
    // Same rule as the wave portals: only the absolute creature limit counts
    std::vector<std::string> waveNames;
    for(std::size_t index = 0; index < action.mCreatures.size(); ++index)
    {
        const std::pair<std::string, uint32_t>& p = action.mCreatures[index];
        if(numCreatures >= maxCreatures)
            break;

        const CreatureDefinition* classToSpawn = gameMap.getClassDescription(p.first);
        if(classToSpawn == nullptr)
        {
            OD_LOG_ERR("Level script: wrong creature class=" + p.first);
            continue;
        }

        Creature* newCreature = new Creature(&gameMap, classToSpawn, seat, spawnPosition);
        // A creature that conditions refer to by name gets that name, if it is free
        if((index < action.mCreatureNames.size()) && !action.mCreatureNames[index].empty() &&
           (gameMap.getCreature(action.mCreatureNames[index]) == nullptr))
        {
            newCreature->setName(action.mCreatureNames[index]);
        }
        newCreature->setLevel(p.second);
        newCreature->setHP(newCreature->getMaxHp());

        OD_LOG_INF("Level script spawns a creature class=" + classToSpawn->getClassName()
            + ", name=" + newCreature->getName() + ", seatId=" + Helper::toString(seat->getId()));

        newCreature->addToGameMap();
        if(seat->getPlayerType() != Seat::PLAYER_TYPE_HUMAN && seat->getPlayerType() != Seat::PLAYER_TYPE_AI)
            ItemDrops::outfit(*newCreature, "hero");
        if(!sourceTrigger.empty())
            gameMap.getLevelScript().observeSpawn(sourceTrigger, sourceAction, newCreature->getName());
        if(!action.mParty.empty())
            gameMap.getLevelScript().addPartyMember(action.mParty, newCreature->getName());

        newCreature->createMesh();
        newCreature->setPosition(newCreature->getPosition());
        seat->notifyCreatureArrival(classToSpawn->getClassName());
        waveNames.push_back(newCreature->getName());
        ++numCreatures;
    }
    // H1: the creatures of the action form their own groups of five (only heroes; the manager ignores the others)
    gameMap.getCombatGroups().registerWave(waveNames);

    if(action.mTargetSeatId < 0)
        return;

    // As the wave portals do, the group is sent to the dungeon of the target seat with a call to war.
    // If there already is one, it is not replaced.
    for(Spell* spell : gameMap.getSpells())
    {
        if(spell->getSpellType() == SpellType::callToWar)
            return;
    }

    for(Room* room : gameMap.getRoomsByType(RoomType::dungeonTemple))
    {
        if(room->getSeat()->getId() != action.mTargetSeatId)
            continue;

        Tile* targetTile = room->getCentralTile();
        if(targetTile == nullptr)
            continue;

        SpellCallToWar* spell = new SpellCallToWar(&gameMap);
        spell->setSeat(seat);
        spell->addToGameMap();
        Ogre::Vector3 targetPosition(static_cast<Ogre::Real>(targetTile->getX()),
                                     static_cast<Ogre::Real>(targetTile->getY()),
                                     static_cast<Ogre::Real>(0.0));
        spell->createMesh();
        spell->setPosition(targetPosition);
        return;
    }
}

//! The number of turns the tiles of a revealed region stay visible: shown once, then they count as seen
const uint32_t REVEAL_REGION_TURNS = 1;

//! \brief The tiles of the region stay visible to the seat, as the tiles revealed by a
//! tortured creature do: they are shown once and then count as seen.
void revealRegion(GameMap& gameMap, const LevelScript& script, const LevelScriptAction& action)
{
    const LevelScriptRegion* region = script.getRegion(action.mText);
    if(region == nullptr)
    {
        OD_LOG_ERR("Level script: reveal of unknown region name=" + action.mText);
        return;
    }

    std::vector<Tile*> tiles;
    for(int32_t x = std::min(region->mX1, region->mX2); x <= std::max(region->mX1, region->mX2); ++x)
    {
        for(int32_t y = std::min(region->mY1, region->mY2); y <= std::max(region->mY1, region->mY2); ++y)
        {
            Tile* tile = gameMap.getTile(x, y);
            if(tile != nullptr)
                tiles.push_back(tile);
        }
    }

    for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
        player->getSeat()->revealTiles(tiles, REVEAL_REGION_TURNS);
}

//! \brief A room, trap, door or spell becomes available to the seat, as if it was researched.
//! A skill the level had forbidden is allowed again.
void makeSkillAvailable(GameMap& gameMap, const LevelScriptAction& action)
{
    SkillType skillType = Skills::fromString(action.mText);
    if(skillType == SkillType::nullSkillType)
    {
        OD_LOG_ERR("Level script: make of unknown skill name=" + action.mText);
        return;
    }

    for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
    {
        Seat* seat = player->getSeat();
        if(seat->isSkillDone(skillType))
            continue;

        // A forbidden skill cannot be queued, so only the forbidden list needs a change
        const std::vector<SkillType>& notAllowed = seat->getSkillNotAllowed();
        if(std::find(notAllowed.begin(), notAllowed.end(), skillType) != notAllowed.end())
            seat->setSkillAvailability(skillType, true, false);

        seat->addSkill(skillType);
    }
}

//! Changes the tiles of the rectangle, as digging or claiming does: the tile is recomputed and
//! sent to every seat that sees it
void buildBridge(GameMap& gameMap, const LevelScriptAction& action)
{
    Player* player = gameMap.getPlayerBySeatId(action.mSeatId);
    if(player == nullptr)
    {
        OD_LOG_ERR("Level script: a bridge needs the seat of a player");
        return;
    }

    for(int32_t x = std::min(action.mX, action.mX2); x <= std::max(action.mX, action.mX2); ++x)
    {
        for(int32_t y = std::min(action.mY, action.mY2); y <= std::max(action.mY, action.mY2); ++y)
        {
            Tile* tile = gameMap.getTile(x, y);
            if((tile == nullptr) || (tile->getCoveringBuilding() != nullptr))
                continue;

            if((tile->getType() != TileType::lava) && (tile->getType() != TileType::water))
                continue;

            std::vector<Tile*> tiles;
            tiles.push_back(tile);
            RoomManager::buildRoomOnTiles(&gameMap, RoomType::bridgeWooden, player, tiles, true);
        }
    }
}

//! Changes the tiles of the rectangle, as digging or claiming does: the tile is recomputed and
//! sent to every seat that sees it
void alterTerrain(GameMap& gameMap, const LevelScriptAction& action)
{
    if(action.mText == "bridge")
    {
        buildBridge(gameMap, action);
        return;
    }

    TileType type = TileType::dirt;
    double fullness = 0.0;
    bool claim = false;
    if(action.mText == "rock")
        fullness = TILE_FULLNESS_SOLID;
    else if(action.mText == "path")
        fullness = 0.0;
    else if(action.mText == "claimed")
        claim = true;
    else if(action.mText == "wall")
    {
        fullness = TILE_FULLNESS_SOLID;
        claim = true;
    }
    else if(action.mText == "gold")
    {
        type = TileType::gold;
        fullness = TILE_FULLNESS_SOLID;
    }
    else if(action.mText == "gems")
    {
        type = TileType::gem;
        fullness = TILE_FULLNESS_SOLID;
    }
    else if(action.mText == "water")
        type = TileType::water;
    else if(action.mText == "lava")
        type = TileType::lava;
    else if(action.mText == "impenetrable")
    {
        type = TileType::rock;
        fullness = TILE_FULLNESS_SOLID;
    }
    else if(action.mText == "manawell")
    {
        // A mana well is open ground. With a seat it starts claimed and feeds that seat's mana
        type = TileType::manaWell;
        claim = (action.mSeatId >= 0);
    }
    else
    {
        OD_LOG_ERR("Level script: unknown terrain kind=" + action.mText);
        return;
    }

    Seat* seat = (action.mSeatId >= 0) ? gameMap.getSeatById(action.mSeatId) : nullptr;
    if(claim && (seat == nullptr))
    {
        OD_LOG_ERR("Level script: terrain " + action.mText + " needs a seat");
        return;
    }

    for(int32_t x = std::min(action.mX, action.mX2); x <= std::max(action.mX, action.mX2); ++x)
    {
        for(int32_t y = std::min(action.mY, action.mY2); y <= std::max(action.mY, action.mY2); ++y)
        {
            Tile* tile = gameMap.getTile(x, y);
            if(tile == nullptr)
                continue;

            // Rooms, traps and doors stay, and a wall does not grow around creatures
            if(tile->getCoveringBuilding() != nullptr)
                continue;

            if((fullness > 0.0 || type == TileType::lava || type == TileType::water) && (tile->numEntitiesInTile() > 0))
                continue;

            tile->setType(type);
            tile->setFullness(fullness);
            if(claim)
                tile->claimTile(seat);
            else
                tile->unclaimTile();

            tile->computeTileVisual();
            tile->setDirtyForAllSeats();
            for(Seat* other : gameMap.getSeats())
                gameMap.refreshFloodFill(other, tile);
        }
    }
}

//! Puts a golf ball on the tile: a boulder that the seat rolls by slapping it
void createGolfBall(GameMap& gameMap, const LevelScriptAction& action)
{
    Seat* seat = gameMap.getSeatById(action.mSeatId);
    Tile* tile = gameMap.getTile(action.mX, action.mY);
    if((seat == nullptr) || (tile == nullptr))
    {
        OD_LOG_ERR("Level script: golf ball with an unknown seat or tile");
        return;
    }

    MissileBoulder* ball = MissileBoulder::createGolfBall(&gameMap, seat, "GolfBall");
    ball->addToGameMap();
    ball->createMesh();
    ball->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(action.mX), static_cast<Ogre::Real>(action.mY), 0.0f));
}

//! The mesh of the portal stone
const std::string PORTAL_STONE_MESH = "MysteryBox";

//! \brief Places a physical stone and optionally configures its exact worker delivery contract.
void createStone(GameMap& gameMap, int32_t x, int32_t y, const LevelScriptAction* delivery = nullptr)
{
    if(delivery != nullptr && !delivery->mText.empty())
    {
        for(RenderedMovableEntity* entity : gameMap.getRenderedMovableEntities())
        {
            if(entity->getObjectType() == GameEntityType::missileObject &&
               static_cast<MissileObject*>(entity)->getMissileType() == MissileObjectType::stone &&
               static_cast<MissileStone*>(entity)->getMissionIdentity() == delivery->mText)
                return;
        }
    }
    Tile* tile = gameMap.getTile(x, y);
    if(tile == nullptr)
    {
        OD_LOG_ERR("Level script: portal stone on an unknown tile");
        return;
    }

    MissileStone* stone = new MissileStone(&gameMap, gameMap.getSeatById(0), PORTAL_STONE_MESH);
    if(delivery != nullptr && !delivery->mText.empty())
        stone->configureTransport(delivery->mText, delivery->mSeatId, delivery->mX2, delivery->mY2);
    stone->addToGameMap();
    stone->createMesh();
    stone->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(x), static_cast<Ogre::Real>(y), 0.0f));
}

//! A creature that carries a portal stone drops it where it dies (or leaves the map)
void updateStoneCarriers(GameMap& gameMap, LevelScript& script)
{
    std::vector<std::string> carriers(script.getStoneCarriers().begin(), script.getStoneCarriers().end());
    for(const std::string& name : carriers)
    {
        Creature* creature = gameMap.getCreature(name);
        if((creature != nullptr) && creature->isAlive() && (creature->getPositionTile() != nullptr))
        {
            script.setStoneCarrierTile(name, creature->getPositionTile()->getX(), creature->getPositionTile()->getY());
            continue;
        }

        int32_t x;
        int32_t y;
        if(script.getStoneCarrierTile(name, x, y))
            createStone(gameMap, x, y);

        script.removeStoneCarrier(name);
    }
}

//! Alliances join the seats into one team. Breaking one puts the seat into a team of its own.
void changeAlliance(GameMap& gameMap, const LevelScriptAction& action)
{
    Seat* first = gameMap.getSeatById(action.mSeatId);
    Seat* second = gameMap.getSeatById(action.mTargetSeatId);
    if((first == nullptr) || (second == nullptr))
    {
        OD_LOG_ERR("Level script: alliance with an unknown seat");
        return;
    }

    std::vector<Seat*> changed;
    if(action.mNumber != 0)
    {
        int oldTeam = first->getTeamId();
        for(Seat* seat : gameMap.getSeats())
        {
            if(seat->getTeamId() != oldTeam)
                continue;

            seat->setTeamId(second->getTeamId());
            changed.push_back(seat);
        }
    }
    else
    {
        first->setTeamId(first->getId());
        changed.push_back(first);
    }

    for(Seat* seat : changed)
    {
        for(Player* player : gameMap.getPlayers())
        {
            if(!player->getIsHuman())
                continue;

            ServerNotification* serverNotification = new ServerNotification(ServerNotificationType::seatTeam, player);
            serverNotification->mPacket << static_cast<int32_t>(seat->getId()) << static_cast<int32_t>(seat->getTeamId());
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }
    }
}

//! A creature comes through a portal of the seat (at the heart if the seat has none)
void generateCreature(GameMap& gameMap, const LevelScriptAction& action)
{
    Seat* seat = gameMap.getSeatById(action.mSeatId);
    if(seat == nullptr)
        return;

    Tile* tile = nullptr;
    std::vector<Room*> portals = gameMap.getRoomsByTypeAndSeat(RoomType::portal, seat);
    if(!portals.empty())
        tile = portals[0]->getCentralTile();

    if(tile == nullptr)
    {
        std::vector<Room*> hearts = gameMap.getRoomsByTypeAndSeat(RoomType::dungeonTemple, seat);
        if(!hearts.empty())
            tile = hearts[0]->getCentralTile();
    }
    if(tile == nullptr)
        return;

    LevelScriptAction spawn = action;
    spawn.mX = tile->getX();
    spawn.mY = tile->getY();
    spawn.mTargetSeatId = -1;
    spawnCreatures(gameMap, spawn);
}

//! The creatures an order or speed action is meant for: names of creatures or tags of parties
std::vector<std::string> resolveCreatureNames(GameMap& gameMap, const LevelScript& script,
                                              const std::vector<std::string>& tokens)
{
    std::vector<std::string> names;
    for(const std::string& token : tokens)
    {
        if(gameMap.getCreature(token) != nullptr)
        {
            names.push_back(token);
            continue;
        }

        std::vector<std::string> members = script.getPartyMemberNames(token);
        names.insert(names.end(), members.begin(), members.end());
    }
    return names;
}

//! Running creatures move this much faster than walking ones (own tuning value)
const double RUN_SPEED_FACTOR = 1.5;

//! The creatures (names or party tags) run or walk again (the speed action)
void changeCreatureSpeed(GameMap& gameMap, const LevelScript& script, const LevelScriptAction& action)
{
    std::vector<std::string> names = resolveCreatureNames(gameMap, script, action.mCreatureNames);
    for(const std::string& name : names)
    {
        Creature* creature = gameMap.getCreature(name);
        if((creature == nullptr) || !creature->isAlive())
            continue;

        creature->setMoveSpeedModifier((action.mNumber != 0) ? RUN_SPEED_FACTOR : 1.0);
    }
}

//! The creatures (names or party tags) get the standing order of the action (the order action). A guard order without
//! a waypoint makes the tile each creature stands on now its post.
void giveCreatureOrder(GameMap& gameMap, LevelScript& script, const LevelScriptAction& action)
{
    LevelScriptOrder order;
    order.mJob = action.mText;
    order.mSeatId = action.mSeatId;
    order.mWaypoints = action.mWaypoints;
    std::vector<std::string> names = resolveCreatureNames(gameMap, script, action.mCreatureNames);
    for(const std::string& name : names)
    {
        LevelScriptOrder own = order;
        Creature* creature = gameMap.getCreature(name);
        if((own.mJob == "guard") && own.mWaypoints.empty() && (creature != nullptr) &&
           (creature->getPositionTile() != nullptr))
        {
            own.mWaypoints.push_back(std::make_pair(creature->getPositionTile()->getX(),
                creature->getPositionTile()->getY()));
        }
        // A guard guards for its seat (seat -1: the seat it has now); won over by another seat it stops guarding
        if((own.mJob == "guard") && (own.mSeatId < 0) && (creature != nullptr) && (creature->getSeat() != nullptr))
            own.mSeatId = creature->getSeat()->getId();
        // The guard stays on the list of the level after its order ends (condition guards cleared)
        if((own.mJob == "guard") && (own.mSeatId >= 0))
            script.registerGuard(name, own.mSeatId);
        script.setOrder(name, own);
    }
}

//! The room that covers the tile belongs to the seat: it is worn down at once, as the dance of a worker does
void changeRoomOwner(GameMap& gameMap, const LevelScriptAction& action)
{
    Seat* seat = gameMap.getSeatById(action.mSeatId);
    Tile* tile = gameMap.getTile(action.mX, action.mY);
    if((seat == nullptr) || (tile == nullptr))
    {
        OD_LOG_ERR("Level script: room owner change with an unknown seat or tile");
        return;
    }

    Room* room = tile->getCoveringRoom();
    if((room == nullptr) || (room->getSeat() == seat))
        return;

    if(room->getType() == RoomType::dungeonTemple)
    {
        OD_LOG_WRN("Level script: the dungeon temple cannot change its owner");
        return;
    }

    room->claimForSeat(seat, tile, 1.0e9);
}

//! \brief The former kept minion action: every campaign level starts fresh, so no creature comes along to the next
//! level any more. The action stays readable for older level files and saved games and does nothing.
void keepMinion(GameMap& gameMap, int32_t seatId)
{
    OD_LOG_INF("Level script: keepminion has no effect, every campaign level starts fresh, seat="
        + Helper::toString(seatId) + ", turn=" + Helper::toString(gameMap.getTurnNumber()));
}

//! \brief The creature with that name leaves the map (the remove action). Nothing happens if there is none on the map.
void removeCreature(GameMap& gameMap, const std::string& name)
{
    Creature* creature = gameMap.getCreature(name);
    if((creature == nullptr) || !creature->getIsOnMap())
        return;

    creature->clearDestinations(EntityAnimation::idle_anim, true, true);
    creature->removeFromGameMap();
    creature->deleteYourself();
}

//! \brief Executes actions, mission door locks, campaign shards and identified goal updates without objective notices; stone attachment requires a living carrier.
//! A scripted objective that is reached or failed plays the keeper line GoalMet or GoalFailed (no text notice).
//! The raid registry actions register the named creatures and the leader of a raid group. raidopen opens the Moreya
//! gate early and raidcountdown sets the time until the next raid group. The tutorial actions change the tutorial window
//! of the target seats.
void runAction(GameMap& gameMap, LevelScript& script, const LevelScriptAction& action,
    const std::string& sourceTrigger, int64_t sourceAction)
{
    switch(action.mType)
    {
        case LevelScriptActionType::message:
            sendMessage(gameMap, action.mSeatId, action.mText);
            break;
        case LevelScriptActionType::hint:
            sendMessage(gameMap, action.mSeatId, Translation::makeReference("goal.hint", {{"text", action.mText}}));
            break;
        case LevelScriptActionType::objective:
            // All objective declarations populate only the goal panels, without routine notices.
            break;
        case LevelScriptActionType::objectiveState:
            for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
            {
                // Completed campaigns and irreversible failures have no later success transition.
                if(script.hasMainObjectives(player->getSeat()->getId()) &&
                   (gameMap.seatIsAWinner(player->getSeat()) ||
                    script.getObjectiveState(player->getSeat()->getId(), action.mObjectiveId) == LevelScriptObjectiveState::failed))
                    continue;
                const LevelScriptObjectiveState state = static_cast<LevelScriptObjectiveState>(action.mNumber);
                const LevelScriptObjectiveState before = script.getObjectiveState(player->getSeat()->getId(),
                    action.mObjectiveId);
                script.setObjectiveState(player->getSeat()->getId(), action.mObjectiveId, state);
                // A scripted objective that is reached or failed now speaks like a goal of the [Goals] block
                if((state == before) || player->getHasLost())
                    continue;
                if(state == LevelScriptObjectiveState::reached)
                    gameMap.fireKeeperLine(player, SoundRelativeKeeperStatements::GoalMet);
                else if(state == LevelScriptObjectiveState::failed)
                    gameMap.fireKeeperLine(player, SoundRelativeKeeperStatements::GoalFailed);
            }
            break;
        case LevelScriptActionType::spawn:
            spawnCreatures(gameMap, action, sourceTrigger, sourceAction);
            break;
        case LevelScriptActionType::gold:
        {
            for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
                gameMap.addGoldToSeat(static_cast<int>(action.mNumber), player->getSeat()->getId());

            break;
        }
        case LevelScriptActionType::setFlag:
            script.setFlag(action.mText, action.mNumber);
            break;
        case LevelScriptActionType::addFlag:
            script.setFlag(action.mText, script.getFlag(action.mText) + action.mNumber);
            break;
        case LevelScriptActionType::win:
        {
            for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
                gameMap.addWinningSeat(player->getSeat());

            break;
        }
        case LevelScriptActionType::lose:
        {
            for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
                player->notifyNoMoreDungeonTemple();

            break;
        }
        case LevelScriptActionType::reveal:
            revealRegion(gameMap, script, action);
            break;
        case LevelScriptActionType::make:
            makeSkillAvailable(gameMap, action);
            break;
        case LevelScriptActionType::timeLimit:
            gameMap.setScriptTimeLimit(action.mNumber);
            break;
        case LevelScriptActionType::countdown:
            gameMap.setScriptCountdown(action.mNumber);
            break;
        case LevelScriptActionType::waveCountdown:
            gameMap.setScriptWaveCountdown(action.mNumber);
            break;
        case LevelScriptActionType::startTimer:
            script.startTimer(action.mText, secondsToTurns(action.mNumber));
            break;
        case LevelScriptActionType::keyDoor:
        {
            Trap* trap = gameMap.getTrapByName(action.mText);
            if(trap != nullptr && trap->isDoor())
                static_cast<TrapDoor*>(trap)->setKeyLocked(action.mNumber != 0);
            break;
        }
        case LevelScriptActionType::alterTerrain:
            alterTerrain(gameMap, action);
            break;
        case LevelScriptActionType::portalStatus:
            script.setPortalOff(action.mSeatId, action.mNumber == 0);
            break;
        case LevelScriptActionType::creatureAvailable:
            script.setCreatureBlocked(action.mSeatId, action.mText, action.mNumber == 0);
            break;
        case LevelScriptActionType::removeCreature:
            removeCreature(gameMap, action.mText);
            break;
        case LevelScriptActionType::keepMinion:
            keepMinion(gameMap, action.mSeatId);
            break;
        case LevelScriptActionType::possessCreature:
        {
            Creature* creature = gameMap.getCreature(action.mText);
            if((creature != nullptr) && creature->isAlive() && !creature->isPossessed() &&
               (creature->getSeat() != nullptr) && (creature->getSeat()->getPlayer() != nullptr) &&
               creature->getSeat()->getPlayer()->getIsHuman())
            {
                script.setFreePossession(true);
                creature->startPossession(*creature->getSeat()->getPlayer());
            }
            break;
        }
        case LevelScriptActionType::golfBall:
            createGolfBall(gameMap, action);
            break;
        case LevelScriptActionType::stoneCreate:
            createStone(gameMap, action.mX, action.mY, &action);
            break;
        case LevelScriptActionType::stoneDrop:
        {
            int32_t x;
            int32_t y;
            if(!script.getCreatureDeathTile(action.mText, x, y))
                break;
            LevelScriptAction delivery = action;
            delivery.mText = action.mParty;
            createStone(gameMap, x, y, &delivery);
            break;
        }
        case LevelScriptActionType::stoneAttach:
        {
            Creature* creature = gameMap.getCreature(action.mText);
            if((creature != nullptr) && creature->isAlive())
                script.addStoneCarrier(action.mText);
            break;
        }
        case LevelScriptActionType::alliance:
            changeAlliance(gameMap, action);
            break;
        case LevelScriptActionType::generateCreature:
            generateCreature(gameMap, action);
            break;
        case LevelScriptActionType::creatureOrder:
            giveCreatureOrder(gameMap, script, action);
            break;
        case LevelScriptActionType::creatureSpeed:
            changeCreatureSpeed(gameMap, script, action);
            break;
        case LevelScriptActionType::roomOwner:
            changeRoomOwner(gameMap, action);
            break;
        case LevelScriptActionType::slapLimit:
            script.setSlapLimit(action.mNumber);
            break;
        case LevelScriptActionType::discoverLevel:
        {
            if(Campaign::getSingleton().discoverBonusLevel(action.mText))
                sendMessage(gameMap, -1, Translation::makeReference("msg.script.hiddenland"));

            break;
        }
        case LevelScriptActionType::raidMember:
        {
            std::vector<std::string> names = resolveCreatureNames(gameMap, script, action.mCreatureNames);
            for(const std::string& name : names)
                gameMap.getCombatGroups().registerRaidMember(name, static_cast<uint32_t>(action.mNumber), action.mText);
            break;
        }
        case LevelScriptActionType::raidLeader:
            gameMap.getCombatGroups().setRaidLeader(static_cast<uint32_t>(action.mNumber), action.mText);
            break;
        case LevelScriptActionType::findShard:
        {
            if(Campaign::getSingleton().findShard())
            {
                sendMessage(gameMap, -1, Translation::makeReference("msg.script.shard"));
                // The last shard found in a level with Champion=1 (wing 3 level 3) offers Summon champion at once
                grantSummonChampion(gameMap);
            }

            break;
        }
        case LevelScriptActionType::raidOpen:
            gameMap.getRaid().openGateEarly(-1);
            break;
        case LevelScriptActionType::raidCountdown:
            gameMap.getRaid().setSecondsToNextGroup(static_cast<double>(action.mNumber));
            break;
        case LevelScriptActionType::tutorialStep:
        case LevelScriptActionType::tutorialTick:
        case LevelScriptActionType::tutorialHint:
        case LevelScriptActionType::tutorialHintClose:
            for(Player* player : getTargetPlayers(gameMap, action.mSeatId))
                changeTutorialWindow(script, player->getSeat()->getId(), action);
            break;
    }
}

//! \brief Sends the tutorial window of every seat whose window changed (or every window after a load) to the human
//! player of the seat (ServerNotificationType::tutorialWindow).
void sendTutorialWindows(GameMap& gameMap, LevelScript& script)
{
    for(int32_t seatId : script.getUnsentTutorialSeats())
    {
        script.markTutorialSent(seatId);
        Player* player = gameMap.getPlayerBySeatId(seatId);
        if((player == nullptr) || !player->getIsHuman())
            continue;

        const LevelScriptTutorialState state = script.getTutorialState(seatId);
        ServerNotification* notification = new ServerNotification(ServerNotificationType::tutorialWindow, player);
        notification->mPacket << state.mShown << state.mStep << state.mTotal << state.mDone << state.mContinue << state.mHintId
            << state.mVoice << state.mText << state.mGlow << state.mArrow << state.mArrowX << state.mArrowY << state.mArea
            << state.mAreaX1 << state.mAreaY1 << state.mAreaX2 << state.mAreaY2;
        ODServer::getSingleton().queueServerNotification(notification);
    }
}

} // namespace

//! \brief Drops an attached stone at the actual pickup tile and clears its carrier exactly once.
void LevelScriptRunner::dropCarriedStone(Creature& creature)
{
    GameMap& gameMap = *creature.getGameMap();
    LevelScript& script = gameMap.getLevelScript();
    Tile* tile = creature.getPositionTile();
    if(tile == nullptr || script.getStoneCarriers().count(creature.getName()) == 0)
        return;

    createStone(gameMap, tile->getX(), tile->getY());
    script.removeStoneCarrier(creature.getName());
}

//! \brief Takes the central tile of the seat's first dungeon heart and lets the level script choose between it and the
//! boss room (LevelScript::getStoneHomeTile).
Tile* LevelScriptRunner::getStoneHomeTile(GameMap& gameMap, int32_t seatId)
{
    bool hasHeart = false;
    int32_t heartX = 0;
    int32_t heartY = 0;
    Seat* seat = gameMap.getSeatById(seatId);
    if(seat != nullptr)
    {
        for(Room* room : gameMap.getRoomsByTypeAndSeat(RoomType::dungeonTemple, seat))
        {
            Tile* central = room->getCentralTile();
            if(central == nullptr)
                continue;
            hasHeart = true;
            heartX = central->getX();
            heartY = central->getY();
            break;
        }
    }

    int32_t x = 0;
    int32_t y = 0;
    if(!gameMap.getLevelScript().getStoneHomeTile(seatId, hasHeart, heartX, heartY, x, y))
        return nullptr;
    return gameMap.getTile(x, y);
}

//! \brief Runs existing triggers in order and passes stable source identities to presentation observers.
//! \brief Evaluates triggers, sends the changed tutorial windows, then retries original victories after all objective
//! observers have run.
void LevelScriptRunner::doTurn(GameMap& gameMap)
{
    LevelScript& script = gameMap.getLevelScript();
    int64_t turn = gameMap.getTurnNumber();
    bool hasMainGoalPlayer = false;
    bool allHumansWon = true;
    for(Player* player : gameMap.getPlayers())
    {
        if(!player->getIsHuman())
            continue;
        hasMainGoalPlayer = hasMainGoalPlayer || script.hasMainObjectives(player->getSeat()->getId());
        allHumansWon = allHumansWon && gameMap.seatIsAWinner(player->getSeat());
    }
    // A finished campaign has no later discovery that can create a new required goal.
    if(hasMainGoalPlayer && allHumansWon)
        return;
    script.advanceTimers();
    updateStoneCarriers(gameMap, script);
    for(Seat* seat : gameMap.getSeats())
    {
        Player* player = seat->getPlayer();
        if(player != nullptr && player->getIsHuman() && !player->getHasLost() &&
           !gameMap.seatIsAWinner(seat))
            script.refreshMainObjectives(seat->getId());
    }
    for(LevelScriptTrigger& trigger : script.getTriggers())
    {
        if(trigger.mTimesFired > 0)
        {
            if(!trigger.mRepeat)
                continue;

            if(turn < trigger.mLastFiredTurn + secondsToTurns(trigger.mCooldownSeconds))
                continue;
        }

        bool isMet = true;
        for(const LevelScriptCondition& cond : trigger.mConditions)
        {
            if(!isConditionMet(gameMap, script, cond))
            {
                isMet = false;
                break;
            }
        }

        if(!isMet)
            continue;

        OD_LOG_INF("Level script trigger fired: " + trigger.mName);
        ++trigger.mTimesFired;
        trigger.mLastFiredTurn = turn;
        int64_t actionIndex = 0;
        for(const LevelScriptAction& action : trigger.mActions)
        {
            runAction(gameMap, script, action, trigger.mName, actionIndex);
            ++actionIndex;
        }
    }
    // The tutorial windows changed by the triggers of this turn go to their players
    sendTutorialWindows(gameMap, script);
    // Observers later in the trigger list may complete a goal after the original win action ran.
    // Retry only an actual prior victory request, never invent a new win condition.
    for(Seat* seat : gameMap.getSeats())
    {
        Player* player = seat->getPlayer();
        if(player != nullptr && player->getIsHuman() && !player->getHasLost() &&
           script.hasVictoryRequest(seat->getId()) && script.areMainObjectivesReached(seat->getId()))
            gameMap.addWinningSeat(seat, true);
    }
}

namespace
{

//! The creature walks to the tile. False if there is no way.
bool walkToTile(Creature& creature, Tile* destination)
{
    std::list<Tile*> tilePath = creature.getGameMap()->path(&creature, destination);
    if(tilePath.empty())
        return false;

    std::vector<Ogre::Vector2> vectorPath;
    Creature::tileToVector2(tilePath, vectorPath, true, 0.0);
    if(vectorPath.empty())
        return false;

    creature.setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, vectorPath, true);
    creature.pushAction(Utils::make_unique<CreatureActionWalkToTile>(creature));
    return true;
}

//! Walks to the nearest of the tiles. False if none can be reached.
bool walkToNearest(Creature& creature, Tile* myTile, const std::vector<Tile*>& tiles)
{
    Tile* chosenTile = nullptr;
    std::list<Tile*> tilePath = creature.getGameMap()->findBestPath(&creature, myTile, tiles, chosenTile);
    if(tilePath.empty() || (chosenTile == nullptr))
        return false;

    std::vector<Ogre::Vector2> vectorPath;
    Creature::tileToVector2(tilePath, vectorPath, true, 0.0);
    if(vectorPath.empty())
        return false;

    creature.setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, vectorPath, true);
    creature.pushAction(Utils::make_unique<CreatureActionWalkToTile>(creature));
    return true;
}

//! True if the tiles are at most that many tiles apart in both directions
bool isNear(const Tile* first, const Tile* second, int32_t distance)
{
    return (std::abs(first->getX() - second->getX()) <= distance) && (std::abs(first->getY() - second->getY()) <= distance);
}

} // namespace

bool LevelScriptRunner::doCreatureOrder(Creature& creature)
{
    GameMap* gameMap = creature.getGameMap();
    if((gameMap == nullptr) || !creature.getIsOnServerMap())
        return false;

    LevelScript& script = gameMap->getLevelScript();
    const LevelScriptOrder* order = script.getOrder(creature.getName());
    if(order == nullptr)
        return false;

    Tile* myTile = creature.getPositionTile();
    if(myTile == nullptr)
        return false;

    // Copy: the script can change the order below
    LevelScriptOrder current = *order;
    const std::string& name = creature.getName();
    if(current.mJob == "wait")
        return true;

    if(current.mJob == "goto")
    {
        if(current.mIndex >= current.mWaypoints.size())
        {
            script.advanceOrder(name);
            return true;
        }

        Tile* target = gameMap->getTile(current.mWaypoints[current.mIndex].first, current.mWaypoints[current.mIndex].second);
        if((target == nullptr) || isNear(myTile, target, 1) || !gameMap->pathExists(&creature, myTile, target))
        {
            script.advanceOrder(name);
            return true;
        }

        if(!walkToTile(creature, target))
            script.advanceOrder(name);

        return true;
    }

    if(current.mJob == "guard")
    {
        // The guard stays at its post; the fights come before the orders (behaviour AttackEnemy), afterwards it walks
        // back. A post it cannot reach lets it stand where it is. A guard that changed sides has no post any more.
        if((current.mSeatId >= 0) && ((creature.getSeat() == nullptr) || (creature.getSeat()->getId() != current.mSeatId)))
        {
            script.clearOrder(name);
            return false;
        }
        if(current.mWaypoints.empty())
            return true;
        Tile* post = gameMap->getTile(current.mWaypoints.front().first, current.mWaypoints.front().second);
        if((post == nullptr) || (post == myTile) || !gameMap->pathExists(&creature, myTile, post))
            return true;
        walkToTile(creature, post);
        return true;
    }

    Seat* targetSeat = gameMap->getSeatById(current.mSeatId);
    if(current.mJob == "killplayer")
    {
        if(targetSeat == nullptr)
        {
            script.clearOrder(name);
            return false;
        }

        std::vector<Tile*> tiles;
        for(Room* room : gameMap->getRoomsByTypeAndSeat(RoomType::dungeonTemple, targetSeat))
        {
            for(Tile* tile : room->getCoveredTiles())
                tiles.push_back(tile);
        }
        if(tiles.empty())
        {
            // The dungeon is gone: the order is done
            script.clearOrder(name);
            return false;
        }

        // Near the heart the creature stays and fights what comes
        for(Tile* tile : tiles)
        {
            if(isNear(myTile, tile, NEAR_HEART_DISTANCE))
                return true;
        }

        return walkToNearest(creature, myTile, tiles);
    }

    if(current.mJob == "killcreatures")
    {
        Creature* nearest = nullptr;
        int32_t nearestDistance = 0;
        for(Creature* other : gameMap->getCreatures())
        {
            if(!other->isAlive() || !other->getIsOnMap() || (other->getSeat() == nullptr) || (other == &creature))
                continue;

            if(other->getSeat()->isAlliedSeat(creature.getSeat()))
                continue;

            if((current.mSeatId >= 0) && (other->getSeat()->getId() != current.mSeatId))
                continue;

            Tile* otherTile = other->getPositionTile();
            if(otherTile == nullptr)
                continue;

            int32_t distance = std::abs(otherTile->getX() - myTile->getX()) + std::abs(otherTile->getY() - myTile->getY());
            if((nearest == nullptr) || (distance < nearestDistance))
            {
                nearest = other;
                nearestDistance = distance;
            }
        }
        if(nearest == nullptr)
            return false;

        Tile* target = nearest->getPositionTile();
        if(isNear(myTile, target, ARRIVED_DISTANCE) || !gameMap->pathExists(&creature, myTile, target))
            return false;

        return walkToTile(creature, target);
    }

    if(current.mJob == "stealgold")
    {
        std::vector<Tile*> tiles;
        std::vector<Room*> treasuries;
        if(targetSeat != nullptr)
            treasuries = gameMap->getRoomsByTypeAndSeat(RoomType::treasury, targetSeat);

        for(Room* room : treasuries)
        {
            for(Tile* tile : room->getCoveredTiles())
                tiles.push_back(tile);
        }
        if(tiles.empty())
        {
            script.clearOrder(name);
            return false;
        }

        Room* room = myTile->getCoveringRoom();
        if((room != nullptr) && (room->getType() == RoomType::treasury) && (room->getSeat() == targetSeat))
        {
            int32_t amount = static_cast<int32_t>(creature.getDefinition()->getStealGold());
            if(amount <= 0)
                amount = DEFAULT_STEAL_GOLD_AMOUNT;

            double gold = room->withdrawGold(amount);
            creature.addGoldStolen(gold);
            if(gold > 0)
                gameMap->getLevelScript().recordEvent(name, "steals");

            // The theft is done: the creature stays where it is
            LevelScriptOrder done;
            done.mJob = "wait";
            script.setOrder(name, done);
            return true;
        }

        return walkToNearest(creature, myTile, tiles);
    }

    return false;
}

//! \brief The factor of the speed action run (RUN_SPEED_FACTOR).
double LevelScriptRunner::getRunSpeedFactor()
{
    return RUN_SPEED_FACTOR;
}

//! \brief Walks to the nearest reachable tile of the list (the same walk as the orders of the level script).
bool LevelScriptRunner::walkToNearestTile(Creature& creature, const std::vector<Tile*>& tiles)
{
    if(tiles.empty() || (creature.getGameMap() == nullptr))
        return false;

    Tile* myTile = creature.getPositionTile();
    if(myTile == nullptr)
        return false;

    return walkToNearest(creature, myTile, tiles);
}

//! \brief The killplayer rule: near a tile of the seat's dungeon heart the creature stays, else it walks to the
//! nearest one.
bool LevelScriptRunner::walkToDungeonHeart(Creature& creature, int32_t seatId)
{
    GameMap* gameMap = creature.getGameMap();
    if(gameMap == nullptr)
        return false;

    Tile* myTile = creature.getPositionTile();
    Seat* targetSeat = gameMap->getSeatById(seatId);
    if((myTile == nullptr) || (targetSeat == nullptr))
        return false;

    std::vector<Tile*> tiles;
    for(Room* room : gameMap->getRoomsByTypeAndSeat(RoomType::dungeonTemple, targetSeat))
    {
        for(Tile* tile : room->getCoveredTiles())
            tiles.push_back(tile);
    }
    if(tiles.empty())
        return false;

    // Near the heart the creature stays and fights what comes
    for(Tile* tile : tiles)
    {
        if(isNear(myTile, tile, NEAR_HEART_DISTANCE))
            return true;
    }

    return walkToNearest(creature, myTile, tiles);
}
