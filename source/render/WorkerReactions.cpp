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

#include "render/WorkerReactions.h"

#include "entities/Building.h"
#include "entities/CraftedTrap.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntity.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "network/CosmeticEvent.h"
#include "render/CreatureReactions.h"
#include "render/LooseGoldMesh.h"
#include "render/RenderManager.h"
#include "render/WorkerExtras.h"
#include "rooms/Room.h"
#include "traps/TrapType.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"

#include <OgreTagPoint.h>
#include <OgreSkeletonInstance.h>
#include <OgreMesh.h>
#include <OgreBone.h>
#include <OgreAnimationState.h>
#include <OgreAxisAlignedBox.h>
#include <OgreEntity.h>
#include <OgreSceneManager.h>
#include <OgreSceneNode.h>
#include <OgreVector3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <random>
#include <vector>

namespace
{

//! Seconds between two looks at the workers
const double TICK_INTERVAL = 0.5;
//! A worker that digs this long without a break is tired
const double EXHAUST_AFTER = 24.0;
//! A break in the digging that is shorter than this does not count as a break
const double DIG_BREAK = 6.0;
//! Seconds between two hit effects of a digger, least and most
const double DIG_HIT_MIN = 2.0;
const double DIG_HIT_MAX = 3.5;
//! Seconds between two claiming reactions of a claimer, least and most
const double CLAIM_MIN = 3.0;
const double CLAIM_MAX = 5.0;
//! A takeover of a room tile that does not end with a change of owner is forgotten after this many seconds
const double TAKEOVER_FORGET = 30.0;
//! After the danced tile changed owner the client waits this many seconds for the roomTakeover event of the server
//! before it shows the triumph by itself (a server from before the event never sends it)
const double TAKEOVER_EVENT_WAIT = 1.5;
//! A worker that stands idle this long may start a habit
const double IDLE_AFTER = 9.0;
//! Seconds between two repeats of the heavy gait
const double GAIT_INTERVAL = 2.5;
//! Seconds between two looks for enemies and for creatures in the way
const double DANGER_INTERVAL = 1.0;
//! An enemy fighter this close (world units) frightens a worker
const double DANGER_RADIUS = 5.5;
//! A creature this close (world units) in front of a moving worker makes it step aside
const double YIELD_RADIUS = 1.0;
//! Gold from a vein or a defeated enemy is the gold of a pile that appears this lately (seconds) and this close
const double SOURCE_MEMORY = 8.0;
const double LOOT_MEMORY = 25.0;
const double SOURCE_RADIUS = 3.0;
//! The share of the width of a worker that the gold on its body takes
const double GOLD_BODY_WIDTH = 0.45;
//! How often a reaction that did not start is tried again, and for how long
const double RETRY_INTERVAL = 0.7;
const double RETRY_MAX = 4.0;
const size_t MAX_LATER = 64;
//! The most places that are remembered of one kind (veins, deaths)
const size_t MAX_SPOTS = 32;
//! Seconds after the first dig animation until the first hit effect, least and most
const double FIRST_HIT_MIN = 0.5;
const double FIRST_HIT_MAX = 1.5;
//! The most a danger look is put off on top of its interval
const double DANGER_JITTER = 0.5;
//! An enemy fighter this close (world units) to a worker with an attack animation makes it a fight
const double FIGHT_RADIUS = 3.0;
//! The shares of the carry capacity up to which the gold on the body has model 1, 2 and 3 (more: model 4)
const double GOLD_LEVEL_1_SHARE = 0.25;
const double GOLD_LEVEL_2_SHARE = 0.5;
const double GOLD_LEVEL_3_SHARE = 0.8;
//! A model that is narrower than this (world units) has no usable width
const float MIN_MODEL_WIDTH = 0.0001f;
//! The least and the most the gold on the body is scaled
const float GOLD_BODY_SCALE_MIN = 0.05f;
const float GOLD_BODY_SCALE_MAX = 4.0f;
//! The share of the height of a worker at which the lowest point of the gold rests, for a figure without the bones below
const float GOLD_BODY_TOP_SHARE = 0.92f;
//! The hip bone that carries the gold on the back (it moves with the body but does not bend forward with it, so the
//! load stays clear of the head while digging), and the shoulder bone below whose height the gold ends
const std::string GOLD_BODY_BONE = "Hips";
const std::string GOLD_BODY_SHOULDER_BONE = "LeftShoulder";
//! The side of the gold towards the back lies this far behind the middle of the worker, as a share of the height of
//! its shoulders
const float GOLD_BODY_BACK_SHARE = 0.2f;
//! The top of the gold lies at this share of the height of the shoulders
const float GOLD_BODY_SHOULDER_SHARE = 0.85f;
//! Seconds before the reaction to a worker action starts
const double CLAIM_STOMP_DELAY = 0.4;
const double WEAK_FIGHT_DELAY = 0.1;
const double GOLD_CHEER_DELAY = 0.4;
const double GOLD_CLOUD_HANDLED_DELAY = 0.15;
const double TREASURY_TOSS_DELAY = 0.3;
const double TREASURY_SMOOTH_DELAY = 3.5;
const double PRISONER_SHOVE_DELAY = 0.1;
const double CORPSE_LOOK_BACK_DELAY = 0.6;
const double TRAP_KNOCK_DELAY = 0.4;
const double HASTY_DELAY = 1.0;

const std::string GOLD_BODY_PREFIX = "WorkerGoldBody_";

//! \brief Place and turn of a bone in the bind pose, in the space of the model (the bones carry no scale)
void getBindPose(const Ogre::Bone& bone, Ogre::Vector3& position, Ogre::Quaternion& orientation)
{
    position = bone.getInitialPosition();
    orientation = bone.getInitialOrientation();
    for(const Ogre::Node* parent = bone.getParent(); parent != nullptr; parent = parent->getParent())
    {
        const Ogre::Bone* parentBone = static_cast<const Ogre::Bone*>(parent);
        position = parentBone->getInitialPosition() + parentBone->getInitialOrientation() * position;
        orientation = parentBone->getInitialOrientation() * orientation;
    }
}
//! Seconds before the worker lets go of the creature it pulled
const double PUT_WOUNDED_DOWN_DELAY = 0.2;

//! Cosmetic dice of their own: the game logic must not see them
std::mt19937& workerRng()
{
    static std::mt19937 rng(std::random_device{}());
    return rng;
}

//! \brief Returns a random number between min and max from the cosmetic generator
double workerRandom(double min, double max)
{
    std::uniform_real_distribution<double> distribution(min, max);
    return distribution(workerRng());
}

//! \brief Returns true if text holds part somewhere
bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

//! \brief Returns true if text begins with prefix
bool startsWith(const std::string& text, const std::string& prefix)
{
    return text.compare(0, prefix.size(), prefix) == 0;
}

//! What the client remembers of one worker
struct WorkerState
{
    WorkerState() :
        mDigSince(-1.0),
        mDigLast(-1.0),
        mNextHit(0.0),
        mNextClaim(0.0),
        mTakeoverTile(nullptr),
        mTakeoverLast(-1.0),
        mTakeoverChangedAt(-1.0),
        mIdleSince(-1.0),
        mNextGait(0.0),
        mNextDanger(0.0),
        mGold(0),
        mMaxGold(0),
        mGoldLevel(0)
    {}

