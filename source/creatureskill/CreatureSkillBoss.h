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

#ifndef CREATURESKILLBOSS_H
#define CREATURESKILLBOSS_H

#include "creatureskill/CreatureSkill.h"

#include <cstdint>
#include <iosfwd>
#include <string>

class Creature;
class GameEntity;
class GameMap;
class Tile;

//! \brief The common part of the ability lines of a boss: the mana one use costs (a boss pays it from the mana of its
//! keeper, see Creature::hasManaFor) and the lowest level of a creature that uses it. Line format after the cooldown
//! and the warmup in turns: ManaCost LevelMin, then the values of the ability.
class CreatureSkillBossAbility : public CreatureSkill
{
public:
    //! \brief Creates an ability that costs nothing and needs level 0.
    CreatureSkillBossAbility() :
        mManaCost(0.0),
        mCreatureLevelMin(0)
    {}

    //! \brief Destroys the ability.
    virtual ~CreatureSkillBossAbility()
    {}

    //! \brief The mana of the line (ManaCost).
    virtual double getLineManaCost() const override
    { return mManaCost; }

    //! \brief True from the lowest level of the line on.
    virtual bool canBeUsedBy(const Creature* creature) const override;

    //! \brief Compares the cooldown, warmup, mana and level of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds ManaCost and LevelMin to the format of the base line.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the base line, the mana and the level.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the base line, the mana and the level.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Mana one use costs
    double mManaCost;
    //! \brief Lowest level of a creature that uses the ability
    uint32_t mCreatureLevelMin;
};

//! \brief Reproachful look (BossGlare): one enemy creature in range deals less damage and receives less healing for a
//! while (CreatureEffectGuilt); a creature that still feels guilty is not looked at again. The boss plays the clip
//! Stare. Line: Cooldown Warmup ManaCost LevelMin RangeMax DurationSeconds DamageDealtFactor HealReceivedFactor.
class CreatureSkillBossGlare : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a look without range or effect.
    CreatureSkillBossGlare() :
        mRangeMax(0.0),
        mDurationSeconds(0.0),
        mDamageDealtFactor(1.0),
        mHealReceivedFactor(1.0)
    {}

    //! \brief Returns "BossGlare".
    virtual const std::string& getSkillName() const override;

    //! \brief The range on an enemy creature that does not feel guilty yet, 0 for every other target.
    virtual double getRangeMax(const Creature* creature, GameEntity* entityAttack) const override;

    //! \brief Never used without a target.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override
    { return false; }

    //! \brief Puts the guilt on the target creature.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override;

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossGlare* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the look to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Range in tiles
    double mRangeMax;
    //! \brief Seconds the guilt lasts
    double mDurationSeconds;
    //! \brief Factor on the damage the target deals
    double mDamageDealtFactor;
    //! \brief Factor on every heal the target receives
    double mHealReceivedFactor;
};

//! \brief House dragon (BossFireCone): the boss breathes fire forward, towards its target; every enemy creature in the
//! cone (RangeMax tiles long, WidthDegrees wide) burns for BurnSeconds and takes StrikeShare of the strike damage of the
//! boss per second. The boss plays the clip FireBreath and shows its mouth effect (MouthEffect of creatures.cfg) for
//! EffectSeconds. Line: Cooldown Warmup ManaCost LevelMin RangeMax WidthDegrees BurnSeconds StrikeShare EffectSeconds.
class CreatureSkillBossFireCone : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a fire without range or effect.
    CreatureSkillBossFireCone() :
        mRangeMax(0.0),
        mWidthDegrees(0.0),
        mBurnSeconds(0.0),
        mStrikeShare(0.0),
        mEffectSeconds(0.0)
    {}

    //! \brief Returns "BossFireCone".
    virtual const std::string& getSkillName() const override;

    //! \brief The length of the cone on an enemy creature, 0 for every other target.
    virtual double getRangeMax(const Creature* creature, GameEntity* entityAttack) const override;

    //! \brief Never used without a target.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override
    { return false; }

    //! \brief Sets every enemy creature in the cone towards the target on fire.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override;

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossFireCone* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the fire to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Length of the cone in tiles
    double mRangeMax;
    //! \brief Width of the cone in degrees
    double mWidthDegrees;
    //! \brief Seconds the creatures in the cone burn
    double mBurnSeconds;
    //! \brief Share of the strike damage of the boss burnt per second
    double mStrikeShare;
    //! \brief Seconds the mouth effect is shown
    double mEffectSeconds;
};

