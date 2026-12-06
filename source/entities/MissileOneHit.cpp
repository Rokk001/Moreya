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

#include "entities/MissileOneHit.h"

#include "entities/Building.h"
#include "entities/Creature.h"
#include "entities/ItemEffects.h"
#include "entities/CombatDamage.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "gamemap/GameMap.h"
#include "network/ODPacket.h"
#include "utils/LogManager.h"
#include "utils/Random.h"
#include "sound/SoundEvents.h"

#include <iostream>

//! \brief Creates a projectile and snapshots the shooter accuracy so later removal cannot change its hit chance.
MissileOneHit::MissileOneHit(GameMap* gameMap, Seat* seat, const std::string& senderName, const std::string& meshName,
        const std::string& particleScript, const Ogre::Vector3& direction, double speed, double physicalDamage, double magicalDamage,
        double elementDamage, GameEntity* entityTarget, bool damageAllies, bool koEnemyCreature, bool notifyPlayerIfHit) :
    MissileObject(gameMap, seat, senderName, meshName, direction, speed, entityTarget, damageAllies, koEnemyCreature),
    mHasHit(false),
    mPhysicalDamage(physicalDamage),
    mMagicalDamage(magicalDamage),
    mElementDamage(elementDamage),
    mPhysicalDamageMin(physicalDamage), mPhysicalDamageMax(physicalDamage),
    mMagicalDamageMin(magicalDamage), mMagicalDamageMax(magicalDamage),
    mElementDamageMin(elementDamage), mElementDamageMax(elementDamage),
    mHasCreatureDamageRange(false), mCreatureStrength(1.0),
    mNotifyPlayerIfHit(notifyPlayerIfHit),
    mShotAttackRating(0.0),
    mShotAttackerLevel(0),
    mShotCritChance(0.0)
{
    Creature* shooter = gameMap->getCreature(senderName);
    if(shooter != nullptr)
    {
        mShotAttackRating = shooter->getAttackRating();
        mShotAttackerLevel = shooter->getLevel();
    }
    if(!particleScript.empty())
    {
        EntityParticleEffect* effect = new EntityParticleEffect(nextParticleSystemsName(), particleScript, -1);
        mEntityParticleEffects.push_back(effect);
    }
}

//! \brief Creates a projectile to load without inventing shooter stats for old saves.
MissileOneHit::MissileOneHit(GameMap* gameMap) :
    MissileObject(gameMap),
    mHasHit(false),
    mPhysicalDamage(0.0),
    mMagicalDamage(0.0),
    mElementDamage(0.0),
    mPhysicalDamageMin(0.0), mPhysicalDamageMax(0.0),
    mMagicalDamageMin(0.0), mMagicalDamageMax(0.0),
    mElementDamageMin(0.0), mElementDamageMax(0.0),
    mHasCreatureDamageRange(false), mCreatureStrength(1.0),
    mNotifyPlayerIfHit(false),
    mShotAttackRating(0.0),
    mShotAttackerLevel(0),
    mShotCritChance(0.0)
{
}

//! \brief The mesh of the ball of the cannon trap, whose impact has a sound of its own
static const std::string CANNONBALL_MESH = "Cannonball";

//! \brief Hurts the creature that the missile hits; a cannonball is heard striking it.
bool MissileOneHit::hitCreature(Tile* tile, GameEntity* entity)
{
    if((getMeshName() == CANNONBALL_MESH) && (tile != nullptr))
        SoundEvents::fireAtTile(*tile, "Traps/Cannon/Impact");
    hurt(tile, entity);
    if(mNotifyPlayerIfHit)
        entity->notifyFightPlayer(tile);

    return false;
}

//! \brief Hurts the entity that the missile was aimed at; a cannonball is heard striking it.
void MissileOneHit::hitTargetEntity(Tile* tile, GameEntity* entityTarget)
{
    if((getMeshName() == CANNONBALL_MESH) && (tile != nullptr))
        SoundEvents::fireAtTile(*tile, "Traps/Cannon/Impact");
    hurt(tile, entityTarget);
    if(mNotifyPlayerIfHit)
        entityTarget->notifyFightPlayer(tile);
}

