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

#include "render/BowStringVisuals.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/MovableGameEntity.h"
#include "entities/Weapon.h"
#include "render/RenderManager.h"
#include "utils/LogManager.h"

#include <OgreAnimationState.h>
#include <OgreBone.h>
#include <OgreEntity.h>
#include <OgreHardwareBufferManager.h>
#include <OgreManualObject.h>
#include <OgreMatrix3.h>
#include <OgreMaterial.h>
#include <OgreMesh.h>
#include <OgreMeshManager.h>
#include <OgreSceneNode.h>
#include <OgreSceneManager.h>
#include <OgreSkeletonInstance.h>
#include <OgreSubEntity.h>
#include <OgreSubMesh.h>
#include <OgreTagPoint.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <vector>

const double BowStringVisuals::SHOT_MEMORY = 10.0;
const double BowStringVisuals::HOLD_LIMIT = 3.0;
const double BowStringVisuals::HOLD_MARGIN = 0.15;
const double BowStringVisuals::MAX_DRAW_SPEED = 2.5;
const double BowStringVisuals::SNAP_SECONDS = 0.08;
const double BowStringVisuals::GRIP_SECONDS = 0.12;

namespace
{
//! The submesh of a bow model that is its string
const std::string STRING_SUBMESH = "String";
//! Names of the drawn string and of the nocked arrow, followed by the name of the creature
const std::string STRING_PREFIX = "BowString_";
const std::string ARROW_PREFIX = "BowArrow_";
//! The arrow mesh: the long axis is y, the tip points to -y and the tail is at y = 0.265; it is 0.688 long. The
//! flying arrow is widened 3 times (see RenderManager) to be seen from the dungeon camera; the nocked one lies next to
//! the bow and the hand and keeps the proportions of the mesh
const std::string ARROW_MESH = "ArrowProjectile.mesh";
const double ARROW_TAIL_Y = 0.265;
const double ARROW_MESH_LENGTH = 0.688;
const double ARROW_WIDTH_FACTOR = 1.0;
//! The arrow lies on the grip of the bow (the origin of the bow model, where the weapon bone holds it), this far (model
//! units of the bow) to the side of the grip where the pulling hand is: the half thickness of the grip and the arrow
const double ARROW_REST_SIDE = 0.01;
//! Vertices of the string this close (model units) to its outermost one belong to its end
const double STRING_END_SPAN = 0.002;
//! Thickness of the string when the model tells none
const double STRING_DEFAULT_RADIUS = 0.002;
//! Sides of the drawn string around its axis
const uint32_t STRING_SIDES = 4;

//! \brief The drawn string and the nocked arrow of one archer and its draw cycle
struct Archer
{
    Archer() :
        mString(nullptr),
        mArrow(nullptr),
        mWeapon(nullptr),
        mFailedWeapon(nullptr),
        mMountOffset(Ogre::Vector3::ZERO),
        mMountRotation(Ogre::Quaternion::IDENTITY),
        mEndA(Ogre::Vector3::ZERO),
        mEndB(Ogre::Vector3::ZERO),
        mAlong(Ogre::Vector3::UNIT_X),
        mBack(Ogre::Vector3::NEGATIVE_UNIT_Z),
        mSide(Ogre::Vector3::UNIT_X),
        mRadius(STRING_DEFAULT_RADIUS),
        mUv(Ogre::Vector2::ZERO),
        mFollowing(false),
        mLastNock(Ogre::Vector3::ZERO),
        mSinceRelease(BowStringVisuals::SNAP_SECONDS),
        mGripFrom(Ogre::Vector3::ZERO),
        mSinceGrip(0.0)
    {}

