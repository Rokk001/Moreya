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

#define BOOST_TEST_MODULE BossRules
#include "BoostTestTargetConfig.h"

#include "game/BossRules.h"

#include <string>
#include <vector>

namespace
{
//! \brief The turns of the game per second (ODApplication::turnsPerSecond)
const double TURNS_PER_SECOND = 1.4;
//! \brief The boss room of wing 2 level 3: 5 x 5 tiles, given with its corners in the wrong order on purpose
const BossRules::Room BOSS_ROOM(30, 50, 26, 46);
}

//! \brief Checks that the boss room holds its 25 tiles, border included, and nothing around it, whatever the order of
//! its corners, and that its central tile is the middle one.
BOOST_AUTO_TEST_CASE(boss_room_holds_its_tiles_and_has_a_central_tile)
{
    uint32_t inside = 0;
    for(int32_t x = 20; x <= 36; ++x)
    {
        for(int32_t y = 40; y <= 56; ++y)
        {
            if(BossRules::containsTile(BOSS_ROOM, x, y))
                ++inside;
        }
    }
    BOOST_CHECK_EQUAL(inside, 25u);
    BOOST_CHECK(BossRules::containsTile(BOSS_ROOM, 26, 46));
    BOOST_CHECK(BossRules::containsTile(BOSS_ROOM, 30, 50));
    BOOST_CHECK(!BossRules::containsTile(BOSS_ROOM, 25, 48));
    BOOST_CHECK(!BossRules::containsTile(BOSS_ROOM, 28, 51));

    int32_t x = 0;
    int32_t y = 0;
    BossRules::centralTile(BOSS_ROOM, x, y);
    BOOST_CHECK_EQUAL(x, 28);
    BOOST_CHECK_EQUAL(y, 48);
}

//! \brief Checks the confinement: a boss standing in its room may only step on tiles of the room (in its automatic
//! fight and when possessed alike, both go through the same rule); a boss placed outside may walk back in; a creature
//! that is no bound boss walks anywhere.
BOOST_AUTO_TEST_CASE(boss_never_leaves_its_room)
{
    BOOST_CHECK(BossRules::mayEnterTile(true, true, true));
    BOOST_CHECK(!BossRules::mayEnterTile(true, true, false));
    BOOST_CHECK(BossRules::mayEnterTile(true, false, false));
    BOOST_CHECK(BossRules::mayEnterTile(true, false, true));
    BOOST_CHECK(BossRules::mayEnterTile(false, true, false));
    BOOST_CHECK(BossRules::mayEnterTile(false, false, false));

    // A walk east from the middle of the room ends at its border
    int32_t lastX = 28;
    for(int32_t x = 29; x <= 40; ++x)
    {
        const bool standsInRoom = BossRules::containsTile(BOSS_ROOM, lastX, 48);
        if(!BossRules::mayEnterTile(true, standsInRoom, BossRules::containsTile(BOSS_ROOM, x, 48)))
            break;
        lastX = x;
    }
    BOOST_CHECK_EQUAL(lastX, 30);
}

//! \brief Checks the cooldowns of the abilities in turns (20 s, 25 s, 30 s at 1.4 turns per second: 28, 35 and 42
//! turns, the values of the skill lines) and the effect spans (8 s, 6 s, 5 s).
BOOST_AUTO_TEST_CASE(ability_cooldowns_and_spans_in_turns)
{
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(20.0, TURNS_PER_SECOND), 28.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(25.0, TURNS_PER_SECOND), 35.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(30.0, TURNS_PER_SECOND), 42.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(8.0, TURNS_PER_SECOND), 11.2, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(6.0, TURNS_PER_SECOND), 8.4, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(5.0, TURNS_PER_SECOND), 7.0, 1e-9);
    BOOST_CHECK_EQUAL(BossRules::turnsForSeconds(-1.0, TURNS_PER_SECOND), 0.0);
}

