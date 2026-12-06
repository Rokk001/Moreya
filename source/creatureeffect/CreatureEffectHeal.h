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

#ifndef CREATUREEFFECTHEAL_H
#define CREATUREEFFECTHEAL_H

#include "creatureeffect/CreatureEffect.h"

//! \brief Heals the creature every turn. A heal of a creature names its caster: it can be critical and generates the
//! heal aggro of the caster; a keeper spell names none.
class CreatureEffectHeal : public CreatureEffect
{
public:
    CreatureEffectHeal(double nbTurnsEffect, double effectValue, const std::string& particleEffectName) :
        CreatureEffect(nbTurnsEffect, particleEffectName),
        mEffectValue(effectValue)
    {}

    CreatureEffectHeal() :
        CreatureEffect(),
        mEffectValue(0.0)
    {}

    virtual ~CreatureEffectHeal()
    {}

    virtual const std::string& getEffectName() const override;

    //! \brief Names the creature that cast the heal (empty for none).
    inline void setCasterName(const std::string& casterName)
    { mCasterName = casterName; }

    //! \brief Writes the effect and, when there is one, the caster after the marker Caster.
    virtual void exportToStream(std::ostream& os) const override;
    virtual bool importFromStream(std::istream& is) override;

    static CreatureEffectHeal* load(std::istream& is);

protected:
    virtual void applyEffect(Creature& creature) override;

private:
    double mEffectValue;
    //! \brief The creature that cast the heal, empty for none
    std::string mCasterName;
};

#endif // CREATUREEFFECTHEAL_H
