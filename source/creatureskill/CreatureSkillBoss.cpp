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

#include "creatureskill/CreatureSkillBoss.h"

#include "ODApplication.h"
#include "creatureeffect/CreatureEffectDamageOverTime.h"
#include "creatureeffect/CreatureEffectGuilt.h"
#include "creatureeffect/CreatureEffectMonologue.h"
#include "creatureskill/CreatureSkillManager.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/BossRules.h"
#include "sound/SoundEvents.h"
#include "utils/LogManager.h"

#include <cmath>
#include <istream>
#include <ostream>
#include <vector>

const std::string CreatureSkillBossGlareName = "BossGlare";
const std::string CreatureSkillBossFireConeName = "BossFireCone";
const std::string CreatureSkillBossMonologueName = "BossMonologue";

namespace
{
//! \brief Creates the reproachful look when a skill line names "BossGlare".
class CreatureSkillBossGlareFactory : public CreatureSkillFactory
{
    CreatureSkill* createCreatureSkill() const override
    { return new CreatureSkillBossGlare; }

    const std::string& getCreatureSkillName() const override
    { return CreatureSkillBossGlareName; }
};

//! \brief Creates the house dragon when a skill line names "BossFireCone".
class CreatureSkillBossFireConeFactory : public CreatureSkillFactory
{
    CreatureSkill* createCreatureSkill() const override
    { return new CreatureSkillBossFireCone; }

    const std::string& getCreatureSkillName() const override
    { return CreatureSkillBossFireConeName; }
};

//! \brief Creates the endless monologue when a skill line names "BossMonologue".
class CreatureSkillBossMonologueFactory : public CreatureSkillFactory
{
    CreatureSkill* createCreatureSkill() const override
    { return new CreatureSkillBossMonologue; }

    const std::string& getCreatureSkillName() const override
    { return CreatureSkillBossMonologueName; }
};

// Register the factories
static CreatureSkillRegister regGlare(new CreatureSkillBossGlareFactory);
static CreatureSkillRegister regFireCone(new CreatureSkillBossFireConeFactory);
static CreatureSkillRegister regMonologue(new CreatureSkillBossMonologueFactory);

//! \brief The flat direction from the creature to the target (zero when both stand on the same point).
Ogre::Vector3 directionTo(const Creature& creature, const GameEntity& target)
{
    Ogre::Vector3 direction(target.getPosition().x - creature.getPosition().x,
        target.getPosition().y - creature.getPosition().y, 0.0f);
    if(direction.squaredLength() > 0.0f)
        direction.normalise();
    return direction;
}
}

bool CreatureSkillBossAbility::canBeUsedBy(const Creature* creature) const
{
    return creature->getLevel() >= mCreatureLevelMin;
}

bool CreatureSkillBossAbility::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkill::isEqual(creatureSkill))
        return false;

    const CreatureSkillBossAbility* skill = dynamic_cast<const CreatureSkillBossAbility*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    return (mManaCost == skill->mManaCost) && (mCreatureLevelMin == skill->mCreatureLevelMin);
}

void CreatureSkillBossAbility::getFormatString(std::string& format) const
{
    CreatureSkill::getFormatString(format);
    if(!format.empty())
        format += "\t";

    format += "ManaCost\tLevelMin";
}

void CreatureSkillBossAbility::exportToStream(std::ostream& os) const
{
    CreatureSkill::exportToStream(os);
    os << "\t" << mManaCost;
    os << "\t" << mCreatureLevelMin;
}

bool CreatureSkillBossAbility::importFromStream(std::istream& is)
{
    if(!CreatureSkill::importFromStream(is))
        return false;

    if(!(is >> mManaCost))
        return false;
    if(!(is >> mCreatureLevelMin))
        return false;

    return true;
}

const std::string& CreatureSkillBossGlare::getSkillName() const
{
    return CreatureSkillBossGlareName;
}

double CreatureSkillBossGlare::getRangeMax(const Creature* creature, GameEntity* entityAttack) const
{
    if(entityAttack->getObjectType() != GameEntityType::creature)
        return 0.0;

    // A creature that still feels guilty is not looked at again
    if(static_cast<Creature*>(entityAttack)->hasActiveEffectSource(CreatureSkillBossGlareName))
        return 0.0;

    return mRangeMax;
}

