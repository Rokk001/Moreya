#include "entities/ItemBagEntity.h"

#include "entities/Creature.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "game/Campaign.h"
#include "game/ItemDrops.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "network/ODPacket.h"
#include "render/RenderManager.h"
#include "rooms/Room.h"
#include "rooms/RoomGhostRoom.h"
#include "rooms/RoomLibrary.h"
#include "rooms/RoomType.h"
#include "utils/ConfigManager.h"
#include "utils/Random.h"

#include <istream>
#include <ostream>

namespace
{
//! The prefix of a level bag nobody took yet in a saved game
const std::string LEVEL_BAG_TOKEN = "LevelBag";
// Meshes of the ghost room goods. The research book keeps the look of today's Grimoire and the level crystal is today's
// soul crystal.
const std::string ECTOPLASM_MESH = "Ectoplasm";
const std::string MANA_CRYSTAL_MESH = "ManaCrystal";
const std::string RESEARCH_BOOK_MESH = "Grimoire";
const std::string LEVEL_CRYSTAL_MESH = "SoulCrystal";
}

//! \brief Names the own mesh of crystals and ghost room goods; ordinary items use the tinted bag.
std::string ItemBagEntity::getSpecialMesh(const ItemInstance& item)
{
    if(item.mSoulCrystal) return LEVEL_CRYSTAL_MESH;
    switch(item.mGhostItem)
    {
        case GhostItem::ectoplasm: return ECTOPLASM_MESH;
        case GhostItem::manaCrystal: return MANA_CRYSTAL_MESH;
        case GhostItem::researchBook: return RESEARCH_BOOK_MESH;
        default: return std::string();
    }
}

//! \brief Ectoplasm goes to a ghost room, a mana crystal to the heart, a book to a library, all else to the merchant.
RoomType ItemBagEntity::getUseRoomType(const ItemInstance& item)
{
    switch(item.mGhostItem)
    {
        case GhostItem::ectoplasm: return RoomType::ghostRoom;
        case GhostItem::manaCrystal: return RoomType::dungeonTemple;
        case GhostItem::researchBook: return RoomType::library;
        default: return RoomType::merchant;
    }
}

//! \brief Checks the rooms of the use type of the carrier's keeper that take the bag now and can be reached.
bool ItemBagEntity::isWantedByUseRoom(Creature& carrier)
{
    Tile* tile = getPositionTile();
    if(mItem.get() == nullptr || tile == nullptr)
        return false;
    for(Room* room : getGameMap()->getRoomsByTypeAndSeat(getUseRoomType(*mItem), carrier.getSeat()))
    {
        if(room->hasCarryEntitySpot(this) && room->getCoveredTile(0) != nullptr &&
            getGameMap()->pathExists(&carrier, tile, room->getCoveredTile(0)))
            return true;
    }
    return false;
}

//! \brief Creates a crystal or ghost good mesh, or the common two-material bag for the owned instance.
ItemBagEntity::ItemBagEntity(GameMap* map, std::unique_ptr<ItemInstance> item) :
    RenderedMovableEntity(map, "ItemBag_", "ItemBag", 0.0f, false),
    mItem(std::move(item)), mIdleTurns(0), mResearchBookShelved(false), mLevelBag(false)
{
    if(mItem.get() != nullptr)
    {
        if(!getSpecialMesh(*mItem).empty()) setMeshName(getSpecialMesh(*mItem));
        map->registerEpic(*mItem);
    }
}

//! \brief Creates an empty bag for a complete saved or network record.
ItemBagEntity::ItemBagEntity(GameMap* map) : RenderedMovableEntity(map), mIdleTurns(0), mResearchBookShelved(false),
    mLevelBag(false) {}

//! \brief Releases the bag; its item goes with it.
ItemBagEntity::~ItemBagEntity()
{
}

//! \brief Returns the appended entity type.
GameEntityType ItemBagEntity::getObjectType() const { return GameEntityType::itemBagEntity; }

//! \brief Transfers the live instance to another holder on the same map.
std::unique_ptr<ItemInstance> ItemBagEntity::takeItem() { return std::move(mItem); }

//! \brief Ages ground bags and claims treasury ownership; item transfers own consumed-bag removal.
void ItemBagEntity::doUpkeep()
{
    if(!getIsOnMap())
        return;
    ++mIdleTurns;
    Tile* tile = getPositionTile();
    Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
    if(room != nullptr && room->getType() == RoomType::treasury)
        setSeat(room->getSeat());
}

