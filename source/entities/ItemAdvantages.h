#ifndef ITEMADVANTAGES_H
#define ITEMADVANTAGES_H

#include "creatureskill/CreatureSkillTree.h"
#include "entities/ItemDefinition.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

//! \brief The two advantages of a creature weapon item: the creature advantage (a bonus that acts only for the
//! creature the weapon belongs to, while it wears that weapon) and the skill tree advantages (a strengthening of one
//! skill that acts only for a wearer with at least one skill point in the tree of that skill, the free rank of the
//! pre-skill not counted). The rules only depend on the item catalogue and the skill tree rules, so they can be tested
//! on their own.
namespace ItemAdvantages
{
//! \brief What the advantage rules need to know about a wearer.
struct Wearer
{
    //! \brief Creates an unknown wearer: no advantage of an item acts for it.
    Wearer() : mBuild(nullptr) {}
    //! \brief Creature class name as in creatures.cfg (for example Orc), empty for an unknown wearer.
    std::string mClassName;
    //! \brief The paths the wearer skilled, in lower case.
    std::set<std::string> mSkilledPaths;
    //! \brief The skill state of the wearer (the ranks of its skills), nullptr for an unknown wearer.
    const CreatureSkillTree::SkillBuild* mBuild;
};

//! \brief The skill points of every path of a type in the order of SkillTreeConfig::getPathNames: the ranks of its
//! tier 1 to 3 skills, the free rank of the pre-skill not counted.
std::vector<std::pair<std::string, uint32_t>> pathPoints(const CreatureSkillTree::SkillTreeConfig& config,
    const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build);
//! \brief The paths (lower case) in which the build has at least one skill point, the free pre-skill rank not counted.
std::set<std::string> skilledPaths(const CreatureSkillTree::SkillTreeConfig& config,
    const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build);
//! \brief Builds the wearer facts of a creature type and its skill state.
Wearer makeWearer(const CreatureSkillTree::SkillTreeConfig& config, const std::string& className,
    const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build);
//! \brief True when the item line is a weapon item of the creature class and has a creature advantage.
bool isCreatureAdvantageFor(const ItemDefinition& definition, const std::string& className);
//! \brief The path (as written in creatureSkills.cfg) of the skill a tree advantage strengthens, empty when unknown.
std::string skillPath(const CreatureSkillTree::SkillTreeConfig& config, const std::string& skillId);
//! \brief True when the tree advantage of the skill acts for a wearer with these skilled paths.
bool isTreeAdvantageActive(const CreatureSkillTree::SkillTreeConfig& config, const std::string& skillId,
    const std::set<std::string>& skilledPaths);
//! \brief The sum in percent of the tree advantages for the skill that act for the wearer, over the worn items
//! (definition and quality of each worn item).
double treeBonusPercent(const CreatureSkillTree::SkillTreeConfig& config,
    const std::vector<std::pair<const ItemDefinition*, Quality>>& worn, const std::string& skillId,
    const std::set<std::string>& skilledPaths);
//! \brief True when a tree advantage strengthens skills of this kind (every named kind).
bool isScalableKind(const std::string& kind);
//! \brief The rank value of a skill strengthened by a factor (1 + percent / 100): a factor value of a strength change
//! (AURA_ALLY_StrengthChange, BUFF_SELF_StrengthChange, BUFF_SELF_SpeedChange, MARK) grows by its share above 1, the
//! factor of a weaken or slow (DEBUFF_Weak, DEBUFF_Slow) by its share below 1 (never below 0), a FLURRY "blows/factor" grows in
//! its factor, a WHIRLWIND "push/stun" in its stun (the stun lasts longer), every other number (duration, chance, heal, shield, damage, passive value) is multiplied. A value that
//! is not a number, a kind that is not scalable and a factor of 1 return the value unchanged.
std::string scaleRankValue(const std::string& kind, const std::string& value, double factor);
//! \brief The RaiseDead skill line "RaiseDead cooldown warmup LevelMin RangeMax MaxRaised EffectDuration CreatureClass"
//! with its EffectDuration (whole turns) times the factor, rounded to whole turns; another line is returned unchanged.
std::string scaleRaiseDeadDuration(const std::string& line, double factor);
//! \brief True when the strengthening of the skill kind makes it last longer (its rank value, the stun of WHIRLWIND
//! or, for RAISEDEAD, the duration of its line is a time in turns).
bool isDurationKind(const std::string& kind);
//! \brief The tooltip lines of the advantages of an item: the creature advantage, then each tree advantage of the
//! quality, every line in the active colour when it acts for the wearer and greyed out otherwise; times in seconds.
//! \param turnsPerSecond The game turns per second, to show durations in seconds.
std::vector<std::string> describeLines(const CreatureSkillTree::SkillTreeConfig& config,
    const ItemDefinition& definition, Quality quality, const Wearer& wearer, double turnsPerSecond);
//! \brief The short text of the advantages that act now for a wearer (for the Dungeonbook values page), for example
//! "Orc: +5 % Maximum health, Ironclad: Taunt +30 %"; empty when none acts.
std::string describeActive(const CreatureSkillTree::SkillTreeConfig& config,
    const std::vector<std::pair<const ItemDefinition*, Quality>>& worn, const Wearer& wearer);
//! \brief The mesh names (without ".mesh") a worn hand item may show, the preferred first: a weapon item of a wearer
//! with a skill tree shows the wearer's own weapon model for the tree and quality of the item
//! "<PoorMesh>_<Path>_<quality>", then "<PoorMesh>_<quality>"; the champion (no skill tree), shields and a Poor item
//! show "<PoorMesh>_<quality>" (Poor: the Poor mesh itself).
//! \param poorMesh The mesh name of the wearer's own Poor equipment without ".mesh".
//! \param slot The slot of the worn item line ("weapon", "shield"), empty without an item line.
//! \param path The path of the worn item line.
//! \param wearerHasTree True when the wearer has a skill group or family (every creature but the champion).
std::vector<std::string> wornMeshNames(const std::string& poorMesh, Quality quality, const std::string& slot,
    const std::string& path, bool wearerHasTree);
//! \brief What the weapon power (the factor of the weapon's quality, plan DROP-ITEMS-ROSTER 11.3f) acts on.
enum class WeaponPowerUse
{
    //! The damage of normal attacks (every class).
    attack,
    //! The damage of damage skills, poison, bleed and burn included (warrior, skirmisher, marksman, mage).
    damageSkill,
    //! Healing amounts and shield strength (healer; tank: its self heals).
    heal,
    //! Digging and claiming speed (worker).
    work
};
//! \brief True when the weapon power of a creature of the skill group acts on the use.
bool weaponPowerApplies(const std::string& group, WeaponPowerUse use);
//! \brief True when the weapon power strengthens the value of a skill tree skill of the kind for the group: the
//! defense buffs of the tank (BUFF_SELF_Defense, AURA_ALLY_Defense, BUFF_ALLY_Defense, its DEFENSE_BOOST defence) and the
//! auras and debuffs of the supporter (AURA_ALLY_StrengthChange, AURA_ALLY_Defense, DEBUFF_Weak, DEBUFF_Slow, CURSE_DOT,
//! MARK); durations and passive percentages are never multiplied.
bool weaponPowerScalesSkill(const std::string& group, const std::string& kind);
//! \brief The colour tag of an advantage line that acts for the wearer.
const std::string& activeColour();
//! \brief The colour tag of an advantage line that does not act for the wearer.
const std::string& inactiveColour();
}

#endif // ITEMADVANTAGES_H