    //! The animation the worker was told to play last (the one asked for, not a fallback of the model)
    std::string mClip;
    double mDigSince;
    double mDigLast;
    double mNextHit;
    double mNextClaim;
    //! The tile of an enemy room the worker is dancing on and when it last did (-1: none)
    Tile* mTakeoverTile;
    double mTakeoverLast;
    //! When the client saw the danced tile change to the owner of the worker (-1: not yet)
    double mTakeoverChangedAt;
    double mIdleSince;
    double mNextGait;
    double mNextDanger;
    //! The gold on the body as far as the server told, and the most it can carry
    int32_t mGold;
    int32_t mMaxGold;
    //! The model of gold shown on the body (0: none)
    int32_t mGoldLevel;
};

//! A reaction that is shown a bit later
struct LaterReaction
{
    std::string mCreatureName;
    std::string mEventName;
    double mDelay;
    double mWaited;
    //! True once the sound of the event played; the visual reaction may be tried again, the sound plays once
    bool mSoundPlayed;
};

//! A place and a time, remembered for a while
struct Spot
{
    double mX;
    double mY;
    double mTime;
};

std::map<std::string, WorkerState> sStates;
std::vector<LaterReaction> sLater;
//! Where a tile with gold or gems was dug away lately
std::vector<Spot> sVeins;
//! Where a creature died lately
std::vector<Spot> sDeaths;
double sTickTimer = 0.0;
//! True once the server has sent a roomTakeover event: it then tells the end of every takeover once per room
bool sServerTellsTakeover = false;
//! The time from which the sound of an event may play again for a creature, by "<creature>|<event>" (the cooldown of
//! the event, see WorkerReactions::playEventSound)
std::map<std::string, double> sSoundCooldownEnd;

//! \brief Returns what is remembered of the worker with this name (created on first use)
WorkerState& getState(const std::string& name)
{
    return sStates[name];
}

//! \brief Remembers a place and the time in the list; the oldest entry goes when the list is full
void addSpot(std::vector<Spot>& spots, double x, double y, double now)
{
    Spot spot;
    spot.mX = x;
    spot.mY = y;
    spot.mTime = now;
    spots.push_back(spot);
    if(spots.size() > MAX_SPOTS)
        spots.erase(spots.begin());
}

//! \brief Returns true if a spot no older than memory seconds lies within SOURCE_RADIUS of the place
bool isSpotNear(const std::vector<Spot>& spots, double x, double y, double now, double memory)
{
    for(std::vector<Spot>::const_iterator it = spots.begin(); it != spots.end(); ++it)
    {
        if((now - it->mTime) > memory)
            continue;

        double dx = it->mX - x;
        double dy = it->mY - y;
        if(std::sqrt(dx * dx + dy * dy) <= SOURCE_RADIUS)
            return true;
    }
    return false;
}

//! True for the crafted traps that are doors
bool isDoorType(TrapType type)
{
    return (type == TrapType::doorWooden) || (type == TrapType::doorIronbound) || (type == TrapType::doorSteel) ||
        (type == TrapType::doorBarricade) || (type == TrapType::doorSecret) || (type == TrapType::doorRuned);
}

//! The model of gold that shows how much a worker carries: 0 if none
int32_t goldLevelOf(int32_t gold, int32_t maxGold)
{
    if(gold <= 0)
        return 0;

    if(maxGold <= 0)
        return 1;

    double share = static_cast<double>(gold) / static_cast<double>(maxGold);
    if(share < GOLD_LEVEL_1_SHARE)
        return 1;
    if(share < GOLD_LEVEL_2_SHARE)
        return 2;
    if(share < GOLD_LEVEL_3_SHARE)
        return 3;
    return 4;
}

}

