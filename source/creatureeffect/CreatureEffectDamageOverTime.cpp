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

#include "creatureeffect/CreatureEffectDamageOverTime.h"

#include "creatureeffect/CreatureEffectManager.h"
#include "entities/Creature.h"
#include "entities/ItemEffects.h"
#include "gamemap/GameMap.h"
#include "sound/SoundEvents.h"

#include <istream>
#include <ostream>

static const std::string CreatureEffectDamageOverTimeName = "DamageOverTime";

const std::string CreatureEffectDamageOverTime::KIND_BLEED = "bleed";
const std::string CreatureEffectDamageOverTime::KIND_POISON = "poison";
const std::string CreatureEffectDamageOverTime::KIND_CURSE = "curse";
const std::string CreatureEffectDamageOverTime::KIND_BURN = "burn";

namespace
{
//! \brief Creates damage over time effects when a saved game is loaded.
class CreatureEffectDamageOverTimeFactory : public CreatureEffectFactory
{
    //! \brief Creates an empty damage over time.
    CreatureEffect* createCreatureEffect() const override
    { return new CreatureEffectDamageOverTime; }

    //! \brief The name of the effect in a saved game.
    const std::string& getCreatureEffectName() const override
    { return CreatureEffectDamageOverTimeName; }
};

// Register the factory
static CreatureEffectRegister reg(new CreatureEffectDamageOverTimeFactory);
}

//! \brief Returns "DamageOverTime".
const std::string& CreatureEffectDamageOverTime::getEffectName() const
{
    return CreatureEffectDamageOverTimeName;
}

//! \brief Copies kind, damage, attacker, heal factor, critical rule, source and remaining turns for another
//! creature.
CreatureEffectDamageOverTime* CreatureEffectDamageOverTime::copyForSpread(double spreadRadius) const
{
    CreatureEffectDamageOverTime* copy = new CreatureEffectDamageOverTime(mNbTurnsEffect, mKind, mDamagePerTurn,
        mAttackerName, mHealFactor, spreadRadius, getParticleEffectScript());
    copy->setSourceId(getSourceId());
    copy->setCanCrit(mCanCrit);
    return copy;
}

//! \brief Deals the damage of the turn (only the active fraction in the last turn); tells the attacker of a kill. Every
//! turn plays the tick sound of the kind (bleeding, poison, burning or curse) at the creature. Every tick can be
//! critical by the rule of the other damage (the critical chance of the attacker, the critical multiplier), unless the
//! skill that put it on cannot be critical at its rank.
void CreatureEffectDamageOverTime::applyEffect(Creature& creature)
{
    if(!creature.isAlive() || creature.getPositionTile() == nullptr)
        return;

    if(mKind == KIND_BLEED)
        SoundEvents::fireAtCreature(creature, "Combat/BleedTick");
    else if(mKind == KIND_POISON)
        SoundEvents::fireAtCreature(creature, "Combat/PoisonTick");
    else if(mKind == KIND_BURN)
        SoundEvents::fireAtCreature(creature, "Combat/BurnTick");
    else if(mKind == KIND_CURSE)
        SoundEvents::fireAtCreature(creature, "Combat/CurseTick");

    Creature* attacker = mAttackerName.empty() ? nullptr : creature.getGameMap()->getCreature(mAttackerName);
    double damage = mDamagePerTurn * getTurnFraction();
    const bool critical = mCanCrit && (attacker != nullptr) && creature.getIsOnServerMap() && attacker->rollCritical();
    if(critical)
    {
        damage *= ItemEffects::criticalMultiplier(*attacker);
        creature.markIncomingCritical();
    }
    creature.takeDamage(attacker, damage, 0.0, 0.0, 0.0, creature.getPositionTile(), false);
    if(critical)
        creature.fireCriticalSpell(attacker->getName());
    if(!creature.isAlive() && attacker != nullptr)
        attacker->onSkillDamageOverTimeKill();
}

//! \brief Writes the remaining turns and every part of the effect; NoCrit when the ticks can never be critical.
void CreatureEffectDamageOverTime::exportToStream(std::ostream& os) const
{
    CreatureEffect::exportToStream(os);
    os << "\t" << (mKind.empty() ? "none" : mKind);
    os << "\t" << mDamagePerTurn;
    os << "\t" << (mAttackerName.empty() ? "none" : mAttackerName);
    os << "\t" << mHealFactor;
    os << "\t" << mSpreadRadius;
    if(!mCanCrit)
        os << "\tNoCrit";
}

//! \brief Reads what exportToStream wrote (older saves lack the NoCrit marker).
bool CreatureEffectDamageOverTime::importFromStream(std::istream& is)
{
    if(!CreatureEffect::importFromStream(is))
        return false;
    if(!(is >> mKind >> mDamagePerTurn >> mAttackerName >> mHealFactor >> mSpreadRadius))
        return false;
    if(mKind == "none")
        mKind.clear();
    if(mAttackerName == "none")
        mAttackerName.clear();
    mCanCrit = !readOptionalMarker(is, "NoCrit");
    return true;
}
