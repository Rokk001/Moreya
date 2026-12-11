#include "entities/Creature.h"

#include "creatureaction/CreatureAction.h"
#include "entities/CreatureDefinition.h"
#include "entities/ItemBagEntity.h"
#include "entities/Tile.h"
#include "entities/Weapon.h"
#include "gamemap/GameMap.h"
#include "game/ItemDrops.h"
#include "game/Player.h"
#include "game/RaidManager.h"
#include "game/Seat.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "spells/Spell.h"
#include "rooms/Room.h"
#include "rooms/RoomType.h"
#include "utils/ConfigManager.h"
#include "utils/Random.h"

#include <algorithm>
#include <cctype>
#include <limits>

namespace
{
static const double DROP_JITTER = 0.3;

//! \brief Compares skill path and family names using the skill tree's case-insensitive convention.
bool sameItemPath(const std::string& left, const std::string& right)
{
    if(left.size() != right.size())
        return false;
    for(size_t index = 0; index < left.size(); ++index)
        if(std::tolower(static_cast<unsigned char>(left[index])) != std::tolower(static_cast<unsigned char>(right[index])))
            return false;
    return true;
}

//! \brief Places a transferred instance on the creature's tile without changing its Epic registration.
//! \return The new item bag, nullptr when there was no item.
ItemBagEntity* dropCreatureItem(Creature& creature, std::unique_ptr<ItemInstance> item)
{
    if(item.get() == nullptr)
        return nullptr;
    ItemBagEntity* bag = new ItemBagEntity(creature.getGameMap(), std::move(item));
    bag->setSeat(creature.getSeat());
    bag->addToGameMap();
    bag->createMesh();
    Ogre::Vector3 position = creature.getPosition();
    position.x += static_cast<Ogre::Real>(Random::Double(-DROP_JITTER, DROP_JITTER));
    position.y += static_cast<Ogre::Real>(Random::Double(-DROP_JITTER, DROP_JITTER));
    bag->setPosition(position);
    return bag;
}

//! \brief Drops the item at the death of the creature; raid members may loot what a keeper's creature drops (RA12).
void dropDeathItem(Creature& creature, std::unique_ptr<ItemInstance> item)
{
    ItemBagEntity* bag = dropCreatureItem(creature, std::move(item));
    if((bag != nullptr) && creature.getIsOnServerMap())
        creature.getGameMap()->getRaid().registerFallenDrop(creature, *bag);
}

//! \brief True when the item path is a family path of the given skill family.
//! \details A family path can be named differently from its family id (blood -> Bloodbound), so the path names come
//! from the skill tree configuration.
bool isFamilyItemPath(const CreatureSkillTree::SkillTreeConfig& tree, const std::string& family, const std::string& path)
{
    CreatureSkillTree::TypeInfo familyType;
    familyType.mFamily = family;
    const std::vector<std::string> familyPaths = tree.getPathNames(familyType);
    for(const std::string& familyPath : familyPaths)
        if(sameItemPath(path, familyPath))
            return true;
    return false;
}
}

//! \brief Resolves body slots or the matching spawn-weapon hand without allowing new weapon classes.
int32_t Creature::getItemEquipmentSlot(const ItemInstance& item) const
{
    if(item.mSoulCrystal || !item.mPotionId.empty())
        return -1;
    const ItemDefinition* definition = getGameMap()->getItemDefinition(item.mDefinitionId);
    if(definition == nullptr)
        return -1;
    const std::string& slot = definition->getSlot();
    if(slot == "head") return 2;
    if(slot == "armour") return 3;
    if(slot == "boots") return 4;
    if(slot == "ring") return 5;
    if(slot == "shield")
    {
        if(mWeaponL != nullptr && mWeaponL->getWeaponType() == "shield" && (mWeaponR == nullptr || mWeaponR->getHands() != 2))
            return 1;
        return -1;
    }
    if(slot == "weapon")
    {
        if(mWeaponR != nullptr && definition->getWeaponClass() == mWeaponR->getWeaponType())
            return 0;
        if(mWeaponL != nullptr && mWeaponL->getWeaponType() == "bow" && definition->getWeaponClass() == "bow")
            return 1;
    }
    return -1;
}

