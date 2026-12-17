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

#include "entities/MissileJavelin.h"

#include "entities/Creature.h"
#include "entities/Tile.h"
#include "gamemap/GameMap.h"
#include "network/ODPacket.h"
#include "render/RenderManager.h"
#include "utils/LogManager.h"
#include "ODApplication.h"

#include <OgreAnimationState.h>

#include <algorithm>
#include <cmath>
#include <iostream>

const double MissileJavelin::MIN_FLIGHT_TURNS = 0.15;
const double MissileJavelin::FLIGHT_HEIGHT = 0.3;
const std::string MissileJavelin::HAND_BONE = "Weapon_R";

std::map<std::string, MissileJavelin*> MissileJavelin::sHandHolders;

MissileJavelin::MissileJavelin(GameMap* gameMap, Seat* seat, const std::string& senderName, const std::string& meshName,
        const std::string& particleScript, const Ogre::Vector3& direction, double speed, double physicalDamage,
        double magicalDamage, double elementDamage, GameEntity* entityTarget, bool damageAllies, bool koEnemyCreature,
        bool notifyPlayerIfHit, const std::string& handMaterial, double gripShare, double releaseShare,
        uint32_t holdTurns) :
    MissileOneHit(gameMap, seat, senderName, meshName, particleScript, direction, speed, physicalDamage,
        magicalDamage, elementDamage, entityTarget, damageAllies, koEnemyCreature, notifyPlayerIfHit),
    mThrowerName(senderName),
    mHandMaterial(handMaterial),
    mGripShare(gripShare),
    mReleaseShare(releaseShare),
    mHoldTurns(holdTurns),
    mAimed(false),
    mFlightTargetName(entityTarget == nullptr ? std::string() : entityTarget->getName()),
    mThrowPhase(ThrowPhase::windUp),
    mThrowSeconds(0.0),
    mReleaseSeconds(0.0),
    mFlightSeconds(0.0),
    mClipStarted(false),
    mLastClipShare(-1.0),
    mHandShown(true),
    mReleasePosition(Ogre::Vector3::ZERO),
    mLandingPosition(Ogre::Vector3::ZERO)
{
}

MissileJavelin::MissileJavelin(GameMap* gameMap) :
    MissileOneHit(gameMap),
    mGripShare(0.0),
    mReleaseShare(0.0),
    mHoldTurns(0),
    mAimed(false),
    mThrowPhase(ThrowPhase::windUp),
    mThrowSeconds(0.0),
    mReleaseSeconds(0.0),
    mFlightSeconds(0.0),
    mClipStarted(false),
    mLastClipShare(-1.0),
    mHandShown(true),
    mReleasePosition(Ogre::Vector3::ZERO),
    mLandingPosition(Ogre::Vector3::ZERO)
{
}

//! \brief Only forgets the hand: the model of the thrower may already be gone when the javelin is deleted.
MissileJavelin::~MissileJavelin()
{
    std::map<std::string, MissileJavelin*>::iterator it = sHandHolders.find(mThrowerName);
    if((it != sHandHolders.end()) && (it->second == this))
        sHandHolders.erase(it);
}

//! \brief The hand shows its javelin while the thrower plays no attack clip, and in the attack clip of this throw
//! from the grip to the release; before the grip and after the release the hand is empty.
bool MissileJavelin::handShownAt(double clipShare, bool clipStarted, double gripShare, double releaseShare)
{
    if(clipShare < 0.0)
        return true;
    if(!clipStarted)
        return false;
    return (clipShare >= gripShare) && (clipShare < releaseShare);
}

//! \brief At the release of the attack clip of this throw, at the latest MIN_FLIGHT_TURNS before the hold ends.
bool MissileJavelin::releasedAt(double clipShare, bool clipStarted, double releaseShare, double seconds,
        double holdTurns, double turnSeconds)
{
    if(clipStarted && (clipShare >= releaseShare))
        return true;
    const double latestRelease = std::max(0.0, holdTurns - MIN_FLIGHT_TURNS) * turnSeconds;
    return seconds >= latestRelease;
}

//! \brief The server moves the javelin speed tiles in each turn after the hold and hurts in the turn it reaches the
//! target: a target within speed tiles is hit when the hold ends.
double MissileJavelin::flightSeconds(double releaseSeconds, double holdTurns, double distance, double speed,
        double turnSeconds)
{
    double movingTurns = 0.0;
    if((speed > 0.0) && (distance > 0.0))
        movingTurns = std::floor(distance / speed);
    const double hitSeconds = (holdTurns + movingTurns) * turnSeconds;
    return std::max(MIN_FLIGHT_TURNS * turnSeconds, hitSeconds - releaseSeconds);
}

