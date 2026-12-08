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

#include "ai/AiKnowledge.h"
#include "ai/AiMind.h"
#include "ai/BaseAI.h"
#include "game/Player.h"

#include "creatureaction/CreatureAction.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "entities/TreasuryObject.h"
#include "entities/ItemBagEntity.h"
#include "game/Campaign.h"
#include "game/CreatureMerchantAI.h"
#include "game/HandLimitRules.h"
#include "game/SkillManager.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/Pathfinding.h"
#include "render/CreatureReactions.h"
#include "render/RenderManager.h"
#include "rooms/Room.h"
#include "rooms/RoomDungeonTemple.h"
#include "rooms/RoomType.h"
#include "sound/KeeperLines.h"
#include "sound/SoundEffectsManager.h"
#include "spells/SpellManager.h"
#include "spells/SpellSummonWorker.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "network/ODPacket.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"
#include "ODApplication.h"
#include "sound/SoundEvents.h"

#include <cmath>

//! \brief The number of seconds the local player must stay out of danger to trigger the calm music again.
const float BATTLE_TIME_COUNT = 10.0f;
//! \brief Minimum distance to consider that a new event of the same type is in another place
//! Note that the distance is squared (100 would mean 10 tiles)
const int MIN_DIST_EVENT_SQUARED = 100;

//! \brief The number of seconds the local player will not be notified again if the skill queue is empty
const float NO_RESEARCH_TIME_COUNT = 60.0f;

//! \brief The number of seconds the local player will not be notified again if he has no worker
const float NO_WORKER_TIME_COUNT = 60.0f;

//! \brief The number of seconds the local player will not be notified again if no treasury is available
const float NO_TREASURY_TIME_COUNT = 30.0f;

//! \brief The number of seconds the local player will not be notified again if a creature cannot find place in a dormitory
const float CREATURE_CANNOT_FIND_BED_TIME_COUNT = 30.0f;

//! \brief The number of seconds the local player will not be notified again if a creature cannot find place in a dormitory
const float CREATURE_CANNOT_FIND_FOOD_TIME_COUNT = 30.0f;

//! \brief The number of seconds the local player will not be told again that gold is missing
const float NOT_ENOUGH_GOLD_TIME_COUNT = 10.0f;

//! \brief The number of seconds the local player will not be told again that a creature has died
const float CREATURE_KILLED_TIME_COUNT = 15.0f;

//! \brief Returns MIN_DIST_EVENT_SQUARED for the keeper AI's fight-place test (owner answer 80).
int Player::getMinDistEventSquared()
{
    return MIN_DIST_EVENT_SQUARED;
}

Player::Player(GameMap* gameMap, int32_t id) :
    mId(id),
    mGameMap(gameMap),
    mSeat(nullptr),
    mIsHuman(false),
    mNoSkillInQueueTime(0.0f),
    mNoWorkerTime(0.0f),
    mNoTreasuryAvailableTime(0.0f),
    mCreatureCannotFindBed(0.0f),
    mCreatureCannotFindFood(0.0f),
    mNotEnoughGoldTime(0.0f),
    mDirtNoticeTime(0.0f),
    mTavernNoticeTime(0.0f),
    mCreatureKilledTime(0.0f),
    mHasLost(false),
    mConquerorSeatId(-1),
    mDefeatHeartTileX(-1),
    mDefeatHeartTileY(-1),
    mSpellsCooldown(std::vector<PlayerSpellData>(static_cast<uint32_t>(SpellType::nbSpells), PlayerSpellData(0, 0.0f))),
    mWorkersActions(std::vector<uint32_t>(static_cast<uint32_t>(CreatureActionType::nb), 0)),
    mHandCooldownSeconds(0.0)
{
}

unsigned int Player::numCreaturesInHand(const Seat* seat) const
{
    unsigned int cpt = 0;
    for(GameEntity* entity : mObjectsInHand)
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        if(seat != nullptr && entity->getSeat() != seat)
            continue;

        ++cpt;
    }
    return cpt;
}

unsigned int Player::numObjectsInHand() const
{
    return mObjectsInHand.size();
}

//! \brief Set by the raid simulation only: the hand limit applies without an active campaign (setHandLimitForced).
static bool sHandLimitForced = false;

//! \brief True when the entity counts against the hand limit of a campaign level: a creature that is neither a Ziv
//! (worker) nor a prisoner (see HandLimitRules::isFightingCreature).
static bool isHandLimitedEntity(const GameEntity* entity)
{
    if((entity == nullptr) || (entity->getObjectType() != GameEntityType::creature))
        return false;

    const Creature* creature = static_cast<const Creature*>(entity);
    const CreatureDefinition* definition = creature->getDefinition();
    const bool isWorker = (definition != nullptr) && definition->isWorker();
    return HandLimitRules::isFightingCreature(true, isWorker, creature->getSeatPrison() != nullptr);
}

//! \brief Counts the held creatures that count against the hand limit (not Zivs, not prisoners).
unsigned int Player::numFightingCreaturesInHand() const
{
    unsigned int count = 0;
    for(GameEntity* entity : mObjectsInHand)
    {
        if(isHandLimitedEntity(entity))
            ++count;
    }
    return count;
}

//! \brief The hand limit applies on the server while a campaign level (story or bonus level) is played; skirmish and
//! multiplayer games never start a campaign level. The raid simulation can switch it on without a campaign.
bool Player::isHandLimitActive() const
{
    if((mGameMap == nullptr) || !mGameMap->isServerGameMap() || mGameMap->isInEditorMode())
        return false;

    if(sHandLimitForced)
        return true;

    return Campaign::getSingleton().isActive();
}

//! \brief Switches the forced hand limit of the raid simulation on or off.
void Player::setHandLimitForced(bool forced)
{
    sHandLimitForced = forced;
}

//! \brief Asks HandLimitRules::mayPickUp with the hand, the cooldown and the [HandLimit] keys of global.cfg.
bool Player::isHandLimitPickupAllowed(const GameEntity* entity) const
{
    const bool limitActive = isHandLimitActive();
    if(!limitActive)
        return true;

    const double maxFighters = ConfigManager::getSingleton().getHandLimitConfigDouble("HandLimitFighters");
    const uint32_t maxFightersCount = (maxFighters < 1.0) ? 1 : static_cast<uint32_t>(maxFighters);
    return HandLimitRules::mayPickUp(limitActive, isHandLimitedEntity(entity), numFightingCreaturesInHand(),
        maxFightersCount, mHandCooldownSeconds);
}

//! \brief Sets the hand cooldown; a negative or not finite value means no cooldown. On the server a human keeper's
//! client is told the new value, so that it shows it at the hand (HL2).
void Player::setHandCooldownSeconds(double seconds)
{
    if(!std::isfinite(seconds) || (seconds < 0.0))
        seconds = 0.0;

    mHandCooldownSeconds = seconds;
    notifyHandCooldown();
}

//! \brief Lets the given game seconds pass for the hand cooldown (server upkeep and client turn).
void Player::advanceHandCooldown(double seconds)
{
    mHandCooldownSeconds = HandLimitRules::advanceCooldown(mHandCooldownSeconds, seconds);
}

