#include "game/ItemDrops.h"

#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/ItemAdvantages.h"
#include "entities/Weapon.h"
#include "gamemap/GameMap.h"
#include "utils/ConfigManager.h"
#include "utils/Random.h"

#include <algorithm>
#include <sstream>
#include <vector>

namespace
{

//! \brief Returns one of the configured probability constants by its exact key.
double dropSetting(const std::string& key)
{ return ConfigManager::getSingleton().getItemSetting("ItemDrops", key); }

//! \brief A uniform draw in [0, 1) of the server random generator, the draw source of the game.
double serverDraw()
{
    return Random::Double(0.0, 1.0);
}

//! \brief An index in [0, count) for a uniform draw in [0, 1).
size_t drawIndex(double draw, size_t count)
{
    if(count == 0)
        return 0;
    return std::min(count - 1, static_cast<size_t>(draw * static_cast<double>(count)));
}

//! \brief The weapon a creature fights with: its right hand weapon, or the bow in its left hand; nullptr without one.
const Weapon* fightingWeapon(const Creature& creature)
{
    const Weapon* weapon = creature.getWeaponR();
    if(weapon != nullptr && weapon->getWeaponType() == "shield")
        weapon = nullptr;
    if(weapon == nullptr && creature.getWeaponL() != nullptr && creature.getWeaponL()->getWeaponType() == "bow")
        weapon = creature.getWeaponL();
    return weapon;
}

//! \brief The shield of a shield carrier that has a hand free for it, nullptr otherwise.
const Weapon* carriedShield(const Creature& creature)
{
    const Weapon* weapon = creature.getWeaponR();
    const Weapon* shield = creature.getWeaponL();
    if(shield == nullptr || shield->getWeaponType() != "shield" || (weapon != nullptr && weapon->getHands() == 2))
        return nullptr;
    return shield;
}

//! \brief Puts a body slot item on its slot when the slot is empty and the creature may wear it, else into the
//! inventory (or onto the floor when that is full) as carried goods.
void placeBodyItem(Creature& creature, std::unique_ptr<ItemInstance> item)
{
    if(item.get() == nullptr)
        return;
    const int32_t slot = creature.getItemEquipmentSlot(*item);
    if(slot >= 0 && creature.getEquipment()[static_cast<size_t>(slot)].get() == nullptr &&
        creature.isItemEquippable(*item))
    {
        creature.setEquipment(static_cast<size_t>(slot), std::move(item));
        return;
    }
    creature.acceptItem(std::move(item), false);
}

//! \brief Rolls the item of one body slot of the main skill tree: a Poor result is the POOR_* line of the slot, and for
//! the weapon and the shield slot a copy of the creature's own Poor weapon or shield; the weapon slot takes the
//! creature's own weapon item of the tree.
std::unique_ptr<ItemInstance> rollBodySlot(Creature& creature, const std::string& slot, Quality quality,
    const std::string& path)
{
    if(quality == Quality::poor)
    {
        if(slot == "weapon") return ItemDrops::poorWeapon(*fightingWeapon(creature));
        if(slot == "shield") return ItemDrops::poorWeapon(*carriedShield(creature));
        return ItemInstance::createPoor(slot);
    }
    if(slot == "weapon")
        return creature.getGameMap()->rollItem(quality, "weapon", "", path, creature.getDefinition()->getClassName());
    if(slot == "shield")
        return creature.getGameMap()->rollItem(quality, "shield", "shield", path);
    return creature.getGameMap()->rollItem(quality, slot, "", path);
}
}

double ItemDrops::outfitSlotChance(uint32_t level)
{
    return dropSetting("OutfitSlotBase") + dropSetting("OutfitSlotPerLevel") * static_cast<double>(level);
}

std::array<double, 4> ItemDrops::outfitQualityShares(uint32_t level)
{
    const double steps = static_cast<double>(level - 1);
    const double poor = std::max(0.0, dropSetting("DropPoorBase") + dropSetting("DropPoorPerLevel") * steps);
    const double rare = std::max(0.0, dropSetting("DropRareBase") + dropSetting("DropRarePerLevel") * steps);
    const double epic = std::max(0.0, dropSetting("DropEpicBase") + dropSetting("DropEpicPerLevel") * steps);
    const double common = std::max(0.0, 1.0 - poor - rare - epic);
    std::array<double, 4> shares = {{poor, common, rare, epic}};
    if(level < static_cast<uint32_t>(dropSetting("OutfitRareLevel")))
        shares[static_cast<size_t>(Quality::rare)] = 0.0;
    if(level < static_cast<uint32_t>(dropSetting("OutfitEpicLevel")))
        shares[static_cast<size_t>(Quality::epic)] = 0.0;
    // The share of the qualities the level may not wear goes proportionally to the allowed ones
    const double allowed = shares[0] + shares[1] + shares[2] + shares[3];
    if(allowed > 0.0)
        for(double& share : shares)
            share /= allowed;
    return shares;
}

