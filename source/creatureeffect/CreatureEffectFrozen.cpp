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

#include "creatureeffect/CreatureEffectFrozen.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "entities/ItemEffects.h"
#include "sound/SoundEvents.h"

static const std::string CreatureEffectFrozenName = "Frozen";

namespace
{
class CreatureEffectFrozenFactory : public CreatureEffectFactory
{
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectFrozen; }

    const std::string& getCreatureEffectName() const override
    {
        return CreatureEffectFrozenName;
    }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectFrozenFactory);
}

const std::string& CreatureEffectFrozen::getEffectName() const
{
    return CreatureEffectFrozenName;
}

//! \brief Applies Thick Skull only on a new freeze, not again when its remaining duration is loaded.
void CreatureEffectFrozen::startEffect(Creature& creature)
{
    if(!mItemResistanceApplied)
        mNbTurnsEffect *= ItemEffects::remainingFactor(creature, "ThickSkull");
    mItemResistanceApplied = true;
}

//! \brief Plays the sound Traps/Freeze/Thaw at the creature when the effect ends and it is still alive.
void CreatureEffectFrozen::releaseEffect(Creature& creature)
{
    if(creature.isAlive() && creature.getIsOnServerMap())
        SoundEvents::fireAtCreature(creature, "Traps/Freeze/Thaw");
}

void CreatureEffectFrozen::applyEffect(Creature& creature)
{
    // The frozen state is deduced from the effect, nothing to update when it ends
}

CreatureEffectFrozen* CreatureEffectFrozen::load(std::istream& is)
{
    CreatureEffectFrozen* effect = new CreatureEffectFrozen;
    effect->importFromStream(is);
    return effect;
}
