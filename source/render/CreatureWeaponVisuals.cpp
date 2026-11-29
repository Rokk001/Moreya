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

#include "render/CreatureWeaponVisuals.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/Weapon.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "network/CosmeticEvent.h"
#include "render/CreatureCombatReactions.h"
#include "render/CreatureReactions.h"
#include "render/RenderManager.h"
#include "sound/SoundEffectsManager.h"
#include "sound/SoundEvents.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"

#include <OgreBillboardSet.h>
#include <OgreBone.h>
#include <OgreEntity.h>
#include <OgreMeshManager.h>
#include <OgreQuaternion.h>
#include <OgreSceneManager.h>
#include <OgreSceneNode.h>
#include <OgreSkeletonInstance.h>
#include <OgreTagPoint.h>
#include <OgreVector3.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace
{

//! Seconds between two looks at who is a shooter with an enemy near
const double TICK_INTERVAL = 0.25;
//! An enemy this close (world units) makes an archer take an arrow to the string
const double THREAT_RADIUS = 10.0;
//! The arrow stays on the string this long after a shot even without an enemy close by
const double ARMED_AFTER_SHOT = 5.0;
//! The gap after a shot, the reload and draw times and the pull distance of the arrow are settings of
//! config/creatureReactions.cfg (ArrowRetakeGap, ArrowReloadTime, ArrowDrawTime, ArrowPullDistance)
//! A new arrow grows to its full size during this share of the time it needs
const double ARROW_GROW_SHARE = 0.15;
//! Shortest time the reload may be cut to when the shots follow each other quickly
const double MIN_RELOAD = 0.05;

//! The arrow mesh: the long axis is y and the tip points to -y. The cross section is thin, so it is widened
//! the same way as the flying arrow (see RenderManager)
const char* ARROW_MESH = "ArrowProjectile";
const double ARROW_LENGTH_SCALE = 0.55;
const double ARROW_WIDTH_FACTOR = 3.0;
//! Bow model: the string is at z = -0.09 and the arrow flies to +z. The tail of the arrow mesh is at y = 0.265.
//! These positions come from the vertex data of the models; they have not been checked on screen.
const double BOW_STRING_Z = -0.09;
const double ARROW_TAIL_Y = 0.265;
//! Number of mount bone names tried on each side when a weapon looks for the bone of the other hand
const uint32_t WEAPON_BONE_CANDIDATES = 7;
//! An arrow that has grown less than this share of its length stays hidden
const double ARROW_VISIBLE_MIN_SHARE = 0.02;

//! A blow with this share (per mille) of the damage or more is a strong one
const int32_t STRONG_BLOW = 800;
//! Delays after the event, in seconds (the blow lands a moment after the attack animation starts)
const double DODGE_DELAY = 0.25;
const double MISS_DELAY = 0.1;
//! The sparks of a critical hit start with the event
const double CRITICAL_DELAY = 0.0;
//! Reaction event with the ReactionSparks particle system (config/creatureReactions.cfg) shown on a critical hit
const std::string CRITICAL_REACTION_EVENT = "CriticalHit";
//! Sound family (folder below sounds/Spatial) played on a critical hit
const std::string CRITICAL_SOUND_FAMILY = "Creatures/Default/Critical";
const double SOFT_MEMORY = 1.0;
//! The last result of an attacker is remembered this long (seconds)
const double LAST_HIT_MEMORY = 10.0;
const uint32_t MAX_PENDING = 32;
const uint32_t MAX_LAST_HITS = 64;
const uint32_t MAX_TRAILS = 6;

//! Weapon trail
const double TRAIL_WINDOW = 0.5;
const double TRAIL_FADE = 0.35;
const double TRAIL_SAMPLE_INTERVAL = 0.03;
const uint32_t TRAIL_POINTS = 16;
const double TRAIL_SIZE = 0.28;
const std::string TRAIL_PREFIX = "CreatureWeaponTrail_";
const std::string ARROW_PREFIX = "CreatureWeaponArrow_";

std::string toLower(const std::string& text)
{
    std::string result = text;
    for(std::string::iterator it = result.begin(); it != result.end(); ++it)
        *it = static_cast<char>(std::tolower(static_cast<unsigned char>(*it)));
    return result;
}

//! The bow of a creature
struct ShooterWeapon
{
    ShooterWeapon() :
        mHand("L"),
        mMeshName()
    {}

    std::string mHand;
    std::string mMeshName;
};

bool findShooterWeapon(const Creature* creature, ShooterWeapon& result)
{
    const Weapon* weapons[2] = {creature->getWeaponL(), creature->getWeaponR()};
    const char* hands[2] = {"L", "R"};
    for(uint32_t i = 0; i < 2; ++i)
    {
        if(weapons[i] == nullptr)
            continue;

        std::string mesh = toLower(weapons[i]->getMeshName());
        if(mesh.find("bow") == std::string::npos)
            continue;

        result.mHand = hands[i];
        result.mMeshName = weapons[i]->getMeshName();
        return true;
    }
    return false;
}

std::string weaponEntityName(const Creature* creature, const std::string& hand)
{
    return "Weapon_" + hand + "_" + creature->getName();
}

struct Shooter
{
    Shooter() :
        mMountOffset(Ogre::Vector3::ZERO),
        mMountRotation(Ogre::Quaternion::IDENTITY),
        mReleasedAt(-1000.0),
        mShotInterval(0.0)
    {}

    std::string mArrowName;
    std::string mWeaponName;
    //! Bone that carries the weapon and the bone of the pulling hand (empty: no hand found, the arrow stays on the bow)
    std::string mMountBone;
    std::string mHandBone;
    //! Offset and rotation of the weapon model on its bone (the arrow sits in the frame of the model)
    Ogre::Vector3 mMountOffset;
    Ogre::Quaternion mMountRotation;
    //! Time of the last launch
    double mReleasedAt;
    //! Seconds between the last two launches (0 if unknown)
    double mShotInterval;
};

struct PendingReaction
{
    std::string mCreature;
    std::string mEvent;
    double mDue;
};

struct TrailPoint
{
    Ogre::Vector3 mPosition;
    double mAge;
};

struct Trail
{
    Trail() :
        mElapsed(0.0),
        mSinceSample(1000.0)
    {}

    std::string mCreature;
    std::string mWeaponName;
    std::string mSetName;
    std::string mNodeName;
    double mElapsed;
    double mSinceSample;
    std::vector<TrailPoint> mPoints;
};

std::map<std::string, Shooter> sShooters;
std::map<std::string, double> sSoftened;
//! Last result of a blow or shot per attacker, as the server reported it (event hitResult)
std::map<std::string, CreatureWeaponVisuals::HitInfo> sLastHits;
//! True once the server has sent the event hitResult in this game
bool sHitEvents = false;
//! The shooters whose last shot was a magic missile (no mesh): their hits sound like a magic bolt, not an arrow
std::set<std::string> sMagicShooters;
std::vector<PendingReaction> sPending;
std::vector<Trail> sTrails;
double sTickTimer = 0.0;
uint32_t sNextTrailId = 0;

void queueReaction(CreatureReactions& reactions, const std::string& creatureName, const std::string& eventName,
        double delay)
{
    if(sPending.size() >= MAX_PENDING)
        return;

    PendingReaction pending;
    pending.mCreature = creatureName;
    pending.mEvent = eventName;
    pending.mDue = CreatureWeaponVisuals::getTime(reactions) + delay;
    sPending.push_back(pending);
}

bool isEnemyNear(CreatureReactions& reactions, const Creature* creature, double radius)
{
    for(Creature* other : CreatureWeaponVisuals::getGameMap(reactions)->getCreatures())
    {
        if((other == creature) || !other->getIsOnMap() || !other->isAlive())
            continue;

        if(other->getSeat()->isAlliedSeat(creature->getSeat()))
            continue;

        Ogre::Vector3 difference = other->getPosition() - creature->getPosition();
        difference.z = 0.0f;
        if(difference.length() <= radius)
            return true;
    }
    return false;
}

//! Where the model of the weapon sits on the skeleton (see RenderManager::getWeaponMount)
bool weaponMount(const Ogre::Skeleton* skeleton, const ShooterWeapon& weapon, RenderManager::WeaponMount& mount)
{
    return RenderManager::getWeaponMount(skeleton, weapon.mHand, weapon.mMeshName, mount);
}

bool endsWith(const std::string& text, const std::string& ending)
{
    return (text.size() >= ending.size()) && (text.compare(text.size() - ending.size(), ending.size(), ending) == 0);
}

//! The bone of the pulling hand: the hand of the side that does not carry the weapon. The side is read from the
//! name of the bone that carries the weapon (Weapon_L, LeftHand, Hand_L, hand.L ...). Empty if there is none.
std::string findPullHandBone(const Ogre::Skeleton* skeleton, const std::string& mountBone)
{
    std::string lower = toLower(mountBone);
    bool weaponLeft = (lower.find("left") != std::string::npos) || endsWith(lower, "_l") || endsWith(lower, ".l");
    bool weaponRight = (lower.find("right") != std::string::npos) || endsWith(lower, "_r") || endsWith(lower, ".r");
    if(weaponLeft == weaponRight)
        return std::string();

    // The weapon bone of the other side sits at the grip of the hand and is tried first
    const char* candidatesRight[WEAPON_BONE_CANDIDATES] = {"Weapon_R", "RightHand", "Hand_R", "hand.R", "Hand.R", "RightFinger", "Finger_R"};
    const char* candidatesLeft[WEAPON_BONE_CANDIDATES] = {"Weapon_L", "LeftHand", "Hand_L", "hand.L", "Hand.L", "LeftFinger", "Finger_L"};
    const char** candidates = weaponLeft ? candidatesRight : candidatesLeft;
    for(uint32_t i = 0; i < WEAPON_BONE_CANDIDATES; ++i)
    {
        if(skeleton->hasBone(candidates[i]))
            return candidates[i];
    }
    return std::string();
}

double smoothStep(double value)
{
    double clamped = std::max(0.0, std::min(1.0, value));
    return clamped * clamped * (3.0 - 2.0 * clamped);
}

//! Seconds a new arrow needs: the setting, but never longer than the time between the last two shots
//! (less the gap) when that time is known
double getReloadDuration(const CreatureReactions& reactions, const Shooter& shooter)
{
    const CreatureReactionConfig& config = reactions.getConfig();
    double duration = config.getArrowReloadTime();
    if(shooter.mShotInterval > 0.0)
        duration = std::min(duration, std::max(MIN_RELOAD, shooter.mShotInterval - config.getArrowRetakeGap()));

    return duration;
}

void destroyArrow(const std::string& arrowName)
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if(renderManager == nullptr)
        return;

    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    if(!sceneManager->hasEntity(arrowName))
        return;

    Ogre::Entity* arrow = sceneManager->getEntity(arrowName);
    arrow->detachFromParent();
    sceneManager->destroyEntity(arrow);
}

