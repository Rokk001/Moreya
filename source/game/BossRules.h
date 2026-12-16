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

#ifndef BOSSRULES_H
#define BOSSRULES_H

#include <cstdint>
#include <string>
#include <vector>

//! \brief The rules of a boss of a keeper (a creature type with "Boss 1" in creatures.cfg) and of the boss room that a
//! level marks for the seat (the BossRoom line of the level script). Variant A (hidden, wing 2): the dungeon heart of
//! the seat stands in the boss room and is not shown; the bosses stand in its place, their health is shown in place of
//! the heart's and the heart falls (the level is lost) when the last boss of the seat has fallen. Variant shared (wing
//! 3): the heart stands visible in the boss room beside the bosses and can be attacked; heart and bosses share one
//! pool of health (the heart's own health plus the health of the bosses), damage to the heart or to a boss lowers that
//! pool, heart and bosses always hold the same share of their own maximum, and at zero the heart falls (the level is
//! lost). A boss never leaves the boss room, neither in its automatic fight nor while the keeper possesses it. Its
//! abilities cost the mana of the keeper. Several bosses of one seat are counted together, so later wings can add more
//! variants (two bosses). The engine side (Creature, RoomDungeonTemple, the boss skills, ODServer) collects the facts
//! of the game and applies the results. This file only depends on the standard library so that the Boost test
//! 00-BossRules can check the rules on their own.
namespace BossRules
{
    //! \brief How the boss room of a seat treats the dungeon heart that stands in it (last word of the BossRoom line).
    enum class RoomVariant
    {
        //! Variant A (wing 2): the heart is hidden and the bosses stand in its place
        hidden,
        //! Wing 3: the heart stands visible beside the bosses and shares one pool of health with them
        shared
    };

    //! \brief Reads the word of a boss room variant (hidden or shared). False for any other word.
    bool parseRoomVariant(const std::string& text, RoomVariant& variant);

    //! \brief The word of the variant as the BossRoom line writes it (hidden or shared).
    const char* roomVariantName(RoomVariant variant);

    //! \brief A rectangle of tiles; the corners may be given in any order, both are part of the room.
    struct Room
    {
        //! \brief Creates the room of the single tile 0, 0.
        Room() :
            mX1(0),
            mY1(0),
            mX2(0),
            mY2(0)
        {}

        //! \brief Creates the room between the two corner tiles.
        Room(int32_t x1, int32_t y1, int32_t x2, int32_t y2) :
            mX1(x1),
            mY1(y1),
            mX2(x2),
            mY2(y2)
        {}

        int32_t mX1;
        int32_t mY1;
        int32_t mX2;
        int32_t mY2;
    };

    //! \brief True if the tile lies in the room (its border tiles included).
    bool containsTile(const Room& room, int32_t x, int32_t y);

    //! \brief The central tile of the room (rounded down to the lower corner for an even side).
    void centralTile(const Room& room, int32_t& x, int32_t& y);

    //! \brief True if a creature may step on the tile. A creature bound to a room that stands in it may only step on
    //! tiles of the room; one that stands outside (it was placed there) may walk anywhere, so it can come back in.
    //! \param bound True if the creature is a boss whose seat has a boss room.
    //! \param standsInRoom True if the tile the creature stands on lies in the room.
    //! \param tileInRoom True if the tile to step on lies in the room.
    bool mayEnterTile(bool bound, bool standsInRoom, bool tileInRoom);

    //! \brief The turns of a span given in seconds (a fraction of a turn is kept, as the effects count it; never
    //! below 0).
    //! \param seconds The span in seconds.
    //! \param turnsPerSecond The turns of the game per second.
    double turnsForSeconds(double seconds, double turnsPerSecond);

    //! \brief True if the keeper mana pays the ability: its cost is not higher than the mana the keeper has. A free
    //! ability (cost 0 or less) is always paid.
    bool keeperCanPay(double keeperMana, double cost);

    //! \brief True if the point lies in the cone of the ability: at most length tiles from the origin and at most half
    //! of widthDegrees away from the forward direction. A point on the origin is in the cone; a forward direction of
    //! length 0 holds only that point.
    bool isInCone(double originX, double originY, double forwardX, double forwardY, double pointX, double pointY,
        double length, double widthDegrees);

    //! \brief True if the point lies at most radius tiles from the centre.
    bool isInRadius(double centreX, double centreY, double pointX, double pointY, double radius);

