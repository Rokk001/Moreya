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

#ifndef AGGRORULES_H
#define AGGRORULES_H

#include "game/CombatGroupRules.h"

#include <cstddef>
#include <string>
#include <vector>

//! \brief The decisions of the aggro: how much aggro an action generates, which enemy on its own aggro list a
//! creature attacks, when it switches to another enemy and when a fight is over. Every creature of every faction keeps
//! a list of the enemy creatures that generated aggro against it (Creature). This file only depends on the standard
//! library and the role enum of the group rules so that its rules can be checked on their own.
namespace AggroRules
{
//! \brief The aggro values of the [GroupCombat] block of global.cfg.
struct Settings
{
    //! \brief Creates settings that generate no aggro and never end a fight.
    Settings() :
        mPerDamage(0.0),
        mPerHeal(0.0),
        mCriticalFactor(1.0),
        mTauntBonus(0.0),
        mPerAction(0.0),
        mSwitchShareMelee(1.0),
        mSwitchShareRanged(1.0),
        mFightEndSeconds(0.0)
    {}

    //! \brief Aggro per hit point of damage dealt (AggroPerDamage).
    double mPerDamage;
    //! \brief Aggro per hit point healed, on every enemy in the fight (AggroPerHeal).
    double mPerHeal;
    //! \brief Factor on the aggro of a critical hit, heal or action (AggroCriticalFactor).
    double mCriticalFactor;
    //! \brief Aggro a taunt puts on top of the highest aggro of the taunted enemy's list (AggroTauntBonus).
    double mTauntBonus;
    //! \brief Aggro of an action without an amount: a strengthening or shield cast, a self buff, a block, a parry or a
    //! dodge (AggroPerAction).
    double mPerAction;
    //! \brief Share of the current target's aggro another enemy must exceed before a melee attacker switches to it
    //! (AggroSwitchShareMelee, 1.1 = 110 %).
    double mSwitchShareMelee;
    //! \brief The same share for a ranged attacker (AggroSwitchShareRanged, 1.3 = 130 %).
    double mSwitchShareRanged;
    //! \brief Seconds without an enemy in sight after which the fight is over and the aggro list drops to 0
    //! (AggroFightEndSeconds).
    double mFightEndSeconds;
};

//! \brief The aggro a damage generates on the list of the damaged enemy: the damage times AggroPerDamage, times
//! AggroCriticalFactor when the hit was critical. No damage, no aggro.
double damageAggro(double damage, bool critical, const Settings& settings);

//! \brief The aggro a heal generates on the list of every enemy in the fight: the healed hit points times
//! AggroPerHeal, times AggroCriticalFactor when the heal was critical. Nothing healed, no aggro.
double healAggro(double healed, bool critical, const Settings& settings);

//! \brief The aggro of an action without an amount (strengthening, shield, self buff, block, parry, dodge):
//! AggroPerAction, times AggroCriticalFactor when the action was critical.
double actionAggro(bool critical, const Settings& settings);

//! \brief The new aggro of the taunting tank on the list of the taunted enemy: the higher of its own aggro and the
//! highest aggro of the list, plus AggroTauntBonus, so that the tank leads the list right after the taunt.
double tauntAggro(double ownAggro, double highestAggro, const Settings& settings);

//! \brief True when a creature of the role fights at range (ranged fighters and casters, healers); tanks, melee
//! fighters and supporters fight in melee.
bool isRangedRole(CombatGroupRules::Role role);

//! \brief The share of the current target's aggro another enemy must exceed before the attacker switches to it:
//! AggroSwitchShareRanged for a ranged attacker, AggroSwitchShareMelee for a melee attacker.
double switchShare(bool rangedAttacker, const Settings& settings);

//! \brief One enemy on the aggro list of the attacker.
struct Entry
{
    //! \brief Creates an entry without aggro.
    Entry() :
        mAggro(0.0)
    {}

    std::string mName;
    double mAggro;
};

//! \brief The order in which the attacker tries the enemies of its list: the highest aggro first (on equal aggro the
//! first name), entries without aggro left out. The current target stays first while no other enemy has more than
//! switchShare times its aggro. The attacker attacks the first enemy of the order it can reach; an enemy that cannot
//! be reached is skipped for the next one.
//! \return The indices of the entries in the order to try them.
std::vector<size_t> targetOrder(const std::vector<Entry>& entries, const std::string& currentTarget,
    double switchShare);

//! \brief True when the fight is over: no enemy was in sight for at least AggroFightEndSeconds.
bool fightEnded(double secondsWithoutEnemy, const Settings& settings);
}

#endif // AGGRORULES_H
