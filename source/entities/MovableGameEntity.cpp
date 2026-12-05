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

#include "entities/MovableGameEntity.h"

#include "entities/GameEntityType.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "gamemap/RoomObjectNavigation.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "render/CreatureReactions.h"
#include "render/RenderManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "ODApplication.h"
#include "utils/ConfigManager.h"

#include <OgreAnimationState.h>
#include <algorithm>
#include <cmath>

//! Playback speed factor of the combat attack animation, so that strikes look quick.
const double COMBAT_ATTACK_SPEED_FACTOR = 1.35;
//! Playback speed factor of the die animation.
const double DIE_ANIMATION_SPEED_FACTOR = 1.15;

//! \brief Initializes movement and client-side animation request tracking.
MovableGameEntity::MovableGameEntity(GameMap* gameMap) :
    GameEntity(gameMap),
    mAnimationState(nullptr),
    mDestinationAnimationState(EntityAnimation::idle_anim),
    mDestinationAnimationLoop(false),
    mDestinationPlayIdleWhenAnimationEnds(false),
    mDestinationAnimationDirection(Ogre::Vector3::ZERO),
    mWalkDirection(Ogre::Vector3::ZERO),
    mAnimationTime(0.0),
    mClipSeconds(0.0),
    mTimedClipSeconds(0.0),
    mPendingTimedClipSeconds(0.0),
    mBlowStartDelay(0.0),
    mAnimationSequence(0)
{
}

bool MovableGameEntity::isMoving()
{
    return !mWalkQueue.empty();
}

void MovableGameEntity::tileToVector3(const std::list<Tile*>& tiles, std::vector<Ogre::Vector3>& path,
    bool skipFirst, Ogre::Real z)
{
    for(Tile* tile : tiles)
    {
        if(skipFirst)
        {
            skipFirst = false;
            continue;
        }

        Ogre::Vector3 dest(static_cast<Ogre::Real>(tile->getX()), static_cast<Ogre::Real>(tile->getY()), z);
        path.push_back(dest);
    }
}

void MovableGameEntity::tileToVector2(const std::list<Tile*>& tiles, std::vector<Ogre::Vector2>& path,
    bool skipFirst, Ogre::Real z)
{
    for(Tile* tile : tiles)
    {
        if(skipFirst)
        {
            skipFirst = false;
            continue;
        }

        Ogre::Vector2 dest(static_cast<Ogre::Real>(tile->getX()), static_cast<Ogre::Real>(tile->getY()));
        path.push_back(dest);
    }
}