//! \brief The guilt carries the name of the line as its source, so the look skips a creature that still feels it. The
//! look is an action of the boss against the target (aggro) and plays the sound Combat/WeakHit at the target.
bool CreatureSkillBossGlare::tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const
{
    if(attackedObject->getObjectType() != GameEntityType::creature)
    {
        OD_LOG_ERR("creature=" + creature->getName() + ", attackedObject=" + attackedObject->getName() + ", attackedTile=" + Tile::displayAsString(attackedTile));
        return false;
    }

    Creature* target = static_cast<Creature*>(attackedObject);
    creature->setAnimationState(EntityAnimation::stare_anim, false, directionTo(*creature, *target), true);
    CreatureEffectGuilt* effect = new CreatureEffectGuilt(
        BossRules::turnsForSeconds(mDurationSeconds, ODApplication::turnsPerSecond),
        mDamageDealtFactor, mHealReceivedFactor, "SpellCreatureWeak");
    effect->setSourceId(CreatureSkillBossGlareName);
    target->addCreatureEffect(effect);
    target->addActionAggro(*creature);
    SoundEvents::fireAtCreature(*target, "Combat/WeakHit");
    return true;
}

CreatureSkillBossGlare* CreatureSkillBossGlare::clone() const
{
    return new CreatureSkillBossGlare(*this);
}

bool CreatureSkillBossGlare::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkillBossAbility::isEqual(creatureSkill))
        return false;

    const CreatureSkillBossGlare* skill = dynamic_cast<const CreatureSkillBossGlare*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    return (mRangeMax == skill->mRangeMax) && (mDurationSeconds == skill->mDurationSeconds) &&
        (mDamageDealtFactor == skill->mDamageDealtFactor) && (mHealReceivedFactor == skill->mHealReceivedFactor);
}

void CreatureSkillBossGlare::getFormatString(std::string& format) const
{
    CreatureSkillBossAbility::getFormatString(format);
    format += "\tRangeMax\tDurationSeconds\tDamageDealtFactor\tHealReceivedFactor";
}

void CreatureSkillBossGlare::exportToStream(std::ostream& os) const
{
    CreatureSkillBossAbility::exportToStream(os);
    os << "\t" << mRangeMax;
    os << "\t" << mDurationSeconds;
    os << "\t" << mDamageDealtFactor;
    os << "\t" << mHealReceivedFactor;
}

bool CreatureSkillBossGlare::importFromStream(std::istream& is)
{
    if(!CreatureSkillBossAbility::importFromStream(is))
        return false;

    if(!(is >> mRangeMax >> mDurationSeconds >> mDamageDealtFactor >> mHealReceivedFactor))
        return false;

    return true;
}

const std::string& CreatureSkillBossFireCone::getSkillName() const
{
    return CreatureSkillBossFireConeName;
}

double CreatureSkillBossFireCone::getRangeMax(const Creature* creature, GameEntity* entityAttack) const
{
    if(entityAttack->getObjectType() != GameEntityType::creature)
        return 0.0;

    return mRangeMax;
}

//! \brief The cone points from the boss to the target. Each burning creature takes the share of one strike of the
//! boss per second as a burn of the boss (the kills count for it, no critical ticks) and turns its aggro on the boss.
bool CreatureSkillBossFireCone::tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const
{
    if(attackedObject->getObjectType() != GameEntityType::creature)
    {
        OD_LOG_ERR("creature=" + creature->getName() + ", attackedObject=" + attackedObject->getName() + ", attackedTile=" + Tile::displayAsString(attackedTile));
        return false;
    }

    const Ogre::Vector3 forward = directionTo(*creature, *attackedObject);
    creature->setAnimationState(EntityAnimation::fire_breath_anim, false, forward, true);
    const std::string& mouthEffect = creature->getDefinition()->getMouthEffect();
    if(!mouthEffect.empty())
    {
        creature->addParticleEffect(mouthEffect, static_cast<int32_t>(std::ceil(
            BossRules::turnsForSeconds(mEffectSeconds, ODApplication::turnsPerSecond))));
    }

    const double burnTurns = BossRules::turnsForSeconds(mBurnSeconds, ODApplication::turnsPerSecond);
    const double damagePerTurn = BossRules::burnDamagePerTurn(creature->getStrikeDamage(), mStrikeShare,
        ODApplication::turnsPerSecond);
    const Ogre::Vector3& origin = creature->getPosition();
    const std::vector<Creature*> enemies = creature->getEnemyCreaturesNear(origin, mRangeMax);
    for(Creature* enemy : enemies)
    {
        if(!BossRules::isInCone(origin.x, origin.y, forward.x, forward.y, enemy->getPosition().x,
            enemy->getPosition().y, mRangeMax, mWidthDegrees))
        {
            continue;
        }

        CreatureEffectDamageOverTime* burn = new CreatureEffectDamageOverTime(burnTurns,
            CreatureEffectDamageOverTime::KIND_BURN, damagePerTurn, creature->getName(), 1.0, 0.0, "");
        burn->setCanCrit(false);
        burn->setSourceId(CreatureSkillBossFireConeName);
        enemy->addCreatureEffect(burn);
        enemy->addActionAggro(*creature);
    }
    return true;
}