//! \brief Sealed goods cannot enter the keeper's hand; an owned bag must be visible.
bool ItemBagEntity::tryPickup(Seat* seat)
{
    if(mItem.get() == nullptr || mItem->mMerchantGoods || !getIsOnMap() || seat == nullptr)
        return false;
    Tile* tile = getPositionTile();
    return tile != nullptr && (getGameMap()->isInEditorMode() ||
        (getSeat() == seat && seat->hasVisionOnTile(tile)));
}

//! \brief Tests the same visible, non-solid ground rule for every bag drop.
bool ItemBagEntity::tryDrop(Seat* seat, Tile* tile)
{
    return seat != nullptr && tile != nullptr && !tile->isFullTile() &&
        (getGameMap()->isInEditorMode() || seat->hasVisionOnTile(tile));
}

//! \brief Takes a bag out of shelf storage before removing its ground occupancy.
void ItemBagEntity::pickup()
{
    mResearchBookShelved = false;
    RenderedMovableEntity::pickup();
}

//! \brief Places a floor bag before Player sends its drop notification and offers any keeper gift.
void ItemBagEntity::drop(const Ogre::Vector3& position)
{
    mResearchBookShelved = false;
    RenderedMovableEntity::drop(position);
    mIdleTurns = 0;
}

//! \brief Workers move old bags to their use room first and otherwise leave treasury storage undisturbed.
//! Ectoplasm, mana crystals and research books, and every ghost good in a ghost room, are carried at once, except
//! ectoplasm waiting in front of its busy apparatus and research books already on library shelves.
EntityCarryType ItemBagEntity::getEntityCarryType(Creature* carrier)
{
    if(carrier == nullptr || mItem.get() == nullptr || !getIsOnMap() || getCarryLock(*carrier))
        return EntityCarryType::notCarryable;
    Tile* tile = getPositionTile();
    Room* storage = tile == nullptr ? nullptr : tile->getCoveringRoom();
    const bool inGhostRoom = storage != nullptr && storage->getType() == RoomType::ghostRoom;
    // Ectoplasm waiting in front of its busy apparatus stays lying until the apparatus takes it in (decision 813)
    if(inGhostRoom && mItem->mGhostItem == GhostItem::ectoplasm && static_cast<RoomGhostRoom*>(storage)->isWaitingEctoplasm(*this))
        return EntityCarryType::notCarryable;
    const uint32_t idleLimit = static_cast<uint32_t>(ConfigManager::getSingleton().getItemSetting("ItemDrops", "ItemBagIdleTurns"));
    if(mIdleTurns < idleLimit && mItem->mGhostItem == GhostItem::none && !(mItem->mSoulCrystal && inGhostRoom))
        return EntityCarryType::notCarryable;
    // A successfully delivered research book on a library shelf stays until a researcher opens it
    if(mItem->mGhostItem == GhostItem::researchBook && storage != nullptr && storage->getType() == RoomType::library)
    {
        if(isResearchBookShelved() && static_cast<RoomLibrary*>(storage)->isBookshelfTile(tile))
            return EntityCarryType::notCarryable;
    }
    if((mItem->mMerchantGoods || (storage != nullptr && storage->getType() == RoomType::treasury)) && !isWantedByUseRoom(*carrier))
        return EntityCarryType::notCarryable;
    return EntityCarryType::itemBag;
}

//! \brief Clears shelf delivery and removes ground occupancy while a worker carries this bag; a bag of the level file
//! counts as found by the worker's keeper.
void ItemBagEntity::notifyEntityCarryOn(Creature* carrier)
{
    mResearchBookShelved = false;
    if(carrier != nullptr)
        notifyTakenBy(carrier->getSeat());
    removeEntityFromPositionTile();
}
//! \brief Releases a floor bag; the library separately confirms successful shelf delivery.
void ItemBagEntity::notifyEntityCarryOff(const Ogre::Vector3& position)
{
    mResearchBookShelved = false;
    setPosition(position); addEntityToPositionTile();
}

//! \brief Reads and registers a bag only after a complete level record was parsed.
ItemBagEntity* ItemBagEntity::loadFromStream(GameMap* map, std::istream& stream)
{
    std::unique_ptr<ItemBagEntity> bag(new ItemBagEntity(map));
    if(!bag->importFromStream(stream))
        return nullptr;
    return bag.release();
}

//! \brief Creates the client's representation from the authoritative instance payload.
ItemBagEntity* ItemBagEntity::loadFromPacket(GameMap* map, ODPacket& packet)
{
    ItemBagEntity* bag = new ItemBagEntity(map);
    bag->importFromPacket(packet);
    return bag;
}

