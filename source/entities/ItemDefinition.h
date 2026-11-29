#ifndef ITEMDEFINITION_H
#define ITEMDEFINITION_H

#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

class ODPacket;

//! \brief Quality shared by item definitions, instances and their visual presentation.
enum class Quality : int32_t { poor, common, rare, epic };

//! \brief Returns the spelling used in definition files and player displays.
const std::string& qualityName(Quality quality);
//! \brief The name of a quality as the player sees it, in the chosen language (the catalogue spelling stays the id).
std::string qualityDisplayName(Quality quality);
//! \brief The readable text of an item bonus kind in the chosen language (the language entry "ui.itembonus.<name>"),
//! or the kind itself when it is unknown.
std::string itemBonusName(const std::string& kind);
//! \brief Parses a quality name without accepting unknown qualities.
bool parseQuality(const std::string& name, Quality& quality);
//! \brief Writes a quality as an int32 value.
ODPacket& operator <<(ODPacket& packet, Quality quality);
//! \brief Reads a quality encoded as an int32 value.
ODPacket& operator >>(ODPacket& packet, Quality& quality);

//! \brief One ordered bonus and its inclusive roll range.
struct ItemBonusRange
{
    //! \brief Creates an empty roll range.
    ItemBonusRange() : mMinimum(0.0), mMaximum(0.0) {}
    //! \brief Bonus kind as written in the catalogue.
    std::string mKind;
    //! \brief Inclusive lower and upper bounds of the rolled value.
    double mMinimum;
    double mMaximum;
};

//! \brief Values and ordered rolls belonging to one quality of an item line.
struct ItemQuality
{
    //! \brief Creates an unavailable quality until it is read from a definition.
    ItemQuality() : mAvailable(false), mLevelMin(1), mPrice(0.0), mPricePerBonus(0.0),
        mBonusMinimum(0), mBonusMaximum(0) {}
    //! \brief Whether the item line defines this quality.
    bool mAvailable;
    //! \brief Player-facing item name for this quality.
    std::string mDisplay;
    //! \brief Minimum creature level required to equip this quality.
    uint32_t mLevelMin;
    //! \brief Fixed base price and extra price for each rolled bonus.
    double mPrice;
    double mPricePerBonus;
    //! \brief Inclusive range of the number of ordered bonus lines to roll.
    uint32_t mBonusMinimum;
    uint32_t mBonusMaximum;
    //! \brief Ordered roll ranges, with the primary bonus first.
    std::vector<ItemBonusRange> mBonuses;
    //! \brief Fixed effect ids and values carried by this quality.
    std::vector<std::pair<std::string, double>> mEffects;
    //! \brief Skill tree advantages of a creature weapon item: the id of the strengthened skill of creatureSkills.cfg
    //! and its strengthening in percent; they act only for a wearer that skilled the tree of that skill.
    std::vector<std::pair<std::string, double>> mTreeBonuses;
};

//! \brief Immutable item line with an ordered bonus catalogue for each quality.
class ItemDefinition
{
public:
    //! \brief Reads the contents after an opening Item tag, returning null for invalid data.
    static ItemDefinition* load(std::stringstream& stream);
    //! \brief Returns the unique definition id.
    const std::string& getId() const { return mId; }
    //! \brief Returns the equipment slot named by the catalogue.
    const std::string& getSlot() const { return mSlot; }
    //! \brief Returns the skill path for which the line was made.
    const std::string& getPath() const { return mPath; }
    //! \brief Returns the group or the family marker.
    const std::string& getGroup() const { return mGroup; }
    //! \brief Returns the required spawn weapon type, or none.
    const std::string& getWeaponClass() const { return mWeaponClass; }
    //! \brief Returns the representative equipment used to preview a weapon line.
    const std::string& getPoorEquipment() const { return mPoorEquipment; }
    //! \brief Returns the creature class the weapon item belongs to, empty for every other item line.
    const std::string& getCreature() const { return mCreature; }
    //! \brief Returns the creature advantage (bonus kind and value) that acts only for the creature of the item; the
    //! kind is empty when the line has none.
    const std::pair<std::string, double>& getCreatureBonus() const { return mCreatureBonus; }
    //! \brief Returns one quality's bonuses, price and presentation.
    const ItemQuality& getQuality(Quality quality) const;
    //! \brief Returns the key of the language files that holds the name of one quality, for example
    //! "item.poor_head.poor.name".
    std::string getNameKey(Quality quality) const;
    //! \brief Returns the name of one quality in the chosen language; the English Display of the catalogue while the
    //! language files have no text for it.
    std::string getDisplayText(Quality quality) const;
    //! \brief Writes a complete definition block for network transfer.
    void exportToStream(std::ostream& stream) const;
    //! \brief Transfers a definition as its canonical textual block.
    void exportToPacket(ODPacket& packet) const;
    //! \brief Reads a network definition without adopting malformed data.
    static ItemDefinition* loadFromPacket(ODPacket& packet);

private:
    //! \brief Unique catalogue id and the equipment slot of the item line.
    std::string mId;
    std::string mSlot;
    //! \brief Intended skill path and its creature group or family marker.
    std::string mPath;
    std::string mGroup;
    //! \brief Required weapon type and representative Poor equipment for previews.
    std::string mWeaponClass;
    std::string mPoorEquipment;
    //! \brief Creature class of a creature weapon item (empty otherwise) and its creature advantage.
    std::string mCreature;
    std::pair<std::string, double> mCreatureBonus;
    //! \brief Quality-specific values indexed by the four Quality enum values.
    std::array<ItemQuality, 4> mQualities;
};

#endif