//! \brief Sends the seconds left of the hand cooldown to the client of a human keeper (server side only).
void Player::notifyHandCooldown()
{
    if((mGameMap == nullptr) || !mGameMap->isServerGameMap() || !getIsHuman())
        return;

    ServerNotification* serverNotification = new ServerNotification(ServerNotificationType::setHandCooldown, this);
    serverNotification->mPacket << mHandCooldownSeconds;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Tells a human keeper why the pickup of a fighting creature was refused and resends the cooldown, so that
//! the hand shows the right time (HL2), with the refusal sound of the hand. Server side only; computer keepers get
//! nothing.
void Player::notifyHandLimitRefusal(const GameEntity* entity)
{
    if((mGameMap == nullptr) || !mGameMap->isServerGameMap() || !getIsHuman())
        return;

    const double maxFighters = ConfigManager::getSingleton().getHandLimitConfigDouble("HandLimitFighters");
    const uint32_t maxFightersCount = (maxFighters < 1.0) ? 1 : static_cast<uint32_t>(maxFighters);
    const HandLimitRules::Refusal reason = HandLimitRules::refusal(isHandLimitActive(), isHandLimitedEntity(entity),
        numFightingCreaturesInHand(), maxFightersCount, mHandCooldownSeconds);
    const std::string message = HandLimitRules::refusalMessage(reason, mHandCooldownSeconds);
    if(message.empty())
        return;

    ServerNotification* serverNotification = new ServerNotification(ServerNotificationType::chatServer, this);
    serverNotification->mPacket << message << EventShortNoticeType::genericGameInfo;
    ODServer::getSingleton().queueServerNotification(serverNotification);
    mGameMap->fireRelativeSound(std::vector<Seat*>(1, getSeat()), SoundInterface::HandCooldown);
    notifyHandCooldown();
}

void Player::addEntityToHand(GameEntity *entity)
{
    if (mObjectsInHand.empty())
    {
        mObjectsInHand.push_back(entity);
        return;
    }

    // creaturesInHand.push_front(c);
    // Since vectors have no push_front method,
    // we need to move all of the elements in the vector back one
    // and then add this one to the beginning.
    mObjectsInHand.push_back(nullptr);
    for (unsigned int j = mObjectsInHand.size() - 1; j > 0; --j)
        mObjectsInHand[j] = mObjectsInHand[j - 1];

    mObjectsInHand[0] = entity;
}

void Player::clearObjectsInHand()
{
    mObjectsInHand.clear();
}

ODPacket& operator<<(ODPacket& os, const PlayerEventType& type)
{
    os << static_cast<int32_t>(type);
    return os;
}

ODPacket& operator>>(ODPacket& is, PlayerEventType& type)
{
    int32_t tmp;
    OD_ASSERT_TRUE(is >> tmp);
    type = static_cast<PlayerEventType>(tmp);
    return is;
}

void Player::updateEvents(const std::vector<PlayerEvent*>& events)
{
    for(PlayerEvent* event : mEvents)
        delete event;

    mEvents = events;
}

const PlayerEvent* Player::getNextEvent(uint32_t& index) const
{
    if(mEvents.empty())
        return nullptr;

    index = (index + 1) % mEvents.size();

    return mEvents[index];
}

uint32_t Player::getSpellCooldownTurns(SpellType spellType) const
{
    uint32_t spellIndex = static_cast<uint32_t>(spellType);
    if(spellIndex >= mSpellsCooldown.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getId()) + ", spellType=" + SpellManager::getSpellNameFromSpellType(spellType));
        return 0;
    }

    return mSpellsCooldown.at(spellIndex).mCooldownNbTurnPending;
}

float Player::getSpellCooldownSmooth(SpellType spellType) const
{
    uint32_t spellIndex = static_cast<uint32_t>(spellType);
    if(spellIndex >= mSpellsCooldown.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getId()) + ", spellType=" + SpellManager::getSpellNameFromSpellType(spellType));
        return 0;
    }

    const PlayerSpellData& cooldown = mSpellsCooldown.at(spellIndex);
    uint32_t cooldownTurns = cooldown.mCooldownNbTurnPending;
    if(cooldownTurns <= 0)
        return 0.0f;

    uint32_t maxCooldownTurns = SpellManager::getSpellCooldown(spellType);
    if(maxCooldownTurns <= 0)
        return 0.0f;

    float cooldownTime = static_cast<float>(cooldownTurns - 1) / ODApplication::turnsPerSecond;
    cooldownTime += cooldown.mCooldownTimePendingTurn;
    float maxCooldownTime = static_cast<float>(maxCooldownTurns) / ODApplication::turnsPerSecond;

    return cooldownTime / maxCooldownTime;
}

float Player::getSpellCooldownSmoothTime(SpellType spellType) const
{
    uint32_t spellIndex = static_cast<uint32_t>(spellType);
    if(spellIndex >= mSpellsCooldown.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getId()) + ", spellType=" + SpellManager::getSpellNameFromSpellType(spellType));
        return 0;
    }

    const PlayerSpellData& cooldown = mSpellsCooldown.at(spellIndex);
    uint32_t cooldownTurns = cooldown.mCooldownNbTurnPending;
    if(cooldownTurns <= 0)
        return 0.0f;

    float cooldownTime = static_cast<float>(cooldownTurns - 1) / ODApplication::turnsPerSecond;
    cooldownTime += cooldown.mCooldownTimePendingTurn;

    return cooldownTime;
}

void Player::decreaseSpellCooldowns()
{
    for(PlayerSpellData& cooldown : mSpellsCooldown)
    {
        if(cooldown.mCooldownNbTurnPending <= 0)
            continue;

        --cooldown.mCooldownNbTurnPending;
        cooldown.mCooldownTimePendingTurn = 1.0f / ODApplication::turnsPerSecond;
    }
}

void Player::frameStarted(float timeSinceLastFrame)
{
    // Update the smooth spell cooldown
    for(PlayerSpellData& cooldown : mSpellsCooldown)
    {
        if(cooldown.mCooldownNbTurnPending <= 0)
            continue;
        if(timeSinceLastFrame > cooldown.mCooldownTimePendingTurn)
        {
            cooldown.mCooldownTimePendingTurn = 0.0f;
            continue;
        }

        cooldown.mCooldownTimePendingTurn -= timeSinceLastFrame;
    }
}

PlayerEvent* PlayerEvent::getPlayerEventFromPacket(GameMap* gameMap, ODPacket& is)
{
    PlayerEvent* event = new PlayerEvent;
    event->importFromPacket(gameMap, is);
    return event;
}

void PlayerEvent::exportPlayerEventToPacket(PlayerEvent* event, GameMap* gameMap, ODPacket& is)
{
    event->exportToPacket(gameMap, is);
}

void PlayerEvent::exportToPacket(GameMap* gameMap, ODPacket& os)
{
    os << mType;
    gameMap->tileToPacket(os, mTile);
}