//! \brief Writes placement, the mark of a level bag nobody took yet (saved games), an optional shelf-delivery prefix
//! and the contained instance.
void ItemBagEntity::exportToStream(std::ostream& stream) const
{
    RenderedMovableEntity::exportToStream(stream);
    if(isLevelBag() && getGameMap()->isServerGameMap() && !getGameMap()->isInEditorMode())
        stream << LEVEL_BAG_TOKEN << " ";
    if(mResearchBookShelved)
        stream << "ShelvedResearchBook ";
    mItem->exportToStream(stream);
}

//! \brief Reads delivery state and an instance; legacy unmarked books remain recoverable floor goods. RandomCommon of a
//! campaign level is rolled for the keeper creature types of the level; every bag of a level file is a level bag.
bool ItemBagEntity::importFromStream(std::istream& stream)
{
    if(!RenderedMovableEntity::importFromStream(stream))
        return false;
    std::string id;
    if(!(stream >> id))
        return false;
    // A saved game marks a level bag nobody took yet; in a level file every bag is one
    if(id == LEVEL_BAG_TOKEN)
    {
        mLevelBag = true;
        if(!(stream >> id))
            return false;
    }
    else if(!getGameMap()->isInEditorMode() && (getGameMap()->getSavedTurnNumber() == 0))
        mLevelBag = true;
    mResearchBookShelved = id == "ShelvedResearchBook";
    if(mResearchBookShelved && !(stream >> id))
        return false;
    const bool randomBag = id == "RandomEpic" || id == "RandomRare" || id == "RandomCommon";
    // A loot bag of a campaign level (RandomCommon) holds a Common weapon or armour piece for a keeper creature type
    // of the level, rolled again at every start of the level; skirmish and multiplayer maps keep their rule
    const bool campaignLootBag = (id == "RandomCommon") && !getGameMap()->isInEditorMode() &&
        getGameMap()->isServerGameMap() && Campaign::getSingleton().isActive();
    if(campaignLootBag)
        mItem = getGameMap()->rollLevelLootItem();
    // A random item bag of a map holds one of the three ghost products instead of its item with GhostProductBoxChance
    else if(randomBag && !getGameMap()->isInEditorMode() &&
        Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getRoomConfigDouble("GhostProductBoxChance"))
        mItem = ItemDrops::randomGhostProduct(Random::Double(0.0, 1.0));
    else if(id == "RandomEpic") mItem = getGameMap()->rollItem(Quality::epic);
    else if(id == "RandomRare") mItem = getGameMap()->rollItem(Quality::rare);
    else if(id == "RandomCommon") mItem = getGameMap()->rollItem(Quality::common);
    else
    {
        mItem.reset(new ItemInstance);
        if(!mItem->importFromStream(stream, id))
            return false;
    }
    if(mItem.get() == nullptr)
        return false;
    if(mResearchBookShelved && mItem->mGhostItem != GhostItem::researchBook)
        return false;
    if(!getSpecialMesh(*mItem).empty()) setMeshName(getSpecialMesh(*mItem));
    getGameMap()->registerEpic(*mItem);
    return true;
}

//! \brief Sends the complete contained item and its confirmed shelf state after placement.
void ItemBagEntity::exportToPacket(ODPacket& packet, const Seat* seat) const
{
    RenderedMovableEntity::exportToPacket(packet, seat);
    mItem->exportToPacket(packet);
    packet << mResearchBookShelved;
}

//! \brief Reads the client copy's contained instance and confirmed shelf state.
void ItemBagEntity::importFromPacket(ODPacket& packet)
{
    RenderedMovableEntity::importFromPacket(packet);
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    if(item->importFromPacket(packet))
    {
        mItem = std::move(item);
        packet >> mResearchBookShelved;
        if(!getSpecialMesh(*mItem).empty()) setMeshName(getSpecialMesh(*mItem));
    }
}

//! \brief Creates the contained item mesh and applies tint and seals only to ordinary bags.
void ItemBagEntity::createMeshLocal(NodeType type)
{
    RenderedMovableEntity::createMeshLocal(type);
    if(!getIsOnServerMap() && mItem.get() != nullptr && getSpecialMesh(*mItem).empty())
        RenderManager::getSingleton().rrRefreshItemBag(this);
}

//! \brief Hands the name of a bag of the level file to the level script once, then it is an ordinary bag.
void ItemBagEntity::notifyTakenBy(const Seat* seat)
{
    if(!isLevelBag() || (seat == nullptr) || !getGameMap()->isServerGameMap() || getGameMap()->isInEditorMode())
        return;
    getGameMap()->getLevelScript().observeBagFound(seat->getId(), getName());
    mLevelBag = false;
}