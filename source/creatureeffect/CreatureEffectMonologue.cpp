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

#include "creatureeffect/CreatureEffectMonologue.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"

#include <istream>
#include <ostream>
#include <vector>

static const std::string CreatureEffectMonologueName = "Monologue";

namespace
{
//! \brief Creates monologue effects when a saved game is loaded.
class CreatureEffectMonologueFactory : public CreatureEffectFactory
{
    //! \brief Creates an empty monologue.
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectMonologue; }

    //! \brief The name of the effect in a saved game.
    const std::string& getCreatureEffectName() const override
    { return CreatureEffectMonologueName; }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectMonologueFactory);
}

//! \brief Returns "Monologue".
const std::string& CreatureEffectMonologue::getEffectName() const
{
    return CreatureEffectMonologueName;
}

//! \brief The enemies within the radius (alive, on the map, not hidden) get no word in this turn.
void CreatureEffectMonologue::applyEffect(Creature& creature)
{
    if(!creature.isAlive() || !creature.getIsOnServerMap())
        return;

    const std::vector<Creature*> enemies = creature.getEnemyCreaturesNear(creature.getPosition(), mRadius);
    for(Creature* enemy : enemies)
        enemy->silenceForTurn();
}

//! \brief Writes the remaining turns and the radius.
void CreatureEffectMonologue::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << mRadius;
}

//! \brief Reads what exportToStream wrote.
bool CreatureEffectMonologue::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mRadius))
        return false;
    return true;
}
