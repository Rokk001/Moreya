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

#include "creatureskill/CreatureSkillMissileLaunch.h"

#include "creatureskill/CreatureSkillManager.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/CreatureProgression.h"
#include "entities/CombatDamage.h"
#include "entities/GameEntityType.h"
#include "entities/MissileJavelin.h"
#include "entities/MissileOneHit.h"
#include "entities/Tile.h"
#include "entities/Weapon.h"
#include "gamemap/GameMap.h"
#include "network/CosmeticEvent.h"
#include "spells/Spell.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "sound/SoundEvents.h"

#include <istream>
#include <vector>

namespace
{
//! \brief True while the extra shots of JUMP_TARGETS or EXTRA_TARGETS are launched (they launch none of their own)
static bool sLaunchingExtraTargets = false;
}

const Ogre::Real CANNON_MISSILE_HEIGHT = 0.3;
const std::string CreatureSkillMissileLaunchName = "MissileLaunch";

namespace
{
class CreatureSkillMissileLaunchFactory : public CreatureSkillFactory
{
    CreatureSkill* createCreatureSkill() const override
    { return new CreatureSkillMissileLaunch; }

    const std::string& getCreatureSkillName() const override
    { return CreatureSkillMissileLaunchName; }
};

// Register the factory
static CreatureSkillRegister reg(new CreatureSkillMissileLaunchFactory);
}

const std::string& CreatureSkillMissileLaunch::getSkillName() const
{
    return CreatureSkillMissileLaunchName;
}

//! \brief The range of the line at the level of the creature, times the LONGER_RANGE property of the creature.
double CreatureSkillMissileLaunch::getRangeMax(const Creature* creature, GameEntity* entityAttack) const
{
    double level = static_cast<double>(creature->getLevel());
    return (mRangeMax + (level * mRangePerLvl)) * creature->getSkillPropertyValue("LONGER_RANGE", 0, 1.0);
}

bool CreatureSkillMissileLaunch::canBeUsedBy(const Creature* creature) const
{
    if(creature->getLevel() < mCreatureLevelMin)
        return false;

    return true;
}

//! \brief The shot damage range against a creature before rolls, defence, target items and critical hits.
void CreatureSkillMissileLaunch::getCreatureDamageRange(const Creature& creature, double& minSum, double& maxSum) const
{
    // The same scaling as a shot of tryUseFight
    double damageFactor = appliesSkillDamageFactor() ? creature.getDefinition()->getSkillDamageFactor() : 1.0;
    const double referenceMinHP = ConfigManager::getSingleton().getSkillSpellReferenceMinHP();
    if(isTreeSkill() && referenceMinHP > 0.0)
        damageFactor *= creature.getDefinition()->getMinHp() / referenceMinHP;
    double phyMin = mPhyMin * damageFactor, phyMax = mPhyMax * damageFactor;
    double magMin = mMagMin * damageFactor, magMax = mMagMax * damageFactor;
    double eleMin = mEleMin * damageFactor, eleMax = mEleMax * damageFactor;
    const bool carriesBow = creature.carriesBow();
    const bool dexterityLine = carriesBow && getSkillName() != "Grenade" && !isTreeSkill();
    const double damageLevel = dexterityLine ? creature.getDexterityLevel() : static_cast<double>(creature.getLevel());
    const bool spellLine = isTreeSkill() || (!carriesBow && creature.getDefinition()->isFirstAttackSkill(this));
    // A skill of the skill tree is a damage skill for the weapon power, every other line a normal attack
    CombatDamage::scale(creature, phyMin, phyMax, magMin, magMax, eleMin, eleMax,
        damageLevel, spellLine ? "spell%" : "dmg%",
        isTreeSkill() ? ItemAdvantages::WeaponPowerUse::damageSkill : ItemAdvantages::WeaponPowerUse::attack);
    minSum = phyMin + magMin + eleMin;
    maxSum = phyMax + magMax + eleMax;
}

