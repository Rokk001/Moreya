/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "sound/SoundVolumes.h"

#include "sound/KeeperLines.h"

namespace
{
//! \brief The volume of every group in percent, in the order of SoundVolumes::Group
float sPercents[SoundVolumes::NB_GROUPS] = {
    SoundVolumes::MAX_PERCENT, SoundVolumes::MAX_PERCENT, SoundVolumes::MAX_PERCENT, SoundVolumes::MAX_PERCENT};

//! \brief The index of the group in sPercents
unsigned int indexOf(SoundVolumes::Group group)
{
    return static_cast<unsigned int>(group);
}
}

//! \brief Room sounds are the spatial families below "Rooms/", every other spatial family is an effect.
SoundVolumes::Group SoundVolumes::getSpatialGroup(const std::string& family)
{
    if(family.compare(0, ROOM_SOUNDS_PREFIX.size(), ROOM_SOUNDS_PREFIX) == 0)
        return Group::roomSounds;

    return Group::effects;
}

//! \brief Keeper lines are the relative families below "Keeper/", every other relative family is an effect.
SoundVolumes::Group SoundVolumes::getRelativeGroup(const std::string& family)
{
    if(KeeperLines::isKeeperLine(family))
        return Group::keeperLines;

    return Group::effects;
}

//! \brief Limits the value to 0 to MAX_PERCENT; NaN (it compares false with everything) gives MAX_PERCENT.
float SoundVolumes::clampPercent(float percent)
{
    if(percent != percent)
        return MAX_PERCENT;
    if(percent < 0.0f)
        return 0.0f;
    if(percent > MAX_PERCENT)
        return MAX_PERCENT;

    return percent;
}

//! \brief Stores the limited volume of the group.
void SoundVolumes::setPercent(Group group, float percent)
{
    sPercents[indexOf(group)] = clampPercent(percent);
}

//! \brief The stored volume of the group.
float SoundVolumes::getPercent(Group group)
{
    return sPercents[indexOf(group)];
}

//! \brief The stored volume of the group as a factor of 0 to 1.
float SoundVolumes::getFactor(Group group)
{
    return getPercent(group) / MAX_PERCENT;
}
