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

#ifndef TRAPTARGETRULES_H
#define TRAPTARGETRULES_H

//! \brief Which creatures on the tiles of a trap it aims at, decided from the seat of the trap itself. A trap of a
//! keeper and a trap that belongs to no keeper (the neutral seat, which has no player, e.g. the old traps of a campaign
//! level) follow the same rule: every living, attackable creature of a seat that is not allied with the trap's seat is
//! an enemy. The functions have no dependency on the game map, so that the Boost test 00-CampaignLevelRules can test
//! them.
namespace TrapTargetRules
{
    //! \brief True if the trap aims at the creature: it has a seat that is not allied with the trap's seat, it is alive
    //! and it can be attacked on its tile.
    inline bool isEnemyTarget(bool hasSeat, bool alliedWithTrap, bool alive, bool attackable)
    {
        return hasSeat && !alliedWithTrap && alive && attackable;
    }

    //! \brief True if the creature is a living creature of a seat allied with the trap's seat (spared by traps that
    //! hit an area).
    inline bool isAlliedCreature(bool hasSeat, bool alliedWithTrap, bool alive)
    {
        return hasSeat && alliedWithTrap && alive;
    }

    //! \brief True if the door is an old locked door that belongs to no keeper (the neutral seat, e.g. the old doors of a
    //! campaign level): it holds back every creature of another seat, workers too, like a barricade, and it cannot be
    //! claimed while it stands; the keeper's creatures have to break it. A keeper's own door keeps the usual rules.
    inline bool isOldDoorBarrier(bool doorOfNoKeeper, bool locked)
    {
        return doorOfNoKeeper && locked;
    }

    //! \brief True if a creature may walk through the locked door: never through an old door of no keeper while it
    //! stands (isOldDoorBarrier), otherwise as the door rules say for a creature of another seat (not while it fights
    //! or flees) and never for the creatures of the door's own side.
    inline bool mayPassLockedDoor(bool doorOfNoKeeper, bool alliedWithDoor, bool fightingOrFleeing)
    {
        if(isOldDoorBarrier(doorOfNoKeeper, true))
            return false;
        return !alliedWithDoor && !fightingOrFleeing;
    }
}

#endif // TRAPTARGETRULES_H