//! \brief The workers are followed in every mode (for their sounds) once the config is loaded.
bool WorkerReactions::isActive(const CreatureReactions& reactions)
{
    return reactions.mConfigLoaded;
}

bool WorkerReactions::isWorker(const Creature* creature)
{
    return (creature != nullptr) && (creature->getDefinition() != nullptr) && creature->getDefinition()->isWorker();
}

bool WorkerReactions::show(CreatureReactions& reactions, Creature* creature, const std::string& eventName)
{
    if((creature == nullptr) || !creature->isAlive() || !creature->getIsOnMap())
        return false;

    // The sound does not depend on the setting of the creature reactions, the visual reaction does (trigger starts
    // nothing with the setting off)
    playEventSound(reactions, creature, eventName);
    bool started = reactions.trigger(creature, eventName);

    return started;
}

//! \brief The sound of the event with the cooldown and the chance of the event, the same in every mode.
bool WorkerReactions::playEventSound(CreatureReactions& reactions, Creature* creature, const std::string& eventName)
{
    if((creature == nullptr) || WorkerExtras::getSoundFamily(eventName).empty() ||
       !reactions.isCreatureNearCamera(creature))
        return false;

    const ReactionEvent* event = reactions.mConfig.getEvent(eventName);
    if(event == nullptr)
        return false;

    const double now = reactions.mTime;
    const std::string key = creature->getName() + "|" + eventName;
    std::map<std::string, double>::const_iterator cooldown = sSoundCooldownEnd.find(key);
    if((cooldown != sSoundCooldownEnd.end()) && (cooldown->second > now))
        return false;

    if(workerRandom(0.0, 1.0) >= event->mProbability)
        return false;

    sSoundCooldownEnd[key] = now + event->mCooldown;
    WorkerExtras::playSound(eventName, creature, now);
    return true;
}

void WorkerReactions::later(CreatureReactions& reactions, Creature* creature, const std::string& eventName,
        double delay)
{
    if(!isActive(reactions) || (creature == nullptr) || (sLater.size() >= MAX_LATER))
        return;

    // One waiting reaction of a kind for each creature is enough
    for(std::vector<LaterReaction>::const_iterator it = sLater.begin(); it != sLater.end(); ++it)
    {
        if((it->mCreatureName == creature->getName()) && (it->mEventName == eventName))
            return;
    }

    LaterReaction reaction;
    reaction.mCreatureName = creature->getName();
    reaction.mEventName = eventName;
    reaction.mDelay = delay;
    reaction.mWaited = 0.0;
    reaction.mSoundPlayed = false;
    sLater.push_back(reaction);
}

void WorkerReactions::processLater(CreatureReactions& reactions)
{
    for(std::vector<LaterReaction>::iterator it = sLater.begin(); it != sLater.end();)
    {
        // The step of this frame is not known here, the retry interval is counted down by update()
        if(it->mDelay > 0.0)
        {
            ++it;
            continue;
        }

        Creature* creature = reactions.mGameMap->getCreature(it->mCreatureName);
        bool done = (creature == nullptr) || !creature->isAlive() || !creature->getIsOnMap();
        if(!done)
        {
            // The visual reaction is tried again for a while, its sound plays once (show() would play it again)
            if(!it->mSoundPlayed)
                it->mSoundPlayed = playEventSound(reactions, creature, it->mEventName);
            done = reactions.trigger(creature, it->mEventName);
        }
        if(!done)
        {
            it->mWaited += RETRY_INTERVAL;
            done = (it->mWaited >= RETRY_MAX);
            it->mDelay = RETRY_INTERVAL;
        }

        if(done)
            it = sLater.erase(it);
        else
            ++it;
    }
}

//! \brief Notes the clip a creature was told to play: deaths are remembered as loot places, claiming, weak fights and the
//! pulling of a hurt creature to its bed are started
void WorkerReactions::noteAnimation(CreatureReactions& reactions, Creature* creature, const std::string& clip)
{
    if(!isActive(reactions))
        return;

    double now = reactions.mTime;
    if((clip == "Die") || (clip == "die"))
    {
        addSpot(sDeaths, creature->getPosition().x, creature->getPosition().y, now);

        // A worker that dies with gold on its body loses a cloud of coins where it falls (the gold itself is
        // dropped by the server as before)
        std::map<std::string, WorkerState>::iterator itDead = sStates.find(creature->getName());
        if(isWorker(creature) && (itDead != sStates.end()) && (itDead->second.mGold > 0))
        {
            itDead->second.mGold = 0;
            // The coins are heard in every mode of the creature reactions, the cloud is seen as the mode allows
            if(reactions.isCreatureNearCamera(creature))
            {
                reactions.trigger(creature, "WorkerDeathCoins", true);
                WorkerExtras::playSound("WorkerDeathCoins", creature, now);
            }
        }
        return;
    }

    // The hurt creature that a worker pulls over the ground groans: the server sets its clip (not a reaction of
    // its own, so this is the only place that shows it). It happens once when the pulling starts.
    if(clip == EntityAnimation::dragged_anim)
    {
        show(reactions, creature, "DraggedGroan");
        return;
    }

    if(!isWorker(creature))
        return;

    WorkerState& state = getState(creature->getName());
    std::string previousClip = state.mClip;
    state.mClip = clip;

    // A worker that pulls a hurt creature to its bed: it takes the legs when the clip starts, it lets go
    // when the clip ends in the dormitory (the server walks it there and only there it stops pulling)
    if(clip == EntityAnimation::drag_anim)
    {
        if(previousClip != clip)
            show(reactions, creature, "DragWounded");
    }
    else if(previousClip == EntityAnimation::drag_anim)
    {
        if(reactions.getRoomName(creature) == "Dormitory")
            later(reactions, creature, "PutWoundedDown", PUT_WOUNDED_DOWN_DELAY);
    }

    if(clip == "Claim")
    {
        state.mNextClaim = now + workerRandom(CLAIM_MIN, CLAIM_MAX);
        later(reactions, creature, "ClaimStomp", CLAIM_STOMP_DELAY);
    }
    else if(startsWith(clip, "Attack") && !creature->isInContainment())
    {
        // The workers dig and claim with the attack animation when their model has no animation of its own: it is
        // a fight only if an enemy fighter is close
        Ogre::Vector3 position = creature->getPosition();
        for(Creature* other : reactions.mGameMap->getCreatures())
        {
            if((other == creature) || !other->getIsOnMap() || !other->isAlive() || isWorker(other) ||
               other->getSeat()->isAlliedSeat(creature->getSeat()))
            {
                continue;
            }

            Ogre::Vector3 difference = other->getPosition() - position;
            difference.z = 0.0f;
            if(difference.length() <= FIGHT_RADIUS)
            {
                later(reactions, creature, "WorkerWeakFight", WEAK_FIGHT_DELAY);
                break;
            }
        }
    }
}