//! \brief Checks the mana gate: an ability is used only while the keeper has at least its mana (3000, 6600, 6750);
//! the strike (0 mana) is always paid.
BOOST_AUTO_TEST_CASE(keeper_mana_pays_the_abilities)
{
    BOOST_CHECK(BossRules::keeperCanPay(0.0, 0.0));
    BOOST_CHECK(!BossRules::keeperCanPay(2999.0, 3000.0));
    BOOST_CHECK(BossRules::keeperCanPay(3000.0, 3000.0));
    BOOST_CHECK(!BossRules::keeperCanPay(6599.5, 6600.0));
    BOOST_CHECK(BossRules::keeperCanPay(6600.0, 6600.0));
    BOOST_CHECK(!BossRules::keeperCanPay(6749.0, 6750.0));
    BOOST_CHECK(BossRules::keeperCanPay(10000.0, 6750.0));
}

//! \brief Checks the fire cone of 4 tiles length and 90 degrees width pointing east: points in front within 45 degrees
//! of the direction and at most 4 tiles away burn, points behind, to the side or further away do not.
BOOST_AUTO_TEST_CASE(fire_cone_is_four_tiles_long_and_ninety_degrees_wide)
{
    const double length = 4.0;
    const double width = 90.0;
    BOOST_CHECK(BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 14.0, 10.0, length, width));
    BOOST_CHECK(BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 12.0, 12.0, length, width));
    BOOST_CHECK(BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 12.0, 8.0, length, width));
    BOOST_CHECK(BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 10.0, 10.0, length, width));
    BOOST_CHECK(!BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 14.1, 10.0, length, width));
    BOOST_CHECK(!BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 11.0, 12.0, length, width));
    BOOST_CHECK(!BossRules::isInCone(10.0, 10.0, 1.0, 0.0, 7.0, 10.0, length, width));
    BOOST_CHECK(!BossRules::isInCone(10.0, 10.0, 0.0, 0.0, 12.0, 10.0, length, width));
}

//! \brief Checks the radius of the monologue (4 tiles) and the burn: half of a strike of 100 per second is 50 per
//! second, 50 / 1.4 per turn.
BOOST_AUTO_TEST_CASE(monologue_radius_and_burn_damage)
{
    BOOST_CHECK(BossRules::isInRadius(0.0, 0.0, 4.0, 0.0, 4.0));
    BOOST_CHECK(BossRules::isInRadius(0.0, 0.0, 2.0, 3.0, 4.0));
    BOOST_CHECK(!BossRules::isInRadius(0.0, 0.0, 3.0, 3.0, 4.0));

    BOOST_CHECK_CLOSE(BossRules::burnDamagePerTurn(100.0, 0.5, TURNS_PER_SECOND), 50.0 / 1.4, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::burnDamagePerTurn(100.0, 0.5, TURNS_PER_SECOND) * TURNS_PER_SECOND * 5.0, 250.0, 1e-9);
    BOOST_CHECK_EQUAL(BossRules::burnDamagePerTurn(0.0, 0.5, TURNS_PER_SECOND), 0.0);
    BOOST_CHECK_EQUAL(BossRules::burnDamagePerTurn(100.0, 0.5, 0.0), 0.0);
}

//! \brief Checks the health shown in place of the heart: the points of the boss, the sum for two bosses, 0 for a fallen
//! boss, and the share the health ring shows.
BOOST_AUTO_TEST_CASE(boss_health_replaces_the_heart_health)
{
    std::vector<BossRules::Health> bosses;
    bosses.push_back(BossRules::Health(1500.0, 2000.0));
    BossRules::Health shown = BossRules::shownHealth(bosses);
    BOOST_CHECK_EQUAL(shown.mHP, 1500.0);
    BOOST_CHECK_EQUAL(shown.mMaxHP, 2000.0);
    BOOST_CHECK_CLOSE(BossRules::healthFraction(shown), 0.75, 1e-9);

    bosses.push_back(BossRules::Health(-5.0, 2000.0));
    shown = BossRules::shownHealth(bosses);
    BOOST_CHECK_EQUAL(shown.mHP, 1500.0);
    BOOST_CHECK_EQUAL(shown.mMaxHP, 4000.0);
    BOOST_CHECK_CLOSE(BossRules::healthFraction(shown), 0.375, 1e-9);

    BOOST_CHECK_EQUAL(BossRules::healthFraction(BossRules::Health(10.0, 0.0)), 0.0);
    BOOST_CHECK_EQUAL(BossRules::healthFraction(BossRules::Health(30.0, 20.0)), 1.0);
}