//! \brief Assigns server-approved walk points and preserves exact working endpoints and shared client movement.
void MovableGameEntity::setWalkPath(const std::string& walkAnim, const std::string& endAnim, bool loopEndAnim,
                                    bool playIdleWhenAnimationEnds, const std::vector<Ogre::Vector2>& path, bool walkDistortion,
                                    bool pathAlreadyRefined)
{
    std::vector<Ogre::Vector2> walkPath = path;
    const bool spaceDestination = walkDistortion && !pathAlreadyRefined && getIsOnServerMap() &&
        getObjectType() == GameEntityType::creature;
    if(pathAlreadyRefined)
        walkDistortion = false;
    if(!pathAlreadyRefined && getIsOnServerMap() && getObjectType() == GameEntityType::creature &&
        RoomObjectNavigation::refine(static_cast<Creature&>(*this), walkPath))
        walkDistortion = false;
    if(spaceDestination)
    {
        RoomObjectNavigation::separate(static_cast<Creature&>(*this), walkPath);
        walkDistortion = false;
    }
    // The jitter of the client moves each coordinate of a walk point by up to 0.3, which carries the body of a wide
    // creature into the walls next to its path; such a path is walked as it is (decision 727)
    if(walkDistortion && getIsOnServerMap() && getObjectType() == GameEntityType::creature &&
        RoomObjectNavigation::walkDistortionReachesWall(static_cast<Creature&>(*this), walkPath))
        walkDistortion = false;
    mWalkQueue.clear();
    // We set the animation after clearing mWalkQueue and before filling it to be
    // sure it is empty when we set it
    if(!walkPath.empty())
        setAnimationState(walkAnim);

    for(const Ogre::Vector2& dest : walkPath)
        mWalkQueue.push_back(Ogre::Vector2(dest.x,dest.y));

    if(walkPath.empty())
    {
        setAnimationState(endAnim, loopEndAnim, Ogre::Vector3::ZERO, playIdleWhenAnimationEnds);
    }
    else
    {
        // We save the wanted animation
        mDestinationAnimationState = endAnim;
        mDestinationAnimationLoop = loopEndAnim;
        mDestinationPlayIdleWhenAnimationEnds = playIdleWhenAnimationEnds;
    }

    if(!getIsOnServerMap())
        return;

    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        const std::string& name = getName();
        uint32_t nbDest = mWalkQueue.size();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::animatedObjectSetWalkPath, seat->getPlayer());
        serverNotification->mPacket << walkDistortion << name << walkAnim << endAnim << loopEndAnim << playIdleWhenAnimationEnds << nbDest;
        for(const Ogre::Vector2& v : mWalkQueue)
            serverNotification->mPacket << v;

        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void MovableGameEntity::clearDestinations(const std::string& animation, bool loopAnim, bool playIdleWhenAnimationEnds)
{
    mWalkQueue.clear();
    stopWalking();

    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        const std::string& name = getName();
        const std::string emptyString;
        uint32_t nbDest = 0;
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::animatedObjectSetWalkPath, seat->getPlayer());
        serverNotification->mPacket << true << name << emptyString << animation
            << loopAnim << playIdleWhenAnimationEnds << nbDest;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Activates the queued end animation without turning it into a new visual request.
void MovableGameEntity::stopWalking()
{
    // Set the animation state of this object to the state that was set for it to enter into after it reaches it's destination.
    if(mDestinationAnimationState.empty())
        return;

    if(mDestinationAnimationDirection == Ogre::Vector3::ZERO)
        mDestinationAnimationDirection = mWalkDirection;

    const uint64_t animationSequence = mAnimationSequence;
    setAnimationState(mDestinationAnimationState, mDestinationAnimationLoop, mDestinationAnimationDirection, mDestinationPlayIdleWhenAnimationEnds);
    mAnimationSequence = animationSequence;

    // We reset the destination state
    mDestinationAnimationState.clear();
    mDestinationAnimationLoop = false;
    mDestinationAnimationDirection = Ogre::Vector3::ZERO;
}

void MovableGameEntity::setWalkDirection(const Ogre::Vector3& direction)
{
    mWalkDirection = direction;
    if(getIsOnServerMap())
        return;

    RenderManager::getSingleton().rrOrientEntityToward(this, direction);
}

