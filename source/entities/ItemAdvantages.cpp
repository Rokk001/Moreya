#include "entities/ItemAdvantages.h"

#include "utils/DisplayText.h"
#include "utils/Translation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

namespace
{
static const std::string ACTIVE_COLOUR = "[colour='FFE8DCC0']";
static const std::string INACTIVE_COLOUR = "[colour='FF7A7468']";

//! \brief The text in lower case, to compare path names as the skill tree does.
std::string lowerText(const std::string& text)
{
    std::string result = text;
    for(std::string::size_type index = 0; index < result.size(); ++index)
        result[index] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[index])));
    return result;
}

//! \brief Reads a whole number text; false when the text is not one number.
bool parseValue(const std::string& text, double& value)
{
    std::istringstream stream(text);
    if(!(stream >> value))
        return false;
    stream >> std::ws;
    return stream.eof();
}

//! \brief Writes a number with at most three decimals and without trailing zeros, as the config writes it.
std::string valueText(double value)
{
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(3) << value;
    std::string text = stream.str();
    while(!text.empty() && text[text.size() - 1] == '0')
        text.erase(text.size() - 1);
    if(!text.empty() && text[text.size() - 1] == '.')
        text.erase(text.size() - 1);
    return text;
}

//! \brief Writes a number for the player: whole numbers without decimals, else one decimal.
std::string displayNumber(double value)
{
    const double rounded = std::round(value * 10.0) / 10.0;
    std::ostringstream stream;
    if(rounded == std::floor(rounded))
        stream << std::fixed << std::setprecision(0) << rounded;
    else
        stream << std::fixed << std::setprecision(1) << rounded;
    return stream.str();
}

//! \brief The language key of the tree advantage wording of a skill kind (lasts longer, heals more, more damage, ...).
std::string treeWordingKey(const std::string& kind)
{
    if(kind == "TAUNT" || kind == "HOLD" || kind == "RAISEDEAD")
        return "ui.itemadvantage.tree.lasts";
    if(kind == "WHIRLWIND")
        return "ui.itemadvantage.tree.stun";
    if(kind == "PARRY_COUNTER")
        return "ui.itemadvantage.tree.triggers";
    if(kind.compare(0, 5, "HEAL_") == 0 || kind.compare(0, 4, "HOT_") == 0)
        return "ui.itemadvantage.tree.heals";
    if(kind.compare(0, 7, "SHIELD_") == 0)
        return "ui.itemadvantage.tree.absorbs";
    if(kind == "AURA_ALLY_StrengthChange" || kind == "BUFF_SELF_StrengthChange")
        return "ui.itemadvantage.tree.strength";
    if(kind == "POISON")
        return "ui.itemadvantage.tree.poison";
    if(kind == "PASSIVE_dr%")
        return "ui.itemadvantage.tree.defense";
    if(kind == "PASSIVE_crit")
        return "ui.itemadvantage.tree.crit";
    if(kind == "PASSIVE_dig%")
        return "ui.itemadvantage.tree.digging";
    if(kind == "PASSIVE_claim%")
        return "ui.itemadvantage.tree.speed";
    return "ui.itemadvantage.tree.damage";
}

//! \brief The duration in turns of a skill at a rank that the tree advantage lengthens: the rank value of TAUNT and
//! HOLD, the stun of the "push/stun" value of WHIRLWIND, the duration of the line of RAISEDEAD; 0 when it has none.
double durationTurns(const CreatureSkillTree::SkillDef& skill, uint32_t rank)
{
    if(skill.mKind == "WHIRLWIND")
    {
        if(skill.mValues.empty())
            return 0.0;
        const std::string& value = skill.mValues[std::min<size_t>(std::max<uint32_t>(rank, 1), skill.mValues.size()) - 1];
        const std::string::size_type slash = value.find('/');
        double stun = 0.0;
        return (slash != std::string::npos && parseValue(value.substr(slash + 1), stun)) ? stun : 0.0;
    }
    if(skill.mKind != "RAISEDEAD")
        return CreatureSkillTree::rankValue(skill, std::max<uint32_t>(rank, 1));
    // "RaiseDead cooldown warmup LevelMin RangeMax MaxRaised EffectDuration CreatureClass"
    std::istringstream line(skill.mBaseLine);
    std::string token;
    double duration = 0.0;
    for(uint32_t index = 0; index <= 6 && (line >> token); ++index)
        if(index == 6 && !parseValue(token, duration))
            return 0.0;
    return duration;
}