//! \brief Keeps weapons compatible with the spawn equipment and honours level gates.
bool Creature::isItemEquippable(const ItemInstance& item) const
{
    return getItemEquipmentSlot(item) >= 0 && getLevel() >= item.getLevelMin(getGameMap());
}

//! \brief Scores equipment bonuses and marks worthwhile crystals as wanted.
//! \details The primary template path weighs most, then the family path, then the other paths of the own group.
double Creature::rateItem(const ItemInstance& item) const
{
    if(item.mSoulCrystal)
        return wantsSoulCrystal(item.getPrice(getGameMap())) ? 1.0 : 0.0;
    if(!item.mPotionId.empty() || item.mQuality == Quality::poor)
        return 0.0;
    const ItemDefinition* definition = getGameMap()->getItemDefinition(item.mDefinitionId);
    if(definition == nullptr || getItemEquipmentSlot(item) < 0)
        return 0.0;
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    const CreatureSkillTree::TemplateDef* templ = tree.findTemplate(mDefinition->getSkillGroup(), mSkillBuild.mTemplate);
    double pathWeight = 0.3;
    if(templ != nullptr && sameItemPath(definition->getPath(), templ->mPrimary))
        pathWeight = 1.0;
    else if(isFamilyItemPath(tree, mDefinition->getSkillFamily(), definition->getPath()))
        pathWeight = 0.8;
    else if(definition->getGroup() == mDefinition->getSkillGroup())
        pathWeight = 0.5;
    static const double QUALITY_RANKS[] = {0.0, 1.0, 3.0, 6.0};
    double rating = QUALITY_RANKS[static_cast<size_t>(item.mQuality)] + item.mEffects.size() * 2.0;
    for(const std::pair<std::string, double>& bonus : item.mBonuses)
    {
        if(!mDefinition->isWorker() && (bonus.first == "Dig%" || bonus.first == "Claim%" || bonus.first == "Carry%"))
            continue;
        rating += bonus.second * ConfigManager::getSingleton().getItemSetting("ItemRating", bonus.first) * pathWeight;
    }
    // The weapon advantages count only where they act: the creature advantage for the creature of the weapon (with the
    // weight of its bonus kind) and each tree advantage of a skilled path (with the TreeBonus weight)
    const std::pair<std::string, double>& creatureBonus = definition->getCreatureBonus();
    if(ItemAdvantages::isCreatureAdvantageFor(*definition, mDefinition->getClassName()))
        rating += creatureBonus.second * ConfigManager::getSingleton().getItemSetting("ItemRating", creatureBonus.first);
    const std::vector<std::pair<std::string, double>>& treeBonuses = definition->getQuality(item.mQuality).mTreeBonuses;
    if(!treeBonuses.empty())
    {
        const std::set<std::string> skilled = ItemAdvantages::skilledPaths(tree, getSkillTypeInfo(), mSkillBuild);
        for(const std::pair<std::string, double>& bonus : treeBonuses)
            if(ItemAdvantages::isTreeAdvantageActive(tree, bonus.first, skilled))
                rating += ConfigManager::getSingleton().getItemSetting("ItemRating", "TreeBonus");
    }
    return rating;
}

//! \brief Builds the wearer facts from the class name, the skill type and the skill state of the creature.
ItemAdvantages::Wearer Creature::getItemWearer() const
{
    if(mDefinition == nullptr)
        return ItemAdvantages::Wearer();
    return ItemAdvantages::makeWearer(ConfigManager::getSingleton().getCreatureSkillTree(), mDefinition->getClassName(),
        getSkillTypeInfo(), mSkillBuild);
}