CreatureSkillBossFireCone* CreatureSkillBossFireCone::clone() const
{
    return new CreatureSkillBossFireCone(*this);
}

bool CreatureSkillBossFireCone::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkillBossAbility::isEqual(creatureSkill))
        return false;

    const CreatureSkillBossFireCone* skill = dynamic_cast<const CreatureSkillBossFireCone*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    return (mRangeMax == skill->mRangeMax) && (mWidthDegrees == skill->mWidthDegrees) &&
        (mBurnSeconds == skill->mBurnSeconds) && (mStrikeShare == skill->mStrikeShare) &&
        (mEffectSeconds == skill->mEffectSeconds);
}

void CreatureSkillBossFireCone::getFormatString(std::string& format) const
{
    CreatureSkillBossAbility::getFormatString(format);
    format += "\tRangeMax\tWidthDegrees\tBurnSeconds\tStrikeShare\tEffectSeconds";
}

void CreatureSkillBossFireCone::exportToStream(std::ostream& os) const
{
    CreatureSkillBossAbility::exportToStream(os);
    os << "\t" << mRangeMax;
    os << "\t" << mWidthDegrees;
    os << "\t" << mBurnSeconds;
    os << "\t" << mStrikeShare;
    os << "\t" << mEffectSeconds;
}

bool CreatureSkillBossFireCone::importFromStream(std::istream& is)
{
    if(!CreatureSkillBossAbility::importFromStream(is))
        return false;

    if(!(is >> mRangeMax >> mWidthDegrees >> mBurnSeconds >> mStrikeShare >> mEffectSeconds))
        return false;

    return true;
}

const std::string& CreatureSkillBossMonologue::getSkillName() const
{
    return CreatureSkillBossMonologueName;
}

//! \brief Without an enemy creature within the radius nothing happens (no mana, no cooldown). The enemies within it
//! turn their aggro on the boss.
bool CreatureSkillBossMonologue::tryUseSupport(GameMap& gameMap, Creature* creature) const
{
    if(!creature->isAlive())
        return false;

    const std::vector<Creature*> enemies = creature->getEnemyCreaturesNear(creature->getPosition(), mRadius);
    if(enemies.empty())
        return false;

    creature->setAnimationState(EntityAnimation::monologue_anim, false, directionTo(*creature, *enemies.front()), true);
    creature->addCreatureEffect(new CreatureEffectMonologue(
        BossRules::turnsForSeconds(mDurationSeconds, ODApplication::turnsPerSecond), mRadius));
    for(Creature* enemy : enemies)
    {
        enemy->silenceForTurn();
        enemy->addActionAggro(*creature);
    }
    return true;
}

CreatureSkillBossMonologue* CreatureSkillBossMonologue::clone() const
{
    return new CreatureSkillBossMonologue(*this);
}

bool CreatureSkillBossMonologue::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkillBossAbility::isEqual(creatureSkill))
        return false;

    const CreatureSkillBossMonologue* skill = dynamic_cast<const CreatureSkillBossMonologue*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    return (mRadius == skill->mRadius) && (mDurationSeconds == skill->mDurationSeconds);
}

void CreatureSkillBossMonologue::getFormatString(std::string& format) const
{
    CreatureSkillBossAbility::getFormatString(format);
    format += "\tRadius\tDurationSeconds";
}

void CreatureSkillBossMonologue::exportToStream(std::ostream& os) const
{
    CreatureSkillBossAbility::exportToStream(os);
    os << "\t" << mRadius;
    os << "\t" << mDurationSeconds;
}

bool CreatureSkillBossMonologue::importFromStream(std::istream& is)
{
    if(!CreatureSkillBossAbility::importFromStream(is))
        return false;

    if(!(is >> mRadius >> mDurationSeconds))
        return false;

    return true;
}