//! \brief Records a distinct visual request before starting or queuing its animation.
void MovableGameEntity::setAnimationState(const std::string& state, bool loop, const Ogre::Vector3& direction, bool playIdleWhenAnimationEnds)
{
    // Ignore the command if the command is exactly the same and looped. Otherwise, we accept
    // the command because it may be a trap/building object that is triggered several times
    if (state.compare(mPrevAnimationState) == 0 &&
        loop &&
        mPrevAnimationStateLoop &&
        (direction == Ogre::Vector3::ZERO || direction == mWalkDirection))
    {
        return;
    }

    ++mAnimationSequence;

    // A playing time chosen at run time (setTimedAnimationState) holds for its clip until another clip is requested, so
    // the clip a client keeps for the end of a walk plays with it too. The clip time is looked up again in update.
    if(mPendingTimedClipSeconds > 0.0)
    {
        mTimedClip = state;
        mTimedClipSeconds = mPendingTimedClipSeconds;
    }
    else if(state != mTimedClip)
    {
        mTimedClip.clear();
        mTimedClipSeconds = 0.0;
    }
    mPendingTimedClipSeconds = 0.0;
    mClipSecondsFor.clear();

    // On server side, we update the entity
    if(getIsOnServerMap())
    {
        mAnimationTime = 0;
        mPrevAnimationState = state;
        mPrevAnimationStateLoop = loop;

        if(direction != Ogre::Vector3::ZERO)
            setWalkDirection(direction);

        fireObjectAnimationState(state, loop, direction, playIdleWhenAnimationEnds,
            (state == mTimedClip) ? mTimedClipSeconds : 0.0);
        return;
    }

    mDestinationPlayIdleWhenAnimationEnds = playIdleWhenAnimationEnds;
    // On client side, if the entity has reached its destination, we change the animation. Otherwise, we save
    // the wanted animation that will be set when it has arrived by stopWalking
    if(!mWalkQueue.empty())
    {
        mDestinationAnimationState = state;
        mDestinationAnimationLoop = loop;
        mDestinationAnimationDirection = direction;
        return;
    }

    mAnimationTime = 0;
    mPrevAnimationState = state;
    mPrevAnimationStateLoop = loop;
    // A strike clip that still waits for the turn is replaced by this state
    mBlowStartDelay = 0.0;
    Ogre::Real blowDelay = 0.0f;

    if(direction != Ogre::Vector3::ZERO)
    {
        // Before a blow the creature turns to its target in a short smooth movement instead of snapping round
        const bool blow = (state == EntityAnimation::combat_attack_anim) || (state == EntityAnimation::ranged_attack_anim) ||
            (state == EntityAnimation::attack_anim);
        if(blow && getObjectType() == GameEntityType::creature)
        {
            mWalkDirection = direction;
            blowDelay = RenderManager::getSingleton().rrOrientEntityTowardSmoothly(this, direction);
        }
        else
            setWalkDirection(direction);
    }

    // When the server announced the turn to the target, the strike clip starts when the turn is done
    // (see update); the clip played so far goes on until then
    if(blowDelay > 0.0f)
    {
        mBlowStartDelay = blowDelay;
        return;
    }

    startAnimationClip();
}

void MovableGameEntity::startAnimationClip()
{
    // A creature that already lies in its death pose (knocked out, or dead and moved) dies where it lies: the death
    // clip does not start again, so the body does not stand up and fall once more, and the death touches do not repeat
    if((mPrevAnimationState == EntityAnimation::die_anim) && (getObjectType() == GameEntityType::creature) &&
       RenderManager::getSingleton().rrIsCreatureDown(static_cast<Creature*>(this)))
        return;

    // A dead body that a worker pulls keeps the lying pose it already has (the last frame of its death clip, the lying
    // fallback pose, the decay clip). The Dragged clip is made for a living, hurt creature that is pulled by the legs: on a
    // body it stood up half way and floated along above the ground (decision 710)
    if((mPrevAnimationState == EntityAnimation::dragged_anim) && (getObjectType() == GameEntityType::creature) &&
       !static_cast<Creature*>(this)->isAlive() && RenderManager::getSingleton().rrIsCreatureDown(static_cast<Creature*>(this)))
        return;

    RenderManager::getSingleton().rrSetObjectAnimationState(this, mPrevAnimationState, mPrevAnimationStateLoop);
    if(!getIsOnServerMap())
        onClientClipStarted();

    // The reactions of the creatures (cheering winners) look at what the creatures do
    if(CreatureReactions::getSingletonPtr() != nullptr)
        CreatureReactions::getSingleton().noteAnimation(this, mPrevAnimationState);
}