//! \brief The name of a creature class in the chosen language.
std::string advantageCreatureName(const std::string& className)
{
    return DisplayText::translated(DisplayText::makeKey("creature", className), className);
}

//! \brief The name of a skill path in the chosen language.
std::string advantagePathName(const std::string& path)
{
    return DisplayText::translated(DisplayText::makeKey("skill.path", path), path);
}

//! \brief The creature advantage text, for example "Orc: +5 % Maximum health".
std::string creatureAdvantageText(const ItemDefinition& definition)
{
    const std::pair<std::string, double>& bonus = definition.getCreatureBonus();
    return Translation::tr("ui.itemadvantage.creature", {{"creature", advantageCreatureName(definition.getCreature())},
        {"value", displayNumber(bonus.second)}, {"bonus", itemBonusName(bonus.first)}});
}
}

std::vector<std::pair<std::string, uint32_t>> ItemAdvantages::pathPoints(
    const CreatureSkillTree::SkillTreeConfig& config, const CreatureSkillTree::TypeInfo& type,
    const CreatureSkillTree::SkillBuild& build)
{
    std::vector<std::pair<std::string, uint32_t>> points;
    for(const std::string& path : config.getPathNames(type))
    {
        uint32_t sum = 0;
        for(uint32_t tier = 1; tier <= CreatureSkillTree::MAX_TIER; ++tier)
        {
            std::string id = config.findPathSkill(type.mGroup, path, tier);
            if(id.empty())
                id = config.findPathSkill(type.mFamily, path, tier);
            if(id.empty())
                continue;
            uint32_t rank = CreatureSkillTree::getRank(build, id);
            // The free rank of the pre-skill is no skill point
            if(id == type.mPreSkill && rank > 0)
                --rank;
            sum += rank;
        }
        points.push_back(std::make_pair(path, sum));
    }
    return points;
}

std::set<std::string> ItemAdvantages::skilledPaths(const CreatureSkillTree::SkillTreeConfig& config,
    const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build)
{
    std::set<std::string> paths;
    for(const std::pair<std::string, uint32_t>& entry : pathPoints(config, type, build))
        if(entry.second > 0)
            paths.insert(lowerText(entry.first));
    return paths;
}

ItemAdvantages::Wearer ItemAdvantages::makeWearer(const CreatureSkillTree::SkillTreeConfig& config,
    const std::string& className, const CreatureSkillTree::TypeInfo& type, const CreatureSkillTree::SkillBuild& build)
{
    Wearer wearer;
    wearer.mClassName = className;
    wearer.mSkilledPaths = skilledPaths(config, type, build);
    wearer.mBuild = &build;
    return wearer;
}

bool ItemAdvantages::isCreatureAdvantageFor(const ItemDefinition& definition, const std::string& className)
{
    return !className.empty() && definition.getCreature() == className && !definition.getCreatureBonus().first.empty();
}

std::string ItemAdvantages::skillPath(const CreatureSkillTree::SkillTreeConfig& config, const std::string& skillId)
{
    const CreatureSkillTree::SkillDef* skill = config.findSkill(skillId);
    return skill == nullptr ? std::string() : skill->mPath;
}

bool ItemAdvantages::isTreeAdvantageActive(const CreatureSkillTree::SkillTreeConfig& config,
    const std::string& skillId, const std::set<std::string>& skilledPaths)
{
    const std::string path = skillPath(config, skillId);
    return !path.empty() && skilledPaths.count(lowerText(path)) != 0;
}

