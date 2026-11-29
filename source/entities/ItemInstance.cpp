#include "entities/ItemInstance.h"

#include "entities/ItemEffects.h"
#include "entities/ItemValueLines.h"
#include "entities/PotionDefinition.h"
#include "entities/Weapon.h"
#include "gamemap/GameMap.h"
#include "network/ODPacket.h"
#include "utils/ConfigManager.h"
#include "utils/Random.h"
#include "utils/Translation.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

namespace
{
static const double ROLL_PRECISION = 10.0;
static const uint32_t BONUS_KIND_COUNT = 18;
// Poor grey, Common green, Rare blue, Epic violet (plan DROP-ITEMS-ROSTER 11.8)
static const std::array<std::string, 4> QUALITY_COLOURS = {{"FF8A8A8A", "FF64E664", "FF3E7BFF", "FFA64DFF"}};
// The colour on the frame images: their pictures carry Poor, Rare and Epic; the neutral Common frame takes the green
static const std::array<std::string, 4> FRAME_TINTS = {{"FFFFFFFF", "FF64E664", "FFFFFFFF", "FFFFFFFF"}};
static const std::array<std::string, 4> QUALITY_SUFFIXES = {{"poor", "common", "rare", "epic"}};

//! \brief Resolves a map's authoritative item catalogue, or the configuration before a map exists.
const ItemDefinition* resolveItemDefinition(const std::string& id, const GameMap* map)
{
    if(map != nullptr)
        return map->getItemDefinition(id);
    return ConfigManager::getSingleton().getItem(id);
}

//! \brief Adds all matching entries from a rolled bonus or effect list.
double sumValues(const std::vector<std::pair<std::string, double>>& values, const std::string& kind)
{
    double sum = 0.0;
    for(const std::pair<std::string, double>& entry : values)
    {
        if(entry.first == kind)
            sum += entry.second;
    }
    return sum;
}

//! \brief Formats rolled values without losing their single decimal precision.
std::string itemNumber(double value)
{
    std::ostringstream stream;
    if(value == std::floor(value))
        stream << std::fixed << std::setprecision(0) << value;
    else
        stream << std::fixed << std::setprecision(1) << value;
    return stream.str();
}

//! \brief The weapon power line of a weapon, for example "Weapon power: x2.25" (two decimals at most).
std::string weaponPowerLine(Quality quality)
{
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2) << ItemInstance::getWeaponPower(quality);
    std::string number = stream.str();
    while(!number.empty() && number[number.size() - 1] == '0')
        number.erase(number.size() - 1);
    if(!number.empty() && number[number.size() - 1] == '.')
        number.erase(number.size() - 1);
    std::map<std::string, std::string> values;
    values["factor"] = number;
    return Translation::tr("ui.item.weaponpower", values);
}

//! \brief The text of a language key in the chosen language, as the label function of the item value lines.
std::string translateLabel(const std::string& key)
{
    return Translation::tr(key);
}

//! \brief The text of a language key with one value, in the chosen language.
std::string translateWith(const std::string& key, const std::string& name, const std::string& value)
{
    std::map<std::string, std::string> values;
    values[name] = value;
    return Translation::tr(key, values);
}

//! \brief The named value lines of a held weapon or shield (damage as min-max, no line for a value of 0).
std::vector<std::string> describeWeaponValueLines(const Weapon& weapon)
{
    ItemWeaponValues values;
    values.mPhysicalDamageMin = weapon.getPhysicalDamageMin();
    values.mPhysicalDamage = weapon.getPhysicalDamage();
    values.mMagicalDamageMin = weapon.getMagicalDamageMin();
    values.mMagicalDamage = weapon.getMagicalDamage();
    values.mElementDamageMin = weapon.getElementDamageMin();
    values.mElementDamage = weapon.getElementDamage();
    values.mPhysicalDefense = weapon.getPhysicalDefense();
    values.mMagicalDefense = weapon.getMagicalDefense();
    values.mElementDefense = weapon.getElementDefense();
    values.mAttackRating = weapon.getAttackRating();
    values.mDefenseRating = weapon.getDefenseRating();
    return ItemValueLines::describeWeapon(values, translateLabel);
}

//! \brief Returns the readable text of each configured bonus kind in the chosen language (the language entry
//! "ui.itembonus.<name>"), or the kind itself when it is unknown; the table is shared with the advantage lines
//! (itemBonusName of ItemDefinition).
std::string bonusName(const std::string& kind)
{
    return itemBonusName(kind);
}
}