//! \brief Captures a creature skill range independently of the unchanged building damage.
void MissileOneHit::setCreatureDamageRange(double phyMin, double phyMax, double magMin, double magMax,
    double eleMin, double eleMax, double strength)
{
    mPhysicalDamageMin = phyMin;
    mPhysicalDamageMax = phyMax;
    mMagicalDamageMin = magMin;
    mMagicalDamageMax = magMax;
    mElementDamageMin = eleMin;
    mElementDamageMax = eleMax;
    mCreatureStrength = strength;
    mHasCreatureDamageRange = true;
}

//! \brief Rolls the IGNORE_DODGE chance (percent, first number) of the shooter, read when the shot lands; a shooter that
//! is gone or has no such property never ignores a dodge.
bool MissileOneHit::rollIgnoreDodge() const
{
    if(mShooterName.empty())
        return false;

    const Creature* shooter = getGameMap()->getCreature(mShooterName);
    if(shooter == nullptr)
        return false;

    const double chance = shooter->getSkillPropertyValue("IGNORE_DODGE", 0, 0.0);
    return chance > 0.0 && Random::Double(0.0, 100.0) < chance;
}

//! \brief Resolves shot accuracy, damage and equipment effects after a landed impact. Every hit on a creature, the
//! hits of a blast included, may be critical by the critical chance of the shooter; a critical hit generates the
//! critical aggro, a hit blocked by BLOCK is never critical, and an avoided shot gives the defender the aggro of an
//! action on the list of the shooter.
void MissileOneHit::hurt(Tile* tile, GameEntity* entity)
{
    if(entity->getObjectType() == GameEntityType::creature && isCreatureShot() && usesCreatureHitRoll())
    {
        Creature* target = static_cast<Creature*>(entity);
        mHasHit = true;
        if(mShotAttackerLevel != 0 && !target->rollAttackHit(mShotAttackRating, mShotAttackerLevel, isPossessedShot()))
        {
            target->fireHitMissed(mShooterName, true);
            return;
        }
        DefenceChance::Outcome defence = target->rollMeleeDefence(true);
        // IGNORE_DODGE of the shooter: a dodge of the shot is ignored with the chance in percent of the property
        if(defence == DefenceChance::dodged && rollIgnoreDodge())
            defence = DefenceChance::none;
        if(defence != DefenceChance::none)
        {
            target->fireHitDefended(mShooterName, defence, true);
            Creature* defendedShooter = getGameMap()->getCreature(mShooterName);
            if(defendedShooter != nullptr)
                defendedShooter->addActionAggro(*target);
            return;
        }
    }
    // The shot is critical when its roll succeeds (rolled here, after the hit roll and the avoidance above): every
    // damage value is multiplied before the defense of the target is subtracted
    Creature* shooter = getGameMap()->getCreature(mShooterName);
    bool critical = CombatDamage::rollCriticalChance(mShotCritChance);
    const double executioner = shooter == nullptr ? 0.0 : shooter->getItemEffect("Executioner");
    const double criticalFactor = critical ? ConfigManager::getSingleton().getCritDamageMultiplier() + executioner : 1.0;
    const double itemFactor = shooter == nullptr ? 1.0 : ItemEffects::targetDamageFactor(*shooter, *entity);
    double damageDone = 0.0;
    double rawDamage = (mPhysicalDamage + mMagicalDamage + mElementDamage) * criticalFactor;
    if(mHasCreatureDamageRange && entity->getObjectType() == GameEntityType::creature)
    {
        double phyMin = mPhysicalDamageMin, phyMax = mPhysicalDamageMax;
        double magMin = mMagicalDamageMin, magMax = mMagicalDamageMax;
        double eleMin = mElementDamageMin, eleMax = mElementDamageMax;
        phyMin *= itemFactor;
        phyMax *= itemFactor;
        magMin *= itemFactor;
        magMax *= itemFactor;
        eleMin *= itemFactor;
        eleMax *= itemFactor;
        if(critical)
            CombatDamage::applyCriticalToRange(phyMin, phyMax, magMin, magMax, eleMin, eleMax, executioner);
        const double damage = CombatDamage::roll(*static_cast<Creature*>(entity),
            phyMin, phyMax, magMin, magMax, eleMin, eleMax, &rawDamage) * mCreatureStrength;
        rawDamage *= mCreatureStrength;
        if(critical)
            static_cast<Creature*>(entity)->markIncomingCritical();
        damageDone = entity->takeDamage(this, damage, 0.0, 0.0, 0.0, tile, getKoEnemyCreature());
    }
    else
    {
        if(critical && (entity->getObjectType() == GameEntityType::creature))
            static_cast<Creature*>(entity)->markIncomingCritical();
        damageDone = entity->takeDamage(this, 0.0, mPhysicalDamage * criticalFactor * itemFactor,
            mMagicalDamage * criticalFactor * itemFactor, mElementDamage * criticalFactor * itemFactor,
            tile, getKoEnemyCreature());
    }
    mHasHit = true;
    // A shot blocked completely by the BLOCK of the target is never critical
    if((entity->getObjectType() == GameEntityType::creature) && static_cast<Creature*>(entity)->consumeSkillBlocked())
        critical = false;

    if(shooter != nullptr && entity->getObjectType() == GameEntityType::creature)
        ItemEffects::onHit(*shooter, *static_cast<Creature*>(entity), damageDone, false, 0.0);

    // Tell the clients what the shot did (cosmetic only, the damage above is already done)
    if(usesCreatureHitRoll() && !mShooterName.empty() && (entity->getObjectType() == GameEntityType::creature))
    {
        Creature* creature = static_cast<Creature*>(entity);
        creature->fireHitResult(mShooterName, damageDone, rawDamage, true, critical);
    }
    else if((entity->getObjectType() == GameEntityType::creature) && critical && (damageDone > 0.0) &&
        !mShooterName.empty())
    {
        // A critical hit of a blast on a creature: the creature shows the critical hit
        static_cast<Creature*>(entity)->fireCriticalSpell(mShooterName);
    }
    else if(entity->getObjectType() != GameEntityType::creature && critical && (damageDone > 0.0)
        && (tile != nullptr) && !mShooterName.empty())
    {
        // A critical shot on a building: the feedback plays on the shooter (if it is still there)
        Creature* shooter = getGameMap()->getCreature(mShooterName);
        if(shooter != nullptr)
            shooter->fireCriticalOnStructure("missile", Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
                static_cast<Ogre::Real>(tile->getY()), 0.0f));
    }
}