//! \brief A skill of the skill tree with JUMP_TARGETS or EXTRA_TARGETS launches one more projectile at each of that many
//! enemies nearest the target (within the second number in tiles, else within the range of the skill);
//! BURNING_GROUND sets the ground around the target on fire.
void CreatureSkillMissileLaunch::launchExtraTargets(GameMap& gameMap, Creature* creature, GameEntity* attackedObject,
        Tile* attackedTile, bool ko) const
{
    if(!isTreeSkill() || attackedObject->getObjectType() != GameEntityType::creature)
        return;

    const std::string token = hasProperty("JUMP_TARGETS") ? "JUMP_TARGETS" : "EXTRA_TARGETS";
    const uint32_t extra = static_cast<uint32_t>(getPropertyValue(token, 0, 0.0));
    if(extra > 0)
    {
        const double radius = getPropertyValue(token, 1, getRangeMax(creature, attackedObject));
        const std::vector<Creature*> nearby = creature->getEnemyCreaturesNear(attackedObject->getPosition(), radius);
        uint32_t launched = 0;
        // The extra shots do not launch extra shots of their own
        sLaunchingExtraTargets = true;
        for(Creature* enemy : nearby)
        {
            if(launched >= extra)
                break;
            if(enemy == attackedObject || enemy->getPositionTile() == nullptr)
                continue;
            tryUseFight(gameMap, creature, 0.0f, enemy, enemy->getPositionTile(), ko, false);
            ++launched;
        }
        sLaunchingExtraTargets = false;
    }

    if(hasProperty("BURNING_GROUND"))
        creature->addSkillBurningGround(*this, attackedTile);
}

