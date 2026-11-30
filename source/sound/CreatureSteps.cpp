/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "sound/CreatureSteps.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/Tile.h"
#include "gamemap/GameMap.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
#include "sound/SoundEffectsManager.h"

#include <SFML/Audio/Listener.hpp>

#include <map>
#include <vector>

namespace
{
//! \brief Creatures farther than this (world units) from the listener make no step sounds
const float STEP_HEARING_DISTANCE = 24.0f;
//! \brief A loop of a moving creature stops when it has not moved for this many seconds
const double LOOP_STOP_SECONDS = 0.6;
//! \brief A sound between the steps (the wings of a large creature) comes every this many steps
const uint32_t EXTRA_EVERY_STEPS = 3;
//! \brief A move shorter than this (tiles) in one frame is no walk (the server corrects a position)
const float MIN_MOVE = 0.001f;
//! \brief A move longer than this (tiles) in one frame is a jump (a drop, a teleport), not a walk
const float MAX_MOVE = 2.0f;

//! \brief What is remembered of a creature between two frames.
struct StepState
{
    StepState() :
        mWalked(0.0),
        mSinceMove(0.0),
        mNbSteps(0),
        mLoop(0),
        mOnWater(false),
        mOnLava(false),
        mSeen(false)
    {}

    Ogre::Vector3 mLast;
    //! Tiles walked since the last step
    double mWalked;
    //! Seconds since the creature moved
    double mSinceMove;
    uint32_t mNbSteps;
    //! The handle of the running loop (0 = none)
    uint32_t mLoop;
    bool mOnWater;
    bool mOnLava;
    //! Seen in this frame
    bool mSeen;
};

//! \brief The creatures that were seen by their name
std::map<std::string, StepState> sStates;

//! \brief Stops the loop of the state if one runs.
void stopLoop(StepState& state)
{
    if((state.mLoop != 0) && (SoundEffectsManager::getSingletonPtr() != nullptr))
        SoundEffectsManager::getSingleton().stopSpatialLoop(state.mLoop);
    state.mLoop = 0;
}

//! \brief True for a floor the creature is on that is open water (no bridge over it).
bool isWater(const Tile* tile)
{
    return (tile != nullptr) && (tile->getType() == TileType::water) && !tile->getHasBridge();
}

//! \brief True for a floor that is open lava (no bridge over it).
bool isLava(const Tile* tile)
{
    return (tile != nullptr) && (tile->getType() == TileType::lava) && !tile->getHasBridge();
}

//! \brief True for a tile covered by a wooden bridge.
bool isWoodenBridge(const Tile* tile)
{
    if((tile == nullptr) || !tile->getHasBridge())
        return false;

    const Room* room = tile->getCoveringRoom();
    return (room != nullptr) && (room->getType() == RoomType::bridgeWooden);
}

//! \brief True for a claimed floor or the floor of a room (tiles laid by the keeper).
bool isTiledFloor(const Tile* tile)
{
    if(tile == nullptr)
        return false;

    const TileVisual visual = tile->getTileVisual();
    return (visual == TileVisual::claimedGround) ||
        ((visual >= TileVisual::dungeonTempleRoom) && (visual < TileVisual::countTileVisual) &&
         (visual != TileVisual::manaWellGround));
}

//! \brief The family of one step of the creature on the tile: the ground decides on water and on a wooden bridge, a
//! small or medium creature sounds tiled on a claimed floor, else the kind of its class.
std::string stepFamily(StepKind kind, const Tile* tile)
{
    if((kind == StepKind::none) || (kind == StepKind::wings))
        return CreatureSteps::familyOfKind(kind);
    if(isWater(tile))
        return "Footsteps/Water";
    if(isWoodenBridge(tile))
        return "Footsteps/WoodenBridge";
    if(((kind == StepKind::smallStep) || (kind == StepKind::medium)) && isTiledFloor(tile))
        return "Footsteps/Tiled";
    return CreatureSteps::familyOfKind(kind);
}

//! \brief Plays the positioned sound at the position.
void playAt(const std::string& family, const Ogre::Vector3& position)
{
    if(family.empty() || (SoundEffectsManager::getSingletonPtr() == nullptr))
        return;

    SoundEffectsManager::getSingleton().playSpatialSound(family, position.x, position.y);
}
}