void PlayerEvent::importFromPacket(GameMap* gameMap, ODPacket& is)
{
    OD_ASSERT_TRUE(is >> mType);
    mTile = gameMap->tileFromPacket(is);
}

//! \brief Restores the saved hand order and removes its entities from their loaded tiles.
void Player::restoreObjectsInHand(const std::vector<GameEntity*>& entities)
{
    mObjectsInHand = entities;
    for(GameEntity* entity : mObjectsInHand)
    {
        if(entity->getObjectType() == GameEntityType::creature)
            static_cast<Creature*>(entity)->restoreInHand();
        else
            entity->removeEntityFromPositionTile();
    }
}

//! \brief Plays the sound of the hand of the local keeper that picks up or drops gold, an item bag or a hen (the
//! creatures have their own pickup and drop sounds).
void Player::playHandSound(const GameEntity* entity, bool pickedUp)
{
    std::string family;
    switch(entity->getObjectType())
    {
        case GameEntityType::treasuryObject:
            family = pickedUp ? "Game/GoldPickup" : "Game/GoldDrop";
            break;
        case GameEntityType::itemBagEntity:
            family = "Game/ItemBag";
            break;
        case GameEntityType::chickenEntity:
            family = "Rooms/Hatchery/HenGrab";
            break;
        default:
            return;
    }
    const Ogre::Vector3& position = entity->getPosition();
    SoundEvents::playAt(family, static_cast<float>(position.x), static_cast<float>(position.y));
}

//! \brief Puts the entity into the hand; on the server the hand limit of a campaign level (HL1) can refuse a
//! fighting creature, for human and computer keepers alike. The local keeper hears the hand take gold, a bag or a hen.
//! A bag of the level file taken on the server counts as found for the level script.
void Player::pickUpEntity(GameEntity *entity)
{
    if(!entity->tryPickup(getSeat()))
    {
        OD_LOG_ERR("player seatId" + Helper::toString(getSeat()->getId()) + " couldn't pickup entity=" + entity->getName());
        return;
    }

    // Hand limit of a campaign level: one fighting creature at once and a cooldown after a drop (Zivs are free)
    if(mGameMap->isServerGameMap() && !isHandLimitPickupAllowed(entity))
    {
        OD_LOG_INF("player seatId=" + Helper::toString(getSeat()->getId()) + " cannot pick up " + entity->getName()
            + ": hand limit of the campaign level");
        notifyHandLimitRefusal(entity);
        return;
    }

    OD_LOG_INF("player seatId=" + Helper::toString(getSeat()->getId()) + " picked up " + entity->getName());

    // A reaction on the creature has to end before it changes its parent node and its size
    if(!mGameMap->isServerGameMap() && (CreatureReactions::getSingletonPtr() != nullptr) &&
       (entity->getObjectType() == GameEntityType::creature))
    {
        CreatureReactions::getSingleton().endForCreature(static_cast<Creature*>(entity));
    }

    entity->pickup();

    // Start tracking this creature as being in this player's hand
    addEntityToHand(entity);

    if (mGameMap->isServerGameMap())
    {
        // A bag of the level file taken with the hand counts as found (level script condition bagfound)
        if(entity->getObjectType() == GameEntityType::itemBagEntity)
            static_cast<ItemBagEntity*>(entity)->notifyTakenBy(getSeat());
        entity->firePickupEntity(this);
        return;
    }

    if (this != mGameMap->getLocalPlayer())
    {
        OD_LOG_ERR("cannot pickup entity player seat=" + Helper::toString(getSeat()->getId()) + ", localPlayer seat id=" + Helper::toString(mGameMap->getLocalPlayer()->getSeat()->getId()) + ", entity=" + entity->getName());
        return;
    }
    RenderManager::getSingleton().rrPickUpEntity(entity, this);
    playHandSound(entity, true);

    // The creature in the hand shows what it thinks of it
    if((CreatureReactions::getSingletonPtr() != nullptr) && (entity->getObjectType() == GameEntityType::creature))
        CreatureReactions::getSingleton().noteHandPicked(static_cast<Creature*>(entity));
}


unsigned int Player::getHandIndex(GameEntityType type, const std::string& name) const
{
    for(unsigned int index = 0; index < mObjectsInHand.size(); ++index)
    {
        GameEntity* entity = mObjectsInHand[index];
        if(entity->getObjectType() == type && entity->getName() == name)
            return index;
    }
    return static_cast<unsigned int>(mObjectsInHand.size());
}

bool Player::isDropHandPossible(Tile *t, unsigned int index)
{
    // if we have a creature to drop
    if (index >= mObjectsInHand.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getSeat()->getId()) + ", index=" + Helper::toString(index) + ", size=" + Helper::toString(mObjectsInHand.size()));
        return false;
    }

    GameEntity* entity = mObjectsInHand[index];
    return entity->tryDrop(getSeat(), t);
}

//! \brief Drops a held entity, notifies its placement, then offers an item gift so clients first receive a valid bag.
//! On the server a dropped fighting creature in a campaign level starts the hand cooldown (HL1). The local keeper hears
//! the hand drop gold, a bag or a hen.
void Player::dropHand(Tile *t, unsigned int index)
{
    // Add the creature to the map
    if(index >= mObjectsInHand.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getSeat()->getId()) + ", index=" + Helper::toString(index) + ", size=" + Helper::toString(mObjectsInHand.size()));
        return;
    }

    GameEntity *entity = mObjectsInHand[index];
    mObjectsInHand.erase(mObjectsInHand.begin() + index);

    Ogre::Vector3 pos(static_cast<Ogre::Real>(t->getX()),
       static_cast<Ogre::Real>(t->getY()), 0);
    if(mGameMap->isServerGameMap())
    {
        // Dropping an own worker into the heart redeems it: the worker is removed and
        // half of its summoning price is paid back
        if(redemWorkerInHeart(entity, t))
            return;

        // Hand limit of a campaign level: a dropped fighting creature starts the cooldown before the next one
        const double handCooldown = HandLimitRules::cooldownAfterDrop(isHandLimitActive(), isHandLimitedEntity(entity),
            mHandCooldownSeconds, ConfigManager::getSingleton().getHandLimitConfigDouble("HandLimitCooldownSeconds"));
        if(handCooldown != mHandCooldownSeconds)
            setHandCooldownSeconds(handCooldown);

        if(entity->getObjectType() == GameEntityType::treasuryObject)
            static_cast<TreasuryObject*>(entity)->setDropSeat(getSeat());

        entity->drop(pos);
        entity->fireDropEntity(this, t);
        if(entity->getObjectType() == GameEntityType::itemBagEntity)
        {
            ItemBagEntity* bag = static_cast<ItemBagEntity*>(entity);
            if(bag->getItem() != nullptr && (bag->getItem()->mGifted || bag->getItem()->mSoulCrystal))
                CreatureMerchantAI::offerGift(*bag, *t);
        }
        if(!mGameMap->isInEditorMode() && entity->getObjectType() == GameEntityType::creature)
        {
            Creature* creature = static_cast<Creature*>(entity);
            if(creature->getDefinition()->getTurnsStunDropped() > 0)
                creature->setAnimationState(EntityAnimation::drop_anim, false,
                    Ogre::Vector3::ZERO, false);
        }
        return;
    }

    // A reaction on the creature has to end before it changes its parent node and its size
    if((CreatureReactions::getSingletonPtr() != nullptr) && (entity->getObjectType() == GameEntityType::creature))
        CreatureReactions::getSingleton().endForCreature(static_cast<Creature*>(entity));

    entity->correctDropPosition(pos);
    OD_LOG_INF("player seatId=" + Helper::toString(getSeat()->getId()) + " drop " + entity->getName() + " on tile=" + Tile::displayAsString(t));
    entity->drop(pos);

    // The creature that takes what the keeper dropped can show its joy
    if((this == mGameMap->getLocalPlayer()) && (CreatureReactions::getSingletonPtr() != nullptr))
        CreatureReactions::getSingleton().noteHandDrop(entity, t);

    // If this is the result of another player dropping the creature it is currently not visible so we need to create a mesh for it
    //cout << "\nthis:  " << this << "\nme:  " << gameMap->getLocalPlayer() << endl;
    //cout.flush();
    if (this != mGameMap->getLocalPlayer())
    {
        OD_LOG_ERR("cannot pickup entity player seat=" + Helper::toString(getSeat()->getId()) + ", localPlayer seat id=" + Helper::toString(mGameMap->getLocalPlayer()->getSeat()->getId()) + ", entity=" + entity->getName());
        return;
    }
    // Send a render request to rearrange the creatures in the hand to move them all forward 1 place
    RenderManager::getSingleton().rrDropHand(entity, this);
    playHandSound(entity, false);

    // The creature lands and shows how it took it
    if((CreatureReactions::getSingletonPtr() != nullptr) && (entity->getObjectType() == GameEntityType::creature))
        CreatureReactions::getSingleton().noteHandDropped(static_cast<Creature*>(entity));
}

