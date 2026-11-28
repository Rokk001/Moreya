/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#define BOOST_TEST_MODULE SoundVolumes
#include "BoostTestTargetConfig.h"
#include "sound/SoundVolumes.h"

#include <limits>
#include <string>

//! Checks the room sounds: every spatial family below "Rooms/" (all rooms, the dungeon heart, the room loops and the
//! torches of the rooms) goes by the slider of the room sounds, also a family that a later sound package adds.
BOOST_AUTO_TEST_CASE(test_room_families_are_room_sounds)
{
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/Heart/Hit") == SoundVolumes::Group::roomSounds);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/Treasury/DepositGold") == SoundVolumes::Group::roomSounds);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/Tavern/Murmur") == SoundVolumes::Group::roomSounds);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/Torch/Loop") == SoundVolumes::Group::roomSounds);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/Infirmary/Admit") == SoundVolumes::Group::roomSounds);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Rooms/NewRoom/NewSound") == SoundVolumes::Group::roomSounds);
}

//! Checks the effects: creatures, combat, traps, doors, spells, digging and building, ghosts and every family that
//! is not below "Rooms/" go by the slider of the effects; a name that only starts like a room family is no room sound.
BOOST_AUTO_TEST_CASE(test_other_spatial_families_are_effects)
{
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Creatures/Default/Attack") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Creatures/Worker/DigGold") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Creatures/Goblin/Pain") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Traps/Spike/Fire") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Doors/Wooden/Open") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Spells/HealCast") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Game/BuildRoom") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("Ghost/Howl") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("RoomsExtra/Sound") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getSpatialGroup("") == SoundVolumes::Group::effects);
}

//! Checks the relative sounds: the keeper lines ("Keeper/...", also several moments joined) go by the slider of the
//! keeper voice, the interface sounds by the slider of the effects.
BOOST_AUTO_TEST_CASE(test_relative_families)
{
    BOOST_CHECK(SoundVolumes::getRelativeGroup("Keeper/HeartCritical") == SoundVolumes::Group::keeperLines);
    BOOST_CHECK(SoundVolumes::getRelativeGroup("Keeper/PrisonerStarved|Keeper/PrisonerSkeleton")
        == SoundVolumes::Group::keeperLines);
    BOOST_CHECK(SoundVolumes::getRelativeGroup("Interface/Click") == SoundVolumes::Group::effects);
    BOOST_CHECK(SoundVolumes::getRelativeGroup("Interface/PickSelector") == SoundVolumes::Group::effects);
}

//! Checks the slider values: 0 to 100, a value outside is limited and a value that is no number is full volume.
BOOST_AUTO_TEST_CASE(test_clamp_percent)
{
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(0.0f), 0.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(55.0f), 55.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(100.0f), 100.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(-5.0f), 0.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(250.0f), 100.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::clampPercent(std::numeric_limits<float>::quiet_NaN()), 100.0f);
}

//! Checks that every group keeps its own volume: full until it is set, a change of one group leaves the others alone,
//! and 0 silences the group (factor 0).
BOOST_AUTO_TEST_CASE(test_groups_are_independent)
{
    BOOST_CHECK_EQUAL(SoundVolumes::getPercent(SoundVolumes::Group::music), 100.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::getFactor(SoundVolumes::Group::effects), 1.0f);

    SoundVolumes::setPercent(SoundVolumes::Group::roomSounds, 0.0f);
    SoundVolumes::setPercent(SoundVolumes::Group::music, 50.0f);
    SoundVolumes::setPercent(SoundVolumes::Group::keeperLines, 120.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::getFactor(SoundVolumes::Group::roomSounds), 0.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::getFactor(SoundVolumes::Group::music), 0.5f);
    BOOST_CHECK_EQUAL(SoundVolumes::getPercent(SoundVolumes::Group::keeperLines), 100.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::getFactor(SoundVolumes::Group::effects), 1.0f);

    SoundVolumes::setPercent(SoundVolumes::Group::roomSounds, 100.0f);
    SoundVolumes::setPercent(SoundVolumes::Group::music, 100.0f);
    BOOST_CHECK_EQUAL(SoundVolumes::getFactor(SoundVolumes::Group::roomSounds), 1.0f);
}