//! Removes the arrow of an archer
void removeArrow(Shooter& shooter)
{
    destroyArrow(shooter.mArrowName);
    shooter.mArrowName.clear();
}

//! Meshes that have no pulling hand bone were told once in the log
std::set<std::string> sNoHandLogged;

//! Creates the arrow on the bone of the weapon. Returns false if it cannot be shown.
bool createArrow(CreatureReactions& reactions, Creature* creature, const ShooterWeapon& weapon, Shooter& shooter)
{
    Ogre::Entity* body = CreatureWeaponVisuals::getBody(reactions, creature);
    if((body == nullptr) || (body->getSkeleton() == nullptr))
        return false;

    RenderManager::WeaponMount mount;
    if(!weaponMount(body->getSkeleton(), weapon, mount))
        return false;

    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    std::string meshFile = std::string(ARROW_MESH) + ".mesh";
    if(!Ogre::MeshManager::getSingleton().resourceExists(meshFile, "Graphics"))
        Ogre::MeshManager::getSingleton().load(meshFile, "Graphics");

    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshFile, "Graphics");
    if(!meshPtr)
        return false;

    unsigned short src;
    try
    {
        if(!meshPtr->suggestTangentVectorBuildParams(src))
            meshPtr->buildTangentVectors(src);
    }
    catch(const Ogre::ItemIdentityException&)
    {
        // No texture coordinates: the arrow is drawn without tangents
    }

    shooter.mArrowName = ARROW_PREFIX + creature->getName();
    if(sceneManager->hasEntity(shooter.mArrowName))
        destroyArrow(shooter.mArrowName);

    Ogre::Entity* arrow = sceneManager->createEntity(shooter.mArrowName, meshPtr);
    arrow->setCastShadows(false);

    // The arrow flies to +z of the weapon model: its tip (-y) is turned to +z
    Ogre::Quaternion arrowRotation(Ogre::Degree(-90.0), Ogre::Vector3::UNIT_X);
    body->attachObjectToBone(mount.mBoneName, arrow, mount.mRotation * arrowRotation);
    shooter.mWeaponName = weaponEntityName(creature, weapon.mHand);
    shooter.mMountBone = mount.mBoneName;
    shooter.mMountOffset = mount.mOffset;
    shooter.mMountRotation = mount.mRotation;

    // The hand that pulls: without one the arrow stays on the bow as before
    shooter.mHandBone.clear();
    if(reactions.getConfig().getArrowFollowsHand())
    {
        shooter.mHandBone = findPullHandBone(body->getSkeleton(), mount.mBoneName);
        std::string meshName = body->getMesh()->getName();
        if(shooter.mHandBone.empty() && (sNoHandLogged.find(meshName) == sNoHandLogged.end()))
        {
            sNoHandLogged.insert(meshName);
            OD_LOG_INF("No pulling hand bone for mesh " + meshName + ": the arrow of the archer stays on the weapon");
        }
    }
    return true;
}