void Player::removeEntityFromHand(GameEntity* entity)
{
    for(unsigned int index = 0; index < mObjectsInHand.size(); ++index)
    {
        if(mObjectsInHand[index] != entity)
            continue;
        mObjectsInHand.erase(mObjectsInHand.begin() + index);
        return;
    }
}

//! \brief Dismisses a worker in its heart and refunds the configured mana share.
bool Player::redemWorkerInHeart(GameEntity* entity, Tile* tile)
{
    // Only a human dropping an own worker on the tile of a living own heart redeems it.
    // AI auto-drops and anything else is left to the regular drop.
    if(!getIsHuman())
        return false;
    if(entity == nullptr || tile == nullptr)
        return false;
    if(entity->getObjectType() != GameEntityType::creature)
        return false;

    Creature* worker = static_cast<Creature*>(entity);
    if(worker->getDefinition() == nullptr || !worker->getDefinition()->isWorker())
        return false;
    if(worker->getSeat() != getSeat())
        return false;

    RoomDungeonTemple* heart = nullptr;
    std::vector<Room*> dungeonTemples = mGameMap->getRoomsByType(RoomType::dungeonTemple);
    for(Room* room : dungeonTemples)
    {
        if(room->getSeat() != getSeat())
            continue;
        if(room->getHP(nullptr) <= 0.0)
            continue;
        RoomDungeonTemple* temple = static_cast<RoomDungeonTemple*>(room);
        if(temple->getHeartTile() == tile)
        {
            heart = temple;
            break;
        }
    }
    if(heart == nullptr)
        return false;

    // The configured share of the summoning cost at the current worker count
    int32_t refund = static_cast<int32_t>(
        SpellSummonWorker::getNextWorkerPriceForPlayer(mGameMap, this) * ConfigManager::getSingleton().getSpellConfigDoubleOrDefault("SummonWorkerRefundShare", 0.5));
    getSeat()->addMana(static_cast<double>(refund));

    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket
        << Translation::makeReference("msg.redeem.ziv", {{"mana", Helper::toString(refund)}})
        << EventShortNoticeType::majorGameEvent;
    ODServer::getSingleton().queueServerNotification(serverNotification);

    // The worker is gone for every seat that saw it, including this one
    entity->fireRemoveEntityToSeatsWithVision(mGameMap);
    entity->removeEntityFromPositionTile();
    entity->removeFromGameMap(mGameMap);
    entity->deleteYourself(mGameMap, mGameMap->getNodeType());
    return true;
}

void Player::rotateHand(Direction d)
{
    if(mObjectsInHand.size() > 1)
    {
        if(d == Direction::left)
        {
            std::rotate(mObjectsInHand.begin(), mObjectsInHand.begin() + 1, mObjectsInHand.end());
        }
        else
        {
            std::rotate(mObjectsInHand.begin(), mObjectsInHand.end() - 1, mObjectsInHand.end());
        }
        // Send a render request to move the entity into the "hand"
        RenderManager::getSingleton().rrRotateHand(this);
    }
}

void Player::notifyNoMoreDungeonTemple()
{
    if(mHasLost)
        return;

    mHasLost = true;
    OD_LOG_INF("Player seatId=" + Helper::toString(getSeat()->getId()) + " lost");

    // In a single player game the remaining mana of the destroyed heart goes to the
    // conqueror and the defeated seat is left with none
    int numHumanPlayers = 0;
    for(Seat* seat : mGameMap->getSeats())
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;
        ++numHumanPlayers;
    }
    if(numHumanPlayers == 1 && mConquerorSeatId >= 0)
    {
        Seat* conquerorSeat = nullptr;
        for(Seat* seat : mGameMap->getSeats())
        {
            if(seat->getId() != mConquerorSeatId)
                continue;
            conquerorSeat = seat;
            break;
        }
        if(conquerorSeat != nullptr && conquerorSeat != getSeat())
        {
            double remainingMana = getSeat()->getMana();
            getSeat()->addMana(-remainingMana);
            conquerorSeat->addMana(remainingMana);
        }
    }

    // We check if there is still a player in the team with a dungeon temple. If yes, we notify the player he lost his dungeon
    // if no, we notify the team they lost
    std::vector<Room*> dungeonTemples = mGameMap->getRoomsByType(RoomType::dungeonTemple);
    bool hasTeamLost = true;
    for(Room* dungeonTemple : dungeonTemples)
    {
        if(getSeat()->isAlliedSeat(dungeonTemple->getSeat()))
        {
            hasTeamLost = false;
            break;
        }
    }

    notifyDefeat(hasTeamLost);
}

void Player::notifyTimeUp()
{
    if(mHasLost)
        return;

    mHasLost = true;
    OD_LOG_INF("Player seatId=" + Helper::toString(getSeat()->getId()) + " lost: game time is up");

    // No heart was destroyed: no conqueror, no mana transfer, and the whole team loses with the player
    notifyDefeat(true);
}

