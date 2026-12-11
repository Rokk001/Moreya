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

#define BOOST_TEST_MODULE TrapTargetRules
#include "BoostTestTargetConfig.h"

#include "traps/TrapTargetRules.h"

//! \brief Checks that a locked old door of no keeper holds back every creature of another seat (fighting or not, so
//! workers too) and cannot be claimed while it stands, that an open old door does not, and that a keeper's own locked
//! door keeps its rules: enemies that do not fight may pass, its own side and fighting enemies may not.
BOOST_AUTO_TEST_CASE(old_door_of_no_keeper_holds_back_until_broken)
{
    // Old locked door of the neutral seat: a barrier for everyone of another seat
    BOOST_CHECK(TrapTargetRules::isOldDoorBarrier(true, true));
    BOOST_CHECK(!TrapTargetRules::mayPassLockedDoor(true, false, false));
    BOOST_CHECK(!TrapTargetRules::mayPassLockedDoor(true, false, true));
    BOOST_CHECK(!TrapTargetRules::mayPassLockedDoor(true, true, false));
    // An old door that is open is no barrier (and can be claimed)
    BOOST_CHECK(!TrapTargetRules::isOldDoorBarrier(true, false));
    // A keeper's own locked door: the usual rules
    BOOST_CHECK(!TrapTargetRules::isOldDoorBarrier(false, true));
    BOOST_CHECK(TrapTargetRules::mayPassLockedDoor(false, false, false));
    BOOST_CHECK(!TrapTargetRules::mayPassLockedDoor(false, false, true));
    BOOST_CHECK(!TrapTargetRules::mayPassLockedDoor(false, true, false));
}