//! \brief Collects the worn item lines; while no weapon item is worn, the own weapon in the hand stands for the
//! creature's own weapon item as Poor (its creature advantage acts, it has no tree advantage).
std::vector<std::pair<const ItemDefinition*, Quality>> Creature::getAdvantageItems() const
{
    std::vector<std::pair<const ItemDefinition*, Quality>> items;
    if(getGameMap() == nullptr || mDefinition == nullptr)
        return items;
    bool weaponWorn = false;
    for(const std::unique_ptr<ItemInstance>& item : mEquipment)
    {
        if(item.get() == nullptr || !item->mPotionId.empty())
            continue;
        const ItemDefinition* definition = getGameMap()->getItemDefinition(item->mDefinitionId);
        if(definition == nullptr)
            continue;
        weaponWorn = weaponWorn || definition->getSlot() == "weapon";
        items.push_back(std::make_pair(definition, item->mQuality));
    }
    const bool holdsWeapon = (mWeaponR != nullptr && mWeaponR->getWeaponType() != "shield") ||
        (mWeaponL != nullptr && mWeaponL->getWeaponType() == "bow");
    if(!weaponWorn && holdsWeapon)
    {
        const ItemDefinition* own = getGameMap()->getCreatureWeaponItem(mDefinition->getClassName());
        if(own != nullptr)
            items.push_back(std::make_pair(own, Quality::poor));
    }
    return items;
}

//! \brief Sums the creature advantage of the kind over the advantage items that belong to this creature's class.
double Creature::getCreatureAdvantageBonus(const std::string& kind) const
{
    if(mDefinition == nullptr)
        return 0.0;
    double sum = 0.0;
    for(const std::pair<const ItemDefinition*, Quality>& item : getAdvantageItems())
    {
        const std::pair<std::string, double>& bonus = item.first->getCreatureBonus();
        if(bonus.first == kind && ItemAdvantages::isCreatureAdvantageFor(*item.first, mDefinition->getClassName()))
            sum += bonus.second;
    }
    return sum;
}

//! \brief Sums the tree advantages of the worn items on the skill when its path is skilled.
double Creature::getTreeAdvantageFactor(const std::string& skillId) const
{
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    const std::vector<std::pair<const ItemDefinition*, Quality>> items = getAdvantageItems();
    if(items.empty())
        return 1.0;
    const std::set<std::string> skilled = ItemAdvantages::skilledPaths(tree, getSkillTypeInfo(), mSkillBuild);
    return 1.0 + ItemAdvantages::treeBonusPercent(tree, items, skillId, skilled) / 100.0;
}

//! \brief Adds the tree advantages on the passive skills of the stat: their rank value times the percent / 100.
double Creature::getTreeAdvantagePassive(const std::string& stat) const
{
    const std::vector<std::pair<const ItemDefinition*, Quality>> items = getAdvantageItems();
    double sum = 0.0;
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    std::set<std::string> skilled;
    bool skilledKnown = false;
    for(const std::pair<const ItemDefinition*, Quality>& item : items)
    {
        for(const std::pair<std::string, double>& bonus : item.first->getQuality(item.second).mTreeBonuses)
        {
            const CreatureSkillTree::SkillDef* skill = tree.findSkill(bonus.first);
            if(skill == nullptr || skill->mKind != "PASSIVE_" + stat)
                continue;
            if(!skilledKnown)
            {
                skilled = ItemAdvantages::skilledPaths(tree, getSkillTypeInfo(), mSkillBuild);
                skilledKnown = true;
            }
            if(ItemAdvantages::isTreeAdvantageActive(tree, bonus.first, skilled))
                sum += CreatureSkillTree::rankValue(*skill, CreatureSkillTree::getRank(mSkillBuild, skill->mId)) *
                    bonus.second / 100.0;
        }
    }
    return sum;
}