void Player::notifyDefeat(bool hasTeamLost)
{
    if(hasTeamLost)
    {
        // This message will be sent in 1v1 or multiplayer so it should not talk about team. If we want to be
        // more precise, we shall handle the case
        std::vector<Seat*> seats;
        for(Seat* seat : mGameMap->getSeats())
        {
            if(seat->getPlayer() == nullptr)
                continue;
            if(!seat->getPlayer()->getIsHuman())
                continue;
            if(!getSeat()->isAlliedSeat(seat))
                continue;

            seats.push_back(seat);

            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::chatServer, seat->getPlayer());
            serverNotification->mPacket << Translation::makeReference("msg.lost.game") << EventShortNoticeType::majorGameEvent;
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }
        mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::Lost);
    }
    else
    {
        std::vector<Seat*> seats;
        for(Seat* seat : mGameMap->getSeats())
        {
            if(seat->getPlayer() == nullptr)
                continue;
            if(!seat->getPlayer()->getIsHuman())
                continue;
            if(!getSeat()->isAlliedSeat(seat))
                continue;

            if(this == seat->getPlayer())
            {
                // For the current player, we send the defeat message
                ServerNotification *serverNotification = new ServerNotification(
                    ServerNotificationType::chatServer, seat->getPlayer());
                serverNotification->mPacket << Translation::makeReference("msg.lost") << EventShortNoticeType::majorGameEvent;
                ODServer::getSingleton().queueServerNotification(serverNotification);

                // The defeat line is for the defeated player only; the allies hear AllyDefeated below
                std::vector<Seat*> defeatedSeats;
                defeatedSeats.push_back(seat);
                mGameMap->fireRelativeSound(defeatedSeats, SoundRelativeKeeperStatements::Defeat);
                continue;
            }

            seats.push_back(seat);

            ServerNotification *serverNotification = new ServerNotification(
                ServerNotificationType::chatServer, seat->getPlayer());
            serverNotification->mPacket << Translation::makeReference("msg.lost.ally") << EventShortNoticeType::majorGameEvent;
            ODServer::getSingleton().queueServerNotification(serverNotification);
        }
        mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::AllyDefeated);
    }

    // Tell the defeated human player's client to start the defeat sequence (this player only, once)
    if(getIsHuman())
    {
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playerDefeated, this);
        serverNotification->mPacket << mConquerorSeatId << mDefeatHeartTileX << mDefeatHeartTileY;
        ODServer::getSingleton().queueServerNotification(serverNotification);

        sendLevelStatistics(false);
    }
}

void Player::sendLevelStatistics(bool levelWon)
{
    // Snapshot of the debriefing counters of every seat with a player (not the rogue seat)
    std::vector<Seat*> statisticsSeats;
    for(Seat* seat : mGameMap->getSeats())
    {
        if(seat->isRogueSeat() || (seat->getPlayer() == nullptr))
            continue;

        statisticsSeats.push_back(seat);
    }

    ServerNotification* serverNotification = new ServerNotification(ServerNotificationType::levelStatistics, this);
    int32_t elapsedSeconds = static_cast<int32_t>(mGameMap->getTurnNumber() / ODApplication::turnsPerSecond);
    serverNotification->mPacket << elapsedSeconds << levelWon << static_cast<int32_t>(statisticsSeats.size());
    for(Seat* seat : statisticsSeats)
    {
        const SeatStatistics& statistics = seat->getStatistics();
        serverNotification->mPacket << static_cast<int32_t>(seat->getId());
        serverNotification->mPacket << statistics.mKeepersDefeated << statistics.mCreaturesKilled
            << statistics.mHeroesDestroyed << statistics.mRoomsCaptured << statistics.mItemsMade
            << statistics.mCreaturesConverted;
    }
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Notifies a keeper of a fight or refreshes its existing marker and pending AI reaction. A new fight of a human
//! keeper sounds the alarm sting under the keeper line.
void Player::notifyTeamFighting(Player* player, Tile* tile)
{
    // A defeated player has nothing left to defend: no "we are under attack"
    // and no battle music for fights that are no longer theirs.
    if(mHasLost)
        return;

    // We check if there is a fight event currently near this tile. If yes, we update
    // the time event. If not, we create a new fight event
    bool isFirstFight = true;
    for(PlayerEvent* event : mEvents)
    {
        if(event->getType() != PlayerEventType::fight)
            continue;

        // There is already another fight event. We check the distance
        isFirstFight = false;
        if(Pathfinding::squaredDistanceTile(*tile, *event->getTile()) < MIN_DIST_EVENT_SQUARED)
        {
            // A similar event is already on nearly. We only update it
            event->setTimeRemain(BATTLE_TIME_COUNT);
            if(!getIsHuman())
            {
                BaseAI* ai = mGameMap->getAI(*this);
                if(ai != nullptr)
                    ai->refreshFight(event->getTile());
            }
            return;
        }
    }

    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::Fight, tile, nullptr, player->getSeat()->getId(), 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        mEvents.push_back(new PlayerEvent(PlayerEventType::fight, tile, BATTLE_TIME_COUNT));
        return;
    }

    if(isFirstFight)
    {
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playerFighting, this);
        serverNotification->mPacket << player->getId();
        ODServer::getSingleton().queueServerNotification(serverNotification);

        // The keeper names whose fight it is, as the message of the client does; the alarm sting sounds under it
        std::vector<Seat*> seats;
        seats.push_back(getSeat());
        mGameMap->fireRelativeSound(seats, SoundInterface::UnderAttack);
        mGameMap->fireRelativeSound(seats, (player == this) ? SoundRelativeKeeperStatements::WeAreUnderAttack
            : SoundRelativeKeeperStatements::AllyUnderAttack);
    }

    // We add the fight event
    mEvents.push_back(new PlayerEvent(PlayerEventType::fight, tile, BATTLE_TIME_COUNT));
    fireEvents();
}

//! \brief Reports an empty research queue after the existing notice interval.
void Player::notifyNoSkillInQueue()
{
    // The advisory messages below (and their voice lines) are meaningless once
    // the player has lost. This is the one place that checks it - callers just
    // call, they do not test getHasLost() themselves.
    if(mHasLost)
        return;

    if(mNoSkillInQueueTime == 0.0f)
    {
        mNoSkillInQueueTime = NO_RESEARCH_TIME_COUNT;

        if(!getIsHuman())
        {
            AiEvent event = {AiEventType::NoSkillInQueue, nullptr, nullptr, -1, 0.0,
                mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            mGameMap->notifyAi(*this, event);
            return;
        }

        const std::string chatMsg = Translation::makeReference("msg.research.nothing");
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, this);
        serverNotification->mPacket << chatMsg << EventShortNoticeType::aboutSkills;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::ResearchNothing);
    }
}

//! \brief Reports missing workers after the existing notice interval.
void Player::notifyNoWorker()
{
    if(mHasLost)
        return;

    if(mNoWorkerTime > 0.0f)
        return;

    mNoWorkerTime = NO_WORKER_TIME_COUNT;

    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::NoWorker, nullptr, nullptr, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    const std::string chatMsg = Translation::makeReference("msg.ziv.none");
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket << chatMsg << EventShortNoticeType::genericGameInfo;
    ODServer::getSingleton().queueServerNotification(serverNotification);
    mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::NoZiv);
}