Quality ItemDrops::outfitQuality(uint32_t level, double draw)
{
    const std::array<double, 4> shares = outfitQualityShares(level);
    double sum = 0.0;
    for(size_t index = 0; index < shares.size(); ++index)
    {
        sum += shares[index];
        if(draw < sum && shares[index] > 0.0)
            return static_cast<Quality>(index);
    }
    // A draw at the upper end gets the highest allowed quality
    for(size_t index = shares.size(); index > 0; --index)
        if(shares[index - 1] > 0.0)
            return static_cast<Quality>(index - 1);
    return Quality::poor;
}

std::string ItemDrops::outfitPotion(const std::string& group, uint32_t level, double kindDraw, double specialDraw)
{
    const double share = dropSetting("HeroSpecialPotionShare");
    if(level >= static_cast<uint32_t>(dropSetting("HeroSpecialPotionLevel")))
    {
        if(specialDraw < share)
            return "lifespring";
        if(specialDraw < share * 2.0)
            return "thaw";
    }
    std::string kind = "vitality";
    if(group == "tank" || group == "warrior") kind = "strength";
    else if(group == "skirmisher" || group == "marksman") kind = "dexterity";
    else if(group == "mage" || group == "healer" || group == "supporter") kind = "mana";
    if(kindDraw < 0.5)
        kind = "healing";
    if(level >= static_cast<uint32_t>(dropSetting("HeroDropLargeLevel")))
        return kind + "_large";
    if(level >= static_cast<uint32_t>(dropSetting("HeroDropMediumLevel")))
        return kind + "_medium";
    return kind + "_small";
}

std::string ItemDrops::mainSkillPath(const CreatureSkillTree::SkillTreeConfig& config,
    const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build, double draw)
{
    const std::vector<std::pair<std::string, uint32_t>> points = ItemAdvantages::pathPoints(config, type, build);
    uint32_t most = 0;
    for(const std::pair<std::string, uint32_t>& entry : points)
        most = std::max(most, entry.second);
    std::vector<std::string> best;
    for(const std::pair<std::string, uint32_t>& entry : points)
        if(entry.second == most)
            best.push_back(entry.first);
    if(best.empty())
        return std::string();
    return best[drawIndex(draw, best.size())];
}

//! \brief Uses the existing spawn-equipment id without inventing a new Poor weapon line.
std::unique_ptr<ItemInstance> ItemDrops::poorWeapon(const Weapon& weapon)
{
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    item->mDefinitionId = weapon.getName();
    return item;
}

//! \brief Resolves the existing fixed-line format or the prescribed random quality token.
std::unique_ptr<ItemInstance> ItemDrops::resolve(GameMap& map, const std::string& content)
{
    if(content == "RandomEpic") return map.rollItem(Quality::epic);
    if(content == "RandomRare") return map.rollItem(Quality::rare);
    if(content == "RandomCommon") return map.rollItem(Quality::common);
    std::stringstream selection(content);
    std::string id;
    std::string qualityNameText;
    Quality quality = Quality::poor;
    if((selection >> id >> qualityNameText) && parseQuality(qualityNameText, quality))
    {
        selection >> std::ws;
        if(!selection.eof()) return std::unique_ptr<ItemInstance>();
        const ItemDefinition* definition = map.getItemDefinition(id);
        if(definition == nullptr)
            return std::unique_ptr<ItemInstance>();
        std::unique_ptr<ItemInstance> selected = ItemInstance::create(*definition, quality);
        if(selected.get() != nullptr && quality == Quality::epic)
        {
            selected->mEpicSerial = map.allocateEpicSerial();
            map.registerEpic(*selected);
        }
        return selected;
    }
    std::stringstream stream(content);
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    if(!item->importFromStream(stream))
        return std::unique_ptr<ItemInstance>();
    map.registerEpic(*item);
    return item;
}