//! \brief Handles actual mining strokes and the existing worker cosmetic notifications.
void WorkerReactions::noteCosmeticEvent(CreatureReactions& reactions, const CosmeticEvent& event)
{
    if(!isActive(reactions))
        return;

    if(event.is(CosmeticEventType::roomTakeover))
    {
        noteRoomTakeover(reactions, event);
        return;
    }

    if(event.is(CosmeticEventType::goldDelivery))
    {
        if(reactions.mMode == CreatureReactions::Mode::full)
            RenderManager::getSingleton().rrMiningCoinBurst(event.mPosition);
        return;
    }

    double now = reactions.mTime;
    Creature* worker = reactions.mGameMap->getCreature(event.mSubject);
    if(!isWorker(worker))
        return;

    if(event.is(CosmeticEventType::digStroke))
    {
        if(reactions.mMode == CreatureReactions::Mode::full &&
            static_cast<TileType>(event.mValue) == TileType::gold)
            RenderManager::getSingleton().rrMiningCoinBurst(event.mPosition);
    }
    else if(event.is(CosmeticEventType::digFinished))
    {
        TileType type = static_cast<TileType>(event.mValue);
        std::string eventName;
        if(type == TileType::dirt)
            eventName = "DigFinishDirt";
        else if(type == TileType::rock)
            eventName = "DigFinishRock";
        else if(type == TileType::gold)
            eventName = "DigFinishGold";
        else if(type == TileType::gem)
            eventName = "DigFinishGem";

        if((type == TileType::gold) || (type == TileType::gem))
            addSpot(sVeins, event.mPosition.x, event.mPosition.y, now);

        if(!eventName.empty())
            show(reactions, worker, eventName);
    }
    else if(event.is(CosmeticEventType::carriedGold))
    {
        WorkerState& state = getState(worker->getName());
        int32_t oldGold = state.mGold;
        state.mGold = event.mValue;
        state.mMaxGold = event.mValue2;

        // A big find in one go: the share of the carry capacity (WorkerCheerGoldShare) that a rich seam step reaches
        int32_t threshold = static_cast<int32_t>(static_cast<double>(std::max(event.mValue2, 1)) *
            ConfigManager::getSingleton().getWorkerCheerGoldShare());
        if((event.mValue - oldGold) >= std::max(threshold, 1))
            later(reactions, worker, "GoldCheer", GOLD_CHEER_DELAY);
        // A zero amount also means that mined gold was packed into a carried sack.
        // Only the explicit hand, slap and death hooks create a spill cloud.
    }
}

void WorkerReactions::noteRoomTakeover(CreatureReactions& reactions, const CosmeticEvent& event)
{
    // From now on the end of a takeover comes from the server, once per room
    sServerTellsTakeover = true;

    Seat* newSeat = reactions.mGameMap->getSeatById(event.mValue);
    if(newSeat == nullptr)
        return;

    int32_t roomX = static_cast<int32_t>(event.mPosition.x + 0.5f);
    int32_t roomY = static_cast<int32_t>(event.mPosition.y + 0.5f);
    Tile* roomTile = reactions.mGameMap->getTile(roomX, roomY);
    Room* room = (roomTile != nullptr) ? roomTile->getCoveringRoom() : nullptr;

    // The workers that were dancing on this room: on the same room, or, if the client does not know the room
    // yet, no further from its tile than the room has tiles. All of them are done now, the one nearest to the
    // tile celebrates (one reaction per room, not one per worker)
    Creature* celebrant = nullptr;
    double celebrantDistance = 0.0;
    for(std::map<std::string, WorkerState>::iterator it = sStates.begin(); it != sStates.end(); ++it)
    {
        WorkerState& state = it->second;
        if(state.mTakeoverTile == nullptr)
            continue;

        Creature* worker = reactions.mGameMap->getCreature(it->first);
        if((worker == nullptr) || (worker->getSeat() == nullptr) || !worker->getSeat()->isAlliedSeat(newSeat))
            continue;

        bool sameRoom;
        if(room != nullptr)
        {
            sameRoom = (state.mTakeoverTile->getCoveringRoom() == room);
        }
        else
        {
            int32_t dx = std::abs(state.mTakeoverTile->getX() - roomX);
            int32_t dy = std::abs(state.mTakeoverTile->getY() - roomY);
            sameRoom = (std::max(dx, dy) <= event.mValue2);
        }
        if(!sameRoom)
            continue;

        state.mTakeoverTile = nullptr;
        state.mTakeoverChangedAt = -1.0;

        if(!worker->isAlive() || !worker->getIsOnMap())
            continue;

        Ogre::Vector3 difference = worker->getPosition() - event.mPosition;
        difference.z = 0.0f;
        double distance = difference.length();
        if((celebrant == nullptr) || (distance < celebrantDistance))
        {
            celebrant = worker;
            celebrantDistance = distance;
        }
    }

    if(celebrant != nullptr)
        show(reactions, celebrant, "TakeoverDone");
}

