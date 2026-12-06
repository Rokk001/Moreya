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


#include "creatureeffect/CreatureEffectAreaDamage.h"
#include "utils/Random.h"
#include "entities/CombatDamage.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "entities/ItemEffects.h"
#include "entities/Tile.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "utils/ConfigManager.h"

#include <vector>

static const std::string CreatureEffectAreaDamageName = "AreaDamage";

namespace
{
//! \brief Creates area damage effects when the configuration names "AreaDamage"
class CreatureEffectAreaDamageFactory : public CreatureEffectFactory
{
    //! \brief Creates an empty area damage effect
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectAreaDamage; }

    //! \brief The effect name used in the configuration
    const std::string& getCreatureEffectName() const override
    {
        return CreatureEffectAreaDamageName;
    }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectAreaDamageFactory);
}

const std::string& CreatureEffectAreaDamage::getEffectName() const
{
    return CreatureEffectAreaDamageName;
}

//! \brief Deals the caster's area damage with equipment critical and hero-target factors; the damage generates the
//! aggro of the caster (a critical application the critical aggro).
void CreatureEffectAreaDamage::applyEffect(Creature& creature)
{
    // The zone only exists on the server and while its caster is alive
    if(!creature.isAlive() || !creature.getIsOnServerMap())
        return;

    const double radiusSquared = mRadius * mRadius;
    // We copy the list as dying creatures might be removed from the map
    std::vector<Creature*> creatures = creature.getGameMap()->getCreatures();
    for(Creature* target : creatures)
    {
        if(!target->isAlive())
            continue;

        if(target->getSeat()->isAlliedSeat(creature.getSeat()))
            continue;

        Tile* targetTile = target->getPositionTile();
        if(targetTile == nullptr)
            continue;

        double dx = static_cast<double>(targetTile->getX() - mTileX);
        double dy = static_cast<double>(targetTile->getY() - mTileY);
        if(((dx * dx) + (dy * dy)) > radiusSquared)
            continue;

        // Every damage application on a target may be critical (the damage is absolute, so there is no defense)
        const bool critical = creature.rollCritical();
        const double criticalFactor = critical ? ItemEffects::criticalMultiplier(creature) : 1.0;
        // A critical application generates the critical aggro of the caster
        if(critical)
            target->markIncomingCritical();
        // In the last turn of the effect only the fraction of the turn that was left counts
        target->takeDamage(&creature, Random::Double(mDamagePerTurnMin, mDamagePerTurn) * getTurnFraction() *
            criticalFactor * ItemEffects::targetDamageFactor(creature, *target),
            0.0, 0.0, 0.0, targetTile, false);
        if(critical)
            target->fireCriticalSpell(creature.getName());
    }
}

CreatureEffectAreaDamage* CreatureEffectAreaDamage::load(std::istream& is)
{
    CreatureEffectAreaDamage* effect = new CreatureEffectAreaDamage;
    effect->importFromStream(is);
    return effect;
}

void CreatureEffectAreaDamage::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << mTileX;
    os << "\t" << mTileY;
    os << "\t" << mRadius;
    os << "\t" << mDamagePerTurn;
    os << "\tDamageRangeMin\t" << mDamagePerTurnMin;
}

bool CreatureEffectAreaDamage::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mTileX))
        return false;
    if(!(is >> mTileY))
        return false;
    if(!(is >> mRadius))
        return false;
    if(!(is >> mDamagePerTurn))
        return false;
    mDamagePerTurnMin = mDamagePerTurn;
    if(!CombatDamage::readEffectMinimum(is, mDamagePerTurnMin))
        return false;

    return true;
}
