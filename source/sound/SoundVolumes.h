/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef SOUNDVOLUMES_H
#define SOUNDVOLUMES_H

#include <string>

//! \brief The volume groups of the audio settings (tab Audio): next to the overall volume, which is the volume of the
//! listener and sets all audio, every sound belongs to exactly one group with a slider of its own.
//!
//! The group of a sound follows from its family (its folder below "sounds/Spatial" or "sounds/Relative/<voice>"), so a
//! new sound family needs no code to find its slider:
//!  - music: every music track (MusicPlayer), and nothing else;
//!  - keeperLines: every relative family below "Keeper/" (the keeper lines, KeeperLines::isKeeperLine);
//!  - roomSounds: every spatial family below "Rooms/": every sound a room makes, in every room, including the dungeon
//!    heart ("Rooms/Heart/..."), the room loops and the wall torches of the rooms ("Rooms/Torch/...");
//!  - effects: every other family: creatures ("Creatures/..."), combat, traps ("Traps/..."), doors ("Doors/..."),
//!    spells ("Spells/..."), digging, claiming and building ("Game/..."), ghosts and the interface clicks
//!    ("Interface/...").
//! A new room sound therefore goes below "Rooms/<room>/", a new keeper line below "Keeper/" and every other new sound
//! anywhere else.
namespace SoundVolumes
{
    //! \brief The groups with a slider of their own
    enum class Group
    {
        music,
        keeperLines,
        roomSounds,
        effects
    };

    //! \brief The number of groups
    const unsigned int NB_GROUPS = 4;

    //! \brief The highest volume of a slider in percent (the lowest is 0, silent)
    const float MAX_PERCENT = 100.0f;

    //! \brief The folder of the room sounds below "sounds/Spatial"
    const std::string ROOM_SOUNDS_PREFIX = "Rooms/";

    //! \brief The group of a spatial sound family (a folder below "sounds/Spatial"): roomSounds for the families
    //! below "Rooms/", effects for every other family.
    Group getSpatialGroup(const std::string& family);

    //! \brief The group of a relative sound family (a folder below "sounds/Relative/<voice>"): keeperLines for the
    //! keeper lines ("Keeper/..."), effects for every other family (the interface sounds).
    Group getRelativeGroup(const std::string& family);

    //! \brief A slider value limited to 0 to MAX_PERCENT; a value that is no number gives MAX_PERCENT.
    float clampPercent(float percent);

    //! \brief Sets the volume of the group in percent (limited to 0 to MAX_PERCENT).
    void setPercent(Group group, float percent);

    //! \brief The volume of the group in percent; MAX_PERCENT until it is set.
    float getPercent(Group group);

    //! \brief The factor of the group that multiplies the own volume of a sound: 0 (silent) to 1 (full).
    float getFactor(Group group);
}

#endif // SOUNDVOLUMES_H