//! \brief Takes the quality of the weapon item worn in the fighting hand (the right hand, the left for a bow), Poor
//! for the own weapon held without an item, and no power without any weapon.
double Creature::getWeaponPower() const
{
    for(size_t hand = 0; hand < 2; ++hand)
    {
        const ItemInstance* item = mEquipment[hand].get();
        if(item == nullptr || getGameMap() == nullptr)
            continue;
        const ItemDefinition* definition = getGameMap()->getItemDefinition(item->mDefinitionId);
        if(definition != nullptr && definition->getSlot() == "weapon")
            return ItemInstance::getWeaponPower(item->mQuality);
    }
    const bool holdsWeapon = (mWeaponR != nullptr && mWeaponR->getWeaponType() != "shield") ||
        (mWeaponL != nullptr && mWeaponL->getWeaponType() != "shield");
    return holdsWeapon ? ItemInstance::getWeaponPower(Quality::poor) : 1.0;
}

//! \brief Applies the weapon power only on the uses of the creature's skill group.
double Creature::getWeaponPowerFor(ItemAdvantages::WeaponPowerUse use) const
{
    if(mDefinition == nullptr || !ItemAdvantages::weaponPowerApplies(mDefinition->getSkillGroup(), use))
        return 1.0;
    return getWeaponPower();
}

//! \brief Joins the creature and tree advantages that act now for this creature.
std::string Creature::describeWeaponAdvantages() const
{
    return ItemAdvantages::describeActive(ConfigManager::getSingleton().getCreatureSkillTree(), getAdvantageItems(),
        getItemWearer());
}

//! \brief Equips an upgrade when safe, otherwise stores it and preserves all overflow as floor bags.
bool Creature::acceptItem(std::unique_ptr<ItemInstance> item, bool equip)
{
    bool equipped = false;
    if(item.get() == nullptr)
        return false;
    if(!item->mPotionId.empty())
    {
        if(!isActionInList(CreatureActionType::fight))
        {
            for(size_t index = 0; index < mPotionSlots.size(); ++index)
            {
                if(mPotionSlots[index].get() == nullptr)
                {
                    setPotionSlot(index, std::move(item));
                    return true;
                }
            }
        }
    }
    else if(equip && !isActionInList(CreatureActionType::fight) && isItemEquippable(*item))
    {
        const size_t slot = static_cast<size_t>(getItemEquipmentSlot(*item));
        const double wornRating = mEquipment[slot].get() == nullptr ? 0.0 : rateItem(*mEquipment[slot]);
        if(rateItem(*item) > wornRating + ConfigManager::getSingleton().getItemSetting("ItemEffects", "EquipUpgradeMargin"))
        {
            item = setEquipment(slot, std::move(item));
            equipped = true;
            if(item.get() == nullptr)
                return true;
        }
    }
    for(size_t index = 0; index < mInventory.size(); ++index)
    {
        if(mInventory[index].get() == nullptr)
        {
            setInventorySlot(index, std::move(item));
            return true;
        }
    }
    size_t worstIndex = 0;
    double worstRating = std::numeric_limits<double>::max();
    for(size_t index = 0; index < mInventory.size(); ++index)
    {
        const double rating = rateItem(*mInventory[index]);
        if(rating < worstRating)
        {
            worstRating = rating;
            worstIndex = index;
        }
    }
    if(rateItem(*item) > worstRating)
    {
        dropCreatureItem(*this, setInventorySlot(worstIndex, std::move(item)));
        return true;
    }
    dropCreatureItem(*this, std::move(item));
    return equipped;
}

//! \brief Exchanges carried upgrades outside combat and drops unwanted inventory when crossing an own treasury.
void Creature::decideEquipment()
{
    if(isActionInList(CreatureActionType::fight))
        return;
    for(size_t index = 0; index < mInventory.size(); ++index)
    {
        ItemInstance* item = mInventory[index].get();
        if(item == nullptr || !item->mPotionId.empty() || !isItemEquippable(*item))
            continue;
        const size_t slot = static_cast<size_t>(getItemEquipmentSlot(*item));
        const double wornRating = mEquipment[slot].get() == nullptr ? 0.0 : rateItem(*mEquipment[slot]);
        if(rateItem(*item) > wornRating + ConfigManager::getSingleton().getItemSetting("ItemEffects", "EquipUpgradeMargin"))
            setInventorySlot(index, setEquipment(slot, setInventorySlot(index, std::unique_ptr<ItemInstance>())));
    }
    Tile* tile = getPositionTile();
    Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
    if(room == nullptr || room->getType() != RoomType::treasury || room->getSeat() != getSeat() ||
        !getGameMap()->getRoomsByTypeAndSeat(RoomType::merchant, getSeat()).empty())
        return;
    for(size_t index = 0; index < mInventory.size(); ++index)
    {
        ItemInstance* item = mInventory[index].get();
        if(item != nullptr && item->mPotionId.empty() && getLevel() >= item->getLevelMin(getGameMap())
            && (!item->mSoulCrystal || !wantsSoulCrystal(item->getPrice(getGameMap()))))
            dropCreatureItem(*this, setInventorySlot(index, std::unique_ptr<ItemInstance>()));
    }
}

