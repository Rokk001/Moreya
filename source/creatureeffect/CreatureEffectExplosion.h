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

#ifndef CREATUREEFFECTEXPLOSION_H
#define CREATUREEFFECTEXPLOSION_H

#include "creatureeffect/CreatureEffect.h"

//! \brief Deals a fresh damage roll on every explosion effect application.
class CreatureEffectExplosion : public CreatureEffect
{
public:
    //! \brief Creates a fixed damage effect whose minimum may be supplied separately.
    CreatureEffectExplosion(double nbTurnsEffect, double effectValue, const std::string& particleEffectName) :
        CreatureEffect(nbTurnsEffect, particleEffectName),
        mEffectValue(effectValue),
        mEffectValueMin(effectValue),
        mCritical(false)
    {}

    //! \brief Creates an empty effect for loading.
    CreatureEffectExplosion() :
        CreatureEffect(),
        mEffectValue(0.0),
        mEffectValueMin(0.0),
        mCritical(false)
    {}

    //! \brief Sets the minimum damage used for each application of this effect.
    void setDamageMin(double value) { mEffectValueMin = value; }

    //! \brief Names the creature that cast the explosion and whether the cast was critical: its damage generates the
    //! aggro of that creature (a keeper spell names none and generates none).
    void setAttacker(const std::string& attackerName, bool critical)
    {
        mAttackerName = attackerName;
        mCritical = critical;
    }

    virtual ~CreatureEffectExplosion()
    {}

    virtual const std::string& getEffectName() const override;

    //! \brief Writes the effect with both damage endpoints and, when there is one, the attacker.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads both endpoints and the optional attacker, accepting legacy fixed damage effects.
    virtual bool importFromStream(std::istream& is) override;

    static CreatureEffectExplosion* load(std::istream& is);

protected:
    //! \brief Rolls a fresh damage value for every affected creature and turn.
    virtual void applyEffect(Creature& creature) override;

private:
    double mEffectValue;
    //! \brief Minimum damage, retained separately for a fresh roll every application.
    double mEffectValueMin;
    //! \brief The creature that cast the explosion, empty for none (saved after the marker Attacker)
    std::string mAttackerName;
    //! \brief True when the cast was critical (its damage is already multiplied; its aggro gets the critical factor)
    bool mCritical;
};

#endif // CREATUREEFFECTEXPLOSION_H