//! \brief Reports missing treasury capacity after the existing notice interval.
void Player::notifyNoTreasuryAvailable()
{
    if(mHasLost)
        return;

    if(mNoTreasuryAvailableTime == 0.0f)
    {
        mNoTreasuryAvailableTime = NO_TREASURY_TIME_COUNT;

        if(!getIsHuman())
        {
            AiEvent event = {AiEventType::NoTreasury, nullptr, nullptr, -1, 0.0,
                mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            mGameMap->notifyAi(*this, event);
            return;
        }

        const std::string chatMsg = Translation::makeReference("msg.treasury.none");
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, this);
        serverNotification->mPacket << chatMsg << EventShortNoticeType::genericGameInfo;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::TreasuryFull);
    }
}

//! \brief Reports a failed bed search after the existing notice interval.
void Player::notifyCreatureCannotFindBed(Creature& creature)
{
    if(mHasLost)
        return;

    if(mCreatureCannotFindBed <= 0.0f)
    {
        mCreatureCannotFindBed = CREATURE_CANNOT_FIND_BED_TIME_COUNT;

        if(!getIsHuman())
        {
            AiEvent event = {AiEventType::NoBed, creature.getPositionTile(), &creature, -1, 0.0,
                mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            mGameMap->notifyAi(*this, event);
            return;
        }

        notifyCreatureEvent(creature, Translation::makeReference("msg.creature.nobed"), EventShortNoticeType::genericGameInfo);

        std::vector<Seat*> seats;
        seats.push_back(getSeat());
        mGameMap->fireRelativeSound(seats, SoundRelativeKeeperStatements::CreatureNoBed);
    }
}

//! \brief Reports a failed food search after the existing notice interval; at an empty hatchery the keeper says that
//! the hatchery is empty instead of the general food line.
void Player::notifyCreatureCannotFindFood(Creature& creature, bool hatcheryEmpty)
{
    if(mHasLost)
        return;

    if(mCreatureCannotFindFood <= 0.0f)
    {
        mCreatureCannotFindFood = CREATURE_CANNOT_FIND_FOOD_TIME_COUNT;

        if(!getIsHuman())
        {
            AiEvent event = {AiEventType::NoFood, creature.getPositionTile(), &creature, -1, 0.0,
                mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            mGameMap->notifyAi(*this, event);
            return;
        }

        notifyCreatureEvent(creature, Translation::makeReference("msg.creature.nofood"), EventShortNoticeType::genericGameInfo);

        std::vector<Seat*> seats;
        seats.push_back(getSeat());
        mGameMap->fireRelativeSound(seats, hatcheryEmpty ? SoundRelativeKeeperStatements::HatcheryEmpty
            : SoundRelativeKeeperStatements::CreatureNoFood);
    }
}

//! \brief Reports an unaffordable purchase after the existing notice interval, with the error sound of the gold.
void Player::notifyNotEnoughGold()
{
    if(mHasLost)
        return;

    if(mNotEnoughGoldTime > 0.0f)
        return;

    mNotEnoughGoldTime = NOT_ENOUGH_GOLD_TIME_COUNT;

    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::NotEnoughGold, nullptr, nullptr, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    const std::string chatMsg = Translation::makeReference("msg.gold.notenough");
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket << chatMsg << EventShortNoticeType::genericGameInfo;
    ODServer::getSingleton().queueServerNotification(serverNotification);
    // The error buzz of the gold is heard at once, the keeper line follows
    mGameMap->fireRelativeSound(std::vector<Seat*>(1, getSeat()), SoundInterface::NoGold);
    mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::NotEnoughGold);
}

//! \brief Reports a killed creature after the existing notice interval.
void Player::notifyCreatureKilled(Creature& creature)
{
    if(mHasLost)
        return;

    if(mCreatureKilledTime > 0.0f)
        return;

    mCreatureKilledTime = CREATURE_KILLED_TIME_COUNT;

    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureKilled, creature.getPositionTile(), &creature, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    notifyCreatureEvent(creature, Translation::makeReference("msg.creature.killed"));
}

//! \brief Sends identity and existing message text without generating a competing server-side profile.
void Player::notifyCreatureEvent(Creature& creature, const std::string& suffix)
{
    notifyCreatureEvent(creature, suffix, EventShortNoticeType::aboutCreatures);
}

//! \brief Sends a server notice whose text lacks the creature name, followed by the creature identity,
//! so the owning client puts the profile name of the creature card in front of the text.
void Player::notifyCreatureEvent(Creature& creature, const std::string& suffix, EventShortNoticeType noticeType)
{
    const CreatureDefinition* definition = creature.getDefinition();
    ServerNotification* notification = new ServerNotification(ServerNotificationType::chatServer, this);
    notification->mPacket << suffix << noticeType << creature.getName() << definition->getClassName() << definition->isWorker();
    ODServer::getSingleton().queueServerNotification(notification);
}

//! \brief Sends the collected no-mana notice to the human keeper or its AI.
void Player::notifyInfirmaryEvent()
{
    if(mHasLost)
        return;
    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::InfirmaryNoMana, nullptr, nullptr, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    ServerNotification* notification = new ServerNotification(ServerNotificationType::chatServer, this);
    notification->mPacket << Translation::makeReference("msg.infirmary.nomana") << EventShortNoticeType::aboutCreatures;
    ODServer::getSingleton().queueServerNotification(notification);
    mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::InfirmaryNoMana);
}