//! \brief The step kind, the loop and the extra sound of the classes of the roster; an unknown class walks like a
//! medium creature.
StepSound CreatureSteps::stepSoundOfClass(const std::string& className)
{
    StepSound sound;
    static const char* const smallClasses[] = {"Ziv", "DwarfWorker", "Goblin", "Gnome", "DwarfWarrior", "RunelordDwarf"};
    static const char* const heavyClasses[] = {"Minotaur", "Butcher", "PitDemon", "Werewolf"};
    static const char* const armouredClasses[] = {"Knight", "Paladin", "Defender", "ShadowLord"};
    static const char* const hugeClasses[] = {"Cyclops", "Dragon", "Troll"};
    static const char* const floatingClasses[] = {"Banshee", "Lich"};
    for(const char* name : smallClasses)
        if(className == name)
            sound.mKind = StepKind::smallStep;
    for(const char* name : heavyClasses)
        if(className == name)
            sound.mKind = StepKind::heavy;
    for(const char* name : armouredClasses)
        if(className == name)
            sound.mKind = StepKind::armoured;
    for(const char* name : hugeClasses)
        if(className == name)
            sound.mKind = StepKind::huge;
    for(const char* name : floatingClasses)
    {
        if(className != name)
            continue;
        sound.mKind = StepKind::none;
        sound.mLoopFamily = "Footsteps/Hover";
    }
    if(className == "Skeleton")
        sound.mKind = StepKind::bones;
    if(className == "CrystalGolem")
        sound.mKind = StepKind::crystal;
    if(className == "CaveHornet")
    {
        sound.mKind = StepKind::wings;
        sound.mLoopFamily = "Footsteps/InsectBuzz";
    }
    // The dragon stomps, and its wings beat now and then
    if(className == "Dragon")
        sound.mExtraFamily = "Footsteps/Wings";
    return sound;
}

//! \brief The family of the steps of the kind.
std::string CreatureSteps::familyOfKind(StepKind kind)
{
    switch(kind)
    {
        case StepKind::smallStep:
            return "Footsteps/SmallStone";
        case StepKind::medium:
            return "Footsteps/MediumStone";
        case StepKind::heavy:
            return "Footsteps/HeavyStone";
        case StepKind::armoured:
            return "Footsteps/Armoured";
        case StepKind::bones:
            return "Footsteps/BoneClatter";
        case StepKind::crystal:
            return "Footsteps/CrystalGrind";
        case StepKind::huge:
            return "Footsteps/HugeStomp";
        case StepKind::wings:
            return "Footsteps/Wings";
        case StepKind::none:
        default:
            return std::string();
    }
}

//! \brief Short strides for small creatures, long ones for the huge creatures and the beat of the wings.
double CreatureSteps::strideOfKind(StepKind kind)
{
    switch(kind)
    {
        case StepKind::smallStep:
            return 0.45;
        case StepKind::medium:
            return 0.6;
        case StepKind::heavy:
            return 0.8;
        case StepKind::armoured:
            return 0.65;
        case StepKind::bones:
            return 0.55;
        case StepKind::crystal:
            return 0.8;
        case StepKind::huge:
            return 1.1;
        case StepKind::wings:
            return 1.2;
        case StepKind::none:
        default:
            return 1.0;
    }
}

