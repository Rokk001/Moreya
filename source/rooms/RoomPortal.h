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

#ifndef ROOMPORTAL_H
#define ROOMPORTAL_H

#include "rooms/Room.h"
#include "rooms/RoomType.h"


enum class TileVisual;

class RoomPortal: public Room
{
public:
    RoomPortal(GameMap* gameMap);

    //! \brief The places of this portal for portal creatures of its owner: by the level of the research Portal of the
    //! owner (CampaignLevelRules::portalPlaces with CreaturesPerPortal of global.cfg as the places at level 1). A portal
    //! that changes its owner gives its places to the new owner at the level of the new owner.
    uint32_t getNbCreatureMaxIncrease() const;

    virtual RoomType getType() const override
    { return mRoomType; }

    void absorbRoom(Room *r) override;

    //! Room portal can be taken over by enemy workers, like any other room but the dungeon heart
    //! Room portal cannot be destroyed
    virtual bool isAttackable(Tile* tile, Seat* seat) const override
    { return false; }

    //! No seat can sell Room portals
    virtual bool canSeatSellBuilding(Seat* seat) const override
    { return false; }

    //! \brief In addition to the standard upkeep, check to see if a new creature should be spawned.
    void doUpkeep() override;

    //! \brief Creates a new creature whose class is probabalistic and adds it to the game map at the center of the portal.
    //! \brief Spawns an eligible fighter, marks it as a portal creature of its keeper (it takes a portal place) and
    //! announces its first actual class arrival.
    void spawnCreature();

    virtual bool displayTileMesh() const override
    { return true; }

    //! \brief Updates the portal position when in editor mode.
    void updateActiveSpots(GameMap* gameMap= nullptr) override;

    virtual void setupRoom(const std::string& name, Seat* seat, const std::vector<Tile*>& tiles) override;

    virtual void restoreInitialEntityState() override;

    //! \brief An own creature dropped into its portal is sacked: it leaves the dungeon
    void creatureDropped(Creature& creature) override;

    static const RoomType mRoomType;
    static const TileVisual mRoomVisual;

    
protected:
    virtual void exportToStream(std::ostream& os) const override;
    virtual bool importFromStream(std::istream& is) override;

    void destroyMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;

    //! \brief The portal changes seat as it is and starts producing for the new owner
    virtual void changeOwner(Seat* seat) override;

    void notifyActiveSpotRemoved(ActiveSpotPlace place, Tile* tile) override
    {
        // This Room keeps its building object until it is destroyed (it will be released when
        // the room is destroyed)
    }

private:
    //! \brief Stores the number of turns before spawning the next creature.
    double mSpawnCreatureCountdown;
    BuildingObject* mPortalObject;

    //! \brief Updates the portal mesh position.
    void updatePortalPosition();
};

#endif // ROOMPORTAL_H