void Player::notifyNewCreatureType(const std::string& creatureClassName)
{
    if(mHasLost)
        return;

    if(!getIsHuman())
        return;

    const std::string chatMsg = Translation::makeReference("msg.creature.new",
        {{"creature", Translation::makeNameReference("creature." + Translation::toKeyPart(creatureClassName) + ".name",
            creatureClassName)}});
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket << chatMsg << EventShortNoticeType::aboutCreatures;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Sends the dirt notice (creature that relieved itself, filthy room) when the last one is at least
//! DirtNoticeSeconds ago; AI keepers receive the same suppressed event.
void Player::notifyDirtEvent(DirtEventKind kind, const std::string& roomName, Creature* creature)
{
    if(mHasLost)
        return;

    if(mDirtNoticeTime > 0.0f)
        return;

    if(kind == DirtEventKind::relieved)
    {
        if(creature == nullptr)
            return;

        mDirtNoticeTime = static_cast<float>(ConfigManager::getSingleton().getDirtConfigDouble("DirtNoticeSeconds"));
        if(!getIsHuman())
        {
            AiEvent event = {AiEventType::Dirt, creature->getPositionTile(), creature, -1, 0.0,
                mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
            mGameMap->notifyAi(*this, event);
            return;
        }

        notifyCreatureEvent(*creature, Translation::makeReference("msg.creature.relieved"), EventShortNoticeType::aboutCreatures);
        mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::CreatureRelieved);
        return;
    }

    mDirtNoticeTime = static_cast<float>(ConfigManager::getSingleton().getDirtConfigDouble("DirtNoticeSeconds"));
    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::Dirt, nullptr, nullptr, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    const std::string chatMsg = Translation::makeReference("msg.room.filthy", {{"room", roomName}});
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket << chatMsg << EventShortNoticeType::aboutCreatures;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Sends the thirst notice (creatures are thirsty and there is no tavern) when the last one is at least
//! TavernNoticeSeconds ago; keepers without a tavern only.
void Player::notifyTavernEvent()
{
    if(mHasLost)
        return;

    if(mTavernNoticeTime > 0.0f)
        return;

    if(mGameMap->numRoomsByTypeAndSeat(RoomType::tavern, getSeat()) > 0)
        return;

    mTavernNoticeTime = static_cast<float>(ConfigManager::getSingleton().getTavernConfigDouble("TavernNoticeSeconds"));

    if(!getIsHuman())
    {
        AiEvent event = {AiEventType::TavernThirst, nullptr, nullptr, -1, 0.0,
            mGameMap->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        mGameMap->notifyAi(*this, event);
        return;
    }

    const std::string chatMsg = Translation::makeReference("msg.tavern.none");
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::chatServer, this);
    serverNotification->mPacket << chatMsg << EventShortNoticeType::aboutCreatures;
    ODServer::getSingleton().queueServerNotification(serverNotification);
    mGameMap->fireKeeperLine(this, SoundRelativeKeeperStatements::TavernMissing);
}

//! \brief The repeat pause of the family in game turns decides; the first line of a family is always due.
bool Player::takeKeeperLineTurn(const std::string& family, int64_t turn)
{
    const double pauseTurns = KeeperLines::getRepeatPauseSeconds(family) * static_cast<double>(ODApplication::turnsPerSecond);
    std::map<std::string, int64_t>::iterator last = mKeeperLineTurns.find(family);
    if((last != mKeeperLineTurns.end()) && (static_cast<double>(turn - last->second) < pauseTurns))
        return false;

    mKeeperLineTurns[family] = turn;
    return true;
}

//! \brief Sends the current event list only to a human client.
void Player::fireEvents()
{
    // On server side, we update the client
    if(!mGameMap->isServerGameMap() || !getIsHuman())
        return;

    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::playerEvents, this);
    uint32_t nbItems = mEvents.size();
    serverNotification->mPacket << nbItems;
    for(PlayerEvent* event : mEvents)
    {
        PlayerEvent::exportPlayerEventToPacket(event, mGameMap,
            serverNotification->mPacket);
    }

    ODServer::getSingleton().queueServerNotification(serverNotification);
}


//! \brief Marks or unmarks places beyond the map edge for digging and tells the client about the changed ones.
void Player::markEdgePlacesForDigging(bool marked, const std::vector<std::pair<int, int> >& places, bool asyncMsg)
{
    if(!getIsHuman())
        return;

    std::vector<std::pair<int, int> > changed;
    for(const std::pair<int, int>& place : places)
    {
        if(getSeat()->setEdgePlaceMarked(place.first, place.second, marked))
            changed.push_back(place);
    }
    notifyEdgePlacesMarked(marked, changed, asyncMsg);
}

//! \brief Sends the (un)marked places beyond the map edge to the client of this player.
void Player::notifyEdgePlacesMarked(bool marked, const std::vector<std::pair<int, int> >& places, bool asyncMsg)
{
    if(places.empty())
        return;

    const uint32_t nbPlaces = static_cast<uint32_t>(places.size());
    if(!asyncMsg)
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::markEdgePlaces, this);
        serverNotification->mPacket << marked << nbPlaces;
        for(const std::pair<int, int>& place : places)
            serverNotification->mPacket << place.first << place.second;
        ODServer::getSingleton().queueServerNotification(serverNotification);
        return;
    }

    ServerNotification serverNotification(ServerNotificationType::markEdgePlaces, this);
    serverNotification.mPacket << marked << nbPlaces;
    for(const std::pair<int, int>& place : places)
        serverNotification.mPacket << place.first << place.second;
    ODServer::getSingleton().sendAsyncMsg(serverNotification);
}

void Player::markTilesForDigging(bool marked, const std::vector<Tile*>& tiles, bool asyncMsg)
{
    if(tiles.empty())
        return;

    std::vector<Tile*> tilesMark;
    // If human player, we notify marked tiles
    if(getIsHuman())
    {
        for(Tile* tile : tiles)
        {
            if(!marked)
            {
                getSeat()->tileMarkedDiggingNotifiedToPlayer(tile, marked);
                tile->setMarkedForDigging(marked, this);
                tilesMark.push_back(tile);

                continue;
            }

            // If the tile is diggable for the client, we mark it for him
            const bool unexplored = !getSeat()->hasVisionOnTile(tile) &&
                !mGameMap->everVisitedFlagPool[tile->getX()][tile->getY()][getSeat()->getId()];
            if(unexplored || getSeat()->isTileDiggableForClient(tile))
            {
                getSeat()->tileMarkedDiggingNotifiedToPlayer(tile, marked);
                tilesMark.push_back(tile);
            }

            // If the tile can be marked on server side, we mark it
            if(!unexplored && !tile->isDiggable(getSeat()))
                continue;

            tile->setMarkedForDigging(marked, this);
        }
    }
    else
    {
        for(Tile* tile : tiles)
        {
            if(!marked)
            {
                getSeat()->tileMarkedDiggingNotifiedToPlayer(tile, marked);
                tile->setMarkedForDigging(marked, this);
                continue;
            }

            // Like a human, an AI may mark a tile it has not explored yet, whatever its type; the mark
            // never reveals the tile. A known tile must be diggable.
            // hasVisionOnTile() answers true for a tile the seat has no record of, so only the visited flag counts here
            const bool unexplored = !mGameMap->everVisitedFlagPool[tile->getX()][tile->getY()][getSeat()->getId()];
            if(!unexplored && !tile->isDiggable(getSeat()))
                continue;

            getSeat()->tileMarkedDiggingNotifiedToPlayer(tile, marked);
            tile->setMarkedForDigging(marked, this);
        }
        return;
    }

    // If no tile to mark, we do not send the message
    if(tilesMark.empty())
        return;

    // On client side, we ask to mark the tile
    if(!asyncMsg)
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::markTiles, this);
        uint32_t nbTiles = tilesMark.size();
        serverNotification->mPacket << marked << nbTiles;
        for(Tile* tile : tilesMark)
        {
            // On client side, we ask to mark the tile
            mGameMap->tileToPacket(serverNotification->mPacket, tile);
        }
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
    else
    {
        ServerNotification serverNotification(
            ServerNotificationType::markTiles, this);
        uint32_t nbTiles = tilesMark.size();
        serverNotification.mPacket << marked << nbTiles;
        for(Tile* tile : tilesMark)
            mGameMap->tileToPacket(serverNotification.mPacket, tile);

        ODServer::getSingleton().sendAsyncMsg(serverNotification);
    }
}

