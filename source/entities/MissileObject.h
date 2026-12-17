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

#ifndef MISSILEOBJECT_H
#define MISSILEOBJECT_H

#include "entities/RenderedMovableEntity.h"

#include <string>
#include <iosfwd>

class Building;
class Creature;
class Room;
class GameMap;
class Tile;
class ODPacket;

enum class MissileObjectType
{
    oneHit,
    boulder,
    blast,
    stone,
    //! \brief The bomb a creature throws with its Explosion skill (look only). Appended last: saved numbers stay
    skillBomb,
    //! \brief The javelin a creature throws with its MissileLaunch skill (key ThrownJavelin). Appended last: saved
    //! numbers stay
    thrownJavelin
};

ODPacket& operator<<(ODPacket& os, const MissileObjectType& rot);
ODPacket& operator>>(ODPacket& is, MissileObjectType& rot);
std::ostream& operator<<(std::ostream& os, const MissileObjectType& rot);
std::istream& operator>>(std::istream& is, MissileObjectType& rot);

//! \brief Moves a projectile and preserves explicit creature-shot provenance across saves.
class MissileObject: public RenderedMovableEntity, public GameEntityListener
{
public:
    //! If the missile is sent against a building, tileBuildingTarget should contain it. If the tile is reached,
    //! the building will be damaged. If the target is not a building, tileBuildingTarget should be nullptr
    //! \brief Creates a missile; creature-shot provenance is assigned by the launching skill.
    MissileObject(GameMap* gameMap, Seat* seat, const std::string& senderName, const std::string& meshName,
        const Ogre::Vector3& direction, double speed, GameEntity* entityTarget, bool damageAllies, bool koEnemyCreature);
    //! \brief Creates a missile with unknown origin for legacy saves and client packets.
    MissileObject(GameMap* gameMap);

    virtual ~MissileObject();

    //! \brief Moves the missile for one turn. A target or creature is hit once, and the flight ends on the tile of the hit.
    virtual void doUpkeep() override;

    /*! brief Function called when the missile hits a wall. If it returns true, the missile direction
     * will be set to nextDirection.
     * If it returns false, the missile will be destroyed
     */
    virtual bool wallHitNextDirection(const Ogre::Vector3& actDirection, Tile* tile, Ogre::Vector3& nextDirection)
    { return false; }

    /*! brief Function called when the missile hits a creature. If it returns true, the missile continues
     * If it returns false, the missile will be destroyed
     */
    virtual bool hitCreature(Tile* tile, GameEntity* entity)
    { return false; }

    /*! brief Function called when the missile hits the target entity. After returning, the missile will be destroyed
     */
    virtual void hitTargetEntity(Tile* tile, GameEntity* entityTarget)
    {}

    /*! \brief Function called for each tile on the path of the missile. If it returns true, the missile stops
     * on that tile
     */
    virtual bool stopsOnTile(Tile* tile)
    { return false; }

    //! \brief A missile that stays on the map once it stopped (it is not destroyed) and can be launched again
    virtual bool staysWhenStopped() const
    { return false; }

    //! \brief Sends a missile that stopped on its way again
    //! \param direction The direction the missile flies in
    //! \param speed The speed in tiles per turn
    void launch(const Ogre::Vector3& direction, double speed);

    virtual GameEntityType getObjectType() const override;

    virtual double getMoveSpeed() const override
    { return mSpeed; }

    virtual MissileObjectType getMissileType() const = 0;

    virtual std::string getListenerName() const override
    { return getName(); }

    virtual bool notifyDead(GameEntity* entity) override;
    virtual bool notifyRemovedFromGameMap(GameEntity* entity) override;
    virtual bool notifyPickedUp(GameEntity* entity) override;
    virtual bool notifyDropped(GameEntity* entity) override;

    //! \brief Records creature origin and possession at launch, independently of later shooter lifetime.
    void setCreatureShot(bool possessed) { mCreatureShot = true; mPossessedShot = possessed; }
    //! \brief True only when a creature skill explicitly supplied the saved launch origin.
    bool isCreatureShot() const { return mCreatureShot; }
    //! \brief True when the creature was possessed when this projectile was launched.
    bool isPossessedShot() const { return mCreatureShot && mPossessedShot; }

    bool getKoEnemyCreature() const
    { return mKoEnemyCreature; }

    static std::string getMissileObjectStreamFormat();

    static MissileObject* getMissileObjectFromStream(GameMap* gameMap, std::istream& is);
    static MissileObject* getMissileObjectFromPacket(GameMap* gameMap, ODPacket& is);
protected:
    //! \brief Called each turn before the missile moves. A missile that follows its target sets its new direction here
    virtual void updateDirection()
    {}

    //! \brief Called once when the missile stopped while moving (after a hit as well). Nothing by default
    virtual void missileStopped()
    {}

    //! \brief The entity the missile was aimed at, nullptr if it has no target
    GameEntity* getEntityTarget() const
    { return mEntityTarget; }

    //! \brief Changes the flight direction of the missile, used by missiles that follow their target
    void setDirection(const Ogre::Vector3& direction)
    { mDirection = direction; }

    //! \brief Changes the speed of the missile in tiles per turn
    void setSpeed(double speed)
    { mSpeed = speed; }

    //! \brief The missile stops where it is: it is destroyed once it does not move any more, except if it stays
    void stopMissile()
    { mIsMissileAlive = false; }

    virtual void exportHeadersToStream(std::ostream& os) const override;
    virtual void exportHeadersToPacket(ODPacket& os) const override;
    //! \brief Saves missile state and optional creature-shot origin before subtype data.
    void exportToStream(std::ostream& os) const override;
    //! \brief Loads optional shot origin; legacy data without it remains explicitly unknown.
    bool importFromStream(std::istream& is) override;
    void exportToPacket(ODPacket& os, const Seat* seat) const override;
    void importFromPacket(ODPacket& is) override;

private:
    bool computeDestination(const Ogre::Vector3& position, double moveDist, const Ogre::Vector3& direction,
        Ogre::Vector3& destination, std::list<Tile*>& tiles);
    Ogre::Vector3 mDirection;
    bool mIsMissileAlive;
    GameEntity* mEntityTarget;
    bool mDamageAllies;
    bool mKoEnemyCreature;
    double mSpeed;
    bool mCreatureShot;
    bool mPossessedShot;
};

#endif // MISSILEOBJECT_H
