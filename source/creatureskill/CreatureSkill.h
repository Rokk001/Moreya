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

#ifndef CREATURESKILL_H
#define CREATURESKILL_H

#include "creatureskill/CreatureSkillTree.h"

#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

class Creature;
class CreatureEffect;
class GameEntity;
class GameMap;
class Tile;

//! \brief Defines the skills the creatures can use in game. Note that the CreatureSkill
//! belongs to the creature definition. Thus, all its functions are shared and should be const
class CreatureSkill
{
public:
    // Constructors
    CreatureSkill() :
        mCooldownNbTurns(0),
        mWarmupNbTurns(0),
        mTreeManaCost(0.0)
    {}

    virtual ~CreatureSkill()
    {}

    virtual const std::string& getSkillName() const = 0;

    inline uint32_t getCooldownNbTurns() const
    { return mCooldownNbTurns; }

    inline uint32_t getWarmupNbTurns() const
    { return mWarmupNbTurns; }

    //! \brief returns true is the required needs (like level) are met for the given
    //! creature. false otherwise
    virtual bool canBeUsedBy(const Creature* creature) const = 0;

    //! \brief To check if it can attack, the creature needs to know the range it can reach.
    //! This function returns the max range which the creature can use. It can return 0 if
    //! no range
    virtual double getRangeMax(const Creature* creature, GameEntity* entityAttack) const
    { return 0; }

    //! \brief Tries to use the skill during support (at beginning of each turn).
    //! Note that every skill is tested for support at the beginning of each turn
    //! Returns true if the skill was used and false otherwise
    virtual bool tryUseSupport(GameMap& gameMap, Creature* creature) const = 0;

    //! \brief Tries to launch the skill. Returns true if the skill could be used.
    //! Note that only one skill can be launched at each turn. That means that the
    //! skill order matters as the first one is more likely to be used than the others
    //! Returns true if the skill was used and false otherwise
    virtual bool tryUseFight(GameMap& gameMap, Creature* creature, float range,
        GameEntity* attackedObject, Tile* attackedTile, bool ko, bool notifyPlayerIfHit) const = 0;

    //! \brief returns a new instance of the given creature skill. That is needed to
    //! duplicate CreatureDefinition class
    virtual CreatureSkill* clone() const = 0;

    virtual bool isEqual(const CreatureSkill& creatureSkill) const;

    //! \brief Returns the format string (including specific additional parameters)
    virtual void getFormatString(std::string& format) const;

    //! \brief Marks the skill as the active skill of a skill tree entry of the creature that owns it. Skills made
    //! from the skill tree are created per creature and rank; they are not part of the creature definition.
    //! \param id The id of the skill tree entry (e.g. BLK_C3 or T4_Orc).
    //! \param manaCost The mana cost of the rank (before the manacost% passives).
    inline void setTreeSkill(const std::string& id, double manaCost)
    {
        mTreeSkillId = id;
        mTreeManaCost = manaCost;
    }

    //! \brief True when the skill was made from a skill tree entry (see setTreeSkill).
    inline bool isTreeSkill() const
    { return !mTreeSkillId.empty(); }

    //! \brief Returns the id of the skill tree entry the skill was made from (empty for a line of the definition).
    inline const std::string& getTreeSkillId() const
    { return mTreeSkillId; }

    //! \brief Returns the mana cost of a skill made from a skill tree entry (0 for every other skill).
    inline double getTreeManaCost() const
    { return mTreeManaCost; }

    //! \brief The mana one use of a skill line costs by its own line (an ability of a boss, paid from the mana of its
    //! keeper); 0 for every other line, whose cost follows Creature::getSkillManaCost.
    virtual double getLineManaCost() const
    { return 0.0; }

    //! \brief Gives a skill made from the skill tree the properties of its rank (Rank1, Rank3, Rank5 or the
    //! Properties of a tier 4 skill). Each property is a token with the numbers that tune it.
    void setTreeProperties(const std::vector<CreatureSkillTree::RankProperty>& properties);

    //! \brief True when the skill has the property (always false for a skill that is not from the skill tree).
    bool hasProperty(const std::string& token) const;

    //! \brief Returns the number at the given position of a property, or the fallback when the skill does not have
    //! the property or the property has fewer numbers.
    double getPropertyValue(const std::string& token, size_t index, double fallback) const;

    //! \brief Write skill data to the given stream
    virtual void exportToStream(std::ostream& os) const;
    //! \brief Read skills data. Returns true if loading is OK and false otherwise
    virtual bool importFromStream(std::istream& is);

protected:
    //! \brief Gives an effect that a skill of the skill tree creates the id of that skill, so that casting the same
    //! skill again only refreshes the running effect (other skills and spells stay separate effects).
    void tagEffect(CreatureEffect* effect) const;

private:
    uint32_t mCooldownNbTurns;
    uint32_t mWarmupNbTurns;
    //! \brief Id of the skill tree entry the skill was made from (empty when it is a line of the definition)
    std::string mTreeSkillId;
    //! \brief Mana cost of the rank of a skill tree skill
    double mTreeManaCost;
    //! \brief Properties of the rank of a skill tree skill (empty for every other skill)
    std::vector<CreatureSkillTree::RankProperty> mTreeProperties;
};

#endif // CREATURESKILL_H