//! \brief Rolls a quality's count and ordered inclusive bonus ranges.
std::unique_ptr<ItemInstance> ItemInstance::create(const ItemDefinition& definition, Quality quality)
{
    const ItemQuality& values = definition.getQuality(quality);
    if(!values.mAvailable)
        return std::unique_ptr<ItemInstance>();
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    item->mDefinitionId = definition.getId();
    item->mQuality = quality;
    const uint32_t count = Random::Uint(values.mBonusMinimum, values.mBonusMaximum);
    for(uint32_t index = 0; index < count; ++index)
    {
        const ItemBonusRange& bonus = values.mBonuses[index];
        const double rolled = std::round(Random::Double(bonus.mMinimum, bonus.mMaximum) * ROLL_PRECISION) / ROLL_PRECISION;
        item->mBonuses.push_back(std::make_pair(bonus.mKind, rolled));
    }
    item->mEffects = values.mEffects;
    return item;
}

//! \brief Creates one of the five catalogue Poor equipment lines.
std::unique_ptr<ItemInstance> ItemInstance::createPoor(const std::string& slot)
{
    static const std::map<std::string, std::string> IDS = {
        {"head", "POOR_Head"}, {"armour", "POOR_Armour"}, {"boots", "POOR_Boots"},
        {"ring", "POOR_Ring"}, {"shield", "POOR_Shield"}
    };
    std::map<std::string, std::string>::const_iterator found = IDS.find(slot);
    if(found == IDS.end())
        return std::unique_ptr<ItemInstance>();
    const ItemDefinition* definition = ConfigManager::getSingleton().getItem(found->second);
    if(definition == nullptr)
        return std::unique_ptr<ItemInstance>();
    return create(*definition, Quality::poor);
}

//! \brief Creates a single potion without equipment bonuses.
std::unique_ptr<ItemInstance> ItemInstance::createPotion(const std::string& id)
{
    if(ConfigManager::getSingleton().getPotion(id) == nullptr)
        return std::unique_ptr<ItemInstance>();
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    item->mDefinitionId = id;
    item->mPotionId = id;
    return item;
}

//! \brief Creates the nonempty inventory identity used by every crystal holder codec.
std::unique_ptr<ItemInstance> ItemInstance::createSoulCrystal()
{
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    item->mDefinitionId = "SoulCrystal";
    item->mSoulCrystal = true;
    return item;
}

//! \brief Creates a ghost room good; ectoplasm has no apparatus until a worker picks it up.
std::unique_ptr<ItemInstance> ItemInstance::createGhostItem(GhostItem kind)
{
    std::unique_ptr<ItemInstance> item(new ItemInstance);
    item->mGhostItem = kind;
    item->mDefinitionId = kind == GhostItem::ectoplasm ? "Ectoplasm" : kind == GhostItem::manaCrystal ? "ManaCrystal" : "ResearchBook";
    return item;
}

//! \brief Writes the prescribed instance line using none for empty string fields.
void ItemInstance::exportToStream(std::ostream& stream) const
{
    stream << (mDefinitionId.empty() ? "none" : mDefinitionId) << ' ' << static_cast<int32_t>(mQuality)
        << ' ' << mBonuses.size();
    for(const std::pair<std::string, double>& bonus : mBonuses)
        stream << ' ' << bonus.first << ' ' << bonus.second;
    stream << ' ' << mEffects.size();
    for(const std::pair<std::string, double>& effect : mEffects)
        stream << ' ' << effect.first << ' ' << effect.second;
    stream << ' ' << mEpicSerial << ' ' << mMerchantGoods << ' ' << mGifted << ' '
        << (mPotionId.empty() ? "none" : mPotionId) << " SoulCrystal " << mSoulCrystal
        << " GhostItem " << static_cast<uint32_t>(mGhostItem) << ' ' << mGhostTarget;
}