//! Where the pulling hand is, in the frame of the bone that carries the weapon (the frame of the tag point).
//! False if the bones are not there.
bool getHandPosition(const Shooter& shooter, Ogre::Entity* body, const Ogre::Vector3& handOffset, Ogre::Vector3& position)
{
    if((body == nullptr) || (body->getSkeleton() == nullptr) || shooter.mHandBone.empty())
        return false;

    Ogre::SkeletonInstance* skeleton = body->getSkeleton();
    if(!skeleton->hasBone(shooter.mHandBone) || !skeleton->hasBone(shooter.mMountBone))
        return false;

    Ogre::Bone* hand = skeleton->getBone(shooter.mHandBone);
    Ogre::Bone* weaponBone = skeleton->getBone(shooter.mMountBone);
    Ogre::Vector3 handModel = hand->_getDerivedPosition() + hand->_getDerivedOrientation() * handOffset;
    position = weaponBone->_getDerivedOrientation().Inverse() * (handModel - weaponBone->_getDerivedPosition());
    return true;
}

//! Puts the arrow where it belongs for the time since the shot. All positions are in the frame of the bone that
//! carries the weapon; the model frame of the weapon is turned into it by the mount rotation.
void placeArrow(CreatureReactions& reactions, Shooter& shooter)
{
    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    if(!sceneManager->hasEntity(shooter.mArrowName))
        return;

    Ogre::Entity* arrow = sceneManager->getEntity(shooter.mArrowName);
    Ogre::TagPoint* tagPoint = dynamic_cast<Ogre::TagPoint*>(arrow->getParentNode());
    if(tagPoint == nullptr)
    {
        arrow->setVisible(false);
        return;
    }

    // The arrow is only there while the weapon is out
    const CreatureReactionConfig& config = reactions.getConfig();
    bool weaponOut = sceneManager->hasEntity(shooter.mWeaponName) &&
        sceneManager->getEntity(shooter.mWeaponName)->isVisible();
    double sinceShot = CreatureWeaponVisuals::getTime(reactions) - shooter.mReleasedAt;
    if(!weaponOut || (sinceShot < config.getArrowRetakeGap()))
    {
        arrow->setVisible(false);
        return;
    }

    // How far the new arrow has come (0 to 1) after it was taken from the quiver
    double reloadTime = getReloadDuration(reactions, shooter);
    double sinceTaken = sinceShot - config.getArrowRetakeGap();
    double arrived = std::min(1.0, sinceTaken / reloadTime);
    double lengthScale = ARROW_LENGTH_SCALE;

    Ogre::Vector3 handPosition;
    bool followsHand = getHandPosition(shooter, tagPoint->getParentEntity(), config.getArrowHandOffset(), handPosition);

    // Where the tail of the arrow (the nock) is, and how much of the arrow is shown (0 to 1)
    Ogre::Vector3 nock;
    double shown = 1.0;
    Ogre::Vector3 string = shooter.mMountOffset + shooter.mMountRotation *
        Ogre::Vector3(0.0f, 0.0f, static_cast<Ogre::Real>(BOW_STRING_Z));
    double drawn = smoothStep((sinceTaken - reloadTime) / config.getArrowDrawTime());
    if(followsHand)
    {
        if(arrived < 1.0)
        {
            // A new arrow comes from the hand to the string
            nock = handPosition + (string - handPosition) * static_cast<Ogre::Real>(smoothStep(arrived));
            shown = std::min(1.0, arrived / ARROW_GROW_SHARE);
        }
        else
        {
            // The hand draws the arrow back: toward where the hand is, never farther than the pull distance
            Ogre::Vector3 toHand = handPosition - string;
            double distance = toHand.length();
            double pull = std::min(distance, config.getArrowPullDistance()) * drawn;
            nock = string;
            if(distance > 0.0001)
                nock = string + toHand * static_cast<Ogre::Real>(pull / distance);
        }
    }
    else
    {
        // No hand known: the arrow grows in on the string and the string is drawn straight back
        shown = std::min(1.0, arrived / ARROW_GROW_SHARE);
        nock = string - shooter.mMountRotation *
            Ogre::Vector3(0.0f, 0.0f, static_cast<Ogre::Real>(drawn * config.getArrowPullDistance()));
    }

    // The origin of the arrow mesh is the middle of its tail part: the tail sits on the nock
    Ogre::Vector3 tailShift = shooter.mMountRotation * Ogre::Vector3(0.0f, 0.0f,
        static_cast<Ogre::Real>(ARROW_TAIL_Y * lengthScale * shown));
    tagPoint->setPosition(nock + tailShift);
    Ogre::Real length = static_cast<Ogre::Real>(lengthScale * shown);
    Ogre::Real width = static_cast<Ogre::Real>(ARROW_WIDTH_FACTOR) * length;
    tagPoint->setScale(width, length, width);
    arrow->setVisible(shown > ARROW_VISIBLE_MIN_SHARE);
}

