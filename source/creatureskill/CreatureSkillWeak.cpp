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

#include "creatureskill/CreatureSkillWeak.h"

#include "creatureeffect/CreatureEffectSpeedChange.h"
#include "creatureeffect/CreatureEffectStrengthChange.h"
#include "creatureskill/CreatureSkillManager.h"
#include "entities/Creature.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "gamemap/GameMap.h"
#include "spells/Spell.h"
#include "utils/LogManager.h"
#include "sound/SoundEvents.h"

#include <istream>
#include <vector>

const std::string CreatureSkillWeakName = "Weak";

namespace
{
class CreatureSkillWeakFactory : public CreatureSkillFactory
{
    CreatureSkill* createCreatureSkill() const override
    { return new CreatureSkillWeak; }

    const std::string& getCreatureSkillName() const override
    { return CreatureSkillWeakName; }
};

// Register the factory
static CreatureSkillRegister reg(new CreatureSkillWeakFactory);
}

const std::string& CreatureSkillWeak::getSkillName() const
{
    return CreatureSkillWeakName;
}

//! \brief Returns the range of the skill; 0 for targets that are not creatures (a skill of the skill tree: also for a
//! target that already suffers from it).
double CreatureSkillWeak::getRangeMax(const Creature* creature, GameEntity* entityAttack) const
{
    // Weak can be cast on creatures only
    if(entityAttack->getObjectType() != GameEntityType::creature)
        return 0.0;

    // A skill of the skill tree is not cast on a target that already suffers from it
    if(isTreeSkill() && static_cast<Creature*>(entityAttack)->hasActiveEffectSource(getTreeSkillId()))
        return 0.0;

    return mMaxRange;
}

bool CreatureSkillWeak::canBeUsedBy(const Creature* creature) const
{
    if(creature->getLevel() < mCreatureLevelMin)
        return false;

    return true;
}

//! \brief Puts the effect on the attacked creature; a skill of the skill tree tags it with its id. The rank
//! properties SPREAD, SLOW and SPREAD_DOT widen it. Every weakened enemy gets the action aggro of the caster (A4).
//! Plays the sound Combat/WeakHit at the weakened target.
bool CreatureSkillWeak::tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const
{
    if(attackedObject->getObjectType() != GameEntityType::creature)
    {
        OD_LOG_ERR("creature=" + creature->getName() + ", attackedObject=" + attackedObject->getName() + ", attackedTile=" + Tile::displayAsString(attackedTile));
        return false;
    }

    Creature* attackedCreature = static_cast<Creature*>(attackedObject);
    // Rank property SPREAD: the enemies within its first number in tiles of the target are weakened too
    std::vector<Creature*> targets;
    targets.push_back(attackedCreature);
    if(hasProperty("SPREAD"))
    {
        const std::vector<Creature*> nearby = creature->getEnemyCreaturesNear(attackedCreature->getPosition(),
            getPropertyValue("SPREAD", 0, 0.0));
        for(Creature* enemy : nearby)
        {
            if(enemy != attackedCreature)
                targets.push_back(enemy);
        }
    }

    for(Creature* target : targets)
    {
        CreatureEffectStrengthChange* effect = new CreatureEffectStrengthChange(mEffectDuration, mEffectValue, "SpellCreatureWeak");
        tagEffect(effect);
        target->addCreatureEffect(effect);
        // Rank property SLOW: the weakened creature is also slowed (factor, turns)
        if(hasProperty("SLOW"))
        {
            CreatureEffectSpeedChange* slow = new CreatureEffectSpeedChange(getPropertyValue("SLOW", 1, mEffectDuration),
                getPropertyValue("SLOW", 0, 1.0), "SpellCreatureSlow");
            tagEffect(slow);
            target->addCreatureEffect(slow);
        }
        // A4: weakening is an action of the caster against the target
        target->addActionAggro(*creature);
    }

    // Rank property SPREAD_DOT: the damage over time of the caster on the target spreads to the enemies near it
    if(hasProperty("SPREAD_DOT"))
        attackedCreature->spreadDamageOverTimeOf(creature->getName(), getPropertyValue("SPREAD_DOT", 0, 0.0));

    SoundEvents::fireAtCreature(*attackedCreature, "Combat/WeakHit");
    return true;
}

CreatureSkillWeak* CreatureSkillWeak::clone() const
{
    return new CreatureSkillWeak(*this);
}

void CreatureSkillWeak::getFormatString(std::string& format) const
{
    CreatureSkill::getFormatString(format);
    if(!format.empty())
        format += "\t";

    format += "RangeMax\tLevelMin\tEffectDuration\tEffectValue";

}

void CreatureSkillWeak::exportToStream(std::ostream& os) const
{
    CreatureSkill::exportToStream(os);
    os << "\t" << mMaxRange;
    os << "\t" << mCreatureLevelMin;
    os << "\t" << mEffectDuration;
    os << "\t" << mEffectValue;
}

bool CreatureSkillWeak::importFromStream(std::istream& is)
{
    if(!CreatureSkill::importFromStream(is))
        return false;

    if(!(is >> mMaxRange))
        return false;
    if(!(is >> mCreatureLevelMin))
        return false;
    if(!(is >> mEffectDuration))
        return false;
    if(!(is >> mEffectValue))
        return false;

    return true;
}

bool CreatureSkillWeak::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkill::isEqual(creatureSkill))
        return false;

    const CreatureSkillWeak* skill = dynamic_cast<const CreatureSkillWeak*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    if(mMaxRange != skill->mMaxRange)
        return false;
    if(mCreatureLevelMin != skill->mCreatureLevelMin)
        return false;
    if(mEffectDuration != skill->mEffectDuration)
        return false;
    if(mEffectValue != skill->mEffectValue)
        return false;

    return true;
}
