/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef SOUNDEVENTS_H
#define SOUNDEVENTS_H

#include <string>

class Creature;
class Tile;

//! \brief The volume group of a sound family: the settings give every group its own volume. The sounds a room makes
//! (every family below "Rooms/", in every room, the dungeon heart included) form the group of the room sounds; every
//! other sound effect (creatures, combat, footsteps, traps, doors, spells, the world, the interface) is an effect.
//! The groups are the ones of the sliders of the settings (SoundVolumes::Group roomSounds and effects); the sound
//! manager plays every family with the volume of its slider.
enum class SoundGroup
{
    roomSounds,
    effects
};

//! \brief Small helpers that play the own sound effects at the moments that had no sound: the server sends a
//! positioned sound to the human keepers that see the place, the client plays a positioned or an interface sound.
//! A family is the folder below sounds/Spatial (positioned) or below sounds/Relative/<voice> (interface) that holds
//! the recordings; one of them is chosen at random.
namespace SoundEvents
{
    //! \brief Prefix of the families of the sounds that rooms make (the group SoundGroup::roomSounds); the same as
    //! SoundVolumes::ROOM_SOUNDS_PREFIX.
    extern const std::string ROOM_FAMILY_PREFIX;

    //! \brief The volume group of a family: SoundGroup::roomSounds for the families below ROOM_FAMILY_PREFIX,
    //! SoundGroup::effects for every other family; it follows SoundVolumes::getSpatialGroup, the rule of the sliders.
    //! \param family The family below sounds/Spatial or sounds/Relative/<voice>.
    SoundGroup groupOfFamily(const std::string& family);

    //! \brief Server: plays the positioned sound family at the tile for every human keeper that sees the tile.
    //! \param tile The tile the sound comes from.
    //! \param family The full family below sounds/Spatial (for example "Combat/Parry").
    void fireAtTile(Tile& tile, const std::string& family);

    //! \brief Server: plays the positioned sound family at the tile of the creature for every human keeper that sees
    //! that tile. Nothing happens for a creature that is not on a tile.
    //! \param creature The creature the sound comes from.
    //! \param family The full family below sounds/Spatial.
    void fireAtCreature(const Creature& creature, const std::string& family);

    //! \brief Client: plays the positioned sound family at the place; nothing happens without the sound manager.
    //! \param family The full family below sounds/Spatial.
    //! \param x The x position of the place.
    //! \param y The y position of the place.
    void playAt(const std::string& family, float x, float y);

    //! \brief Client: plays the positioned sound family at the creature; nothing happens without the sound manager.
    //! \param family The full family below sounds/Spatial.
    //! \param creature The creature the sound comes from.
    void playAtCreature(const std::string& family, const Creature& creature);

    //! \brief The end sound of the effect of a keeper spell, found by the particle script of the effect: Haste, Slow,
    //! Strength, Weak or Defense; empty for every other effect.
    //! \param particleScript The particle script of the creature effect (for example "SpellCreatureHaste").
    std::string spellEffectEndFamily(const std::string& particleScript);

    //! \brief Client: plays the interface sound family (not positioned); nothing happens without the sound manager.
    //! \param family The family below sounds/Relative/<voice> (for example "Interface/WindowOpen").
    void playInterface(const std::string& family);
}

//! \brief The interface sounds of the own missing sounds (families below sounds/Relative/<voice>/).
namespace SoundInterface
{
    const std::string Hover = "Interface/Hover";
    const std::string TabSwitch = "Interface/TabSwitch";
    const std::string Checkbox = "Interface/Checkbox";
    const std::string SliderNotch = "Interface/SliderNotch";
    const std::string ListSelect = "Interface/ListSelect";
    const std::string WindowOpen = "Interface/WindowOpen";
    const std::string WindowClose = "Interface/WindowClose";
    const std::string SelectRoom = "Interface/SelectRoom";
    const std::string SelectTrap = "Interface/SelectTrap";
    const std::string SelectSpell = "Interface/SelectSpell";
    const std::string PlacementInvalid = "Interface/PlacementInvalid";
    const std::string NoGold = "Interface/NoGold";
    const std::string HandCooldown = "Interface/HandCooldown";
    const std::string SellMode = "Interface/SellMode";
    const std::string SellConfirm = "Interface/SellConfirm";
    const std::string DigUnmark = "Interface/DigUnmark";
    const std::string ResearchQueued = "Interface/ResearchQueued";
    const std::string ResearchFinished = "Interface/ResearchFinished";
    const std::string EventPopup = "Interface/EventPopup";
    const std::string CriticalPopup = "Interface/CriticalPopup";
    const std::string ChatReceived = "Interface/ChatReceived";
    const std::string ChatSent = "Interface/ChatSent";
    const std::string MinimapJump = "Interface/MinimapJump";
    const std::string BookmarkSet = "Interface/BookmarkSet";
    const std::string BookmarkRecall = "Interface/BookmarkRecall";
    const std::string ObjectiveUpdated = "Interface/ObjectiveUpdated";
    const std::string MapNodeSelect = "Interface/MapNodeSelect";
    const std::string LevelUnlocked = "Interface/LevelUnlocked";
    const std::string BriefingOpen = "Interface/BriefingOpen";
    const std::string DefeatWindow = "Interface/DefeatWindow";
    const std::string VictoryWindow = "Interface/VictoryWindow";
    const std::string SaveDone = "Interface/SaveDone";
    const std::string LoadDone = "Interface/LoadDone";
    const std::string Pause = "Interface/Pause";
    const std::string Resume = "Interface/Resume";
    const std::string Screenshot = "Interface/Screenshot";
    const std::string EditorPaint = "Interface/EditorPaint";
    const std::string EditorPlace = "Interface/EditorPlace";
    const std::string EditorErase = "Interface/EditorErase";
    const std::string MenuStart = "Interface/MenuStart";
    const std::string MenuBack = "Interface/MenuBack";
    //! The sounds of the game and of the spells that are heard everywhere (not positioned)
    const std::string UnderAttack = "Game/UnderAttack";
    const std::string LevelStart = "Game/LevelStart";
    const std::string TimeTick = "Game/TimeTick";
    const std::string WaveWarningHorn = "Game/WaveWarningHorn";
    const std::string HiddenStoneOpens = "Game/HiddenStoneOpens";
    const std::string HeartstoneShard = "Game/HeartstoneShard";
    const std::string PossessManaWarning = "Spells/PossessManaWarning";
    const std::string NoMana = "Spells/NoMana";
    const std::string Cooldown = "Spells/Cooldown";
}

#endif // SOUNDEVENTS_H