void removeAllArrows()
{
    for(std::map<std::string, Shooter>::iterator it = sShooters.begin(); it != sShooters.end(); ++it)
        removeArrow(it->second);

    sShooters.clear();
}

void destroyTrail(Trail& trail)
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if(renderManager == nullptr)
        return;

    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    if(sceneManager->hasBillboardSet(trail.mSetName))
        sceneManager->destroyBillboardSet(trail.mSetName);

    if(sceneManager->hasSceneNode(trail.mNodeName))
        sceneManager->destroySceneNode(trail.mNodeName);
}

void startTrail(CreatureReactions& reactions, Creature* attacker)
{
    if(!reactions.isCreatureNearCamera(attacker))
        return;

    // The weapon that strikes: the first one that is shown and is no shield
    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    const Weapon* weapons[2] = {attacker->getWeaponR(), attacker->getWeaponL()};
    const char* hands[2] = {"R", "L"};
    std::string weaponName;
    for(uint32_t i = 0; i < 2; ++i)
    {
        if(weapons[i] == nullptr)
            continue;

        if(toLower(weapons[i]->getMeshName()).find("shield") != std::string::npos)
            continue;

        std::string name = weaponEntityName(attacker, hands[i]);
        if(sceneManager->hasEntity(name) && sceneManager->getEntity(name)->isVisible())
        {
            weaponName = name;
            break;
        }
    }
    if(weaponName.empty())
        return;

    for(Trail& other : sTrails)
    {
        if(other.mCreature == attacker->getName())
        {
            // The blow before is still running: its trail goes on
            other.mElapsed = 0.0;
            return;
        }
    }

    if(sTrails.size() >= MAX_TRAILS)
        return;

    Trail trail;
    trail.mCreature = attacker->getName();
    trail.mWeaponName = weaponName;
    trail.mSetName = TRAIL_PREFIX + Helper::toString(sNextTrailId);
    trail.mNodeName = trail.mSetName + "_node";
    ++sNextTrailId;

    Ogre::BillboardSet* set = sceneManager->createBillboardSet(trail.mSetName, TRAIL_POINTS);
    set->setMaterialName("CreatureProp_Trail");
    set->setDefaultDimensions(static_cast<Ogre::Real>(TRAIL_SIZE), static_cast<Ogre::Real>(TRAIL_SIZE));
    set->setCastShadows(false);
    for(uint32_t i = 0; i < TRAIL_POINTS; ++i)
        set->createBillboard(Ogre::Vector3::ZERO, Ogre::ColourValue(1.0f, 1.0f, 1.0f, 0.0f));

    Ogre::SceneNode* node = sceneManager->getRootSceneNode()->createChildSceneNode(trail.mNodeName);
    node->attachObject(set);
    sTrails.push_back(trail);
}