//! \brief Checks the actual strike phase instead of estimating it from a different animation's length.
bool MovableGameEntity::hasReachedAnimationContact(double share) const
{
    if(!mWalkQueue.empty() && ((mDestinationAnimationState == EntityAnimation::combat_attack_anim) ||
       (mDestinationAnimationState.find("Attack") == 0)))
        return false;
    if(mBlowStartDelay > 0.0)
        return false;

    if((mAnimationState == nullptr) ||
       ((mPrevAnimationState != EntityAnimation::combat_attack_anim) &&
        (mPrevAnimationState.find("Attack") != 0)))
        return true;

    return mAnimationState->hasEnded() ||
        (mAnimationState->getTimePosition() >= mAnimationState->getLength() * share);
}

namespace
{
//! \brief Observes only actual server walk segments, including intermediate waypoints in a long frame.
void recordScriptWalk(MovableGameEntity& entity, const Ogre::Vector2& from, const Ogre::Vector2& to)
{
    if(!entity.getIsOnServerMap() || entity.getObjectType() != GameEntityType::creature || !entity.getIsOnMap())
        return;
    Creature& creature = static_cast<Creature&>(entity);
    LevelScript& script = entity.getGameMap()->getLevelScript();
    if(!creature.isAlive() || !script.hasCrossingObservers())
        return;
    int32_t x = Helper::round(from.x);
    int32_t y = Helper::round(from.y);
    if(x == Helper::round(to.x) && y == Helper::round(to.y))
        return;
    const Ogre::Vector2 delta = to - from;
    const int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::abs(delta.x), std::abs(delta.y)) * 4.0)));
    for(int index = 1; index <= steps; ++index)
    {
        const Ogre::Vector2 point = from + delta * (static_cast<Ogre::Real>(index) / steps);
        const int32_t nextX = Helper::round(point.x);
        const int32_t nextY = Helper::round(point.y);
        script.observeCrossingStep(entity.getName(), creature.getSeat()->getId(), x, y, nextX, nextY);
        x = nextX;
        y = nextY;
    }
}
}

//! \brief Requests a clip whose whole length takes clipSeconds game seconds on screen (0: the normal or configured rate).
void MovableGameEntity::setTimedAnimationState(const std::string& state, double clipSeconds, bool loop,
    const Ogre::Vector3& direction, bool playIdleWhenAnimationEnds)
{
    mPendingTimedClipSeconds = std::max(0.0, clipSeconds);
    setAnimationState(state, loop, direction, playIdleWhenAnimationEnds);
    // A request that was ignored (the same looped clip) does not hand its time to a later one
    mPendingTimedClipSeconds = 0.0;
}

//! \brief Looks up the playing time that the room configuration key ClipSeconds<Clip> gives a clip.
double MovableGameEntity::getClipSeconds(const std::string& clip) const
{
    const std::string clipKey = "ClipSeconds" + clip;
    return ConfigManager::getSingleton().hasRoomConfig(clipKey) ?
        ConfigManager::getSingleton().getRoomConfigDouble(clipKey) : 0.0;
}

