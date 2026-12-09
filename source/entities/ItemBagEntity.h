#ifndef ITEMBAGENTITY_H
#define ITEMBAGENTITY_H

#include "entities/RenderedMovableEntity.h"
#include "entities/ItemInstance.h"
#include "rooms/RoomType.h"

//! \brief One unstacked item or potion lying on the ground, held or carried by a worker.
class ItemBagEntity : public RenderedMovableEntity
{
public:
    //! \brief Creates a new bag and takes ownership of the contained instance.
    ItemBagEntity(GameMap* map, std::unique_ptr<ItemInstance> item);
    //! \brief Creates a bag ready to read from a save or network packet.
    explicit ItemBagEntity(GameMap* map);
    //! \brief Releases an Epic only when the contained instance permanently leaves the map.
    ~ItemBagEntity() override;
    //! \brief Returns the appended item-bag entity type.
    GameEntityType getObjectType() const override;
    //! \brief Returns the contained instance, or null after a completed ownership transfer.
    ItemInstance* getItem() { return mItem.get(); }
    //! \brief Returns the immutable contained instance.
    const ItemInstance* getItem() const { return mItem.get(); }
    //! \brief Reports successful shelf delivery, independently of the book's floor tile.
    bool isResearchBookShelved() const { return mResearchBookShelved; }
    //! \brief Marks a research book after the library has confirmed arrival and placed it.
    void markResearchBookShelved() { mResearchBookShelved = mItem != nullptr && mItem->mGhostItem == GhostItem::researchBook; }
    //! \brief Transfers ownership without unregistering an Epic that remains on this map.
    std::unique_ptr<ItemInstance> takeItem();
    //! \brief Restores an unaccepted gift to this same bag without changing Epic ownership.
    void restoreItem(std::unique_ptr<ItemInstance> item) { mItem = std::move(item); }
    //! \brief Ages ground bags and claims treasury ownership; successful transfers remove consumed bags.
    void doUpkeep() override;
    //! \brief Returns the mesh of a crystal or ghost room good, or an empty name for the ordinary bag mesh.
    static std::string getSpecialMesh(const ItemInstance& item);
    //! \brief Returns the room type where a worker brings this item to be used (merchant for ordinary items).
    static RoomType getUseRoomType(const ItemInstance& item);
    //! \brief True when a reachable room of the carrier's keeper where the item is used takes it now.
    bool isWantedByUseRoom(Creature& carrier);
    //! \brief Allows the owning keeper to pick up visible bags except sealed merchant goods.
    bool tryPickup(Seat* seat) override;
    //! \brief Allows dropping onto any visible non-solid tile.
    bool tryDrop(Seat* seat, Tile* tile) override;
    //! \brief Removes shelf delivery state when the keeper takes the bag into the hand.
    void pickup() override;
    //! \brief Places a dropped bag; Player offers its gift after notifying the drop to clients.
    void drop(const Ogre::Vector3& position) override;
    //! \brief Makes old ground bags carryable while leaving treasury storage in place unless a merchant wants it.
    EntityCarryType getEntityCarryType(Creature* carrier) override;
    //! \brief Removes a worker's carried bag from its previous tile.
    void notifyEntityCarryOn(Creature* carrier) override;
    //! \brief Places a delivered bag back on its destination tile.
    void notifyEntityCarryOff(const Ogre::Vector3& position) override;
    //! \brief Reads a fully owned bag from a level or save.
    static ItemBagEntity* loadFromStream(GameMap* map, std::istream& stream);
    //! \brief Reads a client bag from its entity packet.
    static ItemBagEntity* loadFromPacket(GameMap* map, ODPacket& packet);
    //! \brief Writes the base entity fields followed by the contained instance.
    void exportToStream(std::ostream& stream) const override;
    //! \brief Reads one contained instance or a random-quality level token; RandomCommon of a campaign level holds a
    //! Common weapon or armour piece for a keeper creature type of the level (GameMap::rollLevelLootItem).
    bool importFromStream(std::istream& stream) override;
    //! \brief Sends the complete item so hover and keeper-hand views share its rolled values.
    void exportToPacket(ODPacket& packet, const Seat* seat) const override;
    //! \brief Receives the complete contained instance.
    void importFromPacket(ODPacket& packet) override;
    //! \brief True for a bag of the level file that nobody took yet: its name counts for the level script condition
    //! lootbag found.
    bool isLevelBag() const { return mLevelBag; }
    //! \brief Records for the level script that the seat took a bag of the level file (hand, worker or creature); a
    //! bag counts only once.
    void notifyTakenBy(const Seat* seat);
protected:
    //! \brief Creates the bag mesh with its quality tint and optional merchant seal.
    void createMeshLocal(NodeType type = NodeType::MTILES_NODE) override;
private:
    //! \brief The owned instance and number of turns it has remained on the floor.
    std::unique_ptr<ItemInstance> mItem;
    uint32_t mIdleTurns;
    //! \brief True only after confirmed library delivery; floor releases clear it.
    bool mResearchBookShelved;
    //! \brief True for a bag of the level file nobody took yet.
    bool mLevelBag;
};

#endif