void updateTrails(double timeSinceLastFrame)
{
    if(sTrails.empty())
        return;

    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    for(std::vector<Trail>::iterator it = sTrails.begin(); it != sTrails.end();)
    {
        Trail& trail = *it;
        trail.mElapsed += timeSinceLastFrame;
        trail.mSinceSample += timeSinceLastFrame;
        for(std::vector<TrailPoint>::iterator itPoint = trail.mPoints.begin(); itPoint != trail.mPoints.end(); ++itPoint)
            itPoint->mAge += timeSinceLastFrame;

        // Sample where the weapon is: the middle of the model
        if((trail.mElapsed < TRAIL_WINDOW) && (trail.mSinceSample >= TRAIL_SAMPLE_INTERVAL) &&
           sceneManager->hasEntity(trail.mWeaponName))
        {
            Ogre::Entity* weaponEntity = sceneManager->getEntity(trail.mWeaponName);
            Ogre::Node* parent = weaponEntity->getParentNode();
            if((parent != nullptr) && weaponEntity->isVisible())
            {
                Ogre::Vector3 scale = parent->_getDerivedScale();
                Ogre::Vector3 center = weaponEntity->getBoundingBox().getCenter();
                TrailPoint point;
                point.mPosition = parent->_getDerivedPosition() + parent->_getDerivedOrientation() *
                    Ogre::Vector3(center.x * scale.x, center.y * scale.y, center.z * scale.z);
                point.mAge = 0.0;
                trail.mPoints.push_back(point);
                trail.mSinceSample = 0.0;
                if(trail.mPoints.size() > TRAIL_POINTS)
                    trail.mPoints.erase(trail.mPoints.begin());
            }
        }

        bool finished = (trail.mElapsed >= TRAIL_WINDOW) &&
            (trail.mPoints.empty() || (trail.mPoints.front().mAge >= TRAIL_FADE));
        if(finished || !sceneManager->hasBillboardSet(trail.mSetName))
        {
            destroyTrail(trail);
            it = sTrails.erase(it);
            continue;
        }

        Ogre::BillboardSet* set = sceneManager->getBillboardSet(trail.mSetName);
        for(uint32_t i = 0; i < TRAIL_POINTS; ++i)
        {
            Ogre::Billboard* billboard = set->getBillboard(static_cast<unsigned short>(i));
            if(i < trail.mPoints.size())
            {
                const TrailPoint& point = trail.mPoints[i];
                double alpha = std::max(0.0, 1.0 - point.mAge / TRAIL_FADE) * 0.8;
                billboard->setPosition(point.mPosition);
                billboard->setColour(Ogre::ColourValue(1.0f, 1.0f, 1.0f, static_cast<Ogre::Real>(alpha)));
            }
            else
            {
                billboard->setColour(Ogre::ColourValue(1.0f, 1.0f, 1.0f, 0.0f));
            }
        }
        ++it;
    }
}

void removeAllTrails()
{
    for(std::vector<Trail>::iterator it = sTrails.begin(); it != sTrails.end(); ++it)
        destroyTrail(*it);

    sTrails.clear();
}

//! \brief Remembers whether the last shot of the shooter was a magic missile (no mesh): its hits sound like a magic
//! bolt, else like an arrow. Done in every mode of the creature reactions, for the sounds.
//! \param event The missile launch event of the server.
void rememberShotKind(const CosmeticEvent& event)
{
    if(event.mText.empty())
        sMagicShooters.insert(event.mSubject);
    else
        sMagicShooters.erase(event.mSubject);
}

void noteShot(CreatureReactions& reactions, const CosmeticEvent& event)
{
    // The hit of the shot sounds like a magic bolt or like an arrow
    rememberShotKind(event);

    // A magic missile has no mesh and no arrow
    if(event.mText.empty())
        return;

    Creature* shooter = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mSubject);
    if(shooter == nullptr)
        return;

    // The arrow leaves now: the missile entity that the server announced is the same arrow, so the held one is
    // gone in the same moment. An archer that was not seen aiming (off screen) is remembered, its arrow is taken
    // at the next look.
    Shooter& held = sShooters[shooter->getName()];
    double now = CreatureWeaponVisuals::getTime(reactions);
    held.mShotInterval = (held.mReleasedAt > -999.0) ? (now - held.mReleasedAt) : 0.0;
    held.mReleasedAt = now;
    if(!held.mArrowName.empty())
    {
        Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
        if(sceneManager->hasEntity(held.mArrowName))
            sceneManager->getEntity(held.mArrowName)->setVisible(false);
    }
}

void noteBlow(CreatureReactions& reactions, const CosmeticEvent& event)
{
    Creature* target = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mObject);
    Creature* attacker = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mSubject);

    if(event.mValue >= 1)
    {
        // The blow did (almost) nothing: the target is not shown flinching
        sSoftened[event.mObject] = CreatureWeaponVisuals::getTime(reactions);
        // A server that sends hitResult drives these reactions from it
        if(sHitEvents)
            return;

        if(target != nullptr)
            queueReaction(reactions, target->getName(), (event.mValue >= 2) ? "BlowDodged" : "BlowGlanced", DODGE_DELAY);

        if((attacker != nullptr) && (event.mValue >= 2))
            queueReaction(reactions, attacker->getName(), "BlowMissed", MISS_DELAY);

        return;
    }

    // A server that sends hitResult gets its trail from WeaponTrail (strong hit), so this one is not doubled
    if(sHitEvents)
        return;

    if((attacker != nullptr) && (event.mValue2 >= STRONG_BLOW))
        startTrail(reactions, attacker);
}