void MissileJavelin::doUpkeep()
{
    if(!getIsOnMap())
        return;

    if(mHoldTurns > 0)
    {
        // The javelin is still in the hand: a thrower that fell or left the map throws nothing
        Creature* thrower = getGameMap()->getCreature(mThrowerName);
        if((thrower == nullptr) || !thrower->isAlive() || !thrower->getIsOnMap())
        {
            stopMissile();
            removeFromGameMap();
            deleteYourself();
            return;
        }
        --mHoldTurns;
        return;
    }

    if(!mAimed)
    {
        mAimed = true;
        // The thrower lets the javelin go where it stands now and aims at the target where it stands now
        Creature* thrower = getGameMap()->getCreature(mThrowerName);
        Ogre::Vector3 start = getPosition();
        if(thrower != nullptr)
        {
            start = thrower->getPosition();
            start.z = static_cast<Ogre::Real>(FLIGHT_HEIGHT);
            setPosition(start);
        }
        GameEntity* target = getEntityTarget();
        if(target != nullptr)
        {
            Ogre::Vector3 direction = target->getPosition() - start;
            direction.z = 0.0f;
            if(direction.squaredLength() > 0.0f)
            {
                direction.normalise();
                setDirection(direction);
            }
        }
    }

    MissileOneHit::doUpkeep();
}

void MissileJavelin::update(Ogre::Real timeSinceLastFrame)
{
    // The server moves the javelin along its path like every missile; the clients show the throw on their own
    if(getIsOnServerMap())
    {
        MissileOneHit::update(timeSinceLastFrame);
        return;
    }

    mThrowSeconds += static_cast<double>(timeSinceLastFrame) * getGameMap()->getGameSpeedFactor();
    const double turnSeconds = 1.0 / ODApplication::turnsPerSecond;
    const double clipShare = throwerClipShare();

    if(mThrowPhase == ThrowPhase::windUp)
    {
        // The attack clip of this throw has begun once it is seen before its release
        if((clipShare >= 0.0) && (clipShare < mReleaseShare))
            mClipStarted = true;
        showHand(handShownAt(clipShare, mClipStarted, mGripShare, mReleaseShare));
        if(!releasedAt(clipShare, mClipStarted, mReleaseShare, mThrowSeconds, static_cast<double>(mHoldTurns),
            turnSeconds))
        {
            return;
        }
        mReleaseSeconds = mThrowSeconds;
        release();
    }
    else if(sHandHolders.count(mThrowerName) != 0)
    {
        // After the release the hand stays empty until the attack clip is over or starts again
        if((clipShare < 0.0) || (clipShare < mLastClipShare))
            returnHand();
    }
    mLastClipShare = clipShare;

    if(mThrowPhase != ThrowPhase::flight)
        return;

    const double fraction = (mFlightSeconds > 0.0) ? ((mThrowSeconds - mReleaseSeconds) / mFlightSeconds) : 1.0;
    if(fraction >= 1.0)
    {
        land();
        return;
    }
    const Ogre::Vector3 position = mReleasePosition +
        ((mLandingPosition - mReleasePosition) * static_cast<Ogre::Real>(std::max(0.0, fraction)));
    setPosition(position);
}

//! \brief Reads the time position of the clip the thrower shows; only a clip whose name starts with "Attack" counts.
double MissileJavelin::throwerClipShare() const
{
    Creature* thrower = getGameMap()->getCreature(mThrowerName);
    if(thrower == nullptr)
        return -1.0;

    const Ogre::AnimationState* animState = thrower->getAnimationState();
    if((animState == nullptr) || (animState->getAnimationName().compare(0, 6, "Attack") != 0) ||
       (animState->getLength() <= 0.0f))
        return -1.0;

    const double share = static_cast<double>(animState->getTimePosition()) / static_cast<double>(animState->getLength());
    return std::max(0.0, std::min(1.0, share));
}

//! \brief Changes the model only when this javelin holds the hand and the state changes.
void MissileJavelin::showHand(bool shown)
{
    if(mHandMaterial.empty() || (shown == mHandShown))
        return;

    std::map<std::string, MissileJavelin*>::iterator it = sHandHolders.find(mThrowerName);
    if((it == sHandHolders.end()) || (it->second != this))
        return;

    Creature* thrower = getGameMap()->getCreature(mThrowerName);
    if(thrower == nullptr)
        return;

    mHandShown = shown;
    RenderManager::getSingleton().rrSetCreatureSubMeshVisible(*thrower, mHandMaterial, shown);
}

void MissileJavelin::returnHand()
{
    std::map<std::string, MissileJavelin*>::iterator it = sHandHolders.find(mThrowerName);
    if((it == sHandHolders.end()) || (it->second != this))
        return;

    showHand(true);
    sHandHolders.erase(it);
}