//! \brief Endless monologue (BossMonologue): used only while an enemy creature is within the radius; for
//! DurationSeconds no enemy creature within the radius around the boss can use spells, heals or special attacks
//! (CreatureEffectMonologue on the boss). The boss plays the clip Monologue.
//! Line: Cooldown Warmup ManaCost LevelMin Radius DurationSeconds.
class CreatureSkillBossMonologue : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a monologue without radius or duration.
    CreatureSkillBossMonologue() :
        mRadius(0.0),
        mDurationSeconds(0.0)
    {}

    //! \brief Returns "BossMonologue".
    virtual const std::string& getSkillName() const override;

    //! \brief Starts the monologue when an enemy creature is within the radius.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override;

    //! \brief Never used against a target.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override
    { return false; }

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossMonologue* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the monologue to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Radius in tiles around the boss
    double mRadius;
    //! \brief Seconds the monologue lasts
    double mDurationSeconds;
};

//! \brief Letzter Wille (BossFear): used only while an enemy creature is within the radius; the boss reads out his will
//! and every enemy creature within the radius that is not fearless and does not flee already runs away in fear for
//! FearSeconds, as from the Fear Trap (Creature::fleeFromTile). The boss plays the clip LastWill.
//! Line: Cooldown Warmup ManaCost LevelMin Radius FearSeconds.
class CreatureSkillBossFear : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a will without radius or duration.
    CreatureSkillBossFear() :
        mRadius(0.0),
        mFearSeconds(0.0)
    {}

    //! \brief Returns "BossFear".
    virtual const std::string& getSkillName() const override;

    //! \brief Scares the enemy creatures within the radius; nothing happens without one that can be scared.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override;

    //! \brief Never used against a target.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override
    { return false; }

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossFear* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the will to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Radius in tiles around the boss
    double mRadius;
    //! \brief Seconds the enemies run away
    double mFearSeconds;
};

//! \brief Tote Hand (BossSlow): used only while an enemy creature is within the radius; every enemy creature within the
//! radius moves at SpeedFactor of its speed for DurationSeconds, as under the Slow spell (CreatureEffectSpeedChange).
//! The boss plays the clip DeadHand. Line: Cooldown Warmup ManaCost LevelMin Radius DurationSeconds SpeedFactor.
class CreatureSkillBossSlow : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a hand without radius or effect.
    CreatureSkillBossSlow() :
        mRadius(0.0),
        mDurationSeconds(0.0),
        mSpeedFactor(1.0)
    {}

    //! \brief Returns "BossSlow".
    virtual const std::string& getSkillName() const override;

    //! \brief Slows the enemy creatures within the radius; nothing happens without one.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override;

    //! \brief Never used against a target.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override
    { return false; }

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossSlow* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the hand to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Radius in tiles around the boss
    double mRadius;
    //! \brief Seconds the enemies are slowed
    double mDurationSeconds;
    //! \brief Factor on the speed of the slowed enemies (0.5 for -50 %)
    double mSpeedFactor;
};

//! \brief Erbstreit (BossTurn): one enemy creature in range takes itself for the rightful heir and fights its own side
//! for DurationSeconds: it changes to the seat of the boss with a short Defector effect (CreatureEffectDefector), which
//! gives it back to its own seat when it ends. A champion, a boss, a prisoner and a creature that is turned already are
//! no targets. The boss plays the clip Feud. Line: Cooldown Warmup ManaCost LevelMin RangeMax DurationSeconds.
class CreatureSkillBossTurn : public CreatureSkillBossAbility
{
public:
    //! \brief Creates a feud without range or duration.
    CreatureSkillBossTurn() :
        mRangeMax(0.0),
        mDurationSeconds(0.0)
    {}

    //! \brief Returns "BossTurn".
    virtual const std::string& getSkillName() const override;

    //! \brief The range on an enemy creature that may be turned, 0 for every other target.
    virtual double getRangeMax(const Creature* creature, GameEntity* entityAttack) const override;

    //! \brief Never used without a target.
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const override
    { return false; }

    //! \brief Turns the target creature to the seat of the boss for the duration.
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const override;

    //! \brief Returns a copy of the line.
    virtual CreatureSkillBossTurn* clone() const override;

    //! \brief Compares every value of both lines.
    virtual bool isEqual(const CreatureSkill& creatureSkill) const override;

    //! \brief Adds the values of the feud to the format.
    virtual void getFormatString(std::string& format) const override;
    //! \brief Writes the line.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Reads the line.
    virtual bool importFromStream(std::istream& is) override;

private:
    //! \brief Range in tiles
    double mRangeMax;
    //! \brief Seconds the target fights for the boss
    double mDurationSeconds;
};

#endif // CREATURESKILLBOSS_H
