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

#ifndef CREATUREEFFECTMONOLOGUE_H
#define CREATUREEFFECTMONOLOGUE_H

#include "creatureeffect/CreatureEffect.h"

#include <iosfwd>
#include <string>

//! \brief The endless monologue of a boss (skill BossMonologue), an effect on the boss itself: every turn while it
//! runs, each enemy creature within the radius around the boss is silenced for that turn (Creature::silenceForTurn),
//! so it can use only its plain attacks (see BossRules::silencedMayUse). A creature that leaves the radius is free
//! again at the next turn.
class CreatureEffectMonologue : public CreatureEffect
{
public:
    //! \brief Creates the monologue.
    //! \param nbTurnsEffect Turns the monologue lasts.
    //! \param radius Radius in tiles around the boss.
    CreatureEffectMonologue(double nbTurnsEffect, double radius) :
        CreatureEffect(nbTurnsEffect, ""),
        mRadius(radius)
    {}

    //! \brief Creates an empty effect to be filled from a stream.
    CreatureEffectMonologue() :
        CreatureEffect(),
        mRadius(0.0)
    {}

    //! \brief Destroys the effect.
    virtual ~CreatureEffectMonologue()
    {}

    //! \brief The name under which the effect is registered and saved ("Monologue").
    virtual const std::string& getEffectName() const override;

    //! \brief The radius in tiles around the boss.
    inline double getRadius() const
    { return mRadius; }

    //! \brief Writes the remaining turns and the radius.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads what exportToStream wrote.
    virtual bool importFromStream(std::istream& is) override;

protected:
    //! \brief Silences every enemy creature within the radius around the boss for this turn.
    virtual void applyEffect(Creature& creature) override;

private:
    //! \brief Radius in tiles around the boss.
    double mRadius;
};

#endif // CREATUREEFFECTMONOLOGUE_H