//! \brief Reports a missed single-target shot, leaving area explosions without individual miss events. A cannonball that
//! stops without hitting anything is heard striking the wall.
void MissileOneHit::missileStopped()
{
    if((getMeshName() == CANNONBALL_MESH) && !mHasHit && getIsOnServerMap())
    {
        Tile* wallTile = getPositionTile();
        if(wallTile != nullptr)
            SoundEvents::fireAtTile(*wallTile, "Traps/Cannon/Impact");
    }

    // A shot at a creature that ended without hurting anything: it hit a wall or the creature was gone from the tile
    if(!usesCreatureHitRoll() || mHasHit || mShooterName.empty() || mTargetName.empty())
        return;

    Creature* target = getGameMap()->getCreature(mTargetName);
    if((target == nullptr) || !target->isAlive() || !target->getIsOnMap())
        return;

    target->fireHitMissed(mShooterName);
}

//! \brief Reads a one hit missile from a saved line; a line that cannot be read gives no object.
MissileOneHit* MissileOneHit::getMissileOneHitFromStream(GameMap* gameMap, std::istream& is)
{
    MissileOneHit* obj = new MissileOneHit(gameMap);
    if(!obj->importFromStream(is))
    {
        OD_LOG_ERR("Invalid one hit missile record");
        delete obj;
        return nullptr;
    }
    return obj;
}