//! \brief Advances movement, clips and deferred strikes using the same game-time scale.
//! Observes actual crossing steps without changing movement.
void MovableGameEntity::update(Ogre::Real timeSinceLastFrame)
{
    // On the server, the elapsed time already is game time. On the clients, the game speed setting
    // changes how fast the game time runs compared to the real time
    const double gameSpeedFactor = getIsOnServerMap() ? 1.0 : getGameMap()->getGameSpeedFactor();

    // The strike clip that waited for the turn to the target starts now (clients only; the damage was never
    // tied to it)
    if(mBlowStartDelay > 0.0)
    {
        mBlowStartDelay -= static_cast<double>(timeSinceLastFrame) * gameSpeedFactor;
        if(mBlowStartDelay <= 0.0)
        {
            mBlowStartDelay = 0.0;
            if(mWalkQueue.empty())
                startAnimationClip();
        }
    }

    // Advance the animation
    double addedTime = static_cast<Ogre::Real>(ODApplication::turnsPerSecond
         * static_cast<double>(timeSinceLastFrame) * gameSpeedFactor
         * getAnimationSpeedFactor());
    if(mPrevAnimationState == EntityAnimation::combat_attack_anim)
        addedTime *= COMBAT_ATTACK_SPEED_FACTOR;
    else if(mPrevAnimationState == EntityAnimation::die_anim)
    {
        // Undead death clips use their configured duration independently of creature speed.
        if(getObjectType() == GameEntityType::creature &&
           static_cast<Creature*>(this)->getDefinition()->isUndead())
            addedTime = static_cast<double>(timeSinceLastFrame) * gameSpeedFactor;
        else
            addedTime *= DIE_ANIMATION_SPEED_FACTOR;
    }
    // Clips that the plans give in seconds play for exactly that time: the whole clip takes ClipSeconds<Clip> game
    // seconds, whatever the creature speed and the turn length. The clip files are authored with the plan length, the
    // server (which has no clip) counts with that and a client takes the length of the clip it really shows.
    if(mClipSecondsFor != mPrevAnimationState)
    {
        mClipSecondsFor = mPrevAnimationState;
        // A playing time chosen at run time (a slap of the slap duel) wins over the configured one
        mClipSeconds = ((mTimedClipSeconds > 0.0) && (mTimedClip == mPrevAnimationState)) ?
            mTimedClipSeconds : getClipSeconds(mPrevAnimationState);
    }
    if(mClipSeconds > 0.0)
    {
        double clipLength = mClipSeconds;
        bool timed = true;
        if(!getIsOnServerMap() && (getAnimationState() != nullptr))
        {
            // A fallback clip that stands in for a missing one keeps the normal rate
            timed = (getAnimationState()->getAnimationName() == mPrevAnimationState) &&
                (getAnimationState()->getLength() > 0.0);
            if(timed)
                clipLength = static_cast<double>(getAnimationState()->getLength());
        }
        if(timed)
            addedTime = clipLength / mClipSeconds * static_cast<double>(timeSinceLastFrame) * gameSpeedFactor;
    }
    mAnimationTime += addedTime;
    // A dead creature lies still: only its death clip and its slow decay clip run, no other clip moves a body
    bool deadBodyHolds = false;
    if(!getIsOnServerMap() && (getAnimationState() != nullptr) && (getObjectType() == GameEntityType::creature) &&
       !static_cast<Creature*>(this)->isAlive())
    {
        const std::string& shownClip = getAnimationState()->getAnimationName();
        deadBodyHolds = (shownClip != EntityAnimation::die_anim) && (shownClip != "CorpseDecay");
    }
    if (!deadBodyHolds && !getIsOnServerMap() && getAnimationState() != nullptr &&
        mPrevAnimationState != EntityAnimation::getup_anim &&
        mPrevAnimationState != EntityAnimation::eat_chicken_anim &&
        !((getObjectType() == GameEntityType::creature) &&
          RenderManager::getSingleton().rrIsCreatureSleeping(static_cast<Creature*>(this))))
    {
        // An archer runs its draw clip itself (the draw cycle of BowStringVisuals)
        if(advanceClientClip(addedTime, static_cast<double>(timeSinceLastFrame) * gameSpeedFactor))
            updateClientPose(static_cast<double>(timeSinceLastFrame));
        // If the animation has stopped we set it to idle if we have to
        else if(mDestinationPlayIdleWhenAnimationEnds && getAnimationState()->hasEnded())
            RenderManager::getSingleton().rrSetObjectAnimationState(this, EntityAnimation::idle_anim, true);
        else
        {
            double shownTime = addedTime;
            updateClientPose(static_cast<double>(timeSinceLastFrame));
            if(mPrevAnimationState == EntityAnimation::walk_anim || mPrevAnimationState == EntityAnimation::idle_anim ||
               mPrevAnimationState == EntityAnimation::drag_anim)
                shownTime *= getClientPoseSpeedFactor();
            getAnimationState()->addTime(static_cast<Ogre::Real>(shownTime));
        }
    }

    if (mWalkQueue.empty())
        return;

    // Move the entity

    // Note: When the client and the server are using different frame rates, the entities walk at different speeds
    // If this happens to become a problem, resyncing mechanisms will be needed.
    double moveDist = ODApplication::turnsPerSecond
                      * getMoveSpeed()
                      * timeSinceLastFrame * gameSpeedFactor;
    Ogre::Vector3 newPosition3f = getPosition();    
    Ogre::Vector2 newPosition = Ogre::Vector2(newPosition3f.x,newPosition3f.y);
    Ogre::Vector2 nextDest = mWalkQueue.front();
    Ogre::Vector2 walkDirection = nextDest - newPosition;
    walkDirection.normalise();

    // The worker that pulls a hurt creature walks backwards and the creature that is pulled lies with its
    // head to the rear: both look against the way they move (server and clients, by the clip they play)
    const Ogre::Real facing = ((mPrevAnimationState == EntityAnimation::drag_anim) ||
        (mPrevAnimationState == EntityAnimation::dragged_anim)) ? -1.0f : 1.0f;

    while(moveDist > 0.0)
    {
        const Ogre::Vector2 stepStart = newPosition;
        Ogre::Real distToNextDest = newPosition.distance(nextDest);
        if(distToNextDest > moveDist)
        {
            newPosition = newPosition + walkDirection * static_cast<Ogre::Real>(moveDist);
            recordScriptWalk(*this, stepStart, newPosition);
            break;
        }
        else
        {
            // We have reached the destination. We go to the next if available
            newPosition = nextDest;
            recordScriptWalk(*this, stepStart, newPosition);
            moveDist -= distToNextDest;
            mWalkQueue.pop_front();
            if(mWalkQueue.empty())
            {
                // Apply travel facing before the queued end animation can turn
                // toward its target; do not overwrite that facing afterwards.
                setWalkDirection(Ogre::Vector3(walkDirection.x * facing,walkDirection.y * facing,0));
                stopWalking();
                break;
            }

            nextDest = mWalkQueue.front();
            walkDirection = nextDest - newPosition;
            walkDirection.normalise();
        }
    }

    if(!mWalkQueue.empty())
        setWalkDirection(Ogre::Vector3(walkDirection.x * facing,walkDirection.y * facing,0));
    setPosition(Ogre::Vector3(newPosition.x,newPosition.y,newPosition3f.z));
}

