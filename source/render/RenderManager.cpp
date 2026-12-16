/*!
 *  \file   RenderManager.cpp
 *  \date   26 March 2001
 *  \author oln, paul424
 *  \brief  handles the render requests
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

#include "render/FrameStallTrace.h"
#include "utils/ContentPackages.h"
#include "render/RenderManager.h"
#include "ODApplication.h"
#include "render/GroundShadowCameraSetup.h"
#include "render/ShadowCasterSceneManager.h"

#include "camera/CullingManager.h"
#include "gamemap/RoomObjectBounds.h"
#include "gamemap/RoomObjectStep.h"

#include "entities/BuildingObject.h"
#include "entities/ChickenEntity.h"
#include "entities/ChickenPose.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/DirtPileEntity.h"
#include "entities/DoorEntity.h"
#include "entities/GameEntity.h"
#include "entities/GameEntityType.h"
#include "entities/InnkeeperEntity.h"
#include "entities/MapLight.h"
#include "entities/MovableGameEntity.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/Tile.h"
#include "entities/TreasuryObject.h"
#include "entities/Weapon.h"
#include "entities/ItemBagEntity.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/TileSet.h"
#include "modes/ModeManager.h"
#include "render/CreatureCombatReactions.h"
#include "render/CreatureOverlayStatus.h"
#include "render/CreatureReactions.h"
#include "render/DebugDrawer.h"
#include "render/MovableTextOverlay.h"
#include "render/ODFrameListener.h"
#include "render/LooseGoldMesh.h"
#include "render/MenuDisplayShading.h"
#include "render/TreasuryCreatureRules.h"
#include "render/TwoWeaponStrike.h"
#include "render/WeaponTrail.h"
#include "render/TreasuryGoldMesh.h"
#include "sound/SoundEffectsManager.h"
#include "rooms/HatcheryCoopHouse.h"
#include "rooms/KeeperWealth.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
#include "rooms/TreasuryGoldLayer.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/ResourceManager.h"
#include "utils/Random.h"

#include <cctype>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <set>
#include <vector>


#include <OgreBone.h>
#include <OgreAnimation.h>
#include <OgreAnimationTrack.h>
#include <OgreKeyFrame.h>
#include <OgreManualObject.h>
#include <OgreCamera.h>
#include <OgreCompositorManager.h>
#include <OgreEntity.h>
#include <OgreSubEntity.h>
#include <OgreMaterialManager.h>
#include <OgreMesh.h>
#include <OgreMovableObject.h>
#include <OgreOverlayContainer.h>
#include <OgreParticleEmitter.h>
#include <OgreParticleSystem.h>
#include <OgreParticleSystemManager.h>
#include <OgrePrerequisites.h>
#include <OgreQuaternion.h>
#include <OgreSceneManager.h>
#include <OgreSceneNode.h>
#include <OgreShadowCameraSetupLiSPSM.h>
#include <OgreSkeleton.h>
#include <OgreSkeletonInstance.h>
#include <OgreTagPoint.h>
#include <OgreSubEntity.h>
#include <OgreSubMesh.h>
#include <OgreRoot.h>
#include <OgreRenderWindow.h>
#include <OgreTechnique.h>
#include <OgreViewport.h>
#include <OISKeyboard.h>
#include <Overlay/OgreOverlay.h>
#include <Overlay/OgreOverlayManager.h>
#include <Overlay/OgreOverlaySystem.h>
#include <RTShaderSystem/OgreShaderExHardwareSkinning.h>
#include <RTShaderSystem/OgreShaderGenerator.h>
#include <RTShaderSystem/OgreShaderRenderState.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <functional>
#include <utility>

template<> RenderManager* Ogre::Singleton<RenderManager>::msSingleton = nullptr;

const uint8_t RenderManager::OD_RENDER_QUEUE_ID_GUI = 101;

const Ogre::Real RenderManager::BLENDER_UNITS_PER_OGRE_UNIT = 10.0f;

const Ogre::Real KEEPER_HAND_POS_Z = 20.0;
const Ogre::Real RenderManager::KEEPER_HAND_WORLD_Z = KEEPER_HAND_POS_Z / RenderManager::BLENDER_UNITS_PER_OGRE_UNIT;

//! Seconds before the creatures that stand around look at the hand that slaps again
const double SLAP_LOOK_INTERVAL = 1.0;

const Ogre::Real KEEPER_HAND_CREATURE_PICKED_OFFSET = 0.05f;
const Ogre::Real KEEPER_HAND_CREATURE_PICKED_SCALE = 0.05f;
const Ogre::Real CREATURE_DROP_ANIMATION_DURATION = 0.35f;
//! Rotation around the x axis that lays a standing creature on the ground.
const float CREATURE_LIE_PITCH_DEGREES = -90.0f;
//! Existing bed-settling duration, also used to return naturally to the stored standing pose.
static const Ogre::Real CREATURE_SLEEP_TRANSITION_DURATION = 1.2f;
//! Number of keyframe intervals sampled for the generated sleep entry animation.
static const unsigned int SLEEP_SETTLE_KEY_COUNT = 36;
//! Breathing of a sleeping creature: relative body growth, period in seconds and the part of it
//! that widens the body.
static const Ogre::Real SLEEP_BREATH_AMPLITUDE = 0.008f;
static const Ogre::Real SLEEP_BREATH_PERIOD = 4.0f;
static const Ogre::Real SLEEP_BREATH_WIDTH_RATIO = 0.4f;
//! A bed is only used if it is closer than this (squared distance in tiles) to the creature.
static const Ogre::Real SLEEP_BED_MAX_SQUARED_DISTANCE = 1.0f;
//! Gap between the mattress and the sleeping creature.
static const Ogre::Real SLEEP_BED_CLEARANCE = 0.01f;
//! Reuse the hand's short four-frame pose blend when entering a native wake clip.
static const Ogre::Real CREATURE_WAKE_BLEND_DURATION = 4.0f / 30.0f;
//! Length of the blend between a seated tavern clip and any other clip, in seconds.
static const Ogre::Real CREATURE_SEAT_BLEND_DURATION = 0.3f;
//! Length of the blend into the bent over RelievePit clip and out of it, in seconds: the creature bends down once and
//! straightens up once while the clip itself loops only the bent over pose.
static const Ogre::Real CREATURE_BEND_BLEND_DURATION = 1.0f;

//! Seconds a room construction burst stays in the scene. It is longer than the emitter
//! duration plus the particle lifetime, so the last particles fade out before it is removed.
const Ogre::Real ROOM_CONSTRUCTION_EFFECT_DURATION = 1.1f;
//! Height of the burst above the tile floor, so it is not hidden by the ground.
const Ogre::Real ROOM_CONSTRUCTION_EFFECT_HEIGHT = 0.05f;
const Ogre::Real CREATURE_COMBAT_IMPACT_DURATION = 0.55f;
//! A turn of a creature to its target that is smaller than this angle (radians) is not animated
const Ogre::Real CREATURE_TURN_MIN_ANGLE = 0.05f;
//! Seconds of a turn without any angle and the extra seconds of a half turn (180 degrees)
const Ogre::Real CREATURE_TURN_BASE_DURATION = 0.12f;
const Ogre::Real CREATURE_TURN_HALF_TURN_DURATION = 0.14f;
//! A turn is given up when the orientation differs from the last one it set by more than this angle (radians)
const Ogre::Real CREATURE_TURN_INTERRUPT_TOLERANCE = 0.02f;
//! Seconds a feather effect of the hatchery lives: the feathers tumble down for about two seconds
const Ogre::Real CHICKEN_FEATHER_EFFECT_DURATION = 2.6f;
//! Height above the corpse position at which its fly swarm hovers
const Ogre::Real CORPSE_SWARM_HEIGHT = 0.35f;
//! Mesh of the twig broom a worker holds in both hands while it sweeps (Clean clip, INGAME-QS-10 K26). The handle
//! runs along +z from its end, the lowest point of the mesh, to the twigs
const std::string CLEANING_BROOM_MESH = "CleaningBroom.mesh";
//! Prefix of the name of the broom entity of a worker
const std::string CLEANING_BROOM_PREFIX = "CleaningBroom_";
//! The broom follows both hands of the worker in every frame (placeCleaningBroom), like a stick held at its end: the
//! upper hand holds the end of the handle, which stays below the chin, the lower hand holds it further down and the
//! twigs rest on the floor in front. The width of the broom is this share of the height of the worker's mesh, its length
//! is stretched to reach the floor. All values below are shares of that height; checked by
//! source/tests/check_cleaning_broom_k26.py
const Ogre::Real CLEANING_BROOM_HEIGHT_SHARE = 0.75f;
//! The handle runs this far in front of the middle of both palms, in the hollow of the hands
const Ogre::Real CLEANING_BROOM_FORWARD = 0.01f;
//! The handle ends this far below the middle of the upper palm (measured along the handle)
const Ogre::Real CLEANING_BROOM_END_DROP = 0.022f;
//! The far end of the twigs stays at least this far in front of the middle of the body, clear of the feet
const Ogre::Real CLEANING_BROOM_MIN_REACH = 0.35f;
//! Height over the floor of the far end of the twig bundle's middle line
const Ogre::Real CLEANING_BROOM_TIP_HEIGHT = 0.037f;
//! With the upper hand less than this above the lower one (blending in or out of the clip) the broom is not shown
const Ogre::Real CLEANING_BROOM_MIN_HAND_STEP = 0.08f;
//! Suffix of the name of the scene node that carries the broom
const std::string CLEANING_BROOM_NODE_SUFFIX = "_node";
//! A worker whose Clean clip was animated with a broom model has that model as "<mesh name>Broom.mesh" (Ziv.mesh:
//! ZivBroom.mesh), set in the space of its weapon bone Weapon_R with the weapon mount; it hangs on that bone exactly as
//! the clip holds it instead of the broom placed between both hands
const std::string OWN_BROOM_MESH_SUFFIX = "Broom.mesh";
//! Prefix of the name of the prop a figure holds while one clip plays, and of the scene node of a standing prop
const std::string CLIP_PROP_PREFIX = "ClipProp_";
const std::string CLIP_PROP_NODE_SUFFIX = "_node";
//! Lean: the pick stands on its head in front of the worker, the end of its handle under the resting hands. The end
//! lies this share of the height below the weapon mounts and the pick this share of the height further forward
const std::string LEAN_PICK_MESH = "DwarfPick.mesh";
const Ogre::Real LEAN_PICK_TOP_DROP = 0.035f;
const Ogre::Real LEAN_PICK_FORWARD = 0.045f;
//! Sharpen: the left hand holds the short sword flat before the belly, the tip towards the stroking right hand
const std::string SHARPEN_SWORD_MESH = "ShortSword.mesh";
const Ogre::Real SHARPEN_SWORD_HEIGHT_SHARE = 0.42f;
const Ogre::Vector3 SHARPEN_SWORD_DIRECTION(-1.0f, -0.3f, 0.12f);
//! HerbSniff: the higher hand holds the bunch of herbs between its finger tips under the nose
const std::string SNIFF_HERB_MESH = "HerbBundle.mesh";
const Ogre::Real SNIFF_HERB_HEIGHT_SHARE = 0.10f;
const Ogre::Real SNIFF_HERB_FINGER_REACH = 0.11f;
const Ogre::Vector3 SNIFF_HERB_SHIFT(0.0f, -0.02f, -0.045f);
const Ogre::Vector3 SNIFF_HERB_DIRECTION(0.0f, 0.45f, 1.0f);
//! The herbs are held this share of their length above the lower end of the stems
const Ogre::Real SNIFF_HERB_GRIP_SHARE = 0.12f;
//! Pour: the left hand of the innkeeper holds the tavern jug by the lower end of its handle. The handle point lies at
//! these mesh units (the jug mesh is 1 unit high: handle on +x, spout on -x, base at z = 0), and the palm this share of the
//! innkeeper's height along the fingers from the hand bone. At the start of the clip the jug stands upright, its spout
//! towards the other hand; the rolling hand then tips it over the mug
const std::string POUR_JUG_MESH = "TavernJug.mesh";
const std::string POUR_JUG_BONE = "LeftHand";
const Ogre::Real POUR_JUG_HEIGHT_SHARE = 0.17f;
const Ogre::Vector3 POUR_JUG_GRIP(0.40f, 0.0f, 0.32f);
const Ogre::Real POUR_JUG_PALM_REACH = 0.07f;
//! The base ring of the jug (centre x, centre y, radius in mesh units) never goes below the counter top,
//! which lies this share of the innkeeper's height above the floor (TavernCounter.mesh, 0.4125 of 0.7859)
const Ogre::Vector3 POUR_JUG_BASE_RING(-0.09f, 0.0f, 0.365f);
const Ogre::Real POUR_JUG_COUNTER_SHARE = 0.5248f;
//! Points on the base ring that are tested against the counter top
const int POUR_JUG_RING_POINTS = 12;
//! RattleShake: the right hand of the infirmary shaman holds the rattle by its handle (this point in mesh units of the
//! 1 unit high rattle, handle end at z = 0) in its palm, this share of her height along the fingers from the hand bone,
//! the rattle as long as this share of her height and pointing up and forwards while she shakes it (pose in the middle
//! of the clip)
const std::string RATTLE_MESH = "InfirmaryRattle.mesh";
const std::string RATTLE_BONE = "RightHand";
const Ogre::Real RATTLE_HEIGHT_SHARE = 0.28f;
const Ogre::Vector3 RATTLE_GRIP(0.14f, 0.0f, 0.2f);
const Ogre::Real RATTLE_PALM_REACH = 0.05f;
const Ogre::Vector3 RATTLE_DIRECTION(0.0f, -0.5f, 1.0f);
//! TripOverBucket: the bucket hangs on the root bone Bucket of the shaman's skeleton, which carries it through the clip
//! (it stands before her feet, her toe catches its rim, it tips over and rolls away); the bone sits in the middle of the
//! bucket floor with its z axis from the floor to the opening, so the mesh (base at z = 0) hangs on it without offset,
//! as high as this share of her height
const std::string TRIP_BUCKET_MESH = "InfirmaryBucket.mesh";
const std::string TRIP_BUCKET_BONE = "Bucket";
const Ogre::Real TRIP_BUCKET_HEIGHT_SHARE = 0.12f;
//! PotionTaste: the flask hangs on the root bone Flask of the shaman's skeleton, which carries it through the clip (it
//! sits on her palm and tips while she drinks); the bone sits in the middle of the flask base with its z axis from the
//! base to the neck, so the mesh (base at z = 0) hangs on it without offset, as high as this share of her height
const std::string FLASK_MESH = "InfirmaryFlask.mesh";
const std::string FLASK_BONE = "Flask";
const Ogre::Real FLASK_HEIGHT_SHARE = 0.075f;
//! SitDiceWin and SitDiceLose of a tavern guest: two dice (the same mesh twice, this big in the model space of the guest,
//! the mesh is 1 unit high) lie side by side this far apart between the palms of both hands (this share of the guest's
//! height along the fingers from each hand bone) while the hands shake them, up to this share of the clip, the throw;
//! then they lie on the table top straight before the guest, this far in front of it. The table top lies TAVERN_TABLE_TOP above
//! the floor of the room (TavernTable.mesh), which is TAVERN_TABLE_TOP / level scale in the model space of the guest
const std::string DIE_MESH = "TavernDie.mesh";
const Ogre::Real DIE_SIZE = 0.05f;
const Ogre::Real DICE_GAP = 0.07f;
const Ogre::Real DICE_PALM_REACH = 0.05f;
const Ogre::Real DICE_THROW_SHARE = 0.35f;
const Ogre::Real DICE_TABLE_REACH = 0.2f;
const Ogre::Real TAVERN_TABLE_TOP = 0.4425f;
//! Suffix of the name of the second die and of its scene node
const std::string SECOND_DIE_SUFFIX = "_2";

//! \brief Position and orientation of a bone in model space at this share of the length of a clip, read from the tracks
//! of the clip without touching the pose of the entity. False when the skeleton has no such bone or clip.
bool getClipBonePose(const Ogre::Skeleton& skeleton, const std::string& clip, const std::string& boneName,
    Ogre::Real timeShare, Ogre::Vector3& position, Ogre::Quaternion& orientation)
{
    if(!skeleton.hasBone(boneName) || !skeleton.hasAnimation(clip))
        return false;

    const Ogre::Animation* animation = skeleton.getAnimation(clip);
    const Ogre::Real time = timeShare * animation->getLength();
    std::vector<const Ogre::Bone*> chain;
    for(const Ogre::Node* node = skeleton.getBone(boneName); node != nullptr; node = node->getParent())
        chain.push_back(static_cast<const Ogre::Bone*>(node));

    position = Ogre::Vector3::ZERO;
    orientation = Ogre::Quaternion::IDENTITY;
    for(std::vector<const Ogre::Bone*>::reverse_iterator it = chain.rbegin(); it != chain.rend(); ++it)
    {
        const Ogre::Bone* bone = *it;
        Ogre::Vector3 localPosition = bone->getInitialPosition();
        Ogre::Quaternion localOrientation = bone->getInitialOrientation();
        if(animation->hasNodeTrack(bone->getHandle()))
        {
            Ogre::TransformKeyFrame key(nullptr, time);
            animation->getNodeTrack(bone->getHandle())->getInterpolatedKeyFrame(Ogre::TimeIndex(time), &key);
            localPosition += key.getTranslate();
            localOrientation = localOrientation * key.getRotation();
        }
        position += orientation * localPosition;
        orientation = orientation * localOrientation;
    }
    return true;
}

//! \brief Position and orientation of a bone in model space in the middle of a clip, read from the tracks of the clip
//! without touching the pose of the entity. False when the skeleton has no such bone or clip.
bool getMidClipBonePose(const Ogre::Skeleton& skeleton, const std::string& clip, const std::string& boneName,
    Ogre::Vector3& position, Ogre::Quaternion& orientation)
{
    return getClipBonePose(skeleton, clip, boneName, 0.5f, position, orientation);
}

//! \brief True for the clips that show a clip prop chosen by the clip alone: HerbSniff, RattleShake, TripOverBucket and
//! PotionTaste of the infirmary shaman, Pour of the innkeeper and the dice outcome clips of a tavern guest.
bool isClipWithProp(const std::string& clip)
{
    return (clip == EntityAnimation::herb_sniff_anim) || (clip == EntityAnimation::rattle_shake_anim) ||
        (clip == EntityAnimation::trip_over_bucket_anim) || (clip == EntityAnimation::potion_taste_anim) ||
        (clip == InnkeeperPose::pour) || (clip == EntityAnimation::sit_dice_win_anim) ||
        (clip == EntityAnimation::sit_dice_lose_anim);
}

//! \brief Rotation that puts the z axis of a mesh on the direction and its x axis as near to the hint as possible.
Ogre::Quaternion alignMeshAxes(const Ogre::Vector3& direction, const Ogre::Vector3& xHint)
{
    const Ogre::Vector3 zAxis = direction.normalisedCopy();
    const Ogre::Vector3 xAxis = (xHint - zAxis * xHint.dotProduct(zAxis)).normalisedCopy();
    return Ogre::Quaternion(xAxis, zAxis.crossProduct(xAxis), zAxis);
}
//! Mesh of the mug a guest of a tavern holds in its right hand while it drinks
const std::string TAVERN_MUG_MESH = "TavernMug.mesh";
//! Prefix of the name of the mug entity of a creature
const std::string TAVERN_MUG_PREFIX = "TavernMug_";
//! The mug is this much wider and deeper than its mesh (decision 863: a tankard that reads from the game camera, 0.23
//! instead of 0.13 tiles across). Its length, from the grip to the rim, stays, so the drink clips still bring the rim to
//! the mouth; checked against the table in SitDrink by source/tests/check_tavern_stools_863.py.
const Ogre::Real TAVERN_MUG_GIRTH_SCALE = 1.8f;
//! Decision 901: a hand holds the mug at its middle, not at its foot. On Weapon_R the mug is shifted this far along the x
//! axis of the bone (its foot side), so the hand grips the tankard, the mug can stand on the table with the hand above the
//! table top, and the drink clips (tools/author_tavern_drink.py) bring its rim, not the hand, to the mouth. The hand of the
//! Defender (a limb mount) has the same shift in its offset.
const Ogre::Real TAVERN_MUG_GRIP_SHIFT = 0.1f;

//! \brief Where a guest whose skeleton has no Weapon_R bone holds its mug: on the paw, claw, feeler or front tentacle that
//! its drink clips raise (decision 834: every guest holds a mug in every drink). The turn stands the mug upright in the
//! rest pose of the bone (its rim along the -x axis of the mesh points up), the offset puts its foot on the middle of the
//! limb (in the frame of the bone; the hand of the Defender holds the middle of the mug, TAVERN_MUG_GRIP_SHIFT lower) and
//! the scale is at least 0.67, so that even the mug of a small body is 0.12 tiles
//! tall and readable from the game camera (decision 863; decision 834 had kept it at 0.3 of the height of a small body,
//! 0.06 tiles on the spider). Values from the rest poses of the models (decision 834); checked against them by
//! source/tests/check_tavern_drink_834.py.
struct TavernMugLimbMount
{
    const char* mSkeleton;
    const char* mBone;
    Ogre::Real mW;
    Ogre::Real mX;
    Ogre::Real mY;
    Ogre::Real mZ;
    Ogre::Real mOffsetX;
    Ogre::Real mOffsetY;
    Ogre::Real mOffsetZ;
    Ogre::Real mScale;
};

const TavernMugLimbMount TAVERN_MUG_LIMB_MOUNTS[] =
{
    { "CaveHornet.skeleton", "Leg1low_R", 0.5706f, 0.0f, 0.081f, 0.8172f, -0.00927217250429f, 0.02282818196546f, -0.02555186825649f, 0.67f },
    { "Defender.skeleton", "RightHand", 0.0343f, 0.0000f, -0.9994f, -0.0001f, -0.0998f, 0.0000f, 0.0069f, 1.00f }
};

//! \brief Finds the limb mount of the mug for a skeleton without a Weapon_R bone: the entry of the skeleton, or else the
//! first entry whose bone the skeleton has.
//! \return False when the skeleton has none of the bones.
static bool findTavernMugLimbMount(const Ogre::Skeleton* skeleton, const TavernMugLimbMount*& found)
{
    found = nullptr;
    for(const TavernMugLimbMount& mount : TAVERN_MUG_LIMB_MOUNTS)
    {
        if(!skeleton->hasBone(mount.mBone))
            continue;

        if(skeleton->getName() == mount.mSkeleton)
        {
            found = &mount;
            return true;
        }
        if(found == nullptr)
            found = &mount;
    }
    return found != nullptr;
}
//! Name of the particle template of the little birds that circle over a knocked-out creature
const std::string DUEL_BIRDS_TEMPLATE = "DuelBirds";
//! Prefix of the name of the bird particle system (and its node, with the suffix _node) of a creature
const std::string DUEL_BIRDS_PREFIX = "DuelBirds_";
//! Extra height of the bird node above the position of a knocked-out creature. The particle template DuelBirds already
//! emits its birds 0.3 tiles above its node, which is the height the little birds circle at, so no more is added here.
const Ogre::Real DUEL_BIRDS_HEIGHT = 0.0f;

const Ogre::ColourValue BASE_AMBIENT_VALUE = Ogre::ColourValue(0.3f, 0.3f, 0.3f);

const Ogre::Real RenderManager::DRAGGABLE_NODE_HEIGHT = 3.0f;

//! The material of a gold wall of density 100 % and the prefix of its clone for the editor drag container
static const std::string GOLD_WALL_MATERIAL = "Gold";
static const std::string LIFTED_MATERIAL_PREFIX = "Lifted";
static const std::string GRAPHICS_RESOURCE_GROUP = "Graphics";
//! The number of different gold densities (50, 100 and 150 percent)
static const uint32_t NB_GOLD_DENSITIES = 3;

//! \brief Returns the name of the material of a gold wall of the given density (Gold, Gold50 or Gold150);
//! lifted selects the clone for the editor drag container (the name with the prefix Lifted).
std::string RenderManager::goldWallMaterialName(uint32_t density, bool lifted)
{
    std::string name = GOLD_WALL_MATERIAL;
    if((density == Tile::GOLD_DENSITY_LOW) || (density == Tile::GOLD_DENSITY_HIGH))
        name += Helper::toString(density);
    if(lifted)
        name = LIFTED_MATERIAL_PREFIX + name;
    return name;
}

//! \brief Clones the gold wall material of every density into its lifted variant, which ignores the height of the
//! dragged tiles (dirty hack, please look at the Gold.material file).
void RenderManager::createLiftedGoldMaterials()
{
    uint32_t density = Tile::GOLD_DENSITY_DEFAULT;
    for(uint32_t count = 0; count < NB_GOLD_DENSITIES; ++count)
    {
        Ogre::MaterialPtr liftedGold = Ogre::MaterialManager::getSingleton().getByName(
            goldWallMaterialName(density, false))->clone(goldWallMaterialName(density, true));
        liftedGold->getTechnique(0)->getPass(liftedGold->getTechnique(0)->getNumPasses() - 1)->getVertexProgramParameters()->setNamedConstant("height",DRAGGABLE_NODE_HEIGHT);
        density = Tile::nextGoldDensity(density);
    }
}

//! \brief Removes the lifted gold wall materials of every density if they exist.
void RenderManager::removeLiftedGoldMaterials()
{
    uint32_t density = Tile::GOLD_DENSITY_DEFAULT;
    for(uint32_t count = 0; count < NB_GOLD_DENSITIES; ++count)
    {
        std::string name = goldWallMaterialName(density, true);
        if(Ogre::MaterialManager::getSingleton().resourceExists(name, GRAPHICS_RESOURCE_GROUP))
            Ogre::MaterialManager::getSingleton().remove(name, GRAPHICS_RESOURCE_GROUP);
        density = Tile::nextGoldDensity(density);
    }
}

// The room patch lights only use this light mask bit. Plain claimed ground tiles leave it out,
// so the floor next to a room doorway is not lit brighter than claimed ground elsewhere.
const uint32_t ROOM_LIGHT_MASK = 0x2;

// Light mask of entities that every light may affect (Ogre's default).
const uint32_t ALL_LIGHTS_MASK = 0xFFFFFFFF;

const int PERLIN_NOISE_TEXTURE_SIZE =  4096;

//! Names of the ground underlay resources and scene objects created in initGameRenderer.
const std::string GROUND_UNDERLAY_MESH_NAME = "DungeonGroundUnderlayMesh";
const std::string GROUND_UNDERLAY_ENTITY_NAME = "DungeonGroundUnderlay";
const std::string GROUND_UNDERLAY_NODE_NAME = "DungeonGroundUnderlayNode";
//! Z position of the ground underlay plane, below the deepest tile geometry.
const Ogre::Real GROUND_UNDERLAY_HEIGHT = -4.0f;
//! Name of the scene node that holds the rock border around the map.
const std::string WORLD_BORDER_NODE_NAME = "DungeonWorldBorderNode";
//! Width of the rock border around the map in tiles. With the view target on the map edge, the highest default
//! zoom (16), the default tilt (25 degrees) and a 16:9 screen, the farthest screen corner lies 19.0 tiles from the
//! target; the outermost border tile reaches 19.5 tiles.
const int WORLD_BORDER_TILES = 19;
//! Edge length in tiles of one border chunk node; chunks outside the view are skipped as a whole.
const int WORLD_BORDER_CHUNK_TILES = 8;
//! Number of instances per batch of the instance manager that draws the tiles marked for digging in the fog of war.
const size_t MARKED_FOG_INSTANCES_PER_BATCH = 128;

namespace
{
//! Height above the floor of the tile preview outline.
const float TILE_PREVIEW_FLOOR_HEIGHT = 0.04f;

//! \brief Adds the poses Point, Dig, Build and Hold and the clip PointTransition to the keeper hand skeleton: the
//! closed fingers come from the middle of the Pickup clip, the wrist angles are those of the former rig. When the
//! skeleton has the clip ToolGrip, the fingers and the thumb of the tool poses Dig and Build come from it: the
//! fingers closed round the tool shaft and the thumb closed round it from the opposite side.
void createKeeperHandPoses(Ogre::Entity* hand)
{
    Ogre::Skeleton* skeleton = hand->getMesh()->getSkeleton().get();
    const Ogre::Animation* pickup = skeleton->getAnimation("Pickup");
    const Ogre::Animation* toolGrip = skeleton->hasAnimation("ToolGrip") ? skeleton->getAnimation("ToolGrip") : nullptr;
    // Reuse the existing rig's closed fingers; the index stays extended when pointing.
    for(const std::string pose : {"Point", "Dig", "Build", "Hold"})
    {
        if(!skeleton->hasAnimation(pose))
        {
            Ogre::Animation* animation = skeleton->createAnimation(pose, 1.0f);
            for(unsigned short b = 0; b < skeleton->getNumBones(); ++b)
            {
                const std::string& name = skeleton->getBone(b)->getName();
                const bool finger = (pose != "Hold" && (name.find("Middle") == 0 || name.find("Midlle") == 0 ||
                    name.find("Ring") == 0 || name.find("Little") == 0)) || name.find("Thumb") == 0 ||
                    ((pose == "Dig" || pose == "Build" || pose == "Hold") && name.find("Index") == 0);
                const bool toolPose = toolGrip != nullptr && (pose == "Dig" || pose == "Build");
                Ogre::TransformKeyFrame sampled(nullptr, 0);
                if(toolPose)
                {
                    // The tool grip holds every finger bone it keys, the palm bones of the fingers included
                    if(!toolGrip->hasNodeTrack(b))
                        continue;
                    toolGrip->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &sampled);
                }
                else
                {
                    if(!finger || !pickup->hasNodeTrack(b))
                        continue;
                    pickup->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(pickup->getLength() * 0.5f), &sampled);
                }
                Ogre::TransformKeyFrame* frame = animation->createNodeTrack(b)->createNodeKeyFrame(0);
                frame->setRotation(sampled.getRotation());
                frame->setTranslate(sampled.getTranslate());
                frame->setScale(sampled.getScale());
            }
            if(pose == "Point")
            {
                Ogre::TransformKeyFrame* wrist = animation->createNodeTrack(
                    skeleton->getBone("Hand1")->getHandle())->createNodeKeyFrame(0);
                // The former wrist turn of -15 degrees about Z; the Hand1 frame of the hand model of the creatures
                // package is turned half a turn about Y, which flips the sign of a turn about Z.
                wrist->setRotation(Ogre::Quaternion(Ogre::Degree(15.0f), Ogre::Vector3::UNIT_Z) *
                    Ogre::Quaternion(Ogre::Degree(30.0f), Ogre::Vector3::UNIT_Y));
            }
            if(pose == "Dig" || pose == "Build")
            {
                // Turn the gripping wrist so the tool emerges above the thumb.
                Ogre::TransformKeyFrame* wrist = animation->createNodeTrack(
                    skeleton->getBone("Hand1")->getHandle())->createNodeKeyFrame(0);
                wrist->setRotation(Ogre::Quaternion(Ogre::Degree(120.0f), Ogre::Vector3::UNIT_Y));
            }
        }
        if(!hand->hasAnimationState(pose))
            hand->getAllAnimationStates()->createAnimationState(pose, 0, 1.0f);
    }
    const Ogre::Real duration = 4.0f / 30.0f;
    if(!skeleton->hasAnimation("PointTransition"))
    {
        Ogre::Animation* transition = skeleton->createAnimation("PointTransition", duration);
        for(unsigned short b = 0; b < skeleton->getNumBones(); ++b)
        {
            Ogre::NodeAnimationTrack* track = transition->createNodeTrack(b);
            for(int i = 0; i < 2; ++i)
            {
                const Ogre::Animation* pose = skeleton->getAnimation(i == 0 ? "Idle" : "Point");
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(duration * i);
                if(pose->hasNodeTrack(b))
                {
                    Ogre::TransformKeyFrame sampled(nullptr, 0);
                    pose->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &sampled);
                    frame->setRotation(sampled.getRotation());
                    frame->setTranslate(sampled.getTranslate());
                    frame->setScale(sampled.getScale());
                }
            }
        }
    }
    if(!hand->hasAnimationState("PointTransition"))
        hand->getAllAnimationStates()->createAnimationState("PointTransition", 0, duration);
}

//! Returns the centre of the hammer mesh's striking face (the vertices with the largest Y),
//! in mesh space. This point is placed on the pointer while the hammer is shown.
Ogre::Vector3 getHammerStrikePoint(const Ogre::MeshPtr& mesh)
{
    // Vertices closer than this are treated as lying on the same face plane.
    const float faceTolerance = 0.00001f;
    // The authored head runs along Y; positive Y is the screen-left striking face.
    float faceY = -std::numeric_limits<float>::infinity();
    Ogre::Vector3 sum = Ogre::Vector3::ZERO;
    unsigned count = 0;
    for(unsigned sub = 0; sub < mesh->getNumSubMeshes(); ++sub)
    {
        const Ogre::SubMesh* part = mesh->getSubMesh(sub);
        const Ogre::VertexData* data = part->useSharedVertices ? mesh->sharedVertexData : part->vertexData;
        const Ogre::VertexElement* element = data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
        Ogre::HardwareVertexBufferSharedPtr buffer = data->vertexBufferBinding->getBuffer(element->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes = static_cast<unsigned char*>(lock.pData);
        for(size_t i = 0; i < data->vertexCount; ++i)
        {
            float* value;
            element->baseVertexPointerToElement(bytes + (data->vertexStart + i) * buffer->getVertexSize(), &value);
            if(value[1] > faceY + faceTolerance)
            {
                faceY = value[1];
                sum = Ogre::Vector3::ZERO;
                count = 0;
            }
            if(std::abs(value[1] - faceY) < faceTolerance)
            {
                sum += Ogre::Vector3(value);
                ++count;
            }
        }
    }
    return count == 0 ? Ogre::Vector3::ZERO : sum / float(count);
}

//! Moves the hand model so that the active cursor point lies on the pointer: the fingertip while
//! pointing, the pickaxe tip while digging and the hammer's striking face while building.
//! Without the tool arguments only the pointing alignment is applied.
//! Inactive windows update only the skeleton used for alignment, deferring vertex uploads until drawing resumes.
void alignKeeperHandPointer(Ogre::Entity* hand, Ogre::AnimationState* animation,
    Ogre::Entity* hammer = nullptr, const Ogre::Vector3& hammerPoint = Ogre::Vector3::ZERO,
    Ogre::ManualObject* pickaxe = nullptr)
{
    const Ogre::RenderWindow* window = ODFrameListener::getSingleton().getRenderWindow();
    const bool windowDrawn = window == nullptr || window->isActive();
    float weight = 0.0f;
    if(animation->getAnimationName() == "Point")
        weight = 1.0f;
    else if(animation->getAnimationName() == "PointTransition")
        weight = animation->getTimePosition() / animation->getLength();
    Ogre::SceneNode* model = hand->getParentSceneNode();
    model->setPosition(Ogre::Vector3::ZERO);
    const bool building = animation->getAnimationName() == "Build" || animation->getAnimationName() == "BuildSwing";
    const bool digging = animation->getAnimationName() == "Dig" || animation->getAnimationName() == "DigSwing";
    Ogre::MovableObject* tool = nullptr;
    if(building)
        tool = hammer;
    else if(digging)
        tool = pickaxe;
    if(tool != nullptr)
    {
        // The ready pose's left striking end is the cursor; preserve its strike arc.
        Ogre::SkeletonInstance* skeleton = hand->getSkeleton();
        Ogre::Animation* pose = skeleton->getAnimation(building ? "Build" : "Dig");
        skeleton->reset();
        pose->apply(skeleton, 0);
        skeleton->_updateTransforms();
        Ogre::TagPoint* grip = static_cast<Ogre::TagPoint*>(tool->getParentNode());
        // The pickaxe cursor point is the outer vertex of its left head prism (see createScene).
        const Ogre::Vector3 pickaxePoint(0.085f, 0.043f, 0);
        const Ogre::Vector3 point = building ? hammerPoint : pickaxePoint;
        const Ogre::Vector3 face = grip->_getFullLocalTransform() * point;
        model->setPosition(-(model->getOrientation() * (model->getScale() * face)));
        skeleton->setAnimationState(*hand->getAllAnimationStates());
        skeleton->_updateTransforms();
        if(windowDrawn)
            hand->_updateAnimation();
        return;
    }
    if(weight == 0.0f)
        return;

    if(windowDrawn)
        hand->_updateAnimation();
    else
    {
        hand->_updateSkeleton();
        hand->getSkeleton()->_updateTransforms();
    }
    const Ogre::Bone* index = hand->getSkeleton()->getBone("Index3");
    // Centre of the distal fingertip cap in Keeperhand.mesh, in Index3 bind space (measured on the hand model of
    // the creatures content package with Moreya-Internal tools/content-split/cs10a/hand_points.py).
    const Ogre::Vector3 tipLocal(-0.001542f, 0.009951f, -0.000393f);
    const Ogre::Vector3 tip = index->_getDerivedPosition() +
        index->_getDerivedOrientation() * (index->_getDerivedScale() * tipLocal);
    model->setPosition(-(model->getOrientation() * tip) * weight);
}

//! \brief Projects a point given in the hand model space to the screen and grows the bounds to contain it.
//! \param origin Position of the cursor in the camera space
//! \param handNode The node holding the hand model
void extendHandCursorBounds(Ogre::FloatRect& bounds, const Ogre::Camera* camera, const Ogre::Vector3& origin,
        const Ogre::SceneNode* handNode, const Ogre::SceneNode* model, const Ogre::Vector3& point)
{
    const Ogre::Vector3 local = model->getPosition() + model->getOrientation() * (model->getScale() * point);
    const Ogre::Vector3 projected = camera->getProjectionMatrix() * (origin +
        handNode->getOrientation() * (handNode->getScale() * local));
    const float x = (projected.x + 1.0f) * 0.5f;
    const float y = (1.0f - projected.y) * 0.5f;
    bounds.left = std::min(bounds.left, x);
    bounds.top = std::min(bounds.top, y);
    bounds.right = std::max(bounds.right, x);
    bounds.bottom = std::max(bounds.bottom, y);
}

//! \brief Adds a three-key strike clip that turns the wrist 50 degrees about a screen axis and back while the
//! fingers keep the tool grip of Dig: about the screen Z axis for digging, about the screen X axis for building,
//! so the hammer head tilts forward onto the tile instead of sideways.
void createKeeperHandDigAnimation(Ogre::Entity* hand, const Ogre::String& name = "DigSwing",
    const Ogre::Vector3& screenAxis = Ogre::Vector3::UNIT_Z)
{
    Ogre::Skeleton* skeleton = hand->getMesh()->getSkeleton().get();
    const Ogre::Real duration = 4.0f / 30.0f;
    if(!skeleton->hasAnimation(name))
    {
        const Ogre::Animation* grip = skeleton->getAnimation("Dig");
        Ogre::Animation* swing = skeleton->createAnimation(name, duration);
        Ogre::Bone* wrist = skeleton->getBone("Hand1");
        const Ogre::Quaternion basis = hand->getParentSceneNode()->getOrientation() * wrist->_getDerivedOrientation();
        for(unsigned short b = 0; b < skeleton->getNumBones(); ++b)
        {
            if(!grip->hasNodeTrack(b))
                continue;
            Ogre::TransformKeyFrame rest(nullptr, 0);
            grip->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &rest);
            Ogre::NodeAnimationTrack* track = swing->createNodeTrack(b);
            for(int i = 0; i < 3; ++i)
            {
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(duration * i / 2.0f);
                frame->setRotation(rest.getRotation());
                frame->setTranslate(rest.getTranslate());
                frame->setScale(rest.getScale());
                // Strike downward around the wrist without opening the gripping fingers.
                if(b == wrist->getHandle() && i == 1)
                    frame->setRotation(basis.Inverse() * Ogre::Quaternion(Ogre::Degree(50.0f),
                        screenAxis) * basis * rest.getRotation());
            }
        }
    }
    if(!hand->hasAnimationState(name))
        hand->getAllAnimationStates()->createAnimationState(name, 0, duration);
}

//! The build strike has the digging strike's timing and grip but tilts the hammer forward about the screen X axis,
//! so the hammer head comes down on the tile instead of swinging sideways.
void createKeeperHandBuildAnimation(Ogre::Entity* hand)
{
    createKeeperHandDigAnimation(hand, "BuildSwing", Ogre::Vector3::UNIT_X);
}

const char* const IDLE_HAND_ANIMATIONS[] = {"IdleWatch", "IdleYoyo"};
//! Length of the two idle hand effects in seconds.
const float IDLE_WATCH_DURATION = 3.0f;
const float IDLE_YOYO_DURATION = 4.2f;
//! Seconds over which the idle prop grows in and out at the start and end of an effect.
const float IDLE_PROP_FADE_TIME = 0.45f;
//! The yo-yo waits this long before its first drop and then drops and returns this many times.
const float YOYO_START_DELAY = 0.6f;
const float YOYO_CYCLES = 3.0f;
//! Spin speed of the yo-yo discs in radians per second.
const float YOYO_SPIN_SPEED = 18.0f;
//! IdleWatch turns the wrist like a look at a wrist watch: a twist about the forearm (the Y axis of Hand1, which
//! points to Hand2) and a small lift about its X axis, both reached at full effect weight.
const float WATCH_WRIST_TWIST_DEGREES = -30.0f;
const float WATCH_WRIST_LIFT_DEGREES = -10.0f;
//! Number of side segments used for the round prop parts.
const int PROP_CIRCLE_SEGMENTS = 32;

//! Returns how many full drop-and-return cycles of the yo-yo are complete at the given effect time,
//! so that the finger pull and the yo-yo position stay in step.
float getYoyoCycle(float time)
{
    return std::max(0.0f, std::min(YOYO_CYCLES, time - YOYO_START_DELAY));
}

//! \brief Adds the idle effects IdleWatch and IdleYoyo to the keeper hand skeleton: IdleWatch half closes the
//! fingers and turns the wrist toward the eyes, IdleYoyo points the index and pulls it with each yo-yo drop.
void createKeeperHandIdleAnimations(Ogre::Entity* hand)
{
    Ogre::Skeleton* skeleton = hand->getMesh()->getSkeleton().get();
    const Ogre::Bone* wrist = skeleton->getBone("Hand1");
    for(const std::string name : IDLE_HAND_ANIMATIONS)
    {
        const bool watch = name == "IdleWatch";
        const float duration = watch ? IDLE_WATCH_DURATION : IDLE_YOYO_DURATION;
        if(!skeleton->hasAnimation(name))
        {
            Ogre::Animation* animation = skeleton->createAnimation(name, duration);
            const Ogre::Animation* rest = skeleton->getAnimation("Idle");
            const Ogre::Animation* pose = skeleton->getAnimation(watch ? "Dig" : "Point");
            const Ogre::Animation* fingerGrip = skeleton->getAnimation("Dig");
            for(unsigned short b = 0; b < skeleton->getNumBones(); ++b)
            {
                const bool yoyoFinger = !watch && skeleton->getBone(b)->getName().find("Index") == 0 &&
                    fingerGrip->hasNodeTrack(b);
                Ogre::TransformKeyFrame start(nullptr, 0), bent(nullptr, 0), curled(nullptr, 0);
                if(rest->hasNodeTrack(b))
                    rest->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &start);
                if(pose->hasNodeTrack(b))
                    pose->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &bent);
                if(yoyoFinger)
                    fingerGrip->getNodeTrack(b)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &curled);
                Ogre::NodeAnimationTrack* track = animation->createNodeTrack(b);
                const int steps = yoyoFinger ? 42 : 6;
                for(int i = 0; i <= steps; ++i)
                {
                    const float time = duration * i / steps;
                    const float weight = std::min(1.0f, std::min(time, duration - time) / (duration / 6.0f));
                    Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(time);
                    Ogre::Quaternion rotation = Ogre::Quaternion::Slerp(weight * (watch ? 0.35f : 1.0f),
                        start.getRotation(), bent.getRotation(), true);
                    if(b == wrist->getHandle())
                    {
                        rotation = start.getRotation();
                        // Turn the watch on the back of the wrist toward the eyes, as when reading the time.
                        if(watch)
                            rotation = rotation * Ogre::Quaternion(Ogre::Degree(WATCH_WRIST_TWIST_DEGREES * weight),
                                Ogre::Vector3::UNIT_Y) * Ogre::Quaternion(Ogre::Degree(WATCH_WRIST_LIFT_DEGREES * weight),
                                Ogre::Vector3::UNIT_X);
                    }
                    if(yoyoFinger)
                    {
                        // Pull as the existing yo-yo reaches full extension, then release.
                        const float cycle = getYoyoCycle(time);
                        const float pull = std::max(0.0f, -std::cos(cycle * Ogre::Math::TWO_PI));
                        rotation = Ogre::Quaternion::Slerp(0.4f * weight * pull,
                            rotation, curled.getRotation(), true);
                    }
                    frame->setRotation(rotation);
                    frame->setTranslate(start.getTranslate());
                    frame->setScale(start.getScale());
                }
            }
        }
        if(!hand->hasAnimationState(name))
            hand->getAllAnimationStates()->createAnimationState(name, 0, duration);
    }
}

//! Appends one coloured triangle to the idle prop.
void addPropTriangle(Ogre::ManualObject* prop, const Ogre::Vector3& a, const Ogre::Vector3& b,
    const Ogre::Vector3& c, const Ogre::ColourValue& colour)
{
    prop->position(a);
    prop->colour(colour);
    prop->position(b);
    prop->colour(colour);
    prop->position(c);
    prop->colour(colour);
}

//! Appends one coloured quad, given in order around its outline, to the idle prop.
void addPropQuad(Ogre::ManualObject* prop, const Ogre::Vector3& a, const Ogre::Vector3& b,
    const Ogre::Vector3& c, const Ogre::Vector3& d, const Ogre::ColourValue& colour)
{
    addPropTriangle(prop, a, b, c, colour);
    addPropTriangle(prop, a, c, d, colour);
}

//! Appends a closed disc to the idle prop: the axis is the orientation's Z axis, the side is shaded
//! by the angle around the axis, the front face uses the face colour and the back face the side colour.
void addPropCylinder(Ogre::ManualObject* prop, const Ogre::Vector3& centre, const Ogre::Quaternion& orientation,
    float radius, float depth, const Ogre::ColourValue& side, const Ogre::ColourValue& face)
{
    for(int i = 0; i < PROP_CIRCLE_SEGMENTS; ++i)
    {
        const float a = Ogre::Math::TWO_PI * i / PROP_CIRCLE_SEGMENTS;
        const float b = Ogre::Math::TWO_PI * (i + 1) / PROP_CIRCLE_SEGMENTS;
        const Ogre::Vector3 p = orientation * Ogre::Vector3(radius * std::cos(a), radius * std::sin(a), 0);
        const Ogre::Vector3 q = orientation * Ogre::Vector3(radius * std::cos(b), radius * std::sin(b), 0);
        const Ogre::Vector3 z = orientation * Ogre::Vector3(0, 0, depth);
        addPropQuad(prop, centre + p - z, centre + q - z, centre + q + z, centre + p + z,
            side * (0.7f + 0.3f * std::cos(a)));
        addPropTriangle(prop, centre + z, centre + p + z, centre + q + z, face);
        addPropTriangle(prop, centre - z, centre + q - z, centre + p - z, side);
    }
}

//! Maps coordinates given in the watch prop's own space to hand space: the prop follows the wrist,
//! grows with the effect envelope and sits slightly forward of the wrist bone.
struct WatchPropFrame
{
    Ogre::Vector3 mOrigin;
    Ogre::Quaternion mRotation;
    float mEnvelope;

    //! Returns a point of the strap: it grows with the envelope from inside the wrist.
    Ogre::Vector3 point(float x, float y, float z) const
    {
        // The offset centres the strap on the wrist of the hand model of the creatures package (its wrist section
        // lies 5 mm off the Hand1 axis across the hand and 2 mm toward the palm) and keeps the face inside the end
        // of the wrist.
        return mOrigin + mRotation * (Ogre::Vector3(x, y, z) * mEnvelope + Ogre::Vector3(.005f,.0185f,-.002f));
    }

    //! Returns a point of the face, its marks or hands: they grow with the envelope only across the face and keep
    //! their height above the back of the wrist, so the growing face never lies inside the skin.
    Ogre::Vector3 surface(float x, float y, float z) const
    {
        return mOrigin + mRotation * (Ogre::Vector3(x * mEnvelope, y * mEnvelope, z) + Ogre::Vector3(.005f,.0185f,-.002f));
    }
};

//! Rebuilds the dynamic prop of the running idle effect for the current animation time: a wrist
//! watch for IdleWatch, a yo-yo hanging from the index fingertip otherwise.
void updateKeeperHandIdleProp(Ogre::Entity* hand, const Ogre::AnimationState* animation, Ogre::ManualObject* prop)
{
    hand->_updateAnimation();
    const float time = animation->getTimePosition();
    const float envelope = std::max(0.0f, std::min(1.0f,
        std::min(time, animation->getLength() - time) / IDLE_PROP_FADE_TIME));
    prop->clear();
    prop->setVisible(envelope > 0.0f);
    if(envelope == 0.0f)
        return;
    prop->begin("HandTool/Idle", Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
    if(animation->getAnimationName() == "IdleWatch")
    {
        const Ogre::Bone* wrist = hand->getSkeleton()->getBone("Hand1");
        // The Hand1 frame of the hand model of the creatures package is turned half a turn about Y against the
        // former rig; the half turn puts the watch face back on the back of the wrist.
        const Ogre::Quaternion rotation = wrist->_getDerivedOrientation() *
            Ogre::Quaternion(Ogre::Degree(180.0f), Ogre::Vector3::UNIT_Y);
        const Ogre::Vector3 origin = wrist->_getDerivedPosition();
        const WatchPropFrame frame = {origin, rotation, envelope};
        for(int i = 0; i < PROP_CIRCLE_SEGMENTS; ++i)
        {
            const float a = Ogre::Math::TWO_PI * i / PROP_CIRCLE_SEGMENTS,
                b = Ogre::Math::TWO_PI * (i + 1) / PROP_CIRCLE_SEGMENTS;
            addPropQuad(prop, frame.point(.014f * std::cos(a), -.011f, .011f * std::sin(a)),
                frame.point(.014f * std::cos(b), -.011f, .011f * std::sin(b)),
                frame.point(.014f * std::cos(b), -.002f, .011f * std::sin(b)),
                frame.point(.014f * std::cos(a), -.002f, .011f * std::sin(a)), Ogre::ColourValue(.22f,.09f,.035f));
        }
        addPropCylinder(prop, frame.surface(0,-.0065f,.013f), rotation, .012f * envelope, .002f * envelope,
            Ogre::ColourValue(.65f,.42f,.12f), Ogre::ColourValue(.92f,.82f,.59f));
        for(int i = 0; i < 12; ++i)
        {
            const float angle = Ogre::Math::TWO_PI * i / 12.0f;
            const Ogre::Vector2 radial = Ogre::Vector2(std::sin(angle), std::cos(angle));
            const Ogre::Vector2 tangent = Ogre::Vector2(radial.y, -radial.x) * .00045f;
            const Ogre::Vector2 a = radial * .0085f, b = radial * .0105f;
            addPropQuad(prop, frame.surface(a.x-tangent.x,a.y-.0065f-tangent.y,.0152f), frame.surface(a.x+tangent.x,a.y-.0065f+tangent.y,.0152f),
                frame.surface(b.x+tangent.x,b.y-.0065f+tangent.y,.0152f), frame.surface(b.x-tangent.x,b.y-.0065f-tangent.y,.0152f),
                Ogre::ColourValue(.1f,.06f,.025f));
        }
        for(const Ogre::Vector2& tip : {Ogre::Vector2(-.004f,.003f), Ogre::Vector2(.006f,.004f)})
            addPropTriangle(prop, frame.surface(-.0007f,-.0065f,.0155f), frame.surface(.0007f,-.0065f,.0155f),
                frame.surface(tip.x,tip.y-.0065f,.0155f), Ogre::ColourValue(.08f,.035f,.015f));
    }
    else
    {
        const Ogre::Bone* finger = hand->getSkeleton()->getBone("Index3");
        // The string starts at the index fingertip, the point alignKeeperHandPointer puts on the pointer.
        const Ogre::Vector3 anchor = finger->_getDerivedPosition() + finger->_getDerivedOrientation() *
            Ogre::Vector3(-.001542f,.009951f,-.000393f);
        const Ogre::Quaternion view = hand->getParentSceneNode()->getOrientation().Inverse();
        const float cycle = getYoyoCycle(time);
        const float drop = .5f - .5f * std::cos(cycle * Ogre::Math::TWO_PI);
        const Ogre::Vector3 centre = anchor + view * Ogre::Vector3(0,-(.023f + .085f * drop) * envelope,0);
        const Ogre::Vector3 stringWidth = view * Ogre::Vector3(.00035f,0,0);
        addPropQuad(prop, anchor-stringWidth, anchor+stringWidth, centre+stringWidth, centre-stringWidth,
            Ogre::ColourValue(.9f,.84f,.66f));
        const Ogre::Quaternion spin = view * Ogre::Quaternion(Ogre::Degree(35),Ogre::Vector3::UNIT_Y) *
            Ogre::Quaternion(Ogre::Radian(time * YOYO_SPIN_SPEED),Ogre::Vector3::UNIT_Z);
        const Ogre::Vector3 axle = spin * Ogre::Vector3(0,0,.0035f * envelope);
        const Ogre::ColourValue red = Ogre::ColourValue(.6f,.09f,.035f), gold = Ogre::ColourValue(.85f,.58f,.16f);
        addPropCylinder(prop, centre, spin, .004f * envelope, .004f * envelope, gold, gold);
        for(float side : {-1.0f,1.0f})
            addPropCylinder(prop, centre + axle * side, spin, .014f * envelope, .002f * envelope, gold, red);
        const Ogre::Vector3 cap = centre + spin * Ogre::Vector3(0,0,.0056f * envelope);
        addPropCylinder(prop, cap, spin, .004f * envelope, .0003f * envelope, gold, gold);
        addPropTriangle(prop, cap + spin * Ogre::Vector3(0,0,.0004f),
            cap + spin * Ogre::Vector3(.009f,.002f,.0004f) * envelope,
            cap + spin * Ogre::Vector3(.009f,-.002f,.0004f) * envelope, gold);
    }
    prop->end();
}

//! Adds one coloured line segment to a line list in progress.
void addPreviewLine(Ogre::ManualObject* preview, const Ogre::Vector3& from, const Ogre::Vector3& to,
    const Ogre::ColourValue& colour)
{
    preview->position(from);
    preview->colour(colour);
    preview->position(to);
    preview->colour(colour);
}

void addPickaxePrism(Ogre::ManualObject* mesh, const std::vector<Ogre::Vector2>& points,
    float depth, const Ogre::ColourValue& colour, const Ogre::FloatRect& surface,
    const Ogre::FloatRect& textureArea)
{
    // A small extruded polygon, in the hand rig's local units.
    const unsigned int count = static_cast<unsigned int>(points.size());
    for(unsigned int i = 1; i + 1 < count; ++i)
    {
        for(float z : {-depth, depth})
        {
            // The back face is wound the other way round.
            unsigned int second = i;
            unsigned int third = i + 1;
            if(z < 0)
                std::swap(second, third);
            for(unsigned int corner : {0u, second, third})
            {
                mesh->position(points[corner].x, points[corner].y, z);
                mesh->colour(colour);
                mesh->textureCoord(textureArea.left + ((points[corner].x - surface.left) / surface.width()) * textureArea.width(),
                    textureArea.top + ((points[corner].y - surface.top) / surface.height()) * textureArea.height());
            }
        }
    }
    for(unsigned int i = 0; i < count; ++i)
    {
        const Ogre::Vector2& a = points[i];
        const Ogre::Vector2& b = points[(i + 1) % count];
        for(const Ogre::Vector3& vertex : {Ogre::Vector3(a.x,a.y,-depth), Ogre::Vector3(b.x,b.y,-depth),
            Ogre::Vector3(b.x,b.y,depth), Ogre::Vector3(a.x,a.y,-depth),
            Ogre::Vector3(b.x,b.y,depth), Ogre::Vector3(a.x,a.y,depth)})
        {
            mesh->position(vertex);
            mesh->colour(Ogre::ColourValue(colour.r * 0.75f, colour.g * 0.75f, colour.b * 0.75f, colour.a));
            // Map depth across the side rather than collapsing its UVs onto an edge.
            const float across = (vertex.z + depth) / (2.0f * depth);
            if(std::abs(b.y - a.y) > std::abs(b.x - a.x))
                mesh->textureCoord(textureArea.left + across * textureArea.width(),
                    textureArea.top + ((vertex.y - surface.top) / surface.height()) * textureArea.height());
            else
                mesh->textureCoord(textureArea.left + ((vertex.x - surface.left) / surface.width()) * textureArea.width(),
                    textureArea.top + across * textureArea.height());
        }
    }
}

//! \brief Body type of a creature mesh; it selects the shape of the generated combat poses.
enum class CombatMotion { humanoid, bite, crawler, heavy, flying, fluid, tentacle };

//! Number of keyframe intervals sampled for a generated attack animation.
const unsigned int COMBAT_ATTACK_KEY_COUNT = 48;
//! Attack progress at which the wind-up ends and the strike of the source animation starts.
const Ogre::Real COMBAT_WINDUP_END = 0.22f;
//! Attack progress at which the strike of the source animation ends.
const Ogre::Real COMBAT_STRIKE_END = 0.38f;
//! Fraction of the source animation reached at the end of the wind-up.
const Ogre::Real COMBAT_SOURCE_AT_WINDUP_END = 0.32f;
//! Fraction of the source animation reached at the end of the strike.
const Ogre::Real COMBAT_SOURCE_AT_STRIKE_END = 0.66f;
//! Attack progress up to which the body is drawn back before the strike.
const Ogre::Real COMBAT_BODY_WINDUP_END = 0.28f;
//! Attack progress at which the forward body movement of the strike starts.
const Ogre::Real COMBAT_BODY_STRIKE_START = 0.18f;
//! Attack progress at which the forward body movement of the strike ends.
const Ogre::Real COMBAT_BODY_STRIKE_END = 0.78f;
//! Length of the forward body movement, COMBAT_BODY_STRIKE_END - COMBAT_BODY_STRIKE_START.
const Ogre::Real COMBAT_BODY_STRIKE_LENGTH = 0.60f;
//! Longest generated attack in seconds for heavy bodies.
const Ogre::Real COMBAT_ATTACK_DURATION_HEAVY = 1.45f;
//! Longest generated attack in seconds for biting and crawling bodies.
const Ogre::Real COMBAT_ATTACK_DURATION_QUICK = 0.95f;
//! Longest generated attack in seconds for all other bodies.
const Ogre::Real COMBAT_ATTACK_DURATION_DEFAULT = 1.15f;
//! Distance the whole body moves forward during the strike, per body type.
const Ogre::Real COMBAT_REACH_BITE = 0.12f;
const Ogre::Real COMBAT_REACH_HEAVY = 0.09f;
const Ogre::Real COMBAT_REACH_DEFAULT = 0.055f;
//! Distance the whole body is drawn back during the wind-up.
const Ogre::Real COMBAT_WINDUP_DRAW_BACK = 0.025f;
//! Vertical body movement during the strike or wind-up, per body type.
const Ogre::Real COMBAT_FLYING_RISE = 0.04f;
const Ogre::Real COMBAT_CRAWLER_CROUCH = 0.025f;
const Ogre::Real COMBAT_DEFAULT_DIP = 0.012f;
//! Rotation in degrees of the body bone: lean into the strike and back during the wind-up.
const Ogre::Real COMBAT_BODY_STRIKE_PITCH = 7.0f;
const Ogre::Real COMBAT_BODY_WINDUP_PITCH = 4.0f;
//! Head pitch in degrees during the strike; biting bodies thrust the head further.
const Ogre::Real COMBAT_HEAD_PITCH_BITE = 14.0f;
const Ogre::Real COMBAT_HEAD_PITCH_DEFAULT = 5.0f;
//! Jaw opening in degrees during the strike; biting and heavy bodies open wider.
const Ogre::Real COMBAT_JAW_PITCH_WIDE = 18.0f;
const Ogre::Real COMBAT_JAW_PITCH_DEFAULT = 6.0f;
//! Body twist in degrees; alternate attacks twist the other way.
const Ogre::Real COMBAT_BODY_TWIST_TENTACLE = 14.0f;
const Ogre::Real COMBAT_BODY_TWIST_DEFAULT = 7.0f;
//! Stretch of a fluid body along its axis during the strike and compression during the wind-up.
const Ogre::Real COMBAT_FLUID_STRIKE_STRETCH = 0.10f;
const Ogre::Real COMBAT_FLUID_WINDUP_SQUASH = 0.06f;

//! Number of keyframe intervals sampled for a generated impact reaction.
const unsigned int COMBAT_REACTION_KEY_COUNT = 12;
//! Length in seconds of a generated impact reaction.
const Ogre::Real COMBAT_REACTION_DURATION = 0.28f;
//! Reaction progress at which the recoil is strongest.
const Ogre::Real COMBAT_REACTION_PEAK = 0.25f;
//! Distance the body is pushed away from the attacker when it is hit or when it guards.
const Ogre::Real COMBAT_RECOIL_HIT = 0.045f;
const Ogre::Real COMBAT_RECOIL_GUARD = 0.018f;
//! Crouch of a guarding crawler.
const Ogre::Real COMBAT_REACTION_CRAWLER_CROUCH = 0.025f;
//! Rotation in degrees of the body bone (heavy bodies and others) and of the head when hit.
const Ogre::Real COMBAT_REACTION_BODY_PITCH_HEAVY = 6.0f;
const Ogre::Real COMBAT_REACTION_BODY_PITCH_DEFAULT = 11.0f;
const Ogre::Real COMBAT_REACTION_HEAD_PITCH = 7.0f;
//! Raise in degrees of the forearms of an armed guard.
const Ogre::Real COMBAT_REACTION_GUARD_ARM_PITCH = -22.0f;
//! Squash of a fluid body when hit.
const Ogre::Real COMBAT_REACTION_FLUID_WIDEN = 0.04f;
const Ogre::Real COMBAT_REACTION_FLUID_FLATTEN = 0.08f;

//! \brief Returns the body type of the creature mesh with the given name.
CombatMotion getCombatMotion(const std::string& mesh)
{
    if(mesh == "Lizardman.mesh") return CombatMotion::bite;
    if(mesh == "Dragon.mesh" || mesh == "Troll.mesh" || mesh == "PitDemon.mesh") return CombatMotion::heavy;
    if(mesh == "CaveHornet.mesh") return CombatMotion::flying;
    return CombatMotion::humanoid;
}

//! \brief Returns the bone that carries the torso of the skeleton, or its first bone if none is known.
Ogre::Bone* getCombatBodyBone(Ogre::Skeleton* skeleton)
{
    for(const char* name : {"TorsoUpper", "chest", "Spine_3", "spine3", "Spine3", "Spine1", "Spine",
        "spine", "Backbone", "Body2", "body", "slime_mid", "SpineHigh", "breast", "spine.02", "Bone"})
        if(skeleton->hasBone(name)) return skeleton->getBone(name);
    return skeleton->getBone(0);
}

//! \brief Tells whether the lower-case bone name belongs to the head.
bool isCombatHeadBone(const std::string& boneName)
{
    return boneName == "head" || boneName == "crown" || boneName == "slime_head";
}

//! \brief Tells whether the lower-case bone name belongs to the jaw.
bool isCombatJawBone(const std::string& boneName)
{
    return boneName == "jaw" || boneName == "jaws" || boneName == "mouth" ||
        boneName == "jawl" || boneName == "jawr" || boneName == "zahn_l" || boneName == "zahn_r";
}

//! \brief Returns the length in seconds of a generated attack, limited to the source animation.
Ogre::Real getCombatAttackDuration(CombatMotion style, Ogre::Real sourceLength)
{
    Ogre::Real maxDuration = COMBAT_ATTACK_DURATION_DEFAULT;
    if(style == CombatMotion::heavy)
        maxDuration = COMBAT_ATTACK_DURATION_HEAVY;
    else if(style == CombatMotion::bite || style == CombatMotion::crawler)
        maxDuration = COMBAT_ATTACK_DURATION_QUICK;
    return std::min(sourceLength, maxDuration);
}

//! \brief Returns which part (0 to 1) of the source animation is shown at the given progress (0 to 1)
//! of a generated attack: quickly to the wind-up, through the strike, then slowly to the end.
Ogre::Real getCombatSourceFraction(Ogre::Real progress)
{
    if(progress < COMBAT_WINDUP_END)
        return progress * (COMBAT_SOURCE_AT_WINDUP_END / COMBAT_WINDUP_END);
    if(progress < COMBAT_STRIKE_END)
        return COMBAT_SOURCE_AT_WINDUP_END + (progress - COMBAT_WINDUP_END) *
            ((COMBAT_SOURCE_AT_STRIKE_END - COMBAT_SOURCE_AT_WINDUP_END) / (COMBAT_STRIKE_END - COMBAT_WINDUP_END));
    return COMBAT_SOURCE_AT_STRIKE_END + (progress - COMBAT_STRIKE_END) *
        ((1.0f - COMBAT_SOURCE_AT_STRIKE_END) / (1.0f - COMBAT_STRIKE_END));
}

//! \brief Returns the offset of the root bone for the given draw-back and strike weights (0 to 1).
Ogre::Vector3 getCombatRootOffset(CombatMotion style, Ogre::Real windup, Ogre::Real strike)
{
    Ogre::Real reach = COMBAT_REACH_DEFAULT;
    if(style == CombatMotion::bite)
        reach = COMBAT_REACH_BITE;
    else if(style == CombatMotion::heavy)
        reach = COMBAT_REACH_HEAVY;

    Ogre::Vector3 offset = Ogre::Vector3::ZERO;
    offset.y = COMBAT_WINDUP_DRAW_BACK * windup - reach * strike;
    if(style == CombatMotion::flying)
        offset.z = COMBAT_FLYING_RISE * strike;
    else if(style == CombatMotion::crawler)
        offset.z = -COMBAT_CRAWLER_CROUCH * windup;
    else
        offset.z = -COMBAT_DEFAULT_DIP * strike;
    return offset;
}

//! The blows of a creature with a sword: the plain strike of the source clip, a cut from above, a cut from the side
//! and a thrust. The three sword blows are played in turn.
const int COMBAT_BLOW_PLAIN = 0;
const int COMBAT_BLOW_FROM_ABOVE = 1;
const int COMBAT_BLOW_FROM_SIDE = 2;
const int COMBAT_BLOW_THRUST = 3;
const unsigned int COMBAT_SWORD_BLOW_COUNT = 3;
//! Extra movement of the sword arm, the forearm and the body (degrees) in the wind-up and in the strike of the
//! cut from above
const Ogre::Real COMBAT_ABOVE_ARM_WINDUP = -48.0f;
const Ogre::Real COMBAT_ABOVE_ARM_STRIKE = 26.0f;
const Ogre::Real COMBAT_ABOVE_FOREARM_WINDUP = -22.0f;
const Ogre::Real COMBAT_ABOVE_FOREARM_STRIKE = 12.0f;
const Ogre::Real COMBAT_ABOVE_BODY_WINDUP = -5.0f;
const Ogre::Real COMBAT_ABOVE_BODY_STRIKE = 9.0f;
//! The same for the cut from the side (twist of the arm and the body, pitch of the forearm)
const Ogre::Real COMBAT_SIDE_ARM_WINDUP = 38.0f;
const Ogre::Real COMBAT_SIDE_ARM_STRIKE = -58.0f;
const Ogre::Real COMBAT_SIDE_FOREARM_STRIKE = -8.0f;
const Ogre::Real COMBAT_SIDE_BODY_TWIST = 16.0f;
//! The same for the thrust, and how far the whole body steps back and forward (world units)
const Ogre::Real COMBAT_THRUST_ARM_WINDUP = 22.0f;
const Ogre::Real COMBAT_THRUST_ARM_STRIKE = -30.0f;
const Ogre::Real COMBAT_THRUST_FOREARM_WINDUP = 30.0f;
const Ogre::Real COMBAT_THRUST_FOREARM_STRIKE = -38.0f;
const Ogre::Real COMBAT_THRUST_BODY_WINDUP = 4.0f;
const Ogre::Real COMBAT_THRUST_BODY_STRIKE = 6.0f;
const Ogre::Real COMBAT_THRUST_STEP_BACK = 0.02f;
const Ogre::Real COMBAT_THRUST_STEP_FORWARD = 0.04f;

//! Bones of the sword arm, for the sword blows of createCreatureCombatAttack
//! \brief Tells whether the lower-case bone name belongs to the upper arm of the sword arm.
bool isRightArmBone(const std::string& lowerName)
{
    return lowerName == "arm_r" || lowerName == "upper_arm.r" || lowerName == "upperarm_r";
}

//! \brief Tells whether the lower-case bone name belongs to the forearm of the sword arm.
bool isRightForearmBone(const std::string& lowerName)
{
    return lowerName == "forearm_r" || lowerName == "forearm.r";
}

//! The same bones of the left arm, for the blows of a creature with a weapon in each hand
bool isLeftArmBone(const std::string& lowerName)
{
    return lowerName == "arm_l" || lowerName == "upper_arm.l" || lowerName == "upperarm_l";
}

bool isLeftForearmBone(const std::string& lowerName)
{
    return lowerName == "forearm_l" || lowerName == "forearm.l";
}

//! Name suffix of the mirrored clip of a blow (the left-hand twin of the clip, e.g. Attack1Left)
const std::string MIRRORED_CLIP_SUFFIX = "Left";

//! blow is the sword blow: 1 cut from above, 2 cut from the side, 3 thrust, 0 the plain strike. leftHand: the blow is
//! struck with the left arm (only with blow != 0, the creature carries a weapon in each hand). If the skeleton has
//! the mirrored clip of the source (original + "Left"), that clip is the source of a left-hand blow; only without it
//! the left arm is deformed on top of the right-hand source clip, and armScale scales that arm movement.
//! \param armScale Scales the arm movement of the sword blow (only used for the deformation without the mirrored clip).
std::string createCreatureCombatAttack(Ogre::Entity* entity, const std::string& original, bool alternate, int blow,
    bool leftHand, Ogre::Real armScale)
{
    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    if(!skeleton->hasAnimation(original)) return original;
    const bool mirroredClip = leftHand && blow != COMBAT_BLOW_PLAIN && skeleton->hasAnimation(original + MIRRORED_CLIP_SUFFIX);
    if(mirroredClip) armScale = 1.0f;
    const std::string name = "AttackCombat_" + original +
        (blow != COMBAT_BLOW_PLAIN ? "_Sword" + Helper::toString(blow) + (leftHand ? (mirroredClip ? "M" : "L") : "") +
        (armScale != 1.0f ? "S" + Helper::toString(static_cast<int>(armScale * 100.0f)) : std::string()) :
        (alternate ? "_B" : "_A"));
    const Ogre::Animation* source = skeleton->getAnimation(mirroredClip ? original + MIRRORED_CLIP_SUFFIX : original);
    const CombatMotion style = getCombatMotion(entity->getMesh()->getName());
    const Ogre::Real duration = getCombatAttackDuration(style, source->getLength());
    if(!skeleton->hasAnimation(name))
    {
        Ogre::Bone* body = getCombatBodyBone(skeleton);
        Ogre::Animation* attack = skeleton->createAnimation(name, duration);
        for(unsigned short boneIndex = 0; boneIndex < skeleton->getNumBones(); ++boneIndex)
        {
            Ogre::Bone* bone = skeleton->getBone(boneIndex);
            std::string boneName = bone->getName(); Ogre::StringUtil::toLowerCase(boneName);
            const bool head = isCombatHeadBone(boneName);
            const bool jaw = isCombatJawBone(boneName);
            Ogre::NodeAnimationTrack* track = attack->createNodeTrack(boneIndex);
            for(unsigned int key = 0; key <= COMBAT_ATTACK_KEY_COUNT; ++key)
            {
                const Ogre::Real p = key / static_cast<Ogre::Real>(COMBAT_ATTACK_KEY_COUNT);
                const Ogre::Real sample = getCombatSourceFraction(p);
                const Ogre::Real windup = p < COMBAT_BODY_WINDUP_END ?
                    Ogre::Math::Sin(Ogre::Math::PI * p / COMBAT_BODY_WINDUP_END) : 0.0f;
                const Ogre::Real strike = p > COMBAT_BODY_STRIKE_START && p < COMBAT_BODY_STRIKE_END ?
                    Ogre::Math::Sin(Ogre::Math::PI * (p - COMBAT_BODY_STRIKE_START) / COMBAT_BODY_STRIKE_LENGTH) : 0.0f;
                Ogre::TransformKeyFrame pose(nullptr, 0);
                if(source->hasNodeTrack(boneIndex))
                    source->getNodeTrack(boneIndex)->getInterpolatedKeyFrame(Ogre::TimeIndex(sample * source->getLength()), &pose);
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(p * duration);
                Ogre::Vector3 offset = Ogre::Vector3::ZERO;
                if(bone->getParent() == nullptr)
                    offset = getCombatRootOffset(style, windup, strike);
                Ogre::Real pitch = bone == body ? COMBAT_BODY_STRIKE_PITCH * strike - COMBAT_BODY_WINDUP_PITCH * windup : 0.0f;
                if(head)
                    pitch += (style == CombatMotion::bite ? COMBAT_HEAD_PITCH_BITE : COMBAT_HEAD_PITCH_DEFAULT) * strike;
                if(jaw)
                    pitch -= (style == CombatMotion::bite || style == CombatMotion::heavy ?
                        COMBAT_JAW_PITCH_WIDE : COMBAT_JAW_PITCH_DEFAULT) * strike;
                const Ogre::Real twistAmount = style == CombatMotion::tentacle ?
                    COMBAT_BODY_TWIST_TENTACLE : COMBAT_BODY_TWIST_DEFAULT;
                Ogre::Real twist = bone == body ? (alternate ? -1.0f : 1.0f) * twistAmount * (strike - windup) : 0.0f;
                if(blow != COMBAT_BLOW_PLAIN)
                {
                    // Added on top of the strike of the source clip, so the sword hand still follows its own path
                    const bool rightArm = leftHand ? isLeftArmBone(boneName) : isRightArmBone(boneName);
                    const bool rightForearm = leftHand ? isLeftForearmBone(boneName) : isRightForearmBone(boneName);
                    // The cut from the side runs the other way round with the left arm
                    const Ogre::Real side = leftHand ? -1.0f : 1.0f;
                    if(blow == COMBAT_BLOW_FROM_ABOVE)
                    {
                        if(rightArm) pitch += (COMBAT_ABOVE_ARM_WINDUP * windup + COMBAT_ABOVE_ARM_STRIKE * strike) * armScale;
                        if(rightForearm)
                            pitch += (COMBAT_ABOVE_FOREARM_WINDUP * windup + COMBAT_ABOVE_FOREARM_STRIKE * strike) * armScale;
                        if(bone == body) pitch += COMBAT_ABOVE_BODY_WINDUP * windup + COMBAT_ABOVE_BODY_STRIKE * strike;
                    }
                    else if(blow == COMBAT_BLOW_FROM_SIDE)
                    {
                        if(rightArm) twist += side * (COMBAT_SIDE_ARM_WINDUP * windup + COMBAT_SIDE_ARM_STRIKE * strike) * armScale;
                        if(rightForearm) pitch += COMBAT_SIDE_FOREARM_STRIKE * strike * armScale;
                        if(bone == body) twist += side * COMBAT_SIDE_BODY_TWIST * (strike - windup);
                    }
                    else
                    {
                        if(rightArm) pitch += (COMBAT_THRUST_ARM_WINDUP * windup + COMBAT_THRUST_ARM_STRIKE * strike) * armScale;
                        if(rightForearm)
                            pitch += (COMBAT_THRUST_FOREARM_WINDUP * windup + COMBAT_THRUST_FOREARM_STRIKE * strike) * armScale;
                        if(bone == body) pitch += COMBAT_THRUST_BODY_WINDUP * windup + COMBAT_THRUST_BODY_STRIKE * strike;
                        if(bone->getParent() == nullptr)
                            offset.y += COMBAT_THRUST_STEP_BACK * windup - COMBAT_THRUST_STEP_FORWARD * strike;
                    }
                }
                const Ogre::Quaternion basis = bone->_getDerivedOrientation();
                frame->setTranslate(pose.getTranslate() + offset);
                Ogre::Real stretch = 0.0f;
                if(style == CombatMotion::fluid && bone == body)
                    stretch = COMBAT_FLUID_STRIKE_STRETCH * strike - COMBAT_FLUID_WINDUP_SQUASH * windup;
                frame->setScale(pose.getScale() * Ogre::Vector3(1 - stretch * 0.5f, 1 - stretch * 0.5f, 1 + stretch));
                frame->setRotation(basis.Inverse() * Ogre::Quaternion(Ogre::Degree(pitch), Ogre::Vector3::UNIT_X) *
                    Ogre::Quaternion(Ogre::Degree(twist), Ogre::Vector3::UNIT_Z) * basis * pose.getRotation());
            }
        }
    }
    if(!entity->hasAnimationState(name)) entity->getAllAnimationStates()->createAnimationState(name, 0, duration);
    return name;
}

//! \brief Returns which side the attacker is on: 0 for +X, 1 for -X, 2 for +Y, 3 for -Y,
//! according to the axis along which the direction is longest.
int getCombatRecoilSector(const Ogre::Vector3& direction)
{
    if(std::abs(direction.x) > std::abs(direction.y))
        return direction.x > 0 ? 0 : 1;
    return direction.y > 0 ? 2 : 3;
}

//! \brief Returns the unit vector of a sector from getCombatRecoilSector().
Ogre::Vector3 getCombatRecoilAxis(int sector)
{
    switch(sector)
    {
        case 0:
            return Ogre::Vector3::UNIT_X;
        case 1:
            return Ogre::Vector3::NEGATIVE_UNIT_X;
        case 2:
            return Ogre::Vector3::UNIT_Y;
        default:
            return Ogre::Vector3::NEGATIVE_UNIT_Y;
    }
}

//! \brief Creates (once per skeleton) the short reaction to a hit coming from the given direction
//! and returns its animation state. A guard braces instead of recoiling; an armed guard raises its forearms.
Ogre::AnimationState* createCreatureCombatReaction(Ogre::Entity* entity, bool guard, bool armed,
    const Ogre::Vector3& direction)
{
    const int sector = getCombatRecoilSector(direction);
    const Ogre::Vector3 recoil = getCombatRecoilAxis(sector);
    const std::string name = std::string(guard ? (armed ? "ImpactGuard" : "ImpactBrace") : "ImpactHit") + Helper::toString(sector);
    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    const Ogre::Real duration = COMBAT_REACTION_DURATION;
    if(!skeleton->hasAnimation(name))
    {
        const CombatMotion style = getCombatMotion(entity->getMesh()->getName());
        Ogre::Bone* body = getCombatBodyBone(skeleton);
        Ogre::Animation* reaction = skeleton->createAnimation(name, duration);
        const Ogre::Real recoilDistance = guard ? COMBAT_RECOIL_GUARD : COMBAT_RECOIL_HIT;
        for(unsigned short index = 0; index < skeleton->getNumBones(); ++index)
        {
            Ogre::Bone* bone = skeleton->getBone(index);
            std::string boneName = bone->getName(); Ogre::StringUtil::toLowerCase(boneName);
            const bool head = isCombatHeadBone(boneName);
            const bool arm = boneName.find("forearm") != std::string::npos || boneName.find("ellbow") != std::string::npos ||
                boneName == "armlower.l" || boneName == "armlower.r";
            if(bone->getParent() != nullptr && bone != body && !head && !(guard && armed && arm)) continue;
            Ogre::NodeAnimationTrack* track = reaction->createNodeTrack(index);
            for(unsigned int key = 0; key <= COMBAT_REACTION_KEY_COUNT; ++key)
            {
                const Ogre::Real p = key / static_cast<Ogre::Real>(COMBAT_REACTION_KEY_COUNT);
                const Ogre::Real pulse = p < COMBAT_REACTION_PEAK ? p / COMBAT_REACTION_PEAK :
                    (1.0f - p) / (1.0f - COMBAT_REACTION_PEAK);
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(p * duration);
                if(bone->getParent() == nullptr)
                {
                    Ogre::Real crouch = 0.0f;
                    if(style == CombatMotion::crawler && guard)
                        crouch = -COMBAT_REACTION_CRAWLER_CROUCH * pulse;
                    frame->setTranslate(recoil * (recoilDistance * pulse) + Ogre::Vector3(0, 0, crouch));
                }
                Ogre::Real angle = 0.0f;
                if(bone == body)
                    angle = style == CombatMotion::heavy ? COMBAT_REACTION_BODY_PITCH_HEAVY : COMBAT_REACTION_BODY_PITCH_DEFAULT;
                else if(head)
                    angle = COMBAT_REACTION_HEAD_PITCH;
                angle *= pulse;
                const Ogre::Quaternion basis = bone->_getDerivedOrientation();
                Ogre::Quaternion delta(Ogre::Degree(angle), Ogre::Vector3(-recoil.y, recoil.x, 0));
                if(guard && armed && arm) delta = Ogre::Quaternion(Ogre::Degree(COMBAT_REACTION_GUARD_ARM_PITCH * pulse), Ogre::Vector3::UNIT_X);
                if(style == CombatMotion::fluid && bone == body)
                    frame->setScale(Ogre::Vector3(1 + COMBAT_REACTION_FLUID_WIDEN * pulse,
                        1 + COMBAT_REACTION_FLUID_WIDEN * pulse, 1 - COMBAT_REACTION_FLUID_FLATTEN * pulse));
                frame->setRotation(basis.Inverse() * delta * basis);
            }
        }
    }
    if(!entity->hasAnimationState(name)) entity->getAllAnimationStates()->createAnimationState(name, 0, duration);
    return entity->getAnimationState(name);
}

//! Forearm raise in degrees of the generated feeding animation.
const Ogre::Real FEEDING_ARM_RAISE = 65.0f;
//! Playback speed of the idle animation of the chicken while it is eaten.
const Ogre::Real FEEDING_CHICKEN_IDLE_SPEED = 3.0f;
//! Number of feather bursts shown while a chicken is eaten.
const unsigned int FEEDING_FEATHER_BURSTS = 2;
//! Length of the fade of the pick of a worker at both ends of the feeding animation.
const Ogre::Real FEEDING_PICK_FADE_LENGTH = 0.12f;
//! Crouch of a creature that uses its hands, as fractions of its body height: forward and down.
const Ogre::Real FEEDING_CROUCH_FORWARD_RATIO = 0.10f;
const Ogre::Real FEEDING_CROUCH_DOWN_RATIO = 0.28f;
//! Forward bend in degrees of the spine at the deepest crouch.
const Ogre::Real FEEDING_CROUCH_BEND = 35.0f;

//! \brief Returns the first bone of the skeleton that has one of the given names, or null.
Ogre::Bone* findFeedingBone(Ogre::Skeleton* skeleton, std::initializer_list<const char*> names)
{
    for(const char* name : names)
        if(skeleton->hasBone(name))
            return skeleton->getBone(name);
    return nullptr;
}

//! \brief Rotates the bone so that the direction from points along the direction to.
void turnFeedingBone(Ogre::Bone* bone, const Ogre::Vector3& from, const Ogre::Vector3& to)
{
    if(from.squaredLength() < 0.0000001f || to.squaredLength() < 0.0000001f)
        return;
    const Ogre::Quaternion parent = bone->getParent() != nullptr ?
        bone->getParent()->_getDerivedOrientation() : Ogre::Quaternion::IDENTITY;
    bone->setOrientation(parent.Inverse() * from.getRotationTo(to) * bone->_getDerivedOrientation());
    bone->_update(true, false);
}

//! \brief Bends a two-bone limb so that the point at tipOffset in the space of the lower bone reaches
//! the target; the target is brought into reach if the limb is too short or too long.
void solveFeedingLimb(Ogre::Bone* upper, Ogre::Bone* lower,
    const Ogre::Vector3& tipOffset, const Ogre::Vector3& target)
{
    const Ogre::Vector3 start = upper->_getDerivedPosition();
    const Ogre::Vector3 hinge = lower->_getDerivedPosition();
    const Ogre::Vector3 end = hinge + lower->_getDerivedOrientation() *
        (lower->_getDerivedScale() * tipOffset);
    const Ogre::Real first = start.distance(hinge), second = hinge.distance(end);
    Ogre::Vector3 direction = target - start;
    const Ogre::Real distance = direction.normalise();
    if(first < 0.0001f || second < 0.0001f || distance < 0.0001f)
        return;
    const Ogre::Real reach = std::max(std::abs(first - second) + 0.00001f,
        std::min(distance, first + second - 0.00001f));
    Ogre::Vector3 bend = hinge - start - direction * direction.dotProduct(hinge - start);
    if(bend.squaredLength() < 0.000001f)
        bend = direction.perpendicular();
    bend.normalise();
    const Ogre::Real along = (first * first - second * second + reach * reach) / (2.0f * reach);
    const Ogre::Real across = std::sqrt(std::max(0.0f, first * first - along * along));
    turnFeedingBone(upper, hinge - start, direction * along + bend * across);
    turnFeedingBone(lower, lower->_getDerivedOrientation() * (lower->_getDerivedScale() * tipOffset),
        target - lower->_getDerivedPosition());
}

//! \brief Smallest time in seconds that the configured grab time of a chicken meal can have.
const Ogre::Real MEAL_MIN_GRAB_SECONDS = 0.2f;
//! \brief Smallest time in seconds that the configured hold time of a chicken meal can have.
const Ogre::Real MEAL_MIN_HOLD_SECONDS = 0.1f;
//! \brief Smallest time in seconds that the configured bite time of a chicken meal can have.
const Ogre::Real MEAL_MIN_BITE_SECONDS = 0.2f;
//! \brief Smallest time in seconds that the configured swallow time of a chicken meal can have.
const Ogre::Real MEAL_MIN_SWALLOW_SECONDS = 0.2f;
//! \brief Part of a bite after which the jaw has opened.
const Ogre::Real MEAL_JAW_OPEN_PART = 0.4f;
//! \brief Part of a bite in which the open jaw snaps shut again.
const Ogre::Real MEAL_JAW_CLOSE_PART = 0.15f;
//! \brief Part of the swallow time that passes after the second bite before the hands let go.
const Ogre::Real MEAL_AFTER_BITE_SWALLOW_PART = 0.1f;
//! \brief Part of the grab time in which the creature reaches for the chicken.
const Ogre::Real MEAL_REACH_GRAB_PART = 0.55f;
//! \brief Part of the grab time after which the chicken is lifted to the mouth.
const Ogre::Real MEAL_LIFT_START_GRAB_PART = 0.5f;
//! \brief Part of the hold time that the lift to the mouth ends early.
const Ogre::Real MEAL_LIFT_HOLD_PART = 0.3f;
//! \brief Part of the swallow time in which the empty hands are released.
const Ogre::Real MEAL_RELEASE_SWALLOW_PART = 0.6f;
//! \brief Part of the swallow time in which the creature stops showing the meal.
const Ogre::Real MEAL_PRESENT_FADE_SWALLOW_PART = 0.7f;
//! \brief Part of a bite after which a chunk of the chicken starts to vanish.
const Ogre::Real MEAL_CHUNK_START_BITE_PART = 0.4f;
//! \brief Part of a bite over which the first chunk of the chicken vanishes.
const Ogre::Real MEAL_FIRST_CHUNK_BITE_PART = 0.2f;
//! \brief Part of a bite over which the rest of the chicken vanishes.
const Ogre::Real MEAL_REST_BITE_PART = 0.3f;
//! \brief Share of the size of the chicken that the first bite takes.
const Ogre::Real MEAL_FIRST_CHUNK_SIZE = 0.25f;
//! \brief Share of the size of the chicken that the second bite takes.
const Ogre::Real MEAL_REST_SIZE = 0.75f;
//! \brief Part of the grab time after which the chicken starts to struggle.
const Ogre::Real MEAL_STRUGGLE_START_GRAB_PART = 0.45f;
//! \brief Part of the grab time over which the struggle of the chicken builds up.
const Ogre::Real MEAL_STRUGGLE_RAMP_GRAB_PART = 0.25f;
//! \brief Share of the struggle that the first bite takes away.
const Ogre::Real MEAL_STRUGGLE_WEAKEN = 0.35f;
//! \brief Roll in degrees with which the chicken is held crosswise above the hands.
const Ogre::Real MEAL_HELD_ROLL_DEGREES = 90.0f;
//! \brief Turn in degrees with which the chicken is held crosswise above the hands.
const Ogre::Real MEAL_HELD_TURN_DEGREES = 50.0f;
//! \brief Share of the length of the chicken by which it hangs below the mouth when it is held in the jaws.
const Ogre::Real MEAL_JAWS_HOLD_DROP = 0.75f;
//! \brief Share of the length of the chicken by which a bite lifts it back towards the mouth.
const Ogre::Real MEAL_JAWS_DIP_DROP = 0.4f;
//! \brief Speed in cycles per second of the turning of the struggling chicken.
const Ogre::Real MEAL_STRUGGLE_YAW_SPEED = 6.5f;
//! \brief Speed in cycles per second of the rolling of the struggling chicken.
const Ogre::Real MEAL_STRUGGLE_ROLL_SPEED = 9.3f;
//! \brief Phase offset of the rolling of the struggling chicken.
const Ogre::Real MEAL_STRUGGLE_ROLL_PHASE = 0.7f;
//! \brief Distance in tiles of the sideways jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_X_AMPLITUDE = 0.014f;
//! \brief Speed in cycles per second of the sideways jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_X_SPEED = 11.0f;
//! \brief Phase offset of the sideways jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_X_PHASE = 1.3f;
//! \brief Distance in tiles of the forward jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_Y_AMPLITUDE = 0.010f;
//! \brief Speed in cycles per second of the forward jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_Y_SPEED = 7.9f;
//! \brief Distance in tiles of the vertical jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_Z_AMPLITUDE = 0.016f;
//! \brief Speed in cycles per second of the vertical jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_Z_SPEED = 8.3f;
//! \brief Phase offset of the vertical jitter of the struggling chicken.
const Ogre::Real MEAL_JITTER_Z_PHASE = 0.4f;
//! \brief Strength of the wing flap of the struggling chicken.
const Ogre::Real MEAL_FLAP_AMPLITUDE = 0.14f;
//! \brief Speed in cycles per second of the wing flap of the struggling chicken.
const Ogre::Real MEAL_FLAP_SPEED = 12.0f;
//! \brief Share of the wing flap that squeezes the chicken in height.
const Ogre::Real MEAL_FLAP_SQUEEZE = 0.5f;
//! \brief Size of the chicken below which it is no longer drawn.
const Ogre::Real MEAL_MIN_VISIBLE_SIZE = 0.03f;
//! \brief Part of a bite after which the feathers fly.
const Ogre::Real MEAL_FEATHER_BITE_PART = 0.45f;
//! \brief Number of key frames of the meal clip of a creature.
const unsigned int MEAL_CLIP_KEY_COUNT = 90;
//! \brief Growth in width and depth of a slime body at the lowest point of a bite.
const Ogre::Real MEAL_SLIME_STRETCH = 0.13f;
//! \brief Shrinking in height of a slime body at the lowest point of a bite.
const Ogre::Real MEAL_SLIME_SQUEEZE = 0.10f;
//! \brief Offset behind the middle of the mouth of a creature without a head bone.
const Ogre::Real MEAL_FALLBACK_MOUTH_BACK = 0.25f;
//! \brief Share of the height at which the mouth of a creature without a head bone lies.
const Ogre::Real MEAL_FALLBACK_MOUTH_HEIGHT = 0.7f;
//! \brief Share of the height by which the mouth lies below the head bone.
const Ogre::Real MEAL_MOUTH_BELOW_HEAD = 0.06f;
//! \brief Gap in front of the jaw bone at which a chicken in the jaws is held.
const Ogre::Real MEAL_MOUTH_JAW_GAP = 0.04f;
//! \brief Share of the height of the chicken below which the mouth does not go when the chicken is in the jaws.
const Ogre::Real MEAL_MOUTH_MIN_CHICKEN_PART = 0.5f;
//! \brief Share by which a bite lowers the chicken held in front of the mouth.
const Ogre::Real MEAL_HELD_BITE_LOWER = 0.8f;

//! Values of the chicken meal (E05): the creature grabs the chicken, holds it in front of its mouth, bites
//! twice while the chicken struggles, and the chicken is gone after the second bite. All values are in the
//! room configuration (rooms.cfg), the numbers here are only the defaults.
struct ChickenMealSettings
{
    Ogre::Real mGrab;
    Ogre::Real mHold;
    Ogre::Real mBite;
    Ogre::Real mPause;
    Ogre::Real mSwallow;
    Ogre::Real mFirstBite;
    Ogre::Real mSecondBite;
    Ogre::Real mTotal;
    Ogre::Real mLookAngle;
    Ogre::Real mBiteAngle;
    Ogre::Real mJawAngle;
    Ogre::Real mBiteLean;
    Ogre::Real mLungeSmall;
    Ogre::Real mLungeBig;
    Ogre::Real mMouthForward;
    Ogre::Real mMouthForwardLunge;
    Ogre::Real mMouthForwardHeavy;
    Ogre::Real mHoldLift;
    Ogre::Real mHandDrop;
    Ogre::Real mHandSpread;
    Ogre::Real mHandSpreadHeight;
    Ogre::Real mReachRatio;
    Ogre::Real mGap;
    Ogre::Real mStruggleYaw;
    Ogre::Real mStruggleRoll;
};

//! \brief Reads one chicken meal value from the room configuration, or the default when the key is missing.
Ogre::Real getChickenMealValue(const char* key, double defaultValue)
{
    return static_cast<Ogre::Real>(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault(key, defaultValue));
}

//! \brief Reads all chicken meal values and works out the times at which the bites and the swallow happen.
ChickenMealSettings getChickenMealSettings()
{
    ChickenMealSettings meal;
    meal.mGrab = std::max(MEAL_MIN_GRAB_SECONDS, getChickenMealValue("ChickenMealGrabSeconds", 0.8));
    meal.mHold = std::max(MEAL_MIN_HOLD_SECONDS, getChickenMealValue("ChickenMealHoldSeconds", 0.6));
    meal.mBite = std::max(MEAL_MIN_BITE_SECONDS, getChickenMealValue("ChickenMealBiteSeconds", 0.4));
    meal.mPause = std::max(static_cast<Ogre::Real>(0.0), getChickenMealValue("ChickenMealPauseSeconds", 0.3));
    meal.mSwallow = std::max(MEAL_MIN_SWALLOW_SECONDS, getChickenMealValue("ChickenMealSwallowSeconds", 0.5));
    meal.mFirstBite = meal.mGrab + meal.mHold;
    meal.mSecondBite = meal.mFirstBite + meal.mBite + meal.mPause;
    meal.mTotal = meal.mSecondBite + meal.mBite + meal.mSwallow;
    meal.mLookAngle = getChickenMealValue("ChickenMealLookDegrees", 9.0);
    meal.mBiteAngle = getChickenMealValue("ChickenMealBiteDegrees", 24.0);
    meal.mJawAngle = getChickenMealValue("ChickenMealJawDegrees", 24.0);
    meal.mBiteLean = getChickenMealValue("ChickenMealBiteLeanDegrees", 10.0);
    meal.mLungeSmall = getChickenMealValue("ChickenMealLungeSmall", 0.07);
    meal.mLungeBig = getChickenMealValue("ChickenMealLungeBig", 0.14);
    meal.mMouthForward = getChickenMealValue("ChickenMealMouthForward", 0.14);
    meal.mMouthForwardLunge = getChickenMealValue("ChickenMealMouthForwardLunge", 0.18);
    meal.mMouthForwardHeavy = getChickenMealValue("ChickenMealMouthForwardHeavy", 0.22);
    meal.mHoldLift = getChickenMealValue("ChickenMealHoldLift", 0.10);
    meal.mHandDrop = getChickenMealValue("ChickenMealHandDrop", 0.12);
    meal.mHandSpread = getChickenMealValue("ChickenMealHandSpread", 0.32);
    meal.mHandSpreadHeight = getChickenMealValue("ChickenMealHandSpreadHeight", 0.12);
    meal.mReachRatio = getChickenMealValue("ChickenMealReachRatio", 1.5);
    meal.mGap = getChickenMealValue("ChickenMealGap", 0.02);
    meal.mStruggleYaw = getChickenMealValue("ChickenMealStruggleYawDegrees", 22.0);
    meal.mStruggleRoll = getChickenMealValue("ChickenMealStruggleRollDegrees", 14.0);
    return meal;
}

//! \brief Smooth step: clamps the value to 0..1 and eases it in and out.
Ogre::Real chickenMealSmooth(Ogre::Real value)
{
    value = std::max(static_cast<Ogre::Real>(0.0), std::min(value, static_cast<Ogre::Real>(1.0)));
    return value * value * (3.0f - 2.0f * value);
}

//! 0 -> 1 -> 0 over one bite: the head dips towards the chicken and comes back
Ogre::Real chickenMealBite(Ogre::Real time, Ogre::Real start, Ogre::Real length)
{
    const Ogre::Real progress = (time - start) / length;
    if((progress <= 0.0f) || (progress >= 1.0f))
        return 0.0f;

    const Ogre::Real wave = Ogre::Math::Sin(Ogre::Math::PI * progress);
    return wave * wave;
}

//! The jaw opens on the way down and snaps shut at the lowest point of the dip
Ogre::Real chickenMealJaw(Ogre::Real time, Ogre::Real start, Ogre::Real length)
{
    const Ogre::Real progress = (time - start) / length;
    if((progress <= 0.0f) || (progress >= 1.0f))
        return 0.0f;

    return chickenMealSmooth(progress / MEAL_JAW_OPEN_PART) * (1.0f - chickenMealSmooth((progress - MEAL_JAW_OPEN_PART) / MEAL_JAW_CLOSE_PART));
}

struct ChickenMealPhase
{
    Ogre::Real mReach;
    Ogre::Real mLift;
    Ogre::Real mRelease;
    Ogre::Real mDip;
    Ogre::Real mJaw;
    Ogre::Real mPresent;
    Ogre::Real mSize;
    Ogre::Real mStruggle;
};

//! Everything that changes during the meal, as a function of the time since the meal started: grab (reach),
//! lift to the mouth, two bites (dip), the chicken getting smaller with each bite, struggling that weakens
//! with the first bite and stops with the second, release of the empty hands after the second bite.
ChickenMealPhase getChickenMealPhase(Ogre::Real time, const ChickenMealSettings& meal)
{
    const Ogre::Real secondEnd = meal.mSecondBite + meal.mBite;
    const Ogre::Real afterMeal = secondEnd + MEAL_AFTER_BITE_SWALLOW_PART * meal.mSwallow;
    ChickenMealPhase phase;
    phase.mReach = chickenMealSmooth(time / (MEAL_REACH_GRAB_PART * meal.mGrab));
    phase.mLift = chickenMealSmooth((time - MEAL_LIFT_START_GRAB_PART * meal.mGrab) /
        (meal.mFirstBite - MEAL_LIFT_START_GRAB_PART * meal.mGrab - MEAL_LIFT_HOLD_PART * meal.mHold));
    phase.mRelease = chickenMealSmooth((time - afterMeal) / (MEAL_RELEASE_SWALLOW_PART * meal.mSwallow));
    phase.mDip = chickenMealBite(time, meal.mFirstBite, meal.mBite) +
        chickenMealBite(time, meal.mSecondBite, meal.mBite);
    phase.mJaw = chickenMealJaw(time, meal.mFirstBite, meal.mBite) +
        chickenMealJaw(time, meal.mSecondBite, meal.mBite);
    phase.mPresent = chickenMealSmooth(time / meal.mGrab) *
        (1.0f - chickenMealSmooth((time - afterMeal) / (MEAL_PRESENT_FADE_SWALLOW_PART * meal.mSwallow)));
    const Ogre::Real firstChunk = chickenMealSmooth((time - (meal.mFirstBite + MEAL_CHUNK_START_BITE_PART * meal.mBite)) / (MEAL_FIRST_CHUNK_BITE_PART * meal.mBite));
    const Ogre::Real rest = chickenMealSmooth((time - (meal.mSecondBite + MEAL_CHUNK_START_BITE_PART * meal.mBite)) / (MEAL_REST_BITE_PART * meal.mBite));
    phase.mSize = 1.0f - MEAL_FIRST_CHUNK_SIZE * firstChunk - MEAL_REST_SIZE * rest;
    phase.mStruggle = chickenMealSmooth((time - MEAL_STRUGGLE_START_GRAB_PART * meal.mGrab) / (MEAL_STRUGGLE_RAMP_GRAB_PART * meal.mGrab)) *
        (1.0f - MEAL_STRUGGLE_WEAKEN * firstChunk) * (1.0f - rest);
    return phase;
}

//! \brief Returns the bounds of the creature in its current animation pose after turning
//! and scaling it. The skeletal animation is computed in software for this.
Ogre::AxisAlignedBox getSleepingPoseBounds(Ogre::Entity* entity,
    const Ogre::Quaternion& orientation, const Ogre::Vector3& scale)
{
    entity->addSoftwareAnimationRequest(false);
    try { entity->_updateAnimation(); }
    catch(...) { entity->removeSoftwareAnimationRequest(false); throw; }
    entity->removeSoftwareAnimationRequest(false);
    Ogre::AxisAlignedBox bounds;
    for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
    {
        Ogre::SubEntity* part = entity->getSubEntity(sub);
        if(!part->isVisible())
            continue;
        Ogre::VertexData* data = part->getSubMesh()->useSharedVertices ?
            entity->_getSkelAnimVertexData() : part->_getSkelAnimVertexData();
        const Ogre::VertexElement* element = data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
        Ogre::HardwareVertexBufferSharedPtr buffer = data->vertexBufferBinding->getBuffer(element->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes = static_cast<unsigned char*>(lock.pData);
        for(size_t index = 0; index < data->vertexCount; ++index)
        {
            float* vertex = nullptr;
            element->baseVertexPointerToElement(bytes +
                (data->vertexStart + index) * buffer->getVertexSize(), &vertex);
            bounds.merge(orientation * (scale * Ogre::Vector3(vertex)));
        }
    }
    return bounds;
}

//! \brief Returns the point of the bed mesh on which a creature lies, in the space of the mesh.
Ogre::Vector3 getBedSupportPoint(const Ogre::MeshPtr& mesh)
{
    // A ray through the centre finds the mattress, not the tops of bed posts.
    Ogre::Vector3 point = mesh->getBounds().getCenter();
    point.z = mesh->getBounds().getMaximum().z + 1.0f;
    const Ogre::Ray ray(point, Ogre::Vector3::NEGATIVE_UNIT_Z);
    Ogre::Real nearest = Ogre::Math::POS_INFINITY;
    for(unsigned int sub = 0; sub < mesh->getNumSubMeshes(); ++sub)
    {
        Ogre::SubMesh* part = mesh->getSubMesh(sub);
        Ogre::VertexData* data = part->useSharedVertices ? mesh->sharedVertexData : part->vertexData;
        const Ogre::VertexElement* element = data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
        Ogre::HardwareVertexBufferSharedPtr vertices = data->vertexBufferBinding->getBuffer(element->getSource());
        Ogre::HardwareBufferLockGuard vertexLock(vertices, Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes = static_cast<unsigned char*>(vertexLock.pData);
        Ogre::HardwareIndexBufferSharedPtr indices = part->indexData->indexBuffer;
        Ogre::HardwareBufferLockGuard indexLock(indices, Ogre::HardwareBuffer::HBL_READ_ONLY);
        for(size_t index = 0; index + 2 < part->indexData->indexCount; index += 3)
        {
            Ogre::Vector3 triangle[3];
            for(size_t corner = 0; corner < 3; ++corner)
            {
                const size_t at = part->indexData->indexStart + index + corner;
                const uint32_t vertexIndex = indices->getType() == Ogre::HardwareIndexBuffer::IT_32BIT ?
                    static_cast<const uint32_t*>(indexLock.pData)[at] : static_cast<const uint16_t*>(indexLock.pData)[at];
                float* vertex = nullptr;
                element->baseVertexPointerToElement(bytes +
                    (data->vertexStart + vertexIndex) * vertices->getVertexSize(), &vertex);
                triangle[corner] = Ogre::Vector3(vertex);
            }
            const Ogre::RayTestResult hit = Ogre::Math::intersects(ray, triangle[0], triangle[1], triangle[2], true, true);
            if(hit.first)
                nearest = std::min(nearest, hit.second);
        }
    }
    point.z = std::isfinite(nearest) ? point.z - nearest : mesh->getBounds().getMinimum().z;
    return point;
}

bool needsCreatureDropFallback(Ogre::Entity* entity)
{
    return !entity->getSkeleton()->hasAnimation("Die") ||
        entity->getMesh()->getName() == "lich.mesh" ||
        entity->getMesh()->getName() == "Cultist.mesh";
}

//! The clip a skeleton plays for the worker that pulls a hurt creature (pulledCreature false) or for the creature
//! that is pulled (true). The clip is named in the room configuration; a skeleton without it plays the fallback
//! clip of the configuration (said once in the log), and the idle clip if it has not even that. A pulled
//! creature with a fallback clip lies still on the last frame of it (freezeOnLastFrame).
std::string chooseDragClip(Ogre::Entity* entity, bool pulledCreature, bool& freezeOnLastFrame)
{
    ConfigManager& config = ConfigManager::getSingleton();
    freezeOnLastFrame = false;
    std::string clip = config.getRoomConfigStringOrDefault(
        pulledCreature ? "DormitoryWoundedDragCreatureClip" : "DormitoryWoundedDragWorkerClip",
        pulledCreature ? EntityAnimation::dragged_anim : EntityAnimation::drag_anim);
    if(entity->getSkeleton()->hasAnimation(clip))
        return clip;

    std::string fallback = config.getRoomConfigStringOrDefault(
        pulledCreature ? "DormitoryWoundedDragCreatureFallbackClip" : "DormitoryWoundedDragWorkerFallbackClip",
        pulledCreature ? EntityAnimation::die_anim : EntityAnimation::walk_anim);
    // The death clip of some models is not made for lying on the ground
    if((fallback == EntityAnimation::die_anim) && needsCreatureDropFallback(entity))
        fallback = EntityAnimation::idle_anim;
    if(!entity->getSkeleton()->hasAnimation(fallback))
        fallback = EntityAnimation::idle_anim;

    static std::set<std::string> sMissingClipsSaid;
    if(sMissingClipsSaid.insert(entity->getMesh()->getName() + "/" + clip).second)
    {
        OD_LOG_INF("Mesh=" + entity->getMesh()->getName() + " has no clip=" + clip + ", showing clip=" + fallback);
    }

    freezeOnLastFrame = pulledCreature && (fallback != EntityAnimation::idle_anim);
    return fallback;
}

//! Builds (once per skeleton) the "CorpseDecay" animation: it holds the final pose of poseName for the given
//! duration while the root bone shrinks by 18% (the corpse settles), and returns its name.
std::string createCreatureDecayAnimation(Ogre::Entity* entity, const std::string& poseName, Ogre::Real duration)
{
    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    const std::string name = "CorpseDecay";
    if(!skeleton->hasAnimation(name))
    {
        const Ogre::Animation* source = skeleton->getAnimation(poseName);
        Ogre::Animation* decay = skeleton->createAnimation(name, duration);
        for(unsigned short boneIndex = 0; boneIndex < skeleton->getNumBones(); ++boneIndex)
        {
            Ogre::Bone* bone = skeleton->getBone(boneIndex);
            Ogre::TransformKeyFrame pose(nullptr, 0);
            if(source->hasNodeTrack(boneIndex))
                source->getNodeTrack(boneIndex)->getInterpolatedKeyFrame(Ogre::TimeIndex(source->getLength()), &pose);
            Ogre::NodeAnimationTrack* track = decay->createNodeTrack(boneIndex);
            for(unsigned key = 0; key <= 2; ++key)
            {
                const Ogre::Real progress = key * 0.5f;
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(progress * duration);
                frame->setRotation(pose.getRotation());
                frame->setTranslate(pose.getTranslate());
                frame->setScale(pose.getScale() * (bone->getParent() == nullptr ? 1.0f - 0.18f * progress : 1.0f));
            }
        }
    }
    if(!entity->hasAnimationState(name))
        entity->getAllAnimationStates()->createAnimationState(name, 0, skeleton->getAnimation(name)->getLength());
    return name;
}

//! \brief Builds seated spa transitions from each creature's existing bath pose without changing shared assets, and the
//! walking spa clips: SpaWade (walking half sunk in the mud), SpaStepIn (one walk cycle over the rim that sinks into the
//! mud from the rim edge on) and SpaStepOut (one walk cycle that rises out of the mud up to the rim edge). The step clips
//! are put at the point of the step by Creature::updateSpaStepLift, which also lifts the bather over the rim (decision
//! 902(3)).
void prepareSpaAnimation(Ogre::Entity* entity, const std::string& name)
{
    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    if(!skeleton->hasAnimation(EntityAnimation::bathe_anim) || !skeleton->hasAnimation(EntityAnimation::idle_anim))
        return;
    if(!skeleton->hasAnimation(name))
    {
        const Ogre::Animation* idle = skeleton->getAnimation(EntityAnimation::idle_anim);
        const Ogre::Animation* bath = skeleton->getAnimation(EntityAnimation::bathe_anim);
        const bool stepIn = name == "SpaStepIn";
        const bool stepOut = name == "SpaStepOut";
        const bool wading = (name == "SpaWade") || stepIn || stepOut;
        const Ogre::Animation* walking = skeleton->getAnimation(EntityAnimation::walk_anim);
        const Ogre::Real duration = wading ? walking->getLength() : 1.0f;
        Ogre::Animation* transition = skeleton->createAnimation(name, duration);
        for(unsigned short bone = 0; bone < skeleton->getNumBones(); ++bone)
        {
            Ogre::TransformKeyFrame standing(nullptr, 0), seated(nullptr, 0);
            if(idle->hasNodeTrack(bone))
                idle->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &standing);
            if(bath->hasNodeTrack(bone))
                bath->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &seated);
            Ogre::NodeAnimationTrack* track = transition->createNodeTrack(bone);
            for(unsigned key = 0; key <= 16; ++key)
            {
                const Ogre::Real progress = key / 16.0f;
                const Ogre::Real smooth = progress * progress * (3.0f - 2.0f * progress);
                const Ogre::Real blend = name == "SpaStand" ? 1.0f - smooth : smooth;
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(progress * duration);
                if(wading)
                {
                    Ogre::TransformKeyFrame step(nullptr, 0);
                    if(walking->hasNodeTrack(bone))
                        walking->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(progress * duration), &step);
                    Ogre::Vector3 sink = Ogre::Vector3::ZERO;
                    if(skeleton->getBone(bone)->getParent() == nullptr)
                        sink.z = std::min(0.0f, (seated.getTranslate().z - standing.getTranslate().z) * 0.5f);
                    // Over the rim the bather sinks into the mud behind the rim edge (half way) and rises out of it
                    // before the edge
                    Ogre::Real depth = 1.0f;
                    if(stepIn)
                    {
                        const Ogre::Real behindEdge = std::max(0.0f, progress * 2.0f - 1.0f);
                        depth = behindEdge * behindEdge * (3.0f - 2.0f * behindEdge);
                    }
                    else if(stepOut)
                    {
                        const Ogre::Real beforeEdge = std::min(1.0f, progress * 2.0f);
                        depth = 1.0f - beforeEdge * beforeEdge * (3.0f - 2.0f * beforeEdge);
                    }
                    sink *= depth;
                    frame->setTranslate(step.getTranslate() + sink);
                    frame->setScale(step.getScale());
                    frame->setRotation(step.getRotation());
                }
                else
                {
                    frame->setTranslate(standing.getTranslate() + (seated.getTranslate() - standing.getTranslate()) * blend);
                    frame->setScale(standing.getScale() + (seated.getScale() - standing.getScale()) * blend);
                    frame->setRotation(Ogre::Quaternion::Slerp(blend, standing.getRotation(), seated.getRotation(), true));
                }
            }
        }
    }
    if(!entity->hasAnimationState(name))
        entity->getAllAnimationStates()->createAnimationState(name, 0, skeleton->getAnimation(name)->getLength());
}

//! Sets the corpseDecay shader parameter (0 = intact, 1 = fully decayed) on every sub-entity material that has it
void setCreatureDecayProgress(Ogre::Entity* entity, Ogre::Real progress)
{
    for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
    {
        Ogre::MaterialPtr material = entity->getSubEntity(sub)->getMaterial();
        for(Ogre::Technique* technique : material->getTechniques())
            for(Ogre::Pass* pass : technique->getPasses())
            {
                if(!pass->hasFragmentProgram())
                    continue;
                Ogre::GpuProgramParametersSharedPtr parameters = pass->getFragmentProgramParameters();
                if(parameters->_findNamedConstantDefinition("corpseDecay", false) != nullptr)
                    parameters->setNamedConstant("corpseDecay", progress);
            }
    }
}
}

namespace
{
//! Returns the lowest z of the entity bounding box once the given orientation and scale
//! are applied. It is used to put a creature that was rotated onto the ground.
Ogre::Real getLowestBoundingBoxZ(Ogre::Entity* entity, const Ogre::Quaternion& orientation,
    const Ogre::Vector3& scale)
{
    const Ogre::AxisAlignedBox::Corners corners = entity->getBoundingBox().getAllCorners();
    Ogre::Real minZ = (orientation * (scale * corners[0])).z;
    for(unsigned int corner = 1; corner < 8; ++corner)
    {
        const Ogre::Real z = (orientation * (scale * corners[corner])).z;
        minZ = std::min(minZ, z);
    }
    return minZ;
}
}

//! \brief Initializes the shared terrain renderer and delayed enemy cloud instances.
//! \param overlaySystem The overlay system used for the on-screen overlays.
RenderManager::RenderManager(Ogre::OverlaySystem* overlaySystem) :
    mHandLight(nullptr),
    mRenderTarget(nullptr),
    m_ZPrePassEnabled(false),
    mHandAnimationState(nullptr),
    mViewport(nullptr),
    mShaderGenerator(nullptr),
    mHandKeeperNode(nullptr),
    mDummyNode(nullptr),
    mHandLightNode(nullptr),
    mShadowCam(nullptr),
    mCreatureTextOverlayDisplayed(false),
    mHandKeeperHandVisibility(0)
{


#if OGRE_VERSION > 0x10A00
    // OGRE 14 sorts the lights only once per frame by default. The world shaders (Room, Claimed, ...) read
    // the nearest lights of each object, so the lights have to be sorted per object as in OGRE 13.
    Ogre::SceneManager::usePerRenderableLights(true);
#endif
    // Ogre's default scene manager whose shadow texture pass skips objects that cast no shadow
    // (most of all the terrain tiles); the shadow texture and the image stay the same.
    mSceneManager = Ogre::Root::getSingleton().createSceneManager(ShadowCasterSceneManager::registerFactory(), "SceneManager");
    mShaderGenerator = Ogre::RTShader::ShaderGenerator::getSingletonPtr();

    mShaderGenerator->setShaderCachePath(ResourceManager::getSingletonPtr()->getShaderCachePath());
    // mShaderGenerator->setShaderCacheEnabled(true);
    
    mShaderGenerator->addSceneManager(mSceneManager); 
    registerMenuDisplayShading(*mShaderGenerator);
    setDynamicShadowsEnabled(ConfigManager::getSingleton().getAudioValue(Config::SHADOWS) == "Yes");
    ddd.setStatic(true);
    mSceneManager->addListener(&ddd);
    mSceneManager->addRenderQueueListener(overlaySystem);
    mDraggableSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("Draggable_scene_node");


    mCreatureSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("Creature_scene_node");
    mTileSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("Tile_scene_node");
    mRoomSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("Room_scene_node");
    mLightSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("Light_scene_node");
    mMainMenuSceneNode = mSceneManager->getRootSceneNode()->createChildSceneNode("MainMenu_scene_node");
    mDraggableSceneNode->setPosition(0.0,0.0,DRAGGABLE_NODE_HEIGHT);
    
    mInstanceManagerCloud = mSceneManager->createInstanceManager(
        "InstanceManagerMeshCloud2",
        "FogOfWarCloud2.mesh",
        "Graphics",
        Ogre::InstanceManager::HWInstancingBasic,
        64,
        Ogre::IM_USEALL,
        0);

    mInstanceManagerCloud->defragmentBatches(true);
}


// Function to save PerlinNoiseTexture to an image file
void RenderManager::saveTexture(Ogre::TexturePtr texture, const std::string& filename) {
    Ogre::HardwarePixelBufferSharedPtr pixelBuffer = texture->getBuffer();
    Ogre::Image image;

    pixelBuffer->lock(Ogre::HardwareBuffer::HBL_READ_ONLY);
    const Ogre::PixelBox& pixelBox = pixelBuffer->getCurrentLock();

    image.loadDynamicImage(static_cast<Ogre::uchar*>(pixelBox.data), texture->getWidth(), texture->getHeight(),
                           1, texture->getFormat(), false);

    image.save(filename);

    pixelBuffer->unlock();
}


//! \brief Switches the shadowingEnabled uniform of every fragment program that has a
//! shadow texture. Includes material clones and techniques created since the
//! game started.
//! \param enabled true to switch shadow receiving on, false to switch it off
static void setShadowingEnabledParameters(bool enabled)
{
    Ogre::ResourceManager::ResourceMapIterator materials = Ogre::MaterialManager::getSingleton().getResourceIterator();
    while(materials.hasMoreElements())
    {
        Ogre::MaterialPtr material = std::static_pointer_cast<Ogre::Material>(materials.getNext());
        for(unsigned short techniqueIndex = 0; techniqueIndex < material->getNumTechniques(); ++techniqueIndex)
        {
            Ogre::Technique* technique = material->getTechnique(techniqueIndex);
            for(unsigned short passIndex = 0; passIndex < technique->getNumPasses(); ++passIndex)
            {
                Ogre::Pass* pass = technique->getPass(passIndex);
                if(!pass->hasFragmentProgram())
                    continue;
                Ogre::GpuProgramParametersSharedPtr parameters = pass->getFragmentProgramParameters();
                if(parameters->hasNamedParameters())
                {
                    const Ogre::GpuNamedConstants& constants = parameters->getConstantDefinitions();
                    if(constants.map.find("shadowingEnabled") != constants.map.end())
                    {
                        bool hasShadowTexture = false;
                        for(unsigned short unit = 0; unit < pass->getNumTextureUnitStates(); ++unit)
                        {
                            if(pass->getTextureUnitState(unit)->getContentType() == Ogre::TextureUnitState::CONTENT_SHADOW)
                                hasShadowTexture = true;
                        }
                        // OGRE 14 rejects an int overload for a bool uniform, so the value goes in as a one element array
                        const int shadowingValue = (enabled && hasShadowTexture) ? 1 : 0;
                        parameters->setNamedConstant("shadowingEnabled", &shadowingValue, 1, 1);
                    }
                }
            }
        }
    }
}

void RenderManager::setDynamicShadowsEnabled(bool enabled)
{
    // Custom shaders apply lighting and shadows in one pass; automatic
    // illumination splitting removes their fragment programs on GL3Plus.
    mSceneManager->setShadowTechnique(enabled ? Ogre::SHADOWTYPE_TEXTURE_ADDITIVE_INTEGRATED : Ogre::SHADOWTYPE_NONE);
    if(enabled)
    {
        mSceneManager->setShadowTexturePixelFormat(Ogre::PF_DEPTH24_STENCIL8);
        mSceneManager->setShadowCameraSetup(Ogre::ShadowCameraSetupPtr(new GroundShadowCameraSetup()));
    }

    // Fixed-function materials also need a receiver when Ogre generates their
    // shaders: integrated shadows do not add a separate receiver pass.
    Ogre::RTShader::RenderState* renderState =
        mShaderGenerator->getRenderState(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
#if OGRE_VERSION_MAJOR >= 13
    const Ogre::RTShader::SubRenderStateList& subStates = renderState->getSubRenderStates();
#else
    const Ogre::RTShader::SubRenderStateList& subStates = renderState->getTemplateSubRenderStateList();
#endif
    Ogre::RTShader::SubRenderState* shadowState = nullptr;
    for(Ogre::RTShader::SubRenderState* subState : subStates)
    {
        if(subState->getType() == Ogre::RTShader::SRS_INTEGRATED_PSSM3)
            shadowState = subState;
    }
    if(enabled && shadowState == nullptr)
        renderState->addTemplateSubRenderState(mShaderGenerator->createSubRenderState(Ogre::RTShader::SRS_INTEGRATED_PSSM3));
    else if(!enabled && shadowState != nullptr)
    {
#if OGRE_VERSION_MAJOR >= 13
        renderState->removeSubRenderState(shadowState);
#else
        renderState->removeTemplateSubRenderState(shadowState);
#endif
    }
    mShaderGenerator->invalidateScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
    setShadowingEnabledParameters(enabled);
}

//! \brief Unregisters callbacks before releasing the renderer's visual resources.
RenderManager::~RenderManager()
{
    mSceneManager->removeListener(&ddd);
    if(mRenderTarget != nullptr)
        mRenderTarget->removeListener(this);
    while(!mCreatureDecayMaterials.empty())
        clearCreatureDecay(mCreatureDecayMaterials.begin()->first);
    cancelCreatureStep();
    cancelCreatureSleepAnimation();
    cancelCreatureFeedingAnimation();
    clearChickenFeatherEffects();
    clearChickenLooks();
    clearCreatureCombatEffects();
    mCreatureDropAnimations.clear();
    mCreatureGroundPoses.clear();
    mCreatureGetUpAnimations.clear();
    clearRoomConstructionEffects();
    clearTreasuryEffects();
    delete DebugDrawer::getSingletonPtr();
    // mSceneManager->destroyInstanceManager(mInstanceManagerCloud);
}

//! \brief Builds the rock border around the map from shared earth wall meshes, grouped in chunk nodes so
//! that chunks outside the view are skipped as a whole; compatible earth shares draw submission.
void RenderManager::createWorldBorder(GameMap* gameMap)
{
    const std::vector<TileSetValue>& borderMeshes = gameMap->getMeshesForEnclosedEarth();
    if(borderMeshes.empty())
        return;

    for(const TileSetValue& value : borderMeshes)
    {
        if(!Ogre::MeshManager::getSingleton().resourceExists(value.getMeshName(), "Graphics"))
            Ogre::MeshManager::getSingleton().load(value.getMeshName(), "Graphics");
        Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(value.getMeshName(), "Graphics");
        unsigned short src;
        if(!meshPtr->suggestTangentVectorBuildParams(src))
            meshPtr->buildTangentVectors(src);
    }

    Ogre::SceneNode* borderNode = mSceneManager->getRootSceneNode()->createChildSceneNode(WORLD_BORDER_NODE_NAME);
    std::map<std::pair<int, int>, Ogre::SceneNode*> chunks;
    const int count = static_cast<int>(borderMeshes.size());
    const int sizeX = gameMap->getMapSizeX();
    const int sizeY = gameMap->getMapSizeY();
    for(int yy = -WORLD_BORDER_TILES; yy < sizeY + WORLD_BORDER_TILES; ++yy)
    {
        for(int xx = -WORLD_BORDER_TILES; xx < sizeX + WORLD_BORDER_TILES; ++xx)
        {
            if(xx >= 0 && xx < sizeX && yy >= 0 && yy < sizeY)
                continue;

            // Shift by the border width so that the chunk index never divides a negative number
            std::pair<int, int> chunkKey((xx + WORLD_BORDER_TILES) / WORLD_BORDER_CHUNK_TILES,
                (yy + WORLD_BORDER_TILES) / WORLD_BORDER_CHUNK_TILES);
            std::map<std::pair<int, int>, Ogre::SceneNode*>::iterator chunk = chunks.find(chunkKey);
            if(chunk == chunks.end())
                chunk = chunks.insert(std::make_pair(chunkKey, borderNode->createChildSceneNode())).first;

            // Fixed variant per position, so the border looks the same in every game
            const TileSetValue& value = borderMeshes[((xx * 7 + yy * 13) % count + count) % count];
            Ogre::Quaternion orientation;
            if(value.getRotationX() != 0.0f)
                orientation = orientation * Ogre::Quaternion(Ogre::Degree(value.getRotationX()), Ogre::Vector3::UNIT_X);
            if(value.getRotationY() != 0.0f)
                orientation = orientation * Ogre::Quaternion(Ogre::Degree(value.getRotationY()), Ogre::Vector3::UNIT_Y);
            if(value.getRotationZ() != 0.0f)
                orientation = orientation * Ogre::Quaternion(Ogre::Degree(value.getRotationZ()), Ogre::Vector3::UNIT_Z);

            // The material of a never-seen earth tile inside the map: no seat colour, no mark, no vision
            Ogre::Entity* entity = mSceneManager->createEntity(
                WORLD_BORDER_NODE_NAME + "_" + Helper::toString(xx) + "_" + Helper::toString(yy),
                Ogre::MeshManager::getSingleton().getByName(value.getMeshName(), "Graphics"));
            if(!value.getMaterialName().empty())
                entity->setMaterialName(value.getMaterialName());
            colourizeEntity(entity, nullptr, false, false);
            entity->setCastShadows(false);
            entity->setLightMask(ALL_LIGHTS_MASK);
            entity->setQueryFlags(0);
            entity->setVisibilityFlags(CullingType::SHOW_MAIN_WINDOW);
            Ogre::SceneNode* tileNode = chunk->second->createChildSceneNode(
                Ogre::Vector3(static_cast<Ogre::Real>(xx), static_cast<Ogre::Real>(yy), 0.0f), orientation);
            tileNode->attachObject(entity);
            mTerrainDrawBatch.add(mSceneManager, entity);
        }
    }
}

//! \brief Destroys the rock border built by createWorldBorder with all its entities.
void RenderManager::destroyWorldBorder()
{
    if(!mSceneManager->hasSceneNode(WORLD_BORDER_NODE_NAME))
        return;

    Ogre::SceneNode* borderNode = mSceneManager->getSceneNode(WORLD_BORDER_NODE_NAME);
    while(borderNode->numChildren() > 0)
    {
        Ogre::SceneNode* chunkNode = static_cast<Ogre::SceneNode*>(borderNode->getChild(0));
        while(chunkNode->numChildren() > 0)
        {
            Ogre::SceneNode* tileNode = static_cast<Ogre::SceneNode*>(chunkNode->getChild(0));
            while(tileNode->numAttachedObjects() > 0)
            {
                Ogre::MovableObject* object = tileNode->getAttachedObject(static_cast<unsigned short>(0));
                tileNode->detachObject(object);
                mSceneManager->destroyMovableObject(object);
            }
            mSceneManager->destroySceneNode(tileNode);
        }
        mSceneManager->destroySceneNode(chunkNode);
    }
    mSceneManager->destroySceneNode(borderNode);
}

//! \brief Initializes game visuals with a seam-covering ground plane bounded by the map edges and the
//! rock border outside of them, then prepares resources needed by creatures that appear later.
//! The depth pre-pass render target is always made new, after releasing any one left over.
void RenderManager::initGameRenderer(GameMap* gameMap)
{
    OD_ASSERT_TRUE(gameMap);
    OD_ASSERT_TRUE(mHandKeeperNode);
    mCreatureTextOverlayDisplayed = false;
    mGameMap = gameMap;
    // Still behind the loading screen: the light count is fixed for the whole game before any shader of it is
    // made, so freeing the menu later rebuilds nothing
    pinWorldShaderLights();

    // Cover tile and room seams with continuous earth inside the map footprint.
    // Extending this opaque plane beyond the map would hide the world background.
    // The plane lies below the deepest tile geometry (arena pit floor at z = -3.012,
    // see ArenaLowered.mesh), otherwise it would hide the pit and the creatures in it.
    const Ogre::Real groundSizeX = static_cast<Ogre::Real>(gameMap->getMapSizeX());
    const Ogre::Real groundSizeY = static_cast<Ogre::Real>(gameMap->getMapSizeY());
    Ogre::MeshManager::getSingleton().createPlane(GROUND_UNDERLAY_MESH_NAME, "Graphics",
        Ogre::Plane(Ogre::Vector3::UNIT_Z, GROUND_UNDERLAY_HEIGHT), groundSizeX, groundSizeY,
        1, 1, true, 1, groundSizeX, groundSizeY, Ogre::Vector3::UNIT_Y);
    Ogre::Entity* ground = mSceneManager->createEntity(GROUND_UNDERLAY_ENTITY_NAME, GROUND_UNDERLAY_MESH_NAME, "Graphics");
    ground->setMaterialName("DungeonGroundUnderlay", "Graphics");
    ground->setCastShadows(false);
    ground->setQueryFlags(0);
    ground->setVisibilityFlags(CullingType::SHOW_ALL);
    Ogre::SceneNode* groundNode = mSceneManager->getRootSceneNode()->createChildSceneNode(GROUND_UNDERLAY_NODE_NAME,
        Ogre::Vector3((gameMap->getMapSizeX() - 1) * 0.5f, (gameMap->getMapSizeY() - 1) * 0.5f, 0.0f));
    groundNode->attachObject(ground);

    createWorldBorder(gameMap);

    // Create the light which follows the single tile selection mesh
    if(mHandLight == nullptr)
    {
        mHandLight = mSceneManager->createLight("MouseLight");
        mHandLight->setType(Ogre::Light::LT_POINT);
        // mHandLight->setDirection(0,0.77,-0.77);
        mHandLight->setDiffuseColour(Ogre::ColourValue(0.65f, 0.65f, 0.45f));
        mHandLight->setSpecularColour(Ogre::ColourValue(0.65f, 0.65f, 0.45f));

        // // the value borrowed from https://wiki.ogre3d.org/-Point+Light+Attenuation
        mHandLight->setAttenuation(500, 1.0, 0.09, 0.032);
        
        
        
        if(mHandLightNode == nullptr)
        {
            mHandLightNode = mLightSceneNode->createChildSceneNode(); //mSceneManager->createSceneNode();
        }
        
        mHandLightNode->attachObject(mHandLight);
    }
    // dirty hack to make the hovering gold tile be height agnostic, please look Gold.material file
    createLiftedGoldMaterials();

    //Add a too small to be visible dummy dirt tile to the hand node
    //so that there will always be a dirt tile "visible"
    //This is an ugly workaround for issue where destroying some entities messes
    //up the lighing for some of the rtshader materials.
    const std::string& defaultTileMesh = gameMap->getMeshForDefaultTile();
    if(!mSceneManager->hasEntity(defaultTileMesh + "_dummyEnt"))
    {
        Ogre::SceneNode* dummyNode = mHandKeeperNode->createChildSceneNode(defaultTileMesh + "_dummyNode");
        dummyNode->setScale(Ogre::Vector3(0.00000001f, 0.00000001f, 0.00000001f));
        Ogre::Entity* dummyEnt = mSceneManager->createEntity(defaultTileMesh + "_dummyEnt", defaultTileMesh);
        dummyEnt->setLightMask(0);
        dummyEnt->setCastShadows(false);
        dummyNode->attachObject(dummyEnt);
        mDummyEntities.push_back(dummyNode);
    }

    // We load every creature class and attach them to the keeper hand.
    // That's an ugly workaround to avoid a crash that occurs when CEGUI refreshes
    // ogre open gl renderer after removing some creatures
    // Note that from what I've seen, loading only one creature like "Troll.mesh" should be
    // enough. However, it doesn't work with other creatures (like "Ziv.mesh"). Since we
    // don't really know why, it is safer to load every creature
    for(uint32_t i = 0; i < gameMap->numClassDescriptions(); ++i)
    {
        const CreatureDefinition* def = gameMap->getClassDescription(i);
        if(!def)
        {
            OD_LOG_WRN("Class description not found!");
            continue;
        }
        // We check if the mesh is already loaded. If not, we load it
        if(mSceneManager->hasEntity(def->getClassName() + "_dummyEnt"))
            continue;

        Ogre::SceneNode* dummyNode = mHandKeeperNode->createChildSceneNode(def->getClassName() + "_dummyNode");
        dummyNode->setScale(Ogre::Vector3(0.00000001f, 0.00000001f, 0.00000001f));
        Ogre::Entity* dummyEnt = mSceneManager->createEntity(def->getClassName() + "_dummyEnt", def->getMeshName());
        dummyEnt->setLightMask(0);
        dummyEnt->setCastShadows(false);
        dummyNode->attachObject(dummyEnt);
        mDummyEntities.push_back(dummyNode);
    }

    // disable the scissors test, so we can generate to as large textures as one wish
    Ogre::Root::getSingleton().getRenderSystem()->setScissorTest(false);
    
    // A target left over from a game that was not stopped would keep a viewport on the camera replaced below
    destroySmokeRenderTarget();

    // Create the RTT texture
    m_texture = Ogre::TextureManager::getSingleton().createManual("smokeTexture", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, Ogre::TEX_TYPE_2D,Ogre::uint(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getViewport()->getActualWidth()), Ogre::uint(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getViewport()->getActualHeight()), 0, Ogre::PF_FLOAT32_RGBA, Ogre::TU_RENDERTARGET, 0);

    // Setup the render target and its listener
    mRenderTarget = m_texture->getBuffer()->getRenderTarget();
    ODFrameListener::getSingleton().getCameraManager()->createCamera("RenderToTexture",ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getNearClipDistance(),ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getFarClipDistance());
    ODFrameListener::getSingleton().getCameraManager()->createCameraNode("RenderToTexture");    
    Ogre::Viewport* tmpViewport = mRenderTarget->addViewport(ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture"));
    tmpViewport->setBackgroundColour(Ogre::ColourValue(1.0f, 1.0f, 1.0f, 1.0f));
    tmpViewport->setClearEveryFrame(true);
    tmpViewport->setOverlaysEnabled(false);
    tmpViewport->setShadowsEnabled(false);
    mRenderTarget->addListener(this);
    mRenderTarget->setAutoUpdated(false);

    // Update the render target (for a correct first frame)
    // getOverlayStatus() is null for every creature whose mesh is not currently created,
    // so it has to be checked the same way ODFrameListener::frameStarted() does. Remember
    // the overlays actually hidden rather than walking the creature list a second time:
    // two loops kept in lockstep only agree as long as nothing changes in between.
    // preRenderTargetUpdate:
    std::vector<MovableTextOverlay*> temporaryHiddenOverlays;
    for (Creature* creature : gameMap->getCreatures())
    {
        CreatureOverlayStatus* overlayStatus = creature->getOverlayStatus();
        if(overlayStatus == nullptr)
            continue;
        MovableTextOverlay* overlay = overlayStatus->getMovableTextOverlay();
        if(overlay == nullptr || !overlay->isVisible())
            continue;
        overlay->setVisible(false);
        temporaryHiddenOverlays.push_back(overlay);
    }
    mRenderTarget->update();
    // postRenderTargetUpdate:
    for (MovableTextOverlay* overlay : temporaryHiddenOverlays)
        overlay->setVisible(true);    
    
    Ogre::MaterialPtr mSmokeMaterial = Ogre::MaterialManager::getSingleton().getByName("Examples/Smoke");
    mSmokeMaterial->getTechnique(0)->getPass(0)->getTextureUnitState(1)->setTexture(m_texture);
    Ogre::TexturePtr myPerlinTexture = createPerlinTexture();
    setupFogMaterial(myPerlinTexture);
    prepareGameCreatureResources(*gameMap);
    prepareGameObjectResources();
    prepareGameShaders();
}

void RenderManager::setup()
{
    OD_LOG_INF("TEST from setup()");
    // Loop through all materials and handle when a scheme is not found
    Ogre::ResourceManager::ResourceMapIterator tmpResourceIterator = Ogre::MaterialManager::getSingleton().getResourceIterator();
    while (tmpResourceIterator.hasMoreElements())
    {
        Ogre::ResourcePtr tmpResourcePtr = tmpResourceIterator.getNext();

	const Ogre::String tmpResourceType = tmpResourcePtr->getCreator()->getResourceType();
	if (tmpResourceType == "Material")
	{
            Ogre::MaterialPtr tmpMaterialPtr = Ogre::static_pointer_cast<Ogre::Material>(tmpResourcePtr);
    // Create a new technique in the material
            Ogre::Technique* tmpTechnique = tmpMaterialPtr->getTechnique(0);
            tmpTechnique->setSchemeName("Normal");
            if (tmpMaterialPtr)
                handleSchemeNotFound(tmpMaterialPtr);
	}
    }
}

// Handles a material when the scheme was not found
void RenderManager::handleSchemeNotFound(Ogre::MaterialPtr material)
{
    // Check if we already have the scheme technique
    if (material->getTechnique("ZPrePassScheme"))
        // Return the function, we are done
        return;
    
    // Filter certain specific materials to never get a new technique
    Ogre::String tmpMaterialName = material->getName();


    if ( material->isTransparent() || tmpMaterialName.find("Background")!=Ogre::String::npos || tmpMaterialName.find("CreatureOverlay")!=Ogre::String::npos || tmpMaterialName.find("Examples/Smoke")!=Ogre::String::npos )
	return;

    // Create a new technique in the material
    Ogre::Technique* tmpTechnique = material->createTechnique();
    tmpTechnique->setName("ZPrePassScheme");

    // Set the scheme name of the technique
    tmpTechnique->setSchemeName("ZPrePassScheme");

    // Create a new pass in the technique
    Ogre::Pass* tmpPass = tmpTechnique->createPass();

    // Point the pass to the technique of the z-prepass materials pass
    Ogre::MaterialPtr tmpZPrePassMaterial = Ogre::MaterialManager::getSingleton().getByName("ZPrePass");
    *tmpPass = *tmpZPrePassMaterial->getTechnique(0)->getPass(0);
    
}


void RenderManager::setPosition(Ogre::Camera* obj, const Ogre::Vector3& vec)
{
	Ogre::Node* tmpNode = obj->getParentNode();
	tmpNode->setPosition(vec);
}

void RenderManager::setOrientation(Ogre::Camera* obj, const Ogre::Quaternion& q)
{
	Ogre::Node* tmpNode = obj->getParentNode();
	tmpNode->setOrientation(q);
}

Ogre::Vector3 RenderManager::getPosition(Ogre::Camera* obj)
{
	return obj->getDerivedPosition();
	//Node* tmpNode = obj->getParentNode();
	//return tmpNode->_getDerivedPosition();
}

Ogre::Quaternion RenderManager::getOrientation(Ogre::Camera* obj)
{
	return obj->getDerivedOrientation();
	//Node* tmpNode = obj->getParentNode();
	//return tmpNode->_getDerivedOrientation();
}

// Called before a render is called to the render target
void RenderManager::preRenderTargetUpdate(const Ogre::RenderTargetEvent& evt)
{
  
    static Ogre::Overlay* tmpOverlay = NULL;
    static Ogre::MaterialPtr tmpMaterial;

    if(!m_ZPrePassEnabled)
        return;    
    
    // if (ODFrameListener::getSingleton().getModeManager()->getInputManager().mKeyboard// ->getKeyboard()
    //     ->isModifierDown(OIS::Keyboard::CapsLock))
    // {
  
        
    //     if (!tmpOverlay)
    //     {
    //         tmpMaterial = Ogre::MaterialManager::getSingleton().getByName("DebugZPrePass");
    //         tmpOverlay = Ogre::OverlayManager::getSingleton().create("blablabla");
    //         tmpOverlay->setZOrder(5);
    //         tmpOverlay->show();

    //         Ogre::OverlayContainer* tmpOverlayContainer = (Ogre::OverlayContainer*)Ogre::OverlayManager::getSingleton().createOverlayElement("Panel", "testnameasd");
    //         tmpOverlayContainer->setMetricsMode(Ogre::GMM_RELATIVE);
    //         tmpOverlayContainer->setPosition(0, 0);
    //         tmpOverlayContainer->setDimensions(1, 1);
    //         tmpOverlayContainer->setMaterialName(tmpMaterial->getName());
    //         tmpOverlayContainer->show();
    //         tmpOverlay->add2D(tmpOverlayContainer);
    //     }
    //     tmpMaterial->getTechnique(0)->getPass(0)->getTextureUnitState(0)->setTexture(m_texture);
    //     tmpOverlay->show();
    // }
    // else
    // {
    //     if (tmpOverlay)
    //         tmpOverlay->hide();
    // }



    // Update the camera
    setPosition(ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture"), getPosition(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()));
    setOrientation(ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture"), getOrientation(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()));
    ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture")->setFOVy(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getFOVy());
    ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture")->setAspectRatio(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getAspectRatio());
    ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture")->setNearClipDistance(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getNearClipDistance());
    ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture")->setFarClipDistance(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getFarClipDistance());
    ODFrameListener::getSingleton().getCameraManager()->getCamera("RenderToTexture")->getViewport()->setMaterialScheme("ZPrePassScheme");
    
}


//! Releases terrain batches before destroying their source entities and game visuals.
void RenderManager::stopGameRenderer(GameMap* gameMap)
{
    mTerrainDrawBatch.clear();
    mGameMap = nullptr;
    mForeignWealth.clear();
    if(mSceneManager->hasEntity(GROUND_UNDERLAY_ENTITY_NAME))
    {
        mSceneManager->destroyEntity(GROUND_UNDERLAY_ENTITY_NAME);
        mSceneManager->destroySceneNode(GROUND_UNDERLAY_NODE_NAME);
        Ogre::MeshManager::getSingleton().remove(GROUND_UNDERLAY_MESH_NAME, "Graphics");
    }
    destroyWorldBorder();
    while(!mCreatureDecayMaterials.empty())
        clearCreatureDecay(mCreatureDecayMaterials.begin()->first);
    rrCancelIdleHandAnimation();
    cancelCreatureStep();
    cancelCreatureSleepAnimation();
    cancelCreatureFeedingAnimation();
    clearChickenFeatherEffects();
    clearChickenLooks();
    clearCreatureCombatEffects();
    mCreatureDropAnimations.clear();
    mCreatureGroundPoses.clear();
    mCreatureGetUpAnimations.clear();
    clearRoomConstructionEffects();
    clearTreasuryEffects();
    rrEnableHeldCreatureDisplay(false, gameMap != nullptr ? gameMap->getLocalPlayer() : nullptr);
    rrDrawTilePreview({}, Ogre::ColourValue::White);
    rrSetHandPose(false, false);
    // We do not remove the entities from mDummyEntities as it is a workaround avoiding a crash and removing
    // them can cause the crash to happen

    // Remove the light following the keeper hand
    if(mHandLight != nullptr)
    {
        mSceneManager->destroyLight(mHandLight);
        mHandLight = nullptr;
    }
    removeLiftedGoldMaterials();
    // The frame loop must stop drawing the depth pre-pass target before its camera goes
    destroySmokeRenderTarget();
    removeIfExists<Ogre::TextureManager>("PerlinNoiseTexture", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME );
    removeIfExists<Ogre::TextureManager>("freshPerlinTexture", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME );
    
}

//! \brief Removes the viewport and listener of the depth pre-pass target and clears mRenderTarget, so that
//! ODFrameListener::frameStarted no longer updates it, and only then destroys the camera, its node and the texture.
void RenderManager::destroySmokeRenderTarget()
{
    if(mRenderTarget != nullptr)
    {
        mRenderTarget->removeListener(this);
        mRenderTarget->removeAllViewports();
        mRenderTarget = nullptr;
    }
    m_texture.reset();
    removeIfExists<Ogre::TextureManager>("smokeTexture", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
    CameraManager* cameraManager = ODFrameListener::getSingleton().getCameraManager();
    if(cameraManager->hasCamera("RenderToTexture"))
        cameraManager->destroyCamera("RenderToTexture");
    if(cameraManager->hasCameraNode("RenderToTexture"))
        cameraManager->destroyCameraNode("RenderToTexture");
}

//! \brief Looks up the camera of every viewport of mRenderTarget among the live cameras of the scene manager by
//! pointer; a camera that is not found was destroyed while the target still shows it.
bool RenderManager::hasRenderTargetWithDestroyedCamera() const
{
    if(mRenderTarget == nullptr)
        return false;

    const Ogre::SceneManager::CameraList& cameras = mSceneManager->getCameras();
    for(unsigned short index = 0; index < mRenderTarget->getNumViewports(); ++index)
    {
        const Ogre::Camera* camera = mRenderTarget->getViewport(index)->getCamera();
        bool live = false;
        for(Ogre::SceneManager::CameraList::const_iterator it = cameras.begin(); it != cameras.end(); ++it)
        {
            if(it->second == camera)
            {
                live = true;
                break;
            }
        }
        if(!live)
            return true;
    }
    return false;
}

void RenderManager::triggerCompositor(const std::string& compositorName)
{
    Ogre::CompositorManager::getSingleton().setCompositorEnabled(mViewport, compositorName.c_str(), true);
}

//! \brief Creates the scene: lights, the keeper hand with its poses, tools and idle props, and the hand overlay.
void RenderManager::createScene(Ogre::Viewport* nViewport)
{
    OD_LOG_INF("Creating scene...");
    
    mViewport = nViewport;

    
    //Set up the shader generator
    Ogre::ResourceGroupManager::getSingleton().addResourceLocation(
        ResourceManager::getSingleton().getShaderCachePath(), "FileSystem", "Graphics");

    mViewport->setMaterialScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);

    // Sets the overall world lighting.
    mSceneManager->setAmbientLight(BASE_AMBIENT_VALUE);

    Ogre::ParticleSystem::setDefaultNonVisibleUpdateTimeout(5);

    // Create the nodes that will follow the mouse pointer.
    Ogre::Entity* keeperHandEnt = mSceneManager->createEntity("keeperHandEnt", "Keeperhand.mesh");
    createKeeperHandPoses(keeperHandEnt);
    keeperHandEnt->setLightMask(0);
    keeperHandEnt->setCastShadows(false);
    mHandAnimationState = keeperHandEnt->getAnimationState("Idle");
    mHandAnimationState->setTimePosition(0);
    mHandAnimationState->setLoop(true);
    mHandAnimationState->setEnabled(true);
    // Note that we need to render something on OD_RENDER_QUEUE_ID_GUI otherwise, Ogre
    // will not call the render function with queue id = OD_RENDER_QUEUE_ID_GUI and the
    // GUI will not be displayed
    keeperHandEnt->setRenderQueueGroup(OD_RENDER_QUEUE_ID_GUI);

    Ogre::OverlayManager& overlayManager = Ogre::OverlayManager::getSingleton();
    Ogre::Overlay* handKeeperOverlay = overlayManager.create(keeperHandEnt->getName() + "_Ov");
    mHandKeeperNode = mSceneManager->createSceneNode(keeperHandEnt->getName() + "_node");
    Ogre::SceneNode* handModelNode = mHandKeeperNode->createChildSceneNode();
    // The right hand model of the creatures package lies like the former hand: with these turns its back faces the
    // camera in the idle state and the thumb sits on the former side (measured against the former hand).
    handModelNode->setOrientation(Ogre::Quaternion(Ogre::Degree(65.0f), Ogre::Vector3::UNIT_Z) *
        Ogre::Quaternion(Ogre::Degree(35.0f), Ogre::Vector3::UNIT_Y));
    handModelNode->attachObject(keeperHandEnt);
    createKeeperHandDigAnimation(keeperHandEnt);
    createKeeperHandBuildAnimation(keeperHandEnt);
    createKeeperHandIdleAnimations(keeperHandEnt);
    mHandIdleProp = mSceneManager->createManualObject("KeeperHandIdleProp");
    mHandIdleProp->setDynamic(true);
    mHandIdleProp->setCastShadows(false);
    mHandIdleProp->setLightMask(0);
    mHandIdleProp->setRenderQueueGroup(OD_RENDER_QUEUE_ID_GUI);
    handModelNode->attachObject(mHandIdleProp);
    mHandIdleProp->setVisible(false);
    mHeldCreatureGrip = mSceneManager->createSceneNode("KeeperHeldCreatureGrip");
    mHeldCreatureStorage = mSceneManager->createSceneNode("KeeperHeldCreatureStorage");
    if(mHandKeeperHandVisibility == 0)
        mHandKeeperNode->addChild(mHeldCreatureGrip);
    mHandPickaxe = mSceneManager->createManualObject("KeeperHandPickaxe");
    mHandPickaxe->setCastShadows(false);
    mHandPickaxe->setRenderQueueGroup(OD_RENDER_QUEUE_ID_GUI);
    // Use interior atlas regions from the existing wood and metal textures.
    const Ogre::FloatRect woodArea(5.0f/128, 2.0f/128, 39.0f/128, 124.0f/128);
    const Ogre::FloatRect metalArea(58.0f/128, 42.0f/128, 118.0f/128, 118.0f/128);
    const Ogre::FloatRect shaftSurface(-0.006f, -0.065f, 0.006f, 0.075f);
    const Ogre::FloatRect headSurface(-0.085f, 0.043f, 0.085f, 0.085f);
    mHandPickaxe->begin("HandTool/Wood", Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
    addPickaxePrism(mHandPickaxe, {{-0.006f,-0.065f}, {0.006f,-0.065f}, {0.006f,0.075f}, {-0.006f,0.075f}},
        0.005f, Ogre::ColourValue::White, shaftSurface, woodArea);
    mHandPickaxe->end();
    mHandPickaxe->begin("HandTool/Metal", Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
    // Convex sections retain the curved head's hollow underside when triangulated.
    addPickaxePrism(mHandPickaxe, {{-0.085f,0.043f}, {-0.042f,0.057f}, {-0.05f,0.073f}},
        0.008f, Ogre::ColourValue::White, headSurface, metalArea);
    addPickaxePrism(mHandPickaxe, {{-0.042f,0.057f}, {0,0.065f}, {0,0.085f}, {-0.05f,0.073f}},
        0.008f, Ogre::ColourValue::White, headSurface, metalArea);
    addPickaxePrism(mHandPickaxe, {{0,0.065f}, {0.042f,0.057f}, {0.05f,0.073f}, {0,0.085f}},
        0.008f, Ogre::ColourValue::White, headSurface, metalArea);
    addPickaxePrism(mHandPickaxe, {{0.042f,0.057f}, {0.085f,0.043f}, {0.05f,0.073f}},
        0.008f, Ogre::ColourValue::White, headSurface, metalArea);
    mHandPickaxe->end();
    // The closed fingers wrap around the shaft across the palm. Both tools share this grip. The hammer's place in
    // the Hand2 frame (fixed to the palm, the points taken on the open hand) comes
    // from the approved grip points: the red point at the index finger root and the blue point at the little finger
    // root of the hand lie on the red and blue points of the hammer shaft, on its striking side, and the shaft is turned about that line toward the middle between the palm normal and the thumb root; set with Blender
    // constraints on the hand model of the creatures package (2026-12-13). The pickaxe's Y shaft and X head take
    // the same place as the hammer's Z shaft and Y head.
    const Ogre::Vector3 toolGripOffset(-0.008820f, 0.026222f, 0.012930f);
    const Ogre::Quaternion hammerGripTurn(0.542510f, 0.329449f, 0.692415f, 0.343086f);
    Ogre::TagPoint* toolGrip = keeperHandEnt->attachObjectToBone("Hand2", mHandPickaxe, hammerGripTurn *
        Ogre::Quaternion(Ogre::Degree(90.0f), Ogre::Vector3::UNIT_Z) *
        Ogre::Quaternion(Ogre::Degree(90.0f), Ogre::Vector3::UNIT_X), toolGripOffset);
    toolGrip->setScale(0.6f, 0.6f, 0.6f);
    mHandPickaxe->setVisible(false);
    mHandHammer = mSceneManager->createEntity("KeeperHandHammer", "BasicHammer.mesh");
    mHammerStrikePoint = getHammerStrikePoint(mHandHammer->getMesh());
    mHandHammer->setMaterialName("HandTool/Hammer", "Graphics");
    mHandHammer->setCastShadows(false);
    mHandHammer->setLightMask(0);
    mHandHammer->setRenderQueueGroup(OD_RENDER_QUEUE_ID_GUI);
    // The hammer keeps its authored Z shaft in the grip measured from the points and is turned 40 degrees about
    // that shaft, so at the middle of the forward build strike its striking face points to the bottom of the screen,
    // the direction the face moves (measured in the game camera: 0 degrees gave south-west, 90 gave south-east).
    const float hammerShaftTurnDegrees = 40.0f;
    Ogre::TagPoint* hammerGrip = keeperHandEnt->attachObjectToBone("Hand2", mHandHammer, hammerGripTurn *
        Ogre::Quaternion(Ogre::Degree(hammerShaftTurnDegrees), Ogre::Vector3::UNIT_Z), toolGripOffset);
    hammerGrip->setScale(0.2f, 0.2f, 0.2f);
    mHandHammer->setVisible(false);
    mHandKeeperNode->setScale(Ogre::Vector3::UNIT_SCALE * KEEPER_HAND_POS_Z);
    mHandKeeperNode->setPosition(0.0f, 0.0f, -KEEPER_HAND_POS_Z);
    handKeeperOverlay->add3D(mHandKeeperNode);
    handKeeperOverlay->show();

    mHandKeeperNode->setVisible(mHandKeeperHandVisibility == 0);
    new DebugDrawer(mSceneManager, 0.1f);

}

void RenderManager::setWorldAmbientLightingFactor(float lightFactor)
{
    Ogre::ColourValue factoredLighting(BASE_AMBIENT_VALUE * lightFactor);
    // The settings window in the main menu must not brighten the menu scene with the game ambient.
    if(mMenuAmbientActive)
    {
        mWorldAmbient = factoredLighting;
        return;
    }
    mSceneManager->setAmbientLight(factoredLighting);
}

//! \brief Saves the current world ambient and replaces it with the menu's own ambient until endMenuAmbient().
void RenderManager::beginMenuAmbient(const Ogre::ColourValue& menuAmbient)
{
    if(!mMenuAmbientActive)
        mWorldAmbient = mSceneManager->getAmbientLight();
    mMenuAmbientActive = true;
    mSceneManager->setAmbientLight(menuAmbient);
}

void RenderManager::setMenuAmbient(const Ogre::ColourValue& menuAmbient)
{
    if(mMenuAmbientActive)
        mSceneManager->setAmbientLight(menuAmbient);
}

//! \brief Restores the world ambient saved by beginMenuAmbient(), including settings changed meanwhile.
void RenderManager::endMenuAmbient()
{
    if(!mMenuAmbientActive)
        return;
    mMenuAmbientActive = false;
    mSceneManager->setAmbientLight(mWorldAmbient);
}

void RenderManager::pinMenuShaderLights()
{
    Ogre::RTShader::RenderState* renderState =
        mShaderGenerator->getRenderState(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
    renderState->setLightCountAutoUpdate(false);
    renderState->setLightCount(static_cast<Ogre::int32>(mSceneManager->getMovableObjects(Ogre::MOT_LIGHT).size()));
    mShaderGenerator->invalidateScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
}

//! \brief The game freed the menu: initGameRenderer() has normally fixed the game's light count already, then
//! nothing is rebuilt here and the shaders prepared during the map load stay valid.
void RenderManager::releaseMenuShaderLights()
{
    pinWorldShaderLights();
}

//! \brief Does nothing once the shader generator is destroyed, because the menu is also freed while the game shuts
//! down, after the application destroyed the generator.
void RenderManager::pinWorldShaderLights()
{
    if(Ogre::RTShader::ShaderGenerator::getSingletonPtr() != mShaderGenerator)
        return;
    // No material sets max_lights and none iterates per light, so every pass gets at most this many lights; a
    // generated shader for more lights only adds slots that Ogre fills with black lights.
    const Ogre::int32 lightCount = OGRE_MAX_SIMULTANEOUS_LIGHTS;
    Ogre::RTShader::RenderState* renderState =
        mShaderGenerator->getRenderState(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
    if(!renderState->getLightCountAutoUpdate() && renderState->getLightCount() == lightCount)
        return;
    renderState->setLightCountAutoUpdate(false);
    renderState->setLightCount(lightCount);
    mShaderGenerator->invalidateScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
}

//! \brief Adds the materials of an entity, of its sub entities and of the objects attached to its bones.
//! Particle systems add the material of their sprites.
static void collectMenuObjectMaterials(const Ogre::MovableObject* object, std::set<Ogre::Material*>& materials)
{
    const Ogre::Entity* entity = dynamic_cast<const Ogre::Entity*>(object);
    if(entity != nullptr)
    {
        for(const Ogre::SubEntity* subEntity : entity->getSubEntities())
        {
            const Ogre::MaterialPtr& material = subEntity->getMaterial();
            if(material)
                materials.insert(material.get());
        }
        for(const Ogre::MovableObject* attached : entity->getAttachedObjects())
            collectMenuObjectMaterials(attached, materials);
        return;
    }
    const Ogre::ParticleSystem* particleSystem = dynamic_cast<const Ogre::ParticleSystem*>(object);
    if(particleSystem == nullptr)
        return;
    Ogre::MaterialPtr material = Ogre::MaterialManager::getSingleton().getByName(
        particleSystem->getMaterialName(), particleSystem->getResourceGroupName());
    if(material)
        materials.insert(material.get());
}

//! \brief Adds the materials of every object below a menu scene node, child nodes included.
static void collectMenuNodeMaterials(const Ogre::Node* node, std::set<Ogre::Material*>& materials)
{
    const Ogre::SceneNode* sceneNode = dynamic_cast<const Ogre::SceneNode*>(node);
    if(sceneNode != nullptr)
    {
        for(const Ogre::MovableObject* object : sceneNode->getAttachedObjects())
            collectMenuObjectMaterials(object, materials);
    }
    for(const Ogre::Node* child : node->getChildren())
        collectMenuNodeMaterials(child, materials);
}

void RenderManager::prepareMenuShaders()
{
    std::set<Ogre::Material*> materials;
    collectMenuNodeMaterials(mMainMenuSceneNode, materials);
    const Ogre::String& scheme = Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME;
    // The same two calls the technique resolver makes when a material first renders; materials with their own
    // programs are refused here as there and keep them.
    for(Ogre::Material* material : materials)
    {
        material->load();
        if(!mShaderGenerator->createShaderBasedTechnique(*material, Ogre::MaterialManager::DEFAULT_SCHEME_NAME, scheme))
            continue;
        mShaderGenerator->validateMaterial(scheme, *material);
    }
    OD_LOG_INF("Prepared the shaders of " + Helper::toString(static_cast<uint32_t>(materials.size())) + " menu materials");
}

//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::prepareGeneratedShaders(Ogre::Material& material)
{
    FrameStallTrace::Scope trace(FrameStallTrace::MaterialPreparation, material.getName().c_str());
    const Ogre::String& scheme = Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME;
    material.load();
    if(!mShaderGenerator->createShaderBasedTechnique(material, Ogre::MaterialManager::DEFAULT_SCHEME_NAME, scheme))
        return;
    mShaderGenerator->validateMaterial(scheme, material);
}

//! Prefixes of the materials of the creature badges and emotes, which are shown in overlays.
static const char* const GAME_OVERLAY_MATERIAL_PREFIXES[] = {"CreatureEmote_", "CreatureOverlay"};
//! Prefixes of creature props, reaction and room effects, and the Tavern surfaces loaded on first construction.
static const char* const GAME_EFFECT_MATERIAL_PREFIXES[] = {"CreatureProp_", "ReactionParticle", "RoomAmb", "Tavern"};
//! Suffix of the overlay material copies whose shaders prepareGameShaders() makes.
static const Ogre::String PREPARED_OVERLAY_SUFFIX = "##_PreparedOverlay";

//! \brief True when every texture the material names can be found in a resource group. The textures of a room whose
//! room package is missing cannot; such a material is not prepared ahead (its room is not available and never shows
//! it), so the preparation does not try to load files that are not there.
static bool materialTexturesFound(const Ogre::Material& material)
{
    Ogre::ResourceGroupManager& groups = Ogre::ResourceGroupManager::getSingleton();
    for(const Ogre::Technique* technique : material.getTechniques())
    {
        for(const Ogre::Pass* pass : technique->getPasses())
        {
            for(const Ogre::TextureUnitState* unit : pass->getTextureUnitStates())
            {
                for(unsigned int frame = 0; frame < unit->getNumFrames(); ++frame)
                {
                    const Ogre::String& texture = unit->getFrameTextureName(frame);
                    if(!texture.empty() && !groups.resourceExistsInAnyGroup(texture))
                        return false;
                }
            }
        }
    }
    return true;
}

//! \brief True when the textures of every material of the mesh can be found (see materialTexturesFound()).
static bool meshTexturesFound(const Ogre::Mesh& mesh)
{
    Ogre::MaterialManager& materials = Ogre::MaterialManager::getSingleton();
    for(const Ogre::SubMesh* subMesh : mesh.getSubMeshes())
    {
        Ogre::MaterialPtr material = materials.getByName(subMesh->getMaterialName(), mesh.getGroup());
        if(material && !materialTexturesFound(*material))
            return false;
    }
    return true;
}

//! \brief Tells whether a name starts with one of the given prefixes.
template<size_t Count>
static bool hasPrefix(const Ogre::String& name, const char* const (&prefixes)[Count])
{
    for(const char* prefix : prefixes)
    {
        if(name.compare(0, std::strlen(prefix), prefix) == 0)
            return true;
    }
    return false;
}

//! \brief Prepares effects, overlays and Tavern surfaces without changing their visible settings.
//! Materials whose textures are in a missing room package are left out.
//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::prepareGameShaders()
{
    FrameStallTrace::Scope trace(FrameStallTrace::ResourcePreparation);
    if(mShaderGenerator == nullptr)
        return;
    Ogre::MaterialManager& materialManager = Ogre::MaterialManager::getSingleton();
    std::set<Ogre::String> effectNames;
    std::set<Ogre::String> overlayNames;
    Ogre::ResourceManager::ResourceMapIterator resources = materialManager.getResourceIterator();
    while(resources.hasMoreElements())
    {
        const Ogre::String name = resources.getNext()->getName();
        // Copies made at run time (seat colours, contours, earlier preparations) are left alone
        if(name.find("##") != Ogre::String::npos || name.find("_[") != Ogre::String::npos)
            continue;
        if(hasPrefix(name, GAME_OVERLAY_MATERIAL_PREFIXES))
            overlayNames.insert(name);
        else if(hasPrefix(name, GAME_EFFECT_MATERIAL_PREFIXES))
            effectNames.insert(name);
    }
    // The particle systems of spells, traps, rooms and creatures are made from these templates
    Ogre::ParticleSystemManager::ParticleSystemTemplateIterator templates =
        Ogre::ParticleSystemManager::getSingleton().getTemplateIterator();
    while(templates.hasMoreElements())
    {
        const Ogre::String name = templates.getNext()->getMaterialName();
        if(!name.empty())
            effectNames.insert(name);
    }

    uint32_t prepared = 0;
    for(const Ogre::String& name : effectNames)
    {
        Ogre::MaterialPtr material = materialManager.getByName(name);
        // A material of a room whose room package is missing is never shown and is not prepared
        if(!material || !materialTexturesFound(*material))
            continue;
        prepareGeneratedShaders(*material);
        ++prepared;
    }
    // An overlay switches off lighting, shadows and the depth check of its material (OverlayElement::setMaterial)
    // before the shaders are made. A copy with the same settings makes the same shaders and keeps them alive,
    // and the material itself stays untouched until an overlay takes it.
    for(const Ogre::String& name : overlayNames)
    {
        Ogre::MaterialPtr material = materialManager.getByName(name);
        if(!material)
            continue;
        const Ogre::String preparedName = name + PREPARED_OVERLAY_SUFFIX;
        Ogre::MaterialPtr copy = materialManager.getByName(preparedName, material->getGroup());
        if(!copy)
        {
            copy = material->clone(preparedName);
            copy->setLightingEnabled(false);
            copy->setReceiveShadows(false);
            copy->setDepthCheckEnabled(false);
        }
        prepareGeneratedShaders(*copy);
        ++prepared;
    }
    OD_LOG_INF("Prepared the shaders of " + Helper::toString(prepared) + " game effect and room materials");
}

//! Infix of the material copies that carry the hardware skinning stage (see useShaderSkinning()).
static const Ogre::String SHADER_SKINNING_INFIX = "_RtssSkin_";
//! Skeletons with more bones than this are left to the CPU. The array of bone matrices is 3 vec4 per bone.
static const Ogre::ushort SHADER_SKINNING_MAX_BONES = 128;

//! Adds skinning to authored-material copies and discards failed copies so later entities can retry.
bool RenderManager::useShaderSkinning(Ogre::Entity* entity)
{
#if OGRE_VERSION_MAJOR >= 13
    if(entity == nullptr || mShaderGenerator == nullptr || !entity->hasSkeleton() || entity->getMesh()->hasVertexAnimation())
        return false;

    // Ogre skins an entity on the GPU only when every sub entity is skinned there, so check all before changing any.
    for(const Ogre::SubEntity* subEntity : entity->getSubEntities())
    {
        const Ogre::MaterialPtr& material = subEntity->getMaterial();
        if(!material || material->getNumTechniques() == 0)
            return false;
        // The visibility of these parts is found by the name of their material, which the copy would change.
        if(material->getName() == "ItemBagSealed" || material->getName() == "ChickenStraw")
            return false;
        for(unsigned short t = 0; t < material->getNumTechniques(); ++t)
        {
            const Ogre::Technique* technique = material->getTechnique(t);
            // RTSS adds programmable techniques after first use. They are regenerated on the copy,
            // so only authored programs should prevent adding skinning to a later entity.
            if(technique->getSchemeName() == Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME &&
                technique->getNumPasses() > 0 && technique->getPass(0)->getUserObjectBindings().getUserAny(
                    Ogre::RTShader::TargetRenderState::UserKey).has_value())
                continue;
            for(unsigned short p = 0; p < technique->getNumPasses(); ++p)
            {
                const Ogre::Pass* pass = technique->getPass(p);
                if(pass->hasVertexProgram() || pass->hasGeometryProgram() || pass->hasTessellationHullProgram()
                    || pass->hasTessellationDomainProgram())
                    return false;
            }
        }
    }

    Ogre::RTShader::HardwareSkinningFactory* factory = static_cast<Ogre::RTShader::HardwareSkinningFactory*>(
        mShaderGenerator->getSubRenderStateFactory(Ogre::RTShader::SRS_HARDWARE_SKINNING));
    if(factory == nullptr)
        return false;
    factory->setMaxCalculableBoneCount(SHADER_SKINNING_MAX_BONES);
    // A skinned entity needs a skinning shadow caster, else its shadow shows the bind pose. The caster of the creatures
    // rebuilds the fourth weight from the other three, so it serves meshes with any number of weights.
    Ogre::MaterialPtr caster = Ogre::MaterialManager::getSingleton().getByName("CreatureShadowCaster");
    if(caster)
        factory->setCustomShadowCasterMaterials(Ogre::RTShader::ST_LINEAR, caster, caster, caster, caster);

    const Ogre::String& scheme = Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME;
    std::vector<Ogre::MaterialPtr> skinned;
    for(Ogre::SubEntity* subEntity : entity->getSubEntities())
    {
        Ogre::MaterialPtr material = subEntity->getMaterial();
        if(material->getName().find(SHADER_SKINNING_INFIX) != Ogre::String::npos)
        {
            skinned.push_back(material);
            continue;
        }
        const Ogre::String copyName = material->getName() + SHADER_SKINNING_INFIX + entity->getMesh()->getName();
        Ogre::MaterialPtr copy = Ogre::MaterialManager::getSingleton().getByName(copyName);
        if(!copy)
        {
            copy = material->clone(copyName);
            // The copy gets the render states of the original, then the skinning stage in every pass.
            mShaderGenerator->cloneShaderBasedTechniques(*material, *copy);
            if(!mShaderGenerator->createShaderBasedTechnique(*copy, Ogre::MaterialManager::DEFAULT_SCHEME_NAME, scheme))
            {
                OD_LOG_ERR("Cannot create the shader technique of " + copyName);
                // An incomplete cached copy would bypass stage creation for every later entity using this mesh.
                mShaderGenerator->removeAllShaderBasedTechniques(*copy);
                Ogre::MaterialManager::getSingleton().remove(copy->getHandle());
                return false;
            }
            const Ogre::Technique* technique = copy->getTechnique(0);
            for(unsigned short p = 0; p < technique->getNumPasses(); ++p)
            {
                Ogre::RTShader::RenderState* renderState = mShaderGenerator->getRenderState(scheme, *copy, p);
                bool hasSkinning = false;
                for(const Ogre::RTShader::SubRenderState* subState : renderState->getSubRenderStates())
                    hasSkinning = hasSkinning || subState->getType() == Ogre::RTShader::SRS_HARDWARE_SKINNING;
                if(!hasSkinning)
                    renderState->addTemplateSubRenderState(
                        mShaderGenerator->createSubRenderState(Ogre::RTShader::SRS_HARDWARE_SKINNING));
            }
        }
        skinned.push_back(copy);
    }

    for(size_t index = 0; index < skinned.size(); ++index)
        entity->getSubEntity(static_cast<unsigned int>(index))->setMaterial(skinned[index]);
    // Reads the bone and weight counts of the mesh into the materials and regenerates their shaders.
    factory->prepareEntityForSkinning(entity);
    return true;
#else
    return false;
#endif
}

//! \brief Adds a menu point light with its own scene node so several lights can coexist.
Ogre::Light* RenderManager::addPointLightMenu(const std::string& name, const Ogre::Vector3& pos,
        const Ogre::ColourValue& diffuse, const Ogre::ColourValue& specular, Ogre::Real attenuationRange,
        Ogre::Real attenuationConstant, Ogre::Real attenuationLinear, Ogre::Real attenuationQuadratic)
{
    if(mSceneManager->hasLight(name))
    {
        OD_LOG_ERR("There is already a light=" + name);
        return nullptr;
    }

    Ogre::Light* light = mSceneManager->createLight(name);
    Ogre::SceneNode* sn = mSceneManager->getRootSceneNode()->createChildSceneNode("PointLightMenuSceneNode_" + name, pos);
    sn->attachObject(light);
    light->setType(Ogre::Light::LT_POINT);
    // The menu has dozens of lights; shadow maps for them would be rendered again every frame.
    light->setCastShadows(false);
    light->setDiffuseColour(diffuse);
    light->setSpecularColour(specular);
    light->setAttenuation(attenuationRange, attenuationConstant, attenuationLinear, attenuationQuadratic);
    return light;
}

//! \brief Removes a menu point light and the root child node that owns it.
void RenderManager::removePointLightMenu(Ogre::Light* light)
{
    Ogre::SceneNode* node = light->getParentSceneNode();
    mSceneManager->destroyLight(light);
    mSceneManager->getRootSceneNode()->removeAndDestroyChild(node->getName());
}

Ogre::Entity* RenderManager::addEntityMenu(const std::string& meshName, const std::string& entityName,
        const Ogre::Vector3& pos)
{
    if(mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is already an entity=" + entityName);
        return nullptr;
    }

    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName,"Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName,"Graphics");

    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName,"Graphics");

    unsigned short src;
    if (!meshPtr->suggestTangentVectorBuildParams(src))
    {
        meshPtr->buildTangentVectors(src);
    } 

    Ogre::Entity* ent = mSceneManager->createEntity(entityName, meshPtr);
    // Banners, crows, cages, chained dead and the other animated menu models would otherwise be skinned on the CPU.
    useShaderSkinning(ent);

    Ogre::SceneNode* node = mMainMenuSceneNode->createChildSceneNode(ent->getName() + "_node");
    node->attachObject(ent);
    node->setPosition(pos);

    return ent;
}

void RenderManager::removeEntityMenu(Ogre::Entity* ent)
{
    Ogre::SceneNode* entNode = mSceneManager->getSceneNode(ent->getName() + "_node");
    entNode->detachObject(ent);
    mMainMenuSceneNode->removeChild(entNode);
    mSceneManager->destroySceneNode(entNode->getName());
    mSceneManager->destroyEntity(ent);
}

Ogre::AnimationState* RenderManager::setMenuEntityAnimation(const std::string& entityName, const std::string& animation, bool loop)
{
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is no entity=" + entityName);
        return nullptr;
    }

    Ogre::Entity* ent = mSceneManager->getEntity(entityName);
    if(!ent->hasAnimationState(animation))
    {
        OD_LOG_ERR("Entity=" + ent->getName() + ", has no animation=" + animation);
        return nullptr;
    }

    return setEntityAnimation(ent, animation, loop);
}

bool RenderManager::updateMenuEntityAnimation(Ogre::AnimationState* animState, Ogre::Real timeSinceLastFrame)
{
    animState->addTime(timeSinceLastFrame);
    return animState->hasEnded();
}

Ogre::SceneNode* RenderManager::getMenuEntityNode(const std::string& entityName)
{
    std::string nodeName = entityName + "_node";
    if(!mSceneManager->hasSceneNode(nodeName))
    {
        OD_LOG_ERR("No node for entityName=" + entityName + ", node name=" + nodeName);
        return nullptr;
    }

    Ogre::SceneNode* node = mSceneManager->getSceneNode(nodeName);
    return node;
}

const Ogre::Vector3& RenderManager::getMenuEntityPosition(Ogre::SceneNode* node)
{
    return node->getPosition();
}

void RenderManager::updateMenuEntityPosition(Ogre::SceneNode* node, const Ogre::Vector3& pos)
{
    node->setPosition(pos);
}

void RenderManager::orientMenuEntityPosition(Ogre::SceneNode* node, const Ogre::Vector3& direction)
{
    Ogre::Vector3 tempVector = node->getOrientation() * Ogre::Vector3::NEGATIVE_UNIT_Y;

    // Work around 180 degree quaternion rotation quirk
    if ((1.0f + tempVector.dotProduct(direction)) < 0.0001f)
    {
        node->roll(Ogre::Degree(180));
    }
    else
    {
        node->rotate(tempVector.getRotationTo(direction));
    }
}

Ogre::ParticleSystem* RenderManager::addEntityParticleEffectMenu(Ogre::SceneNode* node,
        const std::string& particleName, const std::string& particleScript)
{
    Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(particleName, particleScript);
    node->attachObject(particleSystem);
    return particleSystem;
}

void RenderManager::removeEntityParticleEffectMenu(Ogre::SceneNode* node,
        Ogre::ParticleSystem* particleSystem)
{
    node->detachObject(particleSystem);
    mSceneManager->destroyParticleSystem(particleSystem);
}

Ogre::ParticleSystem* RenderManager::addEntityParticleEffectBoneMenu(const std::string& entityName,
        const std::string& boneName, const std::string& particleName, const std::string& particleScript)
{
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("Cannot find entityName=" + entityName);
        return nullptr;
    }

    Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(particleName, particleScript);

    Ogre::Entity* ent = mSceneManager->getEntity(entityName);
    // The bone name comes from the menu scene: a model without it only loses the effect
    if((ent->getSkeleton() == nullptr) || !ent->getSkeleton()->hasBone(boneName))
    {
        OD_LOG_WRN("No bone=" + boneName + " for the particle effect of entity=" + entityName);
        mSceneManager->destroyParticleSystem(particleSystem);
        return nullptr;
    }
    ent->attachObjectToBone(boneName, particleSystem);

    return particleSystem;
}

void RenderManager::removeEntityParticleEffectBoneMenu(const std::string& entityName,
        Ogre::ParticleSystem* particleSystem)
{
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("Cannot find entityName=" + entityName);
        return;
    }

    Ogre::Entity* ent = mSceneManager->getEntity(entityName);
    ent->detachObjectFromBone(particleSystem);
    mSceneManager->destroyParticleSystem(particleSystem);
}

Ogre::Quaternion RenderManager::getNodeOrientation(Ogre::SceneNode* node)
{
    return node->getOrientation();
}

void RenderManager::setProgressiveNodeOrientation(Ogre::SceneNode* node, Ogre::Real progress,
        const Ogre::Quaternion& angleSrc, const Ogre::Quaternion& angleDest)
{
    node->setOrientation(Ogre::Quaternion::Slerp(progress, angleSrc, angleDest, true));
}

void RenderManager::setScaleMenuEntity(Ogre::SceneNode* node, const Ogre::Vector3& absSize)
{
    node->setScale(absSize);
}

const Ogre::Vector3& RenderManager::getMenuEntityScale(Ogre::SceneNode* node)
{
    return node->getScale();
}

//! \brief Advances the hand in real time and world poses in unpaused game time.
void RenderManager::updateRenderAnimations(Ogre::Real timeSinceLastFrame)
{
    updateCleaningBrooms();
    updateFollowingClipProps();
    updateHangingWeaponParts();
    for(const std::pair<Creature* const, std::vector<Ogre::MaterialPtr>>& corpse : mCreatureDecayMaterials)
    {
        Ogre::AnimationState* state = corpse.first->getAnimationState();
        if(state != nullptr)
        {
            const Ogre::Real progress = std::min(1.0f, state->getTimePosition() /
                std::max(1.0f, state->getLength()));
            Ogre::Entity* entity = mSceneManager->getEntity(corpse.first->getOgreNamePrefix() + corpse.first->getName());
            setCreatureDecayProgress(entity, progress);
        }
    }
    if(mHandAnimationState != nullptr)
    {
        const bool transition = mHandAnimationState->getAnimationName() == "PointTransition";
        mHandAnimationState->addTime(transition && mHandPose == "Idle" ? -timeSinceLastFrame : timeSinceLastFrame);
        if(mHandAnimationState->hasEnded() ||
           (transition && mHandPose == "Idle" && mHandAnimationState->getTimePosition() == 0))
        {
            Ogre::Entity* ent = mSceneManager->getEntity("keeperHandEnt");
            mHandAnimationState = setEntityAnimation(ent, mHandPose, true);
        }
        alignKeeperHandPointer(mSceneManager->getEntity("keeperHandEnt"), mHandAnimationState,
            mHandHammer, mHammerStrikePoint, mHandPickaxe);
        if(rrIsIdleHandAnimationPlaying())
            updateKeeperHandIdleProp(mSceneManager->getEntity("keeperHandEnt"), mHandAnimationState, mHandIdleProp);
    }

    // Ogre advances particle lifetimes separately from our pose timers, so both use the same world clock.
    const bool playing = (mGameMap != nullptr) && (mGameMap->getTurnNumber() > 0);
    const Ogre::Real particleSpeed = !playing ? 1.0f : (mGameMap->getGamePaused() ? 0.0f :
        static_cast<Ogre::Real>(mGameMap->getGameSpeedFactor()));
    for(const std::pair<const Ogre::String, Ogre::MovableObject*>& object :
        mSceneManager->getMovableObjects("ParticleSystem"))
        static_cast<Ogre::ParticleSystem*>(object.second)->setSpeedFactor(particleSpeed);

    if((mGameMap == nullptr) || mGameMap->getGamePaused() || (mGameMap->getTurnNumber() <= 0))
        return;

    timeSinceLastFrame *= static_cast<Ogre::Real>(mGameMap->getGameSpeedFactor());

    for(std::vector<RoomConstructionEffect>::iterator it = mRoomConstructionEffects.begin(); it != mRoomConstructionEffects.end();)
    {
        it->mRemainingTime -= timeSinceLastFrame;
        if(it->mRemainingTime > 0.0f)
        {
            ++it;
            continue;
        }

        destroyRoomConstructionEffect(*it);
        it = mRoomConstructionEffects.erase(it);
    }


    for(std::vector<ChickenFeatherEffect>::iterator it = mChickenFeatherEffects.begin(); it != mChickenFeatherEffects.end();)
    {
        it->mRemainingTime -= timeSinceLastFrame;
        if(it->mRemainingTime > 0.0f)
        {
            ++it;
            continue;
        }
        it->mNode->detachObject(it->mParticleSystem);
        mSceneManager->destroyParticleSystem(it->mParticleSystem);
        mSceneManager->destroySceneNode(it->mNode);
        it = mChickenFeatherEffects.erase(it);
    }

    updateChickenLooks(timeSinceLastFrame);

    for(std::set<Creature*>::iterator it = mSteppingCreatures.begin(); it != mSteppingCreatures.end();)
        updateCreatureStep(*it++);

    updateCreatureTurns(timeSinceLastFrame);
    updateCreatureDeathVariants(timeSinceLastFrame);
    updateCreatureSeatBlends(timeSinceLastFrame);

    std::vector<Creature*> finishedFeeding;
    std::vector<Creature*> finishedWaking;
    for(CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
    {
        if(sleeping.mWaking)
        {
            sleeping.mElapsed += timeSinceLastFrame;
            if(sleeping.mWakeFromAnimation != nullptr)
            {
                const Ogre::Real phase = std::min(sleeping.mElapsed / CREATURE_WAKE_BLEND_DURATION, 1.0f);
                const Ogre::Real weight = phase * phase * (3.0f - 2.0f * phase);
                sleeping.mWakeFromAnimation->setWeight(1.0f - weight);
                sleeping.mAnimation->setWeight(weight);
                if(phase >= 1.0f)
                {
                    sleeping.mWakeFromAnimation->setEnabled(false);
                    sleeping.mWakeFromAnimation = nullptr;
                }
            }
            const Ogre::Real progress = std::min(sleeping.mElapsed / CREATURE_SLEEP_TRANSITION_DURATION, 1.0f);
            const Ogre::Real blend = progress * progress * (3.0f - 2.0f * progress);
            sleeping.mAnimation->setTimePosition(sleeping.mReverseWake ?
                sleeping.mWakeStartTime * (1.0f - progress) : sleeping.mAnimation->getLength() * progress);
            sleeping.mNode->setPosition(sleeping.mRestPosition +
                (sleeping.mBasePosition - sleeping.mRestPosition) * blend);
            sleeping.mNode->setOrientation(Ogre::Quaternion::Slerp(blend,
                sleeping.mRestOrientation, sleeping.mBaseOrientation, true));
            sleeping.mNode->setScale(sleeping.mWakeScale + (sleeping.mBaseScale - sleeping.mWakeScale) * blend);
            if(progress >= 1.0f)
                finishedWaking.push_back(sleeping.mCreature);
            continue;
        }
        if(sleeping.mElapsed == 0.0f)
            fitCreatureToBed(sleeping);
        sleeping.mElapsed += timeSinceLastFrame;
        sleeping.mAnimation->addTime(timeSinceLastFrame);
        if(sleeping.mNativeEntry && sleeping.mAnimation->hasEnded())
        {
            sleeping.mAnimation = setEntityAnimation(sleeping.mEntity,
                EntityAnimation::sleep_anim, true);
            sleeping.mCreature->setAnimationState(sleeping.mAnimation);
            sleeping.mNativeEntry = false;
        }
        const Ogre::Real settled = std::min(sleeping.mElapsed / CREATURE_SLEEP_TRANSITION_DURATION, 1.0f);
        const Ogre::Real blend = settled * settled * (3.0f - 2.0f * settled);
        sleeping.mNode->setPosition(sleeping.mBasePosition +
            (sleeping.mRestPosition - sleeping.mBasePosition) * blend);
        sleeping.mNode->setOrientation(Ogre::Quaternion::Slerp(blend,
            sleeping.mBaseOrientation, sleeping.mRestOrientation, true));
        const Ogre::Real breath = SLEEP_BREATH_AMPLITUDE * Ogre::Math::Sin(
            sleeping.mElapsed * Ogre::Math::TWO_PI / SLEEP_BREATH_PERIOD) * settled;
        sleeping.mNode->setScale(sleeping.mBaseScale * Ogre::Vector3(
            1.0f + breath * SLEEP_BREATH_WIDTH_RATIO, 1.0f + breath * SLEEP_BREATH_WIDTH_RATIO, 1.0f + breath));
    }
    for(Creature* creature : finishedWaking)
    {
        cancelCreatureSleepAnimation(creature);
        rrSetObjectAnimationState(creature, EntityAnimation::idle_anim, true);
    }
    for(CreatureFeedingAnimation& feeding : mCreatureFeedingAnimations)
    {
        const ChickenMealSettings meal = getChickenMealSettings();
        feeding.mElapsed += timeSinceLastFrame;
        const Ogre::Real time = std::min(feeding.mElapsed, meal.mTotal);
        const Ogre::Real progress = time / meal.mTotal;
        const ChickenMealPhase phase = getChickenMealPhase(time, meal);
        const bool usesHands = !feeding.mReachBones.empty();
        feeding.mAnimation->setTimePosition(progress * feeding.mAnimation->getLength());
        // Without hands the whole body lunges at the chicken with each bite
        Ogre::Vector3 offset = Ogre::Vector3::ZERO;
        if(!usesHands)
        {
            const bool big = (feeding.mStyle == CreatureFeedingStyle::lunge) || (feeding.mStyle == CreatureFeedingStyle::heavy);
            offset.y = -(big ? meal.mLungeBig : meal.mLungeSmall) * phase.mDip * phase.mPresent;
        }
        feeding.mNode->setPosition(feeding.mBasePosition + feeding.mBaseOrientation * offset);
        feeding.mNode->setScale(feeding.mBaseScale);
        feeding.mEntity->_updateAnimation();
        const Ogre::Real height = feeding.mEntity->getBoundingBox().getSize().z;
        Ogre::Vector3 mouth = getCreatureFeedingMouth(feeding, height, 0.0f, !usesHands);

        if(feeding.mChickenNode != nullptr)
        {
            const Ogre::AxisAlignedBox& chickenBox = feeding.mChickenEntity->getBoundingBox();
            const Ogre::Vector3 chickenSize = chickenBox.getSize() * feeding.mChickenScale;
            const Ogre::Vector3 chickenCentre = chickenBox.getCenter();
            Ogre::Vector3 handPosition = Ogre::Vector3::ZERO;
            if(usesHands)
            {
                handPosition = updateCreatureFeedingReach(feeding, progress, phase.mReach, phase.mLift,
                    phase.mRelease, phase.mDip, meal.mBiteLean * phase.mDip * phase.mPresent);
            }
            mouth = getCreatureFeedingMouth(feeding, height, chickenSize.z, !usesHands);
            const Ogre::Vector3 ground = feeding.mChickenStart + feeding.mChickenScale * chickenCentre;
            Ogre::Quaternion held = Ogre::Quaternion::IDENTITY;
            Ogre::Vector3 centre = ground;
            if(usesHands)
            {
                // Held crosswise above the hands, belly to the creature, so that it is seen from above
                held = Ogre::Quaternion(Ogre::Degree(MEAL_HELD_ROLL_DEGREES), Ogre::Vector3::UNIT_Z) *
                    Ogre::Quaternion(Ogre::Degree(MEAL_HELD_TURN_DEGREES), Ogre::Vector3::UNIT_Y);
                if(time >= MEAL_REACH_GRAB_PART * meal.mGrab)
                    centre = handPosition + Ogre::Vector3(0, 0, meal.mHandDrop * height);
            }
            else
            {
                // Lengthwise in the jaws
                const Ogre::Vector3 hold = mouth +
                    Ogre::Vector3(0, -chickenSize.y * 0.5f * (MEAL_JAWS_HOLD_DROP - MEAL_JAWS_DIP_DROP * phase.mDip), 0);
                centre = ground + (hold - ground) * phase.mLift;
            }
            const Ogre::Real struggle = phase.mStruggle;
            const Ogre::Quaternion wiggle =
                Ogre::Quaternion(Ogre::Degree(meal.mStruggleYaw * struggle *
                    Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_STRUGGLE_YAW_SPEED * feeding.mElapsed)), Ogre::Vector3::UNIT_Z) *
                Ogre::Quaternion(Ogre::Degree(meal.mStruggleRoll * struggle *
                    Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_STRUGGLE_ROLL_SPEED * feeding.mElapsed + MEAL_STRUGGLE_ROLL_PHASE)), Ogre::Vector3::UNIT_Y);
            const Ogre::Vector3 jitter = Ogre::Vector3(
                MEAL_JITTER_X_AMPLITUDE * Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_JITTER_X_SPEED * feeding.mElapsed + MEAL_JITTER_X_PHASE),
                MEAL_JITTER_Y_AMPLITUDE * Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_JITTER_Y_SPEED * feeding.mElapsed),
                MEAL_JITTER_Z_AMPLITUDE * Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_JITTER_Z_SPEED * feeding.mElapsed + MEAL_JITTER_Z_PHASE)) * struggle;
            const Ogre::Real flap = MEAL_FLAP_AMPLITUDE * Ogre::Math::Sin(Ogre::Math::TWO_PI * MEAL_FLAP_SPEED * feeding.mElapsed) * struggle;
            const Ogre::Quaternion orientation = wiggle * Ogre::Quaternion::Slerp(
                chickenMealSmooth(phase.mLift), feeding.mChickenOrientation, held, true);
            const Ogre::Vector3 scale = feeding.mChickenScale * phase.mSize *
                Ogre::Vector3(1.0f + flap, 1.0f, 1.0f - MEAL_FLAP_SQUEEZE * flap);
            feeding.mChickenNode->setVisible(phase.mSize > MEAL_MIN_VISIBLE_SIZE);
            feeding.mChickenNode->setOrientation(orientation);
            feeding.mChickenNode->setScale(scale);
            feeding.mChickenNode->setPosition(centre + jitter - orientation * (scale * chickenCentre));
            if(feeding.mChickenEntity->hasAnimationState(EntityAnimation::idle_anim))
                feeding.mChickenEntity->getAnimationState(EntityAnimation::idle_anim)->addTime(timeSinceLastFrame * FEEDING_CHICKEN_IDLE_SPEED);
        }
        // The feathers only fly while the keeper can see the meal: the clip plays and both animals are shown
        if(feeding.mFeatherBursts < FEEDING_FEATHER_BURSTS && time >= meal.mFirstBite + MEAL_FEATHER_BITE_PART * meal.mBite +
            feeding.mFeatherBursts * (meal.mSecondBite - meal.mFirstBite) &&
            feeding.mAnimation != nullptr && feeding.mAnimation->getEnabled() && !feeding.mAnimation->hasEnded() &&
            feeding.mEntity->isVisible() && feeding.mChickenNode != nullptr &&
            feeding.mChickenNode->isInSceneGraph() && feeding.mChickenEntity != nullptr &&
            feeding.mChickenEntity->isVisible())
        {
            createChickenFeatherEffect(feeding.mNode->convertLocalToWorldPosition(mouth),
                feeding.mRoosterFeathers ? "ChickenFeathersRooster" : "ChickenFeathers");
            ++feeding.mFeatherBursts;
        }
        if(progress >= 1.0f)
            finishedFeeding.push_back(feeding.mCreature);
    }
    for(Creature* creature : finishedFeeding)
        creature->setAnimationState(EntityAnimation::idle_anim, true);

    for(std::vector<CreatureCombatImpactEffect>::iterator it = mCreatureCombatImpactEffects.begin();
        it != mCreatureCombatImpactEffects.end();)
    {
        it->mRemainingTime -= timeSinceLastFrame;
        if(it->mRemainingTime > 0.0f)
        {
            ++it;
            continue;
        }

        if(it->mNode != nullptr && it->mParticleSystem != nullptr)
            it->mNode->detachObject(it->mParticleSystem);
        if(it->mParticleSystem != nullptr)
            mSceneManager->destroyParticleSystem(it->mParticleSystem);
        if(it->mNode != nullptr)
            mSceneManager->destroySceneNode(it->mNode);
        it = mCreatureCombatImpactEffects.erase(it);
    }

    for(std::vector<CreatureCombatReaction>::iterator it = mCreatureCombatReactions.begin();
        it != mCreatureCombatReactions.end();)
    {
        it->mAnimation->addTime(timeSinceLastFrame);
        if(it->mAnimation->getEnabled() && !it->mAnimation->hasEnded())
        {
            ++it;
            continue;
        }

        it->mAnimation->setEnabled(false);
        it->mEntity->getSkeleton()->setBlendMode(it->mPreviousBlendMode);
        it = mCreatureCombatReactions.erase(it);
    }

    for(std::vector<CreatureDropAnimation>::iterator it = mCreatureDropAnimations.begin(); it != mCreatureDropAnimations.end();)
    {
        it->mElapsed += timeSinceLastFrame;
        const Ogre::Real progress = std::min(
            it->mElapsed / CREATURE_DROP_ANIMATION_DURATION, 1.0f);
        const Ogre::Real fallingProgress = progress * progress;
        Ogre::Vector3 position = it->mStart + (it->mEnd - it->mStart) * fallingProgress;
        if(it->mUseFallbackLie)
        {
            it->mNode->setOrientation(Ogre::Quaternion::Slerp(fallingProgress,
                it->mStartOrientation, it->mLieOrientation, true));
            position += (it->mLiePosition - it->mEnd) * fallingProgress;
        }
        it->mNode->setPosition(position);
        if(progress < 1.0f)
        {
            ++it;
            continue;
        }
        Creature* creature = it->mCreature;
        const bool lieOnGround = it->mLieOnGround;
        const bool useFallbackLie = it->mUseFallbackLie;
        Ogre::SceneNode* node = it->mNode;
        const Ogre::Quaternion standingOrientation = it->mStartOrientation;
        const Ogre::Real standingZ = it->mEnd.z;
        it = mCreatureDropAnimations.erase(it);
        if(lieOnGround)
        {
            if(useFallbackLie)
                mCreatureGroundPoses.push_back({creature, node,
                    standingOrientation, standingZ});
            setCreatureDropGroundAnimation(creature);
        }
    }

    for(std::vector<CreatureGetUpAnimation>::iterator it = mCreatureGetUpAnimations.begin(); it != mCreatureGetUpAnimations.end();)
    {
        it->mElapsed += timeSinceLastFrame;
        // CreatureGetUpSeconds (6 s) of game time; timeSinceLastFrame already includes the game speed
        const Ogre::Real getUpDuration = std::max(static_cast<Ogre::Real>(
            ConfigManager::getSingleton().getRoomConfigDouble("CreatureGetUpSeconds")), 0.01f);
        const Ogre::Real progress = std::min(it->mElapsed / getUpDuration, 1.0f);
        if(it->mUseFallback)
        {
            it->mNode->setOrientation(Ogre::Quaternion::Slerp(progress,
                it->mStartOrientation, it->mEndOrientation, true));
            it->mNode->setPosition(it->mStartPosition +
                (it->mEndPosition - it->mStartPosition) * progress);
        }
        else if(it->mAnimationState != nullptr)
        {
            it->mAnimationState->setTimePosition(
                it->mAnimationState->getLength() * (1.0f - progress));
        }

        if(progress < 1.0f)
        {
            ++it;
            continue;
        }

        it->mNode->setOrientation(it->mEndOrientation);
        it->mNode->setPosition(it->mEndPosition);
        Creature* creature = it->mCreature;
        it = mCreatureGetUpAnimations.erase(it);
        creature->setAnimationState(EntityAnimation::idle_anim, true);
    }
    updateTreasuryEffects(timeSinceLastFrame);
    updateTreasuryPours(timeSinceLastFrame);
    updateTreasuryDust(timeSinceLastFrame);
    updateTreasuryAmbient(timeSinceLastFrame);
    updateTreasuryPileSettles(timeSinceLastFrame);
    updateTreasuryGlow(timeSinceLastFrame);
    updateTreasuryLod(timeSinceLastFrame);
    updateTreasuryRebuild();
    mTreasuryBatch.update(timeSinceLastFrame);
    updateTreasuryBuriedObjects(timeSinceLastFrame);
    rrUpdateHeldCreature();
}

void RenderManager::rrCreateRoomConstructionEffect(const std::vector<Tile*>& tiles)
{
    for(Tile* tile : tiles)
    {
        if(tile == nullptr)
            continue;

        const std::string effectName = "RoomConstructionEffect_" +
            Helper::toString(++mRoomConstructionEffectNumber);
        const std::string nodeName = effectName + "_node";
        const std::string particleName = effectName + "_particle";
        Ogre::SceneNode* node = mRoomSceneNode->createChildSceneNode(nodeName,
            Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
                static_cast<Ogre::Real>(tile->getY()), ROOM_CONSTRUCTION_EFFECT_HEIGHT));
        Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(
            particleName, "RoomConstruction");
        particleSystem->setVisibilityFlags(CullingType::SHOW_ALL);
        node->attachObject(particleSystem);
        mRoomConstructionEffects.push_back(
            {nodeName, particleName, ROOM_CONSTRUCTION_EFFECT_DURATION});
    }
}

void RenderManager::rrCreateFreeParticleEffect(const std::string& effectName, const std::string& particleScript,
    const Ogre::Vector3& position, const Ogre::ColourValue* colour)
{
    const std::string nodeName = effectName + "_node";
    const std::string particleName = effectName + "_particle";
    if(mSceneManager->hasParticleSystem(particleName) || mSceneManager->hasSceneNode(nodeName))
    {
        OD_LOG_ERR("Free particle effect already exists: " + effectName);
        return;
    }

    Ogre::SceneNode* node = mSceneManager->getRootSceneNode()->createChildSceneNode(nodeName, position);
    Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(particleName, particleScript);
    particleSystem->setVisibilityFlags(CullingType::SHOW_ALL);
    if(colour != nullptr)
    {
        for(unsigned short i = 0; i < particleSystem->getNumEmitters(); ++i)
            particleSystem->getEmitter(i)->setColour(*colour);
    }
    node->attachObject(particleSystem);
}

void RenderManager::rrMoveFreeParticleEffect(const std::string& effectName, const Ogre::Vector3& position)
{
    const std::string nodeName = effectName + "_node";
    if(mSceneManager->hasSceneNode(nodeName))
        mSceneManager->getSceneNode(nodeName)->setPosition(position);
}

void RenderManager::rrDestroyFreeParticleEffect(const std::string& effectName)
{
    const std::string particleName = effectName + "_particle";
    const std::string nodeName = effectName + "_node";
    if(mSceneManager->hasParticleSystem(particleName))
    {
        Ogre::ParticleSystem* particleSystem = mSceneManager->getParticleSystem(particleName);
        Ogre::SceneNode* node = particleSystem->getParentSceneNode();
        if(node != nullptr)
            node->detachObject(particleSystem);
        mSceneManager->destroyParticleSystem(particleSystem);
    }
    if(mSceneManager->hasSceneNode(nodeName))
        mSceneManager->destroySceneNode(nodeName);
}

// Defeat sequence: the copy of the heart and its rubble. Everything is found by name, so nothing keeps a
// pointer that could outlive the scene objects.
namespace
{
const std::string DEFEAT_HEART_NODE = "DefeatHeart_node";
const std::string DEFEAT_HEART_ENTITY = "DefeatHeart_entity";
//! The destroyed heart has no health left, so it stood in its critical tier; the mesh includes the temple's pedestal
const std::string DEFEAT_HEART_MESH = "DungeonHeartObjectCritical.mesh";
const std::string DEFEAT_HEART_MATERIAL_PREFIX = "DefeatHeart_";
const std::string DEFEAT_SHARD_MESH = "DefeatHeartShard";
//! The bark of the heart's root pedestal, so that the rubble reads as pieces of it
const std::string DEFEAT_SHARD_MATERIAL = "Stacheln";
//! Red the heart glows in just before it bursts (above 1, so that it outshines the orange core)
const Ogre::ColourValue DEFEAT_HEART_HOT_COLOUR(1.6f, 0.1f, 0.02f);

std::string defeatRubbleEntityName(size_t index)
{
    return "DefeatRubble_" + std::to_string(index);
}

//! One flat-shaded triangle of the shard mesh, counter-clockwise seen from outside
void addDefeatShardTriangle(Ogre::ManualObject* object, const Ogre::Vector3& a, const Ogre::Vector3& b,
    const Ogre::Vector3& c)
{
    const Ogre::Vector3 normal = (b - a).crossProduct(c - a).normalisedCopy();
    const Ogre::Vector3 corners[3] = {a, b, c};
    // The texture covers a square of this side length, centred on the shard; its fibres run along the piece (x)
    const float textureSize = 0.6f;
    for(int i = 0; i < 3; ++i)
    {
        object->position(corners[i]);
        object->normal(normal);
        object->textureCoord(corners[i].y / textureSize + 0.5f, corners[i].x / textureSize + 0.5f);
    }
}

//! A point of the bark piece: column along the piece (0 .. columns), row across it (0 .. rows), on the outer
//! (upper) or the inner (lower) face. The piece is long along x, arched along its length, its edges curled up like
//! bark, with fibre ridges along the length; its outline is irregular and narrows to ragged ends.
Ogre::Vector3 defeatShardPoint(int column, int row, bool outer)
{
    const int columns = 8;
    const int rows = 6;
    const float halfLength = 0.34f;
    const float halfThickness = 0.02f;
    const float along = -1.0f + 2.0f * static_cast<float>(column) / static_cast<float>(columns);
    const float across = -1.0f + 2.0f * static_cast<float>(row) / static_cast<float>(rows);
    // ragged ends: the end columns reach a little more or less far on each row
    const float ragged = (column == 0 || column == columns) ? 0.93f + 0.07f * Ogre::Math::Sin(static_cast<float>(row) * 2.3f) : 1.0f;
    const float x = halfLength * along * ragged;
    const float halfWidth = (0.03f + 0.10f * (1.0f - along * along)) * (1.0f + 0.15f * Ogre::Math::Sin(along * 7.0f + 1.0f));
    const float y = halfWidth * across;
    // arched along the length, curled up at the edges, with fibre ridges along the length
    const float arch = 0.05f * (1.0f - along * along);
    const float curl = 0.035f * across * across;
    const float fibre = outer ? 0.006f * Ogre::Math::Sin(static_cast<float>(row) * 2.9f + along * 1.5f) : 0.0f;
    const float z = arch + curl + fibre + (outer ? halfThickness : -halfThickness);
    return Ogre::Vector3(x, y, z);
}

//! An elongated, curved piece of root bark about 0.68 long, up to 0.29 wide and 0.04 thick (reaching at most 0.341
//! from its centre), so the rubble of the heart breaks off as pieces of its root pedestal
void createDefeatShardMesh(Ogre::SceneManager* sceneManager)
{
    const int columns = 8;
    const int rows = 6;
    Ogre::ManualObject* object = sceneManager->createManualObject();
    object->begin(DEFEAT_SHARD_MATERIAL, Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
    for(int column = 0; column < columns; ++column)
    {
        for(int row = 0; row < rows; ++row)
        {
            // outer face (seen from above) and inner face (seen from below)
            const Ogre::Vector3 a = defeatShardPoint(column, row, true);
            const Ogre::Vector3 b = defeatShardPoint(column + 1, row, true);
            const Ogre::Vector3 c = defeatShardPoint(column + 1, row + 1, true);
            const Ogre::Vector3 d = defeatShardPoint(column, row + 1, true);
            addDefeatShardTriangle(object, a, b, c);
            addDefeatShardTriangle(object, a, c, d);
            const Ogre::Vector3 e = defeatShardPoint(column, row, false);
            const Ogre::Vector3 f = defeatShardPoint(column + 1, row, false);
            const Ogre::Vector3 g = defeatShardPoint(column + 1, row + 1, false);
            const Ogre::Vector3 h = defeatShardPoint(column, row + 1, false);
            addDefeatShardTriangle(object, e, g, f);
            addDefeatShardTriangle(object, e, h, g);
        }
    }
    // the broken edges: along both long sides and across both ends
    for(int column = 0; column < columns; ++column)
    {
        const int sides[2] = {0, rows};
        for(int s = 0; s < 2; ++s)
        {
            const int row = sides[s];
            const Ogre::Vector3 a = defeatShardPoint(column, row, true);
            const Ogre::Vector3 b = defeatShardPoint(column + 1, row, true);
            const Ogre::Vector3 c = defeatShardPoint(column + 1, row, false);
            const Ogre::Vector3 d = defeatShardPoint(column, row, false);
            if(row == 0)
            {
                addDefeatShardTriangle(object, a, d, c);
                addDefeatShardTriangle(object, a, c, b);
            }
            else
            {
                addDefeatShardTriangle(object, a, b, c);
                addDefeatShardTriangle(object, a, c, d);
            }
        }
    }
    for(int row = 0; row < rows; ++row)
    {
        const int ends[2] = {0, columns};
        for(int s = 0; s < 2; ++s)
        {
            const int column = ends[s];
            const Ogre::Vector3 a = defeatShardPoint(column, row, true);
            const Ogre::Vector3 b = defeatShardPoint(column, row + 1, true);
            const Ogre::Vector3 c = defeatShardPoint(column, row + 1, false);
            const Ogre::Vector3 d = defeatShardPoint(column, row, false);
            if(column == 0)
            {
                addDefeatShardTriangle(object, a, b, c);
                addDefeatShardTriangle(object, a, c, d);
            }
            else
            {
                addDefeatShardTriangle(object, a, d, c);
                addDefeatShardTriangle(object, a, c, b);
            }
        }
    }
    object->end();
    object->convertToMesh(DEFEAT_SHARD_MESH, "Graphics");
    sceneManager->destroyManualObject(object);
}
}

void RenderManager::rrCreateDefeatHeart(const Ogre::Vector3& position)
{
    if(mSceneManager->hasSceneNode(DEFEAT_HEART_NODE) || mSceneManager->hasEntity(DEFEAT_HEART_ENTITY))
    {
        OD_LOG_ERR("Defeat heart already exists");
        return;
    }
    Ogre::SceneNode* node = mSceneManager->getRootSceneNode()->createChildSceneNode(DEFEAT_HEART_NODE, position);
    Ogre::Entity* entity = mSceneManager->createEntity(DEFEAT_HEART_ENTITY, DEFEAT_HEART_MESH);
    for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
    {
        Ogre::SubEntity* part = entity->getSubEntity(sub);
        const Ogre::MaterialPtr& material = part->getMaterial();
        const std::string cloneName = DEFEAT_HEART_MATERIAL_PREFIX + material->getName();
        removeIfExists<Ogre::MaterialManager>(cloneName, material->getGroup());
        part->setMaterial(material->clone(cloneName));
    }
    node->attachObject(entity);
}

void RenderManager::rrUpdateDefeatHeart(const Ogre::Vector3& position, Ogre::Real scale, Ogre::Real glow)
{
    if(!mSceneManager->hasSceneNode(DEFEAT_HEART_NODE) || !mSceneManager->hasEntity(DEFEAT_HEART_ENTITY))
        return;
    Ogre::SceneNode* node = mSceneManager->getSceneNode(DEFEAT_HEART_NODE);
    node->setPosition(position);
    node->setScale(scale, scale, scale);
    Ogre::Entity* entity = mSceneManager->getEntity(DEFEAT_HEART_ENTITY);
    for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
    {
        const Ogre::MaterialPtr& material = entity->getSubEntity(sub)->getMaterial();
        Ogre::MaterialPtr original = Ogre::MaterialManager::getSingleton().getByName(
            material->getName().substr(DEFEAT_HEART_MATERIAL_PREFIX.size()));
        if(!original || original->getNumTechniques() == 0 || original->getTechnique(0)->getNumPasses() == 0)
            continue;
        const Ogre::ColourValue base = original->getTechnique(0)->getPass(0)->getSelfIllumination();
        const Ogre::ColourValue colour = base * (1.0f - glow) + DEFEAT_HEART_HOT_COLOUR * glow;
        // Every technique: the shader generator renders the heart with a technique of its own
        for(unsigned short technique = 0; technique < material->getNumTechniques(); ++technique)
        {
            for(unsigned short pass = 0; pass < material->getTechnique(technique)->getNumPasses(); ++pass)
                material->getTechnique(technique)->getPass(pass)->setSelfIllumination(colour);
        }
    }
}

void RenderManager::rrDestroyDefeatHeart()
{
    std::vector<Ogre::MaterialPtr> clones;
    if(mSceneManager->hasEntity(DEFEAT_HEART_ENTITY))
    {
        Ogre::Entity* entity = mSceneManager->getEntity(DEFEAT_HEART_ENTITY);
        for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
            clones.push_back(entity->getSubEntity(sub)->getMaterial());
        Ogre::SceneNode* node = entity->getParentSceneNode();
        if(node != nullptr)
            node->detachObject(entity);
        mSceneManager->destroyEntity(entity);
    }
    if(mSceneManager->hasSceneNode(DEFEAT_HEART_NODE))
        mSceneManager->destroySceneNode(DEFEAT_HEART_NODE);
    for(size_t i = 0; i < clones.size(); ++i)
    {
        if(clones[i]->getName().compare(0, DEFEAT_HEART_MATERIAL_PREFIX.size(), DEFEAT_HEART_MATERIAL_PREFIX) == 0)
            Ogre::MaterialManager::getSingleton().remove(clones[i]);
    }
}

void RenderManager::rrCreateDefeatRubble(size_t count)
{
    if(!Ogre::MeshManager::getSingleton().resourceExists(DEFEAT_SHARD_MESH, "Graphics"))
        createDefeatShardMesh(mSceneManager);
    for(size_t index = 0; index < count; ++index)
    {
        const std::string name = defeatRubbleEntityName(index);
        if(mSceneManager->hasSceneNode(name + "_node") || mSceneManager->hasEntity(name))
        {
            OD_LOG_ERR("Defeat rubble already exists: " + name);
            continue;
        }
        Ogre::SceneNode* node = mSceneManager->getRootSceneNode()->createChildSceneNode(name + "_node");
        Ogre::Entity* entity = mSceneManager->createEntity(name, DEFEAT_SHARD_MESH);
        node->attachObject(entity);
    }
}

void RenderManager::rrMoveDefeatRubblePiece(size_t index, const Ogre::Vector3& position,
    const Ogre::Vector3& rotation, const Ogre::Vector3& scale)
{
    const std::string nodeName = defeatRubbleEntityName(index) + "_node";
    if(!mSceneManager->hasSceneNode(nodeName))
        return;
    Ogre::SceneNode* node = mSceneManager->getSceneNode(nodeName);
    node->setPosition(position);
    node->resetOrientation();
    node->roll(Ogre::Degree(rotation.z));
    node->pitch(Ogre::Degree(rotation.x));
    node->yaw(Ogre::Degree(rotation.y));
    node->setScale(scale);
}

void RenderManager::rrDestroyDefeatRubble()
{
    // The pieces are numbered from 0 without gaps
    for(size_t index = 0; ; ++index)
    {
        const std::string name = defeatRubbleEntityName(index);
        const bool hasEntity = mSceneManager->hasEntity(name);
        const bool hasNode = mSceneManager->hasSceneNode(name + "_node");
        if(!hasEntity && !hasNode)
            break;
        if(hasEntity)
        {
            Ogre::Entity* entity = mSceneManager->getEntity(name);
            Ogre::SceneNode* node = entity->getParentSceneNode();
            if(node != nullptr)
                node->detachObject(entity);
            mSceneManager->destroyEntity(entity);
        }
        if(hasNode)
            mSceneManager->destroySceneNode(name + "_node");
    }
    removeIfExists<Ogre::MeshManager>(DEFEAT_SHARD_MESH, "Graphics");
}

void RenderManager::clearRoomConstructionEffects()
{
    for(const RoomConstructionEffect& effect : mRoomConstructionEffects)
        destroyRoomConstructionEffect(effect);
    mRoomConstructionEffects.clear();
}

void RenderManager::destroyRoomConstructionEffect(const RoomConstructionEffect& effect)
{
    if(mSceneManager->hasParticleSystem(effect.mParticleName))
    {
        Ogre::ParticleSystem* particleSystem = mSceneManager->getParticleSystem(effect.mParticleName);
        Ogre::SceneNode* node = particleSystem->getParentSceneNode();
        if(node != nullptr)
            node->detachObject(particleSystem);
        mSceneManager->destroyParticleSystem(particleSystem);
    }
    if(mSceneManager->hasSceneNode(effect.mNodeName))
        mSceneManager->destroySceneNode(effect.mNodeName);
}

Ogre::TexturePtr RenderManager::createPerlinTexture()
{
    Ogre::SceneManager* mSceneManagerPerlin = Ogre::Root::getSingletonPtr()->createSceneManager("OctreeSceneManager", "perlinSceneManager");
    Ogre::TexturePtr perlinTexture = Ogre::TextureManager::getSingleton().createManual(
        "PerlinNoiseTexture",
        Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
        Ogre::TEX_TYPE_2D,
        PERLIN_NOISE_TEXTURE_SIZE, PERLIN_NOISE_TEXTURE_SIZE,
        0,
        Ogre::PF_R8G8B8A8,
        Ogre::TU_RENDERTARGET
        );
    Ogre::RenderTexture* renderTexture;
    // Attach a camera and viewport to render the texture
    renderTexture = perlinTexture->getBuffer()->getRenderTarget();
    Ogre::Camera* camera = mSceneManagerPerlin->createCamera("PerlinNoiseCam");
    camera->setProjectionType(Ogre::PT_ORTHOGRAPHIC);
    camera->setOrthoWindow(PERLIN_NOISE_TEXTURE_SIZE, PERLIN_NOISE_TEXTURE_SIZE);
    Ogre::SceneNode* cameraNode = mSceneManagerPerlin->getRootSceneNode()->createChildSceneNode();
    cameraNode->attachObject(camera);
    cameraNode->setPosition(0,0,1000);
    cameraNode->lookAt(Ogre::Vector3(0,0,0), Ogre::Node::TS_WORLD);    
        
    Ogre::Viewport* viewport = renderTexture->addViewport(camera);
    // viewport->setDimensions(0, 0, 1, 1);
    viewport->setClearEveryFrame(true);
    viewport->setBackgroundColour(Ogre::ColourValue::Black);
    viewport->setOverlaysEnabled(false);
        
    // Create a quad
    Ogre::Plane plane(Ogre::Vector3::UNIT_Z, 0);
    Ogre::MeshManager::getSingleton().createPlane(
        "Plane", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
        plane, PERLIN_NOISE_TEXTURE_SIZE, PERLIN_NOISE_TEXTURE_SIZE, 1, 1, true, 1, 1, 1, Ogre::Vector3::UNIT_Y);

    Ogre::Entity* quadEntity = mSceneManagerPerlin->createEntity("Plane");
            
    quadEntity->setMaterialName("CloudGenerate", "Graphics");
    Ogre::SceneNode* quadNode = mSceneManagerPerlin->getRootSceneNode()->createChildSceneNode();
    quadNode->attachObject(quadEntity);

    // quadNode->setPosition(-2048, -2048, -1000);

    mSceneManagerPerlin->setAmbientLight(Ogre::ColourValue(.5, .5, .5));
    //renderWindow->update();
    renderTexture->update();
    //renderWindow->writeContentsToFile("myRenderWindow.png");
    Ogre::TexturePtr perlinFog = copyTexture(perlinTexture);
    //saveTexture(perlinFog,"myPerlinTexture.png");
    Ogre::TexturePtr alphaPerlinFog = createAlphaChannelForTexture(perlinFog);
    //saveTexture(alphaPerlinFog, "myAlphaPerlinTexture.png");

    renderTexture->removeAllViewports();

    // Clean up resources before exiting the function
    quadNode->detachAllObjects();  // Detach the entity from the node
    mSceneManagerPerlin->destroySceneNode(quadNode);  // Destroy the scene node
    mSceneManagerPerlin->destroyEntity(quadEntity);  // Destroy the entity
    mSceneManagerPerlin->destroyCamera(camera);  // Destroy the camera

    // Clean up manually created resources
    Ogre::MeshManager::getSingleton().remove("Plane");
    Ogre::Root::getSingletonPtr()->destroyRenderTarget(renderTexture);    
    Ogre::Root::getSingletonPtr()->destroySceneManager(mSceneManagerPerlin);

    return alphaPerlinFog;
}
void RenderManager::cleanUp()
{




}

Ogre::TexturePtr RenderManager::copyTexture(Ogre::TexturePtr oldTexture)
{
    Ogre::TexturePtr newTexture = Ogre::TextureManager::getSingleton().createManual(
        "freshPerlinTexture",
        Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
        Ogre::TEX_TYPE_2D,
        PERLIN_NOISE_TEXTURE_SIZE, PERLIN_NOISE_TEXTURE_SIZE,
        0,
        Ogre::PF_R8G8B8A8,
        Ogre::TU_DYNAMIC
        );

// Lock the source texture for reading
    Ogre::HardwarePixelBufferSharedPtr srcBuffer = oldTexture->getBuffer();
    srcBuffer->lock(Ogre::HardwareBuffer::HBL_READ_ONLY);
    const Ogre::PixelBox& srcPixelBox = srcBuffer->getCurrentLock();

// Lock the destination texture for writing
    Ogre::HardwarePixelBufferSharedPtr destBuffer = newTexture->getBuffer();
    destBuffer->lock(Ogre::HardwareBuffer::HBL_DISCARD);
    const Ogre::PixelBox& destPixelBox = destBuffer->getCurrentLock();

// Copy the pixel data from the source to the destination
    Ogre::PixelUtil::bulkPixelConversion(srcPixelBox, destPixelBox);

// Unlock the buffers
    srcBuffer->unlock();
    destBuffer->unlock(); 

    return newTexture;

}



Ogre::TexturePtr RenderManager::createAlphaChannelForTexture(Ogre::TexturePtr m_texture)
{

    if (m_texture.isNull())
    {
        // Handle the case where the texture is not found
        Ogre::LogManager::getSingleton().logMessage("Texture not found: ");
        return m_texture;
    }

    Ogre::HardwarePixelBufferSharedPtr tmpHardwarePixelBuffer = m_texture->getBuffer(0, 0);
    tmpHardwarePixelBuffer->lock(Ogre::HardwareBuffer::HBL_DISCARD);
    const Ogre::PixelBox &tmpPixelBox = tmpHardwarePixelBuffer->getCurrentLock();
    unsigned char* tmpData = static_cast<unsigned char*>(tmpPixelBox.data);
    size_t tmpHeight = tmpPixelBox.getHeight();
    size_t tmpWidth = tmpPixelBox.getWidth();
    size_t tmpDataIndex = 0;
    size_t tmpDataIndexStep = Ogre::PixelUtil::getNumElemBytes(tmpPixelBox.format);
    Ogre::uint8 rr, gg, bb, aa;
    for (size_t y = 0; y < tmpHeight; ++y)
    {
        for (size_t x = 0; x < tmpWidth; ++x)
        {
            // Set the new pixel data
            Ogre::PixelUtil::unpackColour(&rr, &gg , &bb, &aa, tmpPixelBox.format, tmpData + tmpDataIndex);
            Ogre::PixelUtil::packColour(rr, gg, bb, bb/3, tmpPixelBox.format, tmpData + tmpDataIndex);
            tmpDataIndex += tmpDataIndexStep;
        }
    }
    tmpHardwarePixelBuffer->unlock();
    
    return m_texture;
}

void RenderManager::setupFogMaterial(Ogre::TexturePtr myTexture)
{
    // Bind the PerlinNoiseTexture to the CloudMaterial programmatically
    Ogre::MaterialPtr fogMaterial = Ogre::MaterialManager::getSingleton().getByName("Fog");
    if (!fogMaterial.isNull())
    {
        Ogre::Pass* pass = fogMaterial->getTechnique(0)->getPass(0);
        Ogre::TextureUnitState* texState = pass->getTextureUnitState(0);

        if (texState != nullptr && !myTexture.isNull())
        {
            texState->setTexture(myTexture);
        }
        else
        {
            OD_LOG_ERR( "Error: TextureUnitState or myTexture is null.");
            return;
        }
    }
    else
    {
        OD_LOG_ERR ( "Error: Cloud material 'Fog' is null.");
    }

}




void RenderManager::rrRefreshRoomLight(const Tile& tile, bool removing)
{
    // Share a light across a small patch, rather than allocating one per tile.
    const int patchSize = 3;
    // Light range in tiles and its constant, linear and quadratic falloff terms.
    const Ogre::Real lightRange = 6.0f;
    const Ogre::Real lightConstantFalloff = 1.0f;
    const Ogre::Real lightLinearFalloff = 0.09f;
    const Ogre::Real lightQuadraticFalloff = 0.032f;
    // Height above the floor at which the patch light hangs, its warm colour and its brightness
    // for a completely filled patch.
    const Ogre::Real lightHeight = 3.0f;
    const Ogre::ColourValue lightColour(0.9f, 0.8f, 0.6f);
    const Ogre::Real lightFullIntensity = 0.55f;
    const int originX = tile.getX() / patchSize * patchSize;
    const int originY = tile.getY() / patchSize * patchSize;
    const std::string name = "RoomLight_" + Helper::toString(originX) + "_" + Helper::toString(originY);
    Ogre::Vector3 position = Ogre::Vector3::ZERO;
    int count = 0;
    for(int x = originX; x < originX + patchSize; ++x)
    {
        for(int y = originY; y < originY + patchSize; ++y)
        {
            Tile* candidate = tile.getGameMap()->getTile(x, y);
            if(candidate == nullptr || (removing && candidate == &tile) ||
               candidate->getEntityNode() == nullptr || !candidate->getLocalPlayerHasVision())
                continue;
            TileVisual visual = candidate->getTileVisual();
            // The mana well ground is appended after the room visuals but is not a room
            if(visual < TileVisual::dungeonTempleRoom || visual >= TileVisual::countTileVisual ||
               visual == TileVisual::manaWellGround)
                continue;
            position += Ogre::Vector3(static_cast<Ogre::Real>(x), static_cast<Ogre::Real>(y), 0.0f);
            ++count;
        }
    }

    if(count == 0)
    {
        if(mSceneManager->hasLight(name))
        {
            Ogre::Light* light = mSceneManager->getLight(name);
            Ogre::SceneNode* node = light->getParentSceneNode();
            node->detachObject(light);
            mSceneManager->destroyLight(light);
            mSceneManager->destroySceneNode(node);
        }
        return;
    }

    Ogre::Light* light;
    if(mSceneManager->hasLight(name))
        light = mSceneManager->getLight(name);
    else
    {
        light = mSceneManager->createLight(name);
        light->setType(Ogre::Light::LT_POINT);
        light->setCastShadows(false);
        // A local room fill complements the existing cursor and authored lights.
        light->setAttenuation(lightRange, lightConstantFalloff, lightLinearFalloff, lightQuadraticFalloff);
        light->setSpecularColour(Ogre::ColourValue::Black);
        light->setLightMask(ROOM_LIGHT_MASK);
        Ogre::SceneNode* node = mLightSceneNode->createChildSceneNode(name + "_node");
        node->attachObject(light);
    }
    position /= static_cast<Ogre::Real>(count);
    position.z = lightHeight;
    light->getParentSceneNode()->setPosition(position);
    const Ogre::Real density = static_cast<Ogre::Real>(count) / (patchSize * patchSize);
    light->setDiffuseColour(lightColour * (lightFullIntensity * density));
}

//! \brief Places a fog surface or cloud instance on its tile. The instance is attached to the tile's own scene
//! node, which already sits at the tile coordinates, and an instanced entity position is an offset from that
//! node; any tile position here would be added a second time and move the fog onto other tiles.
//! \param instance The fog instance attached to the tile's scene node.
static void rrPlaceFogInstance(Ogre::InstancedEntity* instance)
{
    instance->setPosition(Ogre::Vector3::ZERO);
}

//! \brief Creates or updates discovered terrain or matching neutral earth, its delayed cloud,
//! the dig mark of the local player and look-neutral earth submission batches.
void RenderManager::rrRefreshTile(Tile& tile, GameMap& draggableTileContainer, const Player& localPlayer, NodeType nt)
{
    if (tile.getEntityNode() == nullptr)
        return;

    if(nt == NodeType::MTILES_NODE)
        rrRefreshRoomLight(tile);

    std::string tileName = tile.getOgreNamePrefix() + tile.getName();
    std::string meshName;

    // We only mark vision on ground tiles (except lava and water)
    bool vision = true;

    vision = tile.getLocalPlayerHasVision();


    
    // switch(tile.getTileVisual())
    // {
    //     case TileVisual::claimedGround:
    //     case TileVisual::dirtGround:
    //     case TileVisual::goldGround:
    //     case TileVisual::rockGround:
    //         vision = tile.getLocalPlayerHasVision();
    //         break;
    //     default:
    //         break;
    // }
    bool isMarked = tile.getMarkedForDigging(&localPlayer);
    
    const TileSetValue& tileSetValue = draggableTileContainer.getMeshForTile(&tile);

    // We compute the mesh
    meshName = tileSetValue.getMeshName();
    Ogre::Entity* tileMeshEnt = nullptr;
    const std::string tileMeshName = tileName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_tileMesh";
    mTerrainDrawBatch.remove(tileMeshName);
    if(mSceneManager->hasEntity(tileMeshName))
    {
        tileMeshEnt = mSceneManager->getEntity(tileMeshName);
        if(tileMeshEnt->getMesh()->getName().compare(meshName) != 0)
        {
            // Unlink and delete the old mesh
            mSceneManager->getSceneNode(tileMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node")->detachObject(tileMeshEnt);
            mSceneManager->destroyEntity(tileMeshEnt);
            tileMeshEnt = nullptr;
        }
    }

    Ogre::SceneNode* tileMeshNode = nullptr;
    std::string tileMeshNodeName = tileMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node";
    if(mSceneManager->hasSceneNode(tileMeshNodeName))
        tileMeshNode = mSceneManager->getSceneNode(tileMeshNodeName);


    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName,"Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName,"Graphics");
    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName,"Graphics");
    unsigned short src;
    if (!meshPtr->suggestTangentVectorBuildParams(src))
    {
        meshPtr->buildTangentVectors(src);
    } 


    if((tileMeshEnt == nullptr) && !meshName.empty() )
    {



        if(tileMeshNode == nullptr)
            tileMeshNode = tile.getEntityNode()->createChildSceneNode(tileMeshNodeName);

        
        // Both discovered terrain and neutral unexplored earth use the exact same mesh and material path.
        tileMeshEnt = mSceneManager->createEntity(tileMeshName, meshPtr);
        tileMeshNode->attachObject(tileMeshEnt);
        tile.setHasFogOfWar(false);
    }

    // Only previously discovered enemy territory receives the delayed fog cloud.
    if(tile.getEverVisible() && tileMeshNode != nullptr)
    {
        if(tile.getEnemyTerritoryFog() && tile.getFogOfWarCloud() == nullptr)
        {
            tile.setFogOfWarCloud(mInstanceManagerCloud->createInstancedEntity("Fog"));
            tileMeshNode->attachObject(tile.getFogOfWarCloud());
            rrPlaceFogInstance(tile.getFogOfWarCloud());
        }
        else if(!tile.getEnemyTerritoryFog() && tile.getFogOfWarCloud() != nullptr)
        {
            tileMeshNode->detachObject(tile.getFogOfWarCloud());
            mSceneManager->destroyInstancedEntity(tile.getFogOfWarCloud());
            tile.setFogOfWarCloud(nullptr);
        }
    }

    if(tile.getFogOfWarCloud() != nullptr)
        tile.getFogOfWarCloud()->setVisible(!isMarked);

    // We rescale and set the orientation that may have changed
    if(tileMeshNode != nullptr)
    {
        tileMeshNode->resetOrientation();

        // We rotate depending on the tileset
        Ogre::Quaternion q;
        if(tileSetValue.getRotationX() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(tileSetValue.getRotationX()), Ogre::Vector3::UNIT_X);

        if(tileSetValue.getRotationY() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(tileSetValue.getRotationY()), Ogre::Vector3::UNIT_Y);

        if(tileSetValue.getRotationZ() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(tileSetValue.getRotationZ()), Ogre::Vector3::UNIT_Z);

        if(q != Ogre::Quaternion::IDENTITY)
            tileMeshNode->rotate(q);
    }

    if(tileMeshEnt != nullptr)
    {
        tileMeshEnt->setCastShadows(false);
        if(tile.getTileVisual() == TileVisual::claimedGround)
            tileMeshEnt->setLightMask(~ROOM_LIGHT_MASK);
        else
            tileMeshEnt->setLightMask(ALL_LIGHTS_MASK);
        // We replace the material if required by the tileset
        if(!tileSetValue.getMaterialName().empty() )
            tileMeshEnt->setMaterialName(tileSetValue.getMaterialName());


        // A gold wall shows the material of its density (Gold, Gold50 or Gold150). The tiles of the editor drag container
        // use the lifted clone (dirty hack to make the hovering gold tile be height agnostic, please look Gold.material file)
        if(tileSetValue.getMaterialName() == GOLD_WALL_MATERIAL)
            tileMeshEnt->setMaterialName(goldWallMaterialName(tile.getGoldDensity(), nt == NodeType::MDTC_NODE));
        Seat* seatColor = nullptr;
        if(tile.getEverVisible() && tile.shouldColorTileMesh())
            seatColor = tile.getSeat();

        colourizeEntity(tileMeshEnt, seatColor, isMarked, vision);
    }

    if (tile.getTileVisual() == TileVisual::waterGround || tile.getTileVisual() == TileVisual::lavaGround){
        if(tile.getHasBridge())
        {
            // We display the custom mesh if there is one
            const std::string bridgeMeshName = tileName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_bridgeMesh";
            meshName = tile.getMeshName();
            Ogre::Entity* customMeshEnt = nullptr;
            if(mSceneManager->hasEntity(bridgeMeshName))
            {
                customMeshEnt = mSceneManager->getEntity(bridgeMeshName);
            }
            
            if(customMeshEnt == nullptr)
            {
                // If the node does not exist, we create it

                if(!Ogre::MeshManager::getSingleton().resourceExists(meshName,"Graphics"))
                    Ogre::MeshManager::getSingleton().load(meshName,"Graphics");
    
                
                Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName,"Graphics");
                unsigned short src;
    
                if (!meshPtr->suggestTangentVectorBuildParams(src))
                {
                    meshPtr->buildTangentVectors(src);
                }               
                std::string customMeshNodeName = bridgeMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node";
                Ogre::SceneNode* customMeshNode;
                if(!mSceneManager->hasSceneNode(customMeshNodeName))
                    customMeshNode = tile.getEntityNode()->createChildSceneNode(customMeshNodeName);
                else
                    customMeshNode = mSceneManager->getSceneNode(customMeshNodeName);

                customMeshEnt = mSceneManager->createEntity(bridgeMeshName, meshPtr);

                customMeshNode->attachObject(customMeshEnt);
                customMeshNode->resetOrientation();


            }
            if(customMeshEnt != nullptr)
            {
                Seat* seatColor = nullptr;
                if(tile.shouldColorCustomMesh())
                    seatColor = tile.getSeat();

                colourizeEntity(customMeshEnt, seatColor, isMarked, vision);
            }

            tile.getEntityNode()->setPosition(static_cast<Ogre::Real>(tile.getX()), static_cast<Ogre::Real>(tile.getY()),static_cast<Ogre::Real>(tile.getZ()) );        

        }
        else
        {
            // We display the custom mesh if there is one
            const std::string bridgeMeshName = tileName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_bridgeMesh";
            meshName = tile.getMeshName();
            Ogre::Entity* customMeshEnt = nullptr;
            if(mSceneManager->hasEntity(bridgeMeshName))
            {
                customMeshEnt = mSceneManager->getEntity(bridgeMeshName);

                // Unlink and delete the old mesh
                mSceneManager->getSceneNode(bridgeMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node")->detachObject(customMeshEnt);
                mSceneManager->destroyEntity(customMeshEnt);
                
            }
        }
        
    }
    


    
    if(nt == NodeType::MTILES_NODE && tileMeshEnt != nullptr)
        mTerrainDrawBatch.add(mSceneManager, tileMeshEnt);
}

void RenderManager::rrCreateTile(Tile& tile, GameMap& dtc, const Player& localPlayer, NodeType nt)
{
    std::string tileName = tile.getOgreNamePrefix() + tile.getName();
    Ogre::SceneNode* node ;   
    if(nt == NodeType::MTILES_NODE)
        node = mTileSceneNode->createChildSceneNode(tileName + "_node");
    else // if(nt == NodeType::MDTC_NODE)
        node = mDraggableSceneNode->createChildSceneNode(tileName + "_dtc_node");
    tile.setParentSceneNode(node->getParentSceneNode());
    tile.setEntityNode(node);

    node->setPosition(static_cast<Ogre::Real>(tile.getX()), static_cast<Ogre::Real>(tile.getY()),static_cast<Ogre::Real>(tile.getZ()) );

    rrRefreshTile(tile, dtc, localPlayer,nt);
}

//! Removes terrain batch membership before releasing the tile's original query entity.
void RenderManager::rrDestroyTile(Tile& tile, NodeType nt)
{
    if (tile.getEntityNode() == nullptr)
        return;

    if(nt == NodeType::MTILES_NODE)
        rrRefreshRoomLight(tile, true);

    std::string tileName = tile.getOgreNamePrefix() + tile.getName();
    std::string selectorName = tileName + "_selection_indicator";
    if(mSceneManager->hasEntity(selectorName))
    {
        Ogre::SceneNode* selectorNode = mSceneManager->getSceneNode(selectorName + "Node");
        Ogre::Entity* selectorEnt = mSceneManager->getEntity(selectorName);
        tile.getEntityNode()->removeChild(selectorNode);
        selectorNode->detachObject(selectorEnt);
        mSceneManager->destroySceneNode(selectorNode);
        mSceneManager->destroyEntity(selectorEnt);
    }

    const std::string tileMeshName = tileName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_tileMesh";
    mTerrainDrawBatch.remove(tileMeshName);
    if(mSceneManager->hasSceneNode(tileMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node"))
    {
        Ogre::SceneNode* tileMeshNode = mSceneManager->getSceneNode(tileMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node");
        if(mSceneManager->hasEntity(tileMeshName))
        {
            Ogre::Entity* ent = mSceneManager->getEntity(tileMeshName);
            tileMeshNode->detachObject(ent);
            mSceneManager->destroyEntity(ent);
        }
        tile.getEntityNode()->removeChild(tileMeshNode);
        mSceneManager->destroySceneNode(tileMeshNode);
    }

    const std::string customMeshName = tileName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_customMesh";
    if(mSceneManager->hasSceneNode(customMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node"))
    {
        Ogre::SceneNode* customMeshNode = mSceneManager->getSceneNode(customMeshName + (static_cast<bool>(nt) ?  "" : "_dtc" ) + "_node");
        if(mSceneManager->hasEntity(customMeshName))
        {
            Ogre::Entity* ent = mSceneManager->getEntity(customMeshName);
            customMeshNode->detachObject(ent);
            mSceneManager->destroyEntity(ent);
        }
        tile.getEntityNode()->removeChild(customMeshNode);
        mSceneManager->destroySceneNode(customMeshNode);
    }

    mSceneManager->destroySceneNode(tile.getEntityNode());
    tile.setParentSceneNode(nullptr);
    tile.setEntityNode(nullptr);
    if(tile.getFogOfWarMesh())
        mSceneManager->destroyInstancedEntity(tile.getFogOfWarMesh());
    if(tile.getFogOfWarCloud())
    {
        mSceneManager->destroyInstancedEntity(tile.getFogOfWarCloud());
        tile.setFogOfWarCloud(nullptr);
    }
}

void RenderManager::rrTemporalMarkTile(Tile* curTile)
{
    Ogre::SceneManager* mSceneMgr = RenderManager::getSingletonPtr()->getSceneManager();
    Ogre::Entity* ent;

    bool bb = curTile->getSelected();

    std::string tileName = curTile->getOgreNamePrefix() + curTile->getName();
    std::string selectorName = tileName + "_selection_indicator";
    if (mSceneMgr->hasEntity(selectorName))
    {
        ent = mSceneMgr->getEntity(selectorName);
    }
    else
    {
        std::string tileNodeName = tileName + "_node";
        ent = mSceneMgr->createEntity(selectorName, "SquareSelector.mesh");
        ent->setMaterialName("SquareSelector");
        ent->setLightMask(0);
        ent->setCastShadows(false);
        Ogre::SceneNode* tileNode = mSceneManager->getSceneNode(tileNodeName);
        Ogre::SceneNode* selectorNode = tileNode->createChildSceneNode(selectorName + "Node");
        selectorNode->setInheritScale(false);
        selectorNode->attachObject(ent);
    }

    ent->setVisible(bb);
}

void RenderManager::rrDetachEntity(GameEntity* entity , bool really_do )
{
    //TODO : reorganize the way culling starts for gameEntities
    // so the nullptr check wouldn't be necessery
    // this is ad hoc solution:

    Ogre::SceneNode* entityNode = entity->getEntityNode();
    Ogre::SceneNode* parentNode = entity->getParentSceneNode();
    OD_ASSERT_TRUE(entityNode!=nullptr);
    // The node may already be detached (or not attached yet), only remove it from its own parent
    if(entityNode!=nullptr && really_do && parentNode!=nullptr && entityNode->getParent() == parentNode)
        parentNode->removeChild(entityNode);
}

void RenderManager::rrAttachEntity(GameEntity* entity)
{
    //TODO : reorganize the way culling starts for gameEntities
    // so the nullptr check wouldn't be necessery
    // this is ad hoc solution:

    Ogre::SceneNode* entityNode = entity->getEntityNode();
    OD_ASSERT_TRUE(entityNode!=nullptr);
    if(entityNode==nullptr)
        return;

    Ogre::SceneNode* parentNode = entity->getParentSceneNode();
    // The node can still hang below its parent (created while hidden or detached without removal),
    // adding it a second time makes Ogre throw
    if(entityNode->getParent() == parentNode)
        return;
    if(entityNode->getParent() != nullptr)
        entityNode->getParent()->removeChild(entityNode);
    parentNode->addChild(entityNode);
}

//! \brief Builds movable visuals with explicit decorative scales and the existing furniture defaults.
//! \brief Creates an object mesh, including untouchable translucent ghost shapes.
void RenderManager::rrCreateRenderedMovableEntity(RenderedMovableEntity* renderedMovableEntity, NodeType nt)
{
    std::string meshName = renderedMovableEntity->getMeshName();
    // Creature definitions include the resource extension; movable object definitions omit it.
    if(renderedMovableEntity->getObjectType() == GameEntityType::ghostEntity &&
        meshName.size() >= 5 && meshName.compare(meshName.size() - 5, 5, ".mesh") == 0)
        meshName.erase(meshName.size() - 5);
    // Level of the pile this entity shows (-1 when it is no pile) and the level its tile had before
    int pileLevel = -1;
    int previousPileLevel = -1;
    // Treasury gold piles are built here from their name at every detail setting
    const bool isBuildingObject = (renderedMovableEntity->getObjectType() == GameEntityType::buildingObject);
    // True when the entity is itself a gold pile, so it is not an object standing in the gold
    bool isPileEntity = false;
    // Name of the pile shape drawn for the entity (before the mesh behind it is chosen by the detail option)
    std::string pileMeshName;
    // True when the pile is far from the camera and uses the reduced mesh
    bool pileFar = false;
    if(isBuildingObject)
    {
        Tile* pileTile = renderedMovableEntity->getPositionTile();
        // The classic stacks of the dungeon heart ring are drawn as piles as well
        const std::string pileName = TreasuryGoldMesh::pileNameForClassicStack(meshName,
            renderedMovableEntity->getPosition().x, renderedMovableEntity->getPosition().y);
        const bool classicStack = (pileName != meshName);
        meshName = pileName;
        TreasuryGoldLayer::PileShape pileShape;
        isPileEntity = TreasuryGoldLayer::parseMeshName(meshName, pileShape);
        if(isPileEntity && TreasuryGoldMesh::getDetail() != TreasuryGoldMesh::Detail::off)
            pileLevel = pileShape.mLevel;
        previousPileLevel = TreasuryGoldMesh::registerPile(renderedMovableEntity->getName(),
            renderedMovableEntity->getPosition().x, renderedMovableEntity->getPosition().y, meshName,
            (pileTile != nullptr && pileTile->getCoveringRoom() != nullptr) ?
            static_cast<const void*>(pileTile->getCoveringRoom()) : static_cast<const void*>(pileTile),
            classicStack);
        pileMeshName = meshName;
        if(isPileEntity && TreasuryGoldMesh::getDetail() == TreasuryGoldMesh::Detail::full)
        {
            if(mTreasuryPileFarOverride >= 0)
                pileFar = (mTreasuryPileFarOverride == 1);
            else
                pileFar = TreasuryCreatureRules::lodReducedAt(false,
                    getTreasuryCameraDistance(renderedMovableEntity->getPosition()));
        }
        meshName = TreasuryGoldMesh::prepareMesh(mSceneManager, meshName, pileFar);
        // A full ghost room wall hook is drawn as the bare hook; BuildingObject::createMeshLocal hangs the textured
        // hunter backpack on it, so the pack on the hook looks like the pack the hunters wear (decision 798)
        if(meshName == "GhostHook")
            meshName = "GhostHookEmpty";
        refreshCreaturesOnTile(renderedMovableEntity->getPositionTile());
        refreshBuriedObjectsOnTile(renderedMovableEntity->getPositionTile());
    }
    // Gold on the floor is drawn as a small coin heap
    else if(renderedMovableEntity->getObjectType() == GameEntityType::treasuryObject)
        meshName = LooseGoldMesh::prepareHeap(mSceneManager, meshName);
    
    std::string tempString = renderedMovableEntity->getOgreNamePrefix() + renderedMovableEntity->getName() + (static_cast<bool>(nt) ?  "" : "_dtc" );

    Ogre::SceneNode* node;

    if(nt == NodeType::MTILES_NODE)
        node = mRoomSceneNode->createChildSceneNode(tempString + "_node");    
    else
        node = mDraggableSceneNode->createChildSceneNode(tempString + "_node");
    node->setPosition(renderedMovableEntity->getPosition());
    node->roll(Ogre::Degree(renderedMovableEntity->getRotationAngle()));
    if(renderedMovableEntity->getObjectType() == GameEntityType::dirtPileEntity)
    {
        const DirtPileEntity* dirt = static_cast<const DirtPileEntity*>(renderedMovableEntity);
        if(dirt->getKind() == DirtPileKind::bones)
            node->setScale(Ogre::Vector3::UNIT_SCALE * static_cast<Ogre::Real>(dirt->getBoneScale()));
    }

    if(renderedMovableEntity->getObjectType() == GameEntityType::buildingObject)
    {
        // Explicit decorative footprints also apply to bags, which are not blocking furniture.
        const Ogre::Vector2 explicitScale = static_cast<BuildingObject*>(renderedMovableEntity)->getFurnitureScale();
        if(explicitScale != Ogre::Vector2::ZERO)
            node->setScale(explicitScale.x, explicitScale.y, 1.0f);
        for(const RoomObjectPath::MeshBounds& bounds : RoomObjectPath::meshBounds)
            if(meshName == bounds.name)
            {
                const Ogre::Vector2 placedScale = static_cast<BuildingObject*>(renderedMovableEntity)->getFurnitureScale();
                const RoomObjectPath::FurnitureScale scale = placedScale == Ogre::Vector2::ZERO ? RoomObjectPath::furnitureScale(bounds) :
                    RoomObjectPath::FurnitureScale{placedScale.x, placedScale.y};
                node->setScale(scale.x, scale.y, 1.0f);
                break;
            }
    }


    // Keep the narrow arrow shaft visible at dungeon-camera scale without
    // lengthening the projectile or changing its gameplay collision path.
    if(meshName == "ArrowProjectile")
        node->setScale(3.0f, 1.0f, 3.0f);

    Ogre::Entity* ent = nullptr;
    if(!meshName.empty())
    {
        rrEnsureChickenMesh(meshName);

        if(!Ogre::MeshManager::getSingleton().resourceExists(meshName + ".mesh","Graphics"))
            Ogre::MeshManager::getSingleton().load(meshName + ".mesh","Graphics");
    

        Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName + ".mesh","Graphics");
        unsigned short src;

        // Meshes without texture coordinates (like the dungeon heart, which only uses
        // plain colour materials) cannot get tangents; Ogre throws for them.
        try
        {
            if (!meshPtr->suggestTangentVectorBuildParams(src))
            {
                meshPtr->buildTangentVectors(src);
            }
        }
        catch(const Ogre::ItemIdentityException&)
        {
            OD_LOG_INF("No texture coordinates to build tangents from for mesh " + meshName);
        }


        ent = mSceneManager->createEntity(tempString, meshPtr);
        // The Merchant mesh is modelled standing on its own origin (owner finding of 2026-11-17), so like every other figure it hangs
        // directly on the node and stands at the tile centre the server walks (decision 901). Before, the figure stood at
        // the front corner of a sales table, 0.64, -0.76 tiles from its origin; that offset turned with the node and put
        // him into walls and shelves, and a child node had to cancel it.
        node->attachObject(ent);
        if(renderedMovableEntity->getObjectType() == GameEntityType::ghostEntity)
        {
            ent->setMaterialName("GhostGlow");
            ent->setCastShadows(false);
            ent->setQueryFlags(0);
        }
        // Chickens, doors, beds and the other animated objects: skin on the GPU, after their final material is set.
        // Not a ghost (owner decision 998): GhostEntity::updateLook sets its opacity every frame, and every opacity
        // swaps in a "_alpha_" copy of the material (setEntityOpacity) that useShaderSkinning never prepared; a ghost
        // was seen collapsed into a flat spiky heap on the floor. Skinned on the CPU, as before GPU skinning came,
        // the ghost keeps its figure whatever material copy it shows.
        if(renderedMovableEntity->getObjectType() != GameEntityType::ghostEntity)
            useShaderSkinning(ent);
        if(meshName == "Cauldron" && ent->hasSkeleton() && ent->getSkeleton()->hasBone("FireAnchor"))
        {
            Ogre::ParticleSystem* fire = mSceneManager->createParticleSystem(tempString + "_CauldronFire", "RoomAmbAltarFlame");
            for(unsigned short index = 0; index < fire->getNumEmitters(); ++index)
                fire->getEmitter(index)->setColour(Ogre::ColourValue::Green);
            ent->attachObjectToBone("FireAnchor", fire);
        }
        if(meshName == "Cauldron")
            createCauldronBrewBubbles(node, tempString);
    }

    renderedMovableEntity->setParentSceneNode(node->getParentSceneNode());
    renderedMovableEntity->setEntityNode(node);
    if(HatcheryCoopHouse::isCoopMesh(meshName))
        rrCreateCoopDecor(static_cast<BuildingObject*>(renderedMovableEntity));

    // Piles (and the classic stacks drawn as piles) are listed, so their mesh can be created again
    if(isBuildingObject && nt == NodeType::MTILES_NODE &&
        (isPileEntity || TreasuryGoldLayer::levelForClassicName(renderedMovableEntity->getMeshName()) > 0))
    {
        TreasuryPileInfo pileInfo;
        pileInfo.mNodeType = nt;
        pileInfo.mFar = pileFar;
        mTreasuryPiles[renderedMovableEntity] = pileInfo;
    }

    if(pileLevel >= 0)
    {
        // Gold added or taken: the pile settles to its new height, and a taken pile throws coins
        startTreasuryPileChange(node, renderedMovableEntity->getName(), renderedMovableEntity->getPositionTile(),
            previousPileLevel, pileLevel, ent, pileMeshName);
        refreshTreasuryGlow(static_cast<int>(renderedMovableEntity->getPosition().x + 0.5),
            static_cast<int>(renderedMovableEntity->getPosition().y + 0.5));
        // The settled pile is drawn by the batch of its room (one draw batch per room, not per tile)
        if(ent != nullptr)
        {
            Tile* batchTile = renderedMovableEntity->getPositionTile();
            mTreasuryBatch.addPile(mSceneManager, renderedMovableEntity->getName(),
                (batchTile != nullptr && batchTile->getCoveringRoom() != nullptr) ?
                static_cast<const void*>(batchTile->getCoveringRoom()) : static_cast<const void*>(batchTile),
                ent, node,
                isTreasuryPileSettling(renderedMovableEntity->getName()));
        }
    }

    // Objects and gold lying on a treasury stand partly buried in its gold
    if(nt == NodeType::MTILES_NODE && ent != nullptr && !isPileEntity && (isBuildingObject ||
        renderedMovableEntity->getObjectType() == GameEntityType::treasuryObject))
        registerBuriedObject(renderedMovableEntity, ent->getBoundingBox().getSize().z * node->getScale().z);

    // If it is required, we hide the tile
    if((renderedMovableEntity->getHideCoveredTile()) &&
       (renderedMovableEntity->getOpacity() >= 1.0))
    {
        Tile* posTile = renderedMovableEntity->getPositionTile();
        if(posTile == nullptr)
            return;

        std::string tileName = posTile->getOgreNamePrefix() + posTile->getName();
        if (!mSceneManager->hasEntity(tileName))
            return;

        Ogre::Entity* entity = mSceneManager->getEntity(tileName);
        entity->setVisible(false);
    }

    if ((ent != nullptr) && (renderedMovableEntity->getOpacity() < 1.0f))
        setEntityOpacity(ent, renderedMovableEntity->getOpacity());
}


//! \brief Drops any stale batched pile after an atomic building-object replacement.
void RenderManager::rrFinishBuildingObjectReplacement(RenderedMovableEntity* entity)
{
    mTreasuryBatch.rebuildForPile(entity->getName());
}

//! \brief Destroys the entity, its attached decor and particles and the scene node of a rendered movable entity.
void RenderManager::rrDestroyRenderedMovableEntity(RenderedMovableEntity* curRenderedMovableEntity, NodeType nt)
{
    std::string tempString = curRenderedMovableEntity->getOgreNamePrefix()
                             + curRenderedMovableEntity->getName()+  (static_cast<bool>(nt) ?  "" : "_dtc" );
    Ogre::SceneNode* node = curRenderedMovableEntity->getEntityNode();
    cancelTreasuryPileSettle(curRenderedMovableEntity->getName());
    mTreasuryBatch.removePile(curRenderedMovableEntity->getName());
    mTreasuryBuriedObjects.erase(curRenderedMovableEntity);
    mTreasuryPiles.erase(curRenderedMovableEntity);
    if(HatcheryCoopHouse::isCoopMesh(curRenderedMovableEntity->getMeshName()))
        rrDestroyCoopDecor(static_cast<BuildingObject*>(curRenderedMovableEntity));
    if(mSceneManager->hasEntity(tempString))
    {
        Ogre::Entity* ent = mSceneManager->getEntity(tempString);
        removeClipProp(tempString);
        if(mSceneManager->hasParticleSystem(tempString + "_CauldronFire"))
        {
            Ogre::ParticleSystem* fire = mSceneManager->getParticleSystem(tempString + "_CauldronFire");
            ent->detachObjectFromBone(fire);
            mSceneManager->destroyParticleSystem(fire);
        }
        destroyCauldronBrewBubbles(tempString);
        ent->detachFromParent();
        mSceneManager->destroyEntity(ent);
    }
    // The sack shown while a worker carries gold
    if(mSceneManager->hasEntity(tempString + "_sack"))
    {
        Ogre::Entity* sack = mSceneManager->getEntity(tempString + "_sack");
        node->detachObject(sack);
        mSceneManager->destroyEntity(sack);
    }
    mSceneManager->destroySceneNode(node);
    curRenderedMovableEntity->setParentSceneNode(nullptr);
    curRenderedMovableEntity->setEntityNode(nullptr);

    if(curRenderedMovableEntity->getObjectType() == GameEntityType::buildingObject)
    {
        TreasuryGoldMesh::unregisterPile(curRenderedMovableEntity->getName(), curRenderedMovableEntity->getPosition().x,
            curRenderedMovableEntity->getPosition().y);
        refreshTreasuryGlow(static_cast<int>(curRenderedMovableEntity->getPosition().x + 0.5),
            static_cast<int>(curRenderedMovableEntity->getPosition().y + 0.5));
        refreshCreaturesOnTile(curRenderedMovableEntity->getPositionTile());
        refreshBuriedObjectsOnTile(curRenderedMovableEntity->getPositionTile());
    }

    // If it was hidden, we display the tile
    if(curRenderedMovableEntity->getHideCoveredTile())
    {
        Tile* posTile = curRenderedMovableEntity->getPositionTile();
        if(posTile == nullptr)
            return;

        std::string tileName = posTile->getOgreNamePrefix() + posTile->getName();
        if (!mSceneManager->hasEntity(tileName))
            return;

        Ogre::Entity* entity = mSceneManager->getEntity(tileName);
        if (posTile->getCoveringBuilding() != nullptr)
            entity->setVisible(posTile->getCoveringBuilding()->shouldDisplayGroundTile());
        else
            entity->setVisible(true);
    }



    
}



void RenderManager::rrUpdateEntityOpacity(RenderedMovableEntity* entity)
{
    std::string entStr = entity->getOgreNamePrefix() + entity->getName();
    Ogre::Entity* ogreEnt = mSceneManager->hasEntity(entStr) ? mSceneManager->getEntity(entStr) : nullptr;
    if (ogreEnt == nullptr)
    {
        OD_LOG_INF("Update opacity: Couldn't find entity: " + entStr);
        return;
    }

    setEntityOpacity(ogreEnt, entity->getOpacity());

    // We add the tile if it is required and the opacity is 1. Otherwise, we show it (in case the trap gets deactivated)
    bool tileVisible = (!entity->getHideCoveredTile() || (entity->getOpacity() < 1.0f));
    Tile* posTile = entity->getPositionTile();
    if(posTile != nullptr)
    {
        std::string tileName = posTile->getOgreNamePrefix() + posTile->getName();
        if (mSceneManager->hasEntity(tileName))
        {
            Ogre::Entity* ogreEntity = mSceneManager->getEntity(tileName);
            ogreEntity->setVisible(tileVisible);
        }
    }
}

//! \brief Shows the body of a creature with the given opacity (1 = solid), see the declaration.
void RenderManager::rrSetCreatureOpacity(Creature* creature, float opacity)
{
    const std::string entStr = creature->getOgreNamePrefix() + creature->getName();
    if(!mSceneManager->hasEntity(entStr))
    {
        OD_LOG_INF("Creature opacity: Couldn't find entity: " + entStr);
        return;
    }

    setEntityOpacity(mSceneManager->getEntity(entStr), opacity);
}

//! \brief Samples the first supported animated contact bone in world coordinates.
static bool dragBonePoint(Ogre::Entity* entity, std::initializer_list<const char*> names,
    Ogre::Vector3& point)
{
    if(!entity->hasSkeleton() || entity->getParentSceneNode() == nullptr)
        return false;
    entity->_updateAnimation();
    Ogre::SkeletonInstance* skeleton = entity->getSkeleton();
    for(const char* name : names)
    {
        if(!skeleton->hasBone(name))
            continue;
        point = entity->getParentSceneNode()->convertLocalToWorldPosition(
            skeleton->getBone(name)->_getDerivedPosition());
        return true;
    }
    return false;
}

//! \brief Keeps an ankle in the worker's hand; unknown rigs use their transformed mesh bounds.
//! The hand and the ankle are sampled once per pull and kept in the local space of their nodes (decision 1048): the Drag
//! clip swings the hand forward and back with every step, and a contact that followed the swing made the pulled body
//! jump back and forth. The body hangs at a fixed grip, so it only moves with the worker.
void RenderManager::rrApplyDragContact(Creature& dragged, const Creature& worker)
{
    const std::string bodyName = dragged.getOgreNamePrefix() + dragged.getName();
    const std::string workerName = worker.getOgreNamePrefix() + worker.getName();
    if(!mSceneManager->hasEntity(bodyName) || !mSceneManager->hasEntity(workerName))
        return;
    Ogre::Entity* body = mSceneManager->getEntity(bodyName);
    Ogre::Entity* puller = mSceneManager->getEntity(workerName);
    Ogre::SceneNode* bodyNode = body->getParentSceneNode();
    Ogre::SceneNode* workerNode = puller->getParentSceneNode();
    if(bodyNode == nullptr || workerNode == nullptr)
        return;
    DragGrip& grip = mDragContactGrips[&dragged];
    if(!grip.mValid || grip.mWorkerName != worker.getName())
    {
        Ogre::Vector3 sampledHand;
        if(!dragBonePoint(puller, {"Hand.R", "hand_r", "Hand_R", "RightHand", "Weapon_R"}, sampledHand))
        {
            const Ogre::AxisAlignedBox& bounds = puller->getBoundingBox();
            if(bounds.isNull() || bounds.isInfinite())
                return;
            sampledHand = workerNode->convertLocalToWorldPosition(bounds.getCenter());
        }
        Ogre::Vector3 sampledAnkle;
        if(!dragBonePoint(body, {"Foot.R", "foot_r", "foot.R", "Foot_R", "RightFoot"}, sampledAnkle))
        {
            const Ogre::AxisAlignedBox& bounds = body->getBoundingBox();
            if(bounds.isNull() || bounds.isInfinite())
                return;
            // The end of the body's own bounds provides a deterministic contact for legless rigs.
            const Ogre::Vector3 center = bounds.getCenter();
            sampledAnkle = bodyNode->convertLocalToWorldPosition(
                Ogre::Vector3(center.x, bounds.getMinimum().y, center.z));
        }
        grip.mWorkerName = worker.getName();
        grip.mHand = workerNode->convertWorldToLocalPosition(sampledHand);
        grip.mAnkle = bodyNode->convertWorldToLocalPosition(sampledAnkle);
        grip.mValid = true;
    }
    grip.mUsed = true;
    const Ogre::Vector3 hand = workerNode->convertLocalToWorldPosition(grip.mHand);
    const Ogre::Vector3 ankle = bodyNode->convertLocalToWorldPosition(grip.mAnkle);
    const Ogre::Vector3 contactPosition = bodyNode->_getDerivedPosition() + hand - ankle;
    const Ogre::Vector3 basePosition = bodyNode->getPosition();
    Ogre::SceneNode* parent = bodyNode->getParentSceneNode();
    bodyNode->setPosition(parent != nullptr ? parent->convertWorldToLocalPosition(contactPosition) : contactPosition);
    mDragContactPositions[&dragged] = std::make_pair(basePosition, bodyNode->getPosition());
}

//! \brief Removes last frame's cosmetic displacement before animation and release movement.
void RenderManager::rrResetDragContacts()
{
    for(const std::pair<Creature* const, std::pair<Ogre::Vector3, Ogre::Vector3>>& contact : mDragContactPositions)
    {
        Ogre::SceneNode* node = contact.first->getEntityNode();
        // A packet or another pose may already have moved the node since contact was drawn.
        if(node != nullptr && node->getPosition() == contact.second.second)
            node->setPosition(contact.second.first);
    }
    mDragContactPositions.clear();
    // A grip that was not used since the last reset belongs to a pull that ended: the next pull samples a new one
    for(std::map<Creature*, DragGrip>::iterator grip = mDragContactGrips.begin(); grip != mDragContactGrips.end();)
    {
        if(!grip->second.mUsed)
            grip = mDragContactGrips.erase(grip);
        else
        {
            grip->second.mUsed = false;
            ++grip;
        }
    }
}

//! \brief Applies contact after every creature has advanced, independent of creation order.
void RenderManager::rrUpdateDragContacts()
{
    for(Creature* creature : mDragContactCreatures)
        creature->updateDragTether();
}

//! \brief Gives the plain ReflMetal sub entities of an animated creature the hardware skinned ReflMetalSkinned.
//! An entity is only skinned on the GPU when the materials of all its sub entities are, and a creature
//! mesh may have a ReflMetal part next to its creature material. ReflMetal itself stays unskinned for weapons.
static void useSkinnedMetalMaterial(Ogre::Entity* entity)
{
    if(!entity->hasSkeleton())
        return;

    for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
    {
        Ogre::SubEntity* part = entity->getSubEntity(sub);
        if(part->getMaterialName() == "ReflMetal")
            part->setMaterialName("ReflMetalSkinned");
    }
}

//! \brief Prepares every configured and map-specific creature mesh and its seat variants without drawing it.
//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::prepareGameCreatureResources(GameMap& gameMap)
{
    FrameStallTrace::Scope trace(FrameStallTrace::ResourcePreparation);
    if(mShaderGenerator == nullptr)
        return;
    std::set<std::string> meshNames;
    for(const std::pair<const std::string, CreatureDefinition*>& entry : ConfigManager::getSingleton().getCreatureDefinitions())
        meshNames.insert(entry.second->getMeshName());
    for(uint32_t i = 0; i < gameMap.numClassDescriptions(); ++i)
    {
        const CreatureDefinition* definition = gameMap.getClassDescription(i);
        if(definition != nullptr)
            meshNames.insert(definition->getMeshName());
    }
    // A transformed creature uses this mesh independently of its class definition.
    meshNames.insert("Chicken.mesh");
    std::set<std::string> preparedMaterials;
    for(const std::string& meshName : meshNames)
    {
        if(meshName.empty())
            continue;
        Ogre::MeshPtr mesh = Ogre::MeshManager::getSingleton().load(meshName, "Graphics");
        unsigned short src;
        if(!mesh->suggestTangentVectorBuildParams(src))
            mesh->buildTangentVectors(src);
        Ogre::Entity* entity = mSceneManager->createEntity(mesh);
        // Match rrCreateCreature: a creature's metal part uses its skinned material.
        useSkinnedMetalMaterial(entity);
        try
        {
            for(const Ogre::SubEntity* part : entity->getSubEntities())
            {
                const std::string& materialName = part->getMaterialName();
                if(!preparedMaterials.insert(materialName).second)
                    continue;
                prepareGeneratedShaders(*part->getMaterial());
                prepareOutlinerMaterials(materialName, gameMap);
            }
        }
        catch(...)
        {
            mSceneManager->destroyEntity(entity);
            throw;
        }
        mSceneManager->destroyEntity(entity);
    }
    OD_LOG_INF("Prepared creature resources for " + Helper::toString(static_cast<uint32_t>(meshNames.size())) + " meshes");
}

//! The list of the object meshes prepared during the map load, in the config folder.
static const std::string PREPARED_OBJECTS_FILE = "preparedobjects.cfg";

//! \brief Reads the mesh file names of config/preparedobjects.cfg ('#' starts a comment), in file order.
static std::vector<std::string> readPreparedObjectMeshes()
{
    std::vector<std::string> meshNames;
    // The list may lie in a content package (ContentPackages::resolveFile)
    std::ifstream file(ContentPackages::resolveFile(ResourceManager::getSingleton().getConfigPath()
        + PREPARED_OBJECTS_FILE).c_str());
    if(!file.is_open())
    {
        OD_LOG_WRN("Cannot read " + PREPARED_OBJECTS_FILE + ": objects load when they first appear");
        return meshNames;
    }
    std::string line;
    while(std::getline(file, line))
    {
        const std::string::size_type comment = line.find('#');
        if(comment != std::string::npos)
            line.erase(comment);
        std::istringstream words(line);
        std::string meshName;
        if(words >> meshName)
            meshNames.push_back(meshName);
    }
    return meshNames;
}

//! \brief Prepares each listed object mesh the way rrCreateRenderedMovableEntity uses it, without drawing it.
//! A mesh that cannot be prepared is reported and left to load when it first appears, as before.
//! A mesh whose textures are in a missing room package is left out.
//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::prepareGameObjectResources()
{
    FrameStallTrace::Scope trace(FrameStallTrace::ResourcePreparation);
    if(mShaderGenerator == nullptr)
        return;
    const std::vector<std::string> objectMeshes = readPreparedObjectMeshes();
    std::set<std::string> preparedMaterials;
    uint32_t prepared = 0;
    for(const std::string& objectFile : objectMeshes)
    {
        if(!Ogre::ResourceGroupManager::getSingleton().resourceExists("Graphics", objectFile))
        {
            OD_LOG_WRN("Listed object mesh not found: " + objectFile);
            continue;
        }
        Ogre::Entity* entity = nullptr;
        try
        {
            Ogre::MeshPtr mesh = Ogre::MeshManager::getSingleton().load(objectFile, "Graphics");
            // An object of a room whose room package is missing (its textures are in the package) is not prepared
            if(!meshTexturesFound(*mesh))
            {
                OD_LOG_INF("Object mesh " + objectFile + " not prepared: its textures are in a missing room package");
                continue;
            }
            // The same tangents rrCreateRenderedMovableEntity builds, so the object's later entity finds them ready
            unsigned short src;
            try
            {
                if(!mesh->suggestTangentVectorBuildParams(src))
                    mesh->buildTangentVectors(src);
            }
            catch(const Ogre::ItemIdentityException&)
            {
                OD_LOG_INF("No texture coordinates to build tangents from for mesh " + objectFile);
            }
            entity = mSceneManager->createEntity(mesh);
            // The skinning material copies the real object gets, then the shaders of the materials it draws with
            useShaderSkinning(entity);
            for(const Ogre::SubEntity* part : entity->getSubEntities())
            {
                if(!preparedMaterials.insert(part->getMaterialName()).second)
                    continue;
                prepareGeneratedShaders(*part->getMaterial());
            }
            ++prepared;
        }
        catch(const Ogre::Exception& exception)
        {
            OD_LOG_WRN("Cannot prepare object mesh " + objectFile + ": " + exception.getDescription());
        }
        if(entity != nullptr)
            mSceneManager->destroyEntity(entity);
    }
    OD_LOG_INF("Prepared object resources for " + Helper::toString(prepared) + " of "
        + Helper::toString(static_cast<uint32_t>(objectMeshes.size())) + " listed meshes");
}

//! \brief Creates the visible creature and registers it for late contact sampling.
//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::rrCreateCreature(Creature* curCreature)
{
    FrameStallTrace::Scope trace(FrameStallTrace::CreatureCreate, curCreature->getName().c_str());
    mDragContactCreatures.insert(curCreature);
    const std::string& meshName = curCreature->getCurrentMeshName();

    // Load the mesh for the creature


    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName,"Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName,"Graphics");
    

    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName,"Graphics");
    unsigned short src;
    
    if (!meshPtr->suggestTangentVectorBuildParams(src))
    {
        meshPtr->buildTangentVectors(src);
    }    
    std::string creatureName = curCreature->getOgreNamePrefix() + curCreature->getName();
    Ogre::Entity* ent = mSceneManager->createEntity(creatureName, meshPtr);
    useSkinnedMetalMaterial(ent);


    Ogre::SceneNode* node = mCreatureSceneNode->createChildSceneNode(creatureName + "_node");
    curCreature->setEntityNode(node);
    node->setPosition(curCreature->getPosition());
    node->attachObject(ent);
    curCreature->setParentSceneNode(node->getParentSceneNode());

    Ogre::Camera* cam = mViewport->getCamera();
    CreatureOverlayStatus* creatureOverlay = new CreatureOverlayStatus(curCreature, ent, cam);
    curCreature->setOverlayStatus(creatureOverlay);

    creatureOverlay->displayHealthOverlay(mCreatureTextOverlayDisplayed ? -1.0 : 0.0);

    // No seat-colour outline: a creature is drawn in its normal colours until the pointer is over it (maxAmbient)
    rrRefreshCreatureGoldSack(curCreature);
}

//! \brief Swaps the entity of a creature for one with its current mesh and rebuilds the overlay, keeping the animation.
void RenderManager::rrChangeCreatureMesh(Creature* curCreature)
{
    Ogre::SceneNode* node = curCreature->getEntityNode();
    std::string creatureName = curCreature->getOgreNamePrefix() + curCreature->getName();
    if((node == nullptr) || !mSceneManager->hasEntity(creatureName))
    {
        OD_LOG_ERR("creature=" + curCreature->getName());
        return;
    }

    if(curCreature->getOverlayStatus() != nullptr)
    {
        delete curCreature->getOverlayStatus();
        curCreature->setOverlayStatus(nullptr);
    }

    // The clips of the old entity end with it
    cancelCreatureSeatBlend(curCreature);
    mReactionClips.erase(curCreature->getName());
    removeClipProp(creatureName);
    removeCreatureCleaningBroom(curCreature);

    // We keep the current animation if the new mesh has it
    std::string animName = EntityAnimation::idle_anim;
    bool animLoop = true;
    if(curCreature->getAnimationState() != nullptr)
    {
        animName = curCreature->getAnimationState()->getAnimationName();
        animLoop = curCreature->getAnimationState()->getLoop();
        curCreature->setAnimationState(static_cast<Ogre::AnimationState*>(nullptr));
    }

    Ogre::Entity* oldEnt = mSceneManager->getEntity(creatureName);
    node->detachObject(oldEnt);
    mSceneManager->destroyEntity(oldEnt);

    const std::string& meshName = curCreature->getCurrentMeshName();
    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName, "Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName, "Graphics");

    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName, "Graphics");
    unsigned short src;
    if(!meshPtr->suggestTangentVectorBuildParams(src))
    {
        meshPtr->buildTangentVectors(src);
    }

    Ogre::Entity* ent = mSceneManager->createEntity(creatureName, meshPtr);
    useSkinnedMetalMaterial(ent);
    node->attachObject(ent);

    Ogre::Camera* cam = mViewport->getCamera();
    CreatureOverlayStatus* creatureOverlay = new CreatureOverlayStatus(curCreature, ent, cam);
    curCreature->setOverlayStatus(creatureOverlay);
    creatureOverlay->displayHealthOverlay(mCreatureTextOverlayDisplayed ? -1.0 : 0.0);

    // No seat-colour outline on the new entity either (see rrCreateCreature)

    rrSetObjectAnimationState(curCreature, animName, animLoop);
}

//! \brief Tells whether the last melee blow shown for the creature was struck with its left hand.
bool RenderManager::isLastBlowLeftHanded(const Creature* creature) const
{
    std::map<const Creature*, bool>::const_iterator it = mCreatureLastBlowLeft.find(creature);
    return it != mCreatureLastBlowLeft.end() && it->second;
}

//! \brief Removes visible creature resources and its late contact registration.
void RenderManager::rrDestroyCreature(Creature* curCreature)
{
    mDragContactCreatures.erase(curCreature);
    mDragContactPositions.erase(curCreature);
    mDragContactGrips.erase(curCreature);
    clearCreatureDecay(curCreature);
    removeCreatureTavernProps(curCreature);
    mReactionClips.erase(curCreature->getName());
    removeClipProp(curCreature->getOgreNamePrefix() + curCreature->getName());
    removeCreatureCleaningBroom(curCreature);
    cancelCreatureStep(curCreature);
    removeTreasuryThiefSack(curCreature);
    cancelCreatureSleepAnimation(curCreature);
    cancelCreatureFeedingAnimation(curCreature);
    clearCreatureCombatEffects(curCreature);
    mCreatureAttackVariants.erase(curCreature);
    mCreatureAttackSides.erase(curCreature);
    mCreatureLastBlowLeft.erase(curCreature);
    cancelCreatureSeatBlend(curCreature);
    for(std::vector<CreatureTurn>::iterator it = mCreatureTurns.begin(); it != mCreatureTurns.end();)
    {
        if(it->mCreature == curCreature)
            it = mCreatureTurns.erase(it);
        else
            ++it;
    }
    for(std::vector<CreatureDeathVariant>::iterator it = mCreatureDeathVariants.begin(); it != mCreatureDeathVariants.end();)
    {
        if(it->mCreature == curCreature)
            it = mCreatureDeathVariants.erase(it);
        else
            ++it;
    }
    cancelCreatureDropAnimation(curCreature);
    if(curCreature->getOverlayStatus() != nullptr)
    {
        delete curCreature->getOverlayStatus();
        curCreature->setOverlayStatus(nullptr);
    }

    std::string creatureName = curCreature->getOgreNamePrefix() + curCreature->getName();
    if (mSceneManager->hasEntity(creatureName))
    {
        Ogre::SceneNode* creatureNode = curCreature->getEntityNode();
        Ogre::Entity* ent = mSceneManager->getEntity(creatureName);
        creatureNode->detachObject(ent);
        if(creatureNode->getParentSceneNode() != nullptr)
            creatureNode->getParentSceneNode()->removeChild(creatureNode);
        curCreature->setParentSceneNode(nullptr);
        curCreature->setEntityNode(nullptr);
        mSceneManager->destroyEntity(ent);
        mSceneManager->destroySceneNode(creatureNode->getName());
    }
}

void RenderManager::rrOrientEntityToward(MovableGameEntity* gameEntity, const Ogre::Vector3& direction)
{
    if(gameEntity->getObjectType() == GameEntityType::creature)
        cancelCreatureFeedingAnimation(static_cast<Creature*>(gameEntity));
    Ogre::SceneNode* node = mSceneManager->getSceneNode(gameEntity->getOgreNamePrefix() + gameEntity->getName() + "_node");
    for(CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
        if(sleeping.mCreature == gameEntity)
            node->setOrientation(sleeping.mBaseOrientation);
    Ogre::Vector3 tempVector = node->getOrientation() * Ogre::Vector3::NEGATIVE_UNIT_Y;

    // Work around 180 degree quaternion rotation quirk
    if ((1.0f + tempVector.dotProduct(direction)) < 0.0001f)
    {
        node->roll(Ogre::Degree(180));
    }
    else
    {
        node->rotate(tempVector.getRotationTo(direction));
    }
    for(CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
        if(sleeping.mCreature == gameEntity)
            sleeping.mBaseOrientation = node->getOrientation();
}

void RenderManager::rrNoteAttackTurn(const std::string& creatureName, const Ogre::Vector3& direction)
{
    mAttackTurnNotes[creatureName] = direction;
}

bool RenderManager::rrTakeAttackTurn(const std::string& creatureName, Ogre::Vector3& direction)
{
    std::map<std::string, Ogre::Vector3>::iterator it = mAttackTurnNotes.find(creatureName);
    if(it == mAttackTurnNotes.end())
        return false;

    direction = it->second;
    mAttackTurnNotes.erase(it);
    return true;
}

Ogre::Real RenderManager::rrOrientEntityTowardSmoothly(MovableGameEntity* gameEntity, const Ogre::Vector3& direction)
{
    // A turn that the server announced (event attackTurn) aims at the announced direction and runs with the
    // configured angular speed; without it the old short fixed turn is used
    Ogre::Vector3 aim = direction;
    const bool announced = rrTakeAttackTurn(gameEntity->getName(), aim);
    Ogre::SceneNode* node = mSceneManager->getSceneNode(gameEntity->getOgreNamePrefix() + gameEntity->getName() + "_node");
    const Ogre::Quaternion before = node->getOrientation();
    rrOrientEntityToward(gameEntity, aim);
    const Ogre::Quaternion after = node->getOrientation();
    Creature* creature = static_cast<Creature*>(gameEntity);
    for(std::vector<CreatureTurn>::iterator it = mCreatureTurns.begin(); it != mCreatureTurns.end(); ++it)
    {
        if(it->mCreature == creature)
        {
            mCreatureTurns.erase(it);
            break;
        }
    }
    // A creature that sleeps or already faces the target is turned at once
    Ogre::Radian angle;
    Ogre::Vector3 axis;
    (before.Inverse() * after).ToAngleAxis(angle, axis);
    Ogre::Real turn = angle.valueRadians();
    if(turn > Ogre::Math::PI)
        turn = Ogre::Math::TWO_PI - turn;
    if(turn < CREATURE_TURN_MIN_ANGLE)
        return 0.0f;
    for(const CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
        if(sleeping.mCreature == gameEntity)
            return 0.0f;
    node->setOrientation(before);
    Ogre::Real duration = CREATURE_TURN_BASE_DURATION + CREATURE_TURN_HALF_TURN_DURATION * turn / Ogre::Math::PI;
    if(announced)
    {
        const Ogre::Real radiansPerSecond = Ogre::Degree(static_cast<Ogre::Real>(
            ConfigManager::getSingleton().getAttackTurnSpeed())).valueRadians();
        duration = std::max(0.05f, turn / radiansPerSecond);
    }
    CreatureTurn entry = {creature, node, before, after, before, 0.0f, duration};
    mCreatureTurns.push_back(entry);
    if(!announced)
        return 0.0f;

    // The strike clip waits for the turn, but a long turn runs over the wind-up instead of holding the blow back
    return std::min(duration, static_cast<Ogre::Real>(ConfigManager::getSingleton().getAttackTurnMaxDelay()));
}

void RenderManager::updateCreatureTurns(Ogre::Real timeSinceLastFrame)
{
    for(std::vector<CreatureTurn>::iterator it = mCreatureTurns.begin(); it != mCreatureTurns.end();)
    {
        // Somebody else (a reaction, a drop, the sleep) set the orientation: let go and keep what they set
        if(!it->mNode->getOrientation().equals(it->mLast, Ogre::Radian(CREATURE_TURN_INTERRUPT_TOLERANCE)))
        {
            it = mCreatureTurns.erase(it);
            continue;
        }
        it->mElapsed += timeSinceLastFrame;
        const Ogre::Real t = std::min(1.0f, it->mElapsed / it->mDuration);
        const Ogre::Real eased = t * t * (3.0f - 2.0f * t);
        it->mLast = Ogre::Quaternion::Slerp(eased, it->mFrom, it->mTo, true);
        it->mNode->setOrientation(it->mLast);
        if(t >= 1.0f)
            it = mCreatureTurns.erase(it);
        else
            ++it;
    }
}

void RenderManager::startCreatureDeathVariant(Creature* creature, Ogre::Entity* entity)
{
    // Slimes, flyers, crawlers and tentacles keep their own death; the others get one of three, chosen by name
    if(getCombatMotion(entity->getMesh()->getName()) == CombatMotion::fluid ||
       getCombatMotion(entity->getMesh()->getName()) == CombatMotion::flying ||
       getCombatMotion(entity->getMesh()->getName()) == CombatMotion::crawler ||
       getCombatMotion(entity->getMesh()->getName()) == CombatMotion::tentacle)
        return;

    // The undead keep the collapse of their own death clip
    if(creature->getDefinition()->isUndead())
        return;

    const int variant = static_cast<int>(std::hash<std::string>()(creature->getName()) % 3);
    if(variant == 0)
        return;

    Ogre::SceneNode* node = creature->getEntityNode();
    if(node == nullptr)
        return;

    for(std::vector<CreatureDeathVariant>::iterator it = mCreatureDeathVariants.begin(); it != mCreatureDeathVariants.end(); ++it)
    {
        if(it->mCreature == creature)
        {
            mCreatureDeathVariants.erase(it);
            break;
        }
    }
    CreatureDeathVariant entry = {creature, node, node->getOrientation(), node->getPosition(),
        node->getOrientation(), node->getPosition(), variant, 0.0f,
        std::max(0.4f, entity->getSkeleton()->getAnimation(EntityAnimation::die_anim)->getLength())};
    mCreatureDeathVariants.push_back(entry);
}

void RenderManager::updateCreatureDeathVariants(Ogre::Real timeSinceLastFrame)
{
    for(std::vector<CreatureDeathVariant>::iterator it = mCreatureDeathVariants.begin(); it != mCreatureDeathVariants.end();)
    {
        // Somebody else (a drop, the decay, a move) set the pose: let go and keep what they set
        if(!it->mNode->getOrientation().equals(it->mLastOrientation, Ogre::Radian(0.02f)) ||
           it->mNode->getPosition().distance(it->mLastPosition) > 0.02f)
        {
            it = mCreatureDeathVariants.erase(it);
            continue;
        }
        it->mElapsed += timeSinceLastFrame;
        const Ogre::Real t = std::min(1.0f, it->mElapsed / it->mDuration);
        const Ogre::Real eased = t * t * (3.0f - 2.0f * t);
        Ogre::Quaternion turn = Ogre::Quaternion::IDENTITY;
        Ogre::Vector3 shift = Ogre::Vector3::ZERO;
        if(it->mVariant == 1)
        {
            // Thrown back: leans over backwards and slides a little away from the blow
            turn = Ogre::Quaternion(Ogre::Degree(15.0f * eased), Ogre::Vector3::UNIT_X);
            shift = Ogre::Vector3(0.0f, -0.15f * eased, 0.0f);
        }
        else
        {
            // Sinks to the knees and sags to the side
            turn = Ogre::Quaternion(Ogre::Degree(35.0f * eased), Ogre::Vector3::UNIT_Z) *
                Ogre::Quaternion(Ogre::Degree(-8.0f * eased), Ogre::Vector3::UNIT_X);
            shift = Ogre::Vector3(0.0f, 0.05f * eased, 0.0f);
        }
        it->mLastOrientation = it->mBaseOrientation * turn;
        it->mLastPosition = it->mBasePosition + it->mBaseOrientation * shift;
        if(it->mVariant != 1)
            it->mLastPosition.z -= 0.03f * eased;
        it->mNode->setOrientation(it->mLastOrientation);
        it->mNode->setPosition(it->mLastPosition);
        if(t >= 1.0f)
            it = mCreatureDeathVariants.erase(it);
        else
            ++it;
    }
}

void RenderManager::rrScaleCreature(Creature& creature)
{
    if(creature.getEntityNode() == nullptr)
    {
        OD_LOG_ERR("creature=" + creature.getName());
        return;
    }

    Ogre::Real scaleFactor = static_cast<Ogre::Real>(creature.getLevelScale());
    creature.getEntityNode()->setScale(Ogre::Vector3::UNIT_SCALE * scaleFactor);
}

//! The bone of a weapon model whose part hangs straight down (the body of the soul lantern below its handle)
static const std::string HANG_BONE = "Hang";

bool RenderManager::getWeaponMount(const Ogre::Skeleton* skeleton, const std::string& hand,
    const std::string& meshName, WeaponMount& mount)
{
    // Rotate by -90 degrees around the x-axis from the bone's rotation.
    Ogre::Quaternion rotationQuaternion;
    rotationQuaternion.FromAngleAxis(Ogre::Degree(-90.0), Ogre::Vector3(1.0, 0.0, 0.0));

    // Every weapon mesh sits on the weapon bone of its hand; the mesh name selects no special mount any more
    static_cast<void>(meshName);

    mount.mBoneName = "Weapon_" + hand;
    mount.mOffset = Ogre::Vector3::ZERO;
    mount.mRotation = rotationQuaternion;
    return skeleton->hasBone(mount.mBoneName);
}

//! \brief Attaches the spawn mesh or the quality model of the worn weapon item, the Poor model while that quality
//! model is not in the resources, without tint and without changing mounts or combat values. A model with the bone
//! "Hang" is remembered so that its hanging part is turned straight down every frame.
void RenderManager::rrCreateWeapon(Creature* curCreature, const Weapon* curWeapon, const std::string& hand)
{
    // A weapon with the mesh name "none" is already part of the creature model, so nothing is attached
    if(curWeapon->getMeshName() == "none")
        return;

    Ogre::Entity* ent = mSceneManager->getEntity(curCreature->getOgreNamePrefix() + curCreature->getName());
    std::string weaponName = curWeapon->getOgreNamePrefix() + hand;
    WeaponMount mount;
    if(!getWeaponMount(ent->getSkeleton(), hand, curWeapon->getMeshName(), mount))
    {
        OD_LOG_WRN("Tried to add weapons to entity \"" + ent->getName() + " \" using model \"" +
                              ent->getMesh()->getName() + "\" that is missing the required bone \"" +
                              curWeapon->getOgreNamePrefix() + hand + "\"");
        return;
    }
    Ogre::Bone* weaponBone = ent->getSkeleton()->getBone(mount.mBoneName);
    std::string meshName = curWeapon->getMeshName();
    const size_t handSlot = hand == "R" ? 0 : 1;
    const ItemInstance* item = curCreature->getEquipment()[handSlot].get();
    const Quality quality = item == nullptr ? Quality::poor : item->mQuality;
    static const std::array<std::string, 4> QUALITY_SUFFIXES = {{"poor", "common", "rare", "epic"}};
    const std::string qualitySuffix = QUALITY_SUFFIXES.at(static_cast<size_t>(quality));
    if(quality != Quality::poor)
    {
        const std::string baseName = meshName.substr(0, meshName.find_last_of('.'));
        // A worn weapon item shows the wearer's own weapon model for the tree and quality of the item
        // "<PoorMesh>_<Path>_<quality>.mesh"; the champion and shields show "<PoorMesh>_<quality>.mesh", as does a
        // weapon whose tree model is not delivered yet. While neither model is in the resources the Poor model stays,
        // so a missing quality model never asks Ogre for a mesh that does not exist
        const ItemDefinition* definition = curCreature->getGameMap()->getItemDefinition(item->mDefinitionId);
        const CreatureSkillTree::TypeInfo type = curCreature->getSkillTypeInfo();
        const std::vector<std::string> candidates = ItemAdvantages::wornMeshNames(baseName, quality,
            definition == nullptr ? std::string() : definition->getSlot(),
            definition == nullptr ? std::string() : definition->getPath(), !type.mGroup.empty() || !type.mFamily.empty());
        for(const std::string& candidate : candidates)
        {
            if(Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(candidate + ".mesh"))
            {
                meshName = candidate + ".mesh";
                break;
            }
        }
    }
    // A weapon whose model is not delivered yet (the rolling pin of the boss before its model package) is not shown
    if(!Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(meshName))
    {
        OD_LOG_WRN("The weapon model " + meshName + " of " + curCreature->getName() + " is not in the resources");
        return;
    }
    Ogre::Entity* weaponEntity = mSceneManager->createEntity(curWeapon->getOgreNamePrefix()
                                + hand + "_" + curCreature->getName(),
                                meshName);

    // The model shows its quality only by its make: no tint, no glow and no rim (plan DROP-ITEMS-ROSTER 11.8); the
    // quality colour is shown by the interface

    ent->attachObjectToBone(weaponBone->getName(), weaponEntity,
                            mount.mRotation, mount.mOffset);
    // A weapon model with the bone "Hang" (the body of the soul lantern below its handle) hangs straight down
    if(weaponEntity->hasSkeleton() && weaponEntity->getSkeleton()->hasBone(HANG_BONE))
    {
        weaponEntity->getSkeleton()->getBone(HANG_BONE)->setManuallyControlled(true);
        mHangingWeapons.insert(weaponEntity->getName());
    }
    // A guest that gets a weapon while it sits at a tavern table keeps it hidden like its other weapons
    CreatureCombatReactions::showWeaponsForClip(curCreature);
}

//! \brief Turns the bone "Hang" of every carried weapon model that has one so that its Y axis, along the hanging
//! part, points straight down in the world; once per frame, so the part keeps hanging whatever the hand does.
void RenderManager::updateHangingWeaponParts()
{
    for(std::set<std::string>::iterator it = mHangingWeapons.begin(); it != mHangingWeapons.end();)
    {
        if(!mSceneManager->hasEntity(*it))
        {
            it = mHangingWeapons.erase(it);
            continue;
        }

        Ogre::Entity* weapon = mSceneManager->getEntity(*it);
        ++it;
        if(!weapon->isAttached() || !weapon->hasSkeleton() || (weapon->getParentNode() == nullptr))
            continue;

        Ogre::Bone* hang = weapon->getSkeleton()->getBone(HANG_BONE);
        // The parent node of a model on a bone is its tag point; its derived orientation is the model's in the world
        const Ogre::Quaternion modelWorld = weapon->getParentNode()->_getDerivedOrientation();
        const Ogre::Node* hangParent = hang->getParent();
        const Ogre::Quaternion parentWorld = modelWorld *
            ((hangParent != nullptr) ? hangParent->_getDerivedOrientation() : Ogre::Quaternion::IDENTITY);
        const Ogre::Quaternion hangWorld = parentWorld * hang->getOrientation();
        const Ogre::Vector3 along = hangWorld * Ogre::Vector3::UNIT_Y;
        const Ogre::Quaternion turn = along.getRotationTo(Ogre::Vector3::NEGATIVE_UNIT_Z);
        hang->setOrientation(parentWorld.Inverse() * turn * hangWorld);
    }
}

//! \brief Uses the second material's seal only while a bag is merchant-owned stock.
void RenderManager::rrRefreshItemBag(ItemBagEntity* bag)
{
    if(bag == nullptr || bag->getItem() == nullptr)
        return;
    rrRefreshItemBagAppearance(bag, bag->getItem()->mQuality, bag->getItem()->mMerchantGoods);
}

//! \brief Applies identical quality material clones and seal visibility to every item-bag presentation.
//! The clone keeps the texture of the bag material, so the quality colour tints the textured bag (plan INGAME-QS-12 K10).
void RenderManager::rrRefreshItemBagAppearance(RenderedMovableEntity* bag, Quality quality, bool sealed)
{
    if(bag == nullptr)
        return;
    const std::string name = bag->getOgreNamePrefix() + bag->getName();
    if(!mSceneManager->hasEntity(name))
        return;
    Ogre::Entity* entity = mSceneManager->getEntity(name);
    static const std::array<Ogre::ColourValue, 4> TINTS = {{
        Ogre::ColourValue(138.0f/255.0f, 138.0f/255.0f, 138.0f/255.0f), Ogre::ColourValue(100.0f/255.0f, 230.0f/255.0f, 100.0f/255.0f),
        Ogre::ColourValue(62.0f/255.0f, 123.0f/255.0f, 1.0f), Ogre::ColourValue(166.0f/255.0f, 77.0f/255.0f, 1.0f)}};
    for(unsigned int index = 0; index < entity->getNumSubEntities(); ++index)
    {
        Ogre::SubEntity* sub = entity->getSubEntity(index);
        const std::string materialName = sub->getMaterialName();
        if(materialName == "ItemBagSealed")
        {
            sub->setVisible(sealed);
            continue;
        }
        const std::string tintedName = materialName + "_item_" + qualityName(quality);
        Ogre::MaterialPtr material = Ogre::MaterialManager::getSingleton().getByName(tintedName);
        if(material.isNull())
        {
            material = sub->getMaterial()->clone(tintedName);
            material->setDiffuse(TINTS.at(static_cast<size_t>(quality)));
            material->setAmbient(TINTS.at(static_cast<size_t>(quality)));
        }
        sub->setMaterial(material);
    }
}

//! \brief Removes the weapon model of the given hand from the creature and forgets its hanging part.
void RenderManager::rrDestroyWeapon(Creature* curCreature, const Weapon* curWeapon, const std::string& hand)
{
    std::string weaponEntityName = curWeapon->getOgreNamePrefix() + hand + "_" + curCreature->getName();
    mHangingWeapons.erase(weaponEntityName);
    if(mSceneManager->hasEntity(weaponEntityName))
    {
        Ogre::Entity* weaponEntity = mSceneManager->getEntity(weaponEntityName);
        weaponEntity->detachFromParent();
        mSceneManager->destroyEntity(weaponEntity);
    }
}

namespace
{
const std::string WORKER_TOOL_PREFIX = "WorkerTool_";
}

//! \brief A worker without a weapon in the right hand (a worker placed by a level file with "none") carries the model
//! of its own type's spawn weapon (WeaponSpawnR) on Weapon_R: the Ziv its ZivPick, the dwarf worker the DwarfPick of
//! its Pickaxe. Each model is set in the space of the Weapon_R bone of its own type, so the model of another type
//! would hang at a wrong size and place (the DwarfPick on the Ziv was twice as long as the ZivPick and about one and
//! a half times the height of the Ziv). A type without a spawn weapon model carries nothing.
void RenderManager::rrCreateWorkerTool(Creature* curCreature)
{
    const CreatureDefinition* definition = curCreature->getDefinition();
    if((definition == nullptr) || !definition->isWorker() || (curCreature->getWeaponR() != nullptr))
        return;

    const std::string toolName = WORKER_TOOL_PREFIX + curCreature->getName();
    if(mSceneManager->hasEntity(toolName))
        return;

    Ogre::Entity* ent = mSceneManager->getEntity(curCreature->getOgreNamePrefix() + curCreature->getName());
    Ogre::Skeleton* skeleton = ent->getSkeleton();
    // A worker model with a pick of its own (the bone "Pick" of the former Ziv model) needs no tool; the Ziv and
    // the dwarf worker of today have the bone for a weapon only
    if((skeleton == nullptr) || skeleton->hasBone("Pick") || !skeleton->hasBone("Weapon_R"))
        return;

    if(definition->getWeaponSpawnR() == "none")
        return;

    const Weapon* ownWeapon = curCreature->getGameMap()->getWeapon(definition->getWeaponSpawnR());
    if((ownWeapon == nullptr) || (ownWeapon->getMeshName() == "none"))
        return;

    const std::string toolMesh = ownWeapon->getMeshName();
    if(!Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(toolMesh))
        return;

    WeaponMount mount;
    if(!getWeaponMount(skeleton, "R", toolMesh, mount))
        return;

    Ogre::Entity* toolEntity = mSceneManager->createEntity(toolName, toolMesh);
    ent->attachObjectToBone(mount.mBoneName, toolEntity, mount.mRotation, mount.mOffset);
}

void RenderManager::rrDestroyWorkerTool(Creature* curCreature)
{
    const std::string toolName = WORKER_TOOL_PREFIX + curCreature->getName();
    if(!mSceneManager->hasEntity(toolName))
        return;

    Ogre::Entity* toolEntity = mSceneManager->getEntity(toolName);
    toolEntity->detachFromParent();
    mSceneManager->destroyEntity(toolEntity);
}

void RenderManager::rrCreateMapLight(MapLight* curMapLight, bool displayVisual)
{
    // Create the light and attach it to the lightSceneNode.
    std::string mapLightName = curMapLight->getOgreNamePrefix() + curMapLight->getName();
    Ogre::Light* light = mSceneManager->createLight(mapLightName + "_light");
    light->setDiffuseColour(curMapLight->getDiffuseColor());
    light->setSpecularColour(curMapLight->getSpecularColor());
    light->setAttenuation(curMapLight->getAttenuationRange(),
                          curMapLight->getAttenuationConstant(),
                          curMapLight->getAttenuationLinear(),
                          curMapLight->getAttenuationQuadratic());
    
    // Create the base node that the "flicker_node" and the mesh attach to.
    Ogre::SceneNode* mapLightNode = mLightSceneNode->createChildSceneNode(mapLightName + "_node");
    curMapLight->setEntityNode(mapLightNode);
    curMapLight->setParentSceneNode(mapLightNode->getParentSceneNode());
    mapLightNode->setPosition(curMapLight->getPosition());

    if (displayVisual)
    {
        // Create the MapLightIndicator mesh so the light can be drug around in the map editor.
        Ogre::Entity* lightEntity = mSceneManager->createEntity(mapLightName, "Lamp.mesh");
        mapLightNode->attachObject(lightEntity);
    }

    // Create the "flicker_node" which moves around randomly relative to
    // the base node.  This node carries the light itself.
    Ogre::SceneNode* flickerNode = mapLightNode->createChildSceneNode(mapLightName + "_flicker_node");
    flickerNode->attachObject(light);
    curMapLight->setFlickerNode(flickerNode);
}

void RenderManager::rrDestroyMapLight(MapLight* curMapLight)
{
    std::string mapLightName = curMapLight->getOgreNamePrefix() + curMapLight->getName();
    if (mSceneManager->hasLight(mapLightName + "_light"))
    {
        Ogre::Light* light = mSceneManager->getLight(mapLightName + "_light");
        Ogre::SceneNode* lightNode = mSceneManager->getSceneNode(mapLightName + "_node");
        Ogre::SceneNode* lightFlickerNode = mSceneManager->getSceneNode(mapLightName
                                            + "_flicker_node");
        lightFlickerNode->detachObject(light);
        mLightSceneNode->removeChild(lightNode);
        mSceneManager->destroyLight(light);

        if (mSceneManager->hasEntity(mapLightName))
        {
            Ogre::Entity* mapLightIndicatorEntity = mSceneManager->getEntity(
                mapLightName);
            lightNode->detachObject(mapLightIndicatorEntity);
        }
        mSceneManager->destroySceneNode(lightFlickerNode->getName());
        mSceneManager->destroySceneNode(lightNode->getName());
    }
}

void RenderManager::rrDestroyMapLightVisualIndicator(MapLight* curMapLight)
{
    std::string mapLightName = curMapLight->getOgreNamePrefix() + curMapLight->getName();
    if (mSceneManager->hasLight(mapLightName + "_light"))
    {
        Ogre::SceneNode* mapLightNode = mSceneManager->getSceneNode(mapLightName + "_node");
        std::string mapLightIndicatorName = mapLightName;
        if (mSceneManager->hasEntity(mapLightIndicatorName))
        {
            Ogre::Entity* mapLightIndicatorEntity = mSceneManager->getEntity(mapLightIndicatorName);
            mapLightNode->detachObject(mapLightIndicatorEntity);
            mSceneManager->destroyEntity(mapLightIndicatorEntity);
            //NOTE: This line throws an error complaining 'scene node not found' that should not be happening.
            //mSceneManager->destroySceneNode(node->getName());
        }
    }
}

void RenderManager::rrPickUpEntity(GameEntity* curEntity, Player* localPlayer)
{
    if(curEntity->getObjectType() == GameEntityType::creature)
    {
        clearCreatureDecay(static_cast<Creature*>(curEntity));
        removeCreatureTavernProps(static_cast<Creature*>(curEntity));
        mReactionClips.erase(curEntity->getName());
        removeClipProp(curEntity->getOgreNamePrefix() + curEntity->getName());
        removeCreatureCleaningBroom(static_cast<Creature*>(curEntity));
        cancelCreatureStep(static_cast<Creature*>(curEntity));
        cancelCreatureFeedingAnimation(static_cast<Creature*>(curEntity));
        cancelCreatureSleepAnimation(static_cast<Creature*>(curEntity));
        cancelCreatureDropAnimation(static_cast<Creature*>(curEntity));
    }

    Ogre::Entity* ent = mSceneManager->getEntity("keeperHandEnt");
    if(ent->hasAnimationState("Pickup"))
        mHandAnimationState = setEntityAnimation(ent, "Pickup", false);

    // Detach the entity from its scene node
    Ogre::SceneNode* curEntityNode = curEntity->getEntityNode();
    curEntity->setParentNodeDetachFlags(
        EntityParentNodeAttach::DETACH_PICKEDUP, true);

    // We make sure the creature will be rendered over the scene by adding it to the same render queue as the keeper hand (and
    // by clearing the depth buffer in ODFrameListener)
    changeRenderQueueRecursive(curEntityNode, OD_RENDER_QUEUE_ID_GUI);

    // Attach the creature to the hand scene node
    mHandKeeperNode->addChild(curEntityNode);
    // When something is picked up, we do a relative scale to allow to see bigger
    // things... bigger
    curEntityNode->scale(Ogre::Vector3::UNIT_SCALE * KEEPER_HAND_CREATURE_PICKED_SCALE);

    rrOrderHand(localPlayer);
}

void RenderManager::rrDropHand(GameEntity* curEntity, Player* localPlayer)
{
    Ogre::Entity* ent = mSceneManager->getEntity("keeperHandEnt");
    if(ent->hasAnimationState("Drop"))
        mHandAnimationState = setEntityAnimation(ent, "Drop", false);

    // Detach the entity from the "hand" scene node
    Ogre::SceneNode* curEntityNode = curEntity->getEntityNode();
    if(curEntityNode->getParentSceneNode() != nullptr)
        curEntityNode->getParentSceneNode()->removeChild(curEntityNode);

    // We put the creature back to the default render queue
    changeRenderQueueRecursive(curEntityNode, Ogre::RenderQueueGroupID::RENDER_QUEUE_MAIN);

    // Attach the creature from the creature scene node
    curEntity->setParentNodeDetachFlags(
        EntityParentNodeAttach::DETACH_PICKEDUP, false);
    Ogre::Vector3 position = curEntity->getPosition();
    if(curEntity->resizeMeshAfterDrop())
        curEntityNode->scale(Ogre::Vector3::UNIT_SCALE / KEEPER_HAND_CREATURE_PICKED_SCALE);

    if(!curEntity->getGameMap()->isInEditorMode() &&
       curEntity->getObjectType() == GameEntityType::creature)
    {
        Ogre::Vector3 dropStart = position;
        dropStart.z += KEEPER_HAND_WORLD_Z;
        curEntityNode->setPosition(dropStart);
        Creature* creature = static_cast<Creature*>(curEntity);
        mCreatureDropAnimations.push_back({creature, curEntityNode, dropStart,
            position, curEntityNode->getOrientation(), Ogre::Quaternion::IDENTITY,
            position, 0.0f, false, false});
    }
    else
    {
        curEntityNode->setPosition(position);
    }

    rrOrderHand(localPlayer);
}

void RenderManager::rrOrderHand(Player* localPlayer)
{
    // Move the other creatures in the player's hand to make room for the one just picked up.
    int i = 0;
    const std::vector<GameEntity*>& objectsInHand = localPlayer->getObjectsInHand();
    for (GameEntity* tmpEntity : objectsInHand)
    {
        Ogre::SceneNode* node = tmpEntity->getEntityNode();
        const bool creature = mHeldCreatureDisplayEnabled &&
            tmpEntity->getObjectType() == GameEntityType::creature;
        Ogre::SceneNode* parent = mHandKeeperNode;
        if(creature)
        {
            // Only the first held creature is shown in the hand; the others wait out of sight.
            parent = (i == 0) ? mHeldCreatureGrip : mHeldCreatureStorage;
        }
        if(node->getParentSceneNode() != parent)
        {
            if(node->getParentSceneNode() != nullptr)
                node->getParentSceneNode()->removeChild(node);
            parent->addChild(node);
        }
        Ogre::Vector3 pos;
        pos.x = static_cast<Ogre::Real>(i % 6 + 1) * KEEPER_HAND_CREATURE_PICKED_OFFSET;
        pos.y = static_cast<Ogre::Real>(i / 6) * KEEPER_HAND_CREATURE_PICKED_OFFSET;
        pos.z = 0;
        node->setPosition(creature ? Ogre::Vector3::ZERO : pos);
        ++i;
    }
    rrSetHandPose(mHandPose == "Point", mHandPose == "Dig", mHandPose == "Build");
    rrUpdateHeldCreature();
}

void RenderManager::rrEnableHeldCreatureDisplay(bool enabled, Player* localPlayer)
{
    mHeldCreatureDisplayEnabled = enabled;
    if(localPlayer != nullptr)
        rrOrderHand(localPlayer);
}

void RenderManager::rrUpdateHeldCreature()
{
    if(!mHeldCreatureDisplayEnabled || mHeldCreatureGrip->numChildren() == 0)
        return;

    Ogre::SceneNode* node = static_cast<Ogre::SceneNode*>(mHeldCreatureGrip->getChild(0));
    Ogre::Entity* creature = static_cast<Ogre::Entity*>(node->getAttachedObject(0));
    Ogre::Entity* hand = mSceneManager->getEntity("keeperHandEnt");
    hand->_updateAnimation();
    creature->_updateAnimation();

    Ogre::SkeletonInstance* skeleton = hand->getSkeleton();
    Ogre::Vector3 grip = (skeleton->getBone("Index3")->_getDerivedPosition() +
        skeleton->getBone("Thumb3")->_getDerivedPosition()) * 0.5f;
    Ogre::SceneNode* model = hand->getParentSceneNode();
    grip = model->getPosition() + model->getOrientation() * (model->getScale() * grip);

    const Ogre::AxisAlignedBox& bounds = creature->getMesh()->getBounds();
    Ogre::Vector3 attachment = bounds.getCenter();
    attachment.z = bounds.getMaximum().z;
    if(creature->hasSkeleton())
    {
        Ogre::SkeletonInstance* rig = creature->getSkeleton();
        for(unsigned short b = 0; b < rig->getNumBones(); ++b)
        {
            Ogre::Bone* bone = rig->getBone(b);
            std::string name = bone->getName();
            Ogre::StringUtil::toLowerCase(name);
            if(name == "head" || Ogre::StringUtil::endsWith(name, "_head"))
            {
                attachment = bone->_getDerivedPosition();
                attachment.z = (attachment.z + bounds.getMaximum().z) * 0.5f;
                break;
            }
        }
    }

    // The wrapper changes only the held view; the entity keeps its world orientation.
    const Ogre::Quaternion orientation(Ogre::Degree(-90.0f), Ogre::Vector3::UNIT_X);
    mHeldCreatureGrip->setOrientation(orientation * node->getOrientation().Inverse());
    mHeldCreatureGrip->setPosition(grip - orientation * (node->getScale() * attachment));
}

void RenderManager::rrRotateHand(Player* localPlayer)
{
    rrOrderHand(localPlayer);
}

void RenderManager::rrPitchAroundAxis(RenderedMovableEntity* renderedmovableGameEntity, Ogre::Degree dd)
{

    if(renderedmovableGameEntity->getEntityNode() == nullptr)
    {
        OD_LOG_ERR("Entity do not have node=" + renderedmovableGameEntity->getName());
        return;
    }

    Ogre::SceneNode* node = renderedmovableGameEntity->getEntityNode();
    node->pitch(dd);



}


void RenderManager::rrCreateCreatureVisualDebug(Creature* curCreature, Tile* curTile)
{
    if (curTile != nullptr && curCreature != nullptr)
    {
        std::stringstream tempSS;
        tempSS << "Vision_indicator_" << curCreature->getName() << "_"
            << curTile->getX() << "_" << curTile->getY();

        Ogre::Entity* visIndicatorEntity = mSceneManager->createEntity(tempSS.str(),
                                           "Cre_vision_indicator.mesh");
        Ogre::SceneNode* visIndicatorNode = mCreatureSceneNode->createChildSceneNode(tempSS.str()
                                            + "_node");
        visIndicatorNode->attachObject(visIndicatorEntity);
        visIndicatorNode->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(curTile->getX()),
                                                    static_cast<Ogre::Real>(curTile->getY()),
                                                    static_cast<Ogre::Real>(0)));
    }
}

void RenderManager::rrDestroyCreatureVisualDebug(Creature* curCreature, Tile* curTile)
{
    std::stringstream tempSS;
    tempSS << "Vision_indicator_" << curCreature->getName() << "_"
        << curTile->getX() << "_" << curTile->getY();
    if (mSceneManager->hasEntity(tempSS.str()))
    {
        Ogre::Entity* visIndicatorEntity = mSceneManager->getEntity(tempSS.str());
        Ogre::SceneNode* visIndicatorNode = mSceneManager->getSceneNode(tempSS.str() + "_node");
        
        visIndicatorNode->detachAllObjects();
        mSceneManager->destroyEntity(visIndicatorEntity);
        mSceneManager->destroySceneNode(visIndicatorNode);
    }
}

void RenderManager::rrCreateSeatVisionVisualDebug(int seatId, Tile* tile)
{
    if (tile != nullptr)
    {
        std::stringstream tempSS;
        tempSS << "Seat_Vision_indicator" << seatId << "_"
            << tile->getX() << "_" << tile->getY();

        Ogre::Entity* visIndicatorEntity = mSceneManager->createEntity(tempSS.str(),
                                           "Cre_vision_indicator.mesh");
        Ogre::SceneNode* visIndicatorNode = mCreatureSceneNode->createChildSceneNode(tempSS.str()
                                            + "_node");
        
        visIndicatorNode->attachObject(visIndicatorEntity);
        visIndicatorNode->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
                                                    static_cast<Ogre::Real>(tile->getY()),
                                                    static_cast<Ogre::Real>(0)));
    }
}

void RenderManager::rrDestroySeatVisionVisualDebug(int seatId, Tile* tile)
{
    std::stringstream tempSS;
    tempSS << "Seat_Vision_indicator" << seatId << "_"
        << tile->getX() << "_" << tile->getY();
    if (mSceneManager->hasEntity(tempSS.str()))
    {
        Ogre::Entity* visIndicatorEntity = mSceneManager->getEntity(tempSS.str());
        Ogre::SceneNode* visIndicatorNode = mSceneManager->getSceneNode(tempSS.str() + "_node");

        visIndicatorNode->detachAllObjects();
        mSceneManager->destroyEntity(visIndicatorEntity);
        mSceneManager->destroySceneNode(visIndicatorNode);
    }
}

//! \brief Selects the rendered clip and preserves a natural wake transition when gameplay returns to idle.
//! \brief Selects object clips, including corpse decay everywhere and the ghost flinch fallback.
//! \brief The particle systems of the cauldron's brew (particles/AlchemyLab.particle of the alchemy lab package): the
//! weak ones run all the time, the brewing ones only while the cauldron brews.
static const char* const CAULDRON_BREW_SYSTEMS[] = {"CauldronBrewBubbles", "CauldronBrewPops",
    "CauldronBrewBubblesBrewing", "CauldronBrewPopsBrewing"};
static const char* const CAULDRON_BREWING_SYSTEMS[] = {"CauldronBrewBubblesBrewing", "CauldronBrewPopsBrewing"};

void RenderManager::createCauldronBrewBubbles(Ogre::SceneNode* node, const std::string& objectName)
{
    for(const char* system : CAULDRON_BREW_SYSTEMS)
    {
        if(Ogre::ParticleSystemManager::getSingleton().getTemplate(system) == nullptr)
            continue;
        const std::string name = objectName + "_" + system;
        if(mSceneManager->hasParticleSystem(name))
            continue;
        Ogre::ParticleSystem* bubbles = mSceneManager->createParticleSystem(name, system);
        bubbles->setQueryFlags(0);
        bubbles->setCastShadows(false);
        node->attachObject(bubbles);
    }
    setCauldronBrewing(objectName, false);
}

void RenderManager::destroyCauldronBrewBubbles(const std::string& objectName)
{
    for(const char* system : CAULDRON_BREW_SYSTEMS)
    {
        const std::string name = objectName + "_" + system;
        if(!mSceneManager->hasParticleSystem(name))
            continue;
        Ogre::ParticleSystem* bubbles = mSceneManager->getParticleSystem(name);
        bubbles->detachFromParent();
        mSceneManager->destroyParticleSystem(bubbles);
    }
}

void RenderManager::setCauldronBrewing(const std::string& objectName, bool brewing)
{
    for(const char* system : CAULDRON_BREWING_SYSTEMS)
    {
        const std::string name = objectName + "_" + system;
        if(mSceneManager->hasParticleSystem(name))
            mSceneManager->getParticleSystem(name)->setEmitting(brewing);
    }
}

void RenderManager::rrSetObjectAnimationState(MovableGameEntity* curAnimatedObject, const std::string& animation, bool loop)
{
    std::string objectName = curAnimatedObject->getOgreNamePrefix()
        + curAnimatedObject->getName();
    if (!mSceneManager->hasEntity(objectName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);

    // The cauldron's brew bubbles strongly while it brews (its Triggered clip loops), weakly at rest
    if(curAnimatedObject->getMeshName() == "Cauldron")
        setCauldronBrewing(objectName, (animation == "Triggered") && loop);

    // The hatchery poses are procedural motion on top of the walk or idle animation
    std::string poseAnimation = animation;
    if(curAnimatedObject->getObjectType() == GameEntityType::chickenEntity)
    {
        const bool isPose = ChickenPose::isPose(animation);
        rrSetChickenPose(static_cast<ChickenEntity*>(curAnimatedObject), isPose ? animation : std::string());
        if(isPose)
            poseAnimation = ChickenPose::skeletonAnimation(animation);
    }

    // Can't animate entities without skeleton
    if (!objectEntity->hasSkeleton())
        return;

    std::string anim = poseAnimation;
    if((animation == "SpaSit") || (animation == "SpaStand") || (animation == "SpaWade") ||
       (animation == "SpaStepIn") || (animation == "SpaStepOut"))
        prepareSpaAnimation(objectEntity, animation);
    if(curAnimatedObject->getObjectType() == GameEntityType::chickenEntity)
    {
        // The hatchery animals have clips for crowing, running and peeping, the plain walk and idle clips stay for
        // skeletons without them
        const bool isChick = static_cast<ChickenEntity*>(curAnimatedObject)->getKind() == ChickenKind::chick;
        const std::string clip = ChickenPose::skeletonClip(animation, isChick);
        if(!clip.empty() && objectEntity->getSkeleton()->hasAnimation(clip))
        {
            anim = clip;
            // Laying and fluttering play once, the pose ends with the clip
            if(ChickenPose::isOneShotClip(clip))
                loop = false;
        }
    }
    if(anim == "Scared" && !objectEntity->hasAnimationState(anim))
        anim = EntityAnimation::idle_anim;
    Creature* dropCreature = nullptr;
    if(curAnimatedObject->getObjectType() == GameEntityType::creature)
        dropCreature = static_cast<Creature*>(curAnimatedObject);

    if(dropCreature != nullptr)
    {
        cancelCreatureSeatBlend(dropCreature);
        clearCreatureDecay(dropCreature);
        updateCreatureTavernProps(dropCreature, anim);
        // Stepping onto a toilet seat (RelievePit, or Relieve) or getting off it changes the height the creature is
        // drawn at
        if((animation == EntityAnimation::relieve_pit_anim) || (animation == EntityAnimation::relieve_anim) ||
           (mSteppingCreatures.count(dropCreature) != 0))
            updateCreatureStep(dropCreature);
    }
    // The sniffing of a creature has no clip of its own: it stands (idle clip), the reaction shows the sniffing
    if((anim == EntityAnimation::sniff_anim) && (dropCreature != nullptr))
        anim = EntityAnimation::idle_anim;
    if(anim == EntityAnimation::rot_anim && dropCreature != nullptr)
    {
        // Transport must end in a corpse pose, never replay a standing idle.
        cancelCreatureDropAnimation(dropCreature);
        rrSetObjectAnimationState(dropCreature, EntityAnimation::drop_anim, false);
        Ogre::AnimationState* state = dropCreature->getAnimationState();
        if(state != nullptr)
        {
            state->setLoop(false);
            state->setTimePosition(state->getLength());
            const Ogre::Real duration = std::max(1.0f,
                static_cast<float>(ConfigManager::getSingleton().getCorpseDecaySeconds() * ODApplication::turnsPerSecond));
            dropCreature->setAnimationState(setEntityAnimation(objectEntity,
                createCreatureDecayAnimation(objectEntity, state->getAnimationName(), duration), false));
        }
        const std::string effectName = objectName + "_decay";
        std::vector<Ogre::MaterialPtr>& materials = mCreatureDecayMaterials[dropCreature];
        for(unsigned int sub = 0; sub < objectEntity->getNumSubEntities(); ++sub)
        {
            Ogre::SubEntity* part = objectEntity->getSubEntity(sub);
            materials.push_back(part->getMaterial());
            part->setMaterial(part->getMaterial()->clone(effectName + "_material_" + Helper::toString(sub)));
        }
        setCreatureDecayProgress(objectEntity, 0.0f);
        Ogre::ParticleSystem* swarm = mSceneManager->createParticleSystem(effectName, "CorpseDecay");
        swarm->setCastShadows(false);
        swarm->setQueryFlags(0);
        Ogre::SceneNode* node = mCreatureSceneNode->createChildSceneNode(effectName + "_node",
            dropCreature->getPosition() + Ogre::Vector3(0, 0, CORPSE_SWARM_HEIGHT));
        node->attachObject(swarm);
        return;
    }

    if(dropCreature != nullptr)
    {
        if((anim == EntityAnimation::idle_anim) && startCreatureWakeAnimation(dropCreature, objectEntity))
            return;
        if(anim == EntityAnimation::sleep_anim || anim == EntityAnimation::eat_chicken_anim || anim == EntityAnimation::getup_anim)
            cancelCreatureStep(dropCreature);
        cancelCreatureSleepAnimation(dropCreature);
        cancelCreatureFeedingAnimation(dropCreature);
    }
    if(anim == EntityAnimation::sleep_anim && dropCreature != nullptr)
    {
        startCreatureSleepAnimation(dropCreature, objectEntity);
        return;
    }
    if(anim == EntityAnimation::eat_chicken_anim && dropCreature != nullptr)
    {
        startCreatureFeedingAnimation(dropCreature, objectEntity);
        return;
    }

    if(anim == EntityAnimation::getup_anim && dropCreature != nullptr)
    {
        startCreatureGetUpAnimation(dropCreature);
        return;
    }

    if(anim == EntityAnimation::ranged_attack_anim && dropCreature != nullptr)
    {
        // Authored ranged poses must not receive the melee strike deformation.
        anim = EntityAnimation::attack_anim;
        for(const char* cast : {"Cast", "CastSpell", "castMagicWeak"})
        {
            if(objectEntity->getSkeleton()->hasAnimation(cast))
            {
                anim = cast;
                break;
            }
        }
    }
    else if(anim == EntityAnimation::combat_attack_anim && dropCreature != nullptr)
    {
        std::vector<std::string> attackVariants;
        for(const char* variant : {"Attack1", "Attack2", "Attack3",
            "AttackOneHand", "AttackTwoHands"})
        {
            if(objectEntity->getSkeleton()->hasAnimation(variant))
                attackVariants.push_back(variant);
        }
        if(attackVariants.empty())
            anim = EntityAnimation::attack_anim;
        else
        {
            uint32_t& nextVariant = mCreatureAttackVariants[dropCreature];
            anim = attackVariants[nextVariant % attackVariants.size()];
            // A creature with a sword cuts from above, from the side and thrusts in turn
            const bool humanoid = getCombatMotion(objectEntity->getMesh()->getName()) == CombatMotion::humanoid;
            // A creature with an attack weapon in each hand strikes with the arms in turn (client side only,
            // the counter is per creature and nothing of it reaches the server or the timing)
            uint32_t twoWeaponMode = TwoWeaponStrike::MODE_ALTERNATE;
            Ogre::Real twoWeaponStrength = 1.0f;
            if(CreatureReactions::getSingletonPtr() != nullptr)
            {
                twoWeaponMode = CreatureReactions::getSingleton().getConfig().getTwoWeaponMode();
                twoWeaponStrength = static_cast<Ogre::Real>(
                    CreatureReactions::getSingleton().getConfig().getTwoWeaponArmStrength());
            }
            const bool twoWeapons = humanoid && (twoWeaponMode != TwoWeaponStrike::MODE_OFF) &&
                CreatureCombatReactions::carriesTwoAttackWeapons(dropCreature);
            const int blow = (humanoid && (twoWeapons || CreatureCombatReactions::carriesSword(dropCreature))) ?
                static_cast<int>(nextVariant % COMBAT_SWORD_BLOW_COUNT) + COMBAT_BLOW_FROM_ABOVE : COMBAT_BLOW_PLAIN;
            uint32_t& nextSide = mCreatureAttackSides[dropCreature];
            const bool leftHand = twoWeapons && TwoWeaponStrike::isLeftBlow(twoWeaponMode, nextSide);
            if(twoWeapons)
                ++nextSide;
            mCreatureLastBlowLeft[dropCreature] = leftHand;
            anim = createCreatureCombatAttack(objectEntity, anim, (nextVariant % 2) != 0, blow, leftHand,
                twoWeapons ? twoWeaponStrength : 1.0f);
            ++nextVariant;
        }
    }

    // The Lich bursts while it stands (its own Die clip), so it never gets the lying-down fallback on death.
    if(anim == EntityAnimation::die_anim && dropCreature != nullptr &&
       needsCreatureDropFallback(objectEntity) &&
       !(objectEntity->getMesh()->getName() == "lich.mesh" && objectEntity->getSkeleton()->hasAnimation(anim)))
    {
        cancelCreatureDropAnimation(dropCreature);
        Ogre::SceneNode* node = dropCreature->getEntityNode();
        const Ogre::Vector3 position = node->getPosition();
        const Ogre::Quaternion standingOrientation = node->getOrientation();
        const Ogre::Quaternion lieOrientation = standingOrientation *
            Ogre::Quaternion(Ogre::Degree(CREATURE_LIE_PITCH_DEGREES), Ogre::Vector3::UNIT_X);
        const Ogre::Real minZ = getLowestBoundingBoxZ(objectEntity, lieOrientation, node->getScale());
        Ogre::Vector3 liePosition = position;
        liePosition.z -= minZ;
        mCreatureDropAnimations.push_back({dropCreature, node, position,
            position, standingOrientation, lieOrientation, liePosition,
            0.0f, true, true});
        Ogre::AnimationState* animState = setEntityAnimation(objectEntity,
            EntityAnimation::idle_anim, true);
        curAnimatedObject->setAnimationState(animState);
        return;
    }

    if(anim == EntityAnimation::die_anim && dropCreature != nullptr && objectEntity->getSkeleton()->hasAnimation(anim))
        startCreatureDeathVariant(dropCreature, objectEntity);

    if(anim == EntityAnimation::drop_anim && dropCreature != nullptr)
    {
        cancelCreatureGetUpAnimation(dropCreature);
        restoreCreatureGroundPose(dropCreature);
        for(CreatureDropAnimation& dropAnimation : mCreatureDropAnimations)
        {
            if(dropAnimation.mCreature != dropCreature)
                continue;

            dropAnimation.mLieOnGround = true;
            dropAnimation.mUseFallbackLie = needsCreatureDropFallback(objectEntity);
            if(dropAnimation.mUseFallbackLie)
            {
                dropAnimation.mLieOrientation = dropAnimation.mStartOrientation *
                    Ogre::Quaternion(Ogre::Degree(CREATURE_LIE_PITCH_DEGREES), Ogre::Vector3::UNIT_X);
                const Ogre::Real minZ = getLowestBoundingBoxZ(objectEntity,
                    dropAnimation.mLieOrientation, dropAnimation.mNode->getScale());
                dropAnimation.mLiePosition = dropAnimation.mEnd;
                dropAnimation.mLiePosition.z -= minZ;
            }
            anim = EntityAnimation::idle_anim;
            loop = true;
            break;
        }

        if(anim == EntityAnimation::drop_anim)
        {
            if(needsCreatureDropFallback(objectEntity))
            {
                Ogre::SceneNode* node = dropCreature->getEntityNode();
                const Ogre::Quaternion standingOrientation = node->getOrientation();
                const Ogre::Quaternion lieOrientation = standingOrientation *
                    Ogre::Quaternion(Ogre::Degree(CREATURE_LIE_PITCH_DEGREES), Ogre::Vector3::UNIT_X);
                const Ogre::Real minZ = getLowestBoundingBoxZ(objectEntity,
                    lieOrientation, node->getScale());
                Ogre::Vector3 position = node->getPosition();
                const Ogre::Real standingZ = position.z;
                position.z -= minZ;
                node->setOrientation(lieOrientation);
                node->setPosition(position);
                mCreatureGroundPoses.push_back({dropCreature, node,
                    standingOrientation, standingZ});
            }
            setCreatureDropGroundAnimation(dropCreature);
            return;
        }
    }
    else if(dropCreature != nullptr)
    {
        cancelCreatureGetUpAnimation(dropCreature);
        restoreCreatureGroundPose(dropCreature);
        for(CreatureDropAnimation& dropAnimation : mCreatureDropAnimations)
        {
            if(dropAnimation.mCreature != dropCreature)
                continue;
            dropAnimation.mLieOnGround = false;
            if(dropAnimation.mUseFallbackLie)
            {
                dropAnimation.mNode->setOrientation(dropAnimation.mStartOrientation);
                dropAnimation.mUseFallbackLie = false;
            }
            break;
        }
    }

    // The worker that pulls a hurt creature and the creature that is pulled have clips of their own
    bool freezeOnLastFrame = false;
    if((dropCreature != nullptr) && ((anim == EntityAnimation::drag_anim) || (anim == EntityAnimation::dragged_anim)))
        anim = chooseDragClip(objectEntity, anim == EntityAnimation::dragged_anim, freezeOnLastFrame);

    // A creature that carries something walks with raised arms when the skeleton has the clip. The entity state
    // stays Walk, so the speed factors of the walk clip (tired, badly hurt) apply unchanged
    if((dropCreature != nullptr) && (anim == EntityAnimation::walk_anim) && dropCreature->getClientCarrying() &&
       objectEntity->getSkeleton()->hasAnimation(EntityAnimation::carry_walk_anim))
    {
        anim = EntityAnimation::carry_walk_anim;
    }
    // A badly hurt creature limps when the skeleton has the clip. Carrying wins (CarryWalk is chosen above).
    // Same clip length as Walk and the same entity state, so the speed factors stay as they are
    else if((dropCreature != nullptr) && (anim == EntityAnimation::walk_anim) && dropCreature->isLowHealthWalking() &&
       objectEntity->getSkeleton()->hasAnimation(EntityAnimation::walk_hurt_anim))
    {
        anim = EntityAnimation::walk_hurt_anim;
    }
    // A drunk creature staggers when the skeleton has the clip (same length as Walk, same entity state)
    else if((dropCreature != nullptr) && (anim == EntityAnimation::walk_anim) && dropCreature->isStaggering() &&
       objectEntity->getSkeleton()->hasAnimation(EntityAnimation::stagger_anim))
    {
        anim = EntityAnimation::stagger_anim;
    }
    // A creature with a hangover holds its head when it stands, if the skeleton has the clip
    else if((dropCreature != nullptr) && (anim == EntityAnimation::idle_anim) && dropCreature->isHungover() &&
       objectEntity->getSkeleton()->hasAnimation(EntityAnimation::hangover_anim))
    {
        anim = EntityAnimation::hangover_anim;
    }

    // Handle the case where this entity does not have the requested animation.
    while (!objectEntity->getSkeleton()->hasAnimation(anim))
    {
        // Try to change the unexisting animation to a close existing one.
        if (anim == EntityAnimation::sleep_anim)
        {
            anim = EntityAnimation::die_anim;
            continue;
        }
        else if (anim == EntityAnimation::die_anim)
        {
            anim = EntityAnimation::idle_anim;
            break;
        }

        if (anim == EntityAnimation::flee_anim)
        {
            anim = EntityAnimation::walk_anim;
        }
        else if (anim == EntityAnimation::clean_anim)
        {
            // A skeleton without the cleaning clip wipes with the claim clip
            anim = EntityAnimation::claim_anim;
        }
        else if (anim == EntityAnimation::dig_anim || anim == EntityAnimation::claim_anim)
        {
            anim = EntityAnimation::attack_anim;
        }
        else if (anim == EntityAnimation::sit_drink_anim)
        {
            // A skeleton without the seated tavern clips plays the matching standing clip
            anim = EntityAnimation::drink_anim;
        }
        else if (anim == EntityAnimation::sit_slap_anim)
        {
            anim = EntityAnimation::slap_anim;
        }
        else if (anim == EntityAnimation::sit_armwrestle_anim)
        {
            anim = EntityAnimation::armwrestle_anim;
        }
        else if (anim == EntityAnimation::sit_dice_anim)
        {
            anim = EntityAnimation::dice_anim;
        }
        else if ((anim == EntityAnimation::sit_armwrestle_win_anim) || (anim == EntityAnimation::sit_armwrestle_lose_anim))
        {
            // A seated skeleton without its outcome clip goes on with the looped game clip, as before the outcome clips;
            // a skeleton without the seated clips plays the standing outcome clip
            if (objectEntity->getSkeleton()->hasAnimation(EntityAnimation::sit_armwrestle_anim))
            {
                anim = EntityAnimation::sit_armwrestle_anim;
                loop = true;
            }
            else if (anim == EntityAnimation::sit_armwrestle_win_anim)
                anim = EntityAnimation::armwrestle_win_anim;
            else
                anim = EntityAnimation::armwrestle_lose_anim;
        }
        else if ((anim == EntityAnimation::armwrestle_win_anim) || (anim == EntityAnimation::armwrestle_lose_anim))
        {
            // Without the standing outcome clip the game clip goes on looped (SitArmWrestle, then ArmWrestle)
            anim = EntityAnimation::sit_armwrestle_anim;
            loop = true;
        }
        else if ((anim == EntityAnimation::sit_dice_win_anim) || (anim == EntityAnimation::sit_dice_lose_anim))
        {
            // Without the outcome clip the dice clip goes on looped (SitDice, then Dice)
            anim = EntityAnimation::sit_dice_anim;
            loop = true;
        }
        else if (anim == EntityAnimation::sit_slapped_anim || anim == EntityAnimation::sit_slumped_anim)
        {
            anim = EntityAnimation::sit_anim;
        }
        else if (anim == EntityAnimation::armwrestle_anim || anim == EntityAnimation::slap_anim)
        {
            // A skeleton without the tavern game clips plays its attack clip
            anim = EntityAnimation::attack_anim;
        }
        else if (anim == EntityAnimation::beam_anim || anim == EntityAnimation::throw_anim ||
                 anim == EntityAnimation::empty_anim)
        {
            // A hunter skeleton without the ghost hunting clips plays its attack clip
            anim = EntityAnimation::attack_anim;
        }
        else if (anim == EntityAnimation::stare_anim || anim == EntityAnimation::fire_breath_anim ||
                 anim == EntityAnimation::monologue_anim || anim == EntityAnimation::last_will_anim ||
                 anim == EntityAnimation::dead_hand_anim || anim == EntityAnimation::feud_anim)
        {
            // A boss skeleton without the clips of its abilities (its fallback model) plays its attack clip
            anim = EntityAnimation::attack_anim;
        }
        else if (anim == EntityAnimation::relieve_pit_anim)
        {
            // A skeleton without the clip over the hole of a toilet seat squats as on the floor (then Idle)
            anim = EntityAnimation::relieve_anim;
        }
        else if (anim == EntityAnimation::knockedout_anim)
        {
            // A skeleton without the knocked-out clip lies like a creature that is pulled to its bed (then Idle)
            anim = EntityAnimation::dragged_anim;
        }
        else
        {
            // Drink, Dice, Hangover and GetUp without a clip, and everything else, play Idle
            anim = EntityAnimation::idle_anim;
            break;
        }
    }

    if (!objectEntity->getSkeleton()->hasAnimation(anim))
        return;

    Ogre::AnimationState* previousState = curAnimatedObject->getAnimationState();
    Ogre::AnimationState* animState = setEntityAnimation(objectEntity, anim, loop && !freezeOnLastFrame);
    if(freezeOnLastFrame)
        animState->setTimePosition(animState->getLength());
    curAnimatedObject->setAnimationState(animState);

    // The infirmary shaman holds her herbs while she smells at them and her rattle while she shakes it, and a bucket
    // stands before her feet while she trips over it; the innkeeper holds his jug while he pours; a tavern guest shakes
    // and throws two dice in its dice outcome clips
    if(isClipWithProp(anim) ||
       ((previousState != nullptr) && isClipWithProp(previousState->getAnimationName())))
        updateClipProp(objectName, anim);

    // A seated guest shows no attached weapon: a sword or a staff in the hand would reach through the table. A drinking
    // guest neither: the mug sits on the same hand bone (decision 863). Nor a creature that lies, sleeps, bathes, relieves
    // itself, vomits, dances, cheers, stretches or throws (EntityAnimation::hidesWeaponsAtRest)
    if((dropCreature != nullptr) &&
       (EntityAnimation::hidesWeapons(anim) != ((previousState != nullptr) && EntityAnimation::hidesWeapons(previousState->getAnimationName()))))
        CreatureCombatReactions::showWeaponsForClip(dropCreature);

    // A worker that sweeps (the clip it really plays, a skeleton without Clean wipes with Claim) holds the broom and puts
    // its own tool away; the next clip gives the tool back (INGAME-QS-10 K26)
    if((dropCreature != nullptr) &&
       (EntityAnimation::holdsBroom(anim) != ((previousState != nullptr) && EntityAnimation::holdsBroom(previousState->getAnimationName()))))
    {
        updateCreatureCleaningBroom(dropCreature);
        CreatureCombatReactions::showWeaponsForClip(dropCreature);
    }

    // Sitting down and getting up blend the body from the one pose into the other; the old clip holds still meanwhile.
    // Bending over into the looping RelievePit and straightening up out of it blend the same way, slower
    const bool seatChange = (previousState != nullptr) &&
        (EntityAnimation::isSeatClip(previousState->getAnimationName()) != EntityAnimation::isSeatClip(anim));
    const bool bendChange = (previousState != nullptr) &&
        (EntityAnimation::isBentOverClip(previousState->getAnimationName()) != EntityAnimation::isBentOverClip(anim));
    if((dropCreature != nullptr) && (previousState != nullptr) && (previousState != animState) && !freezeOnLastFrame &&
       (seatChange || bendChange))
    {
        previousState->setEnabled(true);
        previousState->setWeight(1.0f);
        animState->setWeight(0.0f);
        const Ogre::Real duration = bendChange ? CREATURE_BEND_BLEND_DURATION : CREATURE_SEAT_BLEND_DURATION;
        mCreatureSeatBlends.push_back({dropCreature, previousState, animState, 0.0f, duration});
    }
}

void RenderManager::cancelCreatureSeatBlend(Creature* creature)
{
    for(std::vector<CreatureSeatBlend>::iterator it = mCreatureSeatBlends.begin(); it != mCreatureSeatBlends.end();)
    {
        if(it->mCreature != creature)
        {
            ++it;
            continue;
        }

        it->mFrom->setEnabled(false);
        it->mTo->setWeight(1.0f);
        it = mCreatureSeatBlends.erase(it);
    }
}

void RenderManager::updateCreatureSeatBlends(Ogre::Real timeSinceLastFrame)
{
    for(std::vector<CreatureSeatBlend>::iterator it = mCreatureSeatBlends.begin(); it != mCreatureSeatBlends.end();)
    {
        // Another clip took over without passing rrSetObjectAnimationState: it keeps its own weights. A drink clip that
        // faded out kept its mug for the blend (updateCreatureTavernProps); it goes with the blend
        if(it->mCreature->getAnimationState() != it->mTo)
        {
            const Ogre::AnimationState* current = it->mCreature->getAnimationState();
            if(EntityAnimation::isDrinkClip(it->mFrom->getAnimationName()) &&
               ((current == nullptr) || !EntityAnimation::isDrinkClip(current->getAnimationName())))
                removeCreatureTavernMug(it->mCreature);
            it = mCreatureSeatBlends.erase(it);
            continue;
        }

        it->mElapsed += timeSinceLastFrame;
        const Ogre::Real phase = std::min(it->mElapsed / it->mDuration, 1.0f);
        const Ogre::Real weight = phase * phase * (3.0f - 2.0f * phase);
        it->mFrom->setWeight(1.0f - weight);
        it->mTo->setWeight(weight);
        if(phase < 1.0f)
        {
            ++it;
            continue;
        }

        it->mFrom->setEnabled(false);
        if(EntityAnimation::isDrinkClip(it->mFrom->getAnimationName()) && !EntityAnimation::isDrinkClip(it->mTo->getAnimationName()))
            removeCreatureTavernMug(it->mCreature);
        it = mCreatureSeatBlends.erase(it);
    }
}

bool RenderManager::rrHasObjectClip(MovableGameEntity* animatedObject, const std::string& clip, bool& entityFound)
{
    std::string objectName = animatedObject->getOgreNamePrefix() + animatedObject->getName();
    entityFound = mSceneManager->hasEntity(objectName);
    if(!entityFound)
        return false;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    return objectEntity->hasSkeleton() && objectEntity->getSkeleton()->hasAnimation(clip);
}

void RenderManager::cancelCreatureDropAnimation(Creature* creature)
{
    cancelCreatureGetUpAnimation(creature);
    for(std::vector<CreatureDropAnimation>::iterator it = mCreatureDropAnimations.begin(); it != mCreatureDropAnimations.end();)
    {
        if(it->mCreature == creature)
        {
            it->mNode->setOrientation(it->mStartOrientation);
            Ogre::Vector3 position = it->mNode->getPosition();
            position.z = it->mEnd.z;
            it->mNode->setPosition(position);
            it = mCreatureDropAnimations.erase(it);
        }
        else
            ++it;
    }
    restoreCreatureGroundPose(creature);
}

void RenderManager::cancelCreatureGetUpAnimation(Creature* creature)
{
    for(std::vector<CreatureGetUpAnimation>::iterator it = mCreatureGetUpAnimations.begin(); it != mCreatureGetUpAnimations.end();)
    {
        if(it->mCreature != creature)
        {
            ++it;
            continue;
        }

        it->mNode->setOrientation(it->mEndOrientation);
        it->mNode->setPosition(it->mEndPosition);
        it = mCreatureGetUpAnimations.erase(it);
    }
}

void RenderManager::startCreatureGetUpAnimation(Creature* creature)
{
    cancelCreatureGetUpAnimation(creature);
    const std::string objectName = creature->getOgreNamePrefix() + creature->getName();
    if(!mSceneManager->hasEntity(objectName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    if(!objectEntity->hasSkeleton())
        return;

    Ogre::SceneNode* node = creature->getEntityNode();
    Ogre::Quaternion startOrientation = node->getOrientation();
    Ogre::Quaternion endOrientation = startOrientation;
    Ogre::Vector3 startPosition = node->getPosition();
    Ogre::Vector3 endPosition = startPosition;
    Ogre::AnimationState* animationState = nullptr;
    const bool useFallback = needsCreatureDropFallback(objectEntity);
    if(useFallback)
    {
        bool foundGroundPose = false;
        for(std::vector<CreatureGroundPose>::iterator it = mCreatureGroundPoses.begin(); it != mCreatureGroundPoses.end(); ++it)
        {
            if(it->mCreature != creature)
                continue;

            endOrientation = it->mStandingOrientation;
            endPosition.z = it->mStandingZ;
            mCreatureGroundPoses.erase(it);
            foundGroundPose = true;
            break;
        }
        if(!foundGroundPose)
        {
            creature->setAnimationState(EntityAnimation::idle_anim, true);
            return;
        }
    }
    else
    {
        animationState = setEntityAnimation(objectEntity,
            EntityAnimation::die_anim, false);
        animationState->setTimePosition(animationState->getLength());
        creature->setAnimationState(animationState);
    }

    mCreatureGetUpAnimations.push_back({creature, node, animationState,
        startOrientation, endOrientation, startPosition, endPosition,
        0.0f, useFallback});
}

void RenderManager::restoreCreatureGroundPose(Creature* creature)
{
    for(std::vector<CreatureGroundPose>::iterator it = mCreatureGroundPoses.begin(); it != mCreatureGroundPoses.end();)
    {
        if(it->mCreature != creature)
        {
            ++it;
            continue;
        }

        it->mNode->setOrientation(it->mStandingOrientation);
        Ogre::Vector3 position = it->mNode->getPosition();
        position.z = it->mStandingZ;
        it->mNode->setPosition(position);
        it = mCreatureGroundPoses.erase(it);
    }
}

void RenderManager::setCreatureDropGroundAnimation(Creature* creature)
{
    const std::string objectName = creature->getOgreNamePrefix() + creature->getName();
    if(!mSceneManager->hasEntity(objectName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    if(!objectEntity->hasSkeleton())
        return;

    std::string animation = needsCreatureDropFallback(objectEntity) ?
        EntityAnimation::sleep_anim : EntityAnimation::die_anim;
    if(!objectEntity->getSkeleton()->hasAnimation(animation))
        animation = EntityAnimation::sleep_anim;
    if(!objectEntity->getSkeleton()->hasAnimation(animation))
        animation = EntityAnimation::idle_anim;

    // A body that lies on the ground never loops a clip (a looping idle clip made corpses move for ever, decision 687)
    Ogre::AnimationState* animationState = setEntityAnimation(objectEntity,
        animation, false);
    creature->setAnimationState(animationState);
}

void RenderManager::rrCreateCreatureCombatImpact(Creature* creature,
    bool weaponClash, bool bodyDamage, const Ogre::Vector3& attackerPosition)
{
    if(creature == nullptr || creature->getEntityNode() == nullptr)
        return;

    for(std::vector<CreatureCombatReaction>::iterator it = mCreatureCombatReactions.begin();
        it != mCreatureCombatReactions.end();)
    {
        if(it->mCreature != creature)
        {
            ++it;
            continue;
        }
        it->mAnimation->setEnabled(false);
        it->mEntity->getSkeleton()->setBlendMode(it->mPreviousBlendMode);
        it = mCreatureCombatReactions.erase(it);
    }
    Ogre::SceneNode* creatureNode = creature->getEntityNode();
    Ogre::Entity* entity = mSceneManager->getEntity(creature->getOgreNamePrefix() + creature->getName());
    Ogre::Vector3 localDirection = creatureNode->getOrientation().Inverse() *
        (creature->getPosition() - attackerPosition);
    Ogre::AnimationState* reaction = createCreatureCombatReaction(entity, !bodyDamage, weaponClash, localDirection);
    mCreatureCombatReactions.push_back({creature, entity, reaction, entity->getSkeleton()->getBlendMode()});
    entity->getSkeleton()->setBlendMode(Ogre::ANIMBLEND_CUMULATIVE);
    reaction->setTimePosition(0);
    reaction->setLoop(false);
    reaction->setWeight(1);
    reaction->setEnabled(true);

    Ogre::Vector3 effectPosition = creature->getPosition();
    effectPosition.z += std::max(0.12f, std::min(0.9f, entity->getBoundingBox().getSize().z * creatureNode->getScale().z * 0.45f));
    Ogre::Vector3 impactDirection = effectPosition - attackerPosition;
    impactDirection.z = 0.2f;
    if(!impactDirection.isZeroLength())
        impactDirection.normalise();

    const bool bloodEnabled = bodyDamage &&
        ConfigManager::getSingleton().getGameValue(
            Config::BLOOD_EFFECTS, "Yes", false) == "Yes";
    for(const std::string& particleScript : std::vector<std::string>{
        weaponClash ? "CombatSparks" : "",
        bloodEnabled ? "CombatBlood" : ""})
    {
        if(particleScript.empty())
            continue;

        const std::string effectName = "CreatureCombatImpact_" +
            Helper::toString(++mCreatureCombatEffectNumber);
        Ogre::SceneNode* effectNode = mCreatureSceneNode->createChildSceneNode(
            effectName + "_node", effectPosition);
        if(!impactDirection.isZeroLength())
        {
            effectNode->setOrientation(
                Ogre::Vector3::UNIT_Y.getRotationTo(impactDirection));
        }
        Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(
            effectName + "_particle", particleScript);
        particleSystem->setVisibilityFlags(CullingType::SHOW_ALL);
        effectNode->attachObject(particleSystem);
        mCreatureCombatImpactEffects.push_back({creature, effectNode,
            particleSystem, CREATURE_COMBAT_IMPACT_DURATION});
    }
}

void RenderManager::startCreatureFeedingAnimation(Creature* creature, Ogre::Entity* entity)
{
    cancelCreatureDropAnimation(creature);
    clearCreatureCombatEffects(creature);
    const std::string& mesh = entity->getMesh()->getName();
    CreatureFeedingStyle style = CreatureFeedingStyle::humanoid;
    if(mesh == "CaveHornet.mesh")
        style = CreatureFeedingStyle::peck;
    else if(mesh == "Dragon.mesh" || mesh == "Troll.mesh" || mesh == "PitDemon.mesh")
        style = CreatureFeedingStyle::heavy;
    else if(mesh == "Lizardman.mesh")
        style = CreatureFeedingStyle::lunge;
    else if(mesh == "lich.mesh" || mesh == "Wizard.mesh" || mesh == "Cultist.mesh")
        style = CreatureFeedingStyle::magical;

    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    // Two clear bites for every creature, the times and angles are in the room configuration
    const ChickenMealSettings meal = getChickenMealSettings();
    const Ogre::Real duration = meal.mTotal;
    if(!skeleton->hasAnimation(EntityAnimation::eat_chicken_anim))
    {
        const Ogre::Animation* idle = skeleton->getAnimation(EntityAnimation::idle_anim);
        Ogre::Animation* feeding = skeleton->createAnimation(EntityAnimation::eat_chicken_anim, duration);
        for(unsigned short boneIndex = 0; boneIndex < skeleton->getNumBones(); ++boneIndex)
        {
            Ogre::Bone* bone = skeleton->getBone(boneIndex);
            const std::string& name = bone->getName();
            const bool head = name == "Head" || name == "head" || name == "crown" ||
                name == "slime_head";
            const bool jaw = name == "Jaw" || name == "jaws" || name == "Mouth" ||
                name == "JawL" || name == "JawR" || name == "Zahn_L" || name == "Zahn_R";
            const bool arm = style == CreatureFeedingStyle::humanoid &&
                (name == "forearm_l" || name == "forearm_r" || name == "LeftForeArm" ||
                 name == "RightForeArm" || name == "Forearm_L" || name == "Forearm_R" ||
                 name == "ForeArm_L" || name == "ForeArm_R" || name == "ArmLower.L" ||
                 name == "ArmLower.R" || name == "forearm.L" || name == "forearm.R");
            Ogre::NodeAnimationTrack* track = feeding->createNodeTrack(boneIndex);
            for(unsigned int key = 0; key <= MEAL_CLIP_KEY_COUNT; ++key)
            {
                const Ogre::Real progress = static_cast<Ogre::Real>(key) / static_cast<Ogre::Real>(MEAL_CLIP_KEY_COUNT);
                const Ogre::Real envelope = Ogre::Math::Sin(Ogre::Math::PI * progress);
                const ChickenMealPhase phase = getChickenMealPhase(progress * duration, meal);
                Ogre::TransformKeyFrame rest(nullptr, 0);
                if(idle->hasNodeTrack(boneIndex))
                    idle->getNodeTrack(boneIndex)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &rest);
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(progress * duration);
                frame->setTranslate(rest.getTranslate());
                frame->setScale(rest.getScale());
                Ogre::Real angle = head ? meal.mLookAngle * phase.mPresent + meal.mBiteAngle * phase.mDip : 0.0f;
                if(jaw)
                    angle = -meal.mJawAngle * phase.mJaw;
                if(arm)
                    angle = -FEEDING_ARM_RAISE * envelope;
                const Ogre::Quaternion basis = bone->_getDerivedOrientation();
                frame->setRotation(basis.Inverse() *
                    Ogre::Quaternion(Ogre::Degree(angle), Ogre::Vector3::UNIT_X) *
                    basis * rest.getRotation());
                if(name == "slime_mid" || name == "slime_head")
                    frame->setScale(rest.getScale() * Ogre::Vector3(
                        1.0f + MEAL_SLIME_STRETCH * phase.mDip, 1.0f + MEAL_SLIME_STRETCH * phase.mDip,
                        1.0f - MEAL_SLIME_SQUEEZE * phase.mDip));
            }
        }
    }
    if(!entity->hasAnimationState(EntityAnimation::eat_chicken_anim))
        entity->getAllAnimationStates()->createAnimationState(EntityAnimation::eat_chicken_anim, 0, duration);
    Ogre::AnimationState* animation = setEntityAnimation(entity, EntityAnimation::eat_chicken_anim, false);
    creature->setAnimationState(animation);
    Ogre::Bone* head = nullptr;
    for(const char* name : {"Head", "head", "crown", "slime_head", "Body2", "Bone.001"})
    {
        if(entity->getSkeleton()->hasBone(name))
        {
            head = entity->getSkeleton()->getBone(name);
            break;
        }
    }
    Ogre::SceneNode* node = creature->getEntityNode();
    // Filled member by member: GCC does not accept a braced list for this nested struct with default member initializers.
    CreatureFeedingAnimation feedingState;
    feedingState.mCreature = creature;
    feedingState.mNode = node;
    feedingState.mEntity = entity;
    feedingState.mBasePosition = node->getPosition();
    feedingState.mBaseOrientation = node->getOrientation();
    feedingState.mBaseScale = node->getScale();
    feedingState.mElapsed = 0.0f;
    feedingState.mStyle = style;
    feedingState.mAnimation = animation;
    feedingState.mChickenNode = nullptr;
    feedingState.mChickenEntity = nullptr;
    feedingState.mChickenStart = Ogre::Vector3::ZERO;
    feedingState.mChickenScale = Ogre::Vector3::UNIT_SCALE;
    feedingState.mHead = head;
    feedingState.mFeatherBursts = 0;
    mCreatureFeedingAnimations.push_back(feedingState);
    CreatureFeedingAnimation& started = mCreatureFeedingAnimations.back();
    started.mMouthForward = style == CreatureFeedingStyle::heavy ? meal.mMouthForwardHeavy :
        (style == CreatureFeedingStyle::lunge ? meal.mMouthForwardLunge : meal.mMouthForward);
    started.mJaw = findFeedingBone(entity->getSkeleton(),
        {"Jaw", "jaws", "Mouth", "JawL", "JawR", "Zahn_L", "Zahn_R"});
}

void RenderManager::prepareCreatureFeedingReach(CreatureFeedingAnimation& feeding)
{
    Ogre::Skeleton* skeleton = feeding.mEntity->getSkeleton();
    CreatureFeedingLimb& left = feeding.mArms[0];
    CreatureFeedingLimb& right = feeding.mArms[1];
    left.mUpper = findFeedingBone(skeleton, {"ArmUpper.L", "arm_l", "LeftArm", "Arm_L", "upper_arm.L", "upperhand.L", "shoulderJointLeft", "shoulderLeft", "Upperarm_L"});
    right.mUpper = findFeedingBone(skeleton, {"ArmUpper.R", "arm_r", "RightArm", "Arm_R", "upper_arm.R", "upperhand.R", "shoulderJointRight", "shoulderRight", "Upperarm_R"});
    left.mLower = findFeedingBone(skeleton, {"ArmLower.L", "forearm_l", "LeftForeArm", "Forearm_L", "ForeArm_L", "forearm.L", "arm.L", "ellbowLeft"});
    right.mLower = findFeedingBone(skeleton, {"ArmLower.R", "forearm_r", "RightForeArm", "Forearm_R", "ForeArm_R", "forearm.R", "arm.R", "ellbowRight"});
    left.mTip = findFeedingBone(skeleton, {"Hand.L", "hand_l", "LeftHand", "Hand_L", "hand.L", "indexf1.L", "wristLeft"});
    right.mTip = findFeedingBone(skeleton, {"Hand.R", "hand_r", "RightHand", "Hand_R", "hand.R", "indexf1.R", "handJointRight", "wristRight"});
    CreatureFeedingLimb& leftLeg = feeding.mLegs[0];
    CreatureFeedingLimb& rightLeg = feeding.mLegs[1];
    leftLeg.mUpper = findFeedingBone(skeleton, {"LegUpper.L", "leg_l", "LeftUpLeg", "thigh.L", "leg1.L", "hipLeft", "UpLeg_L", "Thigh_L", "Leg_1_L", "Leg_L", "Upperleg_L"});
    rightLeg.mUpper = findFeedingBone(skeleton, {"LegUpper.R", "leg_r", "RightUpLeg", "thigh.R", "leg1.R", "hipRight", "UpLeg_R", "Thigh_R", "Leg_1_R", "Leg_R", "Upperleg_R"});
    leftLeg.mLower = findFeedingBone(skeleton, {"LegLower.L", "lowleg_l", "LeftLeg", "Shin_L", "shin.L", "leg2.L", "kneeLeft", "Leg_L", "Lowerleg_L"});
    rightLeg.mLower = findFeedingBone(skeleton, {"LegLower.R", "lowleg_r", "RightLeg", "Shin_R", "shin.R", "leg2.R", "kneeRight", "Leg_R", "Lowerleg_R"});
    leftLeg.mTip = findFeedingBone(skeleton, {"Foot.L", "foot_l", "LeftFoot", "Foot_L", "foot.L", "ankleLeft", "tarsal.L", "Feet_L"});
    rightLeg.mTip = findFeedingBone(skeleton, {"Foot.R", "foot_r", "RightFoot", "Foot_R", "foot.R", "ankleRight", "tarsal.R", "Feet_R"});
    for(const CreatureFeedingLimb* limb : {&left, &right, &leftLeg, &rightLeg})
        if(limb->mUpper == nullptr || limb->mLower == nullptr || limb->mTip == nullptr)
            return;
    feeding.mSpine = findFeedingBone(skeleton, {"TorsoUpper", "spine", "Spine", "Spine_1", "spine1", "belly", "Spine1", "spine.01", "C3"});
    if(feeding.mSpine == nullptr || feeding.mHead == nullptr)
        return;
    skeleton->setAnimationState(*feeding.mEntity->getAllAnimationStates());
    skeleton->_updateTransforms();
    {
        // Arms too short for the mouth (small arms, long neck): the chicken goes into the jaws instead
        const ChickenMealSettings meal = getChickenMealSettings();
        const Ogre::Real height = feeding.mEntity->getBoundingBox().getSize().z;
        const Ogre::Vector3 chickenSize = feeding.mChickenEntity->getBoundingBox().getSize() * feeding.mChickenScale;
        const Ogre::Vector3 holdAtRest = getCreatureFeedingMouth(feeding, height, 0.0f, false) +
            Ogre::Vector3(0, -(chickenSize.x * 0.5f + meal.mGap), meal.mHoldLift * height);
        const Ogre::Vector3 shoulders = (left.mUpper->_getDerivedPosition() + right.mUpper->_getDerivedPosition()) * 0.5f;
        Ogre::Real armLength = Ogre::Math::POS_INFINITY;
        for(const CreatureFeedingLimb* arm : {&left, &right})
        {
            armLength = std::min(armLength, arm->mUpper->_getDerivedPosition().distance(arm->mLower->_getDerivedPosition()) +
                arm->mLower->_getDerivedPosition().distance(arm->mTip->_getDerivedPosition()));
        }
        if(holdAtRest.distance(shoulders) > armLength * meal.mReachRatio)
            return;
    }
    std::function<void(Ogre::Bone*)> retain = [&feeding](Ogre::Bone* bone)
    {
        for(const CreatureFeedingBone& pose : feeding.mReachBones)
            if(pose.mBone == bone)
                return;
        feeding.mReachBones.push_back({bone, bone->getPosition(), bone->getOrientation(), bone->isManuallyControlled()});
        feeding.mReachBones.back().mScale = bone->getScale();
        bone->setManuallyControlled(true);
    };
    for(unsigned short index = 0; index < skeleton->getNumBones(); ++index)
    {
        Ogre::Bone* bone = skeleton->getBone(index);
        if(bone->getParent() == nullptr)
        {
            feeding.mRoots.push_back(bone);
            retain(bone);
        }
    }
    retain(feeding.mSpine);
    if(feeding.mEntity->getMesh()->getName() == "Cultist.mesh")
    {
        // The wrist is inside the wide cuff; grasp beyond it at the fingers.
        for(unsigned int side = 0; side < 2; ++side)
        {
            CreatureFeedingLimb& arm = feeding.mArms[side];
            Ogre::Bone* finger = findFeedingBone(skeleton,
                {side == 0 ? "f_middle.02.L" : "f_middle.02.R"});
            if(finger != nullptr)
                arm.mGripOffset = (arm.mTip->_getDerivedOrientation().Inverse() *
                    (finger->_getDerivedPosition() - arm.mTip->_getDerivedPosition())) /
                    arm.mTip->_getDerivedScale();
        }
    }
    if(feeding.mEntity->getMesh()->getName() == "Ziv.mesh" && skeleton->hasBone("Pick"))
        retain(skeleton->getBone("Pick"));
    for(CreatureFeedingLimb* limb : {&left, &right, &leftLeg, &rightLeg})
    {
        limb->mRestTip = limb->mTip->_getDerivedPosition() +
            limb->mTip->_getDerivedOrientation() * (limb->mTip->_getDerivedScale() * limb->mGripOffset);
        limb->mTipOffset = (limb->mLower->_getDerivedOrientation().Inverse() *
            (limb->mRestTip - limb->mLower->_getDerivedPosition())) / limb->mLower->_getDerivedScale();
        retain(limb->mUpper);
        retain(limb->mLower);
        retain(limb->mTip);
    }
    // This mesh skins its body to a second rig while armour uses the first one.
    if(feeding.mEntity->getMesh()->getName() == "RunelordDwarf.mesh")
    {
        const size_t drivers = feeding.mReachBones.size();
        for(size_t index = 0; index < drivers; ++index)
        {
            Ogre::Bone* driver = feeding.mReachBones[index].mBone;
            std::string name = driver->getName();
            const size_t suffix = name.find('.');
            name.insert(suffix == std::string::npos ? name.size() : suffix, ".cr");
            if(skeleton->hasBone(name))
            {
                retain(skeleton->getBone(name));
                feeding.mReachBones.back().mDriver = driver;
            }
        }
    }
}

Ogre::Vector3 RenderManager::getCreatureFeedingMouth(const CreatureFeedingAnimation& feeding,
    Ogre::Real height, Ogre::Real chickenHeight, bool withoutHands) const
{
    if(feeding.mHead == nullptr)
        return Ogre::Vector3(0, -MEAL_FALLBACK_MOUTH_BACK, height * MEAL_FALLBACK_MOUTH_HEIGHT);

    Ogre::Vector3 mouth = feeding.mHead->_getDerivedPosition() + Ogre::Vector3(0, -feeding.mMouthForward, -height * MEAL_MOUTH_BELOW_HEAD);
    if(withoutHands)
    {
        // The chicken is taken into the jaws: in front of the fangs or jaw, not below the head
        if(feeding.mJaw != nullptr)
            mouth.y = std::min(mouth.y, feeding.mJaw->_getDerivedPosition().y - MEAL_MOUTH_JAW_GAP);
        mouth.z = std::max(mouth.z, chickenHeight * MEAL_MOUTH_MIN_CHICKEN_PART);
    }
    return mouth;
}

Ogre::Vector3 RenderManager::updateCreatureFeedingReach(CreatureFeedingAnimation& feeding, Ogre::Real progress,
    Ogre::Real reach, Ogre::Real lift, Ogre::Real release, Ogre::Real dip, Ogre::Real biteLean)
{
    const ChickenMealSettings meal = getChickenMealSettings();
    for(const CreatureFeedingBone& pose : feeding.mReachBones)
    {
        pose.mBone->setPosition(pose.mPosition);
        pose.mBone->setOrientation(pose.mOrientation);
        pose.mBone->setScale(pose.mScale);
        if(feeding.mEntity->getMesh()->getName() == "Ziv.mesh" && pose.mBone->getName() == "Pick")
            pose.mBone->setScale(pose.mScale * (1.0f - chickenMealSmooth(progress / FEEDING_PICK_FADE_LENGTH) *
                (1.0f - chickenMealSmooth((progress - (1.0f - FEEDING_PICK_FADE_LENGTH)) / FEEDING_PICK_FADE_LENGTH))));
    }
    feeding.mEntity->getSkeleton()->_updateTransforms();
    const Ogre::Real crouch = reach * (1.0f - lift);
    const Ogre::Real height = feeding.mEntity->getBoundingBox().getSize().z;
    for(Ogre::Bone* root : feeding.mRoots)
    {
        root->translate(Ogre::Vector3(0, -height * FEEDING_CROUCH_FORWARD_RATIO, -height * FEEDING_CROUCH_DOWN_RATIO) * crouch,
            Ogre::Node::TS_WORLD);
        root->_update(true, false);
    }
    const Ogre::Quaternion bend(Ogre::Degree(FEEDING_CROUCH_BEND * crouch + biteLean), Ogre::Vector3::UNIT_X);
    const Ogre::Quaternion parent = feeding.mSpine->getParent() != nullptr ?
        feeding.mSpine->getParent()->_getDerivedOrientation() : Ogre::Quaternion::IDENTITY;
    feeding.mSpine->setOrientation(parent.Inverse() * bend * feeding.mSpine->_getDerivedOrientation());
    feeding.mSpine->_update(true, false);
    const Ogre::Vector3 ground = feeding.mChickenStart + feeding.mChickenScale *
        feeding.mChickenEntity->getBoundingBox().getCenter();
    const Ogre::Vector3 chickenSize = feeding.mChickenEntity->getBoundingBox().getSize() * feeding.mChickenScale;
    // The chicken is held crosswise, above the hands and just in front of the mouth; the head dips to it
    const Ogre::Vector3 mouth = getCreatureFeedingMouth(feeding, height, chickenSize.z, false);
    const Ogre::Vector3 hold = mouth + Ogre::Vector3(0, -(chickenSize.x * 0.5f + meal.mGap) * (1.0f - MEAL_HELD_BITE_LOWER * dip),
        meal.mHoldLift * height);
    const Ogre::Vector3 held = ground + (hold - ground) * lift;
    const Ogre::Real spread = std::max(chickenSize.y * meal.mHandSpread, meal.mHandSpreadHeight * height);
    const Ogre::Real drop = meal.mHandDrop * height;
    Ogre::Vector3 targets[2];
    for(unsigned int side = 0; side < 2; ++side)
    {
        const CreatureFeedingLimb& arm = feeding.mArms[side];
        const Ogre::Vector3 grip = held + Ogre::Vector3(side == 0 ? spread : -spread, 0, -drop);
        targets[side] = arm.mRestTip + (grip - arm.mRestTip) * reach * (1.0f - release);
    }
    // Move the crouched torso only as far as required by the actual arm lengths.
    for(unsigned int pass = 0; pass < 8; ++pass)
    {
        Ogre::Vector3 adjustment = Ogre::Vector3::ZERO;
        for(unsigned int side = 0; side < 2; ++side)
        {
            const CreatureFeedingLimb& arm = feeding.mArms[side];
            Ogre::Vector3 direction = targets[side] - arm.mUpper->_getDerivedPosition();
            const Ogre::Real distance = direction.normalise();
            const Ogre::Real length = arm.mUpper->_getDerivedPosition().distance(arm.mLower->_getDerivedPosition()) +
                (arm.mLower->_getDerivedScale() * arm.mTipOffset).length();
            adjustment += direction * std::max(0.0f, distance - length * 0.98f) * 0.5f;
        }
        if(adjustment.squaredLength() < 0.00000001f)
            break;
        for(Ogre::Bone* root : feeding.mRoots)
        {
            root->translate(adjustment * crouch, Ogre::Node::TS_WORLD);
            root->_update(true, false);
        }
    }
    for(unsigned int side = 0; side < 2; ++side)
    {
        CreatureFeedingLimb& leg = feeding.mLegs[side];
        Ogre::Vector3 foot = leg.mRestTip;
        const Ogre::Vector3 hip = leg.mUpper->_getDerivedPosition();
        const Ogre::Real legLength = hip.distance(leg.mLower->_getDerivedPosition()) +
            (leg.mLower->_getDerivedScale() * leg.mTipOffset).length();
        const Ogre::Real vertical = foot.z - hip.z;
        const Ogre::Real horizontalReach = std::sqrt(std::max(0.0f,
            legLength * legLength * 0.999f - vertical * vertical));
        Ogre::Vector3 step(hip.x - foot.x, hip.y - foot.y, 0);
        const Ogre::Real horizontalDistance = step.normalise();
        // Short-legged creatures shuffle toward a distant chicken instead of stretching.
        foot += step * std::max(0.0f, horizontalDistance - horizontalReach);
        solveFeedingLimb(leg.mUpper, leg.mLower, leg.mTipOffset, foot);
        const Ogre::Node* footParent = leg.mTip->getParent();
        leg.mTip->setPosition(footParent != nullptr ? (footParent->_getDerivedOrientation().Inverse() *
            (foot - footParent->_getDerivedPosition())) / footParent->_getDerivedScale() : foot);
        CreatureFeedingLimb& arm = feeding.mArms[side];
        solveFeedingLimb(arm.mUpper, arm.mLower, arm.mTipOffset, targets[side]);
    }
    for(const CreatureFeedingBone& pose : feeding.mReachBones)
    {
        if(pose.mDriver == nullptr)
            continue;
        for(const CreatureFeedingBone& driver : feeding.mReachBones)
        {
            if(driver.mBone != pose.mDriver)
                continue;
            pose.mBone->setPosition(pose.mPosition + driver.mBone->getPosition() - driver.mPosition);
            pose.mBone->setOrientation(driver.mBone->getOrientation() *
                driver.mOrientation.Inverse() * pose.mOrientation);
            break;
        }
    }
    for(Ogre::Bone* root : feeding.mRoots)
        root->_update(true, false);
    // Retain the manual-bone dirty flag so skinning refreshes its cached matrices.
    Ogre::Vector3 grip = Ogre::Vector3::ZERO;
    for(const CreatureFeedingLimb& arm : feeding.mArms)
        grip += arm.mTip->_getDerivedPosition() + arm.mTip->_getDerivedOrientation() *
            (arm.mTip->_getDerivedScale() * arm.mGripOffset);
    return grip * 0.5f;
}

void RenderManager::rrSetFeedingChicken(Creature* creature, MovableGameEntity* chicken,
    const Ogre::Vector3& position)
{
    for(CreatureFeedingAnimation& feeding : mCreatureFeedingAnimations)
    {
        if(feeding.mCreature != creature || feeding.mChickenEntity != nullptr)
            continue;

        const std::string name = "FeedingChicken_" + Helper::toString(++mChickenFeatherEffectNumber);
        feeding.mChickenEntity = mSceneManager->createEntity(name, "Chicken.mesh");
        useShaderSkinning(feeding.mChickenEntity);
        // The feathers have the plumage of the animal that is eaten
        feeding.mRoosterFeathers = (dynamic_cast<ChickenEntity*>(chicken) != nullptr) &&
            (static_cast<ChickenEntity*>(chicken)->getKind() == ChickenKind::rooster);
        feeding.mChickenNode = feeding.mNode->createChildSceneNode(name + "_node");
        feeding.mChickenNode->attachObject(feeding.mChickenEntity);
        feeding.mChickenEntity->setQueryFlags(0);
        feeding.mChickenEntity->setCastShadows(false);
        feeding.mChickenStart = feeding.mNode->convertWorldToLocalPosition(position);
        feeding.mChickenScale = Ogre::Vector3::UNIT_SCALE / feeding.mBaseScale;
        if(chicken != nullptr && chicken->getEntityNode() != nullptr)
        {
            feeding.mChickenScale = chicken->getEntityNode()->_getDerivedScale() / feeding.mBaseScale;
            feeding.mChickenOrientation = feeding.mNode->_getDerivedOrientation().Inverse() *
                chicken->getEntityNode()->_getDerivedOrientation();
            chicken->getEntityNode()->setVisible(false);
        }
        feeding.mChickenNode->setPosition(feeding.mChickenStart);
        feeding.mChickenNode->setScale(feeding.mChickenScale);
        setEntityAnimation(feeding.mChickenEntity, EntityAnimation::idle_anim, true);
        prepareCreatureFeedingReach(feeding);
        return;
    }
}

//! \brief Starts the sleep-entry clip and stores the standing transform for bed fitting and waking.
void RenderManager::startCreatureSleepAnimation(Creature* creature, Ogre::Entity* entity)
{
    cancelCreatureDropAnimation(creature);
    clearCreatureCombatEffects(creature);
    const bool nativeEntry = entity->hasAnimationState("Sleep_Start") &&
        entity->hasAnimationState(EntityAnimation::sleep_anim);
    const std::string entry = nativeEntry ? "Sleep_Start" : "SettleToSleep";
    const Ogre::Real duration = CREATURE_SLEEP_TRANSITION_DURATION;
    Ogre::Skeleton* skeleton = entity->getMesh()->getSkeleton().get();
    if(!nativeEntry && !skeleton->hasAnimation(entry))
    {
        const Ogre::Animation* idle = skeleton->getAnimation(EntityAnimation::idle_anim);
        const std::string restName = skeleton->hasAnimation(EntityAnimation::sleep_anim) ?
            EntityAnimation::sleep_anim : EntityAnimation::die_anim;
        const Ogre::Animation* rest = skeleton->getAnimation(restName);
        Ogre::Animation* settling = skeleton->createAnimation(entry, duration);
        for(unsigned short bone = 0; bone < skeleton->getNumBones(); ++bone)
        {
            Ogre::TransformKeyFrame standing(nullptr, 0), lying(nullptr, 0);
            if(idle->hasNodeTrack(bone))
                idle->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(0), &standing);
            if(rest->hasNodeTrack(bone))
                rest->getNodeTrack(bone)->getInterpolatedKeyFrame(Ogre::TimeIndex(rest->getLength()), &lying);
            Ogre::NodeAnimationTrack* track = settling->createNodeTrack(bone);
            for(unsigned int key = 0; key <= SLEEP_SETTLE_KEY_COUNT; ++key)
            {
                const Ogre::Real progress = key / static_cast<Ogre::Real>(SLEEP_SETTLE_KEY_COUNT);
                const Ogre::Real blend = progress * progress * (3.0f - 2.0f * progress);
                Ogre::TransformKeyFrame* frame = track->createNodeKeyFrame(progress * duration);
                frame->setTranslate(standing.getTranslate() +
                    (lying.getTranslate() - standing.getTranslate()) * blend);
                frame->setScale(standing.getScale() +
                    (lying.getScale() - standing.getScale()) * blend);
                frame->setRotation(Ogre::Quaternion::Slerp(blend,
                    standing.getRotation(), lying.getRotation(), true));
            }
        }
    }
    if(!entity->hasAnimationState(entry))
        entity->getAllAnimationStates()->createAnimationState(entry, 0, duration);
    Ogre::AnimationState* animation = setEntityAnimation(entity, entry, false);
    creature->setAnimationState(animation);
    Ogre::SceneNode* node = creature->getEntityNode();
    CreatureSleepAnimation sleeping = {creature, entity, node, node->getScale(),
        animation, 0.0f, nativeEntry, node->getPosition(), node->getPosition(),
        node->getOrientation(), node->getOrientation(), false, false, 0.0f, node->getScale(), nullptr};
    mCreatureSleepAnimations.push_back(sleeping);
}

//! \brief Keeps room occupancy true until the visible wake transition has completed.
bool RenderManager::rrIsCreatureSleeping(const Creature* creature) const
{
    if(creature == nullptr)
        return false;
    if(creature->getAnimationStateName() == EntityAnimation::sleep_anim)
        return true;
    for(const CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
        if(sleeping.mCreature == creature)
            return true;
    return false;
}

//! \brief Returns from the actual bed pose to standing without delaying any non-idle gameplay action.
bool RenderManager::startCreatureWakeAnimation(Creature* creature, Ogre::Entity* entity)
{
    for(CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
    {
        if(sleeping.mCreature != creature)
            continue;
        if(sleeping.mWaking)
            return true;
        sleeping.mWaking = true;
        sleeping.mElapsed = 0.0f;
        sleeping.mRestPosition = sleeping.mNode->getPosition();
        sleeping.mRestOrientation = sleeping.mNode->getOrientation();
        sleeping.mWakeScale = sleeping.mNode->getScale();
        const std::string previousClip = sleeping.mAnimation->getAnimationName();
        const Ogre::Real previousTime = sleeping.mAnimation->getTimePosition();
        std::string clip = "Sleep_End";
        sleeping.mReverseWake = (previousClip == "SettleToSleep") || (previousClip == "Sleep_Start") ||
            !entity->hasAnimationState(clip);
        if(sleeping.mReverseWake)
            clip = entity->hasAnimationState("Sleep_Start") ? "Sleep_Start" : "SettleToSleep";
        Ogre::AnimationState* previousAnimation = sleeping.mAnimation;
        sleeping.mAnimation = setEntityAnimation(entity, clip, false);
        sleeping.mWakeStartTime = (clip == previousClip) ? previousTime : sleeping.mAnimation->getLength();
        if(sleeping.mReverseWake)
            sleeping.mAnimation->setTimePosition(sleeping.mWakeStartTime);
        if(previousAnimation != sleeping.mAnimation)
        {
            sleeping.mWakeFromAnimation = previousAnimation;
            previousAnimation->setWeight(1.0f);
            previousAnimation->setEnabled(true);
            sleeping.mAnimation->setWeight(0.0f);
        }
        creature->setAnimationState(sleeping.mAnimation);
        return true;
    }
    return false;
}

//! \brief Fits a sleeping creature to its bed or infirmary cot using the furniture support geometry.
void RenderManager::fitCreatureToBed(CreatureSleepAnimation& sleeping)
{
    // Resolve after final walk positioning, which follows the sleep-entry event.
    Creature* creature = sleeping.mCreature;
    Ogre::Entity* entity = sleeping.mEntity;
    Ogre::AnimationState* animation = sleeping.mAnimation;
    const bool nativeEntry = sleeping.mNativeEntry;
    const std::string entry = animation->getAnimationName();
    Tile* tile = creature->getPositionTile();
    Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
    const bool infirmary = room != nullptr && room->getType() == RoomType::infirmary;
    RenderedMovableEntity* bed = nullptr;
    Ogre::Real nearestSquaredDistance = SLEEP_BED_MAX_SQUARED_DISTANCE;
    for(RenderedMovableEntity* candidate : creature->getGameMap()->getRenderedMovableEntities())
    {
        if(candidate->getObjectType() != GameEntityType::buildingObject || candidate->getEntityNode() == nullptr)
            continue;
        const bool matchingFurniture = infirmary ? candidate->getMeshName().compare(0, 12, "InfirmaryCot") == 0 :
            candidate->getMeshName() == creature->getDefinition()->getBedMeshName();
        if(!matchingFurniture)
            continue;
        const Ogre::Real candidateDistance = candidate->getPosition().squaredDistance(creature->getPosition());
        if(candidateDistance < nearestSquaredDistance)
        {
            nearestSquaredDistance = candidateDistance;
            bed = candidate;
        }
    }
    if(bed != nullptr)
    {
        Ogre::SceneNode* bedNode = bed->getEntityNode();
        Ogre::MeshPtr bedMesh = Ogre::MeshManager::getSingleton().getByName(bed->getMeshName() + ".mesh", "Graphics");
        if(!infirmary)
            sleeping.mRestOrientation = bedNode->getOrientation();
        if(needsCreatureDropFallback(entity))
            sleeping.mRestOrientation = sleeping.mRestOrientation *
                Ogre::Quaternion(Ogre::Degree(-90), Ogre::Vector3::UNIT_X);
        Ogre::AnimationState* rest = nativeEntry ?
            setEntityAnimation(entity, EntityAnimation::sleep_anim, false) : animation;
        rest->setTimePosition(nativeEntry ? 0.0f : rest->getLength());
        const Ogre::AxisAlignedBox bounds = getSleepingPoseBounds(entity, sleeping.mRestOrientation, sleeping.mBaseScale);
        const Ogre::Vector3 bedSupport = bedNode->getPosition() + bedNode->getOrientation() *
            (bedNode->getScale() * getBedSupportPoint(bedMesh));
        const Ogre::Vector3 support = creature->getParentSceneNode()->convertWorldToLocalPosition(
            bed->getParentSceneNode()->convertLocalToWorldPosition(bedSupport));
        sleeping.mRestPosition = support - Ogre::Vector3(bounds.getCenter().x, bounds.getCenter().y,
            bounds.getMinimum().z) + Ogre::Vector3(0, 0, SLEEP_BED_CLEARANCE);
        sleeping.mAnimation = setEntityAnimation(entity, entry, false);
        creature->setAnimationState(sleeping.mAnimation);
    }
}

//! \brief Restores the standing transform and releases a retained native sleep-to-wake blend.
void RenderManager::cancelCreatureSleepAnimation(Creature* creature)
{
    for(std::vector<CreatureSleepAnimation>::iterator it = mCreatureSleepAnimations.begin(); it != mCreatureSleepAnimations.end();)
    {
        if(creature != nullptr && it->mCreature != creature)
        {
            ++it;
            continue;
        }
        it->mNode->setScale(it->mBaseScale);
        it->mNode->setPosition(it->mBasePosition);
        it->mNode->setOrientation(it->mBaseOrientation);
        if(it->mWakeFromAnimation != nullptr)
        {
            it->mWakeFromAnimation->setEnabled(false);
            it->mAnimation->setWeight(1.0f);
        }
        it = mCreatureSleepAnimations.erase(it);
    }
}

void RenderManager::cancelCreatureFeedingAnimation(Creature* creature)
{
    for(std::vector<CreatureFeedingAnimation>::iterator it = mCreatureFeedingAnimations.begin(); it != mCreatureFeedingAnimations.end();)
    {
        if(creature != nullptr && it->mCreature != creature)
        {
            ++it;
            continue;
        }
        it->mNode->setPosition(it->mBasePosition);
        it->mNode->setOrientation(it->mBaseOrientation);
        it->mNode->setScale(it->mBaseScale);
        for(const CreatureFeedingBone& pose : it->mReachBones)
        {
            pose.mBone->setPosition(pose.mPosition);
            pose.mBone->setOrientation(pose.mOrientation);
            pose.mBone->setScale(pose.mScale);
            pose.mBone->setManuallyControlled(pose.mWasManual);
        }
        if(it->mChickenEntity != nullptr)
        {
            it->mChickenNode->detachObject(it->mChickenEntity);
            mSceneManager->destroyEntity(it->mChickenEntity);
            mSceneManager->destroySceneNode(it->mChickenNode);
        }
        it = mCreatureFeedingAnimations.erase(it);
    }
}

//! \brief Creates a particle system at the position and removes it after a short time.
void RenderManager::createChickenFeatherEffect(const Ogre::Vector3& position, const std::string& particleName)
{
    // The feathers of the animals are only made where the camera looks
    if((particleName == "ChickenFeathers" || particleName == "ChickenFeathersRooster") &&
       (mViewport == nullptr || mViewport->getCamera() == nullptr || !mViewport->getCamera()->isVisible(position)))
        return;
    const std::string name = particleName + "_" + Helper::toString(++mChickenFeatherEffectNumber);
    Ogre::SceneNode* node = mCreatureSceneNode->createChildSceneNode(name + "_node", position);
    Ogre::ParticleSystem* particles = mSceneManager->createParticleSystem(name, particleName);
    node->attachObject(particles);
    particles->setQueryFlags(0);
    mChickenFeatherEffects.push_back({node, particles, CHICKEN_FEATHER_EFFECT_DURATION});
}

void RenderManager::clearChickenFeatherEffects()
{
    for(const ChickenFeatherEffect& effect : mChickenFeatherEffects)
    {
        effect.mNode->detachObject(effect.mParticleSystem);
        mSceneManager->destroyParticleSystem(effect.mParticleSystem);
        mSceneManager->destroySceneNode(effect.mNode);
    }
    mChickenFeatherEffects.clear();
}

void RenderManager::clearCreatureCombatEffects(Creature* creature)
{
    WeaponTrail::removeCreature((creature != nullptr) ? creature->getName() : std::string());

    for(std::vector<CreatureCombatImpactEffect>::iterator it = mCreatureCombatImpactEffects.begin();
        it != mCreatureCombatImpactEffects.end();)
    {
        if(creature != nullptr && it->mCreature != creature)
        {
            ++it;
            continue;
        }
        if(it->mNode != nullptr && it->mParticleSystem != nullptr)
            it->mNode->detachObject(it->mParticleSystem);
        if(it->mParticleSystem != nullptr)
            mSceneManager->destroyParticleSystem(it->mParticleSystem);
        if(it->mNode != nullptr)
            mSceneManager->destroySceneNode(it->mNode);
        it = mCreatureCombatImpactEffects.erase(it);
    }

    for(std::vector<CreatureCombatReaction>::iterator it = mCreatureCombatReactions.begin();
        it != mCreatureCombatReactions.end();)
    {
        if(creature != nullptr && it->mCreature != creature)
        {
            ++it;
            continue;
        }
        it->mAnimation->setEnabled(false);
        it->mEntity->getSkeleton()->setBlendMode(it->mPreviousBlendMode);
        it = mCreatureCombatReactions.erase(it);
    }
    if(creature == nullptr)
    {
        mCreatureAttackVariants.clear();
        mCreatureAttackSides.clear();
        mCreatureLastBlowLeft.clear();
        mCreatureTurns.clear();
        mCreatureDeathVariants.clear();
    }
}
void RenderManager::rrMoveEntity(GameEntity* entity, const Ogre::Vector3& position)
{
    if(entity->getObjectType() == GameEntityType::creature)
    {
        if(static_cast<Creature*>(entity)->isMoving())
            cancelCreatureSleepAnimation(static_cast<Creature*>(entity));
        else
        {
            for(CreatureSleepAnimation& sleeping : mCreatureSleepAnimations)
                if(sleeping.mCreature == entity)
                    sleeping.mBasePosition = position;
        }
        cancelCreatureFeedingAnimation(static_cast<Creature*>(entity));
    }
    if(entity->getEntityNode() == nullptr)
    {
        OD_LOG_ERR("Entity do not have node=" + entity->getName());
        return;
    }

    const std::string decayName = entity->getOgreNamePrefix() + entity->getName() + "_decay";
    if(entity->getObjectType() == GameEntityType::creature && mSceneManager->hasParticleSystem(decayName))
    {
        Ogre::Vector3 corpsePosition = position;
        for(CreatureGroundPose& pose : mCreatureGroundPoses)
        {
            if(pose.mCreature != entity)
                continue;
            corpsePosition.z += pose.mNode->getPosition().z - pose.mStandingZ;
            pose.mStandingZ = position.z;
        }
        entity->getEntityNode()->setPosition(corpsePosition);
        mSceneManager->getParticleSystem(decayName)->getParentSceneNode()->setPosition(
            position + Ogre::Vector3(0, 0, CORPSE_SWARM_HEIGHT));
        return;
    }
         
    float buriedLift = 0.0f;
    if(entity->getObjectType() == GameEntityType::buildingObject || entity->getObjectType() == GameEntityType::treasuryObject)
        buriedLift = getBuriedLift(static_cast<RenderedMovableEntity*>(entity), true);
    entity->getEntityNode()->setPosition(position + Ogre::Vector3(0.0f, 0.0f, buriedLift));
    if(entity->getObjectType() == GameEntityType::creature)
        updateCreatureStep(static_cast<Creature*>(entity));
}

//! \brief Height a creature is drawn higher because it uses a toilet seat: the seat top while it plays the RelievePit
//! clip (or Relieve), stands still and stands on the footprint of a seat; 0 otherwise (also while
//! it walks onto or off the seat).
static float toiletSeatLift(Creature* creature)
{
    const std::string& clip = creature->getAnimationStateName();
    if(!creature->isAlive() || creature->isMoving() ||
       ((clip != EntityAnimation::relieve_pit_anim) && (clip != EntityAnimation::relieve_anim)))
        return 0.0f;

    const Ogre::Vector3 position = creature->getPosition();
    for(RenderedMovableEntity* candidate : creature->getGameMap()->getRenderedMovableEntities())
    {
        if((candidate->getObjectType() != GameEntityType::buildingObject) ||
           (candidate->getMeshName() != RoomObjectPath::TOILET_SEAT_MESH))
            continue;

        if(RoomObjectPath::onToiletSeat(position.x, position.y, candidate->getPosition().x, candidate->getPosition().y,
            static_cast<float>(candidate->getRotationAngle())))
            return RoomObjectPath::toiletSeatTop;
    }
    return 0.0f;
}

void RenderManager::updateCreatureStep(Creature* creature)
{
    Ogre::SceneNode* node = creature->getEntityNode();
    if(node == nullptr || !creature->getIsOnMap())
    {
        cancelCreatureStep(creature);
        return;
    }
    const Ogre::Vector3 position = creature->getPosition();
    // On a treasury the creature is drawn on top of the gold; only the node moves, the position of
    // the creature (server and pathing) stays on the floor
    int goldLevel = 0;
    const float goldHeight = TreasuryCreatureRules::liftOnGold(
        TreasuryGoldMesh::surfaceHeight(position.x, position.y, goldLevel), position.z);
    const float pourRise = getTreasuryPourRise(creature);
    // A creature that uses a toilet seat sits on top of the stone seat instead of inside it
    const float seatLift = toiletSeatLift(creature);
    if(!creature->isMoving() && mSteppingCreatures.count(creature) == 0 && goldHeight <= 0.0f && pourRise <= 0.0f &&
       seatLift <= 0.0f)
        return;
    const Ogre::Vector2 point(position.x, position.y);
    const Ogre::Vector2 direction(creature->getWalkDirection().x, creature->getWalkDirection().y);
    float lift = 0.0f;
    // A dead body lies on the floor: it is never lifted onto furniture (decision 727, bodies floated at the lid of the
    // graves). Only the gold of a treasury, which hides the floor, still lifts it.
    const bool canStep = creature->isAlive();
    for(RenderedMovableEntity* candidate : creature->getGameMap()->getRenderedMovableEntities())
    {
        if(!canStep || candidate->getObjectType() != GameEntityType::buildingObject || candidate->getEntityNode() == nullptr)
            continue;
        // A classic stack drawn as a gold pile is not stepped over, the pile lifts the creature instead
        if(TreasuryGoldMesh::replacesClassicStack(candidate->getPosition().x, candidate->getPosition().y))
            continue;
        for(const RoomObjectPath::MeshBounds& bounds : RoomObjectPath::meshBounds)
        {
            if(candidate->getMeshName() != bounds.name || !std::isfinite(bounds.maxZ))
                continue;
            const Ogre::Vector2 placed = static_cast<BuildingObject*>(candidate)->getFurnitureScale();
            const RoomObjectPath::FurnitureScale scale = placed == Ogre::Vector2::ZERO ? RoomObjectPath::furnitureScale(bounds) :
                RoomObjectPath::FurnitureScale{placed.x, placed.y};
            const float angle = float(candidate->getRotationAngle()) * RoomObjectPath::degreesToRadians;
            RoomObjectPath::Obstacle obstacle{{bounds.minX * scale.x, bounds.minY * scale.y},
                {bounds.maxX * scale.x, bounds.maxY * scale.y},
                {candidate->getPosition().x, candidate->getPosition().y}, std::cos(angle), std::sin(angle)};
            // Only beds and cots are stepped onto, never graves, the ghost room apparatuses or other furniture
            if(!RoomObjectPath::isSteppableMesh(bounds.name))
                continue;
            obstacle.maximumHeight = candidate->getPosition().z + bounds.maxZ;
            const float rise = RoomObjectPath::prepareLowStep(obstacle, creature->getMeshName(),
                static_cast<float>(creature->getLevelScale()), position.z,
                ConfigManager::getSingleton().getBedStepMaxHeight());
            if(!creature->isMoving() && !obstacle.contains(point, direction))
                continue;
            lift = std::max(lift, RoomObjectPath::lowStepElevation(obstacle, point, direction, rise));
            break;
        }
    }
    lift = std::max(lift, seatLift);
    lift += goldHeight + pourRise;
    node->setPosition(position + Ogre::Vector3(0, 0, lift));
    if(creature->isMoving())
        treasuryCreatureStep(creature, position, goldHeight, goldLevel);
    if(lift > 0.0f)
        mSteppingCreatures.insert(creature);
    else
        mSteppingCreatures.erase(creature);
}

void RenderManager::cancelCreatureStep(Creature* creature)
{
    cancelTreasuryPour(creature);
    for(std::set<Creature*>::iterator it = mSteppingCreatures.begin(); it != mSteppingCreatures.end();)
    {
        Creature* current = *it;
        if(creature != nullptr && creature != current)
        {
            ++it;
            continue;
        }
        if(current->getEntityNode() != nullptr)
            current->getEntityNode()->setPosition(current->getPosition());
        it = mSteppingCreatures.erase(it);
    }
}

void RenderManager::rrMoveMapLightFlicker(MapLight* mapLight, const Ogre::Vector3& position)
{
    if(mapLight->getFlickerNode() == nullptr)
    {
        OD_LOG_ERR("MapLight do not have flicker=" + mapLight->getName());
        return;
    }

    mapLight->getFlickerNode()->setPosition(position);
}

//! Height above the pile surface at which the coin splash, pour and roll effects start.
static const float TreasuryCoinEffectHeightOffset = 0.02f;
//! Centre of the tile in dent texture space, subtracted from a dent position to get the offset on the tile.
static const float TreasuryDentTileCentre = 0.5f;
//! Scale of the gold sack a treasure thief carries.
static const float TreasuryThiefSackScale = 0.35f;
//! Height of the carried gold sack (at the belt) as a factor of the creature's bounding box height.
static const float TreasuryThiefSackHeightFactor = 0.45f;
//! Sideways offset of the carried gold sack as a factor of the creature's bounding box half width. The box includes
//! the arms, weapons and wings, so the sack must sit well inside it, at the hip, not at the arm (owner check 0.7.3.37).
static const float TreasuryThiefSackSideFactor = 0.3f;
//! The sideways offset of the sack never exceeds this factor of the bounding box height (wide wings, long arms).
static const float TreasuryThiefSackSideMaxHeightFactor = 0.12f;
//! The sack hangs at the side of the belt, not in front of the body (0 = no offset along the facing axis).
//! (The sack sits at the side because creatures face the negative y axis of the mesh.)
static const float TreasuryThiefSackFrontFactor = 0.0f;

void RenderManager::refreshCreaturesOnTile(Tile* tile)
{
    if(tile == nullptr)
        return;

    // Copy: the step update must not work on a list that changes under it
    const std::vector<GameEntity*> entities = tile->getEntitiesInTile();
    for(GameEntity* entity : entities)
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        updateCreatureStep(static_cast<Creature*>(entity));
    }
}

void RenderManager::treasuryCreatureStep(Creature* creature, const Ogre::Vector3& position, float surfaceHeight, int level)
{
    if(!TreasuryCreatureRules::isDeep(level))
    {
        mTreasuryLastSplash.erase(creature);
        return;
    }

    const Ogre::Vector2 point(position.x, position.y);
    std::map<Creature*, Ogre::Vector2>::iterator it = mTreasuryLastSplash.find(creature);
    if(it == mTreasuryLastSplash.end())
    {
        mTreasuryLastSplash[creature] = point;
        return;
    }
    if(!TreasuryCreatureRules::stepDue(point.x - it->second.x, point.y - it->second.y))
        return;
    it->second = point;

    Tile* tile = creature->getPositionTile();
    const void* roomKey = (tile != nullptr && tile->getCoveringRoom() != nullptr) ?
        static_cast<const void*>(tile->getCoveringRoom()) : static_cast<const void*>(tile);
    if(!createTreasuryEffect(roomKey, "TreasuryCoinSplash", Ogre::Vector3(position.x, position.y, surfaceHeight + TreasuryCoinEffectHeightOffset)))
        return;

    if(SoundEffectsManager::getSingletonPtr() != nullptr)
        SoundEffectsManager::getSingleton().playSpatialSound("Rooms/Treasury/CoinStep", position.x, position.y);
}

//! \brief Emits a bounded stationary burst using the existing timed free-particle cleanup.
void RenderManager::rrMiningCoinBurst(const Ogre::Vector3& position)
{
    const std::string name = "TreasuryEffect_" + Helper::toString(++mTreasuryEffectNumber);
    rrCreateFreeParticleEffect(name, "WorkerMiningCoins", position, nullptr);
    TreasuryEffect effect;
    effect.mName = name;
    effect.mRemaining = 1.0f;
    effect.mRoomKey = nullptr;
    effect.mKind = TreasuryEffectKind::coinBurst;
    mTreasuryEffects.push_back(effect);
}

//! \brief Shows the existing treasury deposit coins and worker pour pose.
void RenderManager::rrTreasuryDeposit(GameMap* gameMap, int x, int y)
{
    int level = 0;
    const float height = TreasuryGoldMesh::surfaceHeight(static_cast<float>(x), static_cast<float>(y), level);
    // Only treasuries drawn with a gold layer have a pile to pour onto
    if(level <= 0)
        return;

    Tile* tile = gameMap != nullptr ? gameMap->getTile(x, y) : nullptr;
    const void* roomKey = (tile != nullptr && tile->getCoveringRoom() != nullptr) ?
        static_cast<const void*>(tile->getCoveringRoom()) : static_cast<const void*>(tile);
    createTreasuryEffect(roomKey, "TreasuryCoinPour",
        Ogre::Vector3(static_cast<Ogre::Real>(x), static_cast<Ogre::Real>(y), height + TreasuryCoinEffectHeightOffset));
    startTreasuryPour(tile, level);
}

void RenderManager::startTreasuryPour(Tile* tile, int level)
{
    if(tile == nullptr)
        return;

    // Only what is in view is animated
    Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;
    if(camera != nullptr && !camera->isVisible(Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
        static_cast<Ogre::Real>(tile->getY()), 0.0f)))
        return;

    // The worker that delivers the gold is the one standing on the tile
    const std::vector<GameEntity*> entities = tile->getEntitiesInTile();
    for(GameEntity* entity : entities)
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        Creature* creature = static_cast<Creature*>(entity);
        if(creature->getDefinition() == nullptr || !creature->getDefinition()->isWorker()
            || creature->getEntityNode() == nullptr)
            continue;

        for(const TreasuryPour& pour : mTreasuryPours)
        {
            if(pour.mCreature == creature)
                return;
        }

        TreasuryPour newPour;
        newPour.mCreature = creature;
        newPour.mElapsed = 0.0f;
        newPour.mLevel = level;
        newPour.mRise = 0.0f;
        newPour.mTilt = Ogre::Quaternion::IDENTITY;
        newPour.mEntity = nullptr;
        newPour.mClip = nullptr;
        newPour.mPhase = -1;
        // A worker mesh with the delivery clips plays them; any other mesh keeps the procedural motion
        const std::string entityName = creature->getOgreNamePrefix() + creature->getName();
        if(mSceneManager->hasEntity(entityName))
        {
            Ogre::Entity* entity = mSceneManager->getEntity(entityName);
            if(entity->hasSkeleton() && entity->getSkeleton()->hasAnimation(TreasuryCreatureRules::pourClimbClip)
                && entity->getSkeleton()->hasAnimation(TreasuryCreatureRules::pourTipClip))
                newPour.mEntity = entity;
        }
        mTreasuryPours.push_back(newPour);
        return;
    }
}

float RenderManager::getTreasuryPourRise(Creature* creature) const
{
    for(const TreasuryPour& pour : mTreasuryPours)
    {
        if(pour.mCreature == creature)
            return pour.mRise;
    }
    return 0.0f;
}

void RenderManager::updateTreasuryPours(Ogre::Real timeSinceLastFrame)
{
    for(std::vector<TreasuryPour>::iterator it = mTreasuryPours.begin(); it != mTreasuryPours.end();)
    {
        Creature* creature = it->mCreature;
        Ogre::SceneNode* node = creature->getEntityNode();
        if(node == nullptr || !creature->getIsOnMap())
        {
            it = mTreasuryPours.erase(it);
            continue;
        }

        // The server keeps turning the creature: take the tilt of the last frame off first
        const Ogre::Quaternion base = node->getOrientation() * it->mTilt.Inverse();
        it->mElapsed += timeSinceLastFrame;
        if(it->mElapsed >= TreasuryCreatureRules::pourDuration || creature->isMoving())
        {
            node->setOrientation(base);
            // Back to the idle pose, unless the creature already got another animation (it walks off)
            if(it->mClip != nullptr && creature->getAnimationState() == it->mClip && !creature->isMoving())
                rrSetObjectAnimationState(creature, EntityAnimation::idle_anim, true);
            it = mTreasuryPours.erase(it);
            updateCreatureStep(creature);
            continue;
        }

        it->mRise = TreasuryCreatureRules::pourRise(it->mElapsed, it->mLevel);
        if(it->mEntity != nullptr)
        {
            // The skeleton clips (climb, pour, climb back down) do the body motion, the pile height only lifts the node
            const int phase = TreasuryCreatureRules::pourClipPhase(it->mElapsed);
            if(phase != it->mPhase)
            {
                it->mPhase = phase;
                const std::string clip = phase == 1 ? TreasuryCreatureRules::pourTipClip : TreasuryCreatureRules::pourClimbClip;
                it->mClip = setEntityAnimation(it->mEntity, clip, true);
                creature->setAnimationState(it->mClip);
            }
            if(it->mClip != nullptr)
            {
                Ogre::Skeleton* skeleton = it->mEntity->getSkeleton();
                it->mClip->setTimePosition(TreasuryCreatureRules::pourClipTime(it->mElapsed,
                    skeleton->getAnimation(TreasuryCreatureRules::pourClimbClip)->getLength(),
                    skeleton->getAnimation(TreasuryCreatureRules::pourTipClip)->getLength()));
                it->mTilt = Ogre::Quaternion::IDENTITY;
            }
            else
                it->mEntity = nullptr;
        }
        if(it->mEntity == nullptr)
        {
            it->mTilt = Ogre::Quaternion(Ogre::Radian(TreasuryCreatureRules::pourLean(it->mElapsed)), Ogre::Vector3::UNIT_X)
                * Ogre::Quaternion(Ogre::Radian(TreasuryCreatureRules::pourSway(it->mElapsed)), Ogre::Vector3::UNIT_Y);
        }
        node->setOrientation(base * it->mTilt);
        updateCreatureStep(creature);
        ++it;
    }
}

void RenderManager::cancelTreasuryPour(Creature* creature)
{
    for(std::vector<TreasuryPour>::iterator it = mTreasuryPours.begin(); it != mTreasuryPours.end();)
    {
        if(creature != nullptr && it->mCreature != creature)
        {
            ++it;
            continue;
        }

        Ogre::SceneNode* node = it->mCreature->getEntityNode();
        if(node != nullptr)
            node->setOrientation(node->getOrientation() * it->mTilt.Inverse());
        it = mTreasuryPours.erase(it);
    }
}

bool RenderManager::createTreasuryEffect(const void* roomKey, const std::string& script, const Ogre::Vector3& position,
    TreasuryEffectKind kind)
{
    // Only what is in view is animated, and a room shows a limited number of effects at once
    Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;
    if(camera != nullptr && !camera->isVisible(position))
        return false;

    TreasuryCreatureRules::SplashBudget* budget = &mTreasurySplashBudget;
    int limit = TreasuryCreatureRules::splashBudget(TreasuryGoldMesh::getDetail());
    float lifetime = TreasuryCreatureRules::splashLifetime;
    if(kind == TreasuryEffectKind::dust)
    {
        budget = &mTreasuryDustBudget;
        limit = TreasuryCreatureRules::dustBudget(TreasuryGoldMesh::getDetail());
        lifetime = TreasuryCreatureRules::dustLifetime;
    }
    else if(kind == TreasuryEffectKind::ambient)
    {
        budget = &mTreasuryAmbientBudget;
        limit = TreasuryCreatureRules::ambientBudget(TreasuryGoldMesh::getDetail());
        lifetime = TreasuryCreatureRules::ambientLifetime;
    }
    if(!budget->tryAcquire(roomKey, limit))
        return false;

    const std::string name = "TreasuryEffect_" + Helper::toString(++mTreasuryEffectNumber);
    rrCreateFreeParticleEffect(name, script, position, nullptr);
    TreasuryEffect effect;
    effect.mName = name;
    effect.mRemaining = lifetime;
    effect.mRoomKey = roomKey;
    effect.mKind = kind;
    mTreasuryEffects.push_back(effect);
    return true;
}

//! \brief Removes expired free particles and releases budgets only for effects that acquired one.
void RenderManager::updateTreasuryEffects(Ogre::Real timeSinceLastFrame)
{
    for(std::vector<TreasuryEffect>::iterator it = mTreasuryEffects.begin(); it != mTreasuryEffects.end();)
    {
        it->mRemaining -= timeSinceLastFrame;
        if(it->mRemaining > 0.0f)
        {
            ++it;
            continue;
        }

        rrDestroyFreeParticleEffect(it->mName);
        if(it->mKind == TreasuryEffectKind::dust)
            mTreasuryDustBudget.release(it->mRoomKey);
        else if(it->mKind == TreasuryEffectKind::ambient)
            mTreasuryAmbientBudget.release(it->mRoomKey);
        else if(it->mKind == TreasuryEffectKind::splash)
            mTreasurySplashBudget.release(it->mRoomKey);
        it = mTreasuryEffects.erase(it);
    }
}

void RenderManager::noteKeeperWealth(const std::string& roomName, int seatId, int tier)
{
    // The local keeper's own buildings use its own gold (startTreasuryPortalDust, startTreasuryHeartDust)
    if(mGameMap == nullptr || mGameMap->getLocalPlayer() == nullptr || mGameMap->getLocalPlayer()->getSeat() == nullptr ||
       mGameMap->getLocalPlayer()->getSeat()->getId() == seatId)
        return;

    if(tier <= 0)
        mForeignWealth.erase(roomName);
    else
        mForeignWealth[roomName] = KeeperWealth::announceLifetime;
}

//! \brief Most full piles tried per update when a dust or ambient effect looks for a free place.
static const size_t TreasuryEffectMaxAttempts = 8;
//! \brief Number of columns of the grid of small offsets that spreads the dust puffs around a point.
static const unsigned int DustSpreadColumns = 7;
//! \brief Number of rows of the grid of small offsets that spreads the dust puffs around a point.
static const unsigned int DustSpreadRows = 5;
//! \brief Column of the dust offset grid that stays centred.
static const float DustSpreadCentreX = 3.0f;
//! \brief Row of the dust offset grid that stays centred.
static const float DustSpreadCentreY = 2.0f;
//! \brief Offset per grid column of a dust puff on a pile or a portal.
static const float DustSpreadStepX = 0.1f;
//! \brief Offset per grid row of a dust puff on a pile or a portal.
static const float DustSpreadStepY = 0.12f;
//! \brief Offset per grid column of a dust puff at the heart.
static const float HeartDustSpreadStepX = 0.05f;
//! \brief Offset per grid row of a dust puff at the heart.
static const float HeartDustSpreadStepY = 0.06f;
//! \brief Height of a dust puff above the surface of a pile.
static const float PileDustHeightOffset = 0.1f;
//! \brief Every n-th ambient effect is a coin slide, the others sparkle.
static const unsigned int AmbientSlideEvery = 3;
//! \brief Number of columns of the grid of small offsets that spreads the ambient effects around a pile.
static const unsigned int AmbientSpreadColumns = 5;
//! \brief Number of rows of the grid of small offsets that spreads the ambient effects around a pile.
static const unsigned int AmbientSpreadRows = 3;
//! \brief Column of the ambient offset grid that stays centred.
static const float AmbientSpreadCentreX = 2.0f;
//! \brief Row of the ambient offset grid that stays centred.
static const float AmbientSpreadCentreY = 1.0f;
//! \brief Offset per grid column of an ambient effect on a pile.
static const float AmbientSpreadStepX = 0.08f;
//! \brief Offset per grid row of an ambient effect on a pile.
static const float AmbientSpreadStepY = 0.1f;
//! \brief Height of a coin slide above the surface of a pile.
static const float CoinSlideHeightOffset = 0.02f;
//! \brief Height of a sparkle above the surface of a pile.
static const float GlintHeightOffset = 0.05f;
//! \brief Lowest value of the random dent position on a pile in texture space.
static const float DentMin = 0.3f;
//! \brief Range of the random part of the dent position on a pile in texture space.
static const float DentSpan = 0.4f;
//! \brief Tile x factor that varies the random dent position horizontally.
static const int DentHashFactorU = 31;
//! \brief Tile y factor that varies the random dent position vertically.
static const int DentHashFactorV = 17;
//! \brief Seed offset that makes the vertical dent position differ from the horizontal one.
static const int DentHashSeedOffsetV = 7;

void RenderManager::updateTreasuryDust(Ogre::Real timeSinceLastFrame)
{
    for(std::map<std::string, Ogre::Real>::iterator it = mForeignWealth.begin(); it != mForeignWealth.end();)
    {
        it->second -= timeSinceLastFrame;
        if(it->second <= 0.0f)
            mForeignWealth.erase(it++);
        else
            ++it;
    }

    mTreasuryDustTimer += timeSinceLastFrame;
    if(mTreasuryDustTimer < TreasuryCreatureRules::dustInterval)
        return;
    mTreasuryDustTimer = 0.0f;
    if(TreasuryCreatureRules::dustBudget(TreasuryGoldMesh::getDetail()) <= 0)
        return;

    startTreasuryPortalDust();
    startTreasuryHeartDust();
    startForeignWealthDust();

    std::vector<TreasuryGoldMesh::FullPile> piles;
    TreasuryGoldMesh::collectFullPiles(piles);
    if(piles.empty())
        return;

    // Walk on through the full piles from where the last attempt stopped; the first one in view whose
    // room still has a free place gets a puff
    const size_t attempts = std::min<size_t>(piles.size(), TreasuryEffectMaxAttempts);
    for(size_t i = 0; i < attempts; ++i)
    {
        const TreasuryGoldMesh::FullPile& pile = piles[mTreasuryDustCursor++ % piles.size()];
        int level = 0;
        const float height = TreasuryGoldMesh::surfaceHeight(static_cast<float>(pile.mX),
            static_cast<float>(pile.mY), level);
        const float offsetX = (static_cast<float>(mTreasuryEffectNumber % DustSpreadColumns) - DustSpreadCentreX) * DustSpreadStepX;
        const float offsetY = (static_cast<float>(mTreasuryEffectNumber % DustSpreadRows) - DustSpreadCentreY) * DustSpreadStepY;
        if(createTreasuryEffect(pile.mRoom, "TreasuryGoldDust", Ogre::Vector3(
            static_cast<Ogre::Real>(pile.mX) + offsetX, static_cast<Ogre::Real>(pile.mY) + offsetY,
            height + PileDustHeightOffset), TreasuryEffectKind::dust))
            return;
    }
}

void RenderManager::startTreasuryPortalDust()
{
    // The client only knows the gold of the local keeper, so only its portals show the dust
    if(mGameMap == nullptr || mGameMap->getLocalPlayer() == nullptr)
        return;

    Seat* seat = mGameMap->getLocalPlayer()->getSeat();
    if(seat == nullptr || !TreasuryCreatureRules::isRichKeeper(seat->getGold(), seat->getGoldMax()))
        return;

    // One puff per portal at most; the view test and the budget of the portal are in createTreasuryEffect
    const std::vector<Room*> portals = mGameMap->getRoomsByTypeAndSeat(RoomType::portal, seat);
    for(Room* portal : portals)
    {
        const std::vector<Tile*> tiles = portal->getCoveredTiles();
        if(tiles.empty())
            continue;

        Tile* tile = tiles[mTreasuryPortalDustCursor++ % tiles.size()];
        const float offsetX = (static_cast<float>(mTreasuryEffectNumber % DustSpreadColumns) - DustSpreadCentreX) * DustSpreadStepX;
        const float offsetY = (static_cast<float>(mTreasuryEffectNumber % DustSpreadRows) - DustSpreadCentreY) * DustSpreadStepY;
        createTreasuryEffect(portal, "TreasuryGoldDust", Ogre::Vector3(
            static_cast<Ogre::Real>(tile->getX()) + offsetX, static_cast<Ogre::Real>(tile->getY()) + offsetY,
            TreasuryCreatureRules::portalDustHeight), TreasuryEffectKind::dust);
    }
}

void RenderManager::startTreasuryHeartDust()
{
    // Same rule as for the portals: only the heart of the local keeper, and only when that keeper is rich
    if(mGameMap == nullptr || mGameMap->getLocalPlayer() == nullptr)
        return;

    Seat* seat = mGameMap->getLocalPlayer()->getSeat();
    if(seat == nullptr || !TreasuryCreatureRules::isRichKeeper(seat->getGold(), seat->getGoldMax()))
        return;

    // The view test and the budget of the room are in createTreasuryEffect
    const std::vector<Room*> hearts = mGameMap->getRoomsByTypeAndSeat(RoomType::dungeonTemple, seat);
    for(Room* heart : hearts)
    {
        Tile* tile = heart->getCentralTile();
        if(tile == nullptr)
            continue;

        const float offsetX = (static_cast<float>(mTreasuryEffectNumber % DustSpreadColumns) - DustSpreadCentreX) * HeartDustSpreadStepX;
        const float offsetY = (static_cast<float>(mTreasuryEffectNumber % DustSpreadRows) - DustSpreadCentreY) * HeartDustSpreadStepY;
        createTreasuryEffect(heart, "TreasuryHeartDust", Ogre::Vector3(
            static_cast<Ogre::Real>(tile->getX()) + offsetX, static_cast<Ogre::Real>(tile->getY()) + offsetY,
            TreasuryCreatureRules::heartDustHeight), TreasuryEffectKind::dust);
    }
}

void RenderManager::startForeignWealthDust()
{
    if(mGameMap == nullptr || mGameMap->getLocalPlayer() == nullptr || mGameMap->getLocalPlayer()->getSeat() == nullptr)
        return;

    const Seat* localSeat = mGameMap->getLocalPlayer()->getSeat();
    for(std::map<std::string, Ogre::Real>::iterator it = mForeignWealth.begin(); it != mForeignWealth.end();)
    {
        Room* room = mGameMap->getRoomByName(it->first);
        if(room == nullptr || room->getSeat() == localSeat ||
           (room->getType() != RoomType::portal && room->getType() != RoomType::dungeonTemple))
        {
            mForeignWealth.erase(it++);
            continue;
        }
        ++it;

        const bool isHeart = (room->getType() == RoomType::dungeonTemple);
        Tile* tile = nullptr;
        if(isHeart)
        {
            tile = room->getCentralTile();
        }
        else
        {
            const std::vector<Tile*> tiles = room->getCoveredTiles();
            if(!tiles.empty())
                tile = tiles[mTreasuryPortalDustCursor++ % tiles.size()];
        }

        // Fog: the dust only shows while the local keeper sees the tile of the heart or portal
        if(tile == nullptr || !tile->getLocalPlayerHasVision())
            continue;

        const float spread = isHeart ? 0.05f : 0.1f;
        const float offsetX = (static_cast<float>(mTreasuryEffectNumber % DustSpreadColumns) - DustSpreadCentreX) * spread;
        const float offsetY = (static_cast<float>(mTreasuryEffectNumber % DustSpreadRows) - DustSpreadCentreY) * spread * 1.2f;
        createTreasuryEffect(room, isHeart ? "TreasuryHeartDust" : "TreasuryGoldDust", Ogre::Vector3(
            static_cast<Ogre::Real>(tile->getX()) + offsetX, static_cast<Ogre::Real>(tile->getY()) + offsetY,
            isHeart ? TreasuryCreatureRules::heartDustHeight : TreasuryCreatureRules::portalDustHeight),
            TreasuryEffectKind::dust);
    }
}

void RenderManager::updateTreasuryAmbient(Ogre::Real timeSinceLastFrame)
{
    mTreasuryAmbientTimer += timeSinceLastFrame;
    if(mTreasuryAmbientTimer < TreasuryCreatureRules::ambientInterval)
        return;
    mTreasuryAmbientTimer = 0.0f;
    if(TreasuryCreatureRules::ambientBudget(TreasuryGoldMesh::getDetail()) <= 0)
        return;

    std::vector<TreasuryGoldMesh::FullPile> piles;
    TreasuryGoldMesh::collectPiles(piles, TreasuryCreatureRules::slideLevel);
    if(piles.empty())
        return;

    // Now and then a few coins slide down a slope, otherwise the gold and the gems sparkle. The first pile in
    // view whose room still has a free place gets the effect.
    const bool slide = (mTreasuryEffectNumber % AmbientSlideEvery) == 0;
    const size_t attempts = std::min<size_t>(piles.size(), TreasuryEffectMaxAttempts);
    for(size_t i = 0; i < attempts; ++i)
    {
        const TreasuryGoldMesh::FullPile& pile = piles[mTreasuryAmbientCursor++ % piles.size()];
        if(!slide && pile.mLevel < TreasuryCreatureRules::glintLevel)
            continue;

        int level = 0;
        const float height = TreasuryGoldMesh::surfaceHeight(static_cast<float>(pile.mX),
            static_cast<float>(pile.mY), level);
        const float offsetX = (static_cast<float>(mTreasuryAmbientCursor % AmbientSpreadColumns) - AmbientSpreadCentreX) * AmbientSpreadStepX;
        const float offsetY = (static_cast<float>(mTreasuryAmbientCursor % AmbientSpreadRows) - AmbientSpreadCentreY) * AmbientSpreadStepY;
        const std::string script = slide ? "TreasuryCoinSlide" : "TreasuryGlint";
        if(createTreasuryEffect(pile.mRoom, script, Ogre::Vector3(
            static_cast<Ogre::Real>(pile.mX) + offsetX, static_cast<Ogre::Real>(pile.mY) + offsetY,
            height + (slide ? CoinSlideHeightOffset : GlintHeightOffset)), TreasuryEffectKind::ambient))
            return;
    }
}

void RenderManager::startTreasuryPileChange(Ogre::SceneNode* node, const std::string& entityName, Tile* tile,
    int oldLevel, int newLevel, Ogre::Entity* entity, const std::string& pileMeshName)
{
    if(node == nullptr || tile == nullptr || oldLevel < 0 || oldLevel == newLevel
        || TreasuryGoldMesh::getDetail() == TreasuryGoldMesh::Detail::off)
        return;

    // Only what is in view is animated
    Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;
    const Ogre::Vector3 position(static_cast<Ogre::Real>(tile->getX()), static_cast<Ogre::Real>(tile->getY()), 0.0f);
    if(camera != nullptr && !camera->isVisible(position))
        return;

    const bool taken = newLevel < oldLevel;

    // At the full detail a taken pile gets a local dent (a bowl that forms where the gold was taken and fills up
    // again) instead of dipping as a whole. The dent is drawn by a dynamic copy of the pile.
    float dentU = TreasuryDentTileCentre;
    float dentV = TreasuryDentTileCentre;
    Ogre::ManualObject* dentObject = nullptr;
    if(taken && entity != nullptr && newLevel > 0 && TreasuryCreatureRules::dentLocalDepth > 0.0f)
    {
        ++mTreasuryDentNumber;
        dentU = DentMin + DentSpan * TreasuryGoldLayer::hash01(tile->getX() * DentHashFactorU + tile->getY(), mTreasuryDentNumber);
        dentV = DentMin + DentSpan * TreasuryGoldLayer::hash01(tile->getY() * DentHashFactorV + tile->getX(), mTreasuryDentNumber + DentHashSeedOffsetV);
        dentObject = TreasuryGoldMesh::createDentedPile(mSceneManager, pileMeshName, dentU, dentV,
            TreasuryCreatureRules::dentRadius);
    }

    TreasuryPileSettle settle;
    settle.mEntityName = entityName;
    settle.mNode = node;
    settle.mElapsed = 0.0f;
    settle.mFrom = TreasuryCreatureRules::pileSettleFrom(oldLevel, newLevel);
    settle.mTaken = taken;
    settle.mLocalDent = (dentObject != nullptr);
    node->setScale(1.0f, 1.0f, settle.mFrom);
    mTreasuryPileSettles.push_back(settle);

    if(dentObject != nullptr)
    {
        node->detachObject(entity);
        node->attachObject(dentObject);
        TreasuryPileDent dent;
        dent.mEntityName = entityName;
        dent.mOgreName = entity->getName();
        dent.mNode = node;
        dent.mEntity = entity;
        dent.mObject = dentObject;
        dent.mMeshName = pileMeshName;
        dent.mU = dentU;
        dent.mV = dentV;
        dent.mElapsed = 0.0f;
        mTreasuryPileDents.push_back(dent);
    }

    if(!taken)
        return;

    // Taking gold leaves a dent, and coins roll away from it
    int level = 0;
    const float height = TreasuryGoldMesh::surfaceHeight(position.x + dentU - TreasuryDentTileCentre,
        position.y + dentV - TreasuryDentTileCentre, level);
    const void* roomKey = tile->getCoveringRoom() != nullptr ?
        static_cast<const void*>(tile->getCoveringRoom()) : static_cast<const void*>(tile);
    if(createTreasuryEffect(roomKey, "TreasuryCoinRoll",
        Ogre::Vector3(position.x + dentU - TreasuryDentTileCentre, position.y + dentV - TreasuryDentTileCentre,
            height + TreasuryCoinEffectHeightOffset),
        TreasuryEffectKind::ambient) && SoundEffectsManager::getSingletonPtr() != nullptr)
        SoundEffectsManager::getSingleton().playSpatialSound("Rooms/Treasury/CoinStep", position.x, position.y);
}

float RenderManager::getTreasuryCameraDistance(const Ogre::Vector3& position) const
{
    Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;
    if(camera == nullptr)
        return 0.0f;

    return (position - camera->getDerivedPosition()).length();
}

void RenderManager::rrTreasuryDetailChanged()
{
    // A pile that is being dented is given back first; the piles themselves are drawn again below
    while(!mTreasuryPileDents.empty())
        finishTreasuryDent(mTreasuryPileDents.back().mEntityName);

    // Every pile and every floor gold heap (not the ones a creature carries) is queued for the new setting
    mTreasuryRebuildQueue.clear();
    mTreasuryRebuildIndex = 0;
    for(std::map<RenderedMovableEntity*, TreasuryPileInfo>::const_iterator it = mTreasuryPiles.begin();
        it != mTreasuryPiles.end(); ++it)
        mTreasuryRebuildQueue.push_back(std::make_pair(it->first, true));
    for(std::map<RenderedMovableEntity*, TreasuryBuriedObject>::const_iterator it = mTreasuryBuriedObjects.begin();
        it != mTreasuryBuriedObjects.end(); ++it)
    {
        Ogre::SceneNode* node = it->first->getEntityNode();
        if(it->first->getObjectType() == GameEntityType::treasuryObject && node != nullptr
            && node->getParent() == mRoomSceneNode)
            mTreasuryRebuildQueue.push_back(std::make_pair(it->first, false));
    }

    // The sacks of the thieves follow the option at once: they go away at off and come back otherwise
    if(mGameMap != nullptr)
    {
        const std::vector<Creature*>& creatures = mGameMap->getCreatures();
        for(Creature* creature : creatures)
            rrRefreshCreatureGoldSack(creature);
    }
}

void RenderManager::updateTreasuryRebuild()
{
    int budget = TreasuryCreatureRules::rebuildPerFrame;
    while(budget > 0 && mTreasuryRebuildIndex < mTreasuryRebuildQueue.size())
    {
        const std::pair<RenderedMovableEntity*, bool> item = mTreasuryRebuildQueue[mTreasuryRebuildIndex];
        ++mTreasuryRebuildIndex;

        // An entity that went away in the meantime is not listed any more
        NodeType nodeType = NodeType::MTILES_NODE;
        if(item.second)
        {
            std::map<RenderedMovableEntity*, TreasuryPileInfo>::const_iterator pile = mTreasuryPiles.find(item.first);
            if(pile == mTreasuryPiles.end())
                continue;
            nodeType = pile->second.mNodeType;
        }
        else
        {
            Ogre::SceneNode* node = item.first->getEntityNode();
            if(mTreasuryBuriedObjects.find(item.first) == mTreasuryBuriedObjects.end() || node == nullptr
                || node->getParent() != mRoomSceneNode)
                continue;
        }

        item.first->destroyMesh(nodeType);
        item.first->createMesh(nodeType);
        --budget;
    }

    if(mTreasuryRebuildIndex >= mTreasuryRebuildQueue.size() && !mTreasuryRebuildQueue.empty())
    {
        mTreasuryRebuildQueue.clear();
        mTreasuryRebuildIndex = 0;
    }
}

void RenderManager::updateTreasuryLod(Ogre::Real timeSinceLastFrame)
{
    mTreasuryLodTimer += timeSinceLastFrame;
    if(mTreasuryLodTimer < TreasuryCreatureRules::lodInterval)
        return;

    mTreasuryLodTimer = 0.0f;
    // Only full detail changes with distance; reduced and off use the coarse round surface everywhere
    if(TreasuryGoldMesh::getDetail() != TreasuryGoldMesh::Detail::full || mViewport == nullptr
        || mViewport->getCamera() == nullptr)
        return;

    // The piles that cross the distance (with hysteresis), a limited number per check; a settling pile waits
    std::vector<std::pair<RenderedMovableEntity*, bool> > switches;
    for(std::map<RenderedMovableEntity*, TreasuryPileInfo>::const_iterator it = mTreasuryPiles.begin();
        it != mTreasuryPiles.end(); ++it)
    {
        const bool reduced = TreasuryCreatureRules::lodReducedAt(it->second.mFar,
            getTreasuryCameraDistance(it->first->getPosition()));
        if(reduced == it->second.mFar || isTreasuryPileSettling(it->first->getName()))
            continue;

        switches.push_back(std::make_pair(it->first, reduced));
        if(static_cast<int>(switches.size()) >= TreasuryCreatureRules::lodSwitchesPerUpdate)
            break;
    }

    for(std::vector<std::pair<RenderedMovableEntity*, bool> >::const_iterator it = switches.begin();
        it != switches.end(); ++it)
    {
        RenderedMovableEntity* entity = it->first;
        const NodeType nodeType = mTreasuryPiles[entity].mNodeType;
        mTreasuryPileFarOverride = it->second ? 1 : 0;
        entity->destroyMesh(nodeType);
        entity->createMesh(nodeType);
        mTreasuryPileFarOverride = -1;
        mTreasuryBatch.hideUntilBatched(entity->getName());
    }
}

void RenderManager::updateTreasuryDents(Ogre::Real timeSinceLastFrame)
{
    std::vector<std::string> finished;
    for(std::vector<TreasuryPileDent>::iterator it = mTreasuryPileDents.begin(); it != mTreasuryPileDents.end(); ++it)
    {
        it->mElapsed += timeSinceLastFrame;
        if(it->mElapsed >= TreasuryCreatureRules::pileSettleTime)
        {
            finished.push_back(it->mEntityName);
            continue;
        }

        TreasuryGoldMesh::updateDentedPile(it->mObject, it->mMeshName, it->mU, it->mV,
            TreasuryCreatureRules::dentRadius,
            TreasuryCreatureRules::dentLocalDepth * TreasuryCreatureRules::localDentFactor(it->mElapsed));
    }
    for(const std::string& name : finished)
        finishTreasuryDent(name);
}

void RenderManager::finishTreasuryDent(const std::string& entityName)
{
    for(std::vector<TreasuryPileDent>::iterator it = mTreasuryPileDents.begin(); it != mTreasuryPileDents.end(); ++it)
    {
        if(it->mEntityName != entityName)
            continue;

        // The dynamic copy goes away (destroying it also detaches it), the entity of the pile is drawn again
        mSceneManager->destroyManualObject(it->mObject);
        if(mSceneManager->hasEntity(it->mOgreName))
            it->mNode->attachObject(it->mEntity);
        mTreasuryPileDents.erase(it);
        return;
    }
}

void RenderManager::updateTreasuryPileSettles(Ogre::Real timeSinceLastFrame)
{
    updateTreasuryDents(timeSinceLastFrame);
    for(std::vector<TreasuryPileSettle>::iterator it = mTreasuryPileSettles.begin(); it != mTreasuryPileSettles.end();)
    {
        it->mElapsed += timeSinceLastFrame;
        it->mNode->setScale(1.0f, 1.0f, TreasuryCreatureRules::pileSettleScale(it->mFrom,
            it->mTaken && !it->mLocalDent, it->mElapsed));
        if(it->mElapsed >= TreasuryCreatureRules::pileSettleTime)
        {
            mTreasuryBatch.pileSettled(it->mEntityName);
            it = mTreasuryPileSettles.erase(it);
        }
        else
            ++it;
    }
}

bool RenderManager::isTreasuryPileSettling(const std::string& entityName) const
{
    for(std::vector<TreasuryPileSettle>::const_iterator it = mTreasuryPileSettles.begin();
        it != mTreasuryPileSettles.end(); ++it)
    {
        if(it->mEntityName == entityName)
            return true;
    }
    return false;
}

void RenderManager::cancelTreasuryPileSettle(const std::string& entityName)
{
    finishTreasuryDent(entityName);
    for(std::vector<TreasuryPileSettle>::iterator it = mTreasuryPileSettles.begin(); it != mTreasuryPileSettles.end();)
    {
        if(it->mEntityName == entityName)
            it = mTreasuryPileSettles.erase(it);
        else
            ++it;
    }
}

void RenderManager::registerBuriedObject(RenderedMovableEntity* entity, float objectHeight)
{
    TreasuryBuriedObject buried;
    buried.mHeight = objectHeight;
    buried.mCurrent = 0.0f;
    buried.mTarget = 0.0f;
    mTreasuryBuriedObjects[entity] = buried;
    // A new object stands at its depth at once, only a change of the pile is animated
    const float lift = getBuriedLift(entity, true);
    if(lift > 0.0f && entity->getEntityNode() != nullptr)
        entity->getEntityNode()->setPosition(entity->getPosition() + Ogre::Vector3(0.0f, 0.0f, lift));
}

void RenderManager::refreshBuriedObjectsOnTile(Tile* tile)
{
    if(tile == nullptr || mTreasuryBuriedObjects.empty())
        return;

    for(std::map<RenderedMovableEntity*, TreasuryBuriedObject>::iterator it = mTreasuryBuriedObjects.begin();
        it != mTreasuryBuriedObjects.end(); ++it)
    {
        const Ogre::Vector3 position = it->first->getPosition();
        if(static_cast<int>(position.x + 0.5f) != tile->getX() || static_cast<int>(position.y + 0.5f) != tile->getY())
            continue;

        int level = 0;
        const float surface = TreasuryGoldMesh::surfaceHeight(position.x, position.y, level);
        it->second.mTarget = TreasuryCreatureRules::buriedLift(surface, level, it->second.mHeight);
        // Only what is in view is animated, the rest takes its depth at once
        Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;
        if(camera == nullptr || !camera->isVisible(position) ||
            TreasuryGoldMesh::getDetail() == TreasuryGoldMesh::Detail::off)
        {
            it->second.mCurrent = it->second.mTarget;
            Ogre::SceneNode* node = it->first->getEntityNode();
            if(node != nullptr && node->getParent() == mRoomSceneNode)
                node->setPosition(position + Ogre::Vector3(0.0f, 0.0f, it->second.mCurrent));
        }
    }
}

void RenderManager::updateTreasuryBuriedObjects(Ogre::Real timeSinceLastFrame)
{
    for(std::map<RenderedMovableEntity*, TreasuryBuriedObject>::iterator it = mTreasuryBuriedObjects.begin();
        it != mTreasuryBuriedObjects.end(); ++it)
    {
        TreasuryBuriedObject& buried = it->second;
        if(buried.mCurrent == buried.mTarget)
            continue;

        buried.mCurrent = TreasuryCreatureRules::buriedStep(buried.mCurrent, buried.mTarget, timeSinceLastFrame);
        Ogre::SceneNode* node = it->first->getEntityNode();
        // A carried object hangs on its carrier and is not moved here
        if(node != nullptr && node->getParent() == mRoomSceneNode)
            node->setPosition(it->first->getPosition() + Ogre::Vector3(0.0f, 0.0f, buried.mCurrent));
    }
}

float RenderManager::getBuriedLift(RenderedMovableEntity* entity, bool settleAtOnce)
{
    std::map<RenderedMovableEntity*, TreasuryBuriedObject>::iterator it = mTreasuryBuriedObjects.find(entity);
    if(it == mTreasuryBuriedObjects.end())
        return 0.0f;

    Ogre::SceneNode* node = entity->getEntityNode();
    // A carried object hangs on its carrier
    if(node == nullptr || node->getParent() != mRoomSceneNode)
        return 0.0f;

    const Ogre::Vector3 position = entity->getPosition();
    int level = 0;
    const float surface = TreasuryGoldMesh::surfaceHeight(position.x, position.y, level);
    it->second.mTarget = TreasuryCreatureRules::buriedLift(surface, level, it->second.mHeight);
    if(settleAtOnce)
        it->second.mCurrent = it->second.mTarget;
    return it->second.mCurrent;
}

//! \brief Moves both procedural falls of the creature to their end; the next frame update applies the lying pose.
void RenderManager::rrSettleCreatureFall(const Creature* creature)
{
    for(CreatureDropAnimation& dropAnimation : mCreatureDropAnimations)
    {
        if(dropAnimation.mCreature == creature)
            dropAnimation.mElapsed = std::max(dropAnimation.mElapsed, CREATURE_DROP_ANIMATION_DURATION);
    }
    for(CreatureDeathVariant& variant : mCreatureDeathVariants)
    {
        if(variant.mCreature == creature)
            variant.mElapsed = std::max(variant.mElapsed, variant.mDuration);
    }
}

bool RenderManager::rrIsCreatureDown(const Creature* creature) const
{
    if(creature == nullptr)
        return false;

    const Ogre::AnimationState* state = creature->getAnimationState();
    if((state != nullptr) && ((state->getAnimationName() == EntityAnimation::die_anim) ||
       (state->getAnimationName() == "CorpseDecay")))
        return true;

    for(const CreatureGroundPose& pose : mCreatureGroundPoses)
    {
        if(pose.mCreature == creature)
            return true;
    }
    for(const CreatureDropAnimation& dropAnimation : mCreatureDropAnimations)
    {
        if((dropAnimation.mCreature == creature) && dropAnimation.mLieOnGround)
            return true;
    }
    return false;
}

void RenderManager::rrRefreshCreatureGoldSack(Creature* creature)
{
    // Only a creature that carries stolen gold shows a sack
    if(creature == nullptr || creature->getDefinition() == nullptr
        || creature->getEntityNode() == nullptr || !creature->getIsOnMap())
        return;

    // The size follows the stolen gold still carried, as the server sent it. Wages and other carried gold never show.
    // Nothing is shown when the creature carries no stolen gold or the treasury detail option is off.
    std::string sackMesh;
    if(creature->getGoldStolen() > 0)
        sackMesh = LooseGoldMesh::prepareSack(mSceneManager, TreasuryObject::getMeshNameForGold(creature->getGoldStolen()));

    for(std::vector<TreasuryThiefSack>::iterator it = mTreasuryThiefSacks.begin(); it != mTreasuryThiefSacks.end(); ++it)
    {
        if(it->mCreature != creature)
            continue;

        if(it->mSackMesh == sackMesh)
            return;

        removeTreasuryThiefSack(creature);
        break;
    }

    if(sackMesh.empty())
        return;

    const std::string creatureName = creature->getOgreNamePrefix() + creature->getName();
    if(!mSceneManager->hasEntity(creatureName))
        return;

    const std::string sackName = "TreasuryThiefSack_" + creatureName;
    if(mSceneManager->hasEntity(sackName))
        return;

    // The sack hangs at the belt of the thief, at hip height at its side; it does not shrink with the creature
    Ogre::Entity* creatureEntity = mSceneManager->getEntity(creatureName);
    Ogre::SceneNode* sackNode = creature->getEntityNode()->createChildSceneNode(sackName + "_node");
    sackNode->setInheritScale(false);
    sackNode->setScale(TreasuryThiefSackScale, TreasuryThiefSackScale, TreasuryThiefSackScale);
    const Ogre::AxisAlignedBox& creatureBox = creatureEntity->getBoundingBox();
    const float boxHeight = creatureBox.getSize().z;
    const float halfWidth = creatureBox.getSize().x * 0.5f;
    const float side = std::min(halfWidth * TreasuryThiefSackSideFactor, boxHeight * TreasuryThiefSackSideMaxHeightFactor);
    sackNode->setPosition(Ogre::Vector3(side, creatureBox.getMinimum().y * TreasuryThiefSackFrontFactor,
        creatureBox.getMinimum().z + boxHeight * TreasuryThiefSackHeightFactor));
    Ogre::Entity* sack = mSceneManager->createEntity(sackName, sackMesh + ".mesh");
    sackNode->attachObject(sack);

    TreasuryThiefSack thiefSack;
    thiefSack.mCreature = creature;
    thiefSack.mSackName = sackName;
    thiefSack.mSackMesh = sackMesh;
    mTreasuryThiefSacks.push_back(thiefSack);
}

void RenderManager::removeTreasuryThiefSack(Creature* creature)
{
    for(std::vector<TreasuryThiefSack>::iterator it = mTreasuryThiefSacks.begin(); it != mTreasuryThiefSacks.end(); ++it)
    {
        if(it->mCreature != creature)
            continue;

        const std::string nodeName = it->mSackName + "_node";
        if(mSceneManager->hasEntity(it->mSackName))
        {
            Ogre::Entity* sack = mSceneManager->getEntity(it->mSackName);
            sack->detachFromParent();
            mSceneManager->destroyEntity(sack);
        }
        if(mSceneManager->hasSceneNode(nodeName))
            mSceneManager->destroySceneNode(nodeName);
        mTreasuryThiefSacks.erase(it);
        return;
    }
}

void RenderManager::refreshTreasuryGlow(int x, int y)
{
    // One warm light per small patch of tiles, strong when the piles in it are full
    const int patchSize = 3;
    const int originX = x / patchSize * patchSize;
    const int originY = y / patchSize * patchSize;
    const std::string name = "TreasuryGlow_" + Helper::toString(originX) + "_" + Helper::toString(originY);
    const TreasuryGoldMesh::Glow glow = TreasuryGoldMesh::glowOfPatch(originX, originY, patchSize);

    if(glow.mStrength <= 0.0f)
    {
        mTreasuryGlowPatches.erase(name);
        destroyTreasuryGlowLight(name);
        return;
    }

    TreasuryGlowPatch patch;
    patch.mStrength = glow.mStrength;
    patch.mX = glow.mX;
    patch.mY = glow.mY;
    patch.mRoom = glow.mRoom;
    mTreasuryGlowPatches[name] = patch;
    // A patch that has a light follows its pile at once; which patches get one is chosen with the next update
    if(mTreasuryGlowLights.find(name) != mTreasuryGlowLights.end())
        setTreasuryGlowLight(name, patch);
    mTreasuryGlowDirty = true;
}

void RenderManager::updateTreasuryGlow(Ogre::Real timeSinceLastFrame)
{
    mTreasuryGlowTimer += timeSinceLastFrame;
    // A change is picked up quickly, but never more often than every tenth of a second; the camera moves
    // all the time, so the lights are chosen again every glowUpdateInterval seconds in any case
    if(!(mTreasuryGlowDirty && mTreasuryGlowTimer >= 0.1f) && mTreasuryGlowTimer < TreasuryCreatureRules::glowUpdateInterval)
        return;

    mTreasuryGlowTimer = 0.0f;
    mTreasuryGlowDirty = false;
    applyTreasuryGlowLights();
}

void RenderManager::applyTreasuryGlowLights()
{
    // The patches near the camera get a light, the nearest first, up to the limit of their room and of the game
    const TreasuryGoldMesh::Detail detail = TreasuryGoldMesh::getDetail();
    const int perRoomLimit = TreasuryCreatureRules::glowLimitPerRoom(detail);
    const int totalLimit = TreasuryCreatureRules::glowLimitTotal(detail);
    Ogre::Camera* camera = mViewport != nullptr ? mViewport->getCamera() : nullptr;

    std::vector<std::pair<float, std::string> > candidates;
    for(std::map<std::string, TreasuryGlowPatch>::const_iterator it = mTreasuryGlowPatches.begin();
        it != mTreasuryGlowPatches.end(); ++it)
    {
        float distance = 0.0f;
        if(camera != nullptr)
        {
            const Ogre::Vector3 lightPosition(it->second.mX, it->second.mY, 0.8f);
            distance = (lightPosition - camera->getDerivedPosition()).length();
            if(distance > TreasuryCreatureRules::glowViewDistance)
                continue;
        }
        candidates.push_back(std::make_pair(distance, it->first));
    }
    std::sort(candidates.begin(), candidates.end());

    std::set<std::string> wanted;
    std::map<const void*, int> perRoom;
    for(std::vector<std::pair<float, std::string> >::const_iterator it = candidates.begin(); it != candidates.end(); ++it)
    {
        if(static_cast<int>(wanted.size()) >= totalLimit)
            break;

        int& count = perRoom[mTreasuryGlowPatches[it->second].mRoom];
        if(count >= perRoomLimit)
            continue;

        ++count;
        wanted.insert(it->second);
    }

    std::vector<std::string> unwanted;
    for(const std::string& name : mTreasuryGlowLights)
    {
        if(wanted.find(name) == wanted.end())
            unwanted.push_back(name);
    }
    for(const std::string& name : unwanted)
        destroyTreasuryGlowLight(name);

    for(const std::string& name : wanted)
        setTreasuryGlowLight(name, mTreasuryGlowPatches[name]);
}

void RenderManager::setTreasuryGlowLight(const std::string& name, const TreasuryGlowPatch& patch)
{
    Ogre::Light* light;
    if(mSceneManager->hasLight(name))
        light = mSceneManager->getLight(name);
    else
    {
        light = mSceneManager->createLight(name);
        light->setType(Ogre::Light::LT_POINT);
        light->setCastShadows(false);
        light->setAttenuation(5.0f, 1.0f, 0.12f, 0.05f);
        light->setSpecularColour(Ogre::ColourValue::Black);
        light->setLightMask(ROOM_LIGHT_MASK);
        Ogre::SceneNode* node = mLightSceneNode->createChildSceneNode(name + "_node");
        node->attachObject(light);
    }
    mTreasuryGlowLights.insert(name);
    light->getParentSceneNode()->setPosition(Ogre::Vector3(patch.mX, patch.mY, 0.8f));
    light->setDiffuseColour(Ogre::ColourValue(1.0f, 0.72f, 0.3f) * (0.5f * patch.mStrength));
}

void RenderManager::destroyTreasuryGlowLight(const std::string& name)
{
    if(mSceneManager->hasLight(name))
    {
        Ogre::Light* light = mSceneManager->getLight(name);
        Ogre::SceneNode* node = light->getParentSceneNode();
        if(node != nullptr)
            node->detachObject(light);
        mSceneManager->destroyLight(light);
        if(node != nullptr)
            mSceneManager->destroySceneNode(node);
    }
    mTreasuryGlowLights.erase(name);
}

void RenderManager::clearTreasuryEffects()
{
    for(const TreasuryEffect& effect : mTreasuryEffects)
        rrDestroyFreeParticleEffect(effect.mName);
    mTreasuryEffects.clear();
    mTreasurySplashBudget.clear();
    mTreasuryDustBudget.clear();
    mTreasuryAmbientBudget.clear();
    mTreasuryLastSplash.clear();
    mTreasuryPileSettles.clear();
    while(!mTreasuryPileDents.empty())
        finishTreasuryDent(mTreasuryPileDents.back().mEntityName);
    mTreasuryBatch.clear();
    mTreasuryBuriedObjects.clear();
    mTreasuryPiles.clear();
    mTreasuryRebuildQueue.clear();
    mTreasuryRebuildIndex = 0;
    while(!mTreasuryThiefSacks.empty())
        removeTreasuryThiefSack(mTreasuryThiefSacks.back().mCreature);
    for(const std::string& name : mTreasuryGlowLights)
    {
        if(!mSceneManager->hasLight(name))
            continue;
        Ogre::Light* light = mSceneManager->getLight(name);
        Ogre::SceneNode* glowNode = light->getParentSceneNode();
        if(glowNode != nullptr)
            glowNode->detachObject(light);
        mSceneManager->destroyLight(light);
        if(glowNode != nullptr)
            mSceneManager->destroySceneNode(glowNode);
    }
    mTreasuryGlowLights.clear();
    mTreasuryGlowPatches.clear();
    mTreasuryGlowDirty = false;
    TreasuryGoldMesh::clearPiles();
}

Ogre::ParticleSystem* RenderManager::rrEntityAddParticleEffect(GameEntity* entity, const std::string& particleName,
    const std::string& particleScript)
{
    Ogre::SceneNode* node = entity->getEntityNode();
    if(particleScript.empty())
        return nullptr;

    Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(particleName, particleScript);

    // The mouth effect of a creature type (MouthEffect of creatures.cfg, the fire of a boss) hangs on the bone of its
    // mouth when the model has it; every other effect, and the mouth effect of a model without the bone, on the node
    if(entity->getObjectType() == GameEntityType::creature)
    {
        const CreatureDefinition* definition = static_cast<Creature*>(entity)->getDefinition();
        const std::string entityName = entity->getOgreNamePrefix() + entity->getName();
        if((definition != nullptr) && !definition->getMouthBone().empty() &&
           (definition->getMouthEffect() == particleScript) && mSceneManager->hasEntity(entityName))
        {
            Ogre::Entity* body = mSceneManager->getEntity(entityName);
            if(body->hasSkeleton() && body->getSkeleton()->hasBone(definition->getMouthBone()))
            {
                body->attachObjectToBone(definition->getMouthBone(), particleSystem);
                return particleSystem;
            }
        }
    }

    node->attachObject(particleSystem);

    return particleSystem;
}

//! \brief Detaches the effect from the node or the bone it hangs on and destroys it.
void RenderManager::rrEntityRemoveParticleEffect(GameEntity* entity, Ogre::ParticleSystem* particleSystem)
{
    if(particleSystem == nullptr)
        return;

    if(particleSystem->isAttached())
        particleSystem->detachFromParent();
    mSceneManager->destroyParticleSystem(particleSystem);
}

std::string RenderManager::consoleListAnimationsForMesh(const std::string& meshName)
{
    if(!Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(meshName + ".mesh"))
        return "\nmesh not available for " + meshName;

    std::string name = meshName + "consoleListAnimationsForMesh";
    Ogre::Entity* objectEntity = msSingleton->mSceneManager->createEntity(name, meshName + ".mesh");
    if (!objectEntity->hasSkeleton())
        return "\nNo skeleton for " + meshName;

    std::string ret;
    Ogre::AnimationStateSet* animationSet = objectEntity->getAllAnimationStates();
    if(animationSet != nullptr)
    {
        for(Ogre::AnimationStateIterator asi =
            animationSet->getAnimationStateIterator(); asi.hasMoreElements(); asi.moveNext())
        {
            std::string animName = asi.peekNextValue()->getAnimationName();
            ret += "\nAnimation: " + animName;
        }
    }

#if defined(OGRE_VERSION) && OGRE_VERSION < 0x10A00
    // For Ogre < 1.10 we still need to use Skeleton::BoneIterator
    Ogre::Skeleton::BoneIterator boneIterator = objectEntity->getSkeleton()->getBoneIterator();
    while (boneIterator.hasMoreElements())
    {
        std::string boneName = boneIterator.getNext()->getName();
        ret += "\nBone: " + boneName;
    }
#else
    Ogre::Skeleton::BoneList bones = objectEntity->getSkeleton()->getBones();
    for(const Ogre::Bone* b : bones)
    {
        if(b)
        {
            std::string boneName = b->getName();
            ret += "\nBone: " + boneName;
        }
    }
#endif
    msSingleton->mSceneManager->destroyEntity(objectEntity);
    return ret;
}

void RenderManager::colourizeEntity(Ogre::Entity *ent, const Seat* seat, bool markedForDigging, bool playerHasVision)
{
    // Colorize the the textures
    // Loop over the sub entities in the mesh
    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {
        Ogre::SubEntity *tempSubEntity = ent->getSubEntity(i);

        std::string materialName = tempSubEntity->getMaterialName();
        // If the material name have been modified, we restore the original name
        std::size_t index = materialName.find("@@");
        if(index != std::string::npos)
            materialName = materialName.substr(0, index);

        materialName = colourizeMaterial(materialName, seat, markedForDigging, playerHasVision);
        tempSubEntity->setMaterialName(materialName);
    }
}

std::string RenderManager::colourizeMaterial(const std::string& materialName, const Seat* seat, bool markedForDigging, bool playerHasVision)
{
    if (seat == nullptr && !markedForDigging && playerHasVision)
        return materialName;

    std::stringstream tempSS;

    tempSS.str("");

    // The separator lets colourizeEntity() find the original material name back in
    // the sub entity, so recolouring replaces the suffix instead of stacking a new
    // clone on top of the previous one each time the tile changes hands or vision.
    // It is "@@" rather than the "##" of the outliner/brighter suffixes so that
    // their find("##...") checks never match a colourized name.
    tempSS << materialName << "@@";

    // Create the material name.
    if(seat != nullptr)
        tempSS << "Color_" << seat->getColorId() << "_" ;
    else
        tempSS << "Color_null_" ;

    if (markedForDigging)
        tempSS << "dig_";
    else if(!playerHasVision)
        tempSS << "novision_";

    Ogre::MaterialPtr requestedMaterial = Ogre::MaterialManager::getSingleton().getByName(tempSS.str());

    // std::cout << "\nCloning material:  " << tempSS.str();

    // If this texture has been copied and colourized, we can return
#if defined(OGRE_VERSION) && OGRE_VERSION < 0x10A00
    if (!requestedMaterial.isNull())
#else
    if (requestedMaterial)
#endif
        return tempSS.str();

    // If not yet, then do so

    // Check to see if we find a seat with the requested color, if not then just use the original, uncolored material.
    if (seat == nullptr && !markedForDigging && playerHasVision)
        return materialName;

    Ogre::MaterialPtr oldMaterial = Ogre::MaterialManager::getSingleton().getByName(materialName);
    
    //std::cout << "\nMaterial does not exist, creating a new one.";
    
    Ogre::MaterialPtr newMaterial = oldMaterial->clone(tempSS.str());
    bool cloned = mShaderGenerator->cloneShaderBasedTechniques(*oldMaterial,
                                                               *newMaterial);
    if(!cloned)
    {
        OD_LOG_ERR("Failed to clone rtss for material: " + materialName);
    }

    // Loop over the techniques for the new material
    for (unsigned int j = 0; j < newMaterial->getNumTechniques(); ++j)
    {
        Ogre::Technique* technique = newMaterial->getTechnique(j);
        Ogre::String techniqueName = technique->getName();
        if (technique->getNumPasses() == 0 || techniqueName.find("ZPrePassScheme") != Ogre::String::npos)
            continue;

        if (seat != nullptr)
        {
            // Color the material with the Seat's color.
            Ogre::ColourValue color = seat->getColorValue();
            color.a = 1.0;
            technique->getPass(technique->getNumPasses() -1 )->getFragmentProgramParameters()->setNamedConstant("seatColor", color) ;

            

        }
        if(markedForDigging)
        {
            Ogre::Pass* markPass = technique->createPass();
            *markPass = *technique->getPass(0);
            Ogre::HighLevelGpuProgramManager& programManager = Ogre::HighLevelGpuProgramManager::getSingleton();
            if(!programManager.resourceExists("Custom_color", "Graphics"))
            {
                Ogre::HighLevelGpuProgramPtr fragmentProgram = programManager.createProgram("Custom_color", "Graphics", "glsl", Ogre::GpuProgramType::GPT_FRAGMENT_PROGRAM);
                fragmentProgram->setSourceFile("Custom_color.frag");
            }
            markPass->setFragmentProgram("Custom_color", "Graphics");
            Ogre::ColourValue markColor(Tile::DIG_MARK_COLOUR);
            markPass->getFragmentProgramParameters()->setNamedConstant("color", markColor);
            markPass->getFragmentProgramParameters()->setNamedConstant("ambient", markColor);
            markPass->setLightingEnabled(false);
            markPass->setSceneBlending(Ogre::SBT_TRANSPARENT_ALPHA);
            markPass->setDepthWriteEnabled(false);
        }
    }

    return tempSS.str();
}


//! Thickness of the creature contour in screen pixels (constant on screen, independent of the creature size,
//! its distance to the camera and the thickness of its parts).
static const float OutlinerContourPixels = 1.5f;

//! \brief Name of the contour copy of a creature material for a seat colour.
static std::string outlinerMaterialName(const std::string& materialName, const Ogre::ColourValue& colour)
{
    std::stringstream ss("");
    ss << materialName;
    ss << "##_Outliner";
    ss << "_" << colour;
    return ss.str();
}

//! \brief Times material clone preparation with its source material identity.
Ogre::MaterialPtr RenderManager::getOutlinerMaterial(const std::string& materialName, const Ogre::ColourValue& cc)
{
    FrameStallTrace::Scope trace(FrameStallTrace::MaterialPreparation, materialName.c_str());
    const std::string outlinerName = outlinerMaterialName(materialName, cc);
    OD_LOG_INF("searching for: " + outlinerName);
    Ogre::MaterialPtr  myOutliner = Ogre::MaterialManager::getSingletonPtr()->getByName(outlinerName,"Graphics");
    if (!myOutliner)
    {
        OD_LOG_INF("couldn't find: " + outlinerName);

        //myOutliner = Ogre::MaterialManager::getSingletonPtr()->create("myOutliner","Graphics");
        myOutliner= Ogre::MaterialManager::getSingletonPtr()->getByName(materialName, "Graphics")->clone(outlinerName,"Graphics");
        OD_LOG_INF("cloning......");
        OD_LOG_INF(myOutliner->getName());
        OD_LOG_INF("the number of techniques  is " + Helper::toString(myOutliner->getNumTechniques()));
        Ogre::Pass* myPass1 = myOutliner->getTechnique(myOutliner->getNumTechniques() - 1)->createPass();
        OD_LOG_INF("the number of passes is " + Helper::toString(myOutliner->getTechnique(myOutliner->getNumTechniques() - 1)->getNumPasses()));
        // The contour is a thin shell, pushed out along the normals, of which only the back faces are drawn and
        // which sits slightly behind the model. The model hides the shell, so only the rim around the silhouette
        // shows and the creature keeps its own colours.
        myPass1->setCullingMode(Ogre::CULL_ANTICLOCKWISE);
        myPass1->setLightingEnabled(false);
        // Ogre depth bias: negative values push AWAY from the camera (positive pulled the shell in front of the model = red fill)
        myPass1->setDepthBias(-4.0f, -32.0f);

        Ogre::HighLevelGpuProgramManager& mgr =  Ogre::HighLevelGpuProgramManager::getSingleton();
        Ogre::HighLevelGpuProgramPtr vertex_program;

        if(!mgr.resourceExists("Enlarge","Graphics"))
        {
            vertex_program = mgr.createProgram("Enlarge", "Graphics","glsl" ,Ogre::GpuProgramType::GPT_VERTEX_PROGRAM);

            vertex_program->setSourceFile("Enlarge.vert");
            // The contour follows the hardware skinned creature, so it skins the same way
            vertex_program->setSkeletalAnimationIncluded(true);
        }
        else
        {
            vertex_program = mgr.getByName("Enlarge","Graphics");
        }

        myPass1->setVertexProgram("Enlarge","Graphics");

        myPass1->getVertexProgramParameters()->setNamedConstant("pixelWidth", OutlinerContourPixels);
        myPass1->getVertexProgramParameters()->setNamedAutoConstant("viewProjectionMatrix", Ogre::GpuProgramParameters::ACT_VIEWPROJ_MATRIX);
        myPass1->getVertexProgramParameters()->setNamedAutoConstant("viewMatrix", Ogre::GpuProgramParameters::ACT_VIEW_MATRIX);
        myPass1->getVertexProgramParameters()->setNamedAutoConstant("boneMatrices", Ogre::GpuProgramParameters::ACT_WORLD_MATRIX_ARRAY_3x4);
        // OGRE 14 keeps the bone matrices in object space; the world matrix moves the skinned contour into the world
        myPass1->getVertexProgramParameters()->setNamedAutoConstant("worldMatrix", Ogre::GpuProgramParameters::ACT_WORLD_MATRIX);
        myPass1->getVertexProgramParameters()->setNamedAutoConstant("viewportSize", Ogre::GpuProgramParameters::ACT_VIEWPORT_SIZE);

        Ogre::HighLevelGpuProgramPtr fragment_program;
        if(!mgr.resourceExists("Custom_color","Graphics"))
        {
            fragment_program = mgr.createProgram ("Custom_color", "Graphics","glsl" ,Ogre::GpuProgramType::GPT_FRAGMENT_PROGRAM);
            fragment_program->setSourceFile("Custom_color.frag");
        }
        else
            fragment_program = mgr.getByName("Custom_color","Graphics");
        myPass1->setFragmentProgram("Custom_color","Graphics");
        myPass1->getFragmentProgramParameters()->setNamedConstant("color",cc);
        myPass1->getFragmentProgramParameters()->setNamedConstant("ambient",cc);
    }
    return myOutliner;
}

//! \brief Prepares a hover material by brightening only the seat-colour contour pass of a creature material.
//! \details The passes that draw the creature body keep their ambient factor, so a creature under the cursor
//! keeps its normal colours and is never filled white. Times material clone preparation with its source
//! material identity.
Ogre::MaterialPtr RenderManager::getBrighterMaterial(const std::string& materialName)
{
    FrameStallTrace::Scope trace(FrameStallTrace::MaterialPreparation, materialName.c_str());
    std::stringstream ss("");
    ss << materialName;
    ss << "##_Brighter";
    OD_LOG_INF("searching for: " +  ss.str() );
    Ogre::MaterialPtr  myBrighter = Ogre::MaterialManager::getSingletonPtr()->getByName(ss.str(),"Graphics");
    if (!myBrighter)
    {
        OD_LOG_INF("couldn't find: " +  ss.str() );

        //myBrighter = Ogre::MaterialManager::getSingletonPtr()->create("myBrighter","Graphics");
        myBrighter= Ogre::MaterialManager::getSingletonPtr()->getByName(materialName, "Graphics")->clone(ss.str(),"Graphics");
        OD_LOG_INF("cloning......");
        OD_LOG_INF(myBrighter->getName());
        OD_LOG_INF("the number of techniques  is " + Helper::toString(myBrighter->getNumTechniques()));
        Ogre::Technique* technique = myBrighter->getTechnique(myBrighter->getNumTechniques() - 1);
        OD_LOG_INF("the number of passes is " + Helper::toString(technique->getNumPasses()));
        for(Ogre::Pass* pass : technique->getPasses())
        {
            // A contour can sit alongside fixed-function or RTSS passes, such as Chicken's base passes.
            // RTSS-generated passes can use different uniforms and omit the contour's custom ambient uniform.
            if(!pass->hasFragmentProgram())
                continue;
            // Only the contour pass of getOutlinerMaterial() is brightened. The body passes (Creature.frag) multiply
            // the scene ambient light by their ambient uniform; raising it filled the whole creature white.
            if(pass->getFragmentProgramName() != "Custom_color")
                continue;
            Ogre::GpuProgramParametersSharedPtr parameters = pass->getFragmentProgramParameters();
            if(parameters->_findNamedConstantDefinition("ambient", false) != nullptr)
                parameters->setNamedConstant("ambient", Ogre::ColourValue(8.0, 8.0, 8.0));
            // cv = cv * 8.0;
            // pass->setAmbient(cv);
        }
    }
    return myBrighter;
}

//! \brief Loads every seat's contour and hover copy before those variants are first shown.
//! \brief Records frame-stall operation timing without changing the operation.
void RenderManager::prepareOutlinerMaterials(const std::string& materialName, const GameMap& gameMap)
{
    FrameStallTrace::Scope trace(FrameStallTrace::MaterialPreparation, materialName.c_str());
    for(const Seat* seat : gameMap.getSeats())
    {
        Ogre::MaterialPtr outliner = getOutlinerMaterial(materialName, seat->getColorValue());
        outliner->load();
        getBrighterMaterial(outliner->getName())->load();
    }
}

void RenderManager::rrAddOutliner(Creature* creature)
{
    std::string entityName  = creature->getOgreNamePrefix() +  creature->getName();
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is no entity=" + entityName);
        return ;
    }


    Ogre::Entity* ent = mSceneManager->getEntity(entityName);

    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {
        Ogre::SubEntity *tempSubEntity = ent->getSubEntity(i);
        Ogre::ColourValue cc = creature->getSeat()->getColorValue();
        std::string materialName = tempSubEntity->getMaterialName();
        if(materialName.find("##_Outliner") != std::string::npos)
            continue;
        // The first creature with this material makes the copies of every seat, normally during the map load
        if(!Ogre::MaterialManager::getSingleton().resourceExists(outlinerMaterialName(materialName, cc), "Graphics"))
            prepareOutlinerMaterials(materialName, *creature->getGameMap());
        tempSubEntity->setMaterial(getOutlinerMaterial(materialName, cc));
    }
}


void RenderManager::rrRemoveOutliner(Creature* creature)
{
    std::string entityName  = creature->getOgreNamePrefix() +  creature->getName();
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is no entity=" + entityName);
        return ;
    }


    Ogre::Entity* ent = mSceneManager->getEntity(entityName);



    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {

        Ogre::SubEntity *tempSubEntity = ent->getSubEntity(i);        
        std::string materialName = tempSubEntity->getMaterialName();
        // A creature that is not marked (for example one that got a new entity while under the cursor) has none
        if(materialName.find("##_Outliner") == std::string::npos)
            continue;

        size_t pp = materialName.find("##_Outliner");
        materialName.erase(materialName.begin() + pp, materialName.end());
        Ogre::MaterialPtr  myMaterialPtr = Ogre::MaterialManager::getSingletonPtr()->getByName(materialName,"Graphics");
        if(!myMaterialPtr)
            OD_LOG_ERR("Couldn't find the orignal material, that is the material " + materialName + " in rrRemoveOutliner ");
        else
            tempSubEntity->setMaterial(myMaterialPtr);
    }
}


void RenderManager::rrIncreaseAmbient(Creature* creature)
{
    std::string entityName  = creature->getOgreNamePrefix() +  creature->getName();
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is no entity=" + entityName);
        return ;
    }

    Ogre::Entity* ent = mSceneManager->getEntity(entityName);
    
    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {
        Ogre::SubEntity *tempSubEntity = ent->getSubEntity(i);
        std::string materialName =  tempSubEntity->getMaterialName();
        if(materialName.find("##_Brighter") != std::string::npos)
            continue;
        
        Ogre::MaterialPtr myBrighter = getBrighterMaterial(materialName);
        tempSubEntity->setMaterial(myBrighter);
    } 
    

}


void RenderManager::rrNormalizeAmbient(Creature* creature)
{
    std::string entityName  = creature->getOgreNamePrefix() +  creature->getName();
    if(!mSceneManager->hasEntity(entityName))
    {
        OD_LOG_ERR("There is no entity=" + entityName);
        return ;
    }


    Ogre::Entity* ent = mSceneManager->getEntity(entityName);



    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {

        Ogre::SubEntity *tempSubEntity = ent->getSubEntity(i);        
        std::string materialName = tempSubEntity->getMaterialName();
        // A creature that is not marked (for example one that got a new entity while under the cursor) has none
        if(materialName.find("##_Brighter") == std::string::npos)
            continue;

        size_t pp = materialName.find("##_Brighter");
        materialName.erase(materialName.begin() + pp, materialName.end());
        Ogre::MaterialPtr  myMaterialPtr = Ogre::MaterialManager::getSingletonPtr()->getByName(materialName,"Graphics");
        if(!myMaterialPtr)
            OD_LOG_ERR("Couldn't find the orignal material, that is the material " + materialName + " in rrRemoveBrighter ");
        else
            tempSubEntity->setMaterial(myMaterialPtr);
    }
}

void RenderManager::rrCarryEntity(Creature* carrier, GameEntity* carried)
{
    if(carried->getObjectType() == GameEntityType::creature)
        clearCreatureDecay(static_cast<Creature*>(carried));
    Ogre::Entity* carrierEnt = mSceneManager->getEntity(carrier->getOgreNamePrefix() + carrier->getName());
    Ogre::Entity* carriedEnt = mSceneManager->getEntity(carried->getOgreNamePrefix() + carried->getName());
    Ogre::SceneNode* carrierNode = mSceneManager->getSceneNode(carrierEnt->getName() + "_node");
    Ogre::SceneNode* carriedNode = mSceneManager->getSceneNode(carriedEnt->getName() + "_node");
    carried->setParentNodeDetachFlags(
        EntityParentNodeAttach::DETACH_CARRIED, true);
    carriedNode->setInheritScale(false);
    carrierNode->addChild(carriedNode);
    // The carried object rests with its lowest point on the highest point of the carrier. A fixed
    // height of half a tile floated above small carriers and sank into tall ones.
    const Ogre::Real carrierScale = carrierNode->_getDerivedScale().z;
    const Ogre::Real carriedScale = carriedNode->getScale().z;
    Ogre::Real carrySpotZ = 0.5;
    if(carrierScale > 0.0)
    {
        carrySpotZ = (carrierEnt->getBoundingBox().getMaximum().z * carrierScale -
            carriedEnt->getBoundingBox().getMinimum().z * carriedScale) / carrierScale;
    }
    carriedNode->setPosition(Ogre::Vector3(0, 0, carrySpotZ));

    // The carrier that already walks changes to the carrying walk clip
    if(carrier->getAnimationStateName() == EntityAnimation::walk_anim)
        rrSetObjectAnimationState(carrier, EntityAnimation::walk_anim, true);

    // Carried gold is shown as a sack with coins, its size follows the amount
    if(carried->getObjectType() == GameEntityType::treasuryObject)
    {
        const std::string sackMesh = LooseGoldMesh::prepareSack(mSceneManager, carried->getMeshName());
        const std::string sackName = carriedEnt->getName() + "_sack";
        if(!sackMesh.empty() && !mSceneManager->hasEntity(sackName))
        {
            Ogre::Entity* sack = mSceneManager->createEntity(sackName, sackMesh + ".mesh");
            carriedNode->attachObject(sack);
            carriedEnt->setVisible(false);
        }
    }
}

void RenderManager::rrReleaseCarriedEntity(Creature* carrier, GameEntity* carried)
{
    Ogre::Entity* carrierEnt = mSceneManager->getEntity(carrier->getOgreNamePrefix() + carrier->getName());
    Ogre::Entity* carriedEnt = mSceneManager->getEntity(carried->getOgreNamePrefix() + carried->getName());
    Ogre::SceneNode* carrierNode = mSceneManager->getSceneNode(carrierEnt->getName() + "_node");
    Ogre::SceneNode* carriedNode = mSceneManager->getSceneNode(carriedEnt->getName() + "_node");
    carrierNode->removeChild(carriedNode);
    carried->setParentNodeDetachFlags(
        EntityParentNodeAttach::DETACH_CARRIED, false);
    carriedNode->setInheritScale(true);

    const std::string sackName = carriedEnt->getName() + "_sack";
    if(mSceneManager->hasEntity(sackName))
    {
        Ogre::Entity* sack = mSceneManager->getEntity(sackName);
        carriedNode->detachObject(sack);
        mSceneManager->destroyEntity(sack);
        carriedEnt->setVisible(true);
    }

    // The carrier that still walks changes back to the plain walk clip
    if(carrier->getAnimationStateName() == EntityAnimation::walk_anim)
        rrSetObjectAnimationState(carrier, EntityAnimation::walk_anim, true);
}

//! \brief Removes the cleaning broom from the hand of a worker, if it has one.
void RenderManager::removeCreatureCleaningBroom(Creature* creature)
{
    const std::string broomName = CLEANING_BROOM_PREFIX + creature->getName();
    if(!mSceneManager->hasEntity(broomName))
        return;

    Ogre::Entity* broomEntity = mSceneManager->getEntity(broomName);
    broomEntity->detachFromParent();
    mSceneManager->destroyEntity(broomEntity);
    if(mSceneManager->hasSceneNode(broomName + CLEANING_BROOM_NODE_SUFFIX))
        mSceneManager->destroySceneNode(broomName + CLEANING_BROOM_NODE_SUFFIX);
    mBroomHolders.erase(creature->getOgreNamePrefix() + creature->getName() + "|" + creature->getName());
}

//! \brief Puts the cleaning broom into the hands of a worker while it plays the sweeping clip
//! (EntityAnimation::holdsBroom) or the idle sweep of a reaction, and its own tool away: the pickaxe a worker without a
//! weapon carries (rrCreateWorkerTool) is hidden here, the weapon models by CreatureCombatReactions::showWeaponsForClip,
//! and the ziv's pick, part of its model, by its Clean clip (Pick bone scaled to nothing). Any other clip takes the
//! broom away and shows the pickaxe again. The broom hangs on a node of the creature that updateCleaningBrooms moves
//! with both hands; the creature's level growth scales it (INGAME-QS-10 K26). A worker with its own broom model (the
//! model its Clean clip was animated with, attachOwnCleaningBroom) holds that model on its weapon bone instead.
void RenderManager::updateCreatureCleaningBroom(Creature* creature)
{
    const Ogre::AnimationState* animState = creature->getAnimationState();
    const std::map<std::string, std::string>::const_iterator reaction = mReactionClips.find(creature->getName());
    const bool sweeping = ((animState != nullptr) && EntityAnimation::holdsBroom(animState->getAnimationName())) ||
        ((reaction != mReactionClips.end()) && (reaction->second == EntityAnimation::sweep_idle_anim));
    const std::string toolName = WORKER_TOOL_PREFIX + creature->getName();
    if(mSceneManager->hasEntity(toolName))
        mSceneManager->getEntity(toolName)->setVisible(!sweeping);

    if(!sweeping)
    {
        removeCreatureCleaningBroom(creature);
        return;
    }

    const std::string broomName = CLEANING_BROOM_PREFIX + creature->getName();
    const std::string objectName = creature->getOgreNamePrefix() + creature->getName();
    if(mSceneManager->hasEntity(broomName) || !mSceneManager->hasEntity(objectName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    Ogre::Skeleton* skeleton = objectEntity->getSkeleton();
    if(attachOwnCleaningBroom(objectEntity, broomName))
        return;

    if((skeleton == nullptr) || (objectEntity->getParentSceneNode() == nullptr) ||
       !Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(CLEANING_BROOM_MESH))
        return;

    if(!skeleton->hasBone("RightHand") || !skeleton->hasBone("LeftHand") || !skeleton->hasBone("Weapon_R") ||
       !skeleton->hasBone("Weapon_L"))
    {
        OD_LOG_WRN("No hand bones for the cleaning broom of creature=" + creature->getName() + ", skeleton=" + skeleton->getName());
        return;
    }

    Ogre::Entity* broomEntity = mSceneManager->createEntity(broomName, CLEANING_BROOM_MESH);
    broomEntity->setQueryFlags(0);
    Ogre::SceneNode* node = objectEntity->getParentSceneNode()->createChildSceneNode(broomName + CLEANING_BROOM_NODE_SUFFIX);
    node->attachObject(broomEntity);
    mBroomHolders.insert(objectName + "|" + creature->getName());
    placeCleaningBroom(objectName, creature->getName());
}

//! \brief Hangs the worker's own broom model (OWN_BROOM_MESH_SUFFIX) on its weapon bone Weapon_R with the weapon mount,
//! so the broom moves exactly as in the clip that was animated with it. Returns false when the worker has no own broom
//! model or no weapon bone; the broom placed between both hands is used then.
bool RenderManager::attachOwnCleaningBroom(Ogre::Entity* objectEntity, const std::string& broomName)
{
    Ogre::Skeleton* skeleton = objectEntity->getSkeleton();
    if(skeleton == nullptr)
        return false;

    const std::string& meshName = objectEntity->getMesh()->getName();
    const std::string::size_type dot = meshName.rfind(".mesh");
    if(dot == std::string::npos)
        return false;

    const std::string ownBroomMesh = meshName.substr(0, dot) + OWN_BROOM_MESH_SUFFIX;
    if(!Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(ownBroomMesh))
        return false;

    WeaponMount mount;
    if(!getWeaponMount(skeleton, "R", ownBroomMesh, mount))
        return false;

    Ogre::Entity* broomEntity = mSceneManager->createEntity(broomName, ownBroomMesh);
    broomEntity->setQueryFlags(0);
    objectEntity->attachObjectToBone(mount.mBoneName, broomEntity, mount.mRotation, mount.mOffset);
    return true;
}

//! The palm of a hand is the place of its weapon bone in the bind pose, carried by the hand bone: the weapon bone itself
//! is animated by the clips. The bones hold the pose of the last rendered frame.
void RenderManager::placeCleaningBroom(const std::string& objectName, const std::string& creatureName)
{
    const std::string broomName = CLEANING_BROOM_PREFIX + creatureName;
    if(!mSceneManager->hasEntity(objectName) || !mSceneManager->hasEntity(broomName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    Ogre::Entity* broomEntity = mSceneManager->getEntity(broomName);
    Ogre::SceneNode* node = broomEntity->getParentSceneNode();
    Ogre::Skeleton* skeleton = objectEntity->getSkeleton();
    if((node == nullptr) || (skeleton == nullptr))
        return;

    const Ogre::Bone* rightHand = skeleton->getBone("RightHand");
    const Ogre::Bone* leftHand = skeleton->getBone("LeftHand");
    const Ogre::Real height = objectEntity->getMesh()->getBounds().getSize().z;
    // Model space: the creature looks along -y
    Ogre::Vector3 end = rightHand->_getDerivedPosition() +
        rightHand->_getDerivedOrientation() * skeleton->getBone("Weapon_R")->getInitialPosition();
    Ogre::Vector3 aim = leftHand->_getDerivedPosition() +
        leftHand->_getDerivedOrientation() * skeleton->getBone("Weapon_L")->getInitialPosition();
    end.y -= CLEANING_BROOM_FORWARD * height;
    aim.y -= CLEANING_BROOM_FORWARD * height;
    const Ogre::Real handStep = end.z - aim.z;
    broomEntity->setVisible(handStep > CLEANING_BROOM_MIN_HAND_STEP * height);
    if(handStep <= CLEANING_BROOM_MIN_HAND_STEP * height)
        return;

    Ogre::Vector3 tip = end + (aim - end) * ((end.z - CLEANING_BROOM_TIP_HEIGHT * height) / handStep);
    tip.y = std::min(tip.y, -CLEANING_BROOM_MIN_REACH * height);
    end += (tip - end).normalisedCopy() * (CLEANING_BROOM_END_DROP * height);
    const Ogre::Vector3 axis = (tip - end).normalisedCopy();
    const Ogre::AxisAlignedBox& bounds = broomEntity->getMesh()->getBounds();
    const Ogre::Real stretch = (tip - end).length() / bounds.getSize().z;
    const Ogre::Real width = CLEANING_BROOM_HEIGHT_SHARE * objectEntity->getMesh()->getBounds().getSize().z;
    // The handle of the mesh runs along +z from its end (the lowest point of the mesh) to the twigs
    node->setPosition(end - axis * (bounds.getMinimum().z * stretch));
    node->setOrientation(alignMeshAxes(axis, Ogre::Vector3::UNIT_X));
    node->setScale(width, width, stretch);
}

void RenderManager::updateCleaningBrooms()
{
    for(std::set<std::string>::const_iterator it = mBroomHolders.begin(); it != mBroomHolders.end(); ++it)
    {
        const std::string::size_type split = it->find('|');
        placeCleaningBroom(it->substr(0, split), it->substr(split + 1));
    }
}

void RenderManager::rrSetReactionClip(Creature* creature, const std::string& clip)
{
    // Other reaction clips need no prop: they only end the prop of a clip shown before them
    const bool hasProp = (clip == EntityAnimation::sweep_idle_anim) || (clip == EntityAnimation::lean_anim) ||
        (clip == EntityAnimation::sharpen_anim);
    if(hasProp)
        mReactionClips[creature->getName()] = clip;
    else if(mReactionClips.erase(creature->getName()) == 0)
        return;

    const std::string objectName = creature->getOgreNamePrefix() + creature->getName();
    updateClipProp(objectName, hasProp ? clip : std::string());
    updateCreatureCleaningBroom(creature);
    const std::string toolName = WORKER_TOOL_PREFIX + creature->getName();
    if(rrReactionHoldsProp(creature) && mSceneManager->hasEntity(toolName))
        mSceneManager->getEntity(toolName)->setVisible(false);
    CreatureCombatReactions::showWeaponsForClip(creature);
}

bool RenderManager::rrReactionHoldsProp(const Creature* creature) const
{
    const std::map<std::string, std::string>::const_iterator it = mReactionClips.find(creature->getName());
    if(it == mReactionClips.end())
        return false;

    return (it->second == EntityAnimation::sweep_idle_anim) ||
        mSceneManager->hasEntity(CLIP_PROP_PREFIX + creature->getOgreNamePrefix() + creature->getName());
}

void RenderManager::removeClipProp(const std::string& objectName)
{
    mFollowingClipProps.erase(objectName);
    mDiceHolders.erase(objectName);
    const std::string secondDie = CLIP_PROP_PREFIX + objectName + SECOND_DIE_SUFFIX;
    if(mSceneManager->hasEntity(secondDie))
    {
        Ogre::Entity* dieEntity = mSceneManager->getEntity(secondDie);
        dieEntity->detachFromParent();
        mSceneManager->destroyEntity(dieEntity);
    }
    if(mSceneManager->hasSceneNode(secondDie + CLIP_PROP_NODE_SUFFIX))
        mSceneManager->destroySceneNode(secondDie + CLIP_PROP_NODE_SUFFIX);
    const std::string propName = CLIP_PROP_PREFIX + objectName;
    if(!mSceneManager->hasEntity(propName))
        return;

    Ogre::Entity* propEntity = mSceneManager->getEntity(propName);
    propEntity->detachFromParent();
    mSceneManager->destroyEntity(propEntity);
    if(mSceneManager->hasSceneNode(propName + CLIP_PROP_NODE_SUFFIX))
        mSceneManager->destroySceneNode(propName + CLIP_PROP_NODE_SUFFIX);
}

//! The rattle is fixed to the hand as it is in the middle of the clip: its handle in the palm, the gourd up and forwards.
void RenderManager::attachRattle(const std::string& objectName, Ogre::Entity* holder, const Ogre::Skeleton& skeleton)
{
    Ogre::Vector3 handPosition;
    Ogre::Quaternion handOrientation;
    if(!getMidClipBonePose(skeleton, EntityAnimation::rattle_shake_anim, RATTLE_BONE, handPosition, handOrientation))
    {
        OD_LOG_WRN("No hand bone for the rattle, skeleton=" + skeleton.getName());
        return;
    }

    Ogre::Entity* rattleEntity = mSceneManager->createEntity(CLIP_PROP_PREFIX + objectName, RATTLE_MESH);
    rattleEntity->setQueryFlags(0);
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Real scale = RATTLE_HEIGHT_SHARE * height / rattleEntity->getMesh()->getBounds().getSize().z;
    const Ogre::Quaternion wanted = alignMeshAxes(RATTLE_DIRECTION, Ogre::Vector3::UNIT_X);
    const Ogre::Vector3 palm = handPosition + handOrientation * Ogre::Vector3(0.0f, RATTLE_PALM_REACH * height, 0.0f);
    const Ogre::Vector3 origin = palm - wanted * (RATTLE_GRIP * scale);
    Ogre::TagPoint* tag = holder->attachObjectToBone(RATTLE_BONE, rattleEntity, handOrientation.Inverse() * wanted,
        handOrientation.Inverse() * (origin - handPosition));
    tag->setInheritScale(false);
    tag->setScale(scale, scale, scale);
}

//! The flask hangs on the bone Flask of the shaman, which moves it with the keys of PotionTaste: its base centre on the
//! bone, its neck along the bone's z axis.
void RenderManager::attachFlask(const std::string& objectName, Ogre::Entity* holder, const Ogre::Skeleton& skeleton)
{
    if(!skeleton.hasBone(FLASK_BONE))
    {
        OD_LOG_WRN("No flask bone for the flask, skeleton=" + skeleton.getName());
        return;
    }

    Ogre::Entity* flaskEntity = mSceneManager->createEntity(CLIP_PROP_PREFIX + objectName, FLASK_MESH);
    flaskEntity->setQueryFlags(0);
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Real scale = FLASK_HEIGHT_SHARE * height / flaskEntity->getMesh()->getBounds().getSize().z;
    Ogre::TagPoint* tag = holder->attachObjectToBone(FLASK_BONE, flaskEntity);
    tag->setInheritScale(false);
    tag->setScale(scale, scale, scale);
}

//! The bucket hangs on the bone Bucket of the shaman, which moves it with the keys of TripOverBucket: its floor centre on
//! the bone, its axis along the bone's z axis.
void RenderManager::placeTripBucket(const std::string& objectName, Ogre::Entity* holder)
{
    const Ogre::Skeleton* skeleton = holder->getSkeleton();
    if((skeleton == nullptr) || !skeleton->hasBone(TRIP_BUCKET_BONE))
    {
        OD_LOG_WRN("No bucket bone for the bucket, object=" + objectName);
        return;
    }

    Ogre::Entity* bucketEntity = mSceneManager->createEntity(CLIP_PROP_PREFIX + objectName, TRIP_BUCKET_MESH);
    bucketEntity->setQueryFlags(0);
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Real scale = TRIP_BUCKET_HEIGHT_SHARE * height / bucketEntity->getMesh()->getBounds().getSize().z;
    Ogre::TagPoint* tag = holder->attachObjectToBone(TRIP_BUCKET_BONE, bucketEntity);
    tag->setInheritScale(false);
    tag->setScale(scale, scale, scale);
}

//! The jug is fixed to the hand as it is at the start of the clip: upright on the counter, its handle in the palm and its
//! spout towards the other hand. It hangs on a node of the innkeeper that follows the hand in every frame.
void RenderManager::attachPourJug(const std::string& objectName, Ogre::Entity* holder, const Ogre::Skeleton& skeleton)
{
    Ogre::Vector3 handPosition;
    Ogre::Quaternion handOrientation;
    if(!getClipBonePose(skeleton, InnkeeperPose::pour, POUR_JUG_BONE, 0.0f, handPosition, handOrientation))
    {
        OD_LOG_WRN("No hand bone for the tavern jug, skeleton=" + skeleton.getName());
        return;
    }

    const std::string propName = CLIP_PROP_PREFIX + objectName;
    Ogre::Entity* jugEntity = mSceneManager->createEntity(propName, POUR_JUG_MESH);
    jugEntity->setQueryFlags(0);
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Real scale = POUR_JUG_HEIGHT_SHARE * height / jugEntity->getMesh()->getBounds().getSize().z;
    const Ogre::Vector3 palm = handPosition + handOrientation * Ogre::Vector3(0.0f, POUR_JUG_PALM_REACH * height, 0.0f);

    FollowingClipProp hold;
    hold.mBoneName = POUR_JUG_BONE;
    hold.mRotation = handOrientation.Inverse();
    hold.mOffset = handOrientation.Inverse() * (palm - POUR_JUG_GRIP * scale - handPosition);
    hold.mScale = scale;
    hold.mRestHeight = POUR_JUG_COUNTER_SHARE * height;

    Ogre::SceneNode* node = holder->getParentSceneNode()->createChildSceneNode(propName + CLIP_PROP_NODE_SUFFIX);
    node->attachObject(jugEntity);
    mFollowingClipProps[objectName] = hold;
    placeFollowingClipProp(objectName, hold);
}

//! The hand bone holds the pose of the last rendered frame. The prop is lifted by the deepest point of its base ring
//! below the rest height, so the tipping jug slides up the palm instead of sinking into the counter.
void RenderManager::placeFollowingClipProp(const std::string& objectName, const FollowingClipProp& hold)
{
    const std::string propName = CLIP_PROP_PREFIX + objectName;
    if(!mSceneManager->hasEntity(objectName) || !mSceneManager->hasSceneNode(propName + CLIP_PROP_NODE_SUFFIX))
        return;

    Ogre::Skeleton* skeleton = mSceneManager->getEntity(objectName)->getSkeleton();
    if((skeleton == nullptr) || !skeleton->hasBone(hold.mBoneName))
        return;

    const Ogre::Bone* hand = skeleton->getBone(hold.mBoneName);
    const Ogre::Quaternion turn = hand->_getDerivedOrientation() * hold.mRotation;
    Ogre::Vector3 origin = hand->_getDerivedPosition() + hand->_getDerivedOrientation() * hold.mOffset;
    Ogre::Real lowest = origin.z;
    for(int i = 0; i < POUR_JUG_RING_POINTS; ++i)
    {
        const Ogre::Real angle = Ogre::Math::TWO_PI * static_cast<Ogre::Real>(i) / static_cast<Ogre::Real>(POUR_JUG_RING_POINTS);
        const Ogre::Vector3 point(POUR_JUG_BASE_RING.x + POUR_JUG_BASE_RING.z * Ogre::Math::Cos(angle),
            POUR_JUG_BASE_RING.y + POUR_JUG_BASE_RING.z * Ogre::Math::Sin(angle), 0.0f);
        lowest = std::min(lowest, (origin + turn * (point * hold.mScale)).z);
    }
    if(lowest < hold.mRestHeight)
        origin.z += hold.mRestHeight - lowest;

    Ogre::SceneNode* node = mSceneManager->getSceneNode(propName + CLIP_PROP_NODE_SUFFIX);
    node->setPosition(origin);
    node->setOrientation(turn);
    node->setScale(hold.mScale, hold.mScale, hold.mScale);
}

void RenderManager::updateFollowingClipProps()
{
    for(std::map<std::string, FollowingClipProp>::const_iterator it = mFollowingClipProps.begin();
        it != mFollowingClipProps.end(); ++it)
        placeFollowingClipProp(it->first, it->second);
    for(std::map<std::string, std::string>::const_iterator it = mDiceHolders.begin(); it != mDiceHolders.end(); ++it)
        placeDice(it->first, it->second);
}

//! Both dice hang on nodes of their own below the parent node of the guest (its model space) that placeDice moves in
//! every frame.
void RenderManager::attachDice(const std::string& objectName, Ogre::Entity* holder, const Ogre::Skeleton& skeleton,
    const std::string& clip)
{
    if(!skeleton.hasBone("LeftHand") || !skeleton.hasBone("RightHand") || !skeleton.hasAnimation(clip))
    {
        OD_LOG_WRN("No hands for the dice, skeleton=" + skeleton.getName());
        return;
    }

    const std::string names[] = {CLIP_PROP_PREFIX + objectName, CLIP_PROP_PREFIX + objectName + SECOND_DIE_SUFFIX};
    for(int i = 0; i < 2; ++i)
    {
        Ogre::Entity* dieEntity = mSceneManager->createEntity(names[i], DIE_MESH);
        dieEntity->setQueryFlags(0);
        const Ogre::Real scale = DIE_SIZE / dieEntity->getMesh()->getBounds().getSize().z;
        Ogre::SceneNode* node = holder->getParentSceneNode()->createChildSceneNode(names[i] + CLIP_PROP_NODE_SUFFIX);
        node->setScale(scale, scale, scale);
        node->attachObject(dieEntity);
    }
    mDiceHolders[objectName] = clip;
    placeDice(objectName, clip);
}

//! The hand bones hold the pose of the last rendered frame. Before the throw the dice lie side by side between the palms,
//! under their middle; after it they lie on the table top before the guest, the second one turned to show other faces.
void RenderManager::placeDice(const std::string& objectName, const std::string& clip)
{
    const std::string firstName = CLIP_PROP_PREFIX + objectName;
    const std::string secondName = firstName + SECOND_DIE_SUFFIX;
    if(!mSceneManager->hasEntity(objectName) || !mSceneManager->hasSceneNode(firstName + CLIP_PROP_NODE_SUFFIX) ||
       !mSceneManager->hasSceneNode(secondName + CLIP_PROP_NODE_SUFFIX))
        return;

    Ogre::Entity* holder = mSceneManager->getEntity(objectName);
    Ogre::Skeleton* skeleton = holder->getSkeleton();
    Ogre::AnimationStateSet* states = holder->getAllAnimationStates();
    if((skeleton == nullptr) || (states == nullptr) || !states->hasAnimationState(clip) || (holder->getParentSceneNode() == nullptr))
        return;

    const Ogre::AnimationState* state = states->getAnimationState(clip);
    const Ogre::Real share = (state->getLength() > 0.0f) ? state->getTimePosition() / state->getLength() : 0.0f;
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Bone* leftHand = skeleton->getBone("LeftHand");
    const Ogre::Bone* rightHand = skeleton->getBone("RightHand");
    const Ogre::Vector3 reach(0.0f, DICE_PALM_REACH * height, 0.0f);
    const Ogre::Vector3 leftPalm = leftHand->_getDerivedPosition() + leftHand->_getDerivedOrientation() * reach;
    const Ogre::Vector3 rightPalm = rightHand->_getDerivedPosition() + rightHand->_getDerivedOrientation() * reach;

    Ogre::Vector3 first;
    Ogre::Vector3 second;
    if(share < DICE_THROW_SHARE)
    {
        const Ogre::Vector3 centre = (leftPalm + rightPalm) * 0.5f - Ogre::Vector3(0.0f, 0.0f, 0.5f * DIE_SIZE);
        Ogre::Vector3 across = rightPalm - leftPalm;
        across.z = 0.0f;
        if(across.squaredLength() < 1e-8f)
            across = Ogre::Vector3::UNIT_X;
        across.normalise();
        first = centre - across * (0.5f * DICE_GAP);
        second = centre + across * (0.5f * DICE_GAP);
    }
    else
    {
        const Ogre::Real levelScale = holder->getParentSceneNode()->getScale().z;
        const Ogre::Vector3 spot(0.0f, -DICE_TABLE_REACH,
            TAVERN_TABLE_TOP / ((levelScale > 0.0f) ? levelScale : 1.0f));
        first = spot - Ogre::Vector3(0.5f * DICE_GAP, 0.0f, 0.0f);
        second = spot + Ogre::Vector3(0.5f * DICE_GAP, -0.3f * DICE_GAP, 0.0f);
    }

    // The second die is turned on its side, so the two show different faces; it is lifted by half a die to stay on its base
    const Ogre::Quaternion turned = Ogre::Quaternion(Ogre::Degree(90.0f), Ogre::Vector3::UNIT_X) *
        Ogre::Quaternion(Ogre::Degree(35.0f), Ogre::Vector3::UNIT_Z);
    Ogre::SceneNode* firstNode = mSceneManager->getSceneNode(firstName + CLIP_PROP_NODE_SUFFIX);
    Ogre::SceneNode* secondNode = mSceneManager->getSceneNode(secondName + CLIP_PROP_NODE_SUFFIX);
    firstNode->setPosition(first);
    secondNode->setPosition(second + Ogre::Vector3(0.0f, 0.0f, 0.5f * DIE_SIZE) - turned * Ogre::Vector3(0.0f, 0.0f, 0.5f * DIE_SIZE));
    secondNode->setOrientation(turned);
}

//! Every prop is sized to the height of the mesh of its holder and placed from the pose in the middle of its clip. The
//! sword and the herbs are fixed in the hand; the pick of Lean stands on the floor and does not swing with the arms.
void RenderManager::updateClipProp(const std::string& objectName, const std::string& clip)
{
    removeClipProp(objectName);

    std::string meshName;
    if(clip == EntityAnimation::lean_anim)
        meshName = LEAN_PICK_MESH;
    else if(clip == EntityAnimation::sharpen_anim)
        meshName = SHARPEN_SWORD_MESH;
    else if(clip == EntityAnimation::herb_sniff_anim)
        meshName = SNIFF_HERB_MESH;
    else if(clip == InnkeeperPose::pour)
        meshName = POUR_JUG_MESH;
    else if(clip == EntityAnimation::rattle_shake_anim)
        meshName = RATTLE_MESH;
    else if(clip == EntityAnimation::trip_over_bucket_anim)
        meshName = TRIP_BUCKET_MESH;
    else if(clip == EntityAnimation::potion_taste_anim)
        meshName = FLASK_MESH;
    else if((clip == EntityAnimation::sit_dice_win_anim) || (clip == EntityAnimation::sit_dice_lose_anim))
        meshName = DIE_MESH;
    else
        return;

    if(!mSceneManager->hasEntity(objectName) ||
       !Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(meshName))
        return;

    Ogre::Entity* holder = mSceneManager->getEntity(objectName);
    Ogre::Skeleton* skeleton = holder->getSkeleton();
    if((skeleton == nullptr) || (holder->getParentSceneNode() == nullptr))
        return;

    if(clip == InnkeeperPose::pour)
    {
        attachPourJug(objectName, holder, *skeleton);
        return;
    }
    if(clip == EntityAnimation::trip_over_bucket_anim)
    {
        placeTripBucket(objectName, holder);
        return;
    }
    if(clip == EntityAnimation::rattle_shake_anim)
    {
        attachRattle(objectName, holder, *skeleton);
        return;
    }
    if(clip == EntityAnimation::potion_taste_anim)
    {
        attachFlask(objectName, holder, *skeleton);
        return;
    }
    if(meshName == DIE_MESH)
    {
        attachDice(objectName, holder, *skeleton, clip);
        return;
    }

    // Bones that carry the prop, with their pose in the middle of the clip
    std::string boneName = "Weapon_L";
    std::string otherName = "Weapon_R";
    if(clip == EntityAnimation::herb_sniff_anim)
    {
        boneName = "LeftHand";
        otherName = "RightHand";
    }
    Ogre::Vector3 bonePosition;
    Ogre::Vector3 otherPosition;
    Ogre::Quaternion boneOrientation;
    Ogre::Quaternion otherOrientation;
    if(!getMidClipBonePose(*skeleton, clip, boneName, bonePosition, boneOrientation) ||
       !getMidClipBonePose(*skeleton, clip, otherName, otherPosition, otherOrientation))
        return;

    Ogre::Entity* propEntity = mSceneManager->createEntity(CLIP_PROP_PREFIX + objectName, meshName);
    propEntity->setQueryFlags(0);
    const Ogre::AxisAlignedBox& bounds = propEntity->getMesh()->getBounds();
    const Ogre::Real height = holder->getMesh()->getBounds().getSize().z;
    const Ogre::Real meshLength = bounds.getSize().z;

    if(clip == EntityAnimation::lean_anim)
    {
        const Ogre::Vector3 hands = (bonePosition + otherPosition) * 0.5f;
        const Ogre::Real scale = (hands.z - LEAN_PICK_TOP_DROP * height) / meshLength;
        Ogre::SceneNode* node = holder->getParentSceneNode()->createChildSceneNode(
            propEntity->getName() + CLIP_PROP_NODE_SUFFIX);
        // Turned over: the head of the pick (the far end of the mesh) on the floor, the handle upwards
        node->setPosition(hands.x, hands.y - LEAN_PICK_FORWARD * height, bounds.getMaximum().z * scale);
        node->setOrientation(Ogre::Quaternion(Ogre::Degree(180.0f), Ogre::Vector3::UNIT_X));
        node->setScale(scale, scale, scale);
        node->attachObject(propEntity);
        return;
    }

    Ogre::Real scale = SHARPEN_SWORD_HEIGHT_SHARE * height / meshLength;
    Ogre::Quaternion wanted = alignMeshAxes(SHARPEN_SWORD_DIRECTION, Ogre::Vector3::UNIT_Z);
    Ogre::Vector3 offset = Ogre::Vector3::ZERO;
    if(clip == EntityAnimation::herb_sniff_anim)
    {
        if(otherPosition.z >= bonePosition.z)
        {
            boneName = otherName;
            bonePosition = otherPosition;
            boneOrientation = otherOrientation;
        }
        scale = SNIFF_HERB_HEIGHT_SHARE * height / meshLength;
        wanted = alignMeshAxes(SNIFF_HERB_DIRECTION, Ogre::Vector3::UNIT_X);
        const Ogre::Vector3 fingers = bonePosition +
            boneOrientation * Ogre::Vector3(0.0f, SNIFF_HERB_FINGER_REACH * height, 0.0f) + SNIFF_HERB_SHIFT * height;
        const Ogre::Real held = (bounds.getMinimum().z + SNIFF_HERB_GRIP_SHARE * meshLength) * scale;
        const Ogre::Vector3 grip = fingers - wanted * Ogre::Vector3(0.0f, 0.0f, held);
        offset = boneOrientation.Inverse() * (grip - bonePosition);
    }

    Ogre::TagPoint* tag = holder->attachObjectToBone(boneName, propEntity, boneOrientation.Inverse() * wanted, offset);
    tag->setInheritScale(false);
    tag->setScale(scale, scale, scale);
}

//! \brief Removes the mug from the hand of a creature, if it has one.
void RenderManager::removeCreatureTavernMug(Creature* creature)
{
    const std::string mugName = TAVERN_MUG_PREFIX + creature->getName();
    if(mSceneManager->hasEntity(mugName))
    {
        Ogre::Entity* mugEntity = mSceneManager->getEntity(mugName);
        mugEntity->detachFromParent();
        mSceneManager->destroyEntity(mugEntity);
    }
}

//! \brief Removes the mug from the hand and the circling birds from over the head of a creature, if it has them.
void RenderManager::removeCreatureTavernProps(Creature* creature)
{
    removeCreatureTavernMug(creature);

    const std::string birdsName = DUEL_BIRDS_PREFIX + creature->getName();
    if(mSceneManager->hasParticleSystem(birdsName))
    {
        Ogre::ParticleSystem* birds = mSceneManager->getParticleSystem(birdsName);
        Ogre::SceneNode* node = birds->getParentSceneNode();
        if(node != nullptr)
            node->detachObject(birds);
        mSceneManager->destroyParticleSystem(birds);
        if(node != nullptr)
            mSceneManager->destroySceneNode(node);
    }
}

//! \brief Gives a creature the props of the clip it plays: the mug in the right hand while it drinks and the
//! little birds over its head while it lies knocked out. The props of an earlier clip are removed first; only a drink
//! clip that still fades out into the new clip (a seat blend, see updateCreatureSeatBlends) keeps its mug until the
//! blend is over, so the hand never comes down from the mouth without it (decision 863). A mug or birds whose asset
//! is missing are left out.
void RenderManager::updateCreatureTavernProps(Creature* creature, const std::string& anim)
{
    // The clip that is still playing: rrSetObjectAnimationState calls this before it sets the new one
    const Ogre::AnimationState* previousState = creature->getAnimationState();
    const bool fadingDrink = (previousState != nullptr) && EntityAnimation::isDrinkClip(previousState->getAnimationName()) &&
        (EntityAnimation::isSeatClip(previousState->getAnimationName()) != EntityAnimation::isSeatClip(anim));
    removeCreatureTavernProps(creature);

    const std::string objectName = creature->getOgreNamePrefix() + creature->getName();
    if(!mSceneManager->hasEntity(objectName))
        return;

    Ogre::Entity* objectEntity = mSceneManager->getEntity(objectName);
    if(EntityAnimation::isDrinkClip(anim) || fadingDrink)
    {
        Ogre::Skeleton* skeleton = objectEntity->getSkeleton();
        if((skeleton == nullptr) || !Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(TAVERN_MUG_MESH))
            return;

        // The right hand holds the mug; a skeleton without a hand bone holds it on the limb its drink clips raise
        WeaponMount mount;
        Ogre::Real mugScale = 1.0f;
        bool hasMount = getWeaponMount(skeleton, "R", TAVERN_MUG_MESH, mount);
        // The hand grips the middle of the mug (decision 901)
        if(hasMount)
            mount.mOffset = mount.mRotation * Ogre::Vector3(TAVERN_MUG_GRIP_SHIFT, 0.0f, 0.0f);
        if(!hasMount)
        {
            const TavernMugLimbMount* limb = nullptr;
            hasMount = findTavernMugLimbMount(skeleton, limb);
            if(hasMount)
            {
                mount.mBoneName = limb->mBone;
                mount.mRotation = Ogre::Quaternion(limb->mW, limb->mX, limb->mY, limb->mZ);
                mount.mOffset = Ogre::Vector3(limb->mOffsetX, limb->mOffsetY, limb->mOffsetZ);
                mugScale = limb->mScale;
            }
            else
            {
                OD_LOG_WRN("No bone for the tavern mug of creature=" + creature->getName() + ", skeleton=" + skeleton->getName());
            }
        }

        if(hasMount)
        {
            // Decision 863: a wide tankard that reads from the game camera. Only its girth grows (the y and z axes of the
            // mesh); its length along x stays, so the rim still reaches the mouth where the drink clips put it
            Ogre::Entity* mugEntity = mSceneManager->createEntity(TAVERN_MUG_PREFIX + creature->getName(), TAVERN_MUG_MESH);
            Ogre::TagPoint* mugPoint = objectEntity->attachObjectToBone(mount.mBoneName, mugEntity, mount.mRotation, mount.mOffset);
            if(mugPoint != nullptr)
                mugPoint->setScale(mugScale, mugScale * TAVERN_MUG_GIRTH_SCALE, mugScale * TAVERN_MUG_GIRTH_SCALE);
        }
    }

    if(anim == EntityAnimation::knockedout_anim)
    {
        if(Ogre::ParticleSystemManager::getSingleton().getTemplate(DUEL_BIRDS_TEMPLATE) == nullptr)
            return;

        const std::string birdsName = DUEL_BIRDS_PREFIX + creature->getName();
        Ogre::ParticleSystem* birds = mSceneManager->createParticleSystem(birdsName, DUEL_BIRDS_TEMPLATE);
        birds->setCastShadows(false);
        birds->setQueryFlags(0);
        Ogre::SceneNode* node = mCreatureSceneNode->createChildSceneNode(birdsName + "_node",
            creature->getPosition() + Ogre::Vector3(0, 0, DUEL_BIRDS_HEIGHT));
        node->attachObject(birds);
    }
}

void RenderManager::clearCreatureDecay(Creature* creature)
{
    const std::string name = creature->getOgreNamePrefix() + creature->getName() + "_decay";
    std::map<Creature*, std::vector<Ogre::MaterialPtr>>::iterator materials = mCreatureDecayMaterials.find(creature);
    if(materials != mCreatureDecayMaterials.end())
    {
        Ogre::Entity* entity = mSceneManager->getEntity(creature->getOgreNamePrefix() + creature->getName());
        for(unsigned int sub = 0; sub < entity->getNumSubEntities(); ++sub)
        {
            Ogre::SubEntity* part = entity->getSubEntity(sub);
            Ogre::MaterialPtr decayed = part->getMaterial();
            part->setMaterial(materials->second[sub]);
            Ogre::MaterialManager::getSingleton().remove(decayed);
        }
        mCreatureDecayMaterials.erase(materials);
    }
    if(!mSceneManager->hasParticleSystem(name))
        return;
    Ogre::ParticleSystem* swarm = mSceneManager->getParticleSystem(name);
    Ogre::SceneNode* node = swarm->getParentSceneNode();
    node->detachObject(swarm);
    mSceneManager->destroyParticleSystem(swarm);
    mSceneManager->destroySceneNode(node);
}

void RenderManager::rrSetCreaturesTextOverlay(GameMap& gameMap, bool value)
{
    if(mCreatureTextOverlayDisplayed == value)
        return;
    mCreatureTextOverlayDisplayed = value;
    for(Creature* creature : gameMap.getCreatures())
    {
        CreatureOverlayStatus* overlayStatus = creature->getOverlayStatus();
        if(overlayStatus != nullptr)
            overlayStatus->displayHealthOverlay(mCreatureTextOverlayDisplayed ? -1.0 : 0.0);
    }
}

void RenderManager::rrTemporaryDisplayCreaturesTextOverlay(Creature* creature, Ogre::Real timeToDisplay)
{
    creature->getOverlayStatus()->displayHealthOverlay(timeToDisplay);
}

//! \brief Shows or hides the main entity of the creature; the objects attached to its bones follow it.
void RenderManager::rrSetCreatureModelVisible(Creature& creature, bool visible)
{
    const std::string entityName = creature.getOgreNamePrefix() + creature.getName();
    if(!mSceneManager->hasEntity(entityName))
        return;

    Ogre::Entity* entity = mSceneManager->getEntity(entityName);
    if(entity->getVisible() != visible)
        entity->setVisible(visible);
}

//! \brief Matches the material stored in the mesh, so seat colour and outline copies of the material do not matter.
//! The part may also be a weapon carried on a weapon bone (Weapon_L/Weapon_R): its standard mesh names the material
//! itself, its quality meshes name the material with a suffix after an underscore (_common, _rare, _epic, or a skill
//! tree and quality such as _Arcane_common of the Gnome's hand bomb).
void RenderManager::rrSetCreatureSubMeshVisible(Creature& creature, const std::string& meshMaterial, bool visible)
{
    const std::string entityName = creature.getOgreNamePrefix() + creature.getName();
    if(!mSceneManager->hasEntity(entityName))
        return;

    Ogre::Entity* entity = mSceneManager->getEntity(entityName);
    for(unsigned int index = 0; index < entity->getNumSubEntities(); ++index)
    {
        Ogre::SubEntity* sub = entity->getSubEntity(index);
        if(sub->getSubMesh()->getMaterialName() == meshMaterial)
            sub->setVisible(visible);
    }

    static const std::array<std::string, 2> HANDS = {{"L", "R"}};
    const std::string qualityPrefix = meshMaterial + "_";
    for(const std::string& hand : HANDS)
    {
        const std::string weaponName = "Weapon_" + hand + "_" + creature.getName();
        if(!mSceneManager->hasEntity(weaponName))
            continue;

        Ogre::Entity* weapon = mSceneManager->getEntity(weaponName);
        for(unsigned int index = 0; index < weapon->getNumSubEntities(); ++index)
        {
            Ogre::SubEntity* sub = weapon->getSubEntity(index);
            const std::string& material = sub->getSubMesh()->getMaterialName();
            if((material == meshMaterial) || (material.compare(0, qualityPrefix.size(), qualityPrefix) == 0))
                sub->setVisible(visible);
        }
    }
}

void RenderManager::rrSetEntityNodeVisible(GameEntity& entity, bool visible)
{
    Ogre::SceneNode* node = entity.getEntityNode();
    if(node != nullptr)
        node->setVisible(visible);
}

Ogre::ParticleSystem* RenderManager::rrAttachCreatureBoneParticle(Creature& creature, const std::string& boneName,
        const std::string& particleName, const std::string& particleScript)
{
    const std::string entityName = creature.getOgreNamePrefix() + creature.getName();
    if(!mSceneManager->hasEntity(entityName))
        return nullptr;

    Ogre::Entity* entity = mSceneManager->getEntity(entityName);
    if((entity->getSkeleton() == nullptr) || !entity->getSkeleton()->hasBone(boneName))
        return nullptr;

    Ogre::ParticleSystem* particleSystem = mSceneManager->createParticleSystem(particleName, particleScript);
    entity->attachObjectToBone(boneName, particleSystem);
    return particleSystem;
}

//! \brief A model that was destroyed meanwhile has already detached the particle system from its bone.
void RenderManager::rrDestroyBoneParticle(Ogre::ParticleSystem* particleSystem)
{
    if(particleSystem == nullptr)
        return;

    if(particleSystem->isAttached())
        particleSystem->detachFromParent();
    mSceneManager->destroyParticleSystem(particleSystem);
}

//! \brief Samples the animated bone in world space and converts it into the space of the parent node of frame.
bool RenderManager::rrGetCreatureBonePosition(Creature& creature, const std::string& boneName, GameEntity& frame,
        Ogre::Vector3& position)
{
    const std::string entityName = creature.getOgreNamePrefix() + creature.getName();
    if(!mSceneManager->hasEntity(entityName))
        return false;

    Ogre::Entity* entity = mSceneManager->getEntity(entityName);
    Ogre::SceneNode* frameNode = frame.getEntityNode();
    if(!entity->hasSkeleton() || (entity->getParentSceneNode() == nullptr) || (frameNode == nullptr) ||
       (frameNode->getParentSceneNode() == nullptr) || !entity->getSkeleton()->hasBone(boneName))
    {
        return false;
    }

    entity->_updateAnimation();
    const Ogre::Vector3 world = entity->getParentSceneNode()->convertLocalToWorldPosition(
        entity->getSkeleton()->getBone(boneName)->_getDerivedPosition());
    position = frameNode->getParentSceneNode()->convertWorldToLocalPosition(world);
    return true;
}

void RenderManager::rrToggleHandSelectorVisibility()
{
    rrCancelIdleHandAnimation();
    // Keep the held creature's own visibility flags intact while hiding the hand.
    if(mHeldCreatureGrip->getParentSceneNode() != nullptr)
        mHandKeeperNode->removeChild(mHeldCreatureGrip);
    if((mHandKeeperHandVisibility & 0x01) == 0)
        mHandKeeperHandVisibility |= 0x01;
    else
        mHandKeeperHandVisibility &= ~0x01;

    mHandKeeperNode->setVisible(mHandKeeperHandVisibility == 0);
    if(mHandIdleProp != nullptr)
        mHandIdleProp->setVisible(false);
    if(mHandKeeperHandVisibility == 0)
        mHandKeeperNode->addChild(mHeldCreatureGrip);
}

//! \brief Gives every part of the entity the material copy of the opacity; an opacity of 0 (the dungeon heart hidden by
//! the boss of its seat) hides the entity completely instead.
void RenderManager::setEntityOpacity(Ogre::Entity* ent, float opacity)
{
    if(opacity <= 0.0f)
    {
        ent->setVisible(false);
        return;
    }

    for (unsigned int i = 0; i < ent->getNumSubEntities(); ++i)
    {
        Ogre::SubEntity* subEntity = ent->getSubEntity(i);
        subEntity->setMaterialName(setMaterialOpacity(subEntity->getMaterialName(), opacity));
    }
}

std::string RenderManager::setMaterialOpacity(const std::string& materialName, float opacity)
{
    if (opacity < 0.0f || opacity > 1.0f)
        return materialName;

    std::stringstream newMaterialName;
    newMaterialName.str("");

    // Check whether the material name has alreay got an _alpha_ suffix and remove it.
    size_t alphaPos = materialName.find("_alpha_");
    // Create the material name accordingly.
    if (alphaPos == std::string::npos)
        newMaterialName << materialName;
    else
        newMaterialName << materialName.substr(0, alphaPos);

    // Only precise the opactiy when its useful, otherwise give the original material name.
    if (opacity != 1.0f)
        newMaterialName << "_alpha_" << static_cast<int>(opacity * 255.0f);

    Ogre::MaterialPtr requestedMaterial = Ogre::MaterialManager::getSingleton().getByName(newMaterialName.str());

    // If this texture has been copied and colourized, we can return
#if defined(OGRE_VERSION) && OGRE_VERSION < 0x10A00
    if (!requestedMaterial.isNull())
#else
    if (requestedMaterial)
#endif
        return newMaterialName.str();

    // If not yet, then do so
    Ogre::MaterialPtr oldMaterial = Ogre::MaterialManager::getSingleton().getByName(materialName);
    //std::cout << "\nMaterial does not exist, creating a new one.";
    Ogre::MaterialPtr newMaterial = oldMaterial->clone(newMaterialName.str());
    bool cloned = mShaderGenerator->cloneShaderBasedTechniques(*oldMaterial,
                                                               *newMaterial);
    if(!cloned)
    {
        OD_LOG_ERR("Failed to clone rtss for material: " + materialName);
    }

    // Loop over the techniques for the new material
    for (int i = 0; i < newMaterial->getNumTechniques(); ++i)
    {
        Ogre::Technique* technique = newMaterial->getTechnique(i);
        for(int j = 0; j < technique->getNumPasses(); ++j)
        {
            // Set alpha value for all passes
            Ogre::Pass* pass = technique->getPass(j);
            Ogre::ColourValue color = pass->getEmissive();
            color.a = opacity;
            pass->setEmissive(color);

            color = pass->getSpecular();
            color.a = opacity;
            pass->setSpecular(color);

            color = pass->getAmbient();
            color.a = opacity;
            pass->setAmbient(color);

            color = pass->getDiffuse();
            color.a = opacity;
            pass->setDiffuse(color);

            if (opacity < 1.0f)
            {
                pass->setSceneBlending(Ogre::SBT_TRANSPARENT_ALPHA);
                pass->setDepthWriteEnabled(false);
            }
            else
            {
                // Use sane default, but this should never happen...
                pass->setSceneBlending(Ogre::SBT_MODULATE);
                pass->setDepthWriteEnabled(true);
            }
        }
    }

    return newMaterialName.str();
}

namespace
{
//! Unprojects the relative cursor position (0..1 from the top left) through the live
//! projection matrix of the camera onto the plane of the keeper hand, in camera space.
//! Returns false and leaves position untouched if the camera has no usable projection.
bool unprojectHandCursor(const Ogre::Camera* camera, float relX, float relY, Ogre::Vector3& position)
{
    if(camera == nullptr)
        return false;

    const Ogre::Matrix4& projection = camera->getProjectionMatrix();
    if(projection[0][0] == 0.0f || projection[1][1] == 0.0f)
        return false;

    const Ogre::Real depth = KEEPER_HAND_POS_Z;
    position = Ogre::Vector3((2.0f * relX - 1.0f) * depth / projection[0][0],
        (1.0f - 2.0f * relY) * depth / projection[1][1], -depth);
    return true;
}
}

void RenderManager::moveCursor(float relX, float relY)
{
    if(mHandKeeperNode == nullptr || mViewport == nullptr)
        return;

    // Unproject the cursor pixel through the camera's live projection matrix so the
    // fingertip lands exactly on the cursor pixel for any FOV/aspect the scene
    // currently uses (the menu scene changes the camera FOV, so cached factors drift).
    Ogre::Vector3 position = Ogre::Vector3::ZERO;
    if(!unprojectHandCursor(mViewport->getCamera(), relX, relY, position))
        return;

    mHandKeeperNode->setPosition(position);
}

Ogre::FloatRect RenderManager::getHandCursorBounds(float relX, float relY) const
{
    Ogre::FloatRect bounds(relX, relY, relX, relY);
    if(mHandKeeperNode == nullptr || mHandKeeperHandVisibility != 0 || mViewport == nullptr)
        return bounds;

    Ogre::Entity* hand = mSceneManager->getEntity("keeperHandEnt");
    const Ogre::Camera* camera = mViewport->getCamera();
    // Same unprojection as moveCursor() so the bounds track the rendered hand exactly.
    Ogre::Vector3 origin = Ogre::Vector3::ZERO;
    if(!unprojectHandCursor(camera, relX, relY, origin))
        return bounds;
    const Ogre::SceneNode* model = hand->getParentSceneNode();
    if(hand->getAnimationState("Point")->getEnabled())
    {
        // The mesh box includes empty space around the animated pointing pose.
        hand->addSoftwareAnimationRequest(false);
        try
        {
            hand->_updateAnimation();
        }
        catch(...)
        {
            hand->removeSoftwareAnimationRequest(false);
            throw;
        }
        hand->removeSoftwareAnimationRequest(false);
        for(unsigned int sub = 0; sub < hand->getNumSubEntities(); ++sub)
        {
            Ogre::SubEntity* part = hand->getSubEntity(sub);
            if(!part->isVisible())
                continue;
            Ogre::VertexData* data = part->getSubMesh()->useSharedVertices ?
                hand->_getSkelAnimVertexData() : part->_getSkelAnimVertexData();
            const Ogre::VertexElement* element = data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
            Ogre::HardwareVertexBufferSharedPtr buffer = data->vertexBufferBinding->getBuffer(element->getSource());
            Ogre::HardwareBufferLockGuard lock(buffer, Ogre::HardwareBuffer::HBL_READ_ONLY);
            unsigned char* bytes = static_cast<unsigned char*>(lock.pData);
            for(size_t i = 0; i < data->vertexCount; ++i)
            {
                float* vertex = nullptr;
                element->baseVertexPointerToElement(bytes +
                    (data->vertexStart + i) * buffer->getVertexSize(), &vertex);
                extendHandCursorBounds(bounds, camera, origin, mHandKeeperNode, model,
                    Ogre::Vector3(vertex[0], vertex[1], vertex[2]));
            }
        }
        return bounds;
    }
    const Ogre::AxisAlignedBox::Corners corners = hand->getBoundingBox().getAllCorners();
    for(int i = 0; i < 8; ++i)
    {
        // Overlay's parent already follows the world camera; use camera-local transforms.
        extendHandCursorBounds(bounds, camera, origin, mHandKeeperNode, model, corners[i]);
    }
    return bounds;
}

void RenderManager::moveWorldCoords(Ogre::Real x, Ogre::Real y)
{
    if(mHandLightNode != nullptr)
    {
        mHandLightNode->setPosition(x, y,  KEEPER_HAND_WORLD_Z);
    }
}

void RenderManager::rrSetHandPose(bool pointing, bool digging, bool building)
{
    const bool holding = mHeldCreatureDisplayEnabled && mHeldCreatureGrip->numChildren() != 0;
    std::string pose = "Idle";
    if(mHandGrabbing)
        pose = "Hold";
    else if(digging)
        pose = "Dig";
    else if(building)
        pose = "Build";
    else if(pointing)
        pose = "Point";
    else if(holding)
        pose = "Hold";
    if(pose != mHandPose)
    {
        mHandPose = pose;
        rrCancelIdleHandAnimation();
    }
    if(mHandAnimationState != nullptr)
    {
        const std::string current = mHandAnimationState->getAnimationName();
        const bool transition = current == "PointTransition";
        const bool openOrPoint = mHandPose == "Idle" || mHandPose == "Point";
        if(mHandAnimationState->getLoop() && current != mHandPose &&
           (current == "Idle" || current == "Point") && openOrPoint)
        {
            mHandAnimationState = setEntityAnimation(mSceneManager->getEntity("keeperHandEnt"), "PointTransition", false);
            if(current == "Point")
                mHandAnimationState->setTimePosition(mHandAnimationState->getLength());
        }
        else if((mHandAnimationState->getLoop() || (transition && !openOrPoint)) && current != mHandPose)
            mHandAnimationState = setEntityAnimation(mSceneManager->getEntity("keeperHandEnt"), mHandPose, true);
    }
    if(mHandPickaxe != nullptr)
        mHandPickaxe->setVisible(mHandKeeperHandVisibility == 0 && mHandAnimationState != nullptr &&
            ((digging && mHandAnimationState->getLoop()) || mHandAnimationState->getAnimationName() == "DigSwing"));
    if(mHandHammer != nullptr)
        mHandHammer->setVisible(mHandKeeperHandVisibility == 0 && mHandAnimationState != nullptr &&
            (mHandAnimationState->getAnimationName() == "Build" || mHandAnimationState->getAnimationName() == "BuildSwing"));
}

void RenderManager::rrPlayBuildAnimation()
{
    mHandAnimationState = setEntityAnimation(mSceneManager->getEntity("keeperHandEnt"), "BuildSwing", false);
}

bool RenderManager::rrIsIdleHandAnimationPlaying() const
{
    if(mHandAnimationState == nullptr)
        return false;
    const Ogre::String& current = mHandAnimationState->getAnimationName();
    return std::find(std::begin(IDLE_HAND_ANIMATIONS), std::end(IDLE_HAND_ANIMATIONS), current) !=
        std::end(IDLE_HAND_ANIMATIONS);
}

bool RenderManager::rrPlayIdleHandAnimation()
{
    if(mHandKeeperHandVisibility != 0 || mHandPose == "Hold" || mHandAnimationState == nullptr ||
        !mHandAnimationState->getLoop())
        return false;
    const size_t count = sizeof(IDLE_HAND_ANIMATIONS) / sizeof(IDLE_HAND_ANIMATIONS[0]);
    mHandAnimationState = setEntityAnimation(mSceneManager->getEntity("keeperHandEnt"),
        IDLE_HAND_ANIMATIONS[Random::Uint(0, static_cast<unsigned>(count - 1))], false);
    return true;
}

void RenderManager::rrCancelIdleHandAnimation()
{
    if(!rrIsIdleHandAnimationPlaying())
        return;
    Ogre::Entity* hand = mSceneManager->getEntity("keeperHandEnt");
    mHandAnimationState = setEntityAnimation(hand, mHandPose, true);
    alignKeeperHandPointer(hand, mHandAnimationState, mHandHammer, mHammerStrikePoint, mHandPickaxe);
}

void RenderManager::rrPlayDigAnimation()
{
    mHandAnimationState = setEntityAnimation(mSceneManager->getEntity("keeperHandEnt"), "DigSwing", false);
}

// Lift of the borders above the top of the rendered wall.
static const float WALL_BORDER_LIFT = 0.02f;

//! \brief Gets the height at which the preview border of a full tile is drawn.
//! \param sceneManager The scene manager holding the rendered tile mesh.
//! \param tile The full tile. The revealed tile mesh is used, or else the fog of war mesh.
//! \param height Receives the top of the rendered wall plus WALL_BORDER_LIFT.
//! \return false if the tile has no mesh, in which case height is not modified.
static bool getWallPreviewHeight(Ogre::SceneManager* sceneManager, Tile* tile, float& height)
{
    Ogre::MovableObject* wall = tile->getFogOfWarMesh();
    const std::string meshName = tile->getOgreNamePrefix() + tile->getName() + "_tileMesh";
    if(sceneManager->hasEntity(meshName))
        wall = sceneManager->getEntity(meshName);
    if(wall == nullptr)
        return false;
    height = wall->getWorldBoundingBox(true).getMaximum().z + WALL_BORDER_LIFT;
    return true;
}

// Half width of a tile and of the inner edge of its filled preview border.
static const float PREVIEW_TILE_HALF = 0.5f;
static const float PREVIEW_BORDER_INNER_HALF = 0.44f;

//! \brief Adds the filled border band along one edge of a preview frame (two triangles).
//! \param object The manual object, which must be inside a triangle list section.
//! \param outerStart Start corner of the edge on the outer rim.
//! \param outerEnd End corner of the edge on the outer rim.
//! \param innerEnd End corner of the edge on the inner rim.
//! \param innerStart Start corner of the edge on the inner rim.
//! \param colour Colour of the band.
static void addPreviewBorderBand(Ogre::ManualObject* object, const Ogre::Vector3& outerStart,
        const Ogre::Vector3& outerEnd, const Ogre::Vector3& innerEnd, const Ogre::Vector3& innerStart,
        const Ogre::ColourValue& colour)
{
    for(const Ogre::Vector3& point : {outerStart, outerEnd, innerEnd, outerStart, innerEnd, innerStart})
    {
        object->position(point);
        object->colour(colour);
    }
}

//! \brief Draws selection borders, sharing the filled frame width for construction and digging.
//! A dig selection (hover or drag) is flat: only the rendered tile top is framed, never a 3D block.
//! \param tiles The selected tiles. An empty list removes the preview.
//! \param colour Colour of the borders.
//! \param construction Also draws the filled border of building floors.
//! \param digging Also draws the filled borders of selected walls (digging selection).
//! \param singleRectangle Draws one outline around all given tiles instead of one frame per tile
//!        (the rectangle of a drag selection).
//! \param edgePlaces Places beyond the map edge (no tile) that are framed like undiscovered tiles, so a selection
//!        can reach over the edge without showing where it is.
//! \param edgeHeight The height at which the frame of an edge place is drawn (rrGetEdgeMarkHeight).
void RenderManager::rrDrawTilePreview(const std::vector<Tile*>& tiles, const Ogre::ColourValue& colour, bool construction, bool digging, bool singleRectangle,
    const std::vector<std::pair<int, int> >& edgePlaces, float edgeHeight)
{
    if(singleRectangle)
    {
        if(mTilePreview == nullptr)
        {
            if(tiles.empty() && edgePlaces.empty())
                return;
            mTilePreview = mSceneManager->createManualObject("KeeperTilePreview");
            mTilePreview->setDynamic(true);
            mTilePreview->setCastShadows(false);
            mSceneManager->getRootSceneNode()->createChildSceneNode("KeeperTilePreviewNode")->attachObject(mTilePreview);
        }
        mTilePreview->clear();
        if(tiles.empty() && edgePlaces.empty())
            return;

        int minX = tiles.empty() ? edgePlaces.front().first : tiles.front()->getX();
        int maxX = minX;
        int minY = tiles.empty() ? edgePlaces.front().second : tiles.front()->getY();
        int maxY = minY;
        float z = TILE_PREVIEW_FLOOR_HEIGHT;
        for(const std::pair<int, int>& place : edgePlaces)
        {
            minX = std::min(minX, place.first);
            maxX = std::max(maxX, place.first);
            minY = std::min(minY, place.second);
            maxY = std::max(maxY, place.second);
            z = std::max(z, edgeHeight + WALL_BORDER_LIFT);
        }
        for(Tile* tile : tiles)
        {
            minX = std::min(minX, tile->getX());
            maxX = std::max(maxX, tile->getX());
            minY = std::min(minY, tile->getY());
            maxY = std::max(maxY, tile->getY());
            Ogre::MovableObject* surface = tile->getFogOfWarMesh();
            if(!tile->getHasFogOfWar())
            {
                const std::string meshName = tile->getOgreNamePrefix() + tile->getName() + "_tileMesh";
                if(mSceneManager->hasEntity(meshName))
                    surface = mSceneManager->getEntity(meshName);
            }
            if(surface != nullptr)
                z = std::max(z, surface->getWorldBoundingBox(true).getMaximum().z + WALL_BORDER_LIFT);
        }
        const Ogre::Vector3 corners[] = {
            Ogre::Vector3(minX - PREVIEW_TILE_HALF, minY - PREVIEW_TILE_HALF, z),
            Ogre::Vector3(maxX + PREVIEW_TILE_HALF, minY - PREVIEW_TILE_HALF, z),
            Ogre::Vector3(maxX + PREVIEW_TILE_HALF, maxY + PREVIEW_TILE_HALF, z),
            Ogre::Vector3(minX - PREVIEW_TILE_HALF, maxY + PREVIEW_TILE_HALF, z)
        };
        mTilePreview->begin("debug_draw", Ogre::RenderOperation::OT_LINE_LIST, "Graphics");
        for(int i = 0; i < 4; ++i)
        {
            mTilePreview->position(corners[i]);
            mTilePreview->colour(colour);
            mTilePreview->position(corners[(i + 1) % 4]);
            mTilePreview->colour(colour);
        }
        mTilePreview->end();
        if(construction || digging)
        {
            const Ogre::Vector3 inner[] = {
                Ogre::Vector3(minX - PREVIEW_BORDER_INNER_HALF, minY - PREVIEW_BORDER_INNER_HALF, z),
                Ogre::Vector3(maxX + PREVIEW_BORDER_INNER_HALF, minY - PREVIEW_BORDER_INNER_HALF, z),
                Ogre::Vector3(maxX + PREVIEW_BORDER_INNER_HALF, maxY + PREVIEW_BORDER_INNER_HALF, z),
                Ogre::Vector3(minX - PREVIEW_BORDER_INNER_HALF, maxY + PREVIEW_BORDER_INNER_HALF, z)
            };
            mTilePreview->begin("debug_draw", Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
            for(int i = 0; i < 4; ++i)
            {
                const int next = (i + 1) % 4;
                addPreviewBorderBand(mTilePreview, corners[i], corners[next], inner[next], inner[i], colour);
            }
            mTilePreview->end();
        }
        return;
    }

    if(mTilePreview == nullptr)
    {
        if(tiles.empty())
            return;
        mTilePreview = mSceneManager->createManualObject("KeeperTilePreview");
        mTilePreview->setDynamic(true);
        mTilePreview->setCastShadows(false);
        mSceneManager->getRootSceneNode()->createChildSceneNode("KeeperTilePreviewNode")->attachObject(mTilePreview);
    }
    mTilePreview->clear();
    if(tiles.empty() && edgePlaces.empty())
        return;
    mTilePreview->begin("debug_draw", Ogre::RenderOperation::OT_LINE_LIST, "Graphics");
    // A place beyond the map edge is framed like the top of an undiscovered tile
    for(const std::pair<int, int>& place : edgePlaces)
    {
        const float x = static_cast<float>(place.first);
        const float y = static_cast<float>(place.second);
        const float z = edgeHeight + WALL_BORDER_LIFT;
        const Ogre::Vector3 corners[] = {{x-0.5f,y-0.5f,z}, {x+0.5f,y-0.5f,z},
            {x+0.5f,y+0.5f,z}, {x-0.5f,y+0.5f,z}};
        for(int i = 0; i < 4; ++i)
            addPreviewLine(mTilePreview, corners[i], corners[(i+1)%4], colour);
    }
    for(Tile* tile : tiles)
    {
        const float x = static_cast<float>(tile->getX());
        const float y = static_cast<float>(tile->getY());
        float z = TILE_PREVIEW_FLOOR_HEIGHT;
        // Use the rendered wall, including the existing unrevealed tile
        // representation, so the outline cannot sit inside a taller mesh.
        if((!tile->getEverVisible() || tile->isFullTile()) && !getWallPreviewHeight(mSceneManager, tile, z))
            continue;
        const Ogre::Vector3 corners[] = {{x-0.5f,y-0.5f,z}, {x+0.5f,y-0.5f,z},
            {x+0.5f,y+0.5f,z}, {x-0.5f,y+0.5f,z}};
        for(int i = 0; i < 4; ++i)
        {
            addPreviewLine(mTilePreview, corners[i], corners[(i+1)%4], colour);
            // A dig selection marks only the top face of a full tile: no bottom edge and no vertical edges.
            if(tile->isFullTile() && !digging)
            {
                const Ogre::Vector3 bottom(corners[i].x, corners[i].y, TILE_PREVIEW_FLOOR_HEIGHT);
                const Ogre::Vector3 nextBottom(corners[(i+1)%4].x, corners[(i+1)%4].y, TILE_PREVIEW_FLOOR_HEIGHT);
                addPreviewLine(mTilePreview, bottom, nextBottom, colour);
                addPreviewLine(mTilePreview, bottom, corners[i], colour);
            }
        }
    }
    mTilePreview->end();
    if(construction || digging)
    {
        // A flat ribbon along the tile edge, just above the floor, with an open centre:
        // it reaches inward to this distance from the tile centre.
        const float ribbonHeight = 0.045f;
        const float ribbonInnerHalfWidth = 0.44f;
        mTilePreview->begin("debug_draw", Ogre::RenderOperation::OT_TRIANGLE_LIST, "Graphics");
        for(const std::pair<int, int>& place : edgePlaces)
        {
            const float x = static_cast<float>(place.first);
            const float y = static_cast<float>(place.second);
            const float z = edgeHeight + WALL_BORDER_LIFT;
            const Ogre::Vector3 outer[] = {{x-0.5f,y-0.5f,z}, {x+0.5f,y-0.5f,z},
                {x+0.5f,y+0.5f,z}, {x-0.5f,y+0.5f,z}};
            const Ogre::Vector3 inner[] = {{x-ribbonInnerHalfWidth,y-ribbonInnerHalfWidth,z}, {x+ribbonInnerHalfWidth,y-ribbonInnerHalfWidth,z},
                {x+ribbonInnerHalfWidth,y+ribbonInnerHalfWidth,z}, {x-ribbonInnerHalfWidth,y+ribbonInnerHalfWidth,z}};
            for(int i = 0; i < 4; ++i)
            {
                const int next = (i + 1) % 4;
                addPreviewBorderBand(mTilePreview, outer[i], outer[next], inner[next], inner[i], colour);
            }
        }
        for(Tile* tile : tiles)
        {
            if(tile->isFullTile() && !digging)
                continue;
            const float x = static_cast<float>(tile->getX());
            const float y = static_cast<float>(tile->getY());
            float z = ribbonHeight;
            if((!tile->getEverVisible() || tile->isFullTile()) && !getWallPreviewHeight(mSceneManager, tile, z))
                continue;
            const Ogre::Vector3 outer[] = {{x-0.5f,y-0.5f,z}, {x+0.5f,y-0.5f,z},
                {x+0.5f,y+0.5f,z}, {x-0.5f,y+0.5f,z}};
            const Ogre::Vector3 inner[] = {{x-ribbonInnerHalfWidth,y-ribbonInnerHalfWidth,z}, {x+ribbonInnerHalfWidth,y-ribbonInnerHalfWidth,z},
                {x+ribbonInnerHalfWidth,y+ribbonInnerHalfWidth,z}, {x-ribbonInnerHalfWidth,y+ribbonInnerHalfWidth,z}};
            for(int i = 0; i < 4; ++i)
            {
                const int next = (i + 1) % 4;
                addPreviewBorderBand(mTilePreview, outer[i], outer[next], inner[next], inner[i], colour);
            }
        }
        mTilePreview->end();
    }
}

//! \brief Top height of the earth block on a marked place beyond the map edge, read from its mesh.
float RenderManager::rrGetEdgeMarkHeight(GameMap& gameMap)
{
    const TileSetValue& value = gameMap.getMeshForEdgeMark();
    const std::string meshName = value.getMeshName();
    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName, "Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName, "Graphics");
    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName, "Graphics");
    return meshPtr->getBounds().getMaximum().z;
}

//! \brief Shows one earth block with the dig marking on each marked place beyond the map edge and removes the blocks
//! of places that are not marked any more. A block uses the mesh and the marked material of a marked undiscovered tile.
void RenderManager::rrRefreshEdgeMarks(const std::set<std::pair<int, int> >& marks, GameMap& gameMap)
{
    std::map<std::pair<int, int>, Ogre::SceneNode*>::iterator it = mEdgeMarkNodes.begin();
    while(it != mEdgeMarkNodes.end())
    {
        if(marks.find(it->first) != marks.end())
        {
            ++it;
            continue;
        }

        Ogre::SceneNode* node = it->second;
        const std::string entityName = node->getName() + "_mesh";
        if(mSceneManager->hasEntity(entityName))
        {
            Ogre::Entity* entity = mSceneManager->getEntity(entityName);
            node->detachObject(entity);
            mSceneManager->destroyEntity(entity);
        }
        mSceneManager->destroySceneNode(node);
        mEdgeMarkNodes.erase(it++);
    }

    if(marks.empty())
        return;

    const TileSetValue& value = gameMap.getMeshForEdgeMark();
    const std::string meshName = value.getMeshName();
    if(!Ogre::MeshManager::getSingleton().resourceExists(meshName, "Graphics"))
        Ogre::MeshManager::getSingleton().load(meshName, "Graphics");
    Ogre::MeshPtr meshPtr = Ogre::MeshManager::getSingleton().getByName(meshName, "Graphics");
    unsigned short src;
    if(!meshPtr->suggestTangentVectorBuildParams(src))
        meshPtr->buildTangentVectors(src);

    for(const std::pair<int, int>& mark : marks)
    {
        if(mEdgeMarkNodes.find(mark) != mEdgeMarkNodes.end())
            continue;

        const std::string nodeName = "EdgeMark_" + Helper::toString(mark.first) + "_" + Helper::toString(mark.second);
        Ogre::SceneNode* node = mSceneManager->getRootSceneNode()->createChildSceneNode(nodeName,
            Ogre::Vector3(static_cast<Ogre::Real>(mark.first), static_cast<Ogre::Real>(mark.second), 0.0f));
        Ogre::Entity* entity = mSceneManager->createEntity(nodeName + "_mesh", meshPtr);
        node->attachObject(entity);
        entity->setCastShadows(false);
        entity->setLightMask(ALL_LIGHTS_MASK);
        if(!value.getMaterialName().empty())
            entity->setMaterialName(value.getMaterialName());
        // Marked, without seat colour and without vision: the look of a marked undiscovered tile
        colourizeEntity(entity, nullptr, true, false);

        // The block is turned like the tile set turns this tile
        Ogre::Quaternion q;
        if(value.getRotationX() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(value.getRotationX()), Ogre::Vector3::UNIT_X);
        if(value.getRotationY() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(value.getRotationY()), Ogre::Vector3::UNIT_Y);
        if(value.getRotationZ() != 0.0f)
            q = q * Ogre::Quaternion(Ogre::Degree(value.getRotationZ()), Ogre::Vector3::UNIT_Z);
        if(q != Ogre::Quaternion::IDENTITY)
            node->rotate(q);

        mEdgeMarkNodes[mark] = node;
    }
}

bool RenderManager::getKeeperHandPosition(Ogre::Vector3& position) const
{
    if(mHandLightNode == nullptr)
        return false;

    position = mHandLightNode->getPosition();
    return true;
}

void RenderManager::entitySlapped()
{
    Ogre::Entity* ent = mSceneManager->getEntity("keeperHandEnt");
    if(ent->hasAnimationState("Slap"))
        mHandAnimationState = setEntityAnimation(ent, "Slap", false);

    // The creatures that stand around look at the hand that slaps
    if((CreatureReactions::getSingletonPtr() != nullptr) && (mHandLightNode != nullptr))
    {
        // The creature that was slapped reacts, the ones around only look
        CreatureReactions::getSingleton().noteSlapped(mHandLightNode->getPosition());
        CreatureReactions::getSingleton().noteNearbyEvent("AmbientLookSlap", mHandLightNode->getPosition(), nullptr,
            SLAP_LOOK_INTERVAL);
    }
}

std::string RenderManager::rrBuildTintedMaterial(const std::string& materialNameBase,
        const Ogre::ColourValue& color)
{
    std::string materialNameToUse = materialNameBase + "_" + Helper::toString(color);

    Ogre::MaterialPtr requestedMaterial = Ogre::MaterialPtr(Ogre::MaterialManager::getSingleton().getByName(materialNameToUse));

    // If this texture has been copied and colourized, we can return
#if defined(OGRE_VERSION) && OGRE_VERSION < 0x10A00
    if (!requestedMaterial.isNull())
#else
    if (requestedMaterial)
#endif
        return materialNameToUse;

    Ogre::MaterialPtr oldMaterial = Ogre::MaterialManager::getSingleton().getByName(materialNameBase);

    Ogre::MaterialPtr newMaterial = oldMaterial->clone(materialNameToUse);
    if (!mShaderGenerator->cloneShaderBasedTechniques(*oldMaterial,
                                                      *newMaterial)) {
        OD_LOG_ERR("Failed to clone rtss for material: " + materialNameBase);
    }

    for (unsigned short j = 0; j < newMaterial->getNumTechniques(); ++j)
    {
        Ogre::Technique* technique = newMaterial->getTechnique(j);
        Ogre::String techniqueName = technique->getName();
        if (technique->getNumPasses() == 0 || techniqueName.find("ZPrePassScheme") != Ogre::String::npos)
            continue;

        for (uint16_t i = 0; i < technique->getNumPasses(); ++i)
        {
            Ogre::Pass* pass = technique->getPass(i);
            pass->getTextureUnitState(0)->setColourOperationEx(Ogre::LayerBlendOperationEx::LBX_MODULATE,
                Ogre::LayerBlendSource::LBS_TEXTURE, Ogre::LayerBlendSource::LBS_MANUAL, Ogre::ColourValue(),
                color);
        }
    }

    return materialNameToUse;
}

void RenderManager::rrMinimapRendering(bool postRender, bool keepWorldLighting)
{
    if(mTilePreview != nullptr)
        mTilePreview->setVisible(postRender);
    if(mHandLight != nullptr)
        mHandLight->setVisible(postRender);

    mLightSceneNode->setVisible(postRender || keepWorldLighting);
}

void RenderManager::changeRenderQueueRecursive(Ogre::SceneNode* node, uint8_t renderQueueId)
{
    for(unsigned short i = 0; i < node->numAttachedObjects(); ++i)
    {
        Ogre::MovableObject* obj = node->getAttachedObject(i);
        obj->setRenderQueueGroup(renderQueueId);
    }

    for(unsigned short i = 0; i < node->numChildren(); ++i)
    {
        Ogre::SceneNode* childNode = dynamic_cast<Ogre::SceneNode *>(node->getChild(i));
        if(childNode == nullptr)
            continue;

        changeRenderQueueRecursive(childNode, renderQueueId);
    }
}

Ogre::AnimationState* RenderManager::setEntityAnimation(Ogre::Entity* ent, const std::string& animation, bool loop)
{
    Ogre::AnimationStateSet* animationSet = ent->getAllAnimationStates();
    if(animationSet == nullptr)
        return nullptr;

    Ogre::AnimationState* animState = nullptr;

    for(Ogre::AnimationStateIterator asi =
        animationSet->getAnimationStateIterator(); asi.hasMoreElements(); asi.moveNext())
    {
        Ogre::AnimationState* as = asi.peekNextValue();
        if(as->getAnimationName() == animation)
        {
            // We we are not currently playing the animation or if we
            // are not looped, we start the animation from the beginning
            if(!as->getEnabled() || !loop)
                as->setTimePosition(0);

            as->setLoop(loop);
            // A creature reaction may have hidden the clip by giving it no weight
            as->setWeight(1.0f);
            as->setEnabled(true);
            animState = as;
            continue;
        }
        as->setEnabled(false);
    }

    if(animState != nullptr && ent->getName() == "keeperHandEnt")
    {
        const bool tool = animation == "Dig" || animation == "DigSwing";
        const bool building = animation == "Build" || animation == "BuildSwing";
        ent->setMaterialName(tool || building || animation == "Hold" ? "Keeperhand/ToolGrip" : "Keeperhand", "Graphics");
        if(mHandPickaxe != nullptr)
            mHandPickaxe->setVisible(tool && mHandKeeperHandVisibility == 0);
        if(mHandHammer != nullptr)
            mHandHammer->setVisible(building && mHandKeeperHandVisibility == 0);
        if(mHandIdleProp != nullptr)
            mHandIdleProp->setVisible(false);
    }

    return animState;
}

template <typename Manager> bool RenderManager::removeIfExists(std::string resourceName,std::string resourceGroup )
{

    if(Manager::getSingleton().resourceExists(resourceName, resourceGroup))
    {
        Manager::getSingleton().remove(resourceName, resourceGroup);
        return true;
    }
    return false;
}