MissileOneHit* MissileOneHit::getMissileOneHitFromPacket(GameMap* gameMap, ODPacket& is)
{
    MissileOneHit* obj = new MissileOneHit(gameMap);
    obj->importFromPacket(is);
    return obj;
}

//! \brief Saves launch accuracy and event names after the legacy damage and effect fields.
void MissileOneHit::exportToStream(std::ostream& os) const
{
    MissileObject::exportToStream(os);
    os << mPhysicalDamage << "\t";
    os << mMagicalDamage << "\t";
    os << mElementDamage << "\t";

    uint32_t nbEffects = mEntityParticleEffects.size();
    os << "\t" << nbEffects;
    for(EntityParticleEffect* effect : mEntityParticleEffects)
    {
        os << "\t" << effect->mScript;
    }
    os << "\tCreatureDamageRange\t" << mHasCreatureDamageRange
       << "\t" << mPhysicalDamageMin << "\t" << mPhysicalDamageMax
       << "\t" << mMagicalDamageMin << "\t" << mMagicalDamageMax
       << "\t" << mElementDamageMin << "\t" << mElementDamageMax
       << "\t" << mCreatureStrength;
    if(isCreatureShot() && mShotAttackerLevel != 0)
        os << "\tShotAccuracy\t" << mShotAttackRating << "\t" << mShotAttackerLevel << "\t"
            << (mShooterName.empty() ? "none" : mShooterName) << "\t"
            << (mTargetName.empty() ? "none" : mTargetName) << "\tCritChance\t" << mShotCritChance;
}

//! \brief Reads optional launch accuracy while leaving old saves and derived missile suffixes readable.
bool MissileOneHit::importFromStream(std::istream& is)
{
    if(!MissileObject::importFromStream(is))
        return false;
    if(!(is >> mPhysicalDamage))
        return false;
    if(!(is >> mMagicalDamage))
        return false;
    if(!(is >> mElementDamage))
        return false;
    uint32_t nbEffects;
    if(!(is >> nbEffects))
        return false;
    while(nbEffects > 0)
    {
        --nbEffects;
        std::string effectScript;
        if(!(is >> effectScript))
            return false;
        EntityParticleEffect* effect = new EntityParticleEffect(nextParticleSystemsName(), effectScript, -1);
        mEntityParticleEffects.push_back(effect);
    }

    // The marker preserves old saves and leaves derived projectile fields unread.
    const std::streampos rangePosition = is.tellg();
    std::string rangeMarker;
    if(!(is >> rangeMarker))
    {
        is.clear();
        return true;
    }
    if(rangeMarker != "CreatureDamageRange")
    {
        is.seekg(rangePosition);
        if(!is)
            return false;
    }
    else if(!(is >> mHasCreatureDamageRange >> mPhysicalDamageMin >> mPhysicalDamageMax
        >> mMagicalDamageMin >> mMagicalDamageMax >> mElementDamageMin >> mElementDamageMax
        >> mCreatureStrength))
        return false;

    const std::streampos accuracyPosition = is.tellg();
    std::string marker;
    if(is >> marker)
    {
        if(marker == "ShotAccuracy")
        {
            double attackRating = 0.0;
            uint32_t attackerLevel = 0;
            std::string shooterName;
            std::string targetName;
            if(!(is >> attackRating >> attackerLevel >> shooterName >> targetName) || attackerLevel == 0)
                return false;
            mShotAttackRating = attackRating;
            mShotAttackerLevel = attackerLevel;
            mShooterName = shooterName == "none" ? "" : shooterName;
            mTargetName = targetName == "none" ? "" : targetName;
            // The critical chance of the shooter follows the accuracy; saves from before it have none (never critical)
            const std::streampos critPosition = is.tellg();
            std::string critMarker;
            double critChance = 0.0;
            if((is >> critMarker) && (critMarker == "CritChance"))
            {
                if(!(is >> critChance))
                    return false;
                mShotCritChance = critChance;
            }
            else
            {
                is.clear();
                is.seekg(critPosition);
            }
        }
        else
            is.seekg(accuracyPosition);
    }
    else
        is.clear();
    return true;
}