//! \brief Checks that the level is lost when the boss falls: the hidden heart falls once a boss was seen and none lives
//! any more, never before a boss was seen and never while one lives.
BOOST_AUTO_TEST_CASE(level_is_lost_when_the_last_boss_falls)
{
    BOOST_CHECK(BossRules::heartFalls(true, 0));
    BOOST_CHECK(!BossRules::heartFalls(true, 1));
    BOOST_CHECK(!BossRules::heartFalls(true, 2));
    BOOST_CHECK(!BossRules::heartFalls(false, 0));
}

//! \brief Checks the endless monologue: a silenced creature keeps its melee strike and free weapon shots, but loses
//! spell shots that cost mana, the skills of the skill tree and every other skill line (heals, special attacks).
BOOST_AUTO_TEST_CASE(silenced_creature_keeps_only_plain_attacks)
{
    BOOST_CHECK(BossRules::silencedMayUse("Melee", false, 0.0));
    BOOST_CHECK(BossRules::silencedMayUse("MissileLaunch", false, 0.0));
    BOOST_CHECK(!BossRules::silencedMayUse("MissileLaunch", false, 12.0));
    BOOST_CHECK(!BossRules::silencedMayUse("Melee", true, 0.0));
    BOOST_CHECK(!BossRules::silencedMayUse("HealAlly", false, 0.0));
    BOOST_CHECK(!BossRules::silencedMayUse("Weak", false, 0.0));
    BOOST_CHECK(!BossRules::silencedMayUse("Explosion", false, 0.0));
}

//! \brief Checks that the boss stays at level 10: a boss gains no experience and keeps its level when a level-up gift
//! or a soul crystal would raise it, while every other creature gains experience and rises up to level 30.
BOOST_AUTO_TEST_CASE(boss_stays_at_level_ten)
{
    const uint32_t maxLevel = 30;
    BOOST_CHECK(!BossRules::gainsExperience(true));
    BOOST_CHECK(BossRules::gainsExperience(false));

    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(true, 10, 1, maxLevel), 10u);
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(true, 10, 5, maxLevel), 10u);
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(false, 10, 1, maxLevel), 11u);
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(false, 28, 5, maxLevel), 30u);
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(false, 30, 1, maxLevel), 30u);
}

//! \brief Checks the two words of the boss room variant: hidden (variant A) and shared (wing 3), and that every other
//! word is refused.
BOOST_AUTO_TEST_CASE(boss_room_variant_words)
{
    BossRules::RoomVariant variant = BossRules::RoomVariant::shared;
    BOOST_CHECK(BossRules::parseRoomVariant("hidden", variant));
    BOOST_CHECK(variant == BossRules::RoomVariant::hidden);
    BOOST_CHECK(BossRules::parseRoomVariant("shared", variant));
    BOOST_CHECK(variant == BossRules::RoomVariant::shared);
    BOOST_CHECK(!BossRules::parseRoomVariant("visible", variant));
    BOOST_CHECK(variant == BossRules::RoomVariant::shared);
    BOOST_CHECK_EQUAL(std::string(BossRules::roomVariantName(BossRules::RoomVariant::hidden)), "hidden");
    BOOST_CHECK_EQUAL(std::string(BossRules::roomVariantName(BossRules::RoomVariant::shared)), "shared");
}