double ItemAdvantages::treeBonusPercent(const CreatureSkillTree::SkillTreeConfig& config,
    const std::vector<std::pair<const ItemDefinition*, Quality>>& worn, const std::string& skillId,
    const std::set<std::string>& skilledPaths)
{
    if(!isTreeAdvantageActive(config, skillId, skilledPaths))
        return 0.0;
    double percent = 0.0;
    for(const std::pair<const ItemDefinition*, Quality>& item : worn)
    {
        if(item.first == nullptr)
            continue;
        for(const std::pair<std::string, double>& bonus : item.first->getQuality(item.second).mTreeBonuses)
            if(bonus.first == skillId)
                percent += bonus.second;
    }
    return percent;
}

bool ItemAdvantages::isScalableKind(const std::string& kind)
{
    return !kind.empty();
}

std::string ItemAdvantages::scaleRankValue(const std::string& kind, const std::string& value, double factor)
{
    if(factor == 1.0 || !isScalableKind(kind))
        return value;
    // WHIRLWIND "push/stun": the stun lasts longer (owner decision for the Vermin tree), the push stays
    if(kind == "FLURRY" || kind == "WHIRLWIND")
    {
        const std::string::size_type slash = value.find('/');
        double blowFactor = 0.0;
        if(slash == std::string::npos || !parseValue(value.substr(slash + 1), blowFactor))
            return value;
        return value.substr(0, slash + 1) + valueText(blowFactor * factor);
    }
    double number = 0.0;
    if(!parseValue(value, number))
        return value;
    // Factors above 1 (strength changes, the damage factor of a mark) grow by their share above 1
    if(kind == "AURA_ALLY_StrengthChange" || kind == "BUFF_SELF_StrengthChange" || kind == "BUFF_SELF_SpeedChange" ||
       kind == "MARK")
        return valueText(1.0 + (number - 1.0) * factor);
    // Factors below 1 (weaken, slow) grow by their share below 1, never below 0
    if(kind == "DEBUFF_Weak" || kind == "DEBUFF_Slow")
        return valueText(std::max(0.0, 1.0 - (1.0 - number) * factor));
    return valueText(number * factor);
}

std::string ItemAdvantages::scaleRaiseDeadDuration(const std::string& line, double factor)
{
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while(stream >> token)
        tokens.push_back(token);
    double duration = 0.0;
    if(tokens.size() != 8 || tokens[0] != "RaiseDead" || !parseValue(tokens[6], duration))
        return line;
    tokens[6] = valueText(std::round(duration * factor));
    std::string result;
    for(const std::string& part : tokens)
        result += (result.empty() ? "" : " ") + part;
    return result;
}

bool ItemAdvantages::isDurationKind(const std::string& kind)
{
    return kind == "TAUNT" || kind == "HOLD" || kind == "RAISEDEAD" || kind == "WHIRLWIND";
}

std::vector<std::string> ItemAdvantages::describeLines(const CreatureSkillTree::SkillTreeConfig& config,
    const ItemDefinition& definition, Quality quality, const Wearer& wearer, double turnsPerSecond)
{
    std::vector<std::string> lines;
    if(!definition.getCreature().empty() && !definition.getCreatureBonus().first.empty())
    {
        const bool active = isCreatureAdvantageFor(definition, wearer.mClassName);
        lines.push_back((active ? ACTIVE_COLOUR : INACTIVE_COLOUR) + creatureAdvantageText(definition));
    }
    for(const std::pair<std::string, double>& bonus : definition.getQuality(quality).mTreeBonuses)
    {
        const CreatureSkillTree::SkillDef* skill = config.findSkill(bonus.first);
        if(skill == nullptr)
            continue;
        const bool active = isTreeAdvantageActive(config, bonus.first, wearer.mSkilledPaths);
        std::map<std::string, std::string> values;
        values["tree"] = advantagePathName(skill->mPath);
        values["skill"] = skill->getDisplayText();
        values["percent"] = displayNumber(bonus.second);
        std::string text = Translation::tr(treeWordingKey(skill->mKind), values);
        // A longer duration shows the time of the wearer's rank (rank 1 without a rank) in seconds
        if(isDurationKind(skill->mKind) && turnsPerSecond > 0.0)
        {
            const uint32_t rank = wearer.mBuild == nullptr ? 0 : CreatureSkillTree::getRank(*wearer.mBuild, skill->mId);
            const double turns = durationTurns(*skill, rank);
            if(turns > 0.0)
            {
                values["seconds"] = displayNumber(turns * (1.0 + bonus.second / 100.0) / turnsPerSecond);
                values["base"] = displayNumber(turns / turnsPerSecond);
                text += " " + Translation::tr("ui.itemadvantage.tree.seconds", values);
            }
        }
        lines.push_back((active ? ACTIVE_COLOUR : INACTIVE_COLOUR) + text);
    }
    return lines;
}

