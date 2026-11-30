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

#include "creatureeffect/CreatureEffectHexenHen.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "entities/Tile.h"
#include "spells/Spell.h"
#include "utils/Random.h"

static const std::string CreatureEffectHexenHenName = "HexenHen";

namespace
{
class CreatureEffectHexenHenFactory : public CreatureEffectFactory
{
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectHexenHen; }

    const std::string& getCreatureEffectName() const override
    {
        return CreatureEffectHexenHenName;
    }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectHexenHenFactory);
//! \brief A hexed creature clucks about once in this many turns
const uint32_t HEN_CLUCK_ONE_IN = 5;
}

const std::string& CreatureEffectHexenHen::getEffectName() const
{
    return CreatureEffectHexenHenName;
}

//! \brief Lets the hen cluck now and then while the creature is hexed; when the effect ends, the creature gets its normal
//! form back.
void CreatureEffectHexenHen::applyEffect(Creature& creature)
{
    // The creature gets its normal form back when the effect ends. The state is
    // deduced from the effect, we only have to tell the clients that it changed.
    if(mNbTurnsEffect > 0)
    {
        // The hen clucks about once in HEN_CLUCK_ONE_IN turns
        Tile* henTile = creature.getPositionTile();
        if((henTile != nullptr) && (Random::Uint(0, HEN_CLUCK_ONE_IN - 1) == 0))
            Spell::fireSpellSound(*henTile, "Hen");
        return;
    }

    creature.requestRefresh();

    Tile* posTile = creature.getPositionTile();
    if(posTile != nullptr)
        Spell::fireSpellEffect(*posTile, "HenEnd", "HexenHenEnd");
}

CreatureEffectHexenHen* CreatureEffectHexenHen::load(std::istream& is)
{
    CreatureEffectHexenHen* effect = new CreatureEffectHexenHen;
    effect->importFromStream(is);
    return effect;
}