void WorkerReactions::noteCarry(CreatureReactions& reactions, Creature* carrier, GameEntity* carried)
{
    if(!isActive(reactions) || !isWorker(carrier))
        return;

    double now = reactions.mTime;
    GameEntityType type = carried->getObjectType();
    if(type == GameEntityType::treasuryObject)
    {
        Ogre::Vector3 position = carried->getPosition();
        if(isSpotNear(sVeins, position.x, position.y, now, SOURCE_MEMORY))
            show(reactions, carrier, "PickGoldVein");
        else if(isSpotNear(sDeaths, position.x, position.y, now, LOOT_MEMORY))
            show(reactions, carrier, "PickGoldLoot");
        else
            show(reactions, carrier, "PickGoldFloor");
    }
    else if(type == GameEntityType::creature)
    {
        Creature* body = static_cast<Creature*>(carried);
        show(reactions, carrier, body->isAlive() ? "PickPrisoner" : "PickBody");
        if(body->isAlive())
            WorkerExtras::startStruggle(reactions.mGameMap, carrier, body);
    }
    else if((type == GameEntityType::craftedTrap) && isDoorType(static_cast<CraftedTrap*>(carried)->getTrapType()))
    {
        show(reactions, carrier, "PickDoor");
    }
    else if((type == GameEntityType::craftedTrap) || (type == GameEntityType::giftBoxEntity) ||
            (type == GameEntityType::skillEntity))
    {
        show(reactions, carrier, "PickItem");
    }
}

void WorkerReactions::noteRelease(CreatureReactions& reactions, Creature* carrier, GameEntity* carried)
{
    if(!isActive(reactions) || !isWorker(carrier))
        return;

    std::string room = reactions.getRoomName(carrier);
    GameEntityType type = carried->getObjectType();
    if(type == GameEntityType::treasuryObject)
    {
        if(room == "Treasury")
        {
            later(reactions, carrier, "TreasuryToss", TREASURY_TOSS_DELAY);
            later(reactions, carrier, "TreasurySmooth", TREASURY_SMOOTH_DELAY);
        }
    }
    else if(type == GameEntityType::creature)
    {
        Creature* body = static_cast<Creature*>(carried);
        WorkerExtras::endStruggle(reactions.mGameMap, body->getName());
        if(body->isAlive() && ((room == "Prison") || (room == "Torture")))
            later(reactions, carrier, "PrisonerShove", PRISONER_SHOVE_DELAY);
        else if(!body->isAlive() && (room == "Crypt"))
            later(reactions, carrier, "CorpseLookBack", CORPSE_LOOK_BACK_DELAY);
    }
    else if((type == GameEntityType::craftedTrap) && isDoorType(static_cast<CraftedTrap*>(carried)->getTrapType()))
    {
        later(reactions, carrier, "DoorPlace", 0.4);
    }
    else if((type == GameEntityType::craftedTrap) || (type == GameEntityType::giftBoxEntity))
    {
        later(reactions, carrier, "TrapKnock", TRAP_KNOCK_DELAY);
    }
}

void WorkerReactions::noteHandled(CreatureReactions& reactions, Creature* creature)
{
    if(!isActive(reactions) || !isWorker(creature))
        return;

    std::map<std::string, WorkerState>::const_iterator it = sStates.find(creature->getName());
    if((it != sStates.end()) && (it->second.mGold > 0))
        later(reactions, creature, "GoldCloud", GOLD_CLOUD_HANDLED_DELAY);
}

void WorkerReactions::noteParticleEffect(CreatureReactions& reactions, Creature* creature, const std::string& script)
{
    if(!isActive(reactions) || !isWorker(creature))
        return;

    if(contains(script, "Haste"))
        later(reactions, creature, "WorkerHasty", HASTY_DELAY);
}