std::string ItemAdvantages::describeActive(const CreatureSkillTree::SkillTreeConfig& config,
    const std::vector<std::pair<const ItemDefinition*, Quality>>& worn, const Wearer& wearer)
{
    std::vector<std::string> parts;
    for(const std::pair<const ItemDefinition*, Quality>& item : worn)
    {
        if(item.first == nullptr)
            continue;
        if(isCreatureAdvantageFor(*item.first, wearer.mClassName))
            parts.push_back(creatureAdvantageText(*item.first));
        for(const std::pair<std::string, double>& bonus : item.first->getQuality(item.second).mTreeBonuses)
        {
            const CreatureSkillTree::SkillDef* skill = config.findSkill(bonus.first);
            if(skill == nullptr || !isTreeAdvantageActive(config, bonus.first, wearer.mSkilledPaths))
                continue;
            parts.push_back(Translation::tr("ui.itemadvantage.tree.short", {{"tree", advantagePathName(skill->mPath)},
                {"skill", skill->getDisplayText()}, {"percent", displayNumber(bonus.second)}}));
        }
    }
    std::string text;
    for(const std::string& part : parts)
        text += (text.empty() ? "" : ", ") + part;
    return text;
}

std::vector<std::string> ItemAdvantages::wornMeshNames(const std::string& poorMesh, Quality quality,
    const std::string& slot, const std::string& path, bool wearerHasTree)
{
    static const std::array<std::string, 4> QUALITY_SUFFIXES = {{"poor", "common", "rare", "epic"}};
    std::vector<std::string> names;
    if(quality == Quality::poor)
    {
        names.push_back(poorMesh);
        return names;
    }
    const std::string& suffix = QUALITY_SUFFIXES.at(static_cast<size_t>(quality));
    if(slot == "weapon" && wearerHasTree && !path.empty())
        names.push_back(poorMesh + "_" + path + "_" + suffix);
    names.push_back(poorMesh + "_" + suffix);
    return names;
}

bool ItemAdvantages::weaponPowerApplies(const std::string& group, WeaponPowerUse use)
{
    switch(use)
    {
        case WeaponPowerUse::attack:
            return true;
        case WeaponPowerUse::damageSkill:
            return group == "warrior" || group == "skirmisher" || group == "marksman" || group == "mage";
        case WeaponPowerUse::heal:
            return group == "healer" || group == "tank";
        case WeaponPowerUse::work:
            return group == "worker";
    }
    return false;
}

bool ItemAdvantages::weaponPowerScalesSkill(const std::string& group, const std::string& kind)
{
    if(group == "tank")
        return kind == "BUFF_SELF_Defense" || kind == "AURA_ALLY_Defense" || kind == "BUFF_ALLY_Defense" ||
            kind == "DEFENSE_BOOST";
    if(group == "supporter")
        return kind == "AURA_ALLY_StrengthChange" || kind == "AURA_ALLY_Defense" || kind == "DEBUFF_Weak" ||
            kind == "DEBUFF_Slow" || kind == "CURSE_DOT" || kind == "MARK";
    return false;
}

const std::string& ItemAdvantages::activeColour()
{
    return ACTIVE_COLOUR;
}

const std::string& ItemAdvantages::inactiveColour()
{
    return INACTIVE_COLOUR;
}
