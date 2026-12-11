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

#ifndef CREATUREEFFECTGUILT_H
#define CREATUREEFFECTGUILT_H

#include "creatureeffect/CreatureEffectCombat.h"

#include <iosfwd>
#include <string>

//! \brief The guilt a reproachful look of a boss leaves (skill BossGlare): while it runs the creature deals its damage
//! times one factor and receives every heal times another.
class CreatureEffectGuilt : public CreatureEffectCombat
{
public:
    //! \brief Creates the guilt.
    //! \param nbTurnsEffect Turns the guilt lasts.
    //! \param damageDealtFactor Factor on the damage the creature deals.
    //! \param healReceivedFactor Factor on every heal the creature receives.
    //! \param particleEffectScript The particle script shown while it runs (may be empty).
    CreatureEffectGuilt(double nbTurnsEffect, double damageDealtFactor, double healReceivedFactor,
            const std::string& particleEffectScript) :
        CreatureEffectCombat(nbTurnsEffect, particleEffectScript),
        mDamageDealtFactor(damageDealtFactor),
        mHealReceivedFactor(healReceivedFactor)
    {}

    //! \brief Creates an empty effect to be filled from a stream.
    CreatureEffectGuilt() :
        CreatureEffectCombat(),
        mDamageDealtFactor(1.0),
        mHealReceivedFactor(1.0)
    {}

    //! \brief Destroys the effect.
    virtual ~CreatureEffectGuilt()
    {}

    //! \brief The name under which the effect is registered and saved ("Guilt").
    virtual const std::string& getEffectName() const override;

    //! \brief The factor on the damage the creature deals.
    virtual double getDamageDealtFactor() const override
    { return mDamageDealtFactor; }

    //! \brief The factor on every heal the creature receives.
    virtual double getHealReceivedFactor() const override
    { return mHealReceivedFactor; }

    //! \brief Writes the remaining turns and both factors.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads what exportToStream wrote.
    virtual bool importFromStream(std::istream& is) override;

protected:
    //! \brief Nothing to do each turn: the factors are read when the creature deals damage or is healed.
    virtual void applyEffect(Creature& creature) override
    {}

private:
    //! \brief Factor on the damage the creature deals.
    double mDamageDealtFactor;
    //! \brief Factor on every heal the creature receives.
    double mHealReceivedFactor;
};

#endif // CREATUREEFFECTGUILT_H