//! \brief Launches a projectile retaining shooter identity for its damage and equipment effects; the target bonuses of
//! the shooter scale its creature damage, and a skill of the skill tree may hit extra targets (launchExtraTargets).
//! The launch plays the sound of the shot (bow, magic bolt, grenade or chain lightning).
bool CreatureSkillMissileLaunch::tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const
{
    Tile* creatureTile = creature->getPositionTile();
    if(creatureTile == nullptr)
    {
        OD_LOG_ERR("creature=" + creature->getName() + ", pos=" + Helper::toString(creature->getPosition()));
        return false;
    }

    Ogre::Vector3 position = creature->getPosition();
    position.z = CANNON_MISSILE_HEIGHT;
    Ogre::Vector3 missileDirection(static_cast<Ogre::Real>(attackedTile->getX()),
        static_cast<Ogre::Real>(attackedTile->getY()), CANNON_MISSILE_HEIGHT);
    missileDirection = missileDirection - position;
    missileDirection.normalise();

    const uint32_t level = creature->getLevel();
    double phyAtk = CreatureProgression::stat(mPhyAtk + mPhyAtkPerLvl, mPhyAtkPerLvl, level);
    double magAtk = CreatureProgression::stat(mMagAtk + mMagAtkPerLvl, mMagAtkPerLvl, level);
    double eleAtk = CreatureProgression::stat(mEleAtk + mEleAtkPerLvl, mEleAtkPerLvl, level);
    if(creature->getWeaponL() != nullptr)
    {
        phyAtk +=creature->getWeaponL()->getPhysicalDamage();
        magAtk +=creature->getWeaponL()->getMagicalDamage();
        eleAtk +=creature->getWeaponL()->getElementDamage();
    }
    if(creature->getWeaponR() != nullptr)
    {
        phyAtk +=creature->getWeaponR()->getPhysicalDamage();
        magAtk +=creature->getWeaponR()->getMagicalDamage();
        eleAtk +=creature->getWeaponR()->getElementDamage();
    }

    MissileOneHit* missile = createMissile(gameMap, creature, missileDirection, phyAtk, magAtk, eleAtk,
        attackedObject, ko, notifyPlayerIfHit);
    // Grenades and guided bolts follow the SkillDamageFactor of the creature type; the factor applies to the skill
    // damage only, not to the weapon damage added by the scaler
    double damageFactor = appliesSkillDamageFactor() ? creature->getDefinition()->getSkillDamageFactor() : 1.0;
    // A grenade or guided bolt of the skill tree also scales with the health tier of the creature (its MinHP over the
    // calibration MinHP); the damage multiplier of the level and the passives are applied below
    const double referenceMinHP = ConfigManager::getSingleton().getSkillSpellReferenceMinHP();
    if(isTreeSkill() && referenceMinHP > 0.0)
        damageFactor *= creature->getDefinition()->getMinHp() / referenceMinHP;
    double phyMin = mPhyMin * damageFactor, phyMax = mPhyMax * damageFactor;
    double magMin = mMagMin * damageFactor, magMax = mMagMax * damageFactor;
    double eleMin = mEleMin * damageFactor, eleMax = mEleMax * damageFactor;
    // Bow lines (not the grenade) follow the Dexterity attribute level, every other line the creature
    // level. The first attack line of a type without bow is its spell attack: spell% instead of dmg%.
    const bool carriesBow = creature->carriesBow();
    const bool dexterityLine = carriesBow && getSkillName() != "Grenade" && !isTreeSkill();
    const double damageLevel = dexterityLine ? creature->getDexterityLevel() : static_cast<double>(creature->getLevel());
    // A skill of the skill tree counts as a spell: the creature level and the spell% passive
    const bool spellLine = isTreeSkill() || (!carriesBow && creature->getDefinition()->isFirstAttackSkill(this));
    // A skill of the skill tree is a damage skill for the weapon power, every other line a normal attack
    CombatDamage::scale(*creature, phyMin, phyMax, magMin, magMax, eleMin, eleMax,
        damageLevel, spellLine ? "spell%" : "dmg%",
        isTreeSkill() ? ItemAdvantages::WeaponPowerUse::damageSkill : ItemAdvantages::WeaponPowerUse::attack);
    // The target bonuses of the shooter (EXECUTE, BONUS_VS_ and the other rank properties) scale the creature damage
    if(attackedObject->getObjectType() == GameEntityType::creature)
    {
        const double targetFactor = creature->getSkillTargetDamageFactor(*static_cast<Creature*>(attackedObject),
            this);
        phyMin *= targetFactor;
        phyMax *= targetFactor;
        magMin *= targetFactor;
        magMax *= targetFactor;
        eleMin *= targetFactor;
        eleMax *= targetFactor;
    }
    missile->setCreatureDamageRange(phyMin, phyMax, magMin, magMax, eleMin, eleMax,
        creature->getModifierStrength());
    // The shot carries the critical chance of its shooter; it rolls it when it hits
    missile->setShotCritChance(creature->getCritChance());
    // Every creature projectile retains its shooter for item damage effects at impact.
    {
        std::string targetName;
        if(attackedObject->getObjectType() == GameEntityType::creature)
            targetName = attackedObject->getName();
        missile->setShooter(creature->getName(), targetName);
    }
    missile->setCreatureShot(creature->isPossessed());
    missile->addToGameMap();
    missile->createMesh();
    missile->setPosition(position);
    // The regular visibility pass already ran before this creature's upkeep.
    // Announce the launch before the first path, not after next turn's movement.
    missile->notifySeatsWithVision(creatureTile->getSeatsWithVision());
    // Tell the clients who shot what (cosmetic only: they can draw the bow or the cast). The name is taken
    // before the first upkeep because the missile may hit and vanish in it.
    CosmeticEvent launchEvent(CosmeticEventType::missileLaunch);
    launchEvent.mSubject = creature->getName();
    launchEvent.mObject = missile->getName();
    launchEvent.mText = mMissileMesh;
    launchEvent.mValue = attackedTile->getX();
    launchEvent.mValue2 = attackedTile->getY();
    launchEvent.mPosition = position;
    creature->fireCosmeticEvent(launchEvent, false);
    // The launch sound: the grenade flies and bursts at the target, the chain lightning cracks there, a magic bolt
    // (no mesh) or a guided bolt leaves the caster, every other shot is a bow shot
    if(getSkillName() == "Grenade")
        SoundEvents::fireAtTile(*attackedTile, "Combat/GrenadeBlast");
    else if(getSkillName() == "ChainLightning")
        SoundEvents::fireAtTile(*attackedTile, "Combat/ChainLightning");
    else if(mMissileMesh.empty() || (getSkillName() == "GuidedBolt"))
        SoundEvents::fireAtTile(*creatureTile, "Combat/MagicBoltLaunch");
    else
        SoundEvents::fireAtTile(*creatureTile, "Combat/BowShot");
    // We don't want the missile to stay idle for 1 turn. Because we are in a doUpkeep context,
    // we can safely call the missile doUpkeep as we know the engine will not call it the turn
    // it has been added
    missile->doUpkeep();

    // The rank properties of a skill of the skill tree: more targets and burning ground
    if(!sLaunchingExtraTargets)
        launchExtraTargets(gameMap, creature, attackedObject, attackedTile, ko);

    return true;
}