//! \brief Rolls every body slot, potion slot and inventory slot separately (plan DROP-ITEMS-ROSTER 11.3d).
void ItemDrops::outfit(Creature& creature, const std::string& kind, const DrawSource& draw)
{
    const uint32_t level = creature.getLevel();
    const double chance = outfitSlotChance(level);

    // Body slots: head, armour, boots and ring, the weapon of a weapon carrier and the shield of a shield carrier, each
    // with an item of the main skill tree
    std::vector<std::string> slots = {"head", "armour", "boots", "ring"};
    if(fightingWeapon(creature) != nullptr)
        slots.push_back("weapon");
    if(carriedShield(creature) != nullptr)
        slots.push_back("shield");
    std::string path;
    bool pathKnown = false;
    for(const std::string& slot : slots)
    {
        if(draw() >= chance)
            continue;
        const Quality quality = outfitQuality(level, draw());
        if(quality != Quality::poor && !pathKnown)
        {
            path = mainSkillPath(ConfigManager::getSingleton().getCreatureSkillTree(), creature.getSkillTypeInfo(),
                creature.getSkillBuild(), draw());
            pathKnown = true;
        }
        if(quality != Quality::poor && path.empty())
            continue;
        placeBodyItem(creature, rollBodySlot(creature, slot, quality, path));
    }

    // Potion slots: each slot the level has, with healing or the potion of the group
    creature.resizePotionSlots();
    for(size_t index = 0; index < creature.getPotionSlots().size(); ++index)
    {
        if(draw() >= chance || creature.getPotionSlots()[index].get() != nullptr)
            continue;
        const double kindDraw = draw();
        const double specialDraw = draw();
        creature.setPotionSlot(index, ItemInstance::createPotion(outfitPotion(
            creature.getDefinition()->getSkillGroup(), level, kindDraw, specialDraw)));
    }

    // Inventory slots: any line of the whole catalogue (goods for the merchant and the creatures); a Poor result is
    // the POOR_* line of a random slot
    static const std::vector<std::string> POOR_SLOTS = {"head", "armour", "boots", "ring", "shield"};
    for(size_t index = 0; index < creature.getInventory().size(); ++index)
    {
        if(draw() >= chance || creature.getInventory()[index].get() != nullptr)
            continue;
        const Quality quality = outfitQuality(level, draw());
        if(quality == Quality::poor)
            creature.setInventorySlot(index, ItemInstance::createPoor(POOR_SLOTS[drawIndex(draw(), POOR_SLOTS.size())]));
        else
            creature.setInventorySlot(index, creature.getGameMap()->rollItem(quality));
    }

    creature.itemsChanged();
    creature.setHP(creature.getMaxHp());
    creature.setCurrentMana(creature.getMaxMana());

    const ConfigManager& config = ConfigManager::getSingleton();
    const double rareChance = config.getSoulCrystalHeroRareStart() +
        (config.getSoulCrystalHeroRareEnd() - config.getSoulCrystalHeroRareStart()) *
        static_cast<double>(level - 1) / static_cast<double>(MAX_LEVEL - 1);
    const double crystalChance = (dropSetting("HeroItemBase") + dropSetting("HeroItemPerLevel") * level) * rareChance;
    // Only heroes carry one ghost product, never more: a mana crystal, a research book or a level crystal (rolled by
    // the server random generator as before the outfit rule)
    if(kind == "hero" && Random::Double(0.0, 1.0) < heroGhostProductChance(crystalChance))
        for(size_t slot = 0; slot < creature.getInventory().size(); ++slot)
            if(creature.getInventory()[slot].get() == nullptr)
            {
                creature.setInventorySlot(slot, heroGhostProduct(Random::Double(0.0, 1.0)));
                break;
            }
}

//! \brief Outfits with the server random generator as the source of the outfit decisions.
void ItemDrops::outfit(Creature& creature, const std::string& kind)
{
    outfit(creature, kind, DrawSource(serverDraw));
}

double ItemDrops::heroGhostProductChance(double crystalChance)
{
    return std::min(1.0, crystalChance * ConfigManager::getSingleton().getRoomConfigDouble("GhostHeroProductFactor"));
}

std::unique_ptr<ItemInstance> ItemDrops::heroGhostProduct(double draw)
{
    // The weights are in inverse proportion to the ectoplasm each product costs
    const ConfigManager& config = ConfigManager::getSingleton();
    const double mana = config.getRoomConfigDouble("GhostHeroProductWeightMana");
    const double book = config.getRoomConfigDouble("GhostHeroProductWeightBook");
    const double crystal = config.getRoomConfigDouble("GhostHeroProductWeightCrystal");
    const double point = draw * (mana + book + crystal);
    if(point < mana) return ItemInstance::createGhostItem(GhostItem::manaCrystal);
    if(point < mana + book) return ItemInstance::createGhostItem(GhostItem::researchBook);
    return ItemInstance::createSoulCrystal();
}

std::unique_ptr<ItemInstance> ItemDrops::randomGhostProduct(double draw)
{
    if(draw < 1.0 / 3.0) return ItemInstance::createGhostItem(GhostItem::manaCrystal);
    if(draw < 2.0 / 3.0) return ItemInstance::createGhostItem(GhostItem::researchBook);
    return ItemInstance::createSoulCrystal();
}
