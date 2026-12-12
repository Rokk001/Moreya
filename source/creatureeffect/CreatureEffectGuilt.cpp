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

#include "creatureeffect/CreatureEffectGuilt.h"

#include "creatureeffect/CreatureEffectManager.h"

#include <istream>
#include <ostream>

static const std::string CreatureEffectGuiltName = "Guilt";

namespace
{
//! \brief Creates guilt effects when a saved game is loaded.
class CreatureEffectGuiltFactory : public CreatureEffectFactory
{
    //! \brief Creates an empty guilt.
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectGuilt; }

    //! \brief The name of the effect in a saved game.
    const std::string& getCreatureEffectName() const override
    { return CreatureEffectGuiltName; }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectGuiltFactory);
}

//! \brief Returns "Guilt".
const std::string& CreatureEffectGuilt::getEffectName() const
{
    return CreatureEffectGuiltName;
}

//! \brief Writes the remaining turns and both factors.
void CreatureEffectGuilt::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << mDamageDealtFactor;
    os << "\t" << mHealReceivedFactor;
}

//! \brief Reads what exportToStream wrote.
bool CreatureEffectGuilt::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mDamageDealtFactor >> mHealReceivedFactor))
        return false;
    return true;
}