//! \brief A type with the key ThrownJavelin throws the javelin of its hand when the skill flies with the javelin mesh:
//! it leaves the hand at the release of the attack clip and hits after it. An extra shot of JUMP_TARGETS or
//! EXTRA_TARGETS leaves the hand at the same time, without the javelin in the hand. Every other shot is a plain one hit
//! missile.
MissileOneHit* CreatureSkillMissileLaunch::createMissile(GameMap& gameMap, Creature* creature,
        const Ogre::Vector3& direction, double phyAtk, double magAtk, double eleAtk, GameEntity* attackedObject,
        bool ko, bool notifyPlayerIfHit) const
{
    const CreatureDefinition* definition = creature->getDefinition();
    if(definition->throwsJavelin() && (definition->getThrownJavelinMesh() == mMissileMesh))
    {
        const std::string handMaterial = sLaunchingExtraTargets ? std::string() :
            definition->getThrownJavelinMaterial();
        return new MissileJavelin(&gameMap, creature->getSeat(), creature->getName(), mMissileMesh,
            mMissilePartScript, direction, mMissileSpeed, phyAtk, magAtk, eleAtk, attackedObject, false, ko,
            notifyPlayerIfHit, handMaterial, definition->getThrownJavelinGrip(), definition->getThrownJavelinRelease(),
            definition->getThrownJavelinHoldTurns());
    }
    return new MissileOneHit(&gameMap, creature->getSeat(), creature->getName(), mMissileMesh, mMissilePartScript,
        direction, mMissileSpeed, phyAtk, magAtk, eleAtk, attackedObject, false, ko, notifyPlayerIfHit);
}

CreatureSkillMissileLaunch* CreatureSkillMissileLaunch::clone() const
{
    return new CreatureSkillMissileLaunch(*this);
}

void CreatureSkillMissileLaunch::getFormatString(std::string& format) const
{
    CreatureSkill::getFormatString(format);
    if(!format.empty())
        format += "\t";

    format += "RangeMax\tRangePerLvl\tLevelMin\tMissileMesh\tMissilePartScript\tMissileSpeed\tPhyAtk\tPhyAtkPerLvl\tMagAtk\tMagAtkPerLvl\tEleAtk\tEleAtkPerLvl";
    if(getSkillName() != "Grenade")
        format += "\tPhyMin\tPhyMax\tMagMin\tMagMax\tEleMin\tEleMax";

}

