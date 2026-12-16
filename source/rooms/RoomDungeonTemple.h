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

#ifndef ROOMDUNGEONTEMPLE_H
#define ROOMDUNGEONTEMPLE_H

#include "game/BossRules.h"
#include "rooms/HeartHealthTier.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
// The treasury tile data is a complete type here so the covariant createTileData() override
// can name it.
#include "rooms/RoomTreasury.h"

enum class TileVisual;

//! \brief Owns the dungeon heart with configured health independent of its room floor.
class RoomDungeonTemple: public Room
{
public:
    RoomDungeonTemple(GameMap* gameMap);

    virtual RoomType getType() const override
    { return mRoomType; }

    //! \brief Updates the temple position when in editor mode.
    void updateActiveSpots(GameMap* gameMap = nullptr) override;

    //! \brief The dungeon heart cannot be sold.
    bool canSeatSellBuilding(Seat* seat) const override
    { return false; }

    //! \brief The floor of the heart is never a combat target. Enemies attack the heart object, see canAttackHeart.
    bool isAttackable(Tile* tile, Seat* seat) const override
    { return false; }

    //! \brief Whether the seat can attack the heart on the given tile: only seats that are not allied with the
    //! owner, only on the tile of the heart object, only while the heart has health left and never while the boss
    //! room of its seat hides it (see isHiddenByBoss).
    bool canAttackHeart(Tile* tile, Seat* seat) const;

    //! \brief Server side. True if the heart stands in the boss room that the level script marks for its seat (boss
    //! room variant A): the heart is not shown and cannot be attacked, the bosses of the seat stand in its place, their
    //! health is shown in place of its health and it falls with the last of them (see BossRules).
    bool isHiddenByBoss() const;

    //! \brief Server side. True if the heart stands in a boss room of the variant shared (the BossRoom line ends in
    //! shared, wing 3): the heart is shown beside the bosses and can be attacked, and heart and bosses share one pool of
    //! health (see BossRules).
    bool isSharedWithBoss() const;

    //! \brief Server side. The health shown to the owner in place of the heart's: the health of the bosses of the
    //! seat while they hide the heart, the shared pool while the heart shares its health with them, else the health of
    //! the heart.
    BossRules::Health getShownHealth() const;

    //! \brief Server side. A hit on a heart that shares its health with its bosses, or on one of these bosses
    //! (Creature::takeDamage): the shared pool takes the damage and the heart and every living boss of the seat keep
    //! the same share of their own maximum. Returns the damage the pool took (0 for a heart that shares nothing).
    //! \param damage The damage of the hit after the defenses.
    //! \param heartHit True for a hit on the heart (its own path reports a destroyed heart), false for a hit on a boss
    //! (an empty pool lets the heart fall here).
    double takeSharedDamage(double damage, bool heartHit);

    //! \brief The remaining health of the heart. Until the heart is hit, or when an old save has no
    //! health record of the heart, this is the remaining health of the floor tiles.
    double getHP(Tile* tile) const override;
    //! \brief The tile the heart object stands on, or null when the heart has no object (ruin).
    Tile* getHeartTile() const;
    //! \brief Configured health of an undamaged heart, independent of the number of tiles of the
    //! room and of the floor tiles' own durability.
    double getHeartMaxHP() const;
    //! \brief Health the living heart heals per second: the configured DungeonHeartHealPerSecond with the heart
    //! healing research of the owner.
    double getHeartHealPerSecond() const;
    //! \brief The factor of the heart health research of the owner (1 without the research)
    double getHeartHPFactor() const;
    //! \brief Remaining heart health divided by getHeartMaxHP(), from 0 to 1.
    double getHeartHealthFraction() const;
    double takeDamage(GameEntity* attacker, double absoluteDamage, double physicalDamage,
        double magicalDamage, double elementDamage, Tile* tileTakingDamage, bool ko) override
    { return 0.0; }

    //! \brief Reduces the health of the heart by the damage that gets through its defenses.
    //! \return The damage that was dealt. 0 if the attacker may not attack the heart.
    double takeHeartDamage(GameEntity* attacker, double absoluteDamage, double physicalDamage,
        double magicalDamage, double elementDamage, Tile* tileTakingDamage);

    //! \brief Outside the editor, the floor of a heart that still has health cannot be removed.
    bool removeCoveredTile(Tile* tile) override;

    //! \brief Releases the floor once the heart has no health left, then runs the room upkeep.
    void doUpkeep() override;

    //! \brief Saves the room and, outside the editor, the health of the heart.
    void exportToStream(std::ostream& os) const override;

    //! \brief Loads the room and the health of the heart. Old saves without a record of the heart health
    //! keep their remaining durability.
    bool importFromStream(std::istream& is) override;

    //! \brief The outer tiles of a 5x5 heart form a treasury ring, 1000 gold each.
    //! A 3x3 heart has no ring and stores no gold.
    virtual int getTotalGoldStorage() const override;
    //! \brief Returns ring gold without truncating fractional payments.
    virtual double getTotalGoldStored() const override;
    //! \brief Deposits gold in the ring while retaining fractional payments.
    //! \brief Deposits gold into the ring and reports the actual heart position for the delivery burst.
    virtual double getGoldSpaceInTile(Tile* tile) const override;
    virtual double depositGold(double gold, Tile* tile) override;
    //! \brief Withdraws ring gold while retaining fractional payments.
    virtual double withdrawGold(double gold) override;

