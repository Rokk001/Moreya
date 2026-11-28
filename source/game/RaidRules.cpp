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

#include "game/RaidRules.h"

#include <algorithm>
#include <cmath>

namespace RaidRules
{
//! \brief Resets the schedule: no group came, the gate is closed and the first group waits countdownSeconds, or waits
//! for the keeper without a countdown.
void start(Schedule& schedule, uint32_t groupCount, double countdownSeconds, bool openByKeeper)
{
    schedule.mNextGroup = 0;
    schedule.mGroupCount = groupCount;
    schedule.mGateOpen = false;
    schedule.mOpenByKeeper = openByKeeper;
    if((groupCount == 0) || openByKeeper)
        schedule.mSecondsToNext = -1.0;
    else
        schedule.mSecondsToNext = std::max(0.0, countdownSeconds);
}

//! \brief Counts the countdown down; at its end the gate opens and the next group comes, then the interval starts for
//! the group after it. Without a countdown the next group waits for the keeper instead.
bool advance(Schedule& schedule, double seconds, double intervalSeconds)
{
    if((schedule.mNextGroup >= schedule.mGroupCount) || (schedule.mSecondsToNext < 0.0))
        return false;

    schedule.mSecondsToNext -= seconds;
    if(schedule.mSecondsToNext > 0.0)
        return false;

    schedule.mGateOpen = true;
    ++schedule.mNextGroup;
    if((schedule.mNextGroup < schedule.mGroupCount) && !schedule.mOpenByKeeper)
        schedule.mSecondsToNext = std::max(0.0, intervalSeconds);
    else
        schedule.mSecondsToNext = -1.0;

    return true;
}

//! \brief Ends the countdown of the first group at once while the gate is still closed; without a countdown lets the
//! waiting group come at once.
bool openEarly(Schedule& schedule)
{
    if(schedule.mGateOpen || (schedule.mNextGroup >= schedule.mGroupCount))
        return false;

    if(!schedule.mOpenByKeeper && (schedule.mNextGroup != 0))
        return false;

    schedule.mSecondsToNext = 0.0;
    return true;
}

//! \brief No countdown, the gate open, no group on its way and a group left that did not come yet.
bool shouldCloseAgain(const Schedule& schedule)
{
    return schedule.mOpenByKeeper && schedule.mGateOpen && (schedule.mNextGroup < schedule.mGroupCount) &&
        (schedule.mSecondsToNext < 0.0);
}

//! \brief Closes the gate.
void closeAgain(Schedule& schedule)
{
    schedule.mGateOpen = false;
}

//! \brief No countdown, the gate closed and a group left that did not come yet.
bool waitsForKeeper(const Schedule& schedule)
{
    return schedule.mOpenByKeeper && !schedule.mGateOpen && (schedule.mNextGroup < schedule.mGroupCount) &&
        (schedule.mSecondsToNext < 0.0);
}

//! \brief Sets the countdown of the waiting group, at least 0 seconds.
void setSecondsToNext(Schedule& schedule, double seconds)
{
    if(schedule.mNextGroup >= schedule.mGroupCount)
        return;

    schedule.mSecondsToNext = std::max(0.0, seconds);
}

//! \brief Rounds the seconds of the waiting group up; -1 without a waiting group.
int32_t displaySeconds(const Schedule& schedule)
{
    if((schedule.mNextGroup >= schedule.mGroupCount) || (schedule.mSecondsToNext < 0.0))
        return -1;

    return static_cast<int32_t>(std::ceil(schedule.mSecondsToNext));
}

//! \brief True when the index of the next group is past the last group.
bool allArrived(const Schedule& schedule)
{
    return schedule.mNextGroup >= schedule.mGroupCount;
}

//! \brief The countdown is above warningSeconds now and at or below it after the seconds.
bool warningDue(const Schedule& schedule, double seconds, double warningSeconds)
{
    if(schedule.mOpenByKeeper || allArrived(schedule) || (schedule.mSecondsToNext < 0.0))
        return false;

    return (schedule.mSecondsToNext > warningSeconds) && (schedule.mSecondsToNext - seconds <= warningSeconds);
}

//! \brief fallen / others, 0 without other members.
double fallenShare(uint32_t others, uint32_t fallen)
{
    if(others == 0)
        return 0.0;

    return static_cast<double>(std::min(fallen, others)) / static_cast<double>(others);
}

//! \brief A leader alone never flees; otherwise he flees once the fallen share reached the share of the config.
bool leaderShouldFlee(uint32_t others, uint32_t fallen, double escapeShare)
{
    if(others == 0)
        return false;

    return fallenShare(others, fallen) >= escapeShare;
}

//! \brief Every group came, someone came, nobody stands and no leader got away.
bool isRaidDefeated(bool allGroupsArrived, uint32_t spawned, uint32_t standing, bool leaderEscaped)
{
    return allGroupsArrived && (spawned > 0) && (standing == 0) && !leaderEscaped;
}

//! \brief Looks the class up in the list of the large classes (exact spelling).
bool isLargeMember(const std::string& className, const std::vector<std::string>& largeClasses)
{
    return std::find(largeClasses.begin(), largeClasses.end(), className) != largeClasses.end();
}

//! \brief Tiles of the member's size times the gold of one treasury tile, not below 0.
double carryCapacity(bool large, double goldPerTile, double smallTiles, double largeTiles)
{
    const double tiles = large ? largeTiles : smallTiles;
    return std::max(0.0, tiles * goldPerTile);
}

//! \brief min(stored, capacity - carried), not below 0.
double plunderAmount(double stored, double carried, double capacity)
{
    return std::max(0.0, std::min(stored, capacity - carried));
}
}