void CreatureSkillMissileLaunch::exportToStream(std::ostream& os) const
{
    CreatureSkill::exportToStream(os);
    os << "\t" << mRangeMax;
    os << "\t" << mRangePerLvl;
    os << "\t" << mCreatureLevelMin;
    if(mMissileMesh.empty())
        os << "\tnone";
    else
        os << "\t" << mMissileMesh;
    if(mMissilePartScript.empty())
        os << "\tnone";
    else
        os << "\t" << mMissilePartScript;
    os << "\t" << mMissileSpeed;
    os << "\t" << mPhyAtk;
    os << "\t" << mPhyAtkPerLvl;
    os << "\t" << mMagAtk;
    os << "\t" << mMagAtkPerLvl;
    os << "\t" << mEleAtk;
    os << "\t" << mEleAtkPerLvl;
    if(getSkillName() != "Grenade")
    {
    os << "\t" << mPhyMin;
    os << "\t" << mPhyMax;
    os << "\t" << mMagMin;
    os << "\t" << mMagMax;
    os << "\t" << mEleMin;
    os << "\t" << mEleMax;
    }
}

bool CreatureSkillMissileLaunch::importFromStream(std::istream& is)
{
    if(!CreatureSkill::importFromStream(is))
        return false;

    if(!(is >> mRangeMax))
        return false;
    if(!(is >> mRangePerLvl))
        return false;
    if(!(is >> mCreatureLevelMin))
        return false;
    if(!(is >> mMissileMesh))
        return false;
    if(mMissileMesh == "none")
        mMissileMesh.clear();
    if(!(is >> mMissilePartScript))
        return false;
    if(mMissilePartScript == "none")
        mMissilePartScript.clear();
    if(!(is >> mMissileSpeed))
        return false;
    if(!(is >> mPhyAtk))
        return false;
    if(!(is >> mPhyAtkPerLvl))
        return false;
    if(!(is >> mMagAtk))
        return false;
    if(!(is >> mMagAtkPerLvl))
        return false;
    if(!(is >> mEleAtk))
        return false;
    if(!(is >> mEleAtkPerLvl))
        return false;

    mPhyMin = mPhyMax = mPhyAtk + mPhyAtkPerLvl;
    mMagMin = mMagMax = mMagAtk + mMagAtkPerLvl;
    mEleMin = mEleMax = mEleAtk + mEleAtkPerLvl;
    if(getSkillName() == "Grenade")
        return true;
    return CombatDamage::readRange(is, mPhyMin, mPhyMax, mMagMin, mMagMax, mEleMin, mEleMax);
}

bool CreatureSkillMissileLaunch::isEqual(const CreatureSkill& creatureSkill) const
{
    if(!CreatureSkill::isEqual(creatureSkill))
        return false;

    const CreatureSkillMissileLaunch* skill = dynamic_cast<const CreatureSkillMissileLaunch*>(&creatureSkill);
    if(skill == nullptr)
        return false;

    if(mRangeMax != skill->mRangeMax)
        return false;
    if(mRangePerLvl != skill->mRangePerLvl)
        return false;
    if(mCreatureLevelMin != skill->mCreatureLevelMin)
        return false;
    if(mMissileMesh != skill->mMissileMesh)
        return false;
    if(mMissilePartScript != skill->mMissilePartScript)
        return false;
    if(mMissileSpeed != skill->mMissileSpeed)
        return false;
    if(mPhyAtk != skill->mPhyAtk)
        return false;
    if(mPhyAtkPerLvl != skill->mPhyAtkPerLvl)
        return false;
    if(mMagAtk != skill->mMagAtk)
        return false;
    if(mMagAtkPerLvl != skill->mMagAtkPerLvl)
        return false;
    if(mEleAtk != skill->mEleAtk)
        return false;
    if(mEleAtkPerLvl != skill->mEleAtkPerLvl)
        return false;
    if(mPhyMin != skill->mPhyMin || mPhyMax != skill->mPhyMax
        || mMagMin != skill->mMagMin || mMagMax != skill->mMagMax
        || mEleMin != skill->mEleMin || mEleMax != skill->mEleMax)
        return false;

    return true;
}