void WorkerReactions::showDigHit(CreatureReactions& reactions, Creature* worker)
{
    Tile* tile = worker->getPositionTile();
    if(tile == nullptr)
        return;

    // The work clip on a trap tile is the reload of the trap, not digging
    Building* building = tile->getCoveringBuilding();
    if((building != nullptr) && (building->getObjectType() == GameEntityType::trap))
    {
        show(reactions, worker, "TrapReload");
        return;
    }

    Player* localPlayer = reactions.mGameMap->getLocalPlayer();

    // The wall that is marked for digging is the one hit. Without a mark (the marks of the others are not known)
    // the first wall around is taken.
    Tile* target = nullptr;
    for(int dx = -1; dx <= 1; ++dx)
    {
        for(int dy = -1; dy <= 1; ++dy)
        {
            Tile* neighbour = reactions.mGameMap->getTile(tile->getX() + dx, tile->getY() + dy);
            if((neighbour == nullptr) || (neighbour->getFullness() <= 0.0))
                continue;

            TileType type = neighbour->getType();
            if((type != TileType::dirt) && (type != TileType::rock) && (type != TileType::gold) &&
               (type != TileType::gem))
            {
                continue;
            }

            if((localPlayer != nullptr) && neighbour->getMarkedForDigging(localPlayer))
            {
                target = neighbour;
                break;
            }

            if(target == nullptr)
                target = neighbour;
        }
    }

    if(target == nullptr)
        return;

    TileType type = target->getType();
    if(type == TileType::gold)
        show(reactions, worker, "DigHitGold");
    else if(type == TileType::gem)
        show(reactions, worker, "DigHitGem");
    else if(type == TileType::rock)
        show(reactions, worker, "DigHitRock");
    else
        show(reactions, worker, "DigHitDirt");
}

void WorkerReactions::showClaim(CreatureReactions& reactions, Creature* worker)
{
    Tile* tile = worker->getPositionTile();
    if(tile == nullptr)
        return;

    // Dancing on a tile of a room of an enemy: the room is being taken over. The tiles change owner
    // on the server all at once (one pool for the whole room that every dancer lowers) and the client gets the
    // new owner with the tiles, which ends the takeover for every worker of the room in the same moment
    // (tickWorker). The work reaction repeats for as long as the worker dances, that is while the pool sinks
    Seat* tileOwner = tile->getSeat();
    if(tile->getIsRoom() && (tileOwner != nullptr) && (worker->getSeat() != nullptr) &&
       !worker->getSeat()->isAlliedSeat(tileOwner))
    {
        WorkerState& state = getState(worker->getName());
        state.mTakeoverTile = tile;
        state.mTakeoverLast = reactions.mTime;
        state.mTakeoverChangedAt = -1.0;
        show(reactions, worker, "TakeoverWork");
        return;
    }

    bool enemyTile = false;
    bool wall = false;
    for(int dx = -1; dx <= 1; ++dx)
    {
        for(int dy = -1; dy <= 1; ++dy)
        {
            Tile* neighbour = reactions.mGameMap->getTile(tile->getX() + dx, tile->getY() + dy);
            if(neighbour == nullptr)
                continue;

            if(neighbour->getFullness() > 0.0)
            {
                wall = true;
                continue;
            }

            Seat* owner = neighbour->getSeat();
            if((owner != nullptr) && (worker->getSeat() != nullptr) && !worker->getSeat()->isAlliedSeat(owner))
                enemyTile = true;
        }
    }

    if(enemyTile)
        show(reactions, worker, "ClaimStompEnemy");
    else if(wall && tile->isClaimedForSeat(worker->getSeat()))
        show(reactions, worker, "ReinforceWork");
    else
        show(reactions, worker, "ClaimStomp");
}

void WorkerReactions::tickWorker(CreatureReactions& reactions, Creature* worker)
{
    double now = reactions.mTime;
    WorkerState& state = getState(worker->getName());
    GameEntity* carried = worker->getCarriedEntity();
    bool moving = worker->isMoving();
    bool isNear = reactions.isCreatureNearCamera(worker);

    // The gold on the body is kept up to date for every worker, it is cheap
    updateGoldBody(reactions, worker, (carried == nullptr) && !worker->isInContainment());

    if(!isNear)
        return;

    if(state.mClip == "Dig")
    {
        if(state.mDigSince < 0.0)
        {
            state.mDigSince = now;
            state.mNextHit = now + workerRandom(FIRST_HIT_MIN, FIRST_HIT_MAX);
        }
        state.mDigLast = now;

        if(now >= state.mNextHit)
        {
            state.mNextHit = now + workerRandom(DIG_HIT_MIN, DIG_HIT_MAX);
            showDigHit(reactions, worker);
        }

        if((now - state.mDigSince) >= EXHAUST_AFTER)
        {
            state.mDigSince = now;
            show(reactions, worker, "DigExhausted");
        }
    }
    else if((state.mDigSince >= 0.0) && ((now - state.mDigLast) > DIG_BREAK))
    {
        state.mDigSince = -1.0;
    }

    if((state.mClip == "Claim") && (now >= state.mNextClaim))
    {
        state.mNextClaim = now + workerRandom(CLAIM_MIN, CLAIM_MAX);
        showClaim(reactions, worker);
    }

    // The room the worker was taking over is its own now (every tile of it changed owner at once, so one
    // check of the danced tile covers the whole room). The triumph comes from the roomTakeover event of the
    // server (noteRoomTakeover), once per room. Only without that event (a server from before it) the worker
    // shows it by itself, once the tile owner changed and no event followed. Without a change of owner
    // the takeover is forgotten after a while (the worker was chased off or the room is guarded)
    if(state.mTakeoverTile != nullptr)
    {
        Seat* tileOwner = state.mTakeoverTile->getSeat();
        if((tileOwner != nullptr) && (worker->getSeat() != nullptr) && worker->getSeat()->isAlliedSeat(tileOwner))
        {
            if(state.mTakeoverChangedAt < 0.0)
                state.mTakeoverChangedAt = now;

            if((now - state.mTakeoverChangedAt) >= TAKEOVER_EVENT_WAIT)
            {
                state.mTakeoverTile = nullptr;
                state.mTakeoverChangedAt = -1.0;
                if(!sServerTellsTakeover)
                    show(reactions, worker, "TakeoverDone");
            }
        }
        else if((now - state.mTakeoverLast) > TAKEOVER_FORGET)
        {
            state.mTakeoverTile = nullptr;
            state.mTakeoverChangedAt = -1.0;
        }
    }

    // Walking with a load
    if((carried != nullptr) && moving && (now >= state.mNextGait))
    {
        state.mNextGait = now + GAIT_INTERVAL;
        show(reactions, worker, "WorkerHeavyGait");
    }

    // Standing without work
    if((state.mClip == "Idle") && !moving && (carried == nullptr) && !worker->isInContainment())
    {
        if(state.mIdleSince < 0.0)
        {
            state.mIdleSince = now;
        }
        else if((now - state.mIdleSince) >= IDLE_AFTER)
        {
            state.mIdleSince = now;
            show(reactions, worker, "WorkerIdle");
        }
    }
    else
    {
        state.mIdleSince = -1.0;
    }

    if(now < state.mNextDanger)
        return;

    state.mNextDanger = now + DANGER_INTERVAL + workerRandom(0.0, DANGER_JITTER);
    if(worker->isInContainment())
        return;

    Ogre::Vector3 position = worker->getPosition();
    for(Creature* other : reactions.mGameMap->getCreatures())
    {
        if((other == worker) || !other->getIsOnMap() || !other->isAlive())
            continue;

        Ogre::Vector3 difference = other->getPosition() - position;
        difference.z = 0.0f;
        double distance = difference.length();

        // An enemy fighter close by frightens the worker
        if((distance <= DANGER_RADIUS) && !isWorker(other) && !other->isKo() &&
           !other->getSeat()->isAlliedSeat(worker->getSeat()))
        {
            show(reactions, worker, "WorkerPanic");
            return;
        }

        // Two creatures that walk towards each other in a narrow passage: the worker with the lesser name steps aside
        if(moving && (distance <= YIELD_RADIUS) && other->isMoving() && (worker->getName() < other->getName()) &&
           CreatureReactions::areFacingEachOther(worker, other))
        {
            show(reactions, worker, "WorkerYield");
            return;
        }
    }
}