//! \brief Plays the critical hit sound on the target creature, or on the attacker when the target is a building or a
//! wall. It plays in every mode of the creature reactions (the setting changes only the sparks) and goes by the volume
//! slider of the effects.
//! \param target The creature that was hit, or nullptr for a building or a wall.
//! \param attacker The creature that landed the critical hit, or nullptr if the client does not know it.
void playCriticalSound(Creature* target, Creature* attacker)
{
    Creature* shown = (target != nullptr) ? target : attacker;
    if((shown == nullptr) || (SoundEffectsManager::getSingletonPtr() == nullptr))
        return;

    const Ogre::Vector3 position = shown->getPosition();
    SoundEffectsManager::getSingleton().playSpatialSound(CRITICAL_SOUND_FAMILY, static_cast<float>(position.x),
        static_cast<float>(position.y));
}

//! \brief Shows a critical hit: the ReactionSparks particle system and the critical hit sound, on the target
//! creature, or on the attacker when the target is a building or a wall (no target creature in the event).
//! \param reactions The creature reactions of the game.
//! \param target The creature that was hit, or nullptr for a building or a wall.
//! \param attacker The creature that landed the critical hit, or nullptr if the client does not know it.
void showCriticalFeedback(CreatureReactions& reactions, Creature* target, Creature* attacker)
{
    Creature* shown = (target != nullptr) ? target : attacker;
    if(shown == nullptr)
        return;

    queueReaction(reactions, shown->getName(), CRITICAL_REACTION_EVENT, CRITICAL_DELAY);
    playCriticalSound(target, attacker);
}

//! \brief True when the creature holds a weapon in one of its hands.
bool isArmed(const Creature* creature)
{
    return (creature->getWeaponL() != nullptr) || (creature->getWeaponR() != nullptr);
}

//! \brief Plays the sound of a server hit result: a hit sounds like the weapon in flesh (heavy for a strong hit), like
//! claws or a bite for an unarmed attacker, like an arrow or a magic bolt for a shot; a dodge, a miss, a parry and a
//! shield block have their own sounds. A hit against a wall or a building has no flesh sound.
//! \param event The hit result event of the server.
//! \param info What the client read from the event.
//! \param attacker The creature that struck or shot, or nullptr.
//! \param target The creature that was struck, or nullptr for a wall or a building.
void playHitSound(const CosmeticEvent& event, const CreatureWeaponVisuals::HitInfo& info, Creature* attacker,
    Creature* target)
{
    switch(event.mValue)
    {
        case static_cast<int32_t>(CosmeticHitResult::hit):
        case static_cast<int32_t>(CosmeticHitResult::critical):
        {
            if(target == nullptr)
                return;

            std::string family;
            if(info.mMissile)
                family = (sMagicShooters.count(event.mSubject) != 0) ? "Combat/MagicBoltImpact" : "Combat/ArrowImpact";
            else if((attacker != nullptr) && !isArmed(attacker))
                family = "Combat/ClawBite";
            else
                family = info.mStrong ? "Combat/HitFleshHeavy" : "Combat/HitFleshLight";
            SoundEvents::playAtCreature(family, *target);
            return;
        }
        case static_cast<int32_t>(CosmeticHitResult::blocked):
        case static_cast<int32_t>(CosmeticHitResult::dodged):
            // The defender gets out of the way, the blow of the attacker cuts the air
            if(target != nullptr)
                SoundEvents::playAtCreature("Combat/Dodge", *target);
            if((attacker != nullptr) && !info.mMissile)
                SoundEvents::playAtCreature("Combat/Miss", *attacker);
            return;
        case static_cast<int32_t>(CosmeticHitResult::missed):
            if(attacker != nullptr)
                SoundEvents::playAtCreature("Combat/Miss", *attacker);
            return;
        case static_cast<int32_t>(CosmeticHitResult::parried):
            if(target != nullptr)
                SoundEvents::playAtCreature("Combat/Parry", *target);
            return;
        case static_cast<int32_t>(CosmeticHitResult::shieldBlocked):
            if(target != nullptr)
                SoundEvents::playAtCreature("Combat/ShieldBlock", *target);
            return;
        default:
            return;
    }
}

//! \brief What the client reads from a hit result event of the server: the result, the health share, whether the hit
//! was strong or came from a missile, the target and the time.
//! \param event The hit result event of the server.
//! \param now The time of the creature reactions.
CreatureWeaponVisuals::HitInfo readHitInfo(const CosmeticEvent& event, double now)
{
    CreatureWeaponVisuals::HitInfo info;
    info.mResult = event.mValue;
    info.mHealthPermille = event.mValue2;
    info.mStrong = (event.mValue == static_cast<int32_t>(CosmeticHitResult::hit)) &&
        (event.mValue2 >= static_cast<int32_t>(ConfigManager::getSingleton().getHitStrongShare() * 1000.0 + 0.5));
    info.mMissile = (event.mText == "missile");
    info.mTarget = event.mObject;
    info.mTime = now;
    return info;
}

