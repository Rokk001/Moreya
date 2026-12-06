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

#include "creatureeffect/CreatureEffectHeal.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "gamemap/GameMap.h"
#include "utils/LogManager.h"

static const std::string CreatureEffectHealName = "Heal";

namespace
{
class CreatureEffectHealFactory : public CreatureEffectFactory
{
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectHeal; }

    const std::string& getCreatureEffectName() const override
    {
        return CreatureEffectHealName;
    }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectHealFactory);
}

const std::string& CreatureEffectHeal::getEffectName() const
{
    return CreatureEffectHealName;
}

//! \brief Heals the value of the turn while the creature is hurt; the heal of a caster through it.
void CreatureEffectHeal::applyEffect(Creature& creature)
{
    if(!creature.isAlive())
        return;

    if(!creature.isHurt())
        return;

    // In the last turn of the effect only the fraction of the turn that was left counts. The heal of a creature can
    // be critical and generates its heal aggro; a keeper spell heals plainly
    Creature* caster = mCasterName.empty() ? nullptr : creature.getGameMap()->getCreature(mCasterName);
    if(caster != nullptr)
        creature.healFromCreature(caster, mEffectValue * getTurnFraction(), true);
    else
        creature.heal(mEffectValue * getTurnFraction());
}

CreatureEffectHeal* CreatureEffectHeal::load(std::istream& is)
{
    CreatureEffectHeal* effect = new CreatureEffectHeal;
    effect->importFromStream(is);
    return effect;
}

//! \brief Writes the turns, the value and, when there is one, the marker Caster with the caster.
void CreatureEffectHeal::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << mEffectValue;
    if(!mCasterName.empty())
        os << "\tCaster\t" << mCasterName;
}

//! \brief Reads what exportToStream wrote; the caster is optional.
bool CreatureEffectHeal::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mEffectValue))
        return false;

    // The caster is optional (missing for a keeper spell and in older saves)
    if(readOptionalMarker(is, "Caster") && !(is >> mCasterName))
        return false;

    return true;
}
