/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "sound/SoundEvents.h"

#include "entities/Creature.h"
#include "entities/Tile.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "sound/SoundEffectsManager.h"
#include "sound/SoundVolumes.h"

#include <vector>

// The prefix of the room sounds is the one of the sliders (SoundVolumes), so both name the same families
const std::string SoundEvents::ROOM_FAMILY_PREFIX = SoundVolumes::ROOM_SOUNDS_PREFIX;

//! \brief SoundGroup::roomSounds for a family below "Rooms/", else SoundGroup::effects. The rule is the one of the
//! sliders (SoundVolumes::getSpatialGroup), which decides the volume every sound is played with.
SoundGroup SoundEvents::groupOfFamily(const std::string& family)
{
    if(SoundVolumes::getSpatialGroup(family) == SoundVolumes::Group::roomSounds)
        return SoundGroup::roomSounds;

    return SoundGroup::effects;
}

//! \brief Sends the positioned sound to every human keeper whose seat sees the tile.
void SoundEvents::fireAtTile(Tile& tile, const std::string& family)
{
    if(ODServer::getSingletonPtr() == nullptr)
        return;

    for(Seat* seat : tile.getSeatsWithVision())
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::playSpatialSound, seat->getPlayer());
        serverNotification->mPacket << family << tile.getX() << tile.getY();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Sends the positioned sound at the tile of the creature, if it stands on one.
void SoundEvents::fireAtCreature(const Creature& creature, const std::string& family)
{
    Tile* tile = creature.getPositionTile();
    if(tile == nullptr)
        return;

    fireAtTile(*tile, family);
}

//! \brief Plays the positioned sound on the client if the sound manager exists.
void SoundEvents::playAt(const std::string& family, float x, float y)
{
    SoundEffectsManager* sounds = SoundEffectsManager::getSingletonPtr();
    if(sounds == nullptr)
        return;

    sounds->playSpatialSound(family, x, y);
}

//! \brief Plays the positioned sound at the position of the creature on the client.
void SoundEvents::playAtCreature(const std::string& family, const Creature& creature)
{
    const Ogre::Vector3 position = creature.getPosition();
    playAt(family, static_cast<float>(position.x), static_cast<float>(position.y));
}

//! \brief Spells/HasteEnd, SlowEnd, StrengthEnd, WeakEnd or DefenseEnd for the particle script of a spell effect.
std::string SoundEvents::spellEffectEndFamily(const std::string& particleScript)
{
    if(particleScript == "SpellCreatureHaste")
        return "Spells/HasteEnd";
    if(particleScript == "SpellCreatureSlow")
        return "Spells/SlowEnd";
    if(particleScript == "SpellCreatureStrength")
        return "Spells/StrengthEnd";
    if(particleScript == "SpellCreatureWeak")
        return "Spells/WeakEnd";
    if(particleScript == "SpellCreatureDefense")
        return "Spells/DefenseEnd";

    return std::string();
}

//! \brief Plays the interface sound on the client if the sound manager exists.
void SoundEvents::playInterface(const std::string& family)
{
    SoundEffectsManager* sounds = SoundEffectsManager::getSingletonPtr();
    if(sounds == nullptr)
        return;

    sounds->playRelativeSound(family);
}