void WorkerReactions::tick(CreatureReactions& reactions)
{
    // Workers that are gone are forgotten
    for(std::map<std::string, WorkerState>::iterator it = sStates.begin(); it != sStates.end();)
    {
        Creature* creature = reactions.mGameMap->getCreature(it->first);
        if(creature == nullptr)
        {
            removeGoldBody(it->first);
            sStates.erase(it++);
        }
        else
        {
            ++it;
        }
    }

    for(Creature* creature : reactions.mGameMap->getCreatures())
    {
        if(!isWorker(creature) || !creature->getIsOnMap() || !creature->isAlive())
        {
            // A worker that is in the hand or dead shows no gold on its body
            if(isWorker(creature) && (sStates.find(creature->getName()) != sStates.end()))
                updateGoldBody(reactions, creature, false);

            continue;
        }

        tickWorker(reactions, creature);
    }
}

void WorkerReactions::updateGoldBody(CreatureReactions& reactions, Creature* worker, bool visible)
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if((renderManager == nullptr) || (reactions.mMode != CreatureReactions::Mode::full))
    {
        removeGoldBody(worker->getName());
        return;
    }

    std::map<std::string, WorkerState>::iterator itState = sStates.find(worker->getName());
    if(itState == sStates.end())
        return;

    WorkerState& state = itState->second;
    int32_t level = goldLevelOf(state.mGold, state.mMaxGold);
    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    std::string entityName = GOLD_BODY_PREFIX + worker->getName();

    if(level == 0)
    {
        removeGoldBody(worker->getName());
        return;
    }

    // A load whose worker model was replaced hangs nowhere any more and is built again
    if((state.mGoldLevel == level) && sceneManager->hasEntity(entityName)
        && sceneManager->getEntity(entityName)->isAttached())
    {
        sceneManager->getEntity(entityName)->setVisible(visible);
        return;
    }

    removeGoldBody(worker->getName());

    Ogre::SceneNode* parent = worker->getEntityNode();
    std::string workerEntityName = worker->getOgreNamePrefix() + worker->getName();
    if((parent == nullptr) || !sceneManager->hasEntity(workerEntityName))
        return;

    Ogre::Entity* workerEntity = sceneManager->getEntity(workerEntityName);
    // The gold on the back is the load bundle of LooseGoldMesh (the heap when the treasury detail leaves the sacks
    // out); the classic stack name only selects its fill level
    const std::string stackName = "GoldstackLv" + Helper::toString(level);
    std::string goldMesh = LooseGoldMesh::prepareLoad(sceneManager, stackName);
    if(goldMesh.empty())
        goldMesh = LooseGoldMesh::prepareHeap(sceneManager, stackName);
    std::string meshName = goldMesh + ".mesh";
    Ogre::Entity* goldEntity = sceneManager->createEntity(entityName, meshName);
    goldEntity->setCastShadows(false);
    goldEntity->setVisible(visible);

    // The gold rests on the back of the worker: as wide as part of the body, behind it and below its
    // shoulders, hanging on the hips so it follows the digging and walking body
    const Ogre::AxisAlignedBox workerBox = workerEntity->getMesh()->getBounds();
    Ogre::AxisAlignedBox goldBox = goldEntity->getBoundingBox();
    Ogre::Real workerWidth = std::max(workerBox.getMaximum().x - workerBox.getMinimum().x,
        workerBox.getMaximum().y - workerBox.getMinimum().y);
    Ogre::Real goldWidth = std::max(goldBox.getMaximum().x - goldBox.getMinimum().x,
        goldBox.getMaximum().y - goldBox.getMinimum().y);
    Ogre::Real scale = 1.0f;
    if(goldWidth > MIN_MODEL_WIDTH)
        scale = static_cast<Ogre::Real>(GOLD_BODY_WIDTH) * workerWidth / goldWidth;

    scale = std::min(std::max(scale, GOLD_BODY_SCALE_MIN), GOLD_BODY_SCALE_MAX);
    Ogre::Vector3 goldCenter = (goldBox.getMaximum() + goldBox.getMinimum()) * 0.5f;

    Ogre::Skeleton* skeleton = workerEntity->getSkeleton();
    if((skeleton != nullptr) && skeleton->hasBone(GOLD_BODY_BONE) && skeleton->hasBone(GOLD_BODY_SHOULDER_BONE))
    {
        Ogre::Vector3 bonePosition;
        Ogre::Vector3 shoulder;
        Ogre::Quaternion boneOrientation;
        Ogre::Quaternion shoulderOrientation;
        getBindPose(*skeleton->getBone(GOLD_BODY_BONE), bonePosition, boneOrientation);
        getBindPose(*skeleton->getBone(GOLD_BODY_SHOULDER_BONE), shoulder, shoulderOrientation);
        // Model space of the bind pose: the worker looks along -y, so its back is towards +y
        const Ogre::Vector3 origin(-goldCenter.x * scale, GOLD_BODY_BACK_SHARE * shoulder.z - goldBox.getMinimum().y * scale,
            GOLD_BODY_SHOULDER_SHARE * shoulder.z - goldBox.getMaximum().z * scale);
        const Ogre::Quaternion toBone = boneOrientation.Inverse();
        Ogre::TagPoint* tag = workerEntity->attachObjectToBone(GOLD_BODY_BONE, goldEntity, toBone,
            toBone * (origin - bonePosition));
        tag->setScale(scale, scale, scale);
        state.mGoldLevel = level;
        return;
    }

    const Ogre::Real top = workerBox.getMaximum().z * GOLD_BODY_TOP_SHARE;

    Ogre::SceneNode* node = parent->createChildSceneNode(entityName + "_node");
    node->attachObject(goldEntity);
    node->setScale(scale, scale, scale);
    node->setPosition(-goldCenter.x * scale, -goldCenter.y * scale, top - goldBox.getMinimum().z * scale);

    state.mGoldLevel = level;
}