void MovableGameEntity::setPosition(const Ogre::Vector3& v,GameMap *gameMap)
{
    if(gameMap == nullptr)
        gameMap = getGameMap();
    
    Tile* oldTile = nullptr;
    if(getIsOnMap())
    {
        oldTile = getPositionTile(gameMap);
        OD_ASSERT_TRUE_MSG(oldTile != nullptr, "entityName=" + getName() + ", oldPos=" + Helper::toString(getPosition()));
    }
    int newX = Helper::round(v.x);
    int newY = Helper::round(v.y);
    Tile* newTile = gameMap->getTile(newX,newY) ;
    if(newTile == nullptr)        
    {
        OD_LOG_ERR("entityName=" + getName() + ", newPos=" + Helper::toString(v));
        return;
    }

    if((oldTile != newTile) && (oldTile != nullptr))
        removeEntityFromPositionTile(gameMap);

    mPosition = v;

    if(oldTile != newTile)
        addEntityToPositionTile(gameMap);
    
    if(!getIsOnServerMap())
        RenderManager::getSingleton().rrMoveEntity(this, mPosition);


}

void MovableGameEntity::fireObjectAnimationState(const std::string& state, bool loop, const Ogre::Vector3& direction, bool playIdleWhenAnimationEnds,
    double clipSeconds)
{
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::setObjectAnimationState, seat->getPlayer());
        const std::string& name = getName();
        serverNotification->mPacket << name << state << loop << playIdleWhenAnimationEnds;
        if(direction != Ogre::Vector3::ZERO)
            serverNotification->mPacket << true << direction;
        else if(mWalkDirection != Ogre::Vector3::ZERO)
            serverNotification->mPacket << true << mWalkDirection;
        else
            serverNotification->mPacket << false;
        // The playing time of the whole clip in game seconds, 0 for the normal or configured rate
        serverNotification->mPacket << clipSeconds;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void MovableGameEntity::exportToStream(std::ostream& os) const
{
    GameEntity::exportToStream(os);
    // Note : When we will implement game save, we should consider saving informations
    // about animation (like exportToPacket does)
}