//! \brief Drops one uniform eligible item on the first knockout, or every owned item when dead. What a keeper's
//! creature drops at its death may be looted by the raid (RaidManager::registerFallenDrop).
void Creature::dropItems(bool dead)
{
    if(getPositionTile() == nullptr || (!dead && mKoDroppedThisFight))
        return;
    std::vector<std::unique_ptr<ItemInstance>*> candidates;
    for(std::unique_ptr<ItemInstance>& item : mEquipment)
        if(item.get() != nullptr && (dead || item->mQuality != Quality::poor)) candidates.push_back(&item);
    for(std::unique_ptr<ItemInstance>& item : mPotionSlots)
        if(item.get() != nullptr) candidates.push_back(&item);
    for(std::unique_ptr<ItemInstance>& item : mInventory)
        if(item.get() != nullptr) candidates.push_back(&item);
    if(!dead)
    {
        mKoDroppedThisFight = true;
        if(!candidates.empty())
            dropCreatureItem(*this, std::move(*candidates[Random::Uint(0, static_cast<uint32_t>(candidates.size() - 1))]));
    }
    else
    {
        for(std::unique_ptr<ItemInstance>* item : candidates) dropDeathItem(*this, std::move(*item));
        if(mWeaponR != nullptr) dropDeathItem(*this, ItemDrops::poorWeapon(*mWeaponR));
        if(mWeaponL != nullptr) dropDeathItem(*this, ItemDrops::poorWeapon(*mWeaponL));
    }
    itemsChanged();
}

//! \brief Compares the time saved by a full XP step with the creature's payday earning time.
bool Creature::wantsSoulCrystal(double price) const
{
    if(getLevel() >= MAX_LEVEL) return false;
    const ConfigManager& config = ConfigManager::getSingleton();
    const double wage = mDefinition->getFee(getLevel()) / static_cast<double>(config.getTimePayDay());
    return wage > 0.0 && mDefinition->getXPNeededWhenLevel(getLevel()) / config.getSoulCrystalNormalXpPerSecond() >= price / wage;
}

//! \brief Grants the normal level transition and destroys the consumed crystal; a boss keeps its level and the crystal.
bool Creature::breakSoulCrystal(std::unique_ptr<ItemInstance>& item)
{
    if(item.get() == nullptr || !item->mSoulCrystal || getLevel() >= MAX_LEVEL) return false;
    // A boss keeps its level, so it does not use up the crystal
    if(BossRules::levelAfterRaise(mDefinition->isBoss(), getLevel(), 1, MAX_LEVEL) == getLevel()) return false;
    setLevel(getLevel() + 1);
    item.reset();
    itemsChanged();
    Tile* tile = getPositionTile();
    if(tile != nullptr)
    {
        Spell::fireSpellEffect(*tile, "SoulCrystalBreak", "");
        for(Seat* seat : tile->getSeatsWithVision())
            if(seat->getPlayer() != nullptr && seat->getPlayer()->getIsHuman())
            {
                ServerNotification* sound = new ServerNotification(ServerNotificationType::playSpatialSound, seat->getPlayer());
                sound->mPacket << std::string("Rooms/GhostRoom/CrystalRing") << tile->getX() << tile->getY();
                ODServer::getSingleton().queueServerNotification(sound);
            }
    }
    return true;
}
