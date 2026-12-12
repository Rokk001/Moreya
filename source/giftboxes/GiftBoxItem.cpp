#include "giftboxes/GiftBoxItem.h"

#include "entities/Creature.h"
#include "entities/Tile.h"
#include "game/Campaign.h"
#include "game/ItemDrops.h"
#include "giftboxes/ChestRules.h"
#include "game/Seat.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
#include "network/ODPacket.h"
#include "render/RenderManager.h"

#include <istream>
#include <ostream>
#include <sstream>

namespace
{
//! The prefix of a chest of the level file that is not opened yet in a saved game
const std::string LEVEL_CHEST_TOKEN = "LevelChest";
}

//! \brief Creates a deferred random box or resolves the explicitly supplied item instance.
GiftBoxItem::GiftBoxItem(GameMap* map, const std::string& content) :
    GiftBoxEntity(map, "ItemBox_", "MysteryBox", GiftBoxType::item)
{
    if(content == "RandomEpic" || content == "RandomRare" || content == "RandomCommon")
        mRandomQuality = content;
    else
        mItem = ItemDrops::resolve(*map, content);
}

//! \brief Creates a saved item box while retaining its appended type.
GiftBoxItem::GiftBoxItem(GameMap* map) : GiftBoxEntity(map, GiftBoxType::item) {}

//! \brief Releases the box; its item goes with it.
GiftBoxItem::~GiftBoxItem()
{
}

//! \brief Treats unresolved random boxes as their requested quality for research gates.
Quality GiftBoxItem::getItemQuality() const
{
    if(!getIsOnServerMap()) return mClientQuality;
    if(mItem.get() != nullptr) return mItem->mQuality;
    if(mRandomQuality == "RandomEpic") return Quality::epic;
    if(mRandomQuality == "RandomRare") return Quality::rare;
    return Quality::common;
}

//! \brief Allows ordinary boxes immediately and requires the specified researched tools for Rare or Epic
//! (ChestRules::canOpen).
bool GiftBoxItem::canCrack(const Seat& seat) const
{
    return ChestRules::canOpen(getItemQuality(), seat.isSkillDone(SkillType::trapFineTools),
        seat.isSkillDone(SkillType::trapMasterTools));
}

//! \brief Resolves random content only when cracking, respecting map-wide Epic uniqueness. A chest of a campaign level
//! with RandomCommon holds a Common weapon or armour piece for a keeper creature type of the level, rolled when it is
//! opened, so every play of the level rolls it anew (the roll of the wing 1 loot bags, GameMap::rollLevelLootItem).
std::unique_ptr<ItemInstance> GiftBoxItem::crack()
{
    if(mItem.get() == nullptr)
    {
        const bool campaignLevel = getGameMap()->isServerGameMap() && !getGameMap()->isInEditorMode() &&
            Campaign::getSingleton().isActive();
        if(ChestRules::rollsForLevelCreatures(mRandomQuality, campaignLevel))
            mItem = getGameMap()->rollLevelLootItem();
        else
            mItem = ItemDrops::resolve(*getGameMap(), mRandomQuality);
    }
    mRandomQuality.clear();
    return std::move(mItem);
}

//! \brief Leaves stored boxes alone until an eligible own workshop has space for them; a box already in an own
//! Workshop that cracks it is where it belongs.
EntityCarryType GiftBoxItem::getEntityCarryType(Creature* carrier)
{
    if(carrier == nullptr || !getIsOnMap())
        return EntityCarryType::notCarryable;
    Tile* tile = getPositionTile();
    Room* storage = tile == nullptr ? nullptr : tile->getCoveringRoom();
    if(storage != nullptr && storage->getType() == RoomType::workshop && storage->getSeat() == carrier->getSeat() &&
       carrier->getSeat() != nullptr && canCrack(*carrier->getSeat()))
        return EntityCarryType::notCarryable;
    if(storage != nullptr && storage->getType() == RoomType::treasury)
    {
        for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::workshop, carrier->getSeat()))
            if(room->hasCarryEntitySpot(this) && room->getCoveredTile(0) != nullptr &&
                getGameMap()->pathExists(carrier, tile, room->getCoveredTile(0))) return EntityCarryType::giftBox;
        return EntityCarryType::notCarryable;
    }
    return EntityCarryType::giftBox;
}