//! \brief Plays the steps, the splash into water, the sizzle in lava and the loops of the creatures near the listener;
//! a creature that is gone, dead, in the hand or far away is forgotten and its loop stops.
void CreatureSteps::update(GameMap* gameMap, double timeSinceLastFrame)
{
    if((gameMap == nullptr) || (SoundEffectsManager::getSingletonPtr() == nullptr))
    {
        clear();
        return;
    }

    for(std::map<std::string, StepState>::iterator it = sStates.begin(); it != sStates.end(); ++it)
        it->second.mSeen = false;

    const sf::Vector3f listener = sf::Listener::getPosition();
    for(Creature* creature : gameMap->getCreatures())
    {
        if(!creature->getIsOnMap() || !creature->isAlive() || creature->isInHand())
            continue;

        const Ogre::Vector3& position = creature->getPosition();
        const float dx = position.x - listener.x;
        const float dy = position.y - listener.y;
        if((dx * dx + dy * dy) > (STEP_HEARING_DISTANCE * STEP_HEARING_DISTANCE))
            continue;

        std::map<std::string, StepState>::iterator found = sStates.find(creature->getName());
        if(found == sStates.end())
        {
            StepState fresh;
            fresh.mLast = position;
            const Tile* firstTile = creature->getPositionTile();
            fresh.mOnWater = isWater(firstTile);
            fresh.mOnLava = isLava(firstTile);
            found = sStates.insert(std::make_pair(creature->getName(), fresh)).first;
        }
        StepState& state = found->second;
        state.mSeen = true;

        const StepSound sound = stepSoundOfClass(creature->getDefinition()->getClassName());
        const Ogre::Vector3 delta = position - state.mLast;
        const float moved = Ogre::Vector2(delta.x, delta.y).length();
        state.mLast = position;
        if((moved < MIN_MOVE) || (moved > MAX_MOVE))
        {
            state.mSinceMove += timeSinceLastFrame;
            if(state.mSinceMove > LOOP_STOP_SECONDS)
                stopLoop(state);
            continue;
        }
        state.mSinceMove = 0.0;

        // The loop of a creature that buzzes or floats runs while it moves, at the creature
        if(!sound.mLoopFamily.empty())
        {
            if(state.mLoop == 0)
                state.mLoop = SoundEffectsManager::getSingleton().startSpatialLoop(sound.mLoopFamily, position.x,
                    position.y, position.z);
            else
                SoundEffectsManager::getSingleton().setSpatialLoopPosition(state.mLoop, position.x, position.y,
                    position.z);
        }

        // A creature that walks into water splashes, one that walks into lava sizzles (a floating one does not)
        const Tile* tile = creature->getPositionTile();
        const bool onWater = isWater(tile);
        const bool onLava = isLava(tile);
        if(sound.mKind != StepKind::none)
        {
            if(onWater && !state.mOnWater)
                playAt("Game/WaterSplash", position);
            if(onLava && !state.mOnLava)
                playAt("Game/LavaSizzle", position);
        }
        state.mOnWater = onWater;
        state.mOnLava = onLava;

        if(sound.mKind == StepKind::none)
            continue;

        state.mWalked += moved;
        if(state.mWalked < strideOfKind(sound.mKind))
            continue;

        state.mWalked = 0.0;
        ++state.mNbSteps;
        playAt(stepFamily(sound.mKind, tile), position);
        if(!sound.mExtraFamily.empty() && ((state.mNbSteps % EXTRA_EVERY_STEPS) == 0))
            playAt(sound.mExtraFamily, position);
    }

    // The creatures that were not seen are gone or far away
    for(std::map<std::string, StepState>::iterator it = sStates.begin(); it != sStates.end();)
    {
        if(it->second.mSeen)
        {
            ++it;
            continue;
        }
        stopLoop(it->second);
        it = sStates.erase(it);
    }
}

//! \brief Stops every loop and forgets the creatures.
void CreatureSteps::clear()
{
    for(std::map<std::string, StepState>::iterator it = sStates.begin(); it != sStates.end(); ++it)
        stopLoop(it->second);
    sStates.clear();
}