    //! \brief The burn damage per turn of the fire of a boss: the share (0.5 for half) of its strike damage per second,
    //! spread over the turns of a second.
    //! \param strikeDamage The damage of one strike of the boss.
    //! \param shareOfStrike The share of the strike damage burnt per second.
    //! \param turnsPerSecond The turns of the game per second.
    double burnDamagePerTurn(double strikeDamage, double shareOfStrike, double turnsPerSecond);

    //! \brief The health of one boss: its current and its maximum hit points.
    struct Health
    {
        //! \brief Creates a boss health of no points.
        Health() :
            mHP(0.0),
            mMaxHP(0.0)
        {}

        //! \brief Creates a boss health with these points.
        Health(double hp, double maxHP) :
            mHP(hp),
            mMaxHP(maxHP)
        {}

        double mHP;
        double mMaxHP;
    };

    //! \brief The health shown in place of the heart's: the sum of the points of the bosses of the seat (a fallen boss
    //! counts with 0 current points and its full maximum, negative points count as 0).
    Health shownHealth(const std::vector<Health>& bosses);

    //! \brief The share (0 to 1) of the shown health: 0 when no maximum is known.
    double healthFraction(const Health& health);

    //! \brief True if the hidden heart of the seat falls now: once a boss of the seat was seen in the level, the heart
    //! falls when none of them lives any more. A level without a boss keeps its heart.
    //! \param bossSeen True if a boss of the seat stood on the map since the level started.
    //! \param livingBosses The bosses of the seat that are alive now.
    bool heartFalls(bool bossSeen, uint32_t livingBosses);

    //! \brief The pool shown for a heart that shares its health with the bosses of its seat (variant shared): the
    //! heart's own points plus the points of every boss (negative points count as 0).
    Health sharedHealth(const Health& heart, const std::vector<Health>& bosses);

    //! \brief The damage the shared pool takes from a hit on the heart or on a boss: the whole damage, at most what the
    //! pool still holds (nothing for a negative damage).
    double sharedDamageDone(const Health& pool, double damage);

    //! \brief The share (0 to 1) every member of the shared pool (the heart and each boss) holds of its own maximum
    //! after the pool took the damage; 0 when the pool has no maximum.
    double sharedFractionAfterDamage(const Health& pool, double damage);

    //! \brief True if a heart that shares its health with its bosses falls now: once a boss of the seat was seen, at
    //! zero points of the pool or when no boss of the seat lives any more.
    //! \param bossSeen True if a boss of the seat stood on the map since the level started.
    //! \param livingBosses The bosses of the seat that are alive now.
    //! \param pool The shared pool now.
    bool sharedHeartFalls(bool bossSeen, uint32_t livingBosses, const Health& pool);

    //! \brief True if a boss ability may turn the creature for a while to fight its own side (Erbstreit, as a short
    //! Defector effect): only a living enemy creature on the map that is not imprisoned, no champion, no boss and not
    //! turned already.
    bool mayTurnCreature(bool enemy, bool alive, bool onMap, bool imprisoned, bool champion, bool boss,
        bool turnedAlready);

    //! \brief True if a boss ability may scare the creature into flight (Letzter Wille, as the Fear Trap effect): a
    //! living enemy creature on the map that is not fearless and does not flee already.
    bool mayScareCreature(bool enemy, bool alive, bool onMap, bool fearless, bool fleeingAlready);

    //! \brief True if a creature silenced by the endless monologue may still use the skill: only its plain attacks,
    //! the melee strike and a free shot of a weapon (a MissileLaunch line that costs no mana and is no skill of the
    //! skill tree). Spells, heals and every special attack are blocked.
    //! \param skillName The name of the skill line (Melee, MissileLaunch, ...).
    //! \param treeSkill True if the skill was made from the skill tree.
    //! \param manaCost The mana the skill costs the creature now.
    bool silencedMayUse(const std::string& skillName, bool treeSkill, double manaCost);

    //! \brief True if a creature gains experience: a boss keeps the level the level file gives it (owner decision
    //! 2026-12-12: the boss of wing 2 stays at level 10; the boss of wing 3 stays at level 15 the same way), every other
    //! creature gains experience.
    //! \param boss True for a boss (Boss 1 in creatures.cfg).
    bool gainsExperience(bool boss);

    //! \brief The level after a raise by some levels (a level-up gift, a soul crystal): a boss keeps its level, every
    //! other creature rises by the levels, at most to the highest level.
    //! \param boss True for a boss (Boss 1 in creatures.cfg).
    //! \param level The level now.
    //! \param raise The levels to add.
    //! \param maxLevel The highest level.
    uint32_t levelAfterRaise(bool boss, uint32_t level, uint32_t raise, uint32_t maxLevel);
}

#endif // BOSSRULES_H