void MissileJavelin::release()
{
    mThrowPhase = ThrowPhase::flight;
    showHand(false);

    Creature* thrower = getGameMap()->getCreature(mThrowerName);
    mReleasePosition = getPosition();
    if(thrower != nullptr)
    {
        mReleasePosition = thrower->getPosition();
        mReleasePosition.z = static_cast<Ogre::Real>(FLIGHT_HEIGHT);
        RenderManager::getSingleton().rrGetCreatureBonePosition(*thrower, HAND_BONE, *this, mReleasePosition);
    }

    // The javelin flies to the target where it stands now, else straight on in the direction of the throw
    Creature* target = mFlightTargetName.empty() ? nullptr : getGameMap()->getCreature(mFlightTargetName);
    if(target != nullptr)
        mLandingPosition = target->getPosition();
    else
        mLandingPosition = mReleasePosition;
    mLandingPosition.z = static_cast<Ogre::Real>(FLIGHT_HEIGHT);

    Ogre::Vector3 flat = mLandingPosition - mReleasePosition;
    flat.z = 0.0f;
    const double distance = static_cast<double>(flat.length());
    mFlightSeconds = flightSeconds(mReleaseSeconds, static_cast<double>(mHoldTurns), distance, getMoveSpeed(),
        1.0 / ODApplication::turnsPerSecond);

    setPosition(mReleasePosition);
    if(flat.squaredLength() > 0.0f)
        RenderManager::getSingleton().rrOrientEntityToward(this, mLandingPosition - mReleasePosition);
    RenderManager::getSingleton().rrSetEntityNodeVisible(*this, true);
}

void MissileJavelin::land()
{
    mThrowPhase = ThrowPhase::landed;
    RenderManager::getSingleton().rrSetEntityNodeVisible(*this, false);
}

void MissileJavelin::createMeshLocal(NodeType nt)
{
    MissileOneHit::createMeshLocal(nt);

    if(getIsOnServerMap())
        return;

    mThrowPhase = ThrowPhase::windUp;
    mThrowSeconds = 0.0;
    mReleaseSeconds = 0.0;
    mFlightSeconds = 0.0;
    mClipStarted = false;
    mLastClipShare = -1.0;
    mHandShown = true;
    // The javelin that comes last holds the hand of its thrower; an earlier one no longer changes it
    if(!mHandMaterial.empty())
        sHandHolders[mThrowerName] = this;
    // The javelin is still in the hand: the flying javelin is not seen before the release
    RenderManager::getSingleton().rrSetEntityNodeVisible(*this, false);
}

void MissileJavelin::destroyMeshLocal(NodeType nt)
{
    if(!getIsOnServerMap())
    {
        // The javelin left the view or was removed: the flight ends at once and the hand gets its javelin back
        if(mThrowPhase != ThrowPhase::landed)
            land();
        returnHand();
    }

    MissileOneHit::destroyMeshLocal(nt);
}

//! \brief Reads a javelin from a saved line; a line that cannot be read gives no object.
MissileJavelin* MissileJavelin::getMissileJavelinFromStream(GameMap* gameMap, std::istream& is)
{
    MissileJavelin* obj = new MissileJavelin(gameMap);
    if(!obj->importFromStream(is))
    {
        OD_LOG_ERR("Invalid javelin missile record");
        delete obj;
        return nullptr;
    }
    return obj;
}

MissileJavelin* MissileJavelin::getMissileJavelinFromPacket(GameMap* gameMap, ODPacket& is)
{
    MissileJavelin* obj = new MissileJavelin(gameMap);
    obj->importFromPacket(is);
    return obj;
}

void MissileJavelin::exportToStream(std::ostream& os) const
{
    MissileOneHit::exportToStream(os);
    // The marker keeps the javelin fields apart from the optional fields of MissileOneHit
    os << "\tJavelin\t";
    os << (mThrowerName.empty() ? "none" : mThrowerName) << "\t";
    os << (mHandMaterial.empty() ? "none" : mHandMaterial) << "\t";
    os << mGripShare << "\t" << mReleaseShare << "\t" << mHoldTurns << "\t" << mAimed << "\t";
    os << (mFlightTargetName.empty() ? "none" : mFlightTargetName);
}

bool MissileJavelin::importFromStream(std::istream& is)
{
    if(!MissileOneHit::importFromStream(is))
        return false;
    std::string marker;
    if(!(is >> marker) || (marker != "Javelin"))
        return false;
    if(!(is >> mThrowerName >> mHandMaterial))
        return false;
    if(mThrowerName == "none")
        mThrowerName.clear();
    if(mHandMaterial == "none")
        mHandMaterial.clear();
    if(!(is >> mGripShare >> mReleaseShare >> mHoldTurns >> mAimed >> mFlightTargetName))
        return false;
    if(mFlightTargetName == "none")
        mFlightTargetName.clear();
    return true;
}

void MissileJavelin::exportToPacket(ODPacket& os, const Seat* seat) const
{
    MissileOneHit::exportToPacket(os, seat);
    os << mThrowerName;
    os << mHandMaterial;
    os << mGripShare << mReleaseShare;
    os << mHoldTurns;
    os << mFlightTargetName;
}

void MissileJavelin::importFromPacket(ODPacket& is)
{
    MissileOneHit::importFromPacket(is);
    OD_ASSERT_TRUE(is >> mThrowerName);
    OD_ASSERT_TRUE(is >> mHandMaterial);
    OD_ASSERT_TRUE(is >> mGripShare >> mReleaseShare);
    OD_ASSERT_TRUE(is >> mHoldTurns);
    OD_ASSERT_TRUE(is >> mFlightTargetName);
}