bool MovableGameEntity::importFromStream(std::istream& is)
{
    return GameEntity::importFromStream(is);
    // Note : When we will implement game save, we should consider saving informations
    // about animation (like importFromPacket does)
}

std::string MovableGameEntity::getMovableGameEntityStreamFormat()
{
    return GameEntity::getGameEntityStreamFormat();
}

void MovableGameEntity::setAnimationTime(double time)
{
    mAnimationTime = std::max(0.0, time);
}

double MovableGameEntity::getAnimationTime() const
{
    return mAnimationTime;
}

void MovableGameEntity::exportToPacket(ODPacket& os, const Seat* seat) const
{
    GameEntity::exportToPacket(os, seat);
    os << mPrevAnimationState;
    os << mPrevAnimationStateLoop;
    os << mWalkDirection;
    os << mAnimationTime;

    int32_t nbDestinations = mWalkQueue.size();
    os << nbDestinations;
    for(const Ogre::Vector2& dest : mWalkQueue)
    {
        os << dest;
    }
}

void MovableGameEntity::importFromPacket(ODPacket& is)
{
    GameEntity::importFromPacket(is);
    OD_ASSERT_TRUE(is >> mPrevAnimationState);
    OD_ASSERT_TRUE(is >> mPrevAnimationStateLoop);
    OD_ASSERT_TRUE(is >> mWalkDirection);
    OD_ASSERT_TRUE(is >> mAnimationTime);

    int32_t nbDestinations;
    OD_ASSERT_TRUE(is >> nbDestinations);
    mWalkQueue.clear();
    for(int32_t i = 0; i < nbDestinations; ++i)
    {
        Ogre::Vector2 dest;
        OD_ASSERT_TRUE(is >> dest);
        mWalkQueue.push_back(dest);
    }
}

void MovableGameEntity::restoreEntityState()
{
    GameEntity::restoreEntityState();
    if(!mPrevAnimationState.empty())
    {
        // The corpse fallback tilts the node; restore its heading before that tilt.
        if(mPrevAnimationState == EntityAnimation::rot_anim && mWalkDirection != Ogre::Vector3::ZERO)
            RenderManager::getSingleton().rrOrientEntityToward(this, mWalkDirection);
        RenderManager::getSingleton().rrSetObjectAnimationState(this, mPrevAnimationState, mPrevAnimationStateLoop);

        if(mPrevAnimationState != EntityAnimation::rot_anim && mWalkDirection != Ogre::Vector3::ZERO)
            RenderManager::getSingleton().rrOrientEntityToward(this, mWalkDirection);

        // If the mesh has no skeleton, getAnimationState() could return null
        if(getAnimationState() != nullptr)
            getAnimationState()->addTime(mAnimationTime);
    }
}

void MovableGameEntity::correctDropPosition(Ogre::Vector3& position)
{
    const double offset = 0.3;
    if(position.x > 0)
        position.x += Random::Double(-offset, offset);

    if(position.y > 0)
        position.y += Random::Double(-offset, offset);

    if(position.z > 0)
        position.z += Random::Double(-offset, offset);
}
