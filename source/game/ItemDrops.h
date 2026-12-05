#ifndef ITEMDROPS_H
#define ITEMDROPS_H

#include "creatureskill/CreatureSkillTree.h"
#include "entities/ItemInstance.h"

#include <array>
#include <functional>

class Creature;
class Weapon;

//! \brief Uses the configured hero/portal probabilities without tuning their values.
namespace ItemDrops
{
//! \brief A source of uniform numbers in [0, 1) for the outfit decisions; the game uses the server random generator.
typedef std::function<double()> DrawSource;
//! \brief Outfits a newly arrived hero, portal creature or (at the start of a level) neutral creature by the outfit
//! rule (each body, potion and inventory slot rolled separately), retaining unwanted items as carried junk.
//! \param kind "hero", "portal" or "neutral"; only heroes may also carry a ghost product.
void outfit(Creature& creature, const std::string& kind);
//! \brief The outfit rule with a controllable source for its decisions (slot chances, qualities, main skill tree,
//! Poor slots and potions); which line of a matching quality is taken stays with the item roll of the map.
void outfit(Creature& creature, const std::string& kind, const DrawSource& draw);
//! \brief The chance that one outfit slot of a creature of the level gets an item: OutfitSlotBase plus
//! OutfitSlotPerLevel per level.
double outfitSlotChance(uint32_t level);
//! \brief The shares of Poor, Common, Rare and Epic of a filled outfit slot at the level: the linear hero quality
//! distribution, with the share of every quality the level may not wear (Rare below OutfitRareLevel, Epic below
//! OutfitEpicLevel) split proportionally over the allowed qualities.
std::array<double, 4> outfitQualityShares(uint32_t level);
//! \brief The quality of a filled outfit slot for a uniform draw in [0, 1).
Quality outfitQuality(uint32_t level, double draw);
//! \brief The potion id of an outfit potion slot: healing or the potion of the skill group (strength for tank and
//! warrior, dexterity for skirmisher and marksman, mana for mage, healer and supporter, vitality otherwise), small up
//! to the level before HeroDropMediumLevel, medium from it, large from HeroDropLargeLevel; from
//! HeroSpecialPotionLevel Lifespring and Thaw each take HeroSpecialPotionShare of the slots.
//! \param kindDraw A uniform number in [0, 1) choosing healing or the group potion.
//! \param specialDraw A uniform number in [0, 1) choosing Lifespring or Thaw.
std::string outfitPotion(const std::string& group, uint32_t level, double kindDraw, double specialDraw);
//! \brief The main skill tree of a skill state for the body slot items: the path with the most skill points (the free
//! pre-skill rank not counted); among equal paths, and so among all four paths without skill points, one at random.
//! \param draw A uniform number in [0, 1).
std::string mainSkillPath(const CreatureSkillTree::SkillTreeConfig& config, const CreatureSkillTree::TypeInfo& type,
    const CreatureSkillTree::SkillBuild& build, double draw);
//! \brief Creates a Poor instance referring to the wearer's existing spawn equipment.
std::unique_ptr<ItemInstance> poorWeapon(const Weapon& weapon);
//! \brief Resolves fixed instance lines and the three random-quality level/editor choices.
std::unique_ptr<ItemInstance> resolve(GameMap& map, const std::string& content);
//! \brief The chance that a hero carries a ghost product: the soul crystal chance times GhostHeroProductFactor, at most 1.
double heroGhostProductChance(double crystalChance);
//! \brief Picks the ghost product a hero carries by the configured weights: mana crystal, research book, level crystal.
//! \param draw A uniform number in [0, 1)
std::unique_ptr<ItemInstance> heroGhostProduct(double draw);
//! \brief Picks one of the three ghost products with equal chance, for a random item bag.
//! \param draw A uniform number in [0, 1)
std::unique_ptr<ItemInstance> randomGhostProduct(double draw);
}

#endif