    BowStringVisuals::Cycle mCycle;
    //! The drawn string and the arrow; looked up by their names every frame, so a cleared scene leaves no stale one
    Ogre::ManualObject* mString;
    Ogre::Entity* mArrow;
    std::string mStringName;
    std::string mArrowName;
    //! The weapon entity the string was made for (a new weapon entity makes a new string)
    Ogre::Entity* mWeapon;
    //! A weapon entity whose string could not be made (compared only, never used): it keeps its own string
    Ogre::Entity* mFailedWeapon;
    std::string mBody;
    std::string mMountBone;
    std::string mHandBone;
    Ogre::Vector3 mMountOffset;
    Ogre::Quaternion mMountRotation;
    //! Ends of the string, its thickness and the texture point of the cord, in the model of the bow
    Ogre::Vector3 mEndA;
    Ogre::Vector3 mEndB;
    //! The direction of the string from its first to its second end, the way it is drawn (from the grip to the string,
    //! across the string) and the side across both
    Ogre::Vector3 mAlong;
    Ogre::Vector3 mBack;
    Ogre::Vector3 mSide;
    Ogre::Real mRadius;
    Ogre::Vector2 mUv;
    std::string mMaterial;
    std::string mMaterialGroup;
    //! True while the hand held the string in the last frame; where the middle of the string was then
    bool mFollowing;
    Ogre::Vector3 mLastNock;
    double mSinceRelease;
    //! Where the middle of the string was when the hand gripped it, and the game seconds since then
    Ogre::Vector3 mGripFrom;
    double mSinceGrip;
};

std::map<std::string, Archer> sArchers;

std::string toLower(const std::string& text)
{
    std::string result = text;
    for(std::string::iterator it = result.begin(); it != result.end(); ++it)
        *it = static_cast<char>(std::tolower(static_cast<unsigned char>(*it)));
    return result;
}

//! \brief The bow of the creature and the hand that carries it ("L" or "R"); nullptr when it carries none
const Weapon* findBow(const Creature& creature, std::string& hand)
{
    const Weapon* weapons[2] = {creature.getWeaponL(), creature.getWeaponR()};
    const char* hands[2] = {"L", "R"};
    for(uint32_t i = 0; i < 2; ++i)
    {
        if((weapons[i] != nullptr) && (toLower(weapons[i]->getMeshName()).find("bow") != std::string::npos))
        {
            hand = hands[i];
            return weapons[i];
        }
    }
    return nullptr;
}

//! \brief The sub entity of the string of a bow model, nullptr when the model has no submesh String
Ogre::SubEntity* findStringPart(Ogre::Entity& weapon)
{
    const Ogre::Mesh::SubMeshNameMap& names = weapon.getMesh()->getSubMeshNameMap();
    Ogre::Mesh::SubMeshNameMap::const_iterator it = names.find(STRING_SUBMESH);
    if((it == names.end()) || (it->second >= weapon.getNumSubEntities()))
        return nullptr;
    return weapon.getSubEntity(it->second);
}

//! \brief Reads the ends, the thickness and the texture point of the string from the submesh String of the bow model.
//! False when it has no usable vertices.
bool readString(const Ogre::MeshPtr& mesh, Ogre::SubMesh& part, Archer& archer)
{
    Ogre::VertexData* data = part.useSharedVertices ? mesh->sharedVertexData : part.vertexData;
    Ogre::IndexData* indices = part.indexData;
    if((data == nullptr) || (indices == nullptr) || (indices->indexCount == 0))
        return false;
    const Ogre::VertexElement* positionElement = data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
    if(positionElement == nullptr)
        return false;
    const Ogre::VertexElement* uvElement = data->vertexDeclaration->findElementBySemantic(Ogre::VES_TEXTURE_COORDINATES);

    // The vertices the faces of the string use
    std::vector<size_t> used;
    {
        Ogre::HardwareIndexBufferSharedPtr buffer = indices->indexBuffer;
        Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
        const bool wide = (buffer->getType() == Ogre::HardwareIndexBuffer::IT_32BIT);
        for(size_t i = 0; i < indices->indexCount; ++i)
        {
            size_t at = indices->indexStart + i;
            used.push_back(wide ? static_cast<const uint32_t*>(lock.pData)[at] : static_cast<const uint16_t*>(lock.pData)[at]);
        }
    }
    std::sort(used.begin(), used.end());
    used.erase(std::unique(used.begin(), used.end()), used.end());

    std::vector<Ogre::Vector3> positions;
    {
        Ogre::HardwareVertexBufferSharedPtr buffer = data->vertexBufferBinding->getBuffer(positionElement->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes = static_cast<unsigned char*>(lock.pData);
        for(size_t index : used)
        {
            float* vertex = nullptr;
            positionElement->baseVertexPointerToElement(bytes + (data->vertexStart + index) * buffer->getVertexSize(), &vertex);
            positions.push_back(Ogre::Vector3(vertex[0], vertex[1], vertex[2]));
        }
    }
    if(positions.empty())
        return false;
    if(uvElement != nullptr)
    {
        Ogre::HardwareVertexBufferSharedPtr buffer = data->vertexBufferBinding->getBuffer(uvElement->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes = static_cast<unsigned char*>(lock.pData);
        float* uv = nullptr;
        uvElement->baseVertexPointerToElement(bytes + (data->vertexStart + used.front()) * buffer->getVertexSize(), &uv);
        archer.mUv = Ogre::Vector2(uv[0], uv[1]);
    }

    // The cord runs along the axis of the model in which its box is longest; the ends are the middles of the vertices
    // at either end along it, the thickness is the mean of the two other sides of its box
    Ogre::Vector3 low = positions.front();
    Ogre::Vector3 high = positions.front();
    for(const Ogre::Vector3& position : positions)
    {
        low.makeFloor(position);
        high.makeCeil(position);
    }
    const Ogre::Vector3 size = high - low;
    const int axis = (size.x >= size.y && size.x >= size.z) ? 0 : ((size.y >= size.z) ? 1 : 2);
    Ogre::Vector3 sumA = Ogre::Vector3::ZERO;
    Ogre::Vector3 sumB = Ogre::Vector3::ZERO;
    Ogre::Real countA = 0.0f;
    Ogre::Real countB = 0.0f;
    for(const Ogre::Vector3& position : positions)
    {
        if(position[axis] <= low[axis] + static_cast<Ogre::Real>(STRING_END_SPAN))
        {
            sumA += position;
            countA += 1.0f;
        }
        if(position[axis] >= high[axis] - static_cast<Ogre::Real>(STRING_END_SPAN))
        {
            sumB += position;
            countB += 1.0f;
        }
    }
    archer.mEndA = sumA / countA;
    archer.mEndB = sumB / countB;
    const Ogre::Real across = (size.x + size.y + size.z - size[axis]) / 4.0f;
    archer.mRadius = (across > 0.0f) ? across : static_cast<Ogre::Real>(STRING_DEFAULT_RADIUS);
    if(archer.mEndA.distance(archer.mEndB) <= 0.0f)
        return false;

    // The string is drawn away from the grip (the model origin): across the string, from the grip to its middle
    Ogre::Vector3 along = (archer.mEndB - archer.mEndA).normalisedCopy();
    Ogre::Vector3 rest = (archer.mEndA + archer.mEndB) * 0.5f;
    Ogre::Vector3 back = rest - along * rest.dotProduct(along);
    if(back.squaredLength() < 1e-10f)
        back = along.perpendicular();
    archer.mAlong = along;
    archer.mBack = back.normalisedCopy();
    archer.mSide = along.crossProduct(archer.mBack).normalisedCopy();
    return true;
}

//! \brief Removes the drawn string and the arrow of an archer
void destroyParts(Archer& archer)
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if(renderManager == nullptr)
        return;
    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    if(!archer.mStringName.empty() && sceneManager->hasManualObject(archer.mStringName))
    {
        sceneManager->getManualObject(archer.mStringName)->detachFromParent();
        sceneManager->destroyManualObject(archer.mStringName);
    }
    if(!archer.mArrowName.empty() && sceneManager->hasEntity(archer.mArrowName))
    {
        sceneManager->getEntity(archer.mArrowName)->detachFromParent();
        sceneManager->destroyEntity(archer.mArrowName);
    }
    archer.mString = nullptr;
    archer.mArrow = nullptr;
    archer.mWeapon = nullptr;
}

//! \brief Makes the drawn string and the nocked arrow of an archer on the bone of its bow. False when the bow model
//! has no string to read.
bool buildParts(Archer& archer, const Creature& creature, Ogre::Entity& body, Ogre::Entity& weapon,
    Ogre::SubEntity& stringPart, const std::string& hand)
{
    RenderManager::WeaponMount mount;
    if((body.getSkeleton() == nullptr) || !RenderManager::getWeaponMount(body.getSkeleton(), hand,
        weapon.getMesh()->getName(), mount))
        return false;
    // The pulling hand: the weapon bone of the other hand
    const std::string pullBone = (hand == "L") ? "Weapon_R" : "Weapon_L";
    if(!body.getSkeleton()->hasBone(pullBone))
        return false;
    if(!readString(weapon.getMesh(), *stringPart.getSubMesh(), archer))
        return false;

    Ogre::SceneManager* sceneManager = RenderManager::getSingleton().getSceneManager();
    archer.mBody = body.getName();
    archer.mMountBone = mount.mBoneName;
    archer.mHandBone = pullBone;
    archer.mMountOffset = mount.mOffset;
    archer.mMountRotation = mount.mRotation;
    archer.mMaterial = stringPart.getMaterialName();
    archer.mMaterialGroup = stringPart.getMaterial()->getGroup();

    const std::string stringName = STRING_PREFIX + creature.getName();
    archer.mStringName = stringName;
    if(sceneManager->hasManualObject(stringName))
        sceneManager->destroyManualObject(stringName);
    archer.mString = sceneManager->createManualObject(stringName);
    archer.mString->setDynamic(true);
    archer.mString->setCastShadows(false);
    body.attachObjectToBone(mount.mBoneName, archer.mString, mount.mRotation, mount.mOffset);

    const std::string arrowName = ARROW_PREFIX + creature.getName();
    archer.mArrowName = arrowName;
    if(sceneManager->hasEntity(arrowName))
        sceneManager->destroyEntity(arrowName);
    if(!Ogre::MeshManager::getSingleton().resourceExists(ARROW_MESH, "Graphics"))
        Ogre::MeshManager::getSingleton().load(ARROW_MESH, "Graphics");
    archer.mArrow = sceneManager->createEntity(arrowName, ARROW_MESH, "Graphics");
    archer.mArrow->setCastShadows(false);
    archer.mArrow->setVisible(false);
    body.attachObjectToBone(mount.mBoneName, archer.mArrow, mount.mRotation, mount.mOffset);
    archer.mWeapon = &weapon;
    archer.mFollowing = false;
    archer.mSinceRelease = BowStringVisuals::SNAP_SECONDS;
    return true;
}

//! \brief Where the pulling hand is and how it is turned, in the frame of the bone that carries the bow. False when a
//! bone is missing.
bool handOnBone(const Archer& archer, Ogre::Entity& body, Ogre::Vector3& position, Ogre::Quaternion& orientation)
{
    Ogre::SkeletonInstance* skeleton = body.getSkeleton();
    if((skeleton == nullptr) || !skeleton->hasBone(archer.mHandBone) || !skeleton->hasBone(archer.mMountBone))
        return false;
    Ogre::Bone* hand = skeleton->getBone(archer.mHandBone);
    Ogre::Bone* mount = skeleton->getBone(archer.mMountBone);
    const Ogre::Quaternion mountTurn = mount->_getDerivedOrientation();
    position = mountTurn.Inverse() * (hand->_getDerivedPosition() - mount->_getDerivedPosition()) /
        mount->_getDerivedScale();
    orientation = mountTurn.Inverse() * hand->_getDerivedOrientation();
    return true;
}

//! \brief The orientation of the bow model on its bone for this frame: its mount, turned around the grip by the share of
//! the aim toward the aim pose (the string upright, as the creature stands, and toward the pulling hand). The clip holds
//! the bow hand as at rest, so without the turn the bow would lie along the stretched arm.
Ogre::Quaternion bowOrientation(const Archer& archer, Ogre::Entity& body, const Ogre::Vector3& handOnMount,
    double aim)
{
    Ogre::SkeletonInstance* skeleton = body.getSkeleton();
    if((aim <= 0.0) || (skeleton == nullptr) || !skeleton->hasBone(archer.mMountBone))
        return archer.mMountRotation;
    // Upright of the creature in the frame of the bone of the bow
    Ogre::Vector3 up = Ogre::Vector3::UNIT_Z;
    if(body.getParentSceneNode() != nullptr)
        up = body.getParentSceneNode()->_getDerivedOrientation().Inverse() * up;
    up = skeleton->getBone(archer.mMountBone)->_getDerivedOrientation().Inverse() * up;
    Ogre::Vector3 toHand = handOnMount - archer.mMountOffset;
    if(toHand.squaredLength() < 1e-10f)
        return archer.mMountRotation;
    toHand.normalise();
    Ogre::Vector3 limb = up - toHand * up.dotProduct(toHand);
    if(limb.squaredLength() < 1e-10f)
        return archer.mMountRotation;
    limb.normalise();
    // The end of the string that is nearer to it stays on its side: the smaller turn
    if((archer.mMountRotation * archer.mAlong).dotProduct(limb) < 0.0f)
        limb = -limb;
    Ogre::Matrix3 model;
    model.FromAxes(archer.mAlong, archer.mBack, archer.mAlong.crossProduct(archer.mBack));
    Ogre::Matrix3 target;
    target.FromAxes(limb, toHand, limb.crossProduct(toHand));
    const Ogre::Quaternion aimed(target * model.Transpose());
    return Ogre::Quaternion::Slerp(static_cast<Ogre::Real>(std::min(1.0, aim)), archer.mMountRotation, aimed, true);
}

//! \brief Adds a tube of STRING_SIDES sides from one point to another to the string section that is being built
void addCord(Ogre::ManualObject& string, const Ogre::Vector3& from, const Ogre::Vector3& to, Ogre::Real radius,
    const Ogre::Vector2& uv, uint32_t& next)
{
    Ogre::Vector3 axis = to - from;
    if(axis.squaredLength() < 1e-12f)
        axis = Ogre::Vector3::UNIT_X;
    axis.normalise();
    Ogre::Vector3 side = axis.perpendicular();
    Ogre::Vector3 up = axis.crossProduct(side);
    for(uint32_t ring = 0; ring < 2; ++ring)
    {
        const Ogre::Vector3& centre = (ring == 0) ? from : to;
        for(uint32_t k = 0; k < STRING_SIDES; ++k)
        {
            const Ogre::Real angle = Ogre::Math::TWO_PI * (static_cast<Ogre::Real>(k) + 0.5f) /
                static_cast<Ogre::Real>(STRING_SIDES);
            Ogre::Vector3 normal = side * std::cos(angle) + up * std::sin(angle);
            string.position(centre + normal * radius);
            string.normal(normal);
            string.textureCoord(uv);
        }
    }
    for(uint32_t k = 0; k < STRING_SIDES; ++k)
    {
        const uint32_t a = next + k;
        const uint32_t b = next + (k + 1) % STRING_SIDES;
        const uint32_t c = a + STRING_SIDES;
        const uint32_t d = b + STRING_SIDES;
        string.triangle(a, b, d);
        string.triangle(a, d, c);
    }
    next += 2 * STRING_SIDES;
}

//! \brief Shapes the string from its two ends to its middle point (all in the model of the bow)
void shapeString(Archer& archer, const Ogre::Vector3& nock)
{
    if(archer.mString->getNumSections() == 0)
        archer.mString->begin(archer.mMaterial, Ogre::RenderOperation::OT_TRIANGLE_LIST, archer.mMaterialGroup);
    else
        archer.mString->beginUpdate(0);
    uint32_t next = 0;
    addCord(*archer.mString, archer.mEndA, nock, archer.mRadius, archer.mUv, next);
    addCord(*archer.mString, nock, archer.mEndB, archer.mRadius, archer.mUv, next);
    archer.mString->end();
}

//! \brief The turn of the arrow mesh (in the model of the bow) that lays it on the string: its tail on the middle of
//! the string, its shaft over the grip of the bow on the side where the pulling hand is
Ogre::Quaternion nockedArrow(const Archer& archer, const Ogre::Vector3& nock, const Ogre::Vector3& rest)
{
    const Ogre::Real side = ((nock - rest).dotProduct(archer.mSide) < 0.0f) ? -1.0f : 1.0f;
    Ogre::Vector3 direction = archer.mSide * (side * static_cast<Ogre::Real>(ARROW_REST_SIDE)) - nock;
    if(direction.squaredLength() < 1e-8f)
        direction = -archer.mBack;
    // The tip of the mesh (-y) points along the direction
    return Ogre::Vector3::NEGATIVE_UNIT_Y.getRotationTo(direction.normalisedCopy());
}

//! \brief Places the arrow with its tail on the given point and the given turn of its mesh, both in the model of the bow
void placeArrow(Archer& archer, const Creature& creature, const Ogre::Quaternion& bow, const Ogre::Vector3& tail,
    const Ogre::Quaternion& turn)
{
    Ogre::TagPoint* tagPoint = dynamic_cast<Ogre::TagPoint*>(archer.mArrow->getParentNode());
    if(tagPoint == nullptr)
        return;
    const Ogre::Real scale = static_cast<Ogre::Real>(creature.getDefinition()->getBowArrowLength() / ARROW_MESH_LENGTH);
    // The origin of the mesh lies ARROW_TAIL_Y before its tail, toward its tip (-y)
    Ogre::Vector3 origin = tail + turn * Ogre::Vector3(0.0f, -static_cast<Ogre::Real>(ARROW_TAIL_Y) * scale, 0.0f);
    tagPoint->setPosition(archer.mMountOffset + bow * origin);
    tagPoint->setOrientation(bow * turn);
    const Ogre::Real width = static_cast<Ogre::Real>(ARROW_WIDTH_FACTOR) * scale;
    tagPoint->setScale(width, scale, width);
}

//! \brief Turns a tag point of the bow (the bow itself, its string) to the orientation of the bow for this frame
void turnOnBone(Ogre::MovableObject& object, const Archer& archer, const Ogre::Quaternion& bow)
{
    Ogre::TagPoint* tagPoint = dynamic_cast<Ogre::TagPoint*>(object.getParentNode());
    if(tagPoint == nullptr)
        return;
    tagPoint->setPosition(archer.mMountOffset);
    tagPoint->setOrientation(bow);
}

//! \brief The timing of the draw from the creature type
BowStringVisuals::Timing timingOf(const CreatureDefinition& definition)
{
    BowStringVisuals::Timing timing;
    timing.mTake = definition.getBowDrawTake();
    timing.mGrip = definition.getBowDrawGrip();
    timing.mHold = definition.getBowDrawHold();
    timing.mRelease = definition.getBowDrawRelease();
    return timing;
}

//! \brief True when the creature shows its draw clip as the ranged attack
bool showsDrawClip(const Creature& creature)
{
    const Ogre::AnimationState* state = creature.getAnimationState();
    return (state != nullptr) && (creature.getAnimationStateName() == EntityAnimation::ranged_attack_anim) &&
        (state->getAnimationName() == creature.getDefinition()->getBowDrawClip());
}

//! \brief A bow model with its own skeleton and the draw clip plays that clip in step with the archer's clip: its
//! limbs bend, its string follows the drawing fingers and the drawn arrow rides on its own bone. Outside the draw clip
//! it stands at the clip start (limbs at rest, straight string, no arrow). Returns false for a bow without that clip.
bool playsOwnDraw(const Creature& creature, Ogre::Entity& weapon, const std::string& drawClip)
{
    if(!weapon.hasSkeleton() || !weapon.hasAnimationState(drawClip))
        return false;
    Ogre::AnimationState* bowState = weapon.getAnimationState(drawClip);
    bowState->setLoop(false);
    bowState->setEnabled(true);
    Ogre::Real share = 0.0f;
    const Ogre::AnimationState* bodyState = creature.getAnimationState();
    if(showsDrawClip(creature) && (bodyState != nullptr) && (bodyState->getLength() > 0.0f))
        share = bodyState->getTimePosition() / bodyState->getLength();
    bowState->setTimePosition(share * bowState->getLength());
    return true;
}

//! \brief The draw speed that ends the draw HOLD_MARGIN before the expected next shot (1 when no interval is known)
double drawSpeedFor(const BowStringVisuals::Cycle& cycle, const BowStringVisuals::Timing& timing, double clipLength,
    double clipRate)
{
    if((cycle.mShotInterval <= 0.0) || (clipRate <= 0.0))
        return 1.0;
    const double normalSeconds = timing.mHold * clipLength / clipRate;
    const double available = cycle.mShotInterval - cycle.mSinceShot - BowStringVisuals::HOLD_MARGIN;
    if(available <= 0.0)
        return BowStringVisuals::MAX_DRAW_SPEED;
    return std::max(1.0, std::min(BowStringVisuals::MAX_DRAW_SPEED, normalSeconds / available));
}
}

void BowStringVisuals::startShot(Cycle& cycle, const Timing& timing, double clipLength)
{
    cycle.mShotInterval = (cycle.mSinceShot < SHOT_MEMORY) ? cycle.mSinceShot : 0.0;
    cycle.mSinceShot = 0.0;
    cycle.mPhase = Phase::followThrough;
    cycle.mClipTime = timing.mRelease * clipLength;
    cycle.mHeld = 0.0;
    cycle.mDrawSpeed = 1.0;
}

bool BowStringVisuals::stepCycle(Cycle& cycle, const Timing& timing, double clipLength, double clipSeconds,
    double gameSeconds)
{
    cycle.mSinceShot = std::min(SHOT_MEMORY, cycle.mSinceShot + gameSeconds);
    if(cycle.mPhase == Phase::off)
        return false;

    if(cycle.mPhase == Phase::followThrough)
    {
        cycle.mClipTime += clipSeconds;
        if(cycle.mClipTime < clipLength)
            return true;
        // The clip has come round: the draw of the next arrow starts from the clip start
        cycle.mPhase = Phase::draw;
        cycle.mDrawSpeed = drawSpeedFor(cycle, timing, clipLength, (gameSeconds > 0.0) ? clipSeconds / gameSeconds : 0.0);
        cycle.mClipTime = 0.0;
        return true;
    }

    if(cycle.mPhase == Phase::draw)
    {
        cycle.mClipTime += clipSeconds * cycle.mDrawSpeed;
        if(cycle.mClipTime < timing.mHold * clipLength)
            return true;
        cycle.mClipTime = timing.mHold * clipLength;
        cycle.mPhase = Phase::hold;
        cycle.mHeld = 0.0;
        return true;
    }

    // Held at full draw until the next shot; without one the archer lowers the bow
    cycle.mHeld += gameSeconds;
    if(cycle.mHeld < HOLD_LIMIT)
        return true;
    cycle.mPhase = Phase::off;
    return false;
}

bool BowStringVisuals::followsHand(const Cycle& cycle, const Timing& timing, double clipLength)
{
    return (cycle.mPhase == Phase::hold) ||
        ((cycle.mPhase == Phase::draw) && (cycle.mClipTime >= timing.mGrip * clipLength));
}

bool BowStringVisuals::carriesArrow(const Cycle& cycle, const Timing& timing, double clipLength)
{
    return (cycle.mPhase == Phase::draw) && (cycle.mClipTime >= timing.mTake * clipLength) &&
        (cycle.mClipTime < timing.mGrip * clipLength);
}

double BowStringVisuals::aimShare(const Cycle& cycle, const Timing& timing, double clipLength)
{
    double share = 0.0;
    if(cycle.mPhase == Phase::hold)
        share = 1.0;
    else if((cycle.mPhase == Phase::draw) && (timing.mHold > timing.mGrip))
        share = (cycle.mClipTime - timing.mGrip * clipLength) / ((timing.mHold - timing.mGrip) * 0.5 * clipLength);
    else if((cycle.mPhase == Phase::followThrough) && (timing.mRelease < 1.0))
        share = 1.0 - (cycle.mClipTime - timing.mRelease * clipLength) / ((1.0 - timing.mRelease) * clipLength);
    share = std::max(0.0, std::min(1.0, share));
    return share * share * (3.0 - 2.0 * share);
}

double BowStringVisuals::snapShare(double sinceRelease)
{
    if(sinceRelease >= SNAP_SECONDS)
        return 0.0;
    const double left = 1.0 - std::max(0.0, sinceRelease) / SNAP_SECONDS;
    return left * left;
}

double BowStringVisuals::gripShare(double sinceGrip)
{
    const double share = std::max(0.0, std::min(1.0, sinceGrip / GRIP_SECONDS));
    return share * share * (3.0 - 2.0 * share);
}

void BowStringVisuals::clipStarted(Creature& creature)
{
    const CreatureDefinition* definition = creature.getDefinition();
    if((definition == nullptr) || !definition->drawsBow())
        return;
    if(!showsDrawClip(creature))
    {
        std::map<std::string, Archer>::iterator it = sArchers.find(creature.getName());
        if(it != sArchers.end())
            it->second.mCycle.mPhase = Phase::off;
        return;
    }
    // A shot: the clip starts where the hand lets the string go
    Ogre::AnimationState* state = creature.getAnimationState();
    Archer& archer = sArchers[creature.getName()];
    startShot(archer.mCycle, timingOf(*definition), static_cast<double>(state->getLength()));
    state->setTimePosition(static_cast<Ogre::Real>(archer.mCycle.mClipTime));
}

bool BowStringVisuals::advanceClip(Creature& creature, double clipSeconds, double gameSeconds)
{
    const CreatureDefinition* definition = creature.getDefinition();
    if((definition == nullptr) || !definition->drawsBow())
        return false;
    std::map<std::string, Archer>::iterator it = sArchers.find(creature.getName());
    if(it == sArchers.end())
        return false;
    Cycle& cycle = it->second.mCycle;
    if(!showsDrawClip(creature))
    {
        cycle.mPhase = Phase::off;
        return false;
    }
    if(cycle.mPhase == Phase::off)
        return false;

    Ogre::AnimationState* state = creature.getAnimationState();
    if(!stepCycle(cycle, timingOf(*definition), static_cast<double>(state->getLength()), clipSeconds, gameSeconds))
    {
        // No new shot for a while: out of the fight the bow is at rest as in the idle clip
        RenderManager::getSingleton().rrSetObjectAnimationState(&creature, EntityAnimation::idle_anim, true);
        return true;
    }
    state->setTimePosition(static_cast<Ogre::Real>(cycle.mClipTime));
    return true;
}

void BowStringVisuals::update(Creature& creature, double gameSeconds)
{
    const CreatureDefinition* definition = creature.getDefinition();
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if(creature.getIsOnServerMap() || (definition == nullptr) || !definition->drawsBow() || (renderManager == nullptr))
        return;

    Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
    std::string hand;
    const Weapon* bow = findBow(creature, hand);
    const std::string bodyName = creature.getOgreNamePrefix() + creature.getName();
    const std::string weaponName = (bow == nullptr) ? std::string() :
        bow->getOgreNamePrefix() + hand + "_" + creature.getName();
    if((bow == nullptr) || !sceneManager->hasEntity(bodyName) || !sceneManager->hasEntity(weaponName))
    {
        destroy(creature);
        return;
    }
    Ogre::Entity* body = sceneManager->getEntity(bodyName);
    Ogre::Entity* weapon = sceneManager->getEntity(weaponName);
    // A bow with its own skeleton draws itself in the fist: no string, arrow or turn of the bow is made here
    if(playsOwnDraw(creature, *weapon, definition->getBowDrawClip()))
    {
        std::map<std::string, Archer>::iterator own = sArchers.find(creature.getName());
        if(own != sArchers.end())
            destroyParts(own->second);
        return;
    }
    Ogre::SubEntity* stringPart = findStringPart(*weapon);
    if(stringPart == nullptr)
    {
        destroy(creature);
        return;
    }

    Archer& archer = sArchers[creature.getName()];
    if(archer.mFailedWeapon == weapon)
        return;
    archer.mString = (!archer.mStringName.empty() && sceneManager->hasManualObject(archer.mStringName)) ?
        sceneManager->getManualObject(archer.mStringName) : nullptr;
    archer.mArrow = (!archer.mArrowName.empty() && sceneManager->hasEntity(archer.mArrowName)) ?
        sceneManager->getEntity(archer.mArrowName) : nullptr;
    // A new weapon entity, a new quality material or a new body (its bones took the string along) make it anew
    if((archer.mString == nullptr) || (archer.mArrow == nullptr) || !archer.mString->isAttached() ||
       (archer.mWeapon != weapon) ||
       (archer.mMaterial != stringPart->getMaterialName()))
    {
        destroyParts(archer);
        if(!buildParts(archer, creature, *body, *weapon, *stringPart, hand))
        {
            destroyParts(archer);
            archer.mFailedWeapon = weapon;
            stringPart->setVisible(true);
            return;
        }
    }
    stringPart->setVisible(false);
    // The string and the arrow are seen with the bow (a guest at a tavern table hides its weapons)
    const bool shown = weapon->isVisible();
    archer.mString->setVisible(shown);

    const double clipLength = (creature.getAnimationState() == nullptr) ? 0.0 :
        static_cast<double>(creature.getAnimationState()->getLength());
    const BowStringVisuals::Timing timing = timingOf(*definition);
    const bool inCycle = showsDrawClip(creature);
    Ogre::Vector3 handOnMount;
    Ogre::Quaternion handTurn;
    const bool handKnown = handOnBone(archer, *body, handOnMount, handTurn);
    // The bow turns upright around the grip while it is drawn; the string, the arrow and the hand follow its model
    const Ogre::Quaternion bowTurn = handKnown ?
        bowOrientation(archer, *body, handOnMount, inCycle ? aimShare(archer.mCycle, timing, clipLength) : 0.0) :
        archer.mMountRotation;
    if(weapon->getParentNode() != nullptr)
        turnOnBone(*weapon, archer, bowTurn);
    turnOnBone(*archer.mString, archer, bowTurn);
    const Ogre::Vector3 hand3 = bowTurn.Inverse() * (handOnMount - archer.mMountOffset);
    const bool holds = inCycle && handKnown && followsHand(archer.mCycle, timing, clipLength);
    const bool carries = inCycle && handKnown && carriesArrow(archer.mCycle, timing, clipLength);
    const Ogre::Vector3 rest = (archer.mEndA + archer.mEndB) * 0.5f;
    Ogre::Vector3 nock = rest;
    // The tail of a drawn arrow is in the hand; the string comes to it
    Ogre::Vector3 tail = rest;
    if(holds)
    {
        // The middle of the string goes where the hand is, never in front of its rest line; when the hand grips it,
        // it comes to the hand within GRIP_SECONDS
        if(!archer.mFollowing)
        {
            archer.mGripFrom = rest + (archer.mLastNock - rest) * static_cast<Ogre::Real>(snapShare(archer.mSinceRelease));
            archer.mSinceGrip = 0.0;
        }
        else
            archer.mSinceGrip += gameSeconds;
        Ogre::Vector3 held = hand3;
        const Ogre::Real behind = (held - rest).dotProduct(archer.mBack);
        if(behind < 0.0f)
            held -= archer.mBack * behind;
        nock = archer.mGripFrom + (held - archer.mGripFrom) * static_cast<Ogre::Real>(gripShare(archer.mSinceGrip));
        archer.mLastNock = nock;
        tail = held;
        archer.mFollowing = true;
    }
    else
    {
        // Let go: the string snaps straight back to its rest line
        if(archer.mFollowing)
        {
            archer.mFollowing = false;
            archer.mSinceRelease = 0.0;
        }
        else
            archer.mSinceRelease += gameSeconds;
        nock = rest + (archer.mLastNock - rest) * static_cast<Ogre::Real>(snapShare(archer.mSinceRelease));
    }
    shapeString(archer, nock);

    // The new arrow lies in the pulling hand like a weapon (tip along +z of the weapon model, see the weapon mounts)
    // until the hand grips the string; then it comes onto the string within GRIP_SECONDS
    const Ogre::Quaternion inHand = bowTurn.Inverse() * handTurn * archer.mMountRotation *
        Ogre::Vector3::NEGATIVE_UNIT_Y.getRotationTo(Ogre::Vector3::UNIT_Z);
    archer.mArrow->setVisible(shown && (holds || carries));
    if(shown && carries)
        placeArrow(archer, creature, bowTurn, hand3, inHand);
    else if(shown && holds)
    {
        const Ogre::Real share = static_cast<Ogre::Real>(gripShare(archer.mSinceGrip));
        placeArrow(archer, creature, bowTurn, tail,
            Ogre::Quaternion::Slerp(share, inHand, nockedArrow(archer, tail, rest), true));
    }
}

void BowStringVisuals::destroy(Creature& creature)
{
    std::map<std::string, Archer>::iterator it = sArchers.find(creature.getName());
    if(it == sArchers.end())
        return;
    // The bow keeps its own string again and sits on its mount
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    if((renderManager != nullptr) && (it->second.mWeapon != nullptr))
    {
        std::string hand;
        const Weapon* bow = findBow(creature, hand);
        const std::string weaponName = (bow == nullptr) ? std::string() :
            bow->getOgreNamePrefix() + hand + "_" + creature.getName();
        Ogre::SceneManager* sceneManager = renderManager->getSceneManager();
        if(!weaponName.empty() && sceneManager->hasEntity(weaponName) &&
           (sceneManager->getEntity(weaponName) == it->second.mWeapon))
        {
            Ogre::SubEntity* stringPart = findStringPart(*it->second.mWeapon);
            if(stringPart != nullptr)
                stringPart->setVisible(true);
            turnOnBone(*it->second.mWeapon, it->second, it->second.mMountRotation);
        }
    }
    destroyParts(it->second);
    sArchers.erase(it);
}
