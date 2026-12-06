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

#include "creatureeffect/CreatureEffectExplosion.h"
#include "utils/Random.h"
#include "entities/CombatDamage.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "gamemap/GameMap.h"
#include "utils/LogManager.h"

static const std::string CreatureEffectExplosionName = "Explosion";

namespace
{
class CreatureEffectExplosionFactory : public CreatureEffectFactory
{
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectExplosion; }

    const std::string& getCreatureEffectName() const override
    {
        return CreatureEffectExplosionName;
    }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectExplosionFactory);
}

const std::string& CreatureEffectExplosion::getEffectName() const
{
    return CreatureEffectExplosionName;
}

//! \brief Deals a fresh damage roll of the turn, counted for the creature that cast the explosion.
void CreatureEffectExplosion::applyEffect(Creature& creature)
{
    if(!creature.isAlive())
        return;

    Tile* posTile = creature.getPositionTile();
    // The damage counts for the creature that cast the explosion (aggro); a keeper spell names none
    Creature* attacker = mAttackerName.empty() ? nullptr : creature.getGameMap()->getCreature(mAttackerName);
    if((attacker != nullptr) && mCritical)
        creature.markIncomingCritical();
    // In the last turn of the effect only the fraction of the turn that was left counts
    creature.takeDamage(attacker, 0.0, 0.0, Random::Double(mEffectValueMin, mEffectValue) * getTurnFraction(),
        0.0, posTile, false);
}

CreatureEffectExplosion* CreatureEffectExplosion::load(std::istream& is)
{
    CreatureEffectExplosion* effect = new CreatureEffectExplosion;
    effect->importFromStream(is);
    return effect;
}

//! \brief Writes the damage endpoints and, for an explosion cast by a creature, the marker Attacker with its name and
//! whether the cast was critical.
void CreatureEffectExplosion::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << mEffectValue;
    os << "\tDamageRangeMin\t" << mEffectValueMin;
    if(!mAttackerName.empty())
        os << "\tAttacker\t" << mAttackerName << "\t" << (mCritical ? 1 : 0);
}

//! \brief Reads the damage endpoints and the optional attacker that exportToStream wrote.
bool CreatureEffectExplosion::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mEffectValue))
        return false;
    mEffectValueMin = mEffectValue;
    if(!CombatDamage::readEffectMinimum(is, mEffectValueMin))
        return false;

    // The attacker is optional (missing for a keeper spell and in older saves)
    if(readOptionalMarker(is, "Attacker"))
    {
        int32_t critical = 0;
        if(!(is >> mAttackerName >> critical))
            return false;
        mCritical = (critical != 0);
    }

    return true;
}