void WorkerReactions::removeGoldBody(const std::string& workerName)
{
    std::map<std::string, WorkerState>::iterator itState = sStates.find(workerName);
    if(itState != sStates.end())
        itState->second.mGoldLevel = 0;

    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if(renderManager == nullptr)
        return;

    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    std::string entityName = GOLD_BODY_PREFIX + workerName;
    if(sceneManager->hasEntity(entityName))
    {
        Ogre::Entity* entity = sceneManager->getEntity(entityName);
        if(entity->getParentSceneNode() != nullptr)
            entity->detachFromParent();

        sceneManager->destroyEntity(entity);
    }

    std::string nodeName = entityName + "_node";
    if(sceneManager->hasSceneNode(nodeName))
        sceneManager->destroySceneNode(nodeName);
}

void WorkerReactions::removeAllGoldBodies()
{
    std::vector<std::string> names;
    for(std::map<std::string, WorkerState>::const_iterator it = sStates.begin(); it != sStates.end(); ++it)
        names.push_back(it->first);

    for(const std::string& name : names)
        removeGoldBody(name);
}

void WorkerReactions::update(CreatureReactions& reactions, double timeSinceLastFrame)
{
    if(!isActive(reactions))
    {
        WorkerExtras::update(reactions.mGameMap, timeSinceLastFrame, false);
        if(!sStates.empty() || !sLater.empty())
            stopAll(reactions);

        return;
    }

    // The carried prisoners struggle in the full mode only
    WorkerExtras::update(reactions.mGameMap, timeSinceLastFrame, reactions.mMode == CreatureReactions::Mode::full);

    for(std::vector<LaterReaction>::iterator it = sLater.begin(); it != sLater.end(); ++it)
        it->mDelay -= timeSinceLastFrame;

    processLater(reactions);

    sTickTimer += timeSinceLastFrame;
    if(sTickTimer >= TICK_INTERVAL)
    {
        sTickTimer = 0.0;
        tick(reactions);
    }

    double now = reactions.mTime;
    while(!sVeins.empty() && ((now - sVeins.front().mTime) > SOURCE_MEMORY))
        sVeins.erase(sVeins.begin());

    while(!sDeaths.empty() && ((now - sDeaths.front().mTime) > LOOT_MEMORY))
        sDeaths.erase(sDeaths.begin());

    // The cooldowns of the sounds that are over are forgotten
    for(std::map<std::string, double>::iterator it = sSoundCooldownEnd.begin(); it != sSoundCooldownEnd.end();)
    {
        if(it->second <= now)
            it = sSoundCooldownEnd.erase(it);
        else
            ++it;
    }
}

void WorkerReactions::stopAll(CreatureReactions& reactions)
{
    WorkerExtras::stopAll(reactions.mGameMap);
    removeAllGoldBodies();
    sStates.clear();
    sLater.clear();
    sVeins.clear();
    sDeaths.clear();
    sTickTimer = 0.0;
    sServerTellsTakeover = false;
    sSoundCooldownEnd.clear();
}