//! \brief Shows server hit, miss and avoidance results with the existing combat reactions and plays their sounds.
void noteHitResult(CreatureReactions& reactions, const CosmeticEvent& event)
{
    Creature* target = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mObject);
    Creature* attacker = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mSubject);
    double now = CreatureWeaponVisuals::getTime(reactions);

    // Readable for the looks that follow a strong hit
    CreatureWeaponVisuals::HitInfo info = readHitInfo(event, now);
    if(sLastHits.size() < MAX_LAST_HITS || sLastHits.find(event.mSubject) != sLastHits.end())
        sLastHits[event.mSubject] = info;

    playHitSound(event, info, attacker, target);

    switch(event.mValue)
    {
        case static_cast<int32_t>(CosmeticHitResult::hit):
            // The target flinches, a strong hit makes it stagger
            if(target != nullptr)
                CreatureCombatReactions::noteHitEvent(reactions, attacker, target, info.mStrong, info.mMissile);
            break;
        case static_cast<int32_t>(CosmeticHitResult::critical):
            // A critical hit flinches like a hit (against a wall or building there is no target creature), and
            // adds the sparks and the sound on the target, or on the attacker when there is no target creature
            if(target != nullptr)
                CreatureCombatReactions::noteHitEvent(reactions, attacker, target, info.mStrong, info.mMissile);
            showCriticalFeedback(reactions, target, attacker);
            break;
        case static_cast<int32_t>(CosmeticHitResult::glanced):
            sSoftened[event.mObject] = now;
            if(target != nullptr)
                queueReaction(reactions, target->getName(), "BlowGlanced", DODGE_DELAY);
            break;
        case static_cast<int32_t>(CosmeticHitResult::blocked):
            // Nothing got through: the target gets out of the way, the attacker of a blow overreaches
            sSoftened[event.mObject] = now;
            if(target != nullptr)
                queueReaction(reactions, target->getName(), "BlowDodged", info.mMissile ? 0.0 : DODGE_DELAY);
            if((attacker != nullptr) && !info.mMissile)
                queueReaction(reactions, attacker->getName(), "BlowMissed", MISS_DELAY);
            break;
        case static_cast<int32_t>(CosmeticHitResult::missed):
            // A failed hit roll shows only the attacker's missed-blow reaction.
            if(attacker != nullptr)
                queueReaction(reactions, attacker->getName(), "BlowMissed", MISS_DELAY);
            break;
        case static_cast<int32_t>(CosmeticHitResult::dodged):
            // The server decided that the defender dodged: it gets out of the way, the attacker overreaches
            sSoftened[event.mObject] = now;
            if(target != nullptr)
                queueReaction(reactions, target->getName(), "BlowDodged", DODGE_DELAY);
            if(attacker != nullptr)
                queueReaction(reactions, attacker->getName(), "BlowMissed", MISS_DELAY);
            break;
        case static_cast<int32_t>(CosmeticHitResult::parried):
        case static_cast<int32_t>(CosmeticHitResult::shieldBlocked):
            // The server decided that the defender stopped the attack with its weapon or shield; the attacker is thrown back
            sSoftened[event.mObject] = now;
            if(target != nullptr)
                queueReaction(reactions, target->getName(), "BlowParried", DODGE_DELAY);
            if(attacker != nullptr)
                queueReaction(reactions, attacker->getName(), "BlowDeflected", MISS_DELAY);
            break;
        default:
            // A result this client does not know (a newer server): nothing is shown
            break;
    }
}

void processPending(CreatureReactions& reactions)
{
    for(std::vector<PendingReaction>::iterator it = sPending.begin(); it != sPending.end();)
    {
        if(it->mDue > CreatureWeaponVisuals::getTime(reactions))
        {
            ++it;
            continue;
        }

        PendingReaction pending = *it;
        it = sPending.erase(it);
        CreatureWeaponVisuals::show(reactions, CreatureWeaponVisuals::getGameMap(reactions)->getCreature(pending.mCreature),
            pending.mEvent);
    }
}

void tick(CreatureReactions& reactions)
{
    // Forget the old results
    for(std::map<std::string, CreatureWeaponVisuals::HitInfo>::iterator it = sLastHits.begin(); it != sLastHits.end();)
    {
        if((CreatureWeaponVisuals::getTime(reactions) - it->second.mTime) > LAST_HIT_MEMORY)
            sLastHits.erase(it++);
        else
            ++it;
    }
    for(std::map<std::string, double>::iterator it = sSoftened.begin(); it != sSoftened.end();)
    {
        if((CreatureWeaponVisuals::getTime(reactions) - it->second) > SOFT_MEMORY)
            sSoftened.erase(it++);
        else
            ++it;
    }

    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    for(Creature* creature : CreatureWeaponVisuals::getGameMap(reactions)->getCreatures())
    {
        if(!creature->getIsOnMap() || !creature->isAlive())
        {
            // Dead or gone: the arrow and the tipped weapon are not left behind
            std::map<std::string, Shooter>::iterator itGone = sShooters.find(creature->getName());
            if(itGone != sShooters.end())
                removeArrow(itGone->second);

            continue;
        }

        ShooterWeapon weapon;
        if(!findShooterWeapon(creature, weapon))
            continue;

        // An archer whose type has the key BowDraw gets its arrow from BowStringVisuals, in step with its draw clip
        if(creature->getDefinition()->drawsBow())
        {
            std::map<std::string, Shooter>::iterator itOwn = sShooters.find(creature->getName());
            if(itOwn != sShooters.end())
                removeArrow(itOwn->second);
            continue;
        }

        std::map<std::string, Shooter>::iterator it = sShooters.find(creature->getName());
        bool known = (it != sShooters.end());
        std::string weaponName = weaponEntityName(creature, weapon.mHand);
        bool weaponOut = sceneManager->hasEntity(weaponName) && sceneManager->getEntity(weaponName)->isVisible();
        double lastShot = known ? it->second.mReleasedAt : -1000.0;
        bool armed = ((CreatureWeaponVisuals::getTime(reactions) - lastShot) < ARMED_AFTER_SHOT) || isEnemyNear(reactions, creature, THREAT_RADIUS);

        if(!reactions.isCreatureNearCamera(creature) || !weaponOut || !armed)
        {
            // Nothing to aim at (or nobody looks): the arrow goes back into the quiver
            if(known && !it->second.mArrowName.empty())
                removeArrow(it->second);

            continue;
        }

        if(!known)
            it = sShooters.insert(std::make_pair(creature->getName(), Shooter())).first;

        if(it->second.mArrowName.empty() || !sceneManager->hasEntity(it->second.mArrowName))
        {
            // A new arrow is taken: it comes in as after a shot
            double shotTime = it->second.mReleasedAt;
            if(createArrow(reactions, creature, weapon, it->second))
                it->second.mReleasedAt = std::max(shotTime,
                    CreatureWeaponVisuals::getTime(reactions) - reactions.getConfig().getArrowRetakeGap());
            else
                it->second.mArrowName.clear();
        }
    }

    // Archers that are gone lose the arrow
    for(std::map<std::string, Shooter>::iterator it = sShooters.begin(); it != sShooters.end();)
    {
        if(CreatureWeaponVisuals::getGameMap(reactions)->getCreature(it->first) == nullptr)
        {
            removeArrow(it->second);
            sShooters.erase(it++);
        }
        else
        {
            ++it;
        }
    }
}

} // namespace