//! \brief The editor takes every box; in the game the keeper takes a box he sees on open ground that lies in no room of
//! another keeper.
bool GiftBoxItem::tryPickup(Seat* seat)
{
    if(!getIsOnMap() || seat == nullptr)
        return false;
    if(getGameMap()->isInEditorMode())
        return GiftBoxEntity::tryPickup(seat);
    Tile* tile = getPositionTile();
    if(tile == nullptr || tile->isFullTile() || !seat->hasVisionOnTile(tile))
        return false;
    // A box in the Workshop or Treasury of another keeper stays his
    Room* room = tile->getCoveringRoom();
    return room == nullptr || room->getSeat() == nullptr || room->getSeat() == seat;
}

//! \brief Tests the visible, non-solid ground rule of the hand in the game and the editor's own rule in the editor.
bool GiftBoxItem::tryDrop(Seat* seat, Tile* tile)
{
    if(seat == nullptr || tile == nullptr)
        return false;
    if(getGameMap()->isInEditorMode())
        return GiftBoxEntity::tryDrop(seat, tile);
    return !tile->isFullTile() && seat->hasVisionOnTile(tile);
}

//! \brief Writes the fixed instance or deferred token following the standard gift-box placement; a saved game marks a
//! chest of the level file that is not opened yet.
void GiftBoxItem::exportToStream(std::ostream& stream) const
{
    GiftBoxEntity::exportToStream(stream);
    if(mLevelChest && getGameMap()->isServerGameMap() && !getGameMap()->isInEditorMode())
        stream << LEVEL_CHEST_TOKEN << " ";
    if(mItem.get() != nullptr) mItem->exportToStream(stream);
    else stream << mRandomQuality;
}

//! \brief Reads one saved content record and rebuilds registration for fixed Epics; every box of a level file (not in
//! the editor) and every box a saved game marks is a chest of the level.
bool GiftBoxItem::importFromStream(std::istream& stream)
{
    if(!GiftBoxEntity::importFromStream(stream))
        return false;
    std::string id;
    if(!(stream >> id))
        return false;
    if(id == LEVEL_CHEST_TOKEN)
    {
        mLevelChest = true;
        if(!(stream >> id))
            return false;
    }
    else if(!getGameMap()->isInEditorMode() && (getGameMap()->getSavedTurnNumber() == 0))
        mLevelChest = true;
    if(id == "RandomEpic" || id == "RandomRare" || id == "RandomCommon")
    {
        mRandomQuality = id;
        return true;
    }
    mItem.reset(new ItemInstance);
    if(!mItem->importFromStream(stream, id))
        return false;
    getGameMap()->registerEpic(*mItem);
    return true;
}

//! \brief Sends the appearance quality without revealing the item to the client.
void GiftBoxItem::exportToPacket(ODPacket& packet, const Seat* seat) const
{
    GiftBoxEntity::exportToPacket(packet, seat);
    packet << getItemQuality();
}

//! \brief Reads the known item-box quality after its normal placement.
void GiftBoxItem::importFromPacket(ODPacket& packet)
{
    RenderedMovableEntity::importFromPacket(packet);
    Quality quality = Quality::common;
    if((packet >> quality) && static_cast<int32_t>(quality) >= 0 && static_cast<int32_t>(quality) <= static_cast<int32_t>(Quality::epic))
        mClientQuality = quality;
}

//! \brief Reuses the standard quality tint while retaining the box's own materials.
void GiftBoxItem::createMeshLocal(NodeType type)
{
    RenderedMovableEntity::createMeshLocal(type);
    if(!getIsOnServerMap()) RenderManager::getSingleton().rrRefreshItemBagAppearance(this, mClientQuality, false);
}