//! \brief Reads the full instance; firstId is the id already consumed by a nullable holder slot.
bool ItemInstance::importFromStream(std::istream& stream, const std::string& firstId)
{
    ItemInstance item;
    item.mDefinitionId = firstId;
    if(item.mDefinitionId.empty() && !(stream >> item.mDefinitionId))
        return false;
    int32_t quality = 0;
    uint32_t count = 0;
    if(!(stream >> quality >> count) || quality < 0 || quality > static_cast<int32_t>(Quality::epic)
        || count > BONUS_KIND_COUNT)
        return false;
    item.mQuality = static_cast<Quality>(quality);
    for(uint32_t index = 0; index < count; ++index)
    {
        std::pair<std::string, double> value("", 0.0);
        if(!(stream >> value.first >> value.second) || !std::isfinite(value.second))
            return false;
        item.mBonuses.push_back(value);
    }
    if(!(stream >> count) || count > static_cast<uint32_t>(ConfigManager::getSingleton().getItemSetting("ItemEffects", "MaxItemEffects")))
        return false;
    for(uint32_t index = 0; index < count; ++index)
    {
        std::pair<std::string, double> value("", 0.0);
        if(!(stream >> value.first >> value.second) || !std::isfinite(value.second))
            return false;
        item.mEffects.push_back(value);
    }
    if(!(stream >> item.mEpicSerial >> item.mMerchantGoods >> item.mGifted >> item.mPotionId))
        return false;
    // Optional trailing fields: older saves end before them; every known marker is read
    while(!stream.eof())
    {
        const std::streampos optionalPosition = stream.tellg();
        std::string marker;
        if(stream >> marker && marker == "SoulCrystal")
        {
            if(!(stream >> item.mSoulCrystal)) return false;
        }
        else if(marker == "GhostItem")
        {
            uint32_t kind = 0;
            if(!(stream >> kind >> item.mGhostTarget) || kind > static_cast<uint32_t>(GhostItem::researchBook)) return false;
            item.mGhostItem = static_cast<GhostItem>(kind);
        }
        else
        {
            stream.clear();
            stream.seekg(optionalPosition);
            break;
        }
    }
    if(item.mDefinitionId == "none") item.mDefinitionId.clear();
    if(item.mPotionId == "none") item.mPotionId.clear();
    *this = item;
    return true;
}

//! \brief Writes the fields in save order with explicit packet counter widths.
void ItemInstance::exportToPacket(ODPacket& packet) const
{
    packet << mDefinitionId << mQuality << static_cast<uint32_t>(mBonuses.size());
    for(const std::pair<std::string, double>& bonus : mBonuses)
        packet << bonus.first << bonus.second;
    packet << static_cast<uint32_t>(mEffects.size());
    for(const std::pair<std::string, double>& effect : mEffects)
        packet << effect.first << effect.second;
    packet << mEpicSerial << mMerchantGoods << mGifted << mPotionId << std::string("SoulCrystal") << mSoulCrystal
        << std::string("GhostItem") << static_cast<uint32_t>(mGhostItem) << mGhostTarget;
}

//! \brief Rejects short packet instances without adopting any partially received fields.
bool ItemInstance::importFromPacket(ODPacket& packet)
{
    ItemInstance item;
    uint32_t count = 0;
    if(!(packet >> item.mDefinitionId >> item.mQuality >> count) || static_cast<int32_t>(item.mQuality) < 0 ||
        static_cast<int32_t>(item.mQuality) > static_cast<int32_t>(Quality::epic) || count > BONUS_KIND_COUNT)
        return false;
    for(uint32_t index = 0; index < count; ++index)
    {
        std::pair<std::string, double> value("", 0.0);
        if(!(packet >> value.first >> value.second) || !std::isfinite(value.second))
            return false;
        item.mBonuses.push_back(value);
    }
    if(!(packet >> count) || count > static_cast<uint32_t>(ConfigManager::getSingleton().getItemSetting("ItemEffects", "MaxItemEffects")))
        return false;
    for(uint32_t index = 0; index < count; ++index)
    {
        std::pair<std::string, double> value("", 0.0);
        if(!(packet >> value.first >> value.second) || !std::isfinite(value.second))
            return false;
        item.mEffects.push_back(value);
    }
    if(!(packet >> item.mEpicSerial >> item.mMerchantGoods >> item.mGifted >> item.mPotionId))
        return false;
    ODPacket optional = packet;
    std::string marker;
    if(optional >> marker && marker == "SoulCrystal")
    {
        if(!(optional >> item.mSoulCrystal)) return false;
        packet = optional;
    }
    ODPacket ghost = packet;
    uint32_t kind = 0;
    if(ghost >> marker && marker == "GhostItem")
    {
        if(!(ghost >> kind >> item.mGhostTarget) || kind > static_cast<uint32_t>(GhostItem::researchBook)) return false;
        item.mGhostItem = static_cast<GhostItem>(kind);
        packet = ghost;
    }
    *this = item;
    return true;
}