bool CreatureWeaponVisuals::noteCosmeticEvent(CreatureReactions& reactions, const CosmeticEvent& event)
{
    bool result = event.is(CosmeticEventType::hitResult);
    bool blow = event.is(CosmeticEventType::meleeResult);
    bool shot = event.is(CosmeticEventType::missileLaunch);
    if(!result && !blow && !shot)
        return false;

    // From now on the hits, dodges and misses come from the server and are not guessed
    if(result)
        sHitEvents = true;

    if(!CreatureWeaponVisuals::isActive(reactions))
    {
        // The sounds of the hits, dodges, misses and critical hits do not depend on the setting of the creature
        // reactions, only their sparks, trails and arrows do
        if(shot)
            rememberShotKind(event);
        if(result)
        {
            Creature* target = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mObject);
            Creature* attacker = CreatureWeaponVisuals::getGameMap(reactions)->getCreature(event.mSubject);
            playHitSound(event, readHitInfo(event, CreatureWeaponVisuals::getTime(reactions)), attacker, target);
            if(event.mValue == static_cast<int32_t>(CosmeticHitResult::critical))
                playCriticalSound(target, attacker);
        }
        return true;
    }

    if(result)
        noteHitResult(reactions, event);
    else if(blow)
        noteBlow(reactions, event);
    else
        noteShot(reactions, event);

    return true;
}

void CreatureWeaponVisuals::update(CreatureReactions& reactions, double timeSinceLastFrame)
{
    if(!CreatureWeaponVisuals::isActive(reactions))
    {
        // The arrows and trails are removed when the reactions are reduced or off
        if(!sShooters.empty() || !sTrails.empty() || !sPending.empty())
            stopAll(reactions);

        return;
    }

    processPending(reactions);
    updateTrails(timeSinceLastFrame);

    sTickTimer += timeSinceLastFrame;
    if(sTickTimer >= TICK_INTERVAL)
    {
        sTickTimer = 0.0;
        tick(reactions);
    }

    for(std::map<std::string, Shooter>::iterator it = sShooters.begin(); it != sShooters.end(); ++it)
    {
        if(!it->second.mArrowName.empty())
            placeArrow(reactions, it->second);
    }
}

void CreatureWeaponVisuals::stopAll(CreatureReactions& reactions)
{
    (void)reactions;
    removeAllArrows();
    removeAllTrails();
    sSoftened.clear();
    sLastHits.clear();
    sHitEvents = false;
    sPending.clear();
    sTickTimer = 0.0;
}

bool CreatureWeaponVisuals::getLastHit(const std::string& attackerName, HitInfo& info)
{
    std::map<std::string, HitInfo>::const_iterator it = sLastHits.find(attackerName);
    if(it == sLastHits.end())
        return false;

    info = it->second;
    return true;
}

bool CreatureWeaponVisuals::hasHitEvents()
{
    return sHitEvents;
}

bool CreatureWeaponVisuals::wasBlowSoftened(const std::string& targetName, double now)
{
    std::map<std::string, double>::const_iterator it = sSoftened.find(targetName);
    return (it != sSoftened.end()) && ((now - it->second) < SOFT_MEMORY);
}

bool CreatureWeaponVisuals::isActive(const CreatureReactions& reactions)
{
    return (reactions.mMode == CreatureReactions::Mode::full) && reactions.mConfigLoaded;
}

double CreatureWeaponVisuals::getTime(const CreatureReactions& reactions)
{
    return reactions.mTime;
}

GameMap* CreatureWeaponVisuals::getGameMap(const CreatureReactions& reactions)
{
    return reactions.mGameMap;
}

Ogre::Entity* CreatureWeaponVisuals::getBody(const CreatureReactions& reactions, const Creature* creature)
{
    return reactions.getCreatureEntity(creature);
}

bool CreatureWeaponVisuals::show(CreatureReactions& reactions, Creature* creature, const std::string& eventName)
{
    if((creature == nullptr) || !creature->isAlive() || !creature->getIsOnMap())
        return false;

    if(!reactions.isCreatureNearCamera(creature))
        return false;

    // The death touches and the reactions in the hand are not replaced
    CreatureReactions::RunningReaction* running = reactions.findRunning(creature->getName());
    if((running != nullptr) && (running->mDying || running->mInHand))
        return false;

    return reactions.trigger(creature, eventName, true);
}
