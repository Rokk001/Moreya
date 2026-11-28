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

#ifndef SPELL_H
#define SPELL_H

#include "entities/RenderedMovableEntity.h"

class GameMap;
class InputManager;
class ODPacket;

enum class SpellType;

/*! \class Spell
 *  \brief Defines a spell. To be usable in game, a spell must register by creating a global class SpellManagerRegister.
 *         A Spell have to have the following static functions (otherwise, it won't be registrable):
 *         - checkSpellCast
 *         - castSpell
 *         - getSpellFromStream
 *         - getSpellFromPacket
 */
class Spell : public RenderedMovableEntity
{
public:
    Spell(GameMap* gameMap, const std::string& baseName, const std::string& meshName, Ogre::Real rotationAngle,
        double nbTurns);
    virtual ~Spell()
    {}

    virtual GameEntityType getObjectType() const override;

    virtual SpellType getSpellType() const = 0;

    virtual void addToGameMap(GameMap* gameMap = nullptr) override;
    virtual void removeFromGameMap(GameMap* gameMap = nullptr) override;

    //! \brief Some spells can be cast where the caster do not have vision. In this case, we
    //! want him and his allies to see the spell even if they don't have vision on the tile
    //! where the spell is
    virtual void notifySeatsWithVision(const std::vector<Seat*>& seats, NodeType nt = NodeType::MTILES_NODE ) override;

    virtual void doUpkeep() override;

    //! \brief Computes the visible tiles and tags them to know which are visible
    virtual void computeVisibleTiles()
    {}

    static void fireSpellSound(Tile& tile, const std::string& soundFamily);

    //! \brief Tells the clients that see the tile to show the cosmetic effect of the given name
    //! (see config/roomAmbienceSpells.cfg) and, if soundFamily is not empty, to play the sound of
    //! the family "Spells/<soundFamily>". Reports enemy casts to AI seats with vision when the caster is given.
    //! An empty effect name sends no look, only the sound and the report to the AI seats.
    static void fireSpellEffect(Tile& tile, const std::string& effectName, const std::string& soundFamily,
        GameMap* gameMap = nullptr, const Seat* caster = nullptr);

    //! The prefix of the sound family under which a cosmetic spell effect travels to the clients (the clients show
    //! the effect and do not look for a sound)
    static const std::string SPELL_EFFECT_PREFIX;
    //! The name of the effect that makes the keeper's hand throw a spark (sent to the caster of an accepted spell)
    static const std::string HAND_CAST_EFFECT_NAME;

    static std::string getSpellStreamFormat();

    //! \brief Saves a remaining lifetime for call-to-war and eye spells.
    void exportToStream(std::ostream& os) const override;
    //! \brief Restores an optional remaining lifetime while accepting older spell records.
    bool importFromStream(std::istream& is) override;

protected:
    void setDuration(double turns)
    { mNbTurns = turns; }

    /*! \brief Exports the headers needed to recreate the Spell. It allows to extend Spells as much as wanted.
     * The content of the Spell will be exported by exportToPacket.
     */
    virtual void exportHeadersToStream(std::ostream& os) const override;
    virtual void exportHeadersToPacket(ODPacket& os) const override;

    //! \brief The cursor hint to cast a spell: its name and the price, in the chosen language
    static std::string formatCastSpell(SpellType type, uint32_t price);

    //! \brief Client side. Plays the keeper line that the mana is not enough when the player confirmed the cast; while
    //! the hand only points, the red text alone tells it.
    static void playNotEnoughManaLine(const InputManager& inputManager);

    //! \brief Server side. True if the seat sees the tile now: the tile lists it among the seats with vision.
    //! \param tile The tile of the target.
    //! \param seat The seat of the caster.
    static bool isTileSeenBy(Tile& tile, const Seat* seat);

private:
    //! \brief Number of turns the spell should be displayed before automatic deletion.
    //! If < 0, the Spell will not be removed automatically
    double mNbTurns;
};

#endif // SPELL_H
