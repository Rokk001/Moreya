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

#include "game/BossRules.h"

#include <algorithm>
#include <cmath>

namespace BossRules
{
namespace
{
//! \brief The number pi, for the angle of the cone
const double PI = 3.14159265358979323846;
//! \brief Squared length below which a direction counts as none
const double NO_DIRECTION_SQUARED = 1e-12;
}

//! \brief Accepts the two words of the BossRoom line.
bool parseRoomVariant(const std::string& text, RoomVariant& variant)
{
    if(text == "hidden")
    {
        variant = RoomVariant::hidden;
        return true;
    }
    if(text == "shared")
    {
        variant = RoomVariant::shared;
        return true;
    }
    return false;
}

//! \brief The word parseRoomVariant reads.
const char* roomVariantName(RoomVariant variant)
{
    return (variant == RoomVariant::shared) ? "shared" : "hidden";
}

//! \brief Compares the tile with the lower and upper corner of each axis.
bool containsTile(const Room& room, int32_t x, int32_t y)
{
    return (x >= std::min(room.mX1, room.mX2)) && (x <= std::max(room.mX1, room.mX2)) &&
        (y >= std::min(room.mY1, room.mY2)) && (y <= std::max(room.mY1, room.mY2));
}

//! \brief The middle of the lower and upper corner of each axis.
void centralTile(const Room& room, int32_t& x, int32_t& y)
{
    x = (std::min(room.mX1, room.mX2) + std::max(room.mX1, room.mX2)) / 2;
    y = (std::min(room.mY1, room.mY2) + std::max(room.mY1, room.mY2)) / 2;
}

//! \brief Only a bound creature standing in its room is held in it.
bool mayEnterTile(bool bound, bool standsInRoom, bool tileInRoom)
{
    if(!bound || !standsInRoom)
        return true;

    return tileInRoom;
}

//! \brief Seconds times turns per second.
double turnsForSeconds(double seconds, double turnsPerSecond)
{
    return std::max(0.0, seconds * turnsPerSecond);
}

//! \brief A cost up to the mana of the keeper is paid.
bool keeperCanPay(double keeperMana, double cost)
{
    if(cost <= 0.0)
        return true;

    return keeperMana >= cost;
}

//! \brief Distance test first, then the angle between the forward direction and the direction to the point.
bool isInCone(double originX, double originY, double forwardX, double forwardY, double pointX, double pointY,
    double length, double widthDegrees)
{
    const double dx = pointX - originX;
    const double dy = pointY - originY;
    const double distanceSquared = dx * dx + dy * dy;
    if(distanceSquared > length * length)
        return false;

    if(distanceSquared <= NO_DIRECTION_SQUARED)
        return true;

    const double forwardSquared = forwardX * forwardX + forwardY * forwardY;
    if(forwardSquared <= NO_DIRECTION_SQUARED)
        return false;

    const double cosAngle = (dx * forwardX + dy * forwardY) / std::sqrt(distanceSquared * forwardSquared);
    const double halfWidth = widthDegrees * 0.5 * PI / 180.0;
    // A small tolerance keeps a point exactly on the edge of the cone inside it
    return cosAngle >= std::cos(halfWidth) - 1e-9;
}

//! \brief Squared distance against the squared radius.
bool isInRadius(double centreX, double centreY, double pointX, double pointY, double radius)
{
    const double dx = pointX - centreX;
    const double dy = pointY - centreY;
    return (dx * dx + dy * dy) <= (radius * radius);
}

//! \brief The share of a strike per second, divided by the turns of a second.
double burnDamagePerTurn(double strikeDamage, double shareOfStrike, double turnsPerSecond)
{
    if((turnsPerSecond <= 0.0) || (strikeDamage <= 0.0) || (shareOfStrike <= 0.0))
        return 0.0;

    return strikeDamage * shareOfStrike / turnsPerSecond;
}

//! \brief Adds the current points (at least 0) and the maximum points of every boss.
Health shownHealth(const std::vector<Health>& bosses)
{
    Health total;
    for(const Health& boss : bosses)
    {
        total.mHP += std::max(0.0, boss.mHP);
        total.mMaxHP += std::max(0.0, boss.mMaxHP);
    }
    return total;
}

//! \brief Current points by maximum points, limited to 0 .. 1.
double healthFraction(const Health& health)
{
    if(health.mMaxHP <= 0.0)
        return 0.0;

    return std::max(0.0, std::min(1.0, health.mHP / health.mMaxHP));
}

//! \brief A seen boss that no longer lives takes the heart with it.
bool heartFalls(bool bossSeen, uint32_t livingBosses)
{
    return bossSeen && (livingBosses == 0);
}

//! \brief The heart counts as one more member of the pool.
Health sharedHealth(const Health& heart, const std::vector<Health>& bosses)
{
    std::vector<Health> members = bosses;
    members.push_back(heart);
    return shownHealth(members);
}

//! \brief The pool cannot lose more than it holds.
double sharedDamageDone(const Health& pool, double damage)
{
    return std::max(0.0, std::min(std::max(0.0, pool.mHP), damage));
}

//! \brief The points left after the damage, by the maximum of the pool.
double sharedFractionAfterDamage(const Health& pool, double damage)
{
    const Health after(std::max(0.0, pool.mHP) - sharedDamageDone(pool, damage), pool.mMaxHP);
    return healthFraction(after);
}

//! \brief An empty pool, or a seen boss that no longer lives, takes the heart with it.
bool sharedHeartFalls(bool bossSeen, uint32_t livingBosses, const Health& pool)
{
    if(!bossSeen)
        return false;

    return (livingBosses == 0) || (pool.mHP <= 0.0);
}

//! \brief Every condition must hold.
bool mayTurnCreature(bool enemy, bool alive, bool onMap, bool imprisoned, bool champion, bool boss,
    bool turnedAlready)
{
    return enemy && alive && onMap && !imprisoned && !champion && !boss && !turnedAlready;
}

//! \brief A fearless creature and one that already runs away are left alone, as the Fear Trap does.
bool mayScareCreature(bool enemy, bool alive, bool onMap, bool fearless, bool fleeingAlready)
{
    return enemy && alive && onMap && !fearless && !fleeingAlready;
}

//! \brief The melee strike and the free weapon shots stay; the rest is blocked.
bool silencedMayUse(const std::string& skillName, bool treeSkill, double manaCost)
{
    if(treeSkill || (manaCost > 0.0))
        return false;

    return (skillName == "Melee") || (skillName == "MissileLaunch");
}

//! \brief Only a creature that is no boss gains experience.
bool gainsExperience(bool boss)
{
    return !boss;
}

//! \brief A boss keeps its level; the others rise up to the highest level.
uint32_t levelAfterRaise(bool boss, uint32_t level, uint32_t raise, uint32_t maxLevel)
{
    if(boss || (level >= maxLevel))
        return level;

    return level + std::min(raise, maxLevel - level);
}
}