//! \brief Checks the shared life display of wing 3 (J1): it holds the heart's own health plus the boss's health; a hit
//! on the heart and a hit on the boss both lower it, heart and boss keep the same share of their own maximum, a hit
//! cannot take more than the pool holds, and at zero the heart falls (the level is lost).
BOOST_AUTO_TEST_CASE(shared_life_display_falls_with_damage_to_heart_and_boss)
{
    const double heartMax = 15100.0;
    const double bossMax = 1900.0;
    std::vector<BossRules::Health> bosses;
    bosses.push_back(BossRules::Health(bossMax, bossMax));
    BossRules::Health pool = BossRules::sharedHealth(BossRules::Health(heartMax, heartMax), bosses);
    BOOST_CHECK_EQUAL(pool.mHP, 17000.0);
    BOOST_CHECK_EQUAL(pool.mMaxHP, 17000.0);

    // A hit of 1700 on the heart: the display falls to 90 %, heart and boss hold 90 % each
    BOOST_CHECK_EQUAL(BossRules::sharedDamageDone(pool, 1700.0), 1700.0);
    double fraction = BossRules::sharedFractionAfterDamage(pool, 1700.0);
    BOOST_CHECK_CLOSE(fraction, 0.9, 1e-9);
    bosses[0].mHP = fraction * bossMax;
    pool = BossRules::sharedHealth(BossRules::Health(fraction * heartMax, heartMax), bosses);
    BOOST_CHECK_CLOSE(pool.mHP, 15300.0, 1e-9);
    BOOST_CHECK_CLOSE(bosses[0].mHP, 1710.0, 1e-9);

    // A hit of 850 on the boss lowers the same display to 85 %, the heart falls with it
    fraction = BossRules::sharedFractionAfterDamage(pool, 850.0);
    BOOST_CHECK_CLOSE(fraction, 0.85, 1e-9);
    bosses[0].mHP = fraction * bossMax;
    pool = BossRules::sharedHealth(BossRules::Health(fraction * heartMax, heartMax), bosses);
    BOOST_CHECK_CLOSE(pool.mHP, 14450.0, 1e-9);
    BOOST_CHECK(!BossRules::sharedHeartFalls(true, 1, pool));

    // A hit larger than the pool takes only what is left; at zero the heart falls and the level is lost
    BOOST_CHECK_CLOSE(BossRules::sharedDamageDone(pool, 99999.0), 14450.0, 1e-9);
    fraction = BossRules::sharedFractionAfterDamage(pool, 99999.0);
    BOOST_CHECK_EQUAL(fraction, 0.0);
    bosses[0].mHP = 0.0;
    pool = BossRules::sharedHealth(BossRules::Health(0.0, heartMax), bosses);
    BOOST_CHECK(BossRules::sharedHeartFalls(true, 1, pool));

    // No damage without a hit, and nothing for a negative damage
    BOOST_CHECK_EQUAL(BossRules::sharedDamageDone(BossRules::Health(100.0, 200.0), -5.0), 0.0);
    BOOST_CHECK_CLOSE(BossRules::sharedFractionAfterDamage(BossRules::Health(100.0, 200.0), 0.0), 0.5, 1e-9);
    BOOST_CHECK_EQUAL(BossRules::sharedFractionAfterDamage(BossRules::Health(0.0, 0.0), 10.0), 0.0);
}

//! \brief Checks when a heart that shares its health falls: with its last boss or at an empty pool, once a boss was
//! seen; never before a boss was seen and never while a boss lives and the pool holds points.
BOOST_AUTO_TEST_CASE(shared_heart_falls_with_its_boss_or_its_pool)
{
    const BossRules::Health full(17000.0, 17000.0);
    const BossRules::Health empty(0.0, 17000.0);
    BOOST_CHECK(!BossRules::sharedHeartFalls(true, 1, full));
    BOOST_CHECK(BossRules::sharedHeartFalls(true, 0, full));
    BOOST_CHECK(BossRules::sharedHeartFalls(true, 1, empty));
    BOOST_CHECK(!BossRules::sharedHeartFalls(false, 0, empty));
}