//! \brief Updates cooldowns (spells and the hand cooldown of a campaign level) and shared keeper notice throttles.
void Player::upkeepPlayer(double timeSinceLastUpkeep)
{
    decreaseSpellCooldowns();

    // The hand cooldown after the drop of a fighting creature in a campaign level (HL1)
    advanceHandCooldown(timeSinceLastUpkeep);

    // Shared stuff for human and AI players

    // Handle fighting time
    bool wasFightHappening = false;
    bool isFightHappening = false;
    bool isEventListUpdated = false;
    for(std::vector<PlayerEvent*>::iterator it = mEvents.begin(); it != mEvents.end();)
    {
        PlayerEvent* event = *it;
        if(event->getType() != PlayerEventType::fight)
        {
            ++it;
            continue;
        }

        wasFightHappening = true;

        float timeRemain = event->getTimeRemain();
        if(timeRemain > timeSinceLastUpkeep)
        {
            isFightHappening = true;
            timeRemain -= timeSinceLastUpkeep;
            event->setTimeRemain(timeRemain);
            ++it;
            continue;
        }

        // This event is outdated, we remove it
        isEventListUpdated = true;
        delete event;
        it = mEvents.erase(it);
    }

    if(getIsHuman() && wasFightHappening && !isFightHappening)
    {
        // Notify the player he is no longer under attack.
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playerNoMoreFighting, this);
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }

    // Do not notify skill queue empty if no library
    if(getSeat()->getNbRooms(RoomType::library) > 0)
    {
        if(mNoSkillInQueueTime > timeSinceLastUpkeep)
            mNoSkillInQueueTime -= timeSinceLastUpkeep;
        else
        {
            mNoSkillInQueueTime = 0.0f;

            // Reprint the warning if there is still no skill being done
            if(getSeat() != nullptr && !getSeat()->isSkilling() && !SkillManager::isAllSkillsDoneForSeat(getSeat()))
                notifyNoSkillInQueue();
        }
    }

    {
        if(mNoWorkerTime > timeSinceLastUpkeep)
            mNoWorkerTime -= timeSinceLastUpkeep;
        else
        {
            mNoWorkerTime = 0.0f;

            if(getSeat()->getNumCreaturesWorkers() <= 0)
                notifyNoWorker();
        }
    }

    if(mNoTreasuryAvailableTime > 0.0f)
    {
        if(mNoTreasuryAvailableTime > timeSinceLastUpkeep)
            mNoTreasuryAvailableTime -= timeSinceLastUpkeep;
        else
            mNoTreasuryAvailableTime = 0.0f;
    }

    if(mCreatureCannotFindBed > 0.0f)
    {
        if(mCreatureCannotFindBed > timeSinceLastUpkeep)
            mCreatureCannotFindBed -= timeSinceLastUpkeep;
        else
            mCreatureCannotFindBed = 0.0f;
    }

    if(mCreatureCannotFindFood > 0.0f)
    {
        if(mCreatureCannotFindFood > timeSinceLastUpkeep)
            mCreatureCannotFindFood -= timeSinceLastUpkeep;
        else
            mCreatureCannotFindFood = 0.0f;
    }

    if(mNotEnoughGoldTime > 0.0f)
    {
        if(mNotEnoughGoldTime > timeSinceLastUpkeep)
            mNotEnoughGoldTime -= timeSinceLastUpkeep;
        else
            mNotEnoughGoldTime = 0.0f;
    }

    if(mCreatureKilledTime > 0.0f)
    {
        if(mCreatureKilledTime > timeSinceLastUpkeep)
            mCreatureKilledTime -= timeSinceLastUpkeep;
        else
            mCreatureKilledTime = 0.0f;
    }

    if(mDirtNoticeTime > 0.0f)
    {
        if(mDirtNoticeTime > timeSinceLastUpkeep)
            mDirtNoticeTime -= timeSinceLastUpkeep;
        else
            mDirtNoticeTime = 0.0f;
    }

    if(mTavernNoticeTime > 0.0f)
    {
        if(mTavernNoticeTime > timeSinceLastUpkeep)
            mTavernNoticeTime -= timeSinceLastUpkeep;
        else
            mTavernNoticeTime = 0.0f;
    }

    if(isEventListUpdated)
        fireEvents();
}

void Player::setSpellCooldownTurns(SpellType spellType, uint32_t cooldown)
{
    uint32_t spellIndex = static_cast<uint32_t>(spellType);
    if(spellIndex >= mSpellsCooldown.size())
    {
        OD_LOG_ERR("seatId=" + Helper::toString(getId()) + ", spellType=" + SpellManager::getSpellNameFromSpellType(spellType));
        return;
    }

    mSpellsCooldown[spellIndex] = PlayerSpellData(cooldown, 1.0f / ODApplication::turnsPerSecond);

    if(mGameMap->isServerGameMap() && getIsHuman())
    {
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::setSpellCooldown, this);
        serverNotification->mPacket << spellType << cooldown;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void Player::notifyWorkerAction(Creature& worker, CreatureActionType actionType)
{
    uint32_t index = static_cast<uint32_t>(actionType);
    if(index >= mWorkersActions.size())
    {
        OD_LOG_ERR("Invalid index seatId=" + Helper::toString(getId()) + ", value=" + Helper::toString(index) + ", size=" + Helper::toString(mWorkersActions.size()));
        return;
    }

    mWorkersActions[index]++;
}

void Player::notifyWorkerStopsAction(Creature& worker, CreatureActionType actionType)
{
    uint32_t index = static_cast<uint32_t>(actionType);
    if(index >= mWorkersActions.size())
    {
        OD_LOG_ERR("Invalid index seatId=" + Helper::toString(getId()) + ", value=" + Helper::toString(index) + ", size=" + Helper::toString(mWorkersActions.size()));
        return;
    }

    // Sanity check
    if(mWorkersActions[index] <= 0)
    {
        OD_LOG_ERR("No worker doing action seatId=" + Helper::toString(getId()) + ", action=" + CreatureAction::toString(actionType));
        return;
    }


    mWorkersActions[index]--;
}

uint32_t Player::getNbWorkersDoing(CreatureActionType actionType) const
{
    uint32_t index = static_cast<uint32_t>(actionType);
    if(index >= mWorkersActions.size())
    {
        OD_LOG_ERR("Invalid index seatId=" + Helper::toString(getId()) + ", value=" + Helper::toString(index) + ", size=" + Helper::toString(mWorkersActions.size()));
        return 0;
    }

    return mWorkersActions.at(index);
}

//! \brief Counts known tiles that this player has marked for digging.
uint32_t Player::getNbMarkedTiles() const
{
    uint32_t nbMarked = 0;
    AiKnowledge knowledge(*mGameMap, mSeat);
    for(int xx = 0; xx < mGameMap->getMapSizeX(); ++xx)
    {
        for(int yy = 0; yy < mGameMap->getMapSizeY(); ++yy)
        {
            Tile* tile = mGameMap->getTile(xx, yy);
            if(knowledge.isKnown(tile) && tile->getMarkedForDigging(this))
                ++nbMarked;
        }
    }
    return nbMarked;
}