    //! \brief Never splits the temple, so that damaged floor cannot create a second dungeon core.
    void checkForSplit() override
    {
        // Damaged floor must not create another dungeon core. Keep the original
        // room and persistent object until the whole temple is destroyed.
    }

    //! \brief The gold counted by the temple is the gold in every ring tile it has data for,
    //! which includes the tiles it has handed over, so it has to let go of theirs.
    void splitRoom(Room& newRoom, const std::vector<Tile*>& tiles) override;

    //! \brief Accepts existing temple cargo while rejecting workshop-only item boxes.
    bool hasCarryEntitySpot(GameEntity* carriedEntity) override;
    Tile* askSpotForCarriedEntity(GameEntity* carriedEntity) override;
    void notifyCarryingStateChanged(Creature* carrier, GameEntity* carriedEntity) override;
    //! \brief True for a mana crystal while the keeper's free mana is at least the crystal's mana.
    bool canBreakManaCrystal(GameEntity& carriedEntity) const;

    virtual void restoreInitialEntityState() override;

    static const RoomType mRoomType;
    static const TileVisual mRoomVisual;
    
protected:
    virtual void destroyMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;

    //! \brief Ring tiles carry the treasury gold data, like the tiles of a treasury room.
    RoomTreasuryTileData* createTileData(Tile* tile) override;

    void notifyActiveSpotRemoved(ActiveSpotPlace place, Tile* tile) override
    {
        // This Room keeps its building object until it is destroyed (they will be released when
        // the room is destroyed)
    }

private:
    //! \brief The reference of the temple object
    BuildingObject* mTempleObject;

    //! One health pool for the heart, independent of individual floor tiles.
    double mHeartHP;
    //! The factor of the heart health research that the current health was last scaled with
    double mHeartHPFactor;
    //! Share of the maximum at or below which the owner is warned that the heart is critical
    static const double HEART_CRITICAL_FRACTION;

    //! True once the critical-health warning was sent to the owner. Not saved: a reloaded
    //! game with an already critical heart warns once again at the next hit.
    bool mCriticalWarningSent;

    //! \brief The heart health tier the currently displayed mTempleObject was built for.
    HeartHealthTier mCurrentHeartTier;

    //! \brief Updates the temple mesh position.
    void updateTemplePosition();

    //! \brief The heart object tile, falling back to the room centre for tiles placed before
    //! the heart object existed.
    Tile* getRingCenterTile() const;
    //! \brief A covered tile outside the 3x3 core is part of the treasury ring.
    bool isTreasuryTile(Tile* tile) const;
    //! \brief Replaces changed ring pile meshes without hiding their previous mesh first.
    void updateTreasuryMeshesForTile(Tile* tile, RoomTreasuryTileData* roomTreasuryTileData);

    //! True when the gold of a ring tile changed and its mesh needs a refresh in doUpkeep().
    bool mGoldChanged;

    //! \brief True if the current heart object was built hidden by the boss of the seat (fully transparent).
    bool mObjectHidden;

    //! \brief True once a boss of the seat stood on the map (BossRules::heartFalls). Not saved: a living boss is seen
    //! again at the first upkeep after loading.
    bool mBossSeen;

    //! \brief True once the missing boss of a hidden heart was logged.
    bool mBossMissingLogged;

    //! \brief Lists every boss of the seat on the map with its health (a fallen one with 0 points) and counts the
    //! living ones.
    void collectBosses(uint32_t& livingBosses, std::vector<BossRules::Health>& healths) const;

    //! \brief Lets a heart hidden by the bosses of its seat fall when the last of them has fallen, and a heart that
    //! shares its health with them when the last of them has fallen or the pool is empty.
    void checkBossFall();

    //! \brief The heart falls with its bosses: it loses all its health and the owner is told (no seat destroyed it).
    void fallWithBoss();

    //! \brief True if the heart stands in the boss room the level script marks for its seat, of any variant.
    bool standsInBossRoom() const;

    //! \brief The shared pool of the heart and of the bosses of the seat; counts the living bosses.
    BossRules::Health getSharedPool(uint32_t& livingBosses) const;

    //! \brief Sets the heart and every living boss of the seat to the share of their own maximum.
    void setSharedFraction(double fraction);

    //! \brief Spreads the shared pool (with the healing since the last turn) over the heart and its bosses again.
    void syncSharedPool();

    //! \brief Computes the heart's current health tier from its health fraction.
    HeartHealthTier computeHeartHealthTier() const;

    //! \brief Returns the mesh name to use for the given heart health tier.
    static const std::string& getMeshNameForHeartTier(HeartHealthTier tier);

    //! \brief Rebuilds the temple object if the heart's health tier or its hidden state (isHiddenByBoss) changed
    //! since the last check.
    void checkHeartHealthTier();
};

#endif // ROOMDUNGEONTEMPLE_H