//! \brief Checks the four abilities of the Erblasser with the first estimates of the wing 3 plan (F3): the cooldowns of
//! Letzter Wille 25 s, Tote Hand 20 s and Erbstreit 35 s in turns, the keeper mana each one needs (5000, 6750, 8000;
//! Enterbt! is free), the reach of 4 and 3 tiles and the fear of 5 s, the slow of 8 s and the turn of 6 s in turns.
BOOST_AUTO_TEST_CASE(erblasser_abilities_cost_keeper_mana_and_have_their_reach)
{
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(25.0, TURNS_PER_SECOND), 35.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(20.0, TURNS_PER_SECOND), 28.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(35.0, TURNS_PER_SECOND), 49.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(5.0, TURNS_PER_SECOND), 7.0, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(8.0, TURNS_PER_SECOND), 11.2, 1e-9);
    BOOST_CHECK_CLOSE(BossRules::turnsForSeconds(6.0, TURNS_PER_SECOND), 8.4, 1e-9);

    BOOST_CHECK(BossRules::keeperCanPay(0.0, 0.0));
    BOOST_CHECK(!BossRules::keeperCanPay(4999.0, 5000.0));
    BOOST_CHECK(BossRules::keeperCanPay(5000.0, 5000.0));
    BOOST_CHECK(!BossRules::keeperCanPay(6749.0, 6750.0));
    BOOST_CHECK(BossRules::keeperCanPay(6750.0, 6750.0));
    BOOST_CHECK(!BossRules::keeperCanPay(7999.0, 8000.0));
    BOOST_CHECK(BossRules::keeperCanPay(8000.0, 8000.0));

    // Letzter Wille reaches 4 tiles, Tote Hand 3
    BOOST_CHECK(BossRules::isInRadius(10.0, 10.0, 14.0, 10.0, 4.0));
    BOOST_CHECK(!BossRules::isInRadius(10.0, 10.0, 14.0, 11.0, 4.0));
    BOOST_CHECK(BossRules::isInRadius(10.0, 10.0, 13.0, 10.0, 3.0));
    BOOST_CHECK(!BossRules::isInRadius(10.0, 10.0, 12.0, 13.0, 3.0));
}

//! \brief Checks whom Letzter Wille scares (as the Fear Trap: a living enemy on the map that is not fearless and does not
//! flee already) and whom Erbstreit turns (a living enemy on the map, not imprisoned, no champion, no boss, not turned
//! already).
BOOST_AUTO_TEST_CASE(erblasser_scares_and_turns_only_his_enemies)
{
    BOOST_CHECK(BossRules::mayScareCreature(true, true, true, false, false));
    BOOST_CHECK(!BossRules::mayScareCreature(false, true, true, false, false));
    BOOST_CHECK(!BossRules::mayScareCreature(true, false, true, false, false));
    BOOST_CHECK(!BossRules::mayScareCreature(true, true, false, false, false));
    BOOST_CHECK(!BossRules::mayScareCreature(true, true, true, true, false));
    BOOST_CHECK(!BossRules::mayScareCreature(true, true, true, false, true));

    BOOST_CHECK(BossRules::mayTurnCreature(true, true, true, false, false, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(false, true, true, false, false, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, false, true, false, false, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, true, false, false, false, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, true, true, true, false, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, true, true, false, true, false, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, true, true, false, false, true, false));
    BOOST_CHECK(!BossRules::mayTurnCreature(true, true, true, false, false, false, true));
}

//! \brief Checks that the Erblasser stays at level 15 as the boss of wing 2 stays at level 10: no experience and no
//! raise by a level-up gift or a soul crystal.
BOOST_AUTO_TEST_CASE(boss_stays_at_level_fifteen)
{
    BOOST_CHECK(!BossRules::gainsExperience(true));
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(true, 15, 1, 30), 15u);
    BOOST_CHECK_EQUAL(BossRules::levelAfterRaise(true, 15, 3, 30), 15u);
}