//! \brief Returns this instance's contribution to one bonus kind.
double ItemInstance::getBonus(const std::string& kind) const { return sumValues(mBonuses, kind); }
//! \brief Returns this instance's contribution to one effect.
double ItemInstance::getEffect(const std::string& id) const { return sumValues(mEffects, id); }

//! \brief Resolves catalogue display names and the display name of the equipment of Poor spawn weapons, in the
//! chosen language (R7: the names of items, potions and equipment come from the language files).
std::string ItemInstance::getDisplayName(const GameMap* map) const
{
    if(mSoulCrystal) return Translation::tr("ui.item.soulcrystal");
    if(mGhostItem == GhostItem::ectoplasm) return Translation::tr("ui.item.ectoplasm");
    if(mGhostItem == GhostItem::manaCrystal) return Translation::tr("ui.item.manacrystal");
    if(mGhostItem == GhostItem::researchBook) return Translation::tr("ui.item.researchbook");
    if(!mPotionId.empty())
    {
        const PotionDefinition* potion = ConfigManager::getSingleton().getPotion(mPotionId);
        return potion == nullptr ? std::string() : potion->getDisplayText();
    }
    const ItemDefinition* definition = resolveItemDefinition(mDefinitionId, map);
    if(definition != nullptr)
        return definition->getDisplayText(mQuality);
    const Weapon* weapon = ConfigManager::getSingleton().getWeapon(mDefinitionId);
    return mQuality == Quality::poor && weapon != nullptr ? weapon->getDisplayName() : std::string();
}

//! \brief Returns the catalogue name (getDisplayName) as a text reference for a text that the server sends to the
//! clients: each client shows the name of the language files in its own language; the name in the language of the
//! server is the fallback of a key no language has.
std::string ItemInstance::getDisplayNameReference(const GameMap* map) const
{
    const std::string name = getDisplayName(map);
    if(mSoulCrystal) return Translation::makeReference("ui.item.soulcrystal");
    if(mGhostItem == GhostItem::ectoplasm) return Translation::makeReference("ui.item.ectoplasm");
    if(mGhostItem == GhostItem::manaCrystal) return Translation::makeReference("ui.item.manacrystal");
    if(mGhostItem == GhostItem::researchBook) return Translation::makeReference("ui.item.researchbook");
    if(!mPotionId.empty())
    {
        const PotionDefinition* potion = ConfigManager::getSingleton().getPotion(mPotionId);
        return potion == nullptr ? name : Translation::makeNameReference(potion->getNameKey(), name);
    }
    const ItemDefinition* definition = resolveItemDefinition(mDefinitionId, map);
    if(definition != nullptr)
        return Translation::makeNameReference(definition->getNameKey(mQuality), name);
    const Weapon* weapon = ConfigManager::getSingleton().getWeapon(mDefinitionId);
    if(mQuality == Quality::poor && weapon != nullptr)
        return Translation::makeNameReference(weapon->getNameKey(), name);
    return name;
}

//! \brief Looks the frame colour of the quality up in the colour table
const std::string& ItemInstance::getQualityColour(Quality quality)
{
    return QUALITY_COLOURS.at(static_cast<size_t>(quality));
}

//! \brief Looks the colour of the frame image of the quality up in the frame tint table
const std::string& ItemInstance::getFrameTint(Quality quality)
{
    return FRAME_TINTS.at(static_cast<size_t>(quality));
}

//! \brief Reads the weapon power of the quality from the item settings.
double ItemInstance::getWeaponPower(Quality quality)
{
    static const std::array<std::string, 4> KEYS = {{"WeaponPowerPoor", "WeaponPowerCommon", "WeaponPowerRare",
        "WeaponPowerEpic"}};
    return ConfigManager::getSingleton().getItemSetting("ItemEffects", KEYS.at(static_cast<size_t>(quality)));
}

//! \brief A weapon item line is a weapon; without a line a Poor equipment is one unless it is a shield.
bool ItemInstance::isWeapon(const GameMap* map, const Weapon* heldWeapon) const
{
    if(!mPotionId.empty() || mSoulCrystal || mGhostItem != GhostItem::none)
        return false;
    const ItemDefinition* definition = resolveItemDefinition(mDefinitionId, map);
    if(definition != nullptr)
        return definition->getSlot() == "weapon";
    const Weapon* weapon = heldWeapon != nullptr ? heldWeapon : ConfigManager::getSingleton().getWeapon(mDefinitionId);
    return weapon != nullptr && weapon->getWeaponType() != "shield";
}

