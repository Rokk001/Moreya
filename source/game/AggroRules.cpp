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

#include "game/AggroRules.h"

#include <algorithm>

namespace AggroRules
{
namespace
{
//! \brief Orders entry indices by aggro, the highest first, then by name.
class ByAggro
{
public:
    //! \brief Orders the indices of the given entries.
    explicit ByAggro(const std::vector<Entry>& entries) :
        mEntries(entries)
    {}

    //! \brief True when the first entry comes before the second one: more aggro, then the first name.
    bool operator()(size_t first, size_t second) const
    {
        const Entry& a = mEntries[first];
        const Entry& b = mEntries[second];
        if(a.mAggro != b.mAggro)
            return a.mAggro > b.mAggro;

        return a.mName < b.mName;
    }

private:
    const std::vector<Entry>& mEntries;
};

//! \brief The critical factor of an action: AggroCriticalFactor when it was critical, else 1.
double criticalFactor(bool critical, const Settings& settings)
{
    return critical ? settings.mCriticalFactor : 1.0;
}
}

//! \brief Damage times AggroPerDamage and the critical factor; 0 without damage.
double damageAggro(double damage, bool critical, const Settings& settings)
{
    if(damage <= 0.0)
        return 0.0;

    return damage * settings.mPerDamage * criticalFactor(critical, settings);
}

//! \brief Healed hit points times AggroPerHeal and the critical factor; 0 when nothing was healed.
double healAggro(double healed, bool critical, const Settings& settings)
{
    if(healed <= 0.0)
        return 0.0;

    return healed * settings.mPerHeal * criticalFactor(critical, settings);
}

//! \brief AggroPerAction times the critical factor.
double actionAggro(bool critical, const Settings& settings)
{
    return settings.mPerAction * criticalFactor(critical, settings);
}

//! \brief The higher of the own and the highest aggro of the list, plus AggroTauntBonus.
double tauntAggro(double ownAggro, double highestAggro, const Settings& settings)
{
    return std::max(ownAggro, highestAggro) + settings.mTauntBonus;
}

//! \brief Ranged fighters, casters and healers fight at range.
bool isRangedRole(CombatGroupRules::Role role)
{
    return (role == CombatGroupRules::Role::ranged) || (role == CombatGroupRules::Role::healer);
}

//! \brief AggroSwitchShareRanged at range, AggroSwitchShareMelee in melee.
double switchShare(bool rangedAttacker, const Settings& settings)
{
    return rangedAttacker ? settings.mSwitchShareRanged : settings.mSwitchShareMelee;
}

//! \brief Sorts the entries with aggro by aggro and name, then puts the current target first while no other entry
//! exceeds switchShare times its aggro.
std::vector<size_t> targetOrder(const std::vector<Entry>& entries, const std::string& currentTarget,
    double switchShare)
{
    std::vector<size_t> order;
    for(size_t i = 0; i < entries.size(); ++i)
    {
        if(entries[i].mAggro > 0.0)
            order.push_back(i);
    }
    std::sort(order.begin(), order.end(), ByAggro(entries));
    if(order.empty() || currentTarget.empty())
        return order;

    for(std::vector<size_t>::iterator it = order.begin(); it != order.end(); ++it)
    {
        if(entries[*it].mName != currentTarget)
            continue;

        // The best other enemy must have more than switchShare times the aggro of the current target
        const size_t current = *it;
        const size_t best = (order.front() == current) ? current : order.front();
        if((best != current) && (entries[best].mAggro > entries[current].mAggro * switchShare))
            return order;

        order.erase(it);
        order.insert(order.begin(), current);
        return order;
    }
    return order;
}

//! \brief True once the seconds without an enemy in sight reach AggroFightEndSeconds.
bool fightEnded(double secondsWithoutEnemy, const Settings& settings)
{
    return secondsWithoutEnemy >= settings.mFightEndSeconds;
}
}