//! \brief Resolves the base price and adds per-bonus pricing for the rolled instance.
double ItemInstance::getPrice(const GameMap* map) const
{
    if(mSoulCrystal) return ConfigManager::getSingleton().getSoulCrystalPrice();
    // Ectoplasm, mana crystals and research books are used by the keeper and are never traded
    if(mGhostItem != GhostItem::none) return 0.0;
    if(!mPotionId.empty())
    {
        const PotionDefinition* potion = ConfigManager::getSingleton().getPotion(mPotionId);
        return potion == nullptr ? 0.0 : potion->getPrice();
    }
    const ItemDefinition* definition = resolveItemDefinition(mDefinitionId, map);
    if(definition == nullptr)
    {
        if(mQuality == Quality::poor && ConfigManager::getSingleton().getWeapon(mDefinitionId) != nullptr)
        {
            const ItemDefinition* poor = ConfigManager::getSingleton().getItem("POOR_Shield");
            if(poor != nullptr) return poor->getQuality(Quality::poor).mPrice;
        }
        return 0.0;
    }
    const ItemQuality& values = definition->getQuality(mQuality);
    return values.mPrice + values.mPricePerBonus * mBonuses.size();
}

//! \brief Resolves the level gate of this particular quality or potion size.
uint32_t ItemInstance::getLevelMin(const GameMap* map) const
{
    if(!mPotionId.empty())
    {
        const PotionDefinition* potion = ConfigManager::getSingleton().getPotion(mPotionId);
        return potion == nullptr ? 1 : potion->getLevelMin();
    }
    const ItemDefinition* definition = resolveItemDefinition(mDefinitionId, map);
    return definition == nullptr ? 1 : definition->getQuality(mQuality).mLevelMin;
}

//! \brief A Poor weapon or shield shows the own Poor picture of its equipment "<Equipment name>_poor" (plan section 8);
//! every other item shows the picture getFallbackImageName gives.
std::string ItemInstance::getImageName(const Weapon* heldWeapon) const
{
    if(mQuality == Quality::poor && mPotionId.empty() && !mSoulCrystal && mGhostItem == GhostItem::none)
    {
        const Weapon* weapon = heldWeapon != nullptr ? heldWeapon : ConfigManager::getSingleton().getWeapon(mDefinitionId);
        if(weapon != nullptr)
            return weapon->getName() + "_poor";
    }
    return getFallbackImageName(heldWeapon);
}

//! \brief Prefers the exact spawn equipment's base picture, then a matching weapon class, otherwise the catalogue image;
//! for a Poor weapon or shield this is the picture shown while its own Poor picture is not in the atlas.
std::string ItemInstance::getFallbackImageName(const Weapon* heldWeapon) const
{
    // The ghost goods share the crystal picture until pictures of their own exist
    if(mSoulCrystal || mGhostItem != GhostItem::none) return "soul_crystal";
    if(!mPotionId.empty())
    {
        const PotionDefinition* potion = ConfigManager::getSingleton().getPotion(mPotionId);
        return potion == nullptr ? std::string() : potion->getImage();
    }
    if(mQuality == Quality::poor)
    {
        const Weapon* weapon = heldWeapon != nullptr ? heldWeapon : ConfigManager::getSingleton().getWeapon(mDefinitionId);
        if(weapon != nullptr)
        {
            const std::string slot = weapon->getWeaponType() == "shield" ? "shield" : "weapon";
            for(const ItemDefinition* definition : ConfigManager::getSingleton().getItems())
                if(definition->getSlot() == slot && definition->getWeaponClass() == weapon->getWeaponType() &&
                   definition->getPoorEquipment() == weapon->getName() &&
                   definition->getQuality(Quality::common).mAvailable)
                    return definition->getId() + "_base";
            for(const ItemDefinition* definition : ConfigManager::getSingleton().getItems())
                if(definition->getSlot() == slot && definition->getWeaponClass() == weapon->getWeaponType() &&
                   definition->getQuality(Quality::common).mAvailable)
                    return definition->getId() + "_base";
            return std::string();
        }
        return mDefinitionId;
    }
    return mDefinitionId + "_" + QUALITY_SUFFIXES.at(static_cast<size_t>(mQuality));
}

//! \brief Builds the shared tooltip; spawn fallbacks show the actual held weapon's base values without rolling an item,
//! a worn weapon item keeps its own name and shows the base values (damage) of the weapon its wearer holds.
//! Every value line names what it is and a value of 0 is left out (plan INGAME-QS-11 K6).
std::string ItemInstance::describe(const GameMap* map, const Weapon* heldWeapon) const
{
    std::string text = "[colour='" + QUALITY_COLOURS.at(static_cast<size_t>(mQuality)) + "']" +
        (heldWeapon == nullptr || resolveItemDefinition(mDefinitionId, map) != nullptr ? getDisplayName(map) :
        heldWeapon->getDisplayName())
        + "[colour='FFFFFFFF']";
    if(heldWeapon != nullptr)
    {
        std::ostringstream values;
        values << "\n" << translateWith("ui.item.quality", "quality", qualityDisplayName(mQuality))
            << "\n" << translateWith("ui.item.type", "type", heldWeapon->getWeaponType())
            << "\n" << translateWith("ui.item.hands", "hands", std::to_string(heldWeapon->getHands()));
        for(const std::string& line : describeWeaponValueLines(*heldWeapon))
            values << "\n" << line;
        text += values.str();
    }
    // A weapon carries its power: the factor on the main output of its wearer (plan DROP-ITEMS-ROSTER 11.3f)
    if(isWeapon(map, heldWeapon))
        text += "\n" + weaponPowerLine(mQuality);
    for(const std::pair<std::string, double>& bonus : mBonuses)
    {
        text += "\n" + bonusName(bonus.first) + " +" + itemNumber(bonus.second);
        if(bonus.first.find('%') != std::string::npos)
            text += "%";
    }
    for(const std::pair<std::string, double>& effect : mEffects)
        text += "\n" + ItemEffects::getName(effect.first) + " " + itemNumber(effect.second);
    return text + "\n" + translateWith("ui.item.level", "level", std::to_string(getLevelMin(map)));
}

//! \brief Builds the item card tooltip (owner decision 1026, finding 5): large name and quality in the quality colour,
//! the price after a gold coin, a short left-aligned list of the values and the level in grey. The values are those of
//! describe(); the window draws the thick frame in the quality colour (Gui::setItemTooltip). With a held weapon an item
//! line keeps its own name; only a spawn fallback takes the name of the held equipment.
std::string ItemInstance::describeTooltip(const GameMap* map, const Weapon* heldWeapon, int32_t coinSize,
    const std::vector<std::string>& advantageLines) const
{
    const std::string quality = "[colour='" + QUALITY_COLOURS.at(static_cast<size_t>(mQuality)) + "']";
    const std::string size = std::to_string(std::max<int32_t>(coinSize, 1));
    std::ostringstream text;
    text << "[font='MedievalSharp-13']" << quality
        << (heldWeapon == nullptr || resolveItemDefinition(mDefinitionId, map) != nullptr ? getDisplayName(map) :
        heldWeapon->getDisplayName())
        << "\n[font='MedievalSharp-10']" << quality << qualityDisplayName(mQuality)
        << "     [colour='FFF2C860'][image-size='w:" << size << " h:" << size << "'][image='OpenDungeonsIcons/GoldCoin'] "
        << itemNumber(getPrice(map)) << "[colour='FFE8DCC0']";
    if(heldWeapon != nullptr)
    {
        text << "\n" << translateWith("ui.item.type", "type", heldWeapon->getWeaponType())
            << "\n" << translateWith("ui.item.hands", "hands", std::to_string(heldWeapon->getHands()));
        for(const std::string& line : describeWeaponValueLines(*heldWeapon))
            text << "\n" << line;
    }
    // A weapon carries its power: the factor on the main output of its wearer (plan DROP-ITEMS-ROSTER 11.3f)
    if(isWeapon(map, heldWeapon))
        text << "\n" << weaponPowerLine(mQuality);
    for(const std::pair<std::string, double>& bonus : mBonuses)
    {
        text << "\n" << bonusName(bonus.first) << " +" << itemNumber(bonus.second);
        if(bonus.first.find('%') != std::string::npos)
            text << "%";
    }
    for(const std::pair<std::string, double>& effect : mEffects)
        text << "\n" << ItemEffects::getName(effect.first) << " " << itemNumber(effect.second);
    // The weapon advantages, each in its active or greyed colour; the colour of the values follows again
    for(const std::string& line : advantageLines)
        text << "\n" << line << "[colour='FFE8DCC0']";
    text << "\n[colour='FF9A9080']" << translateWith("ui.item.level", "level", std::to_string(getLevelMin(map)));
    return text.str();
}
