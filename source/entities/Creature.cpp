#include "ai/AiMind.h"
#include "creatureaction/CreatureActionHuntGhost.h"
#include <OgreBillboardChain.h>
#include <OgreParticleSystem.h>
/*
 *  Copyright (C) 2011-2017  OpenDungeons Team
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "entities/Creature.h"
#include "entities/GhostEntity.h"
#include "creaturemood/CreatureMoodDirt.h"
#include "creaturemood/CreatureMoodRested.h"
#include "creaturemood/CreatureMoodSlapped.h"
#include "entities/CreatureProgression.h"

#include "ODApplication.h"
#include "creatureaction/CreatureAction.h"
#include "creatureaction/CreatureActionClaimGroundTile.h"
#include "creatureaction/CreatureActionCarryEntity.h"
#include "creatureaction/CreatureActionClaimWallTile.h"
#include "creatureaction/CreatureActionDigTile.h"
#include "creatureaction/CreatureActionFight.h"
#include "creatureaction/CreatureActionFightFriendly.h"
#include "creatureaction/CreatureActionFindHome.h"
#include "creatureaction/CreatureActionFlee.h"
#include "creatureaction/CreatureActionGetFee.h"
#include "creatureaction/CreatureActionGoCallToWar.h"
#include "creatureaction/CreatureActionGoDefendHeart.h"
#include "creatureaction/CreatureActionGrabEntity.h"
#include "creatureaction/CreatureActionGroupFollow.h"
#include "creatureaction/CreatureActionGroupRetreat.h"
#include "creatureaction/CreatureActionLeaveDungeon.h"
#include "creatureaction/CreatureActionParkToTile.h"
#include "creatureaction/CreatureActionRampage.h"
#include "creatureaction/CreatureActionPossessed.h"
#include "creatureaction/CreatureActionReloadTrap.h"
#include "creatureaction/CreatureActionSearchDirtToClean.h"
#include "creatureaction/CreatureActionSearchDrink.h"
#include "creatureaction/CreatureActionSearchSpa.h"
#include "creatureaction/CreatureActionSearchEntityToCarry.h"
#include "creatureaction/CreatureActionSearchFood.h"
#include "creatureaction/CreatureActionSearchInfirmary.h"
#include "creatureaction/CreatureActionSearchGroundTileToClaim.h"
#include "creatureaction/CreatureActionSearchJob.h"
#include "creatureaction/CreatureActionSearchToilet.h"
#include "creatureaction/CreatureActionSearchTileToDig.h"
#include "creatureaction/CreatureActionSearchWallTileToClaim.h"
#include "creatureaction/CreatureActionSleep.h"
#include "creatureaction/CreatureActionStealFreeGold.h"
#include "creatureaction/CreatureActionTunnel.h"
#include "creatureaction/CreatureActionUseRoom.h"
#include "creatureaction/CreatureActionUseToilet.h"
#include "creatureaction/CreatureActionVomit.h"
#include "creatureaction/CreatureActionWalkToTile.h"
#include "creaturebehaviour/CreatureBehaviour.h"
#include "creaturebehaviour/CreatureBehaviourAttackEnemy.h"
#include "creaturebehaviour/CreatureBehaviourFleeWhenWeak.h"
#include "creaturebehaviour/CreatureBehaviourFleeWhenOutmatched.h"
#include "creatureeffect/CreatureEffect.h"
#include "creatureeffect/CreatureEffectAreaDamage.h"
#include "creatureeffect/CreatureEffectCombat.h"
#include "creatureeffect/CreatureEffectDamageOverTime.h"
#include "creatureeffect/CreatureEffectDefense.h"
#include "creatureeffect/CreatureEffectHealOverTime.h"
#include "creatureeffect/CreatureEffectShield.h"
#include "creatureeffect/CreatureEffectSpeedChange.h"
#include "creatureeffect/CreatureEffectDigTile.h"
#include "creatureeffect/CreatureEffectManager.h"
#include "creatureeffect/CreatureEffectSlap.h"
#include "creatureeffect/CreatureEffectSpellInvisible.h"
#include "creaturemood/CreatureMood.h"
#include "creaturemood/CreatureMoodManager.h"
#include "creaturemood/CreatureMoodOutOfWork.h"
#include "creatureskill/CreatureSkill.h"
#include "creatureskill/CreatureSkillManager.h"
#include "creatureskill/CreatureSkillMeleeFight.h"
#include "creatureskill/CreatureSkillMissileLaunch.h"
#include "creatureskill/CreatureSkillRole.h"
#include "entities/MissileOneHit.h"


#include "entities/ChickenEntity.h"
#include "entities/CreatureDefinition.h"
#include "entities/MissileObject.h"
#include "entities/CreatureMoodValues.h"
#include "entities/GameEntityType.h"
#include "entities/Tile.h"
#include "entities/DirtPileEntity.h"
#include "entities/TreasuryObject.h"
#include "entities/Weapon.h"
#include "entities/ItemEffects.h"
#include "creatureaction/CreatureActionPickupItem.h"
#include "creatureaction/CreatureActionStealItem.h"
#include "game/CreatureMerchantAI.h"
#include "entities/ItemInstance.h"



#include "game/AggroRules.h"
#include "game/CampaignLevelRules.h"
#include "game/CombatGroupManager.h"
#include "game/RaidManager.h"
#include "game/CreatureAppearance.h"
#include "game/CreatureRelationships.h"
#include "game/Player.h"
#include "game/ItemDrops.h"
#include "game/Skill.h"
#include "game/SkillManager.h"
#include "game/SkillType.h"
#include "game/Seat.h"
#include "game/WorkerAllocation.h"
#include "gamemap/GameMap.h"
#include "gamemap/LevelScript.h"
#include "gamemap/LevelScriptRunner.h"
#include "gamemap/SandboxMode.h"
#include "gamemap/Pathfinding.h"
#include "gamemap/RoomObjectNavigation.h"
#include "gamemap/RoomObjectBounds.h"
#include "giftboxes/GiftBoxSkill.h"

#include "modes/GameEditorModeConsole.h"
#include "modes/GameMode.h"
#include "modes/PossessionBarRules.h"
#include "modes/ModeManager.h"

#include "network/CosmeticEvent.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/ServerNotification.h"
#include "render/BowStringVisuals.h"
#include "render/CreatureOverlayStatus.h"
#include "render/CreatureAppearancePicture.h"
#include "render/CreaturePortrait.h"
#include "render/Gui.h"
#include "render/ODFrameListener.h"
#include "render/CreatureReactions.h"
#include "render/CreatureCombatReactions.h"
#include "render/DungeonbookAppearanceConfig.h"
#include "render/DungeonbookQuirks.h"
#include "render/PortraitCatalogRegistry.h"
#include "render/RenderManager.h"
#include "render/RoomAmbience.h"
#include "render/SocialWindow.h"
#include "social/CreaturePosts.h"
#include "social/PostLog.h"
#include "social/SocialGenerator.h"
#include "social/SocialProfileCache.h"
#include "social/SocialRng.h"
#include "rooms/RoomCrypt.h"
#include "rooms/RoomDungeonTemple.h"
#include "rooms/RoomGhostRoom.h"
#include "rooms/RoomDormitory.h"
#include "rooms/RoomInfirmary.h"
#include "rooms/RoomPrison.h"
#include "rooms/RoomPackages.h"
#include "rooms/RoomArena.h"
#include "rooms/RoomCasino.h"
#include "rooms/RoomSpa.h"
#include "rooms/RoomTavern.h"
#include "rooms/RoomToilet.h"
#include "sound/KeeperLines.h"
#include "sound/SoundEffectsManager.h"
#include "sound/SoundEvents.h"
#include "spells/Spell.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "utils/ContentPackages.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/MakeUnique.h"
#include "utils/NameAliases.h"
#include "utils/Random.h"
#include "utils/ResourceManager.h"
#include "utils/Translation.h"

#include <CEGUI/Event.h>
#include <CEGUI/Image.h>
#include <CEGUI/ImageManager.h>
#include <CEGUI/System.h>
#include <CEGUI/UDim.h>
#include <CEGUI/Vector.h>
#include <CEGUI/WindowManager.h>
#include <CEGUI/Window.h>
#include <CEGUI/widgets/FrameWindow.h>
#include <CEGUI/widgets/ProgressBar.h>
#include <CEGUI/widgets/PushButton.h>

#include <OgreQuaternion.h>
#include <Ogre.h>
#include <Ogre.h>

#include <cmath>
#include <algorithm>
#include <cctype>
#include <set>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <utility>



//! \brief Number of hand slots visible when the viewing seat does not own the creature.
static const std::size_t VISIBLE_ITEM_HAND_SLOTS = 2;

//! \brief Returns a slot's catalogue name as a text reference (ItemInstance::getDisplayNameReference), which every
//! client shows in its own language, with a dash for an empty slot. The quality is not part of it: the Dungeonbook
//! drops the bracket tags of a statistics line ("[Common]" was never shown).
static std::string getItemSlotDisplayText(const ItemInstance* item, const GameMap* gameMap)
{
    if(item == nullptr)
        return "-";

    return item->getDisplayNameReference(gameMap);
}

static const Ogre::Real CANNON_MISSILE_HEIGHT = 0.3;

//! \brief Squared length below which a possession move direction counts as no movement
static const Ogre::Real POSSESSION_MIN_DIRECTION_SQUARED_LENGTH = 0.0001f;
//! \brief Squared length below which a possession aim direction counts as no aim
static const Ogre::Real POSSESSION_MIN_AIM_SQUARED_LENGTH = 0.0001f;
//! \brief Largest number of entries of one list in the mood block of a save or of the running effects in a packet
static const uint32_t MOOD_SAVE_MAX_ITEMS = 1000;
//! \brief Radius in tiles of the hated company check when the room config has no HatedCompanyRadius
static const double DEFAULT_HATED_COMPANY_RADIUS = 5.0;
//! \brief Distance in tiles below which a target is too close for the aim direction check of a possession skill
static const Ogre::Real POSSESSION_AIM_MIN_DISTANCE = 0.5;
//! \brief Save block of the running possession of an AI keeper: seat of the keeper, turns, follow group (always empty
//! now: the combat group of the creature follows it; older saves list the followers of the old follow group)
static const std::string POSSESSION_SAVE_OPEN = "[Possession]";
static const std::string POSSESSION_SAVE_CLOSE = "[/Possession]";
//! \brief Save block of a creature that follows the possessed creature of an AI keeper: name of the leader. Only older
//! saves have it (the old follow group); it is read and dropped
static const std::string POSSESSION_GROUP_SAVE_OPEN = "[PossessionGroup]";
static const std::string POSSESSION_GROUP_SAVE_CLOSE = "[/PossessionGroup]";
//! \brief Largest number of follow group members read from a save
static const uint32_t POSSESSION_SAVE_MAX_GROUP = 1000;
//! \brief Save block of the aggro list: the current target, the seconds without an enemy in sight and the entries
//! (name and aggro)
static const std::string AGGRO_SAVE_OPEN = "[Aggro]";
static const std::string AGGRO_SAVE_CLOSE = "[/Aggro]";
//! \brief Largest number of aggro list entries read from a save
static const uint32_t AGGRO_SAVE_MAX_ENTRIES = 1000;

//! \brief Returns the aggro values of the [GroupCombat] block of global.cfg.
static AggroRules::Settings getAggroSettings()
{
    const ConfigManager& config = ConfigManager::getSingleton();
    AggroRules::Settings settings;
    settings.mPerDamage = config.getGroupCombatConfigDouble("AggroPerDamage");
    settings.mPerHeal = config.getGroupCombatConfigDouble("AggroPerHeal");
    settings.mCriticalFactor = config.getGroupCombatConfigDouble("AggroCriticalFactor");
    settings.mTauntBonus = config.getGroupCombatConfigDouble("AggroTauntBonus");
    settings.mPerAction = config.getGroupCombatConfigDouble("AggroPerAction");
    settings.mSwitchShareMelee = config.getGroupCombatConfigDouble("AggroSwitchShareMelee");
    settings.mSwitchShareRanged = config.getGroupCombatConfigDouble("AggroSwitchShareRanged");
    settings.mFightEndSeconds = config.getGroupCombatConfigDouble("AggroFightEndSeconds");
    return settings;
}

namespace
{
//! \brief Records server-side script events and exact death observations.
void recordScriptEvent(const Creature& creature, const std::string& eventName);

//! Turns between two tries to assign a missing appearance
const uint32_t APPEARANCE_RETRY_TURNS = 200;
//! Turns between two repeats of the bed status of a creature without a bed (cosmetic events)
const int64_t BED_STATUS_REPEAT_TURNS = 200;
//! Length in seconds of the Jump clip of the creature skeletons
const double JUMP_CLIP_SECONDS = 1.4;
//! Clip of a bather that steps over the rim into a spa pool (built by the renderer, see RoomSpa::walkBather)
const std::string SPA_STEP_IN_CLIP = "SpaStepIn";
//! Clip of a bather that climbs over the rim out of a spa pool (built by the renderer, see RoomSpa::walkBather)
const std::string SPA_STEP_OUT_CLIP = "SpaStepOut";
//! Value of an own sound family of a class that plays nothing (see CreatureDefinition::getVoiceSoundFamily)
const std::string NO_VOICE_SOUND = "none";
//! Shortest time in seconds between two own sounds of the same category of one creature, per CreatureVoice (in the
//! order of the enum). 0 lets every event play: the events of those categories are rare or must always be heard.
const double VOICE_MIN_GAP_SECONDS[static_cast<size_t>(CreatureVoice::nbVoices)] = {
    8.0,    // BattleCry
    0.0,    // AttackGrunt
    1.5,    // Pain
    0.0,    // Death
    0.0,    // Slapped
    0.0,    // PickedUp
    0.0,    // Dropped
    20.0,   // Happy
    20.0,   // Angry
    4.0,    // Laugh
    25.0,   // Idle
    0.0,    // Sleep (the loop of the client, never sent by the server)
    4.0,    // Eat
    0.0,    // Drink
    0.0,    // LevelUp
    6.0     // Flee
};
//! Chance that an idle creature makes its idle sound when it looks for something to do (the gap of Idle applies too)
const double IDLE_VOICE_CHANCE = 0.02;
//! Most snore loops that play at once on a client, so a full dormitory does not take every sound channel
const uint32_t MAX_SLEEP_SOUNDS = 8;
//! Snore loops that play now on this client (see Creature::updateSleepSound)
uint32_t gSleepSoundCount = 0;

//! \brief Server side registry of the whole-image catalogs used to assign the Dungeonbook appearance.
//! Configured once from config/dungeonbook-appearance.cfg; messages are logged once.
PortraitCatalogRegistry& getAppearanceRegistry()
{
    static PortraitCatalogRegistry registry;
    static bool initialized = false;
    if(!initialized)
    {
        initialized = true;
        std::string path = ConfigManager::getSingleton().getConfigPath();
        if(!path.empty() && (path[path.size() - 1] != '/') && (path[path.size() - 1] != '\\'))
            path += "/";

        DungeonbookAppearanceConfig config;
        config.loadFromFile(path + "dungeonbook-appearance.cfg");
        const std::vector<std::string>& warnings = config.getWarnings();
        for(std::vector<std::string>::const_iterator it = warnings.begin(); it != warnings.end(); ++it)
        {
            OD_LOG_WRN("Dungeonbook appearance: " + *it);
        }

        std::string root = config.getAssetRoot();
        if(root.empty())
            root = "materials/portraits/whole";

        bool isAbsolute = (root.size() > 1) && ((root[1] == ':') || (root[0] == '/') || (root[0] == '\\'));
        // The portraits may lie in a content package (ContentPackages::resolveFolder)
        if(!isAbsolute)
            root = ContentPackages::resolveFolder(ResourceManager::getSingleton().getGameDataPath() + root);

        registry.setAssetRoot(root);
    }
    return registry;
}

uint32_t getAppearanceRandom(uint32_t min, uint32_t max)
{
    return Random::Uint(min, max);
}

//! \brief Name of the token that starts the saved skill state of a creature in the creature stream.
static const std::string SKILL_BUILD_MARKER = "SkillTree";
//! \brief Highest personal skill seed (the seed is a random number from 1 to this value).
static const uint32_t SKILL_SEED_MAX = 0xFFFFFFFFu;
//! \brief Sort positions of the skills of the skill tree in the skill list of a creature.
static const uint32_t TREE_SKILL_PRIORITY_TIER_FOUR = 0;
static const uint32_t TREE_SKILL_PRIORITY_HEAL = 1;
static const uint32_t TREE_SKILL_PRIORITY_BUFF = 2;
static const uint32_t TREE_SKILL_PRIORITY_DEBUFF = 3;
static const uint32_t TREE_SKILL_PRIORITY_DAMAGE = 4;
//! \brief Prefixes of the kind tokens of the skill table that decide the sort position of a skill.
static const std::string TREE_KIND_HEAL = "HEAL_";
static const std::string TREE_KIND_BUFF = "BUFF_SELF_";
static const std::string TREE_KIND_AURA = "AURA_ALLY_";
static const std::string TREE_KIND_STRIKE = "STRIKE";
static const std::string TREE_KIND_DEBUFF = "DEBUFF_";
//! \brief Prefix of the passive kinds, whose rank properties act on the whole creature.
static const std::string TREE_KIND_PASSIVE = "PASSIVE_";
//! \brief Rank property of a passive that gives the creature a short defence boost of its own (DefenseSelf line).
static const std::string TREE_PROPERTY_DEFENSE_BOOST = "DEFENSE_BOOST";
//! \brief Text of a type key that means the type has no such skill entry.
static const std::string SKILL_KEY_NONE = "none";
//! \brief Names of the effects whose strength, speed or defense factor stacks with other sources.
static const std::string EFFECT_NAME_STRENGTH = "StrengthChange";
static const std::string EFFECT_NAME_SPEED = "SpeedChange";
static const std::string EFFECT_NAME_DEFENSE = "Defense";

//! \brief Returns the text of a skill key of a creature type, empty when it is "none".
static std::string skillTextOrEmpty(const std::string& text)
{
    if(text == SKILL_KEY_NONE)
        return std::string();
    return text;
}

//! \brief Returns the key under which a running strength, speed or defense effect is refreshed instead of added: the
//! id of its source (skill or spell), else its particle script (which names the spell).
static std::string effectRefreshKey(const CreatureEffect& effect)
{
    if(!effect.getSourceId().empty())
        return effect.getSourceId();
    return effect.getParticleEffectScript();
}

//! \brief True for the effects whose factor stacks with other effects (strength, speed and defense).
static bool isStackingEffect(const CreatureEffect& effect)
{
    const std::string& name = effect.getEffectName();
    return name == EFFECT_NAME_STRENGTH || name == EFFECT_NAME_SPEED || name == EFFECT_NAME_DEFENSE ||
        name == "Bleed" || name == "Potion";
}
}

namespace
{
//! \brief Orders creatures found by getEnemyCreaturesNear by their squared distance.
bool compareSkillDistance(const std::pair<double, Creature*>& first, const std::pair<double, Creature*>& second)
{
    return first.first < second.first;
}

//! \brief Tells whether a skill heals or strengthens allies or the creature itself: a cast of it in a fight gives the
//! experience of an attack (CR7).
bool isHealOrStrengthenSkill(const CreatureSkill& skill)
{
    static const char* const NAMES[] =
    {
        "HealSelf", "HealAlly", "HealArea", "HealInstant", "HotArea", "HotSelf", "AuraAlly", "AuraAllyDefense",
        "BuffAllyDefense", "ShieldAlly", "ShieldArea", "StrengthSelf", "DefenseSelf", "HasteSelf"
    };
    const std::string& name = skill.getSkillName();
    for(size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); ++i)
    {
        if(name == NAMES[i])
            return true;
    }
    return false;
}

//! \brief Tells whether a skill heals (the DOUBLE_CAST_ONCE property acts on heals only).
bool isHealSkill(const CreatureSkill& skill)
{
    const std::string& name = skill.getSkillName();
    return (name == "HealSelf") || (name == "HealAlly") || (name == "HealArea") || (name == "HealInstant") ||
        (name == "HotArea") || (name == "HotSelf");
}

//! \brief Tells whether a skill puts damage over time on its target (FREE_ON_DEBUFFED acts on these).
bool isDamageOverTimeSkill(const CreatureSkill& skill)
{
    const std::string& name = skill.getSkillName();
    return (name == "Bleed") || (name == "Poison") || (name == "CurseDot") || (name == "BurnDot");
}

//! \brief Tells whether a skill hits an area (FREE_AREA_CAST acts on these).
bool isAreaSkill(const CreatureSkill& skill)
{
    const std::string& name = skill.getSkillName();
    return (name == "Flurry") || (name == "Whirlwind") || (name == "Grenade") || (name == "Explosion") ||
        (name == "HailStorm") || (name == "GasCloud");
}

//! \brief Tells whether a skill is a single target spell (MANA_DISCOUNT acts on these).
bool isSingleTargetSpell(const CreatureSkill& skill)
{
    const std::string& name = skill.getSkillName();
    return (name == "GuidedBolt") || (name == "ChainLightning") || (name == "Freeze") || (name == "Drain") ||
        (name == "Weak") || (name == "Slow") || isDamageOverTimeSkill(skill);
}

//! \brief A number of a property of the skill when it has the property, else of the passive skills of the creature.
double skillOrCreatureProperty(const Creature& creature, const CreatureSkill* skill, const std::string& token,
    size_t index, double fallback)
{
    if(skill != nullptr && skill->hasProperty(token))
        return skill->getPropertyValue(token, index, fallback);
    return creature.getSkillPropertyValue(token, index, fallback);
}

//! \brief True when the skill or the passive skills of the creature have the property.
bool hasSkillOrCreatureProperty(const Creature& creature, const CreatureSkill* skill, const std::string& token)
{
    return (skill != nullptr && skill->hasProperty(token)) || creature.hasSkillProperty(token);
}

//! \brief True while a melee counter blow of a PARRY_COUNTER skill is dealt (no counter of a counter).
static bool sSkillCounterRunning = false;
//! \brief True while damage is thrown back by REFLECT (no reflection of a reflection).
static bool sSkillReflectRunning = false;
//! \brief The smallest squared horizontal distance that still gives a usable push direction (as the whirlwind).
static const float SKILL_MIN_PUSH_SQUARED_LENGTH = 0.0001f;
//! \brief Squared length below which a facing or a direction counts as none.
static const float SKILL_MIN_DIRECTION_SQUARED_LENGTH = 0.0001f;
}

//! \brief Lowest ratio between the speed of the tile under a creature and its ground speed (see getTileSpeedRatio)
static const double TILE_SPEED_RATIO_MIN = 0.2;

//! \brief Highest ratio between the speed of the tile under a creature and its ground speed (see getTileSpeedRatio)
static const double TILE_SPEED_RATIO_MAX = 4.0;

//! \brief Most the shown tile speed ratio of the walk clips changes per second (see updateClientPose)
static const double TILE_SPEED_RATIO_MAX_CHANGE_PER_SECOND = 4.0;

//! \brief Health stages (see mOverlayHealthValue) from which a standing creature breathes slower, from the worst to the lightest
static const uint32_t IDLE_BREATH_STAGE_HEAVY = 6;
static const uint32_t IDLE_BREATH_STAGE_MEDIUM = 5;
static const uint32_t IDLE_BREATH_STAGE_LIGHT = 4;

//! \brief Speed factors of the idle clip of a hurt creature in the stages IDLE_BREATH_STAGE_HEAVY, _MEDIUM and _LIGHT
static const double IDLE_BREATH_FACTOR_HEAVY = 0.78;
static const double IDLE_BREATH_FACTOR_MEDIUM = 0.85;
static const double IDLE_BREATH_FACTOR_LIGHT = 0.92;
//! \brief Tolerance that keeps a health border that falls exactly on a stage in the lower stage (see isLowHealthWalkStage)
static const double HEALTH_STAGE_ROUNDING_TOLERANCE = 0.000001;
//! \brief Number of closest targets for which a path is tried when a creature looks for a destination
static const uint32_t MAX_PATH_CHECK_TARGET_TRIES = 5;

const int32_t Creature::NB_TURNS_BEFORE_CHECKING_TASK = 15;
const uint32_t Creature::NB_OVERLAY_HEALTH_VALUES = 8;
//! \brief The mana ring is an atlas of 64 frames (0 empty .. 63 full): steps 0..63 of the current/max mana share
const uint32_t Creature::MANA_RING_STEPS = 63;
//! \brief Label in front of the current mana in a creature save, so it cannot be mistaken for the appearance token
static const std::string MANA_SAVE_LABEL = "Mana=";
static const std::string MERCHANT_MOOD_SAVE_LABEL = "MerchantMood=";
static const std::string GOLD_REMAINDER_SAVE_LABEL = "GoldRemainder=";
//! \brief Tag that opens the optional block of the needs (urge and creature dirt) at the end of a saved creature.
static const std::string NEEDS_SAVE_OPEN = "[Needs]";
//! \brief Tag that closes the block of the needs.
static const std::string NEEDS_SAVE_CLOSE = "[/Needs]";
//! \brief Tag that opens the optional block of the thirst state (thirst, tavern mood, drunkenness, hangover) at the
//! end of a saved creature, after the needs block. The blocks are read in any order.
static const std::string THIRST_SAVE_OPEN = "[Thirst]";
static const std::string CORPSE_CARRIER_SAVE_LABEL = "CorpseCarrier=";
//! \brief Tag that closes the block of the thirst state.
static const std::string THIRST_SAVE_CLOSE = "[/Thirst]";
//! \brief Tag that opens the optional block with the turns until the next leisure visit to a tavern (after the thirst block).
static const std::string TAVERN_COOLDOWN_SAVE_OPEN = "[TavernCooldown]";
//! \brief Tag that closes the block of the tavern cooldown.
static const std::string TAVERN_COOLDOWN_SAVE_CLOSE = "[/TavernCooldown]";
//! \brief Tag that opens the optional block of the lava spa state (spa mood, relaxation turns, tiles that still get
//! mud) at the end of a saved creature, after the thirst block. The blocks are read in any order.
static const std::string SPA_SAVE_OPEN = "[Spa]";
//! \brief Tag that closes the block of the lava spa state.
static const std::string SPA_SAVE_CLOSE = "[/Spa]";
//! \brief Largest number of room locks a saved creature may list (casino, temple, arena and room for later ones).
static const uint32_t MAX_SAVED_ROOM_LOCKS = 16;
//! \brief Mood that a visit may be below PleasureVisitMax and still count as full (rounding of the sums).
static const double PLEASURE_GAIN_EPSILON = 1e-9;
//! \brief Tag that opens the optional block of the pleasure visit and the room locks of casino, temple and arena.
static const std::string ROOM_LOCKS_SAVE_OPEN = "[RoomLocks]";
//! \brief Tag that closes the block of the room locks.
static const std::string ROOM_LOCKS_SAVE_CLOSE = "[/RoomLocks]";
//! \brief Tag that opens the optional block of the leave clock and the rampage.
static const std::string MOOD_DECISION_SAVE_OPEN = "[MoodDecision]";
//! \brief Tag that closes the block of the leave clock and the rampage.
static const std::string MOOD_DECISION_SAVE_CLOSE = "[/MoodDecision]";
//! \brief Tags of the block with the counters that decide whether a counter-driven problem holds, and the slap memory.
static const std::string MOOD_COUNTERS_SAVE_OPEN = "[MoodCounters]";
static const std::string MOOD_COUNTERS_SAVE_CLOSE = "[/MoodCounters]";
//! \brief Turns after the last turn of watching a fight in which a spectator of the arena still counts as watching.
static const int32_t ARENA_WATCH_GRACE_TURNS = 2;
//! \brief Tag that opens the optional arena knock-out state.
static const std::string KO_SAVE_OPEN = "[Ko]";
//! \brief Tag that closes the optional arena knock-out state.
static const std::string KO_SAVE_CLOSE = "[/Ko]";
//! \brief Clip time in seconds far past the end of every death clip: a loaded body that lies starts in the last frame
//! of its clip (a clip that does not loop stops there) instead of falling over once more (decision 991).
static const double LOADED_LYING_CLIP_SECONDS = 1000.0;
//! \brief Tag that opens the optional block of the captivity state (prison mood, torture mood, broken turns in the
//! prison and in the torture chamber) at the end of a saved creature. Missing means all 0.
static const std::string CAPTIVITY_SAVE_OPEN = "[Captivity]";
//! \brief Tag that closes the block of the captivity state.
static const std::string CAPTIVITY_SAVE_CLOSE = "[/Captivity]";
//! \brief Factor of the parabola that gives the height of a jump: 4 x p x (1 - p) is 1 at the apex.
static const Ogre::Real JUMP_ARC_FACTOR = 4.0f;
//! \brief The highest value of the thirst and of the drunkenness (both go from 0 to this value).
static const double THIRST_STATE_MAX = 100.0;
//! \brief The highest value of the urge and of the creature dirt (both go from 0 to this value).
static const double NEED_MAX = 100.0;
//! \brief A creature sick with the plague coughs about once in this many turns
static const uint32_t PLAGUE_COUGH_ONE_IN = 12;
//! \brief Divisor that turns the creature dirt (0 - NEED_MAX) into the share (0 - 1) of the trail dirt it leaves.
static const double CREATURE_DIRT_SHARE_DIVISOR = NEED_MAX;

//! \brief Returns the mana ring step 0 .. Creature::MANA_RING_STEPS for a mana value: floor(mana / maxMana x steps).
//! \param mana The current mana.
//! \param maxMana The size of the mana pool; a pool of 0 or less counts as empty.
static uint32_t manaRingStep(double mana, double maxMana)
{
    if(maxMana <= 0.0)
        return 0;

    const double share = std::max(0.0, std::min(1.0, mana / maxMana));
    return static_cast<uint32_t>(share * static_cast<double>(Creature::MANA_RING_STEPS));
}
const std::string Creature::POSSESSION_AURA_SCRIPT = "SpellCreaturePossess";
const std::string Creature::PLAGUE_SCRIPT = "SpellCreaturePlague";

//! \brief Opacity of the body of a creature hidden by the Invisibility spell, as its own keeper and his allies see it
static const float SPELL_INVISIBLE_OPACITY = 0.5f;

//! \brief Turns the green look of a sick creature lasts on the clients without a refresh. The server renews it while
//! the creature is sick, so it fades on its own from a body that was knocked out or died
static const int32_t PLAGUE_LOOK_TURNS = 14;
const double Creature::WOUNDED_DRAG_LAY_TURNS_DEFAULT = 12.0;
const double Creature::WOUNDED_CARRY_ENEMY_RADIUS_DEFAULT = 6.0;
const double Creature::WOUNDED_CARRY_MAX_TURNS_DEFAULT = 400.0;
const double Creature::WOUNDED_DRAG_MAX_DISTANCE_DEFAULT = 3.5;
const double Creature::WOUNDED_DRAG_GAP_DEFAULT = 0.9;
const double Creature::WOUNDED_DRAG_FOLLOW_SPEED_FACTOR_DEFAULT = 1.3;
const double Creature::WOUNDED_DRAG_WORKER_SPEED_FACTOR_DEFAULT = 0.6;
const double Creature::PERCENT_FACTOR = 100.0;

namespace
{
//! \brief Friends are the creatures of the seat with an affinity above this value
const uint32_t PROFILE_FRIEND_MIN_AFFINITY = 600;
//! \brief The foe is the creature with an affinity below this value
const uint32_t PROFILE_FOE_MAX_AFFINITY = 150;
const uint32_t PROFILE_MAX_FRIENDS = 2;
//! \brief The handle of the card gets a number from PROFILE_HANDLE_MIN_NUMBER to PROFILE_HANDLE_MIN_NUMBER + PROFILE_HANDLE_NUMBER_COUNT - 1
const int PROFILE_HANDLE_MIN_NUMBER = 10;
const int PROFILE_HANDLE_NUMBER_COUNT = 90;
//! \brief Number of likes and of dislikes in a profile
const std::size_t PROFILE_LIST_SIZE = 2;

typedef std::pair<uint32_t, std::string> ProfileAffinity;

bool isHigherAffinity(const ProfileAffinity& a, const ProfileAffinity& b)
{
    if(a.first != b.first)
        return a.first > b.first;

    return a.second < b.second;
}

//! \brief Picks the friends and the foe of a creature among the creatures of a seat (see
//! SocialGenerator::affinity). Only computed when the creature card is refreshed.
void findFriendsAndFoe(const std::string& name, const std::vector<Creature*>& mates,
    std::vector<std::string>& friends, std::string& foe)
{
    std::vector<ProfileAffinity> affinities;
    for(Creature* mate : mates)
    {
        if(mate->getName() == name)
            continue;

        affinities.push_back(ProfileAffinity(social::SocialGenerator::affinity(name, mate->getName()), mate->getName()));
    }
    std::sort(affinities.begin(), affinities.end(), isHigherAffinity);

    for(const ProfileAffinity& affinity : affinities)
    {
        if((affinity.first <= PROFILE_FRIEND_MIN_AFFINITY) || (friends.size() >= PROFILE_MAX_FRIENDS))
            break;

        friends.push_back(affinity.second);
    }
    if(!affinities.empty() && (affinities.back().first < PROFILE_FOE_MAX_AFFINITY))
        foe = affinities.back().second;
}

//! \brief State name used to look up the mood line of the creature (see social-texts.cfg)
std::string getProfileMoodState(uint32_t moodBits, CreatureMoodLevel moodLevel)
{
    if((moodBits & CreatureMoodValues::KoTemp) != 0)
        return "KoTemp";
    if((moodBits & CreatureMoodValues::InJail) != 0)
        return "InJail";
    if((moodBits & CreatureMoodValues::LeaveDungeon) != 0)
        return "LeaveDungeon";
    if((moodBits & CreatureMoodValues::GetFee) != 0)
        return "GetFee";
    if((moodBits & CreatureMoodValues::Hungry) != 0)
        return "Hungry";
    if((moodBits & CreatureMoodValues::Tired) != 0)
        return "Tired";

    switch(moodLevel)
    {
        case CreatureMoodLevel::Happy:
            return "Happy";
        case CreatureMoodLevel::Neutral:
            return "Neutral";
        case CreatureMoodLevel::Upset:
            return "Upset";
        case CreatureMoodLevel::Angry:
            return "Angry";
        case CreatureMoodLevel::Furious:
            return "Furious";
        default:
            return "Unknown";
    }
}

//! \brief A made-up handle derived from the profile name ("Mold the Damp" -> "@mold47"), so that the internal
//! creature name never shows on the card
std::string makeProfileHandle(const social::CreatureProfile& profile)
{
    std::string handle = "@";
    for(char c : profile.mFirstName)
    {
        if(((c >= 'a') && (c <= 'z')) || ((c >= '0') && (c <= '9')))
            handle += c;
        else if((c >= 'A') && (c <= 'Z'))
            handle += static_cast<char>(c - 'A' + 'a');
    }
    handle += Helper::toString(PROFILE_HANDLE_MIN_NUMBER +
        static_cast<int>(social::fnv1a64(profile.mCreatureName + "|handle") % PROFILE_HANDLE_NUMBER_COUNT));
    return handle;
}

//! \brief Profile name of the creature with the given internal name, empty if there is no such creature
std::string getProfileNameOfCreature(GameMap* gameMap, const std::string& creatureName)
{
    Creature* creature = gameMap->getCreature(creatureName);
    if(creature == nullptr)
        return std::string();

    const CreatureDefinition* definition = creature->getDefinition();
    return social::SocialProfileCache::getSingleton().getProfile(creatureName, definition->getClassName(),
        definition->isWorker()).getFullName();
}

//! \brief The relationships of a creature as the client knows them (tiers sent by the server).
struct ProfileRelations
{
    ProfileRelations() :
        mHasPartner(false),
        mHasHated(false),
        mHasNemesis(false)
    {
    }

    //! Friends, best friends and partners, the strongest first
    std::vector<std::string> mClose;
    //! Hated creatures and nemeses, the worst first
    std::vector<std::string> mAgainst;
    //! Shown text per creature name, e.g. "Name (best friend)"
    std::map<std::string, std::string> mTierText;
    bool mHasPartner;
    bool mHasHated;
    bool mHasNemesis;
};

//! \brief Orders two (creature name, relationship value) pairs: the stronger value first, equal values by name.
bool isStrongerRelationship(const std::pair<std::string, int32_t>& a, const std::pair<std::string, int32_t>& b)
{
    if(a.second != b.second)
        return a.second > b.second;

    return a.first < b.first;
}

//! \brief Fills the relations of a creature from the tiers of the client: who is close to it (friends, best friends,
//! partner), who is against it (hated, nemesis) and the text that is shown per creature.
//! \param gameMap The map the creatures are looked up in
//! \param relationships The relationship table of the map
//! \param name Name of the creature the profile belongs to
//! \param result Receives the lists and texts
void collectProfileRelations(GameMap* gameMap, CreatureRelationships& relationships, const std::string& name,
    ProfileRelations& result)
{
    std::vector<std::pair<std::string, int32_t> > partners;
    relationships.getPartners(name, partners);
    std::sort(partners.begin(), partners.end(), isStrongerRelationship);

    for(const std::pair<std::string, int32_t>& partner : partners)
    {
        std::string partnerName = getProfileNameOfCreature(gameMap, partner.first);
        if(partnerName.empty())
            continue;

        RelationshipTier tier = relationships.tierOf(name, partner.first, true);
        const char* label = nullptr;
        switch(tier)
        {
            case RelationshipTier::lovers:
                label = "ui.relation.partner";
                result.mHasPartner = true;
                result.mClose.push_back(partner.first);
                break;
            case RelationshipTier::bestFriends:
                label = "ui.relation.bestfriend";
                result.mClose.push_back(partner.first);
                break;
            case RelationshipTier::friends:
                label = "ui.relation.friend";
                result.mClose.push_back(partner.first);
                break;
            case RelationshipTier::hated:
                label = "ui.relation.dislikes";
                result.mHasHated = true;
                result.mAgainst.insert(result.mAgainst.begin(), partner.first);
                break;
            case RelationshipTier::nemesis:
                label = "ui.relation.nemesis";
                result.mHasNemesis = true;
                result.mAgainst.insert(result.mAgainst.begin(), partner.first);
                break;
            default:
                break;
        }
        if(label != nullptr)
            result.mTierText[partner.first] = partnerName + " (" + Translation::tr(label) + ")";
    }
}

}

CreatureParticleEffect::CreatureParticleEffect(Creature& creature, const std::string& name, const std::string& script, int32_t nbTurnsEffect,
        CreatureEffect* effect) :
    EntityParticleEffect(name, script, nbTurnsEffect),
    mEffect(effect),
    mCreature(creature)
{
    if(mEffect == nullptr)
    {
        OD_LOG_ERR("null effect on creature=" + mCreature.getName() + ", name=" + name + ", script=" + script);
        return;
    }

    mEffect->startEffect(mCreature);
}

CreatureParticleEffect::~CreatureParticleEffect()
{
    if(mEffect != nullptr)
    {
        // We don't call release here as the
        // creature object is already partially destroyed.
        // mEffect->releaseEffect(mCreature);
        delete mEffect;
    }
    
}

//! \brief Creates a living creature with inactive corpse timers and no worker carrier.
Creature::Creature(GameMap* gameMap, const CreatureDefinition* definition, Seat* seat, Ogre::Vector3 position) :

    MovableGameEntity        (gameMap),
    parkingBit               (false),
    parkedBit                (false),
    mPhysicalDefense         (3.0),
    mMagicalDefense          (1.5),
    mElementDefense          (0.0),
    mModifierStrength        (1.0),
    mWeaponL                 (nullptr),
    mWeaponR                 (nullptr),
    mHomeTile                (nullptr),
    mDefinition              (definition),
    mHasVisualDebuggingEntities (false),
    mWakefulness             (100.0),
    mHunger                  (0.0),
    mUrge                    (0.0),
    mCreatureDirt            (0.0),
    mLevel                   (1),
    mHp                      (10.0),
    mMaxHP                   (10.0),
    mExp                     (0.0),
    mGroundSpeed             (1.0),
    mWaterSpeed              (0.0),
    mLavaSpeed               (0.0),
    mDigRate                 (0.0),
    mClaimRate               (0.0),
    mDeathCounter            (0),
    mCorpseTurns             (0.0),
    mDecayTurns              (-1.0),
    mIsCarried               (false),
    mMana                    (0.0),
    mManaFromSave            (false),
    mManaRingStepNotified    (MANA_RING_STEPS),
    mChampionTurns           (0),
    mJobCooldown             (0),
    mGoldFee                 (0),
    mMissedWages             (0),
    mGoldCarried             (0),
    mGoldRemainder           (0.0),
    mGoldCarriedNotified     (0),
    mGoldCarriedCosmeticNotified(0),
    mBedNotified             (-1),
    mPleasureWished          (false),
    mWishNextTurn            (0),
    mSkillTypeDropDeath      (SkillType::nullSkillType),
    mWeaponDropDeath         ("none"),
    mNbTurnsWithoutBattle    (0),
    mDirtKoThisFight         (false),
    mFoughtSinceFightEnd     (false),
    mInfirmaryMood           (0.0),
    mInfirmaryMoodTurns      (0.0),
    mThirst                  (0.0),
    mTavernMood              (0.0),
    mTavernMoodTurns         (0.0),
    mDrunk                   (0.0),
    mVomited                 (false),
    mHangoverTurns           (0.0),
    mTavernCooldownTurns     (0),
    mHangoverPending         (false),
    mSpaMood                 (0.0),
    mRelaxTurns              (0.0),
    mSpaMudTilesLeft         (0),
    mSpaBathing              (false),
    mPleasureVisitGain       (0.0),
    mPleasureVisitKind       (-1),
    mArenaWatchTurns         (0),
    mJumpFrom                (Ogre::Vector3::ZERO),
    mJumpTo                  (Ogre::Vector3::ZERO),
    mJumpTurns               (0),
    mJumpTurnsLeft           (0),
    mJumpElapsed             (0.0f),
    mSpaStepLift             (0.0f),
    mCarriedEntity           (nullptr),
    mClientCarrying          (false),
    mMoodCooldownTurns       (0),
    mMoodValue               (gameMap->isServerGameMap() ? CreatureMoodLevel::Happy : CreatureMoodLevel::Unknown),
    mMoodPoints              (0),
    mStoredMood              (ConfigManager::getSingleton().getCreatureBaseMood()),
    mMoodPrimed              (false),
    mMoodFromOldSave         (false),
    mMoodTurnsPending        (0),
    mPrayedSinceMoodLook     (false),
    mLeaveClockRunning       (false),
    mLeaveClockSeconds       (0.0),
    mLeavingByMood           (false),
    mCharismaSeen            (-1.0),
    mRampageSecondsLeft      (0.0),
    mRampageHitTurns         (0),
    mRampagePileTurns        (0),
    mRampageTargetX          (-1),
    mRampageTargetY          (-1),
    mBrawlRampage            (false),
    mBrawlRampageVictim      (false),
    mOverlayHealthValue      (0),
    mOverlayMoodValue        (CreatureMoodValues::Nothing),
    mClientTileSpeedRatio    (-1.0),
    mOverlayStatus           (nullptr),
    mNeedFireRefresh         (false),
    mDropCooldown            (0),
    mSpeedModifier           (1.0),
    mKoTurnCounter           (0),
    mSeatPrison              (nullptr),
    mNbTurnsTorture          (0),
    mNbTurnsPrison           (0),
    mTortureMood             (0.0),
    mPrisonMood              (0.0),
    mTortureBrokenTurns      (0),
    mPrisonBrokenTurns       (0),
    mArenaKnockOut           (false),
    mActiveSlapsCount        (0),
    mNbTurnsInHand           (0),
    mIsInHand                (false),
    mIsBeingDragged          (false),
    mDragDirtFactor          (1.0),
    mNbTurnsOutOfWork        (0),
    mNbTurnsTortureMood      (0),
    mTorturedThisTurn        (false),
    mIsHexenHen               (false),
    mHexenHenMeshShown        (false)
{
    //TODO: This should be set in initialiser list in parent classes
    setSeat(seat);
    mPosition = position;
    setMeshName(definition->getMeshName());
    setName(getGameMap()->nextUniqueNameCreature(definition->getClassName()));

    // First spawn: the Dungeonbook appearance is chosen once and never changed afterwards
    if(getIsOnServerMap())
        assignAppearance(true);

    mMaxHP = mDefinition->getMinHp();
    setHP(mMaxHP);

    mGroundSpeed = mDefinition->getMoveSpeedGround();
    mWaterSpeed = mDefinition->getMoveSpeedWater();
    mLavaSpeed = mDefinition->getMoveSpeedLava();

    mDigRate = mDefinition->getDigRate();
    mClaimRate = mDefinition->getClaimRate();

    // Fighting stats
    mPhysicalDefense = mDefinition->getPhysicalDefense();
    mMagicalDefense = mDefinition->getMagicalDefense();
    mElementDefense = mDefinition->getElementDefense();

    if(mDefinition->getWeaponSpawnL().compare("none") != 0)
        mWeaponL = gameMap->getWeapon(mDefinition->getWeaponSpawnL());

    if(mDefinition->getWeaponSpawnR().compare("none") != 0)
        mWeaponR = gameMap->getWeapon(mDefinition->getWeaponSpawnR());

    setupDefinition(*gameMap, *ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker());

    // A new creature spawns with a full mana pool
    mMana = getMaxMana();

    if(!getIsOnServerMap())
    {
        registerObserver(GameEditorModeConsole::getSingleton());
    }
    
}

//! \brief Initializes a creature for loading, with legacy corpse phase defaults.
Creature::Creature(GameMap* gameMap) :
    MovableGameEntity        (gameMap),
    parkingBit               (false),
    parkedBit                (false),
    mPhysicalDefense         (3.0),
    mMagicalDefense          (1.5),
    mElementDefense          (0.0),
    mModifierStrength        (1.0),
    mWeaponL                 (nullptr),
    mWeaponR                 (nullptr),
    mHomeTile                (nullptr),
    mDefinition              (nullptr),
    mHasVisualDebuggingEntities (false),
    mWakefulness             (100.0),
    mHunger                  (0.0),
    mUrge                    (0.0),
    mCreatureDirt            (0.0),
    mLevel                   (1),
    mHp                      (10.0),
    mMaxHP                   (10.0),
    mExp                     (0.0),
    mGroundSpeed             (1.0),
    mWaterSpeed              (0.0),
    mLavaSpeed               (0.0),
    mDigRate                 (0.0),
    mClaimRate               (0.0),
    mDeathCounter            (0),
    mCorpseTurns             (0.0),
    mDecayTurns              (-1.0),
    mIsCarried               (false),
    mMana                    (0.0),
    mManaFromSave            (false),
    mManaRingStepNotified    (MANA_RING_STEPS),
    mChampionTurns           (0),
    mJobCooldown             (0),
    mGoldFee                 (0),
    mMissedWages             (0),
    mGoldCarried             (0),
    mGoldRemainder           (0.0),
    mGoldCarriedNotified     (0),
    mGoldCarriedCosmeticNotified(0),
    mBedNotified             (-1),
    mPleasureWished          (false),
    mWishNextTurn            (0),
    mSkillTypeDropDeath      (SkillType::nullSkillType),
    mWeaponDropDeath         ("none"),
    mNbTurnsWithoutBattle    (0),
    mDirtKoThisFight         (false),
    mFoughtSinceFightEnd     (false),
    mInfirmaryMood           (0.0),
    mInfirmaryMoodTurns      (0.0),
    mThirst                  (0.0),
    mTavernMood              (0.0),
    mTavernMoodTurns         (0.0),
    mDrunk                   (0.0),
    mVomited                 (false),
    mHangoverTurns           (0.0),
    mTavernCooldownTurns     (0),
    mHangoverPending         (false),
    mSpaMood                 (0.0),
    mRelaxTurns              (0.0),
    mSpaMudTilesLeft         (0),
    mSpaBathing              (false),
    mPleasureVisitGain       (0.0),
    mPleasureVisitKind       (-1),
    mArenaWatchTurns         (0),
    mJumpFrom                (Ogre::Vector3::ZERO),
    mJumpTo                  (Ogre::Vector3::ZERO),
    mJumpTurns               (0),
    mJumpTurnsLeft           (0),
    mJumpElapsed             (0.0f),
    mSpaStepLift             (0.0f),
    mCarriedEntity           (nullptr),
    mClientCarrying          (false),
    mMoodCooldownTurns       (0),
    mMoodValue               (gameMap->isServerGameMap() ? CreatureMoodLevel::Happy : CreatureMoodLevel::Unknown),
    mMoodPoints              (0),
    mStoredMood              (ConfigManager::getSingleton().getCreatureBaseMood()),
    mMoodPrimed              (false),
    mMoodFromOldSave         (false),
    mMoodTurnsPending        (0),
    mPrayedSinceMoodLook     (false),
    mLeaveClockRunning       (false),
    mLeaveClockSeconds       (0.0),
    mLeavingByMood           (false),
    mCharismaSeen            (-1.0),
    mRampageSecondsLeft      (0.0),
    mRampageHitTurns         (0),
    mRampagePileTurns        (0),
    mRampageTargetX          (-1),
    mRampageTargetY          (-1),
    mBrawlRampage            (false),
    mBrawlRampageVictim      (false),
    mOverlayHealthValue      (0),
    mOverlayMoodValue        (0),
    mClientTileSpeedRatio    (-1.0),
    mOverlayStatus           (nullptr),
    mNeedFireRefresh         (false),
    mDropCooldown            (0),
    mSpeedModifier           (1.0),
    mKoTurnCounter           (0),
    mSeatPrison              (nullptr),
    mNbTurnsTorture          (0),
    mNbTurnsPrison           (0),
    mTortureMood             (0.0),
    mPrisonMood              (0.0),
    mTortureBrokenTurns      (0),
    mPrisonBrokenTurns       (0),
    mArenaKnockOut           (false),
    mActiveSlapsCount        (0),
    mNbTurnsInHand           (0),
    mIsInHand                (false),
    mIsBeingDragged          (false),
    mDragDirtFactor          (1.0),
    mNbTurnsOutOfWork        (0),
    mNbTurnsTortureMood      (0),
    mTorturedThisTurn        (false),
    mIsHexenHen               (false),
    mHexenHenMeshShown        (false)
{
    if(!getIsOnServerMap())
    {
        registerObserver(GameEditorModeConsole::getSingleton());
    }
}

//! \brief Frees the active skills made from the skill tree and, on a client, clears the highlighted creature pointer.
Creature::~Creature()
{
    interruptGhostHunt();
    clearGhostHuntVisuals();
    stopSleepSound();
    // The active skills made from the skill tree belong to the creature
    for(CreatureSkill* skill : mTreeSkills)
        delete skill;
    mTreeSkills.clear();

    // The client remembers the creature the mouse is hovering in a bare pointer, so that
    // it can restore its ambient once the mouse leaves it. Nothing used to clear that
    // pointer when the creature itself went away, so a creature dying while highlighted
    // left it dangling and the next mouse move dereferenced freed memory.
    if(getIsOnServerMap())
        return;

    // May already be gone when the game map is torn down at shutdown.
    InputManager* inputManager = InputManager::getSingletonPtr();
    if(inputManager != nullptr && inputManager->mHighlightedCreature == this)
        inputManager->mHighlightedCreature = nullptr;
}

//! \brief Creates the body of the creature on the client, half transparent while the Invisibility spell hides it.
void Creature::createMeshLocal(NodeType nt)
{
    MovableGameEntity::createMeshLocal(nt);
    if(!getIsOnServerMap())
    {
        mHexenHenMeshShown = isHexenHen();
        RenderManager::getSingleton().rrCreateCreature(this);
        // A creature hidden by the Invisibility spell is shown half transparent to its keeper and his allies
        mSpellInvisibleShown = false;
        updateSpellInvisibleLook();

        // By default, we set the creature in idle state
        RenderManager::getSingleton().rrSetObjectAnimationState(this, EntityAnimation::idle_anim, true);
    }

    createMeshWeapons();
}

//! \brief Removes the body, the weapons, the ghost hunt visuals and the snore loop of the creature on the client.
void Creature::destroyMeshLocal(NodeType nt)
{
    clearGhostHuntVisuals();
    stopSleepSound();
    if(!getIsOnServerMap())
        BowStringVisuals::destroy(*this);
    destroyMeshWeapons();
    MovableGameEntity::destroyMeshLocal();
    if(getIsOnServerMap())
        return;

    RenderManager::getSingleton().rrDestroyCreature(this);
}

void Creature::createMeshWeapons()
{
    if(getIsOnServerMap())
        return;

    if(mHexenHenMeshShown)
        return;

    if(mWeaponL != nullptr)
        RenderManager::getSingleton().rrCreateWeapon(this, mWeaponL, "L");

    if(mWeaponR != nullptr)
        RenderManager::getSingleton().rrCreateWeapon(this, mWeaponR, "R");

    RenderManager::getSingleton().rrCreateWorkerTool(this);
}

void Creature::destroyMeshWeapons()
{
    if(getIsOnServerMap())
        return;

    if(mHexenHenMeshShown)
        return;

    if(mWeaponL != nullptr)
        RenderManager::getSingleton().rrDestroyWeapon(this, mWeaponL, "L");

    if(mWeaponR != nullptr)
        RenderManager::getSingleton().rrDestroyWeapon(this, mWeaponR, "R");

    RenderManager::getSingleton().rrDestroyWorkerTool(this);
}

GameEntityType Creature::getObjectType() const
{
    return GameEntityType::creature;
}

void Creature::addToGameMap(GameMap* gameMap)
{
    getGameMap()->addCreature(this);
    getGameMap()->addAnimatedObject(this);
    getGameMap()->addClientUpkeepEntity(this);

    if(!getIsOnServerMap())
        return;

    getGameMap()->addActiveObject(this);
}

//! \brief Removes the creature and releases any crypt spot or delivery reservation holding its body.
void Creature::removeFromGameMap(GameMap* gameMap)
{
    interruptGhostHunt();
    if(getIsOnServerMap())
    {
        for(Room* room : getGameMap()->getRoomsByType(RoomType::crypt))
            static_cast<RoomCrypt*>(room)->removeCorpse(*this);
    }
    fireEntityRemoveFromGameMap();
    removeEntityFromPositionTile();
    getGameMap()->removeCreature(this);
    getGameMap()->removeAnimatedObject(this);
    getGameMap()->removeClientUpkeepEntity(this);

    // Relationships only exist between creatures of the same keeper that are on the map
    if(getGameMap()->isRelationshipsEnabled())
        getGameMap()->getCreatureRelationships()->removeCreature(getName());

    if(!getIsOnServerMap())
        return;

    // If the creature has a homeTile where it sleeps, its bed needs to be destroyed.
    if (getHomeTile() != nullptr)
    {
        RoomDormitory* home = static_cast<RoomDormitory*>(getHomeTile()->getCoveringBuilding());
        home->releaseTileForSleeping(getHomeTile(), this);
    }

    fireRemoveEntityToSeatsWithVision();
    getGameMap()->removeActiveObject(this);
}

//! \brief Restores the base visual state, then seeks a decaying body to its authoritative phase counter and lays a
//! body loaded lying (death clip time past every clip, see LOADED_LYING_CLIP_SECONDS) down at once.
void Creature::restoreEntityState()
{
    MovableGameEntity::restoreEntityState();
    if(!getIsOnServerMap() && getAnimationStateName() == EntityAnimation::die_anim &&
       getAnimationTime() >= LOADED_LYING_CLIP_SECONDS)
        RenderManager::getSingleton().rrSettleCreatureFall(this);
    if(!getIsOnServerMap() && mDecayTurns >= 0.0 &&
       getAnimationStateName() == EntityAnimation::rot_anim && getAnimationState() != nullptr)
        getAnimationState()->setTimePosition(static_cast<Ogre::Real>(mDecayTurns));
}

//! \brief Describes the legacy creature fields and optional trailing appearance, skill, item and possession data.
std::string Creature::getCreatureStreamFormat()
{
    std::string format = MovableGameEntity::getMovableGameEntityStreamFormat();
    if(!format.empty())
        format += "\t";

    format += "ClassName\tLevel\tCurrentXP\tCurrentHP\tCurrentWakefulness"
            "\tCurrentHunger\tGoldToDeposit\tLeftWeapon\tRightWeapon\tCarriedSkill\tCarriedWeapon"
            "\tNbCreatureEffects\tN*CreatureEffects\t[Appearance]\t[Mana]\t[SkillBuild]\t[Items]\t[Needs urge dirt /Needs]\t[Wages missedWages /Wages]"
            "\t[Thirst thirst tavernMood tavernMoodTurns drunk vomited hangoverTurns /Thirst]"
            "\t[Spa spaMood relaxTurns mudTilesLeft /Spa]"
            "\t[Ko koTurnCounter arenaKnockOut /Ko]"
            "\t[Captivity prisonMood tortureMood prisonBrokenTurns tortureBrokenTurns /Captivity]"
            "\t[Corpse corpseTurns decayTurns /Corpse]"
            "\t[Possession keeperSeatId possessionTurns nbFollowers N*followerName /Possession]"
            "\t[PossessionGroup leaderName /PossessionGroup]";

    return format;
}

//! \brief Writes the creature, its optional skill state and its trailing tagged item block, the optional [Plague]
//! block of a sick creature, the optional [Portal] block of a creature that a portal brought and the running
//! possession of an AI keeper with its follow group.
void Creature::exportToStream(std::ostream& os) const
{
    const std::streamsize precision = os.precision();
    os << std::setprecision(std::numeric_limits<double>::max_digits10);
    MovableGameEntity::exportToStream(os);
    os << mDefinition->getClassName() << "\t";
    os << getLevel() << "\t" << mExp << "\t";
    // Numeric health preserves the current value while aura sources are rebuilt after loading all holders.
    os << getHP();
    os << "\t" << mWakefulness << "\t" << mHunger << "\t" << mGoldCarried;

    // Check creature weapons
    if(mWeaponL != nullptr)
        os << "\t" << mWeaponL->getName();
    else
        os << "\tnone";

    if(mWeaponR != nullptr)
        os << "\t" << mWeaponR->getName();
    else
        os << "\tnone";

    os << "\t" << Skills::toString(mSkillTypeDropDeath);

    os << "\t" << mWeaponDropDeath;

    uint32_t nbCreatureEffects = 0;
    for(EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() == EntityParticleEffectType::creature)
            ++nbCreatureEffects;
    }
    os << "\t" << nbCreatureEffects;
    for(EntityParticleEffect* effect : mEntityParticleEffects)
    {
        // We only save creature particle effects. The other are expected to be re-created
        // automatically (for example if it is a permanent effect for a creature)
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        CreatureParticleEffect* creatureParticleEffect = static_cast<CreatureParticleEffect*>(effect);
        os << "\t";
        CreatureEffectManager::write(*creatureParticleEffect->mEffect, os);
    }

    // Optional last token, missing in old saves and for creatures without appearance
    if(!mAppearance.isEmpty())
        os << "\t" << CreatureAppearanceLogic::toToken(mAppearance);

    // Current mana as a labelled token after the appearance, missing in old saves (they load with full mana)
    os << "\t" << MANA_SAVE_LABEL << mMana;
    os << "\tMerchantMood=" << mMerchantMood << "\tGoldRemainder=" << mGoldRemainder;
    os << "\t[Infirmary] " << mInfirmaryMood << " " << mInfirmaryMoodTurns << " [/Infirmary]";

    // Optional skill state (after the mana token), missing in old saves: their points are spent again at load
    if(mSkillBuild.mSeed != 0)
    {
        os << "\t" << SKILL_BUILD_MARKER << " ";
        CreatureSkillTree::writeBuild(mSkillBuild, os);
    }
    exportItemsToStream(os);

    if(mMissedWages > 0)
        os << "\t[Wages] " << mMissedWages << " [/Wages]";

    // Optional stolen gold block, missing in old saves and when nothing stolen is carried
    if(mGoldStolen > 0.0)
        os << "\t[Stolen] " << mGoldStolen << " [/Stolen]";

    // Optional champion block: the turns since the champion was summoned, so its free period goes on after a load
    // instead of starting again. Missing in old saves and for every other creature.
    if(mChampionTurns > 0)
        os << "\t[Champion] " << mChampionTurns << " [/Champion]";

    // Optional needs block (urge and creature dirt), last; missing in old saves and when both are 0
    if((mUrge > 0.0) || (mCreatureDirt > 0.0))
        os << "\t" << NEEDS_SAVE_OPEN << " " << mUrge << " " << mCreatureDirt << " " << NEEDS_SAVE_CLOSE;

    // Optional thirst block, after the needs block; missing in old saves and when all its values are 0
    if((mThirst > 0.0) || (mTavernMood != 0.0) || (mTavernMoodTurns > 0.0) || (mDrunk > 0.0) || mVomited ||
       (mHangoverTurns > 0.0))
    {
        os << "\t" << THIRST_SAVE_OPEN << " " << mThirst << " " << mTavernMood << " " << mTavernMoodTurns << " "
           << mDrunk << " " << (mVomited ? 1 : 0) << " " << mHangoverTurns << " " << THIRST_SAVE_CLOSE;
    }

    // Optional tavern cooldown block, after the thirst block; missing in old saves and when the cooldown is over
    if(mTavernCooldownTurns > 0)
        os << "\t" << TAVERN_COOLDOWN_SAVE_OPEN << " " << mTavernCooldownTurns << " " << TAVERN_COOLDOWN_SAVE_CLOSE;

    // Optional lava spa block, after the thirst block; missing in old saves and when all its values are 0
    if((mSpaMood > 0.0) || (mRelaxTurns > 0.0) || (mSpaMudTilesLeft > 0))
    {
        os << "\t" << SPA_SAVE_OPEN << " " << mSpaMood << " " << mRelaxTurns << " " << mSpaMudTilesLeft << " "
           << SPA_SAVE_CLOSE;
    }

    // Optional block of the running pleasure visit and the locks of casino, temple and arena (the spa lock is the
    // relaxation of the spa block, the tavern lock the cooldown block); missing when nothing runs
    if(hasPleasureState())
    {
        os << "\t" << ROOM_LOCKS_SAVE_OPEN << " " << mPleasureVisitKind << " " << mPleasureVisitGain << " "
           << mArenaWatchTurns << " " << mRoomLockTurns.size();
        for(const std::pair<const std::string, double>& lock : mRoomLockTurns)
            os << " " << lock.first << " " << lock.second;
        os << " " << ROOM_LOCKS_SAVE_CLOSE;
    }

    // Preserve an arena knockout, a death knockout and a temporary knockout, including one interrupted by a load: a
    // creature that lies when the game is saved lies again after loading (decision 991).
    if(mArenaKnockOut || mKoTurnCounter != 0)
        os << "\t" << KO_SAVE_OPEN << " " << mKoTurnCounter << " " << (mArenaKnockOut ? 1 : 0) << " " << KO_SAVE_CLOSE;

    // Optional captivity block; missing in old saves and when all its values are 0
    if((mPrisonBrokenTurns != 0) || (mTortureBrokenTurns != 0))
    {
        os << "	" << CAPTIVITY_SAVE_OPEN << " " << 0.0 << " " << 0.0 << " " << mPrisonBrokenTurns
           << " " << mTortureBrokenTurns << " " << CAPTIVITY_SAVE_CLOSE;
    }
    if(!isAlive())
    {
        os << "\t[Corpse] " << mCorpseTurns << " " << mDecayTurns << " [/Corpse]";
        if(mDeathCounter == std::numeric_limits<unsigned int>::max())
            os << "\tCorpseConsumed=1";
        else if(mDeathCounter == 0)
            os << "\tCorpseDeathPending=1";
        if(mIsCarried && !mCorpseCarrierName.empty())
            os << "\t" << CORPSE_CARRIER_SAVE_LABEL << mCorpseCarrierName;
    }
    // Stored mood block: the stored mood, the running effects, the lasting problems that hold, the used rooms that were
    // dirty and the relationships that affect the mood. Missing in old saves, which map their old mood to the stored one.
    if(!mDefinition->getCreatureMoods().empty())
    {
        os << "\t[Mood] " << mStoredMood << " " << (mMoodPrimed ? 1 : 0) << " " << mMoodEffects.size();
        for(const CreatureMoodEffect& effect : mMoodEffects)
            os << " " << effect.mName << " " << effect.mStrength << " " << effect.mTurnsLeft;
        os << " " << mMoodProblems.size();
        for(const std::pair<const std::string, double>& problem : mMoodProblems)
            os << " " << problem.first << " " << problem.second;
        os << " " << mMoodDirtRooms.size();
        for(const std::pair<const std::string, uint32_t>& room : mMoodDirtRooms)
            os << " " << room.first << " " << room.second;
        os << " " << mMoodRelationPairs.size();
        for(const std::pair<const std::string, int32_t>& pair : mMoodRelationPairs)
            os << " " << pair.first << " " << pair.second;
        os << " [/Mood]";
    }
    // The counters behind out of work, held in hand, turns without fight and tortured, and the slap memory: without them a
    // problem that holds would count as ended after a load. Missing in older saves.
    if(!mDefinition->getCreatureMoods().empty())
    {
        os << "	" << MOOD_COUNTERS_SAVE_OPEN << " " << mNbTurnsOutOfWork << " " << mNbTurnsInHand << " " << mNbTurnsWithoutBattle
           << " " << mNbTurnsTortureMood << " " << mSlapTurns.size();
        for(int64_t slapTurn : mSlapTurns)
            os << " " << slapTurn;
        os << " " << MOOD_COUNTERS_SAVE_CLOSE;
    }
    // Leave clock and rampage, saved one to one: the clock (running flag and game seconds), the rampage (game seconds left,
    // turns to the next hit and the next pile, the target tile). Missing in old saves and when neither runs.
    if(mLeaveClockRunning || isRampaging())
    {
        os << "\t" << MOOD_DECISION_SAVE_OPEN << " " << (mLeaveClockRunning ? 1 : 0) << " " << mLeaveClockSeconds << " "
           << mRampageSecondsLeft << " " << mRampageHitTurns << " " << mRampagePileTurns << " " << mRampageTargetX << " "
           << mRampageTargetY << " " << MOOD_DECISION_SAVE_CLOSE;
    }
    // The first value is the special mood of old saves (always 0 now), kept for the layout of the block
    if(mGhostRevived)
        os << " [GhostRevival] " << 0.0 << ' ' << mThirst << " [/GhostRevival]";
    if(mNbTurnsPrison != 0 || mNbTurnsTorture != 0)
        os << " [Captivity] " << mNbTurnsPrison << ' ' << mNbTurnsTorture << " [/Captivity]";
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
            static_cast<const CreatureActionHuntGhost*>(action.get())->exportToStream(os);
    if(mDefinition->isWorker())
        os << "\t[WorkerJob] " << static_cast<uint32_t>(mWorkerJob) << ' ' << (mWorkerJobFixed ? 1 : 0) << " [/WorkerJob]";
    // Optional plague block: the creature is sick, with the seat whose research sets the damage. Missing in old saves
    // and for a creature that is not sick
    if(mPlagueSick)
        os << "\t[Plague] " << mPlagueSeatId << " [/Plague]";
    // Optional portal block: the seat whose portal brought the creature (the portal rule). Missing in old saves and
    // level files and for every creature that joined in another way: such a creature takes no portal place
    if(mPortalSeatId >= 0)
        os << "\t[Portal] " << mPortalSeatId << " [/Portal]";
    // The running possession of an AI keeper: the seat of the keeper, the turns it has lasted (free period and drain
    // follow from them) and no follower: the group that follows the creature is its combat group, saved with the
    // combat groups (combat system A10); older saves list the followers of the old follow group here. A human keeper
    // cannot save while possessing. Missing in old saves.
    if((mPossessor != nullptr) && !mPossessor->getIsHuman() && (mPossessor->getSeat() != nullptr))
    {
        const uint32_t nbFollowers = 0;
        os << "\t" << POSSESSION_SAVE_OPEN << " " << mPossessor->getSeat()->getId() << " " << mPossessionTurns << " "
           << nbFollowers;
        os << " " << POSSESSION_SAVE_CLOSE;
    }
    // The aggro list with the current target and the seconds without an enemy in sight, so that a fight goes on after
    // a load. Missing in old saves and when the list is empty.
    if(!mAggroList.empty())
    {
        os << "\t" << AGGRO_SAVE_OPEN << " " << (mAggroTargetName.empty() ? std::string("-") : mAggroTargetName) << " "
           << mAggroQuietSeconds << " " << mAggroList.size();
        for(std::map<std::string, double>::const_iterator it = mAggroList.begin(); it != mAggroList.end(); ++it)
            os << " " << it->first << " " << it->second;
        os << " " << AGGRO_SAVE_CLOSE;
    }
    os.precision(precision);
}

//! \brief Reads legacy creature data with optional appearance, mana, skill state, item and possession data, the
//! optional [Plague] block of a sick creature and the optional [Portal] block of a creature that a portal brought (a
//! creature without it takes no portal place). A removed class of an older savegame or level is loaded as its
//! successor, and in a file written before the current creature roster a keeper-side or rogue creature of the class
//! that moved to the hero side as that class's successor; the creature then takes the mesh of its new class. A former
//! model file name is read as the current one.
bool Creature::importFromStream(std::istream& is)
{
    // Beware: A generic class name might be used here so we shouldn't use mDefinition
    // here as it is not set yet (for example, default worker will be available only after
    // seat lobby configuration)
    if(!MovableGameEntity::importFromStream(is))
        return false;
    std::string tempString;
    // A save without a [Mood] block (an old save or a level file) maps the old mood to the stored mood
    mMoodFromOldSave = true;

    if(!(is >> mDefinitionString))
        return false;
    const std::string loadedClass = mDefinitionString;
    mDefinitionString = getGameMap()->resolveLoadedClassName(mDefinitionString, getSeat());
    if(mDefinitionString != loadedClass)
    {
        const CreatureDefinition* successor = getGameMap()->getClassDescription(mDefinitionString);
        if(successor != nullptr)
            setMeshName(successor->getMeshName());
        OD_LOG_INF("Creature " + getName() + " of an older file is loaded as " + mDefinitionString);
    }
    // A creature of an older file may carry the former name of its model
    const std::string currentMesh = NameAliases::resolveCreatureMesh(getMeshName());
    if(currentMesh != getMeshName())
        setMeshName(currentMesh);
    if(!(is >> mLevel))
        return false;
    if(!(is >> mExp))
        return false;
    if(!(is >> mHpString))
        return false;
    if(!(is >> mWakefulness))
        return false;
    if(!(is >> mHunger))
        return false;
    if(!(is >> mGoldCarried))
        return false;
    if(!(is >> tempString))
        return false;
    if(tempString != "none")
    {
        mWeaponL = getGameMap()->getWeapon(tempString);
        if(mWeaponL == nullptr)
        {
            OD_LOG_ERR("Unknown weapon name=" + tempString);
        }
    }

    if(!(is >> tempString))
        return false;
    if(tempString != "none")
    {
        mWeaponR = getGameMap()->getWeapon(tempString);
        if(mWeaponR == nullptr)
        {
            OD_LOG_ERR("Unknown weapon name=" + tempString);
        }
    }

    if(!(is >> tempString))
        return false;
    mSkillTypeDropDeath = Skills::fromString(tempString);

    if(!(is >> mWeaponDropDeath))
        return false;

    mLevel = std::min(MAX_LEVEL, mLevel);

    uint32_t nbEffects;
    if(!(is >> nbEffects))
        return false;
    while(nbEffects > 0)
    {
        --nbEffects;
        CreatureEffect* effect = CreatureEffectManager::load(is);
        if(effect == nullptr)
            continue;

        addCreatureEffect(effect);
    }

    // Optional trailing tokens. Old saves end after the effects. The appearance token comes first (if any), then the
    // labelled mana token (see exportToStream) and the skill state marker with its tokens; each of them can also stand
    // alone when the creature has no appearance or the save is older.
    std::string appearanceToken;
    bool corpseConsumed = false;
    bool corpseDeathPending = false;
    while(is >> appearanceToken)
    {
        if(appearanceToken == "[Captivity]")
        {
            int32_t prisonTurns, tortureTurns;
            std::string close;
            if(!(is >> prisonTurns >> tortureTurns >> close) || close != "[/Captivity]" ||
               prisonTurns < 0 || tortureTurns < 0)
                return false;
            mNbTurnsPrison = prisonTurns;
            mNbTurnsTorture = tortureTurns;
            continue;
        }
        if(appearanceToken == "[Plague]")
        {
            int32_t plagueSeatId = -1;
            std::string close;
            if(!(is >> plagueSeatId >> close) || close != "[/Plague]")
                return false;
            mPlagueSick = true;
            mPlagueSeatId = plagueSeatId;
            continue;
        }
        if(appearanceToken == "[Portal]")
        {
            int32_t portalSeatId = -1;
            std::string close;
            if(!(is >> portalSeatId >> close) || close != "[/Portal]" || portalSeatId < 0)
                return false;
            mPortalSeatId = portalSeatId;
            continue;
        }
        if(appearanceToken == "[WorkerJob]")
        {
            uint32_t job = 0, fixed = 0;
            std::string close;
            if(!(is >> job >> fixed >> close) || job > static_cast<uint32_t>(WorkerJob::none) || fixed > 1 ||
               (fixed && job == static_cast<uint32_t>(WorkerJob::none)) || close != "[/WorkerJob]") return false;
            mWorkerJob = static_cast<WorkerJob>(job);
            mWorkerJobFixed = fixed != 0;
            continue;
        }
        if(appearanceToken == POSSESSION_SAVE_OPEN)
        {
            // The possessor is a player, who is known only when the game starts: restoreSavedPossession binds it. The
            // followers an older save lists (the old follow group) are read and dropped: the combat group follows now
            int32_t possessorSeatId = -1;
            uint32_t possessionTurns = 0;
            uint32_t nbMembers = 0;
            if(!(is >> possessorSeatId >> possessionTurns >> nbMembers) || (possessorSeatId < 0) ||
               (nbMembers > POSSESSION_SAVE_MAX_GROUP))
                return false;
            for(uint32_t ii = 0; ii < nbMembers; ++ii)
            {
                std::string memberName;
                if(!(is >> memberName))
                    return false;
            }
            std::string close;
            if(!(is >> close) || (close != POSSESSION_SAVE_CLOSE))
                return false;
            mSavedPossessorSeatId = possessorSeatId;
            mPossessionTurns = possessionTurns;
            continue;
        }
        if(appearanceToken == AGGRO_SAVE_OPEN)
        {
            std::string targetName;
            double quietSeconds = 0.0;
            uint32_t nbEntries = 0;
            if(!(is >> targetName >> quietSeconds >> nbEntries) || (nbEntries > AGGRO_SAVE_MAX_ENTRIES) ||
               (quietSeconds < 0.0))
                return false;
            std::map<std::string, double> entries;
            for(uint32_t ii = 0; ii < nbEntries; ++ii)
            {
                std::string enemyName;
                double aggro = 0.0;
                if(!(is >> enemyName >> aggro) || (aggro < 0.0))
                    return false;
                entries[enemyName] = aggro;
            }
            std::string close;
            if(!(is >> close) || (close != AGGRO_SAVE_CLOSE))
                return false;
            mAggroList = entries;
            mAggroTargetName = (targetName == "-") ? std::string() : targetName;
            mAggroQuietSeconds = quietSeconds;
            continue;
        }
        if(appearanceToken == POSSESSION_GROUP_SAVE_OPEN)
        {
            // A follower of the old follow group of an older save: read and dropped, the combat group follows now
            std::string leaderName;
            std::string close;
            if(!(is >> leaderName >> close) || (close != POSSESSION_GROUP_SAVE_CLOSE))
                return false;
            continue;
        }
        if(appearanceToken.compare(0, CORPSE_CARRIER_SAVE_LABEL.size(), CORPSE_CARRIER_SAVE_LABEL) == 0)
        {
            mCorpseCarrierName = appearanceToken.substr(CORPSE_CARRIER_SAVE_LABEL.size());
            continue;
        }
        if(appearanceToken == "CorpseDeathPending=1")
        {
            corpseDeathPending = true;
            continue;
        }
        if(appearanceToken == "CorpseConsumed=1")
        {
            corpseConsumed = true;
            continue;
        }
        if(appearanceToken == "[GhostRevival]")
        {
            std::string close;
            double oldSpecialMood = 0.0;
            if(!(is >> oldSpecialMood >> mSavedRevivalThirst >> close) || close!="[/GhostRevival]" ||
               !std::isfinite(mSavedRevivalThirst) || mSavedRevivalThirst<0.0 || mSavedRevivalThirst>THIRST_STATE_MAX) return false;
            mGhostRevived=true;mRevivalThirstFromSave=true;
            continue;
        }
        if(appearanceToken == "[GhostHunt]")
        {
            std::unique_ptr<CreatureActionHuntGhost> hunt(new CreatureActionHuntGhost(*this));
            if(!hunt->importFromStream(is)) return false;
            mActions.emplace_back(std::move(hunt));mGhostHuntLoaded=true;
            continue;
        }
        if(appearanceToken == "[Corpse]")
        {
            std::string close;
            if(!(is >> mCorpseTurns >> mDecayTurns >> close) || close != "[/Corpse]" ||
               !std::isfinite(mCorpseTurns) || !std::isfinite(mDecayTurns) ||
               mCorpseTurns < 0.0 || mDecayTurns < -1.0)
                return false;
            // Loaded corpses must never repeat the death drops, blood, notice or ghost.
            if(mHpString != "max" && Helper::toDouble(mHpString) <= 0.0)
                mDeathCounter = 1;
            continue;
        }
        if(appearanceToken == "[Infirmary]")
        {
            std::string close;
            if(!(is >> mInfirmaryMood >> mInfirmaryMoodTurns >> close) || close != "[/Infirmary]")
                return false;
            continue;
        }
        if(appearanceToken.compare(0, MERCHANT_MOOD_SAVE_LABEL.size(), MERCHANT_MOOD_SAVE_LABEL) == 0 ||
            appearanceToken.compare(0, GOLD_REMAINDER_SAVE_LABEL.size(), GOLD_REMAINDER_SAVE_LABEL) == 0)
        {
            const bool merchantMood = appearanceToken.compare(0, MERCHANT_MOOD_SAVE_LABEL.size(), MERCHANT_MOOD_SAVE_LABEL) == 0;
            const std::string value = appearanceToken.substr(merchantMood ? MERCHANT_MOOD_SAVE_LABEL.size() : GOLD_REMAINDER_SAVE_LABEL.size());
            char* end = nullptr;
            const double loaded = std::strtod(value.c_str(), &end);
            if(value.empty() || end == nullptr || *end != '\0' || !std::isfinite(loaded)) return false;
            if(merchantMood) mMerchantMood = loaded;
            else
            {
                if(loaded < 0.0 || loaded >= 1.0) return false;
                mGoldRemainder = loaded;
            }
            continue;
        }
        if(appearanceToken.compare(0, MANA_SAVE_LABEL.size(), MANA_SAVE_LABEL) == 0)
        {
            const std::string manaValue = appearanceToken.substr(MANA_SAVE_LABEL.size());
            char* parseEnd = nullptr;
            const double loadedMana = std::strtod(manaValue.c_str(), &parseEnd);
            if(!manaValue.empty() && (parseEnd != nullptr) && (*parseEnd == '\0') && (loadedMana >= 0.0))
            {
                mMana = loadedMana;
                mManaFromSave = true;
            }
            else
            {
                OD_LOG_WRN("Invalid mana token=" + appearanceToken);
            }
            continue;
        }

        if(appearanceToken == "[Stolen]")
        {
            std::string stolenClose;
            double stolenLoaded = 0.0;
            if(!(is >> stolenLoaded >> stolenClose) || (stolenClose != "[/Stolen]") || !std::isfinite(stolenLoaded))
                return false;
            setGoldStolen(stolenLoaded);
            continue;
        }

        if(appearanceToken == "[Champion]")
        {
            std::string championClose;
            if(!(is >> mChampionTurns >> championClose) || (championClose != "[/Champion]"))
                return false;
            continue;
        }

        if(appearanceToken == "[Wages]")
        {
            std::string wagesClose;
            if(!(is >> mMissedWages >> wagesClose) || (wagesClose != "[/Wages]"))
                return false;
            continue;
        }

        if(appearanceToken == NEEDS_SAVE_OPEN)
        {
            std::string needsClose;
            double loadedUrge = 0.0;
            double loadedDirt = 0.0;
            if(!(is >> loadedUrge >> loadedDirt >> needsClose) || (needsClose != NEEDS_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid needs block for creature=" + getName() + ", reason="
                    + (is.fail() ? "a value is missing or not a number" : "closing token is '" + needsClose
                    + "' instead of '" + NEEDS_SAVE_CLOSE + "'"));
                return false;
            }
            setUrge(loadedUrge);
            setCreatureDirt(loadedDirt);
            continue;
        }

        if(appearanceToken == THIRST_SAVE_OPEN)
        {
            std::string thirstClose;
            double loadedThirst = 0.0;
            double loadedTavernMood = 0.0;
            double loadedTavernMoodTurns = 0.0;
            double loadedDrunk = 0.0;
            int32_t loadedVomited = 0;
            double loadedHangoverTurns = 0.0;
            if(!(is >> loadedThirst >> loadedTavernMood >> loadedTavernMoodTurns >> loadedDrunk >> loadedVomited >>
                 loadedHangoverTurns >> thirstClose) || (thirstClose != THIRST_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid thirst block for creature=" + getName() + ", reason="
                    + (is.fail() ? "a value is missing or not a number" : "closing token is '" + thirstClose
                    + "' instead of '" + THIRST_SAVE_CLOSE + "'"));
                return false;
            }
            // The definition is not resolved yet (see the note at the top), so only the range is limited here;
            // setupDefinition clears non-thirsty types except the exact thirst restored by GhostRevival.
            mThirst = std::min(THIRST_STATE_MAX, std::max(0.0, loadedThirst));
            // The tavern mood of an old save is only kept to map the old mood to the stored mood
            mTavernMood = loadedTavernMood;
            mTavernMoodTurns = std::max(0.0, loadedTavernMoodTurns);
            setDrunk(loadedDrunk);
            setVomited(loadedVomited != 0);
            setHangoverTurns(loadedHangoverTurns);
            continue;
        }

        if(appearanceToken == TAVERN_COOLDOWN_SAVE_OPEN)
        {
            std::string cooldownClose;
            int32_t loadedCooldown = 0;
            if(!(is >> loadedCooldown >> cooldownClose) || (cooldownClose != TAVERN_COOLDOWN_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid tavern cooldown block for creature=" + getName() + ", reason="
                    + (is.fail() ? "a value is missing or not a number" : "closing token is '" + cooldownClose
                    + "' instead of '" + TAVERN_COOLDOWN_SAVE_CLOSE + "'"));
                return false;
            }
            setTavernCooldownTurns(loadedCooldown);
            continue;
        }

        if(appearanceToken == SPA_SAVE_OPEN)
        {
            std::string spaClose;
            double loadedSpaMood = 0.0;
            double loadedRelaxTurns = 0.0;
            int32_t loadedMudTilesLeft = 0;
            if(!(is >> loadedSpaMood >> loadedRelaxTurns >> loadedMudTilesLeft >> spaClose) || (spaClose != SPA_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid spa block for creature=" + getName() + ", reason="
                    + (is.fail() ? "a value is missing or not a number" : "closing token is '" + spaClose
                    + "' instead of '" + SPA_SAVE_CLOSE + "'"));
                return false;
            }
            setSpaMood(loadedSpaMood);
            setRelaxTurns(loadedRelaxTurns);
            setSpaMudTilesLeft(loadedMudTilesLeft);
            continue;
        }

        if(appearanceToken == ROOM_LOCKS_SAVE_OPEN)
        {
            std::string locksClose;
            int32_t loadedVisitKind = -1;
            double loadedVisitGain = 0.0;
            int32_t loadedWatchTurns = 0;
            uint32_t nbLocks = 0;
            if(!(is >> loadedVisitKind >> loadedVisitGain >> loadedWatchTurns >> nbLocks) ||
               !std::isfinite(loadedVisitGain) || (nbLocks > MAX_SAVED_ROOM_LOCKS))
            {
                OD_LOG_WRN("Invalid room locks block for creature=" + getName());
                return false;
            }
            std::map<std::string, double> loadedLocks;
            for(uint32_t ii = 0; ii < nbLocks; ++ii)
            {
                std::string lockName;
                double lockTurns = 0.0;
                if(!(is >> lockName >> lockTurns) || !std::isfinite(lockTurns))
                {
                    OD_LOG_WRN("Invalid room lock for creature=" + getName());
                    return false;
                }
                if(lockTurns > 0.0)
                    loadedLocks[lockName] = lockTurns;
            }
            if(!(is >> locksClose) || (locksClose != ROOM_LOCKS_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid room locks block for creature=" + getName() + ", closing token is '" + locksClose
                    + "' instead of '" + ROOM_LOCKS_SAVE_CLOSE + "'");
                return false;
            }
            const bool kindKnown = (loadedVisitKind >= static_cast<int32_t>(PleasureRoomKind::spa)) &&
                (loadedVisitKind <= static_cast<int32_t>(PleasureRoomKind::arena));
            mPleasureVisitKind = kindKnown ? loadedVisitKind : -1;
            mPleasureVisitGain = kindKnown ? loadedVisitGain : 0.0;
            mArenaWatchTurns = std::max(0, loadedWatchTurns);
            mRoomLockTurns = loadedLocks;
            continue;
        }

        if(appearanceToken == KO_SAVE_OPEN)
        {
            std::string koClose;
            double loadedKoTurns = 0.0;
            int32_t loadedArenaKnockOut = 0;
            if(!(is >> loadedKoTurns >> loadedArenaKnockOut >> koClose) || (koClose != KO_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid arena knock-out block for creature=" + getName());
                return false;
            }
            mKoTurnCounter = loadedKoTurns;
            mArenaKnockOut = (loadedArenaKnockOut != 0);
            continue;
        }

        if(appearanceToken == MOOD_DECISION_SAVE_OPEN)
        {
            int32_t loadedRunning = 0;
            double loadedClock = 0.0;
            double loadedRampage = 0.0;
            int32_t loadedHitTurns = 0;
            int32_t loadedPileTurns = 0;
            int32_t loadedTargetX = -1;
            int32_t loadedTargetY = -1;
            std::string decisionClose;
            if(!(is >> loadedRunning >> loadedClock >> loadedRampage >> loadedHitTurns >> loadedPileTurns >> loadedTargetX
                >> loadedTargetY >> decisionClose) || (decisionClose != MOOD_DECISION_SAVE_CLOSE) ||
               !std::isfinite(loadedClock) || !std::isfinite(loadedRampage))
            {
                OD_LOG_WRN("Invalid leave clock block for creature=" + getName());
                return false;
            }
            mLeaveClockRunning = (loadedRunning != 0);
            mLeaveClockSeconds = std::max(0.0, loadedClock);
            mRampageSecondsLeft = std::max(0.0, loadedRampage);
            mRampageHitTurns = std::max(0, loadedHitTurns);
            mRampagePileTurns = std::max(0, loadedPileTurns);
            mRampageTargetX = loadedTargetX;
            mRampageTargetY = loadedTargetY;
            continue;
        }

        if(appearanceToken == MOOD_COUNTERS_SAVE_OPEN)
        {
            int32_t loadedOutOfWork = 0;
            int32_t loadedInHand = 0;
            int32_t loadedWithoutBattle = 0;
            int32_t loadedTorture = 0;
            uint32_t nbSlaps = 0;
            std::string countersClose;
            if(!(is >> loadedOutOfWork >> loadedInHand >> loadedWithoutBattle >> loadedTorture >> nbSlaps) ||
               (nbSlaps > MOOD_SAVE_MAX_ITEMS))
            {
                OD_LOG_WRN("Invalid mood counters block for creature=" + getName());
                return false;
            }
            mSlapTurns.clear();
            for(uint32_t ii = 0; ii < nbSlaps; ++ii)
            {
                int64_t slapTurn = 0;
                if(!(is >> slapTurn))
                    return false;
                mSlapTurns.push_back(slapTurn);
            }
            if(!(is >> countersClose) || (countersClose != MOOD_COUNTERS_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid mood counters block for creature=" + getName());
                return false;
            }
            mNbTurnsOutOfWork = std::max(0, loadedOutOfWork);
            mNbTurnsInHand = std::max(0, loadedInHand);
            mNbTurnsWithoutBattle = std::max(0, loadedWithoutBattle);
            mNbTurnsTortureMood = std::max(0, loadedTorture);
            continue;
        }

        if(appearanceToken == "[Mood]")
        {
            double loadedStored = 0.0;
            int32_t loadedPrimed = 0;
            uint32_t nbItems = 0;
            std::string moodClose;
            if(!(is >> loadedStored >> loadedPrimed >> nbItems) || !std::isfinite(loadedStored) || (nbItems > MOOD_SAVE_MAX_ITEMS))
            {
                OD_LOG_WRN("Invalid mood block for creature=" + getName());
                return false;
            }
            mMoodEffects.clear();
            for(uint32_t ii = 0; ii < nbItems; ++ii)
            {
                CreatureMoodEffect effect;
                if(!(is >> effect.mName >> effect.mStrength >> effect.mTurnsLeft) || !std::isfinite(effect.mStrength) ||
                   !std::isfinite(effect.mTurnsLeft))
                {
                    OD_LOG_WRN("Invalid mood effect for creature=" + getName());
                    return false;
                }
                if(effect.mTurnsLeft > 0.0)
                    mMoodEffects.push_back(effect);
            }
            mMoodProblems.clear();
            if(!(is >> nbItems) || (nbItems > MOOD_SAVE_MAX_ITEMS))
                return false;
            for(uint32_t ii = 0; ii < nbItems; ++ii)
            {
                std::string problemName;
                double amount = 0.0;
                if(!(is >> problemName >> amount) || !std::isfinite(amount))
                    return false;
                mMoodProblems[problemName] = amount;
            }
            mMoodDirtRooms.clear();
            if(!(is >> nbItems) || (nbItems > MOOD_SAVE_MAX_ITEMS))
                return false;
            for(uint32_t ii = 0; ii < nbItems; ++ii)
            {
                std::string roomName;
                uint32_t stage = 0;
                if(!(is >> roomName >> stage))
                    return false;
                mMoodDirtRooms[roomName] = stage;
            }
            mMoodRelationPairs.clear();
            if(!(is >> nbItems) || (nbItems > MOOD_SAVE_MAX_ITEMS))
                return false;
            for(uint32_t ii = 0; ii < nbItems; ++ii)
            {
                std::string pairName;
                int32_t kind = 0;
                if(!(is >> pairName >> kind))
                    return false;
                mMoodRelationPairs[pairName] = kind;
            }
            if(!(is >> moodClose) || (moodClose != "[/Mood]"))
            {
                OD_LOG_WRN("Invalid mood block for creature=" + getName() + ", closing token is '" + moodClose + "'");
                return false;
            }
            mStoredMood = std::max(0.0, std::min(static_cast<double>(ConfigManager::getSingleton().getCreatureBaseMood()), loadedStored));
            mMoodPrimed = (loadedPrimed != 0);
            mMoodFromOldSave = false;
            continue;
        }

        if(appearanceToken == CAPTIVITY_SAVE_OPEN)
        {
            std::string captivityClose;
            double loadedPrisonMood = 0.0;
            double loadedTortureMood = 0.0;
            int32_t loadedPrisonBrokenTurns = 0;
            int32_t loadedTortureBrokenTurns = 0;
            int32_t loadedArenaKnockOut = 0;
            double loadedArenaKoTurns = 0.0;
            // Older captivity blocks may include the arena flag and its remaining knock-out time.
            bool captivityRead = static_cast<bool>(is >> loadedPrisonMood >> loadedTortureMood >> loadedPrisonBrokenTurns
                >> loadedTortureBrokenTurns >> captivityClose);
            if(captivityRead && (captivityClose != CAPTIVITY_SAVE_CLOSE))
            {
                std::istringstream flagStream(captivityClose);
                captivityRead = static_cast<bool>(flagStream >> loadedArenaKnockOut) && static_cast<bool>(is >> captivityClose);
                if(captivityRead && (captivityClose != CAPTIVITY_SAVE_CLOSE))
                {
                    std::istringstream koStream(captivityClose);
                    captivityRead = static_cast<bool>(koStream >> loadedArenaKoTurns) && static_cast<bool>(is >> captivityClose);
                }
            }
            if(!captivityRead || (captivityClose != CAPTIVITY_SAVE_CLOSE))
            {
                OD_LOG_WRN("Invalid captivity block for creature=" + getName() + ", reason="
                    + (is.fail() ? "a value is missing or not a number" : "closing token is '" + captivityClose
                    + "' instead of '" + CAPTIVITY_SAVE_CLOSE + "'"));
                return false;
            }
            mPrisonMood = loadedPrisonMood;
            mTortureMood = loadedTortureMood;
            mPrisonBrokenTurns = loadedPrisonBrokenTurns;
            mTortureBrokenTurns = loadedTortureBrokenTurns;
            // A legacy arena knock-out goes on with its remaining time and gets up when it runs out.
            if(loadedArenaKnockOut != 0)
            {
                mArenaKnockOut = true;
                mKoTurnCounter = std::max(1.0, loadedArenaKoTurns);
            }
            continue;
        }

        if(appearanceToken == SKILL_BUILD_MARKER)
        {
            if(!CreatureSkillTree::readBuild(is, mSkillBuild))
                return false;
        }
        else if(appearanceToken == "[Items]")
        {
            if(!importItemsFromStream(is))
                return false;
        }
        else
        {
            if(!CreatureAppearanceLogic::fromToken(appearanceToken, mAppearance))
            {
                OD_LOG_WRN("Invalid appearance token=" + appearanceToken);
            }
        }
    }

    // Apply last so arbitrary tag order preserves unprocessed deaths and consumed bodies exactly.
    if(mHpString != "max" && Helper::toDouble(mHpString) <= 0.0)
    {
        if(corpseConsumed)
            mDeathCounter = std::numeric_limits<unsigned int>::max();
        else if(corpseDeathPending)
            mDeathCounter = 0;
    }
    return true;
}

//! \brief Assigns a unique whole portrait on spawn or stably migrates a saved image number.
void Creature::assignAppearance(bool firstSpawn)
{
    if(!getIsOnServerMap() || (mDefinition == nullptr))
        return;

    PortraitCatalogRegistry& registry = getAppearanceRegistry();
    CreatureAppearanceLogic::CatalogExistsFunction exists =
        std::bind(&PortraitCatalogRegistry::hasCatalog, &registry, std::placeholders::_1);
    std::string catalogId = CreatureAppearanceLogic::resolveCatalogId(mDefinition->getMeshName(), getGender(), exists);
    if(catalogId.empty())
    {
        mAppearanceNoCatalog = true;
        mAppearanceNoCatalogGeneration = registry.getCatalogGeneration();
        return;
    }
    mAppearanceNoCatalog = false;

    const PortraitCatalog* catalog = registry.getCatalog(catalogId);
    std::vector<std::string> messages = registry.takeMessages();
    for(std::vector<std::string>::const_iterator it = messages.begin(); it != messages.end(); ++it)
    {
        OD_LOG_WRN("Dungeonbook appearance: " + *it);
    }

    // No catalog (yet): the appearance is derived later like for old saves, a stored one is kept
    if(catalog == nullptr)
        return;

    if(firstSpawn)
    {
        std::vector<CreatureAppearance> taken;
        std::vector<Creature*> mates = getGameMap()->getCreaturesBySeat(getSeat());
        for(std::vector<Creature*>::const_iterator it = mates.begin(); it != mates.end(); ++it)
        {
            const CreatureAppearance& other = (*it)->getAppearance();
            if(other.getCatalogId() == catalogId)
                taken.push_back(other);
        }

        mAppearance = CreatureAppearanceLogic::pickRandom(*catalog, catalogId, getAppearanceRandom, taken);
        mAppearanceValidated = true;
        return;
    }

    if(mAppearance.isEmpty())
        mAppearance = CreatureAppearanceLogic::pickStable(*catalog, catalogId, getName());
    else
        CreatureAppearanceLogic::validate(*catalog, catalogId, getName(), mAppearance);

    mAppearanceValidated = true;
}

//! \brief Retries unavailable whole catalogs and sends an updated appearance only when it changes.
void Creature::retryAppearance()
{
    // A creature without catalog id is only looked at when the catalog generation changed: no waiting period
    if((mAppearanceRetryTurns > 0) && !mAppearanceNoCatalog)
    {
        --mAppearanceRetryTurns;
        return;
    }
    mAppearanceRetryTurns = APPEARANCE_RETRY_TURNS;

    // A catalog that was missing or invalid at spawn may be there now: the registry looks again, then the
    // appearance is derived like for old saves
    getAppearanceRegistry().retryFailed();
    CreatureAppearance before = mAppearance;
    assignAppearance(false);
    if(mAppearance.isEmpty() || (mAppearance == before))
        return;

    // Clients that already know the creature get the new appearance once, the others receive it
    // with the full creature data when they see it
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* notification = new ServerNotification(
            ServerNotificationType::creatureAppearance, seat->getPlayer());
        notification->mPacket << getName() << CreatureAppearanceLogic::toToken(mAppearance);
        ODServer::getSingleton().queueServerNotification(notification);
    }
}

void Creature::setAppearanceFromServer(const CreatureAppearance& appearance)
{
    if(getIsOnServerMap())
        return;

    mAppearance = appearance;
}

namespace
{
//! \brief Writes one nullable item slot in the compact save format.
void writeItemSlot(std::ostream& stream, const std::unique_ptr<ItemInstance>& item)
{
    stream << ' ';
    if(item.get() == nullptr)
        stream << "none";
    else
        item->exportToStream(stream);
}

//! \brief Reads one nullable save slot without consuming data belonging to following slots.
bool readItemSlot(std::istream& stream, std::unique_ptr<ItemInstance>& item)
{
    std::string id;
    if(!(stream >> id))
        return false;
    if(id == "none")
    {
        item.reset();
        return true;
    }
    std::unique_ptr<ItemInstance> loaded(new ItemInstance);
    if(!loaded->importFromStream(stream, id))
        return false;
    item = std::move(loaded);
    return true;
}

//! \brief Writes a packet slot with a presence bit, masking private slots for foreign seats.
void writeItemSlotPacket(ODPacket& packet, const std::unique_ptr<ItemInstance>& item, bool visible)
{
    const bool present = visible && item.get() != nullptr;
    packet << present;
    if(present)
        item->exportToPacket(packet);
}

//! \brief Reads a nullable packet slot, retaining no partially received instance.
bool readItemSlotPacket(ODPacket& packet, std::unique_ptr<ItemInstance>& item)
{
    bool present = false;
    if(!(packet >> present))
        return false;
    if(!present)
    {
        item.reset();
        return true;
    }
    std::unique_ptr<ItemInstance> loaded(new ItemInstance);
    if(!loaded->importFromPacket(packet))
        return false;
    item = std::move(loaded);
    return true;
}
}

//! \brief Writes every carried item in the optional trailing creature block.
void Creature::exportItemsToStream(std::ostream& stream) const
{
    stream << " [Items]";
    for(const std::unique_ptr<ItemInstance>& item : mEquipment)
        writeItemSlot(stream, item);
    stream << ' ' << mPotionSlots.size();
    for(const std::unique_ptr<ItemInstance>& item : mPotionSlots)
        writeItemSlot(stream, item);
    for(const std::unique_ptr<ItemInstance>& item : mInventory)
        writeItemSlot(stream, item);
    stream << " [/Items]";
}

//! \brief Loads a complete carried-item block and reconstructs its share of the Epic registry.
bool Creature::importItemsFromStream(std::istream& stream)
{
    static const uint32_t MAX_POTION_SLOTS = 3;
    std::array<std::unique_ptr<ItemInstance>, 6> equipment;
    std::array<std::unique_ptr<ItemInstance>, 4> inventory;
    std::vector<std::unique_ptr<ItemInstance>> potions;
    for(std::unique_ptr<ItemInstance>& item : equipment)
    {
        if(!readItemSlot(stream, item))
            return false;
    }
    uint32_t count = 0;
    if(!(stream >> count) || count > MAX_POTION_SLOTS)
        return false;
    potions.resize(count);
    for(std::unique_ptr<ItemInstance>& item : potions)
    {
        if(!readItemSlot(stream, item))
            return false;
    }
    for(std::unique_ptr<ItemInstance>& item : inventory)
    {
        if(!readItemSlot(stream, item))
            return false;
    }
    std::string end;
    if(!(stream >> end) || end != "[/Items]")
        return false;
    mEquipment = std::move(equipment);
    mInventory = std::move(inventory);
    mPotionSlots = std::move(potions);
    for(const std::unique_ptr<ItemInstance>& item : mEquipment)
    {
        if(item.get() != nullptr)
            getGameMap()->registerEpic(*item);
    }
    for(const std::unique_ptr<ItemInstance>& item : mInventory)
    {
        if(item.get() != nullptr)
            getGameMap()->registerEpic(*item);
    }
    return true;
}

//! \brief Sends hand appearances to everyone and private equipment, potions and inventory only to the owner.
void Creature::exportItemsToPacket(ODPacket& packet, const Seat* seat) const
{
    const bool ownData = seat != nullptr && seat == getSeat();
    packet << mMaxHP;
    for(size_t index = 0; index < mEquipment.size(); ++index)
        writeItemSlotPacket(packet, mEquipment[index], ownData || index < 2);
    packet << static_cast<uint32_t>(mPotionSlots.size());
    for(const std::unique_ptr<ItemInstance>& item : mPotionSlots)
        writeItemSlotPacket(packet, item, ownData);
    for(const std::unique_ptr<ItemInstance>& item : mInventory)
        writeItemSlotPacket(packet, item, ownData);
    const uint32_t potionCount = ownData ? static_cast<uint32_t>(mPotionContributions.size()) : 0;
    packet << potionCount;
    if(ownData)
    {
        for(const std::pair<const CreatureEffect* const, std::pair<std::string, double>>& entry : mPotionContributions)
            packet << entry.second.first << entry.second.second;
    }
    const double guardWall = ownData ? getGameMap()->getItemAura(*this, "GuardWall") : 0.0;
    const double rally = ownData ? getGameMap()->getItemAura(*this, "Rally") : 0.0;
    packet << guardWall << rally;
    packet << (ownData ? mMerchantMood : 0.0) << static_cast<uint8_t>(ownData ? mLastItemDeal : 0)
        << (ownData ? mLastItemName : std::string());
    if(ownData) { mLastItemDeal = 0; mLastItemName.clear(); }
}

//! \brief Adopts a complete item update and refreshes client hand meshes when their quality changes.
bool Creature::importItemsFromPacket(ODPacket& packet)
{
    static const uint32_t MAX_POTION_SLOTS = 3;
    std::array<std::unique_ptr<ItemInstance>, 6> equipment;
    std::array<std::unique_ptr<ItemInstance>, 4> inventory;
    std::vector<std::unique_ptr<ItemInstance>> potions;
    double maximumHealth = 0.0;
    if(!(packet >> maximumHealth) || !std::isfinite(maximumHealth) || maximumHealth < 0.0)
        return false;
    for(std::unique_ptr<ItemInstance>& item : equipment)
    {
        if(!readItemSlotPacket(packet, item))
            return false;
    }
    uint32_t count = 0;
    if(!(packet >> count) || count > MAX_POTION_SLOTS)
        return false;
    potions.resize(count);
    for(std::unique_ptr<ItemInstance>& item : potions)
    {
        if(!readItemSlotPacket(packet, item))
            return false;
    }
    for(std::unique_ptr<ItemInstance>& item : inventory)
    {
        if(!readItemSlotPacket(packet, item))
            return false;
    }
    uint32_t contributionCount = 0;
    if(!(packet >> contributionCount) || contributionCount > ConfigManager::getSingleton().getPotions().size())
        return false;
    std::vector<std::pair<std::string, double>> contributions;
    for(uint32_t index = 0; index < contributionCount; ++index)
    {
        std::pair<std::string, double> value("", 0.0);
        if(!(packet >> value.first >> value.second) || !std::isfinite(value.second))
            return false;
        contributions.push_back(value);
    }
    double guardWall = 0.0;
    double rally = 0.0;
    if(!(packet >> guardWall >> rally) || !std::isfinite(guardWall) || !std::isfinite(rally))
        return false;
    double merchantMood = 0.0;
    uint8_t deal = 0;
    std::string itemName;
    if(!(packet >> merchantMood >> deal >> itemName) || !std::isfinite(merchantMood) || deal > 5) return false;
    bool handChanged = false;
    for(size_t index = 0; index < 2; ++index)
    {
        const ItemInstance* oldItem = mEquipment[index].get();
        const ItemInstance* newItem = equipment[index].get();
        if(oldItem == nullptr || newItem == nullptr)
            handChanged = handChanged || oldItem != newItem;
        else
            handChanged = handChanged || oldItem->mDefinitionId != newItem->mDefinitionId || oldItem->mQuality != newItem->mQuality;
    }
    mEquipment = std::move(equipment);
    mInventory = std::move(inventory);
    mPotionSlots = std::move(potions);
    mMaxHP = maximumHealth;
    mClientPotionContributions = contributions;
    mClientGuardWall = guardWall;
    mClientRally = rally;
    mMerchantMood = merchantMood;
    if(deal != 0 && mDefinition != nullptr && isSocialFeedSource())
    {
        social::PostCategory category = social::PostCategory::Bought;
        if(deal == 2) category = social::PostCategory::Bargain;
        else if(deal == 3) category = social::PostCategory::Fleeced;
        else if(deal == 4) category = social::PostCategory::Gift;
        else if(deal == 5) category = social::PostCategory::EpicFind;
        social::PostLog::getSingleton().addPost(getGameMap()->getTurnNumber(), getName(),
            mDefinition->getClassName(), mDefinition->isWorker(), category, 0, itemName);
        if(CreatureReactions::getSingletonPtr() != nullptr)
        {
            std::string event;
            if(deal == 2) event = "ItemBargain";
            else if(deal == 3) event = "ItemFleeced";
            else if(deal == 4) event = "ItemGift";
            else if(deal == 5) event = "ItemEpic";
            if(!event.empty()) CreatureReactions::getSingleton().trigger(this, event);
        }
    }
    if(handChanged && !getIsOnServerMap() && getEntityNode() != nullptr)
    {
        destroyMeshWeapons();
        createMeshWeapons();
    }
    return true;
}

//! \brief Returns the sum of the requested bonus across worn slots, with the creature advantage of the worn weapon
//! when that weapon belongs to this creature's class.
double Creature::getItemBonus(const std::string& kind) const
{
    double sum = 0.0;
    for(const std::unique_ptr<ItemInstance>& item : mEquipment)
    {
        if(item.get() != nullptr)
            sum += item->getBonus(kind);
    }
    return sum + getCreatureAdvantageBonus(kind);
}

//! \brief Returns the sum of one special effect across worn slots.
double Creature::getItemEffect(const std::string& id) const
{
    double sum = 0.0;
    for(const std::unique_ptr<ItemInstance>& item : mEquipment)
    {
        if(item.get() != nullptr)
            sum += item->getEffect(id);
    }
    return sum;
}

//! \brief Converts level-equivalent equipment bonuses to the wearer's natural attribute points; the damage attribute
//! goes to dexterity for the marksman and mage groups (the former archer and caster groups), else to strength.
double Creature::getItemAttribute(const std::string& attribute) const
{
    if(mDefinition == nullptr)
        return 0.0;
    if(attribute == "Life")
        return getItemBonus("Life") * mDefinition->getLifePerLevel();
    if(attribute == "Mana")
        return getItemBonus("Mana") * mDefinition->getManaPerLevel();
    const std::string& group = mDefinition->getSkillGroup();
    const bool dexterity = group == "marksman" || group == "mage";
    if(attribute == "Dexterity" && dexterity)
        return getItemBonus("DamageAttribute") * mDefinition->getDexterityPerLevel();
    if(attribute == "Strength" && !dexterity)
        return getItemBonus("DamageAttribute") * mDefinition->getStrengthPerLevel();
    return 0.0;
}

//! \brief Rebuilds derived equipment stats, preserving existing health rather than healing on an equip change.
void Creature::itemsChanged()
{
    mNeedFireRefresh = true;
    // The tree advantages of the worn weapon items change the strength of the skill tree skills
    mTreeSkillsDirty = true;
    if(mDefinition == nullptr)
        return;
    buildStats();
    mHp = std::min(mHp, mMaxHP);
    mMana = std::min(mMana, getMaxMana());
    computeCreatureOverlayHealthValue();
}

//! \brief Exchanges one equipment slot and returns the replaced item to its new holder.
std::unique_ptr<ItemInstance> Creature::setEquipment(size_t slot, std::unique_ptr<ItemInstance> item)
{
    std::unique_ptr<ItemInstance> previous = std::move(mEquipment.at(slot));
    mEquipment.at(slot) = std::move(item);
    itemsChanged();
    return previous;
}

//! \brief Exchanges one carried inventory slot and marks the creature for refresh.
std::unique_ptr<ItemInstance> Creature::setInventorySlot(size_t slot, std::unique_ptr<ItemInstance> item)
{
    std::unique_ptr<ItemInstance> previous = std::move(mInventory.at(slot));
    mInventory.at(slot) = std::move(item);
    mNeedFireRefresh = true;
    return previous;
}

//! \brief Exchanges one unstacked potion slot and marks it for refresh.
std::unique_ptr<ItemInstance> Creature::setPotionSlot(size_t slot, std::unique_ptr<ItemInstance> item)
{
    std::unique_ptr<ItemInstance> previous = std::move(mPotionSlots.at(slot));
    mPotionSlots.at(slot) = std::move(item);
    mNeedFireRefresh = true;
    return previous;
}

//! \brief Adds potion slots at their configured creature levels.
void Creature::resizePotionSlots()
{
    size_t count = 1;
    if(mLevel >= ConfigManager::getSingleton().getItemSetting("Potions", "PotionSlotLevel3"))
        count = 3;
    else if(mLevel >= ConfigManager::getSingleton().getItemSetting("Potions", "PotionSlotLevel2"))
        count = 2;
    if(mPotionSlots.size() < count)
    {
        mPotionSlots.resize(count);
        mNeedFireRefresh = true;
    }
}

//! \brief Multiplies the active contributions of a single potion kind.
double Creature::getPotionFactor(const std::string& kind) const
{
    double factor = 1.0;
    if(!getIsOnServerMap())
    {
        for(const std::pair<std::string, double>& entry : mClientPotionContributions)
        {
            if(entry.first == kind)
                factor *= entry.second;
        }
        return factor;
    }
    for(const std::pair<const CreatureEffect* const, std::pair<std::string, double>>& entry : mPotionContributions)
    {
        if(entry.second.first == kind)
            factor *= entry.second.second;
    }
    return factor;
}

//! \brief Gives dexterity potions their configured critical chance points.
double Creature::getPotionCritChance() const
{
    const double DEXTERITY_SMALL = ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionFactorSmall");
    const double DEXTERITY_MEDIUM = ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionFactorMedium");
    const double DEXTERITY_LARGE = ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionFactorLarge");
    double points = 0.0;
    if(!getIsOnServerMap())
    {
        const double factor = getPotionFactor("DexterityChange");
        if(factor >= DEXTERITY_LARGE) return ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritLarge");
        if(factor >= DEXTERITY_MEDIUM) return ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritMedium");
        if(factor >= DEXTERITY_SMALL) return ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritSmall");
        return 0.0;
    }
    for(const std::pair<const CreatureEffect* const, std::pair<std::string, double>>& entry : mPotionContributions)
    {
        if(entry.second.first != "DexterityChange")
            continue;
        if(entry.second.second >= DEXTERITY_LARGE)
            points += ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritLarge");
        else if(entry.second.second >= DEXTERITY_MEDIUM)
            points += ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritMedium");
        else if(entry.second.second >= DEXTERITY_SMALL)
            points += ConfigManager::getSingleton().getItemSetting("Potions", "DexterityPotionCritSmall");
    }
    return points;
}

//! \brief Applies one timed potion multiplier and scales current health only for a maximum-health potion.
void Creature::setPotionContribution(const CreatureEffect* source, const std::string& kind, double value)
{
    const double oldMaximum = mMaxHP;
    mPotionContributions[source] = std::make_pair(kind, value);
    if(mDefinition == nullptr)
        return;
    buildStats();
    if(kind == "MaxHPChange" && oldMaximum > 0.0)
        mHp *= mMaxHP / oldMaximum;
    mNeedFireRefresh = true;
}

//! \brief Removes one timed potion multiplier and reverses its health scaling without killing the creature.
void Creature::removePotionContribution(const CreatureEffect* source)
{
    std::map<const CreatureEffect*, std::pair<std::string, double>>::iterator found = mPotionContributions.find(source);
    if(found == mPotionContributions.end())
        return;
    const bool healthPotion = found->second.first == "MaxHPChange";
    const double oldMaximum = mMaxHP;
    mPotionContributions.erase(found);
    if(mDefinition == nullptr)
        return;
    buildStats();
    if(healthPotion && oldMaximum > 0.0 && mHp > 0.0)
        mHp = std::max(1.0, mHp * mMaxHP / oldMaximum);
    mMana = std::min(mMana, getMaxMana());
    mNeedFireRefresh = true;
}

//! \brief Adds conditional item defense after the natural defense curve.
double Creature::getItemDefenseFactor() const
{
    double bonus = getItemBonus("Defense%") + getItemEffect("ThickPlates");
    if(mMaxHP > 0.0 && mHp < mMaxHP * ConfigManager::getSingleton().getItemSetting("ItemEffects", "LastStandHealthShare"))
        bonus += getItemEffect("LastStand");
    if(getItemEffect("Bulwark") != 0.0)
    {
        for(const Creature* mate : getOwnCreaturesWithin(ConfigManager::getSingleton().getItemSetting("ItemEffects", "BulwarkRadius")))
        {
            if(mate != this)
            {
                bonus += getItemEffect("Bulwark");
                break;
            }
        }
    }
    return (1.0 + bonus / 100.0) * getPotionFactor("DefenseChange");
}

//! \brief Ends every running freeze effect while preserving other effects.
void Creature::endFreeze()
{
    for(EntityParticleEffect* particle : mEntityParticleEffects)
    {
        if(particle->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;
        CreatureParticleEffect* effect = static_cast<CreatureParticleEffect*>(particle);
        if(effect->mEffect->getEffectName() != "Frozen")
            continue;
        effect->mEffect->releaseEffect(*this);
        effect->mEffect->mNbTurnsEffect = 0.0;
        effect->mNbTurnsEffect = 0;
    }
    mNeedFireRefresh = true;
}

//! \brief Returns natural sight extended by worn Far Sight effects.
int32_t Creature::getTileSightRadius() const
{
    return mDefinition->getSightRadius() + static_cast<int32_t>(getItemEffect("FarSight"));
}

//! \brief Builds natural health and defenses with their combat curves, retaining other stat growth. The move%
//! passives of the skills raise the speeds.
void Creature::buildStats()
{
    resizePotionSlots();
    // Get the base value
    mMaxHP = mDefinition->getMinHp();
    mDigRate = mDefinition->getDigRate();
    mClaimRate = mDefinition->getClaimRate();
    mGroundSpeed = mDefinition->getMoveSpeedGround();
    mWaterSpeed = mDefinition->getMoveSpeedWater();
    mLavaSpeed  = mDefinition->getMoveSpeedLava();

    mPhysicalDefense = mDefinition->getPhysicalDefense();
    mMagicalDefense = mDefinition->getMagicalDefense();
    mElementDefense = mDefinition->getElementDefense();

    // Hit points follow the Life attribute level, so equipment can raise them even at level 1, then the hp% passives
    mMaxHP = CreatureProgression::combatStatAt(mMaxHP, mDefinition->getHpPerLevel(), getLifeLevel(),
        CreatureProgression::hpMultiplierAt) * (1.0 + getSkillPassive("hp%") / 100.0) * getPotionFactor("MaxHPChange");

    // Improve the stats to the current level
    double multiplier = mLevel - 1;
    if (multiplier <= 0.0)
    {
        for(const std::pair<const CreatureEffect* const, CreatureDefenseBonus>& entry : mDefenseContributions)
        {
            mPhysicalDefense += entry.second.mPhy;
            mMagicalDefense += entry.second.mMag;
            mElementDefense += entry.second.mEle;
        }
        applyMovePassive();
        return;
    }

    mDigRate += mDefinition->getDigRatePerLevel() * multiplier;
    mClaimRate += mDefinition->getClaimRatePerLevel() * multiplier;
    mGroundSpeed += mDefinition->getGroundSpeedPerLevel() * multiplier;
    mWaterSpeed += mDefinition->getWaterSpeedPerLevel() * multiplier;
    mLavaSpeed += mDefinition->getLavaSpeedPerLevel() * multiplier;

    mPhysicalDefense = CreatureProgression::combatStat(mPhysicalDefense, mDefinition->getPhysicalDefPerLevel(), mLevel,
        CreatureProgression::damageMultiplier);
    mMagicalDefense = CreatureProgression::combatStat(mMagicalDefense, mDefinition->getMagicalDefPerLevel(), mLevel,
        CreatureProgression::damageMultiplier);
    mElementDefense = CreatureProgression::combatStat(mElementDefense, mDefinition->getElementDefPerLevel(), mLevel,
        CreatureProgression::damageMultiplier);
    for(const std::pair<const CreatureEffect* const, CreatureDefenseBonus>& entry : mDefenseContributions)
    {
        mPhysicalDefense += entry.second.mPhy;
        mMagicalDefense += entry.second.mMag;
        mElementDefense += entry.second.mEle;
    }
    applyMovePassive();
}

//! \brief Multiplies the three move speeds by the move% passives of the skills.
void Creature::applyMovePassive()
{
    const double factor = mSpeedModifier * (1.0 + getSkillPassive("move%") / 100.0);
    mGroundSpeed *= factor;
    mWaterSpeed *= factor;
    mLavaSpeed *= factor;
}

Creature* Creature::getCreatureFromStream(GameMap* gameMap, std::istream& is)
{
    Creature* creature = new Creature(gameMap);
    if(!creature->importFromStream(is))
    {
        delete creature;
        return nullptr;
    }
    return creature;
}

Creature* Creature::getCreatureFromPacket(GameMap* gameMap, ODPacket& is)
{
    Creature* creature = new Creature(gameMap);
    creature->importFromPacket(is);
    return creature;
}

//! \brief Writes full creature data with private item slots masked for foreign seats; the Invisibility spell
//! state follows the chicken state.
void Creature::exportToPacket(ODPacket& os, const Seat* seat) const
{
    MovableGameEntity::exportToPacket(os, seat);
    const std::string& className = mDefinition->getClassName();
    os << className;
    os << mLevel;
    os << mExp;

    os << mHp;
    os << mMaxHP;

    os << mDigRate;
    os << mClaimRate;
    os << mWakefulness;
    os << mHunger;

    os << getMoveSpeedGround();
    os << getMoveSpeedWater();
    os << getMoveSpeedLava();

    os << mPhysicalDefense;
    os << mMagicalDefense;
    os << mElementDefense;
    os << mOverlayHealthValue;

    // Only allied players should see creature mood (except some states)
    uint32_t moodValue = 0;
    if(seat->isAlliedSeat(getSeat()))
        moodValue = mOverlayMoodValue;
    else if(mSeatPrison != nullptr)
    {
        if(mSeatPrison->isAlliedSeat(seat))
            moodValue = mOverlayMoodValue & CreatureMoodValues::MoodPrisonFiltersPrisonAllies;
        else
            moodValue = mOverlayMoodValue & CreatureMoodValues::MoodPrisonFiltersAllPlayers;
    }

    os << moodValue;
    os << mSpeedModifier;

    if(mWeaponL != nullptr)
        os << mWeaponL->getName();
    else
        os << "none";

    if(mWeaponR != nullptr)
        os << mWeaponR->getName();
    else
        os << "none";

    os << isHexenHen();
    // The Invisibility spell (only the own keeper and his allies get the creature while it runs)
    os << isSpellInvisible();
    exportMoodToPacket(os, seat);
    exportActivityToPacket(os, seat);
    exportProgressToPacket(os, seat);
    // Current mana (the maximum follows from type, level and equipment on the client)
    os << mMana;
    // Dungeonbook appearance: chosen by the server, sent once with the full creature data (empty: none)
    os << CreatureAppearanceLogic::toToken(mAppearance);
    // The skill state and carried gold are followed by the visible item slots and active owner contributions, then
    // the needs (urge and creature dirt) for the stats window, then the thirst state (thirst, tavern mood,
    // drunkenness, hangover), followed by corpse lie and decay turns
    exportSkillBuildToPacket(os);
    os << mGoldCarried;
    exportItemsToPacket(os, seat);
    os << (seat == getSeat() ? mInfirmaryMood : 0.0);
    os << mUrge;
    os << mCreatureDirt;
    exportThirstStateToPacket(os);
    // The lava spa state is only sent to the own seat (the same two fields as in the update packet, 0 for every other
    // seat)
    if(seat == getSeat())
        exportSpaStateToPacket(os);
    else
    {
        os << 0.0;
        os << 0.0;
    }
    exportMoodEffectsToPacket(os, seat);
    os << mCorpseTurns << mDecayTurns;
    os << mGhostBackpack << mGhostBeamTarget << mGhostBoxMode << mGhostThrowTarget << mGhostThrowTurns;
    // The stolen part of the carried gold sizes the thief sack; the live drag worker follows it.
    os << mGoldStolen;
    os << mDragWorkerName;
}

//! \brief Reads full creature data, including the trailing rolled item slots and the Invisibility spell state.
void Creature::importFromPacket(ODPacket& is)
{
    MovableGameEntity::importFromPacket(is);
    std::string tempString;

    OD_ASSERT_TRUE(is >> mDefinitionString);

    OD_ASSERT_TRUE(is >> mLevel);
    OD_ASSERT_TRUE(is >> mExp);

    OD_ASSERT_TRUE(is >> mHp);
    OD_ASSERT_TRUE(is >> mMaxHP);

    OD_ASSERT_TRUE(is >> mDigRate);
    OD_ASSERT_TRUE(is >> mClaimRate);
    OD_ASSERT_TRUE(is >> mWakefulness);
    OD_ASSERT_TRUE(is >> mHunger);

    OD_ASSERT_TRUE(is >> mGroundSpeed);
    OD_ASSERT_TRUE(is >> mWaterSpeed);
    OD_ASSERT_TRUE(is >> mLavaSpeed);

    OD_ASSERT_TRUE(is >> mPhysicalDefense);
    OD_ASSERT_TRUE(is >> mMagicalDefense);
    OD_ASSERT_TRUE(is >> mElementDefense);

    OD_ASSERT_TRUE(is >> mOverlayHealthValue);
    OD_ASSERT_TRUE(is >> mOverlayMoodValue);
    OD_ASSERT_TRUE(is >> mSpeedModifier);

    OD_ASSERT_TRUE(is >> tempString);
    if(tempString != "none")
    {
        mWeaponL = getGameMap()->getWeapon(tempString);
        if(mWeaponL == nullptr)
        {
            OD_LOG_ERR("Unknown weapon name=" + tempString);
        }
    }

    OD_ASSERT_TRUE(is >> tempString);
    if(tempString != "none")
    {
        mWeaponR = getGameMap()->getWeapon(tempString);
        if(mWeaponR == nullptr)
        {
            OD_LOG_ERR("Unknown weapon name=" + tempString);
        }
    }

    OD_ASSERT_TRUE(is >> mIsHexenHen);
    OD_ASSERT_TRUE(is >> mSpellInvisible);
    importMoodFromPacket(is);
    importActivityFromPacket(is);
    importProgressFromPacket(is);
    OD_ASSERT_TRUE(is >> mMana);
    // The client only takes over the appearance the server has chosen, it never rolls one itself
    std::string appearanceToken;
    OD_ASSERT_TRUE(is >> appearanceToken);
    mAppearance = CreatureAppearance();
    if(!appearanceToken.empty() && !CreatureAppearanceLogic::fromToken(appearanceToken, mAppearance))
    {
        OD_LOG_ERR("Invalid appearance token=" + appearanceToken);
    }
    importSkillBuildFromPacket(is);
    OD_ASSERT_TRUE(is >> mGoldCarried);
    OD_ASSERT_TRUE(importItemsFromPacket(is));
    OD_ASSERT_TRUE(is >> mInfirmaryMood);
    OD_ASSERT_TRUE(is >> mUrge);
    OD_ASSERT_TRUE(is >> mCreatureDirt);
    importThirstStateFromPacket(is);
    importSpaStateFromPacket(is);
    importMoodEffectsFromPacket(is);
    OD_ASSERT_TRUE(is >> mCorpseTurns >> mDecayTurns);
    OD_ASSERT_TRUE(is >> mGhostBackpack >> mGhostBeamTarget >> mGhostBoxMode >> mGhostThrowTarget >> mGhostThrowTurns);
    mGhostThrowClientTurns=mGhostThrowTurns;
    OD_ASSERT_TRUE(is >> mGoldStolen);
    OD_ASSERT_TRUE(is >> mDragWorkerName);
    clampGoldStolen();

    setupDefinition(*getGameMap(), *ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker());
}

void Creature::setPosition(const Ogre::Vector3& v, GameMap *gameMap )
{
    // The tile the creature leaves, to know whether it enters a new one (null while it is not on the map)
    Tile* leftTile = (getIsOnServerMap() && getIsOnMap()) ? getPositionTile() : nullptr;

    MovableGameEntity::setPosition(v);
    if(mCarriedEntity != nullptr)
        mCarriedEntity->notifyCarryMove(v);

    // A creature that enters a new tile leaves dirt on it
    if(leftTile != nullptr)
    {
        Tile* enteredTile = getPositionTile();
        if((enteredTile != nullptr) && (enteredTile != leftTile))
            dirtyEnteredTile(enteredTile);
    }

    if(!getIsOnServerMap()){

    
        InputManager& inputManager = InputManager::getSingleton();

        // getPositionTile() returns null whenever the creature sits outside the map,
        // which happens while it is held in the keeper hand or carried around.
        Tile* positionTile = getPositionTile();

        if(positionTile != nullptr &&
           positionTile->getX() == inputManager.mXPos &&
           positionTile->getY() == inputManager.mYPos)
        {

            Creature* closestCreature = positionTile->getClosestCreature(inputManager.mCreatureTypeForOutliner );
            if(closestCreature != nullptr)
            {
                if(closestCreature != inputManager.mHighlightedCreature)
                {
                    if(inputManager.mHighlightedCreature != nullptr)
                    {
                        inputManager.mHighlightedCreature->normalizeAmbient();
                    }
                    inputManager.mHighlightedCreature = closestCreature;
                    closestCreature->maxAmbient();

                    // The creature notices the hand that comes over it
                    if(CreatureReactions::getSingletonPtr() != nullptr)
                        CreatureReactions::getSingleton().noteHandHover(closestCreature);
                }
            }
        }
        else if(inputManager.mHighlightedCreature == this)
        {
            inputManager.mHighlightedCreature->normalizeAmbient();
            inputManager.mHighlightedCreature = nullptr;        

        }
    }
}

void Creature::setHP(double nHP)
{
    if (nHP > mMaxHP)
        mHp = mMaxHP;
    else
        mHp = nHP;

    computeCreatureOverlayHealthValue();
}

//! \brief Heals the hit points, times the heal factor of the running role skill effects (HEAL_REDUCTION).
void Creature::heal(double hp)
{
    mHp = std::min(mHp + hp * getSkillHealReceivedFactor(), mMaxHP);

    computeCreatureOverlayHealthValue();
}

double Creature::getLevelScale() const
{
    const double levelSteps = static_cast<double>(std::max(1u, std::min(MAX_LEVEL, getLevel())) - 1u);
    return 1.0 + ConfigManager::getSingleton().getCreatureLevelGrowthMax() * levelSteps / static_cast<double>(MAX_LEVEL - 1u);
}

bool Creature::isAlive() const
{
    if(!getIsOnServerMap())
        return mOverlayHealthValue < (NB_OVERLAY_HEALTH_VALUES - 1);

    return mHp > 0.0;
}

//! \brief Advances movement and creature visuals; animated contact runs in the late render pass.
void Creature::update(Ogre::Real timeSinceLastFrame)
{
    Tile* previousPositionTile = getPositionTile();
    // Update movements, direction, ...
    MovableGameEntity::update(timeSinceLastFrame);

    // A client moves a jumping creature along the arc the server told (the server steps it once per turn)
    if(!getIsOnServerMap() && (mJumpTurnsLeft > 0))
    {
        // The server ended the jump (a fight, the hand, a removed room): the clip is not the jump clip any more, so the
        // arc stops and the creature stands on the floor again
        if(getAnimationStateName() != EntityAnimation::jump_anim)
        {
            mJumpTurnsLeft = 0;
            setPosition(Ogre::Vector3(getPosition().x, getPosition().y, mJumpTo.z));
        }
        else
        {
            mJumpElapsed = std::min(static_cast<Ogre::Real>(mJumpTurns), mJumpElapsed +
                static_cast<Ogre::Real>(ODApplication::turnsPerSecond * timeSinceLastFrame * getGameMap()->getGameSpeedFactor()));
            setPosition(jumpPosition(mJumpFrom, mJumpTo, mJumpElapsed / static_cast<Ogre::Real>(mJumpTurns)));
            showJumpClipPhase();
            if(mJumpElapsed >= static_cast<Ogre::Real>(mJumpTurns))
                mJumpTurnsLeft = 0;
        }
    }

    // A bather steps over the rim of a spa pool instead of walking through it (decision 902(3))
    if(!getIsOnServerMap())
        updateSpaStepLift();

    // A sleeping creature snores with the own loop of its class
    if(!getIsOnServerMap())
        updateSleepSound();

    // The bow string follows the pulling hand of an archer with the key BowDraw, and its arrow lies on it
    if(!getIsOnServerMap())
        BowStringVisuals::update(*this, static_cast<double>(timeSinceLastFrame) * getGameMap()->getGameSpeedFactor());

    // Animated drag contact is applied by the renderer after all creatures have moved.

    // Update the visual debugging entities
    //if we are standing in a different tile than we were last turn
    if (mHasVisualDebuggingEntities &&
        getIsOnServerMap() &&
        (getPositionTile() != previousPositionTile))
    {
        computeVisualDebugEntities();
    }

    if(getOverlayStatus() != nullptr)
    {
        getOverlayStatus()->update(timeSinceLastFrame);
    }
}

void Creature::computeVisibleTiles()
{
    // dead Creatures do not give vision
    if (getHP() <= 0.0)
        return;

    // KO Creatures do not give vision
    if (isKo())
        return;

    // creatures in jail do not give vision
    if (mSeatPrison != nullptr)
        return;

    if (!getIsOnMap())
        return;

    // Look at the surrounding area
    updateTilesInSight();
    for(Tile* tile : mVisibleTiles)
    {
        getSeat()->notifyOwnCreatureVision(tile);
        tile->notifyVision(getSeat());
    }
}

//! \brief Sets the level, spends the skill points the level pays and rebuilds the stats. The current hit points and the
//! current mana keep their share of the maximum when the maximum grows.
void Creature::setLevel(unsigned int level)
{
    // The size of the mana pool before the new level, to keep the mana share
    const double previousMaxMana = getMaxMana();

    // Reset XP once the level has been acquired.
    mLevel = std::max(1u, std::min(MAX_LEVEL, level));
    mExp = 0.0;

    // The new level may pay skill points; their passives are part of the stats built below
    updateSkillPoints();

    const double previousMaxHP = mMaxHP;
    buildStats();
    if(mHp > 0.0 && previousMaxHP > 0.0)
        mHp = std::min(mMaxHP, mHp * mMaxHP / previousMaxHP);

    // The pool grows with the level; the mana keeps its share of the pool like the hit points (a pool of 0 before
    // the level-up keeps the mana as it is, then capped at the new size)
    if(previousMaxMana > 0.0)
        setCurrentMana(mMana * getMaxMana() / previousMaxMana);
    else
        setCurrentMana(mMana);

    mNeedFireRefresh = true;
}

//! \brief Drops carried gold and death items; combat knockout item loss is handled by takeDamage.
void Creature::dropCarriedEquipment()
{
    if(!isAlive())
        dropItems(true);
    fireCreatureSound(CreatureSound::Die);
    clearActionQueue();
    clearDestinations(EntityAnimation::die_anim, false, false);
    // Keep the visible skeleton at the server position used for its eventual bone pile.
    if(getIsOnServerMap() && getDefinition()->hasDeathVanishPile())
    {
        for(Seat* seat : mSeatsWithVisionNotified)
        {
            if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
                continue;
            ServerNotification* notification = new ServerNotification(
                ServerNotificationType::entityTeleported, seat->getPlayer());
            notification->mPacket << getName() << getPosition();
            ODServer::getSingleton().queueServerNotification(notification);
        }
    }
    setAnimationState(EntityAnimation::die_anim, false, Ogre::Vector3::ZERO, false);

    // We drop what we are carrying
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
    {
        OD_LOG_ERR("name=" + getName() + ", position=" + Helper::toString(getPosition()));
        return;
    }

    if(mGoldCarried > 0)
    {
        TreasuryObject* obj = new TreasuryObject(getGameMap(), mGoldCarried);
        obj->addToGameMap();
        Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(myTile->getX()),
                                    static_cast<Ogre::Real>(myTile->getY()), 0.0f);
        obj->createMesh();
        obj->setPosition(spawnPosition);
        mGoldCarried = 0;
        mGoldStolen = 0;
    }

    if(mSkillTypeDropDeath != SkillType::nullSkillType)
    {
        GiftBoxSkill* skillEntity = new GiftBoxSkill(getGameMap(),
            "DroppedBy" + getName(), mSkillTypeDropDeath);
        skillEntity->addToGameMap();
        Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(myTile->getX()),
                                    static_cast<Ogre::Real>(myTile->getY()), 0.0f);
        skillEntity->createMesh();
        skillEntity->setPosition(spawnPosition);
        mSkillTypeDropDeath = SkillType::nullSkillType;
    }

    // TODO: drop weapon when available
}

//! \brief Advances creature upkeep and records an expired lethal knockout as an actual script death.
//! Spaces authoritative standing bodies and interrupts activities for urgent needs. Runs the plague of a sick
//! creature and sends it to a free infirmary cot. A member of a combat group follows its group, a fleeing raid leader
//! runs to the gate. A heal or strengthening cast in a fight gives the experience of an attack (CR7), and the rank
//! properties of the skill tree that act every turn (REGEN, DASH, CHASE, Hold) run here. The body of an undead creature
//! that vanishes plays the sound Combat/DeathVanish.
void Creature::doUpkeep()
{
    upkeepGhostHunt();
    const double oldMaximumHealth = mMaxHP;
    buildStats();
    if(oldMaximumHealth != mMaxHP)
    {
        mHp = std::min(mHp, mMaxHP);
        mNeedFireRefresh = true;
    }
    if(isAlive() && !isActionInList(CreatureActionType::fight))
    {
        const double healing = getItemEffect("Mending") / 100.0 * mMaxHP / (ConfigManager::getSingleton().getItemSetting("ItemEffects", "MendingSeconds") * ODApplication::turnsPerSecond);
        if(healing > 0.0)
            heal(healing);
    }
    // No manifest was available when the creature spawned: assign the appearance as soon as it is
    // (or the stored one was never checked against a catalog): the appearance is derived or checked as soon as one is
    if(getIsOnServerMap())
    {
        // New catalog folders are looked for once per retry period for all creatures together, never per creature
        static int64_t lastCatalogRefresh = -1;
        int64_t turn = getGameMap()->getTurnNumber();
        if((lastCatalogRefresh < 0) || (turn < lastCatalogRefresh) || (turn - lastCatalogRefresh >= APPEARANCE_RETRY_TURNS))
        {
            lastCatalogRefresh = turn;
            getAppearanceRegistry().invalidateCatalogs();
        }

        if(CreatureAppearanceLogic::needsAppearanceCheck(mAppearance.isEmpty(), mAppearanceValidated,
            mAppearanceNoCatalog, mAppearanceNoCatalogGeneration, getAppearanceRegistry().getCatalogGeneration()))
        {
            retryAppearance();
        }
    }

    // A creature that cannot be controlled anymore is given back to the AI
    if(isPossessed() && (!isAlive() || isKo() || !getIsOnMap()))
        endPossession();

    // Decision 658: no creature stands on a wall tile, whatever put it there (path, drop, push, a wall built under it)
    if(keepOffWalls())
        return;

    // If the creature is in jail, we check if it is still standing on it (if not picked up). If
    // not, it is free
    if((mSeatPrison != nullptr) &&
       getIsOnMap())
    {
        Tile* myTile = getPositionTile();
        if(myTile == nullptr)
        {
            OD_LOG_ERR("name=" + getName() + ", position=" + Helper::toString(getPosition()));
            return;
        }

        // We check if the creature is in containment
        Room* roomPrison = myTile->getCoveringRoom();
        if((roomPrison == nullptr) ||
           (!roomPrison->isInContainment(*this)))
        {
            // it is not standing on a jail. It is free
            mSeatPrison = nullptr;
            mNeedFireRefresh = true;
            resetPrisonMood();
            resetTortureMood();
        }
    }

    // A creature that left prison and torture chamber for good (setInJail(nullptr) of the room already forgot the
    // prison seat) forgets how long it was broken; one picked up or standing in a prison or torture chamber keeps it
    if((mSeatPrison == nullptr) && getIsOnMap() &&
       ((mPrisonBrokenTurns != 0) || (mTortureBrokenTurns != 0)))
    {
        Tile* releaseTile = getPositionTile();
        Room* releaseRoom = (releaseTile == nullptr) ? nullptr : releaseTile->getCoveringRoom();
        if((releaseRoom == nullptr) ||
           ((releaseRoom->getType() != RoomType::prison) && (releaseRoom->getType() != RoomType::torture)))
        {
            resetPrisonMood();
            resetTortureMood();
        }
    }

    // The creature may be killed while temporary KO
    if((mKoTurnCounter != 0) && !isAlive())
        mKoTurnCounter = 0;

    // If the creature is KO to death or dead, we remove its particle effects
    if(!mEntityParticleEffects.empty() &&
       ((mKoTurnCounter < 0) || !isAlive()))
    {
        for(EntityParticleEffect* effect : mEntityParticleEffects)
        {
            // The strength, speed and defense factors of the effect leave the modifiers of the creature
            if(effect->getEntityParticleEffectType() == EntityParticleEffectType::creature)
            {
                CreatureEffect* creatureEffect = static_cast<CreatureParticleEffect*>(effect)->mEffect;
                if(isStackingEffect(*creatureEffect))
                    creatureEffect->releaseEffect(*this);
            }

            delete effect;
        }
        mEntityParticleEffects.clear();
    }

    // We apply creature effects if any
    for(std::vector<EntityParticleEffect*>::iterator it =  mEntityParticleEffects.begin(); it != mEntityParticleEffects.end();)
    {
        EntityParticleEffect* entityEffect = *it;
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
        {
            if(entityEffect->mNbTurnsEffect < 0)
            {
                ++it;
                continue;
            }

            if(entityEffect->mNbTurnsEffect > 0)
            {
                --entityEffect->mNbTurnsEffect;
                ++it;
                continue;
            }

            delete entityEffect;
            it = mEntityParticleEffects.erase(it);
            continue;
        }

        CreatureParticleEffect* effect = static_cast<CreatureParticleEffect*>(*it);
        if(effect->mEffect->upkeepEffect(*this))
        {
            ++it;
            continue;
        }

        // The effect ended: only its own factor leaves the strength, speed and defense modifiers
        if(isStackingEffect(*effect->mEffect))
            effect->mEffect->releaseEffect(*this);
        delete effect;
        it = mEntityParticleEffects.erase(it);
    }

    // The creature resents being held in the hand for long periods. The resentment fades once dropped
    if(mIsInHand)
        ++mNbTurnsInHand;
    else if(mNbTurnsInHand > 0)
        --mNbTurnsInHand;

    // Torture weighs on the mood while it lasts and fades afterwards
    if(mTorturedThisTurn)
        ++mNbTurnsTortureMood;
    else if(mNbTurnsTortureMood > 0)
        --mNbTurnsTortureMood;

    if(getIsOnServerMap())
        upkeepCreatureDirt();

    mTorturedThisTurn = false;

    if(mInfirmaryMoodTurns > 0.0)
    {
        mInfirmaryMoodTurns -= 1.0;
        if(mInfirmaryMoodTurns <= 0.0)
            mInfirmaryMood = 0.0;
    }

    // Off-map living creatures stay idle; delivered bodies still advance their own corpse phases.
    if(!getIsOnMap() && isAlive())
        return;

    // The plague of a sick creature: damage, infection of the creatures around it and its look (also for a prisoner, a
    // hero or a knocked out creature)
    upkeepPlague();

    // The champion costs mana and leaves when the owner cannot pay it
    if(isAlive() && getDefinition()->isChampion() && handleChampionUpkeep())
        return;

    // A creature that is working is not frustrated anymore
    if(isActionInList(CreatureActionType::useRoom))
        mNbTurnsOutOfWork = 0;

    // If the creature is temporary KO, it should do nothing
    if(mKoTurnCounter > 0)
    {
        mKoTurnCounter = std::max(0.0, mKoTurnCounter - 1.0);
        if(mKoTurnCounter == 0.0)
            mKoDroppedThisFight = false;
        // The loser of an arena fight lies for ArenaKnockOutSeconds; the last CreatureGetUpSeconds (rounded up to turns)
        // of its counter, which come after the lying time, are the get-up
        if(mArenaKnockOut && (mKoTurnCounter > 0.0))
        {
            const double getUpTurns = std::ceil(ConfigManager::getSingleton().getRoomConfigDouble("CreatureGetUpSeconds")
                * ODApplication::turnsPerSecond);
            if((mKoTurnCounter <= getUpTurns) && (mKoTurnCounter + 1.0 > getUpTurns) && !getGameMap()->isInEditorMode())
                setAnimationState(EntityAnimation::getup_anim, false, Ogre::Vector3::ZERO, false);
            return;
        }

        if(mKoTurnCounter > 0)
            return;

        // The loser of an arena fight gets up with ArenaGetUpHpShare of its max HP and looks after itself in its bed
        const bool wasArenaKnockOut = mArenaKnockOut;
        if(mArenaKnockOut)
        {
            mArenaKnockOut = false;
            setHP(getMaxHp() * ConfigManager::getSingleton().getRoomConfigDouble("ArenaGetUpHpShare"));
            sleep();
        }

        // The arena loser got up before (see above)
        if(!wasArenaKnockOut && !getGameMap()->isInEditorMode())
            setAnimationState(EntityAnimation::getup_anim, false,
                Ogre::Vector3::ZERO, false);
        computeCreatureOverlayMoodValue();
        return;
    }

    // A creature a worker pulls to its bed does nothing on its own (a KO to death one and a dead one go on below,
    // nothing here holds back a death)
    if(mIsBeingDragged && (mKoTurnCounter == 0) && isAlive())
        return;

    if(mKoTurnCounter < 0)
    {

        if(getIsOnMap() && !mIsBeingDragged)
        {
            Tile* myTile = getPositionTile();
            if(myTile == nullptr)
            {
                OD_LOG_ERR("name=" + getName() + ", position=" + Helper::toString(getPosition()));
                return;
            }
            Room* myRoom = myTile->getCoveringRoom();
            // An arena without a gate (no fence tile next to its floor any more, e.g. after fence tiles were lost)
            // has nowhere to put the knocked out creature: it stays where it lies
            Tile* arenaGate = nullptr;
            if((myRoom != nullptr) && (myRoom->getType() == RoomType::arena))
                arenaGate = static_cast<RoomArena*>(myRoom)->getGateTile();
            if(arenaGate != nullptr)
            {
                Ogre::Vector3 dest = arenaGate->getPosition();
                setPosition(dest);

                for(Seat* seat : mSeatsWithVisionNotified)
                {
                    if(seat->getPlayer() == nullptr)
                        continue;
                    if(!seat->getPlayer()->getIsHuman())
                        continue;

                    ServerNotification* serverNotification = new ServerNotification(
                        ServerNotificationType::entityTeleported, seat->getPlayer());
                    serverNotification->mPacket << getName() << dest;
                    ODServer::getSingleton().queueServerNotification(serverNotification);
                }
            }  
            
        }

        
        // If the counter reaches 0, the creature is dead
        mKoTurnCounter = std::min(0.0, mKoTurnCounter + 1.0);
        if(mKoTurnCounter < 0)
            return;

        mHp = 0;
        recordScriptEvent(*this, "killed");
        computeCreatureOverlayHealthValue();
        computeCreatureOverlayMoodValue();
    }

    // Handle creature death
    if (!isAlive())
    {
        // A consumed body is removed on the next upkeep, without a decay reward.
        if(mDeathCounter == std::numeric_limits<unsigned int>::max())
        {
            removeFromGameMap();
            deleteYourself();
            return;
        }
        // The corpse dirties the tile it lies on, never the tile under a carrying worker. An undead creature leaves
        // no corpse.
        if(getIsOnServerMap() && !mIsCarried && !getDefinition()->isUndead())
            dirtyTileByCorpse();

        if(mDeathCounter == 0)
        {
            OD_LOG_INF("Creature=" + getName() + " RIP");
            dropCarriedEquipment();

            // The fight leaves blood on the tile where the creature fell (an undead creature has no blood).
            if(getIsOnServerMap() && (getPositionTile() != nullptr) && !getDefinition()->isUndead())
                DirtPileEntity::createOnTile(getGameMap(), getPositionTile(), DirtPileKind::blood, getDefinition()->getClassName());

            if(getIsOnServerMap() && (getSeat()->getPlayer() != nullptr))
                getSeat()->getPlayer()->notifyCreatureKilled(*this);
            // An undead creature leaves no ghost; some fall apart in an effect of their own (DeathVanishEffect)
            if(getIsOnServerMap() && !getDefinition()->getDeathVanishEffect().empty() && (getPositionTile() != nullptr))
                Spell::fireSpellEffect(*getPositionTile(), getDefinition()->getDeathVanishEffect(), "");
            if(getIsOnServerMap() && !getDefinition()->isWorker() && !getDefinition()->isUndead())
            {
                GhostEntity* ghost = new GhostEntity(getGameMap(), *this);
                ghost->addToGameMap();
                ghost->createMesh();
                ghost->setPosition(ghost->getPosition());
                // The keeper of the creature hears that its ghost haunts the dungeon (with the long repeat pause)
                Player* owner = getSeat()->getPlayer();
                if((owner != nullptr) && !owner->getHasLost())
                    getGameMap()->fireKeeperLine(owner, SoundRelativeKeeperStatements::CreatureGhost);
            }
            mDeathCounter = 1;
        }
        if(getDefinition()->isWorker())
        {
            if(getIsOnServerMap() && getPositionTile() != nullptr)
                Spell::fireSpellEffect(*getPositionTile(), "WorkerVanish", "");
            // Worker bodies never remain on the map, even for one extra upkeep.
            removeFromGameMap();
            deleteYourself();
            return;
        }
        if(!mIsCarried)
        {
            mCorpseTurns += 1.0;
            // The body of an undead creature vanishes after DeathVanishSeconds (a bone pile may stay behind)
            if((getDefinition()->getDeathVanishSeconds() > 0.0) &&
               (mCorpseTurns >= getDefinition()->getDeathVanishSeconds() * ODApplication::turnsPerSecond))
            {
                if(getIsOnServerMap() && getDefinition()->hasDeathVanishPile() && (getPositionTile() != nullptr))
                {
                    const Ogre::Vector3& direction = getWalkDirection();
                    const Ogre::Real angle = direction == Ogre::Vector3::ZERO ? 0.0f :
                        Ogre::Radian(std::atan2(direction.x, -direction.y)).valueDegrees();
                    DirtPileEntity::createBones(getGameMap(), getPositionTile(), getPosition(), angle, getLevelScale());
                }
                // The body falls apart with a puff
                if(getIsOnServerMap())
                    SoundEvents::fireAtCreature(*this, "Combat/DeathVanish");
                removeFromGameMap();
                deleteYourself();
                return;
            }
            ConfigManager& config = ConfigManager::getSingleton();
            if(mDecayTurns < 0.0 && mCorpseTurns >= config.getCorpseLieSeconds() * ODApplication::turnsPerSecond)
            {
                mDecayTurns = 0.0;
                mNeedFireRefresh = true;
                clearDestinations(EntityAnimation::rot_anim, false, false);
                setAnimationState(EntityAnimation::rot_anim, false, Ogre::Vector3::ZERO, false);
            }
            if(mDecayTurns >= 0.0)
            {
                mDecayTurns += 1.0;
                if(mDecayTurns >= config.getCorpseDecaySeconds() * ODApplication::turnsPerSecond)
                {
                    Tile* tile = getPositionTile();
                    Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
                    if(room != nullptr && room->getType() == RoomType::crypt)
                    {
                        static_cast<RoomCrypt*>(room)->notifyCorpseDecayed(*this);
                        return;
                    }
                    else if(tile != nullptr)
                        tile->addDirt(Tile::MAX_DIRT);
                    removeFromGameMap();
                    deleteYourself();
                }
            }
        }
        return;
    }

    // If the creature is in jail, it should not auto heal or do anything
    if(mSeatPrison != nullptr)
    {
        Tile* myTile = getPositionTile();
        if(myTile == nullptr)
        {
            OD_LOG_ERR("name=" + getName() + ", position=" + Helper::toString(getPosition()));
            return;
        }

        // If the creature is in a containment room, it should use it
        Room* roomPrison = myTile->getCoveringRoom();
        if((roomPrison != nullptr) && (decreaseJobCooldown()))
            roomPrison->useRoom(*this, true);

        // A jailed creature gets hungry and thirsty like any other, and the prison slowly breaks its mood
        // (a rogue prisoner too: the increase functions skip rogue creatures, so its needs grow here directly)
        if(getSeat()->isRogueSeat())
        {
            mHunger = std::min(100.0, mHunger + mDefinition->getHungerGrowthPerTurn());
            if(mDefinition->hasThirst())
                mThirst = std::min(THIRST_STATE_MAX, mThirst + mDefinition->getThirstGrowthPerTurn());
        }
        else
        {
            increaseHunger(mDefinition->getHungerGrowthPerTurn());
            increaseThirst(mDefinition->getThirstGrowthPerTurn());
        }
        if((roomPrison != nullptr) && (roomPrison->getType() == RoomType::prison))
        {
            addPrisonMood(ConfigManager::getSingleton().getRoomConfigDouble("PrisonMoodPerSecond")
                * SkillManager::getResearchValue(mSeatPrison, SkillType::roomPrison, 1.0, ResearchEffect::MoodLoss)
                / ODApplication::turnsPerSecond);
        }

        // The mood of a jailed creature sees its hunger, thirst and wounds, the prison and the torture chamber change its
        // stored mood directly. A captive has no leave clock: a clock that ran before the capture is reset.
        stopMoodDecision();
        ++mMoodTurnsPending;
        if(mMoodCooldownTurns > 0)
        {
            --mMoodCooldownTurns;
        }
        else
        {
            computeMood();
            computeCreatureOverlayMoodValue();
            mMoodCooldownTurns = Random::Int(0, 5);
        }

        return;
    }

    // If we are not standing somewhere on the map, do nothing.
    if (getPositionTile() == nullptr)
    {
        OD_LOG_ERR("creature=" + getName() + " not on map position=" + Helper::toString(getPosition()));
        return;
    }

    // An old save can carry more gold than the capacity allows: the excess is dropped as a pile
    dropExcessGold();

    // The ground under the creature or under its walk path may have stopped being walkable
    // (a sold or burnt bridge), and bare lava hurts a creature that cannot walk on it
    if(getIsOnServerMap())
    {
        checkWalkPathIsStillValid();
        applyLavaDamage();
    }

    // Check to see if we have earned enough experience to level up.
    checkLevelUp();


    // Heal.
    double naturalHeal = getMaxHp() / (ConfigManager::getSingleton().getNaturalFullHealSeconds() * ODApplication::turnsPerSecond);
    if(getDefinition()->isUndead())
        naturalHeal *= ConfigManager::getSingleton().getUndeadHealFactor();
    mHp += naturalHeal;
    if (mHp > getMaxHp())
        mHp = getMaxHp();

    computeCreatureOverlayHealthValue();

    // The mana pool refills a little every turn, always
    regenerateMana();

    // Rogue creatures are not affected by wakefulness/hunger
    if(!getSeat()->isRogueSeat())
    {
        // The wake% passives lower the wakefulness lost per turn
        decreaseWakefulness(mDefinition->getWakefulnessLostPerTurn() * (1.0 - getSkillPassive("wake%") / 100.0));

        increaseHunger(mDefinition->getHungerGrowthPerTurn());
        increaseUrge(mDefinition->getUrgeGrowthPerTurn());
        increaseThirst(mDefinition->getThirstGrowthPerTurn());
    }

    mVisibleEnemyObjects         = getVisibleEnemyObjects();
    mVisibleAlliedObjects        = getVisibleAlliedObjects();
    mReachableAlliedObjects      = getReachableAttackableObjects(mVisibleAlliedObjects);

    // A nemesis brawl may end, a brawl restored from a saved game may start
    if(!mBrawlOpponent.empty())
        updateBrawl();
    else if(!mBrawlResumeOpponent.empty())
        resumeBrawl();

    // The clients show the gold on the body of the carrier. They are told when it changed (cosmetic only).
    if(mGoldCarried != mGoldCarriedCosmeticNotified)
    {
        mGoldCarriedCosmeticNotified = mGoldCarried;
        fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::carriedGold), mGoldCarried,
            getGoldCapacity(), false);
    }

    // The clients show a creature without a bed lying down in the open. They are told when that changes and, for a
    // creature without a bed, now and then again (cosmetic only).
    if(!mDefinition->isWorker())
    {
        int32_t hasBed = (mHomeTile != nullptr) ? 1 : 0;
        if((hasBed != mBedNotified) ||
           ((hasBed == 0) && ((getGameMap()->getTurnNumber() % BED_STATUS_REPEAT_TURNS) == 0)))
        {
            mBedNotified = hasBed;
            fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::bedStatus), hasBed, 0, true);
        }
    }

    // Check if we should compute mood
    ++mMoodTurnsPending;
    if(mMoodCooldownTurns > 0)
    {
        --mMoodCooldownTurns;
    }
    // Rogue creatures do not have mood
    else if(!getSeat()->isRogueSeat())
    {
        computeMood();
        computeCreatureOverlayMoodValue();
        mMoodCooldownTurns = Random::Int(0, 5);
    }

    // The leave clock, the draw after one pay day at the bottom of the mood and the rampage
    upkeepMoodDecision();

    // The end of a fight drops the aggro list to 0
    upkeepAggro();

    ++mNbTurnsWithoutBattle;
    // The turn the counter goes from 0 to 1 is the end of a fight: the creature gets a little dirty
    // unless it was already dirtied by being knocked out in this fight. A creature that never fought (the counter
    // starts at 0 on spawn and load) gets nothing.
    if(mNbTurnsWithoutBattle == 1)
    {
        if(mFoughtSinceFightEnd && !mDirtKoThisFight)
        {
            increaseCreatureDirt(ConfigManager::getSingleton().getDirtConfigDouble("CreatureDirtPerFightWon"));
            // The creature won the battle
            applyBattleWonMood();
        }
        mDirtKoThisFight = false;
        mFoughtSinceFightEnd = false;
    }

    // The drunkenness falls and the hangover runs out
    upkeepTavernState();

    // The relaxation runs out
    upkeepSpaState();

    // The locks of casino, temple and arena run out
    upkeepRoomLocks();

    // The skill tree: reset window, reset and the active skills of changed ranks
    upkeepSkillTree();

    decidePotion();

    // A frozen creature can neither move nor fight
    if(isFrozen())
    {
        if(!mActions.empty())
        {
            clearActionQueue();
            clearDestinations(EntityAnimation::idle_anim, true, true);
        }
        else if(isMoving())
        {
            clearDestinations(EntityAnimation::idle_anim, true, true);
        }
        return;
    }

    // A chicken cannot fight, use skills or work. It only wanders around
    if(isHexenHen())
    {
        handleHexenHenUpkeep();
        return;
    }

    // The recovery display follows the skill timers in both AI and possessed control.
    if(mAttackRecoveryTurns > 0.0)
    {
        mAttackRecoveryTurns = std::max(0.0, mAttackRecoveryTurns - 1.0);
        mNeedFireRefresh = true;
    }

    // If a player controls the creature, its other actions are paused. Only the possessed
    // action runs and the movement comes from the player input
    if(isPossessed())
    {
        // No skill fires by itself while possessed: the support skills below and the fights are skipped, every
        // skill is used by its key (possessedUseSkill) and the attack by the left mouse button (possessedAttack)
        if(mActions.empty() || (mActions.back()->getType() != CreatureActionType::possessed))
            pushAction(Utils::make_unique<CreatureActionPossessed>(*this));

        // The creature skills keep recovering while the player controls the creature
        for(CreatureSkillData& skillData : mSkillData)
        {
            // The timers keep their fractions: they count down while positive and are not clamped to 0,
            // so the negative remainder carries over to the next use
            if(skillData.mWarmup > 0.0)
                skillData.mWarmup -= 1.0;

            if(skillData.mCooldown > 0.0)
                skillData.mCooldown -= 1.0;
        }

        // The skill bar of the player follows the recovery every turn
        sendPossessionSkillBar();

        std::function<bool()> possessedFunc = mActions.back()->action();
        possessedFunc();
        return;
    }

    bool isWarmUp = false;
    // We use creature skills if we can
    for(CreatureSkillData& skillData : mSkillData)
    {
        if(skillData.mWarmup > 0.0)
        {
            skillData.mWarmup -= 1.0;
            isWarmUp = true;
        }

        // The cooldown counts down while positive (no clamp to 0); the skill is usable when it is <= 0
        if(skillData.mCooldown > 0.0)
            skillData.mCooldown -= 1.0;

        if(skillData.mCooldown > 0.0)
            continue;

        if(!skillData.mSkill->canBeUsedBy(this))
            continue;

        // A creature silenced by the endless monologue of a boss uses no spell, heal or special skill
        if(isSilenced())
            continue;

        // A skill that costs more mana than the creature has is not used, like a skill on cooldown
        if(!hasManaFor(*skillData.mSkill))
            continue;

        // A skill may waive its mana (FREE_ON_LOW) or shorten its cooldown (COOLDOWN_PER_HIT) while it is used
        mSkillManaWaived = false;
        mSkillCooldownCut = 0.0;
        if(!skillData.mSkill->tryUseSupport(*getGameMap(), this))
        {
            mSkillManaWaived = false;
            continue;
        }

        // The mana is paid when the skill starts
        payManaFor(*skillData.mSkill);
        // A support skill is an action of the creature: its aggro goes on the lists of the enemies in the fight
        addSupportActionAggro();

        // The new cooldown and warmup are added, so the remainder of the last turn carries over
        skillData.mCooldown += skillData.mSkill->getCooldownNbTurns();
        skillData.mWarmup += skillData.mSkill->getWarmupNbTurns();
        // The rank properties FASTER_CAST, COOLDOWN_PER_HIT and DOUBLE_CAST_ONCE shorten the new timers
        applySkillTimerProperties(skillData, skillData.mSkill->getCooldownNbTurns(), true);
        // CR7: a heal or a strengthening cast in a fight gives the experience of an attack of the creature
        if(isHealOrStrengthenSkill(*skillData.mSkill) && isActionInList(CreatureActionType::fight))
            receiveExp(getSkillCastExperience());
        // Successful self-casts use the same recovery display as attacks.
        mAttackRecoveryDuration = std::max(static_cast<double>(skillData.mWarmup), skillData.mCooldown);
        mAttackRecoveryTurns = mAttackRecoveryDuration;
        ++mAttackRecoverySerial;
        mNeedFireRefresh = true;

        if(skillData.mWarmup > 0.0)
            isWarmUp = true;
    }

    // Rank properties of the passive skills that act every turn of a fight: REGEN heals the share of the maximum
    // hit points (percent), DASH and CHASE give speed bursts. A held creature (Hold) stops walking. REGEN is a self
    // heal of the creature: it can be critical and generates heal aggro like every other self heal (CR1, A4)
    if(hasSkillProperty("REGEN") && isActionInList(CreatureActionType::fight) && isHurt())
        healFromCreature(this, getMaxHp() * getSkillPropertyValue("REGEN", 0, 0.0) / 100.0, true);
    upkeepSkillMovement();
    if(isRooted() && isMoving())
        clearDestinations(EntityAnimation::idle_anim, true, true);

    // If a warmup is active, we do nothing
    if(isWarmUp)
        return;

    decidePrioritaryAction();
    handleHeartDefence();
    handleCombatGroup();
    handleRaidEscape();
    handleUrge();

    // Keep combat in its current attack tile; free waiting creatures may use adjacent floor space.
    const CreatureActionType standingAction = mActions.empty() ? CreatureActionType::nb : mActions.back()->getType();
    Room* standingRoom = getPositionTile()->getCoveringRoom();
    const bool freeRoomStand = CreatureAction::isRoomWorkAction(standingAction) && standingRoom != nullptr &&
        (standingRoom->getType() == RoomType::temple || standingRoom->getType() == RoomType::guardRoom ||
         standingRoom->getType() == RoomType::arena || standingRoom->getType() == RoomType::hatchery);
    // Prayer spots, guard posts and watch banners remain bound to their assigned tile.
    const bool adjacentStand = mActions.empty() || (freeRoomStand &&
        (standingRoom->getType() == RoomType::arena || standingRoom->getType() == RoomType::hatchery));
    if(!isMoving() && (mActions.empty() || standingAction == CreatureActionType::fight ||
        standingAction == CreatureActionType::fightFriendly || standingAction == CreatureActionType::watchBanner || freeRoomStand))
    {
        const Ogre::Vector2 position(getPosition().x, getPosition().y);
        std::vector<Ogre::Vector2> path{position};
        if(RoomObjectNavigation::separate(*this, path, adjacentStand, freeRoomStand ? standingRoom : nullptr) && path.back() != position)
        {
            setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, false, true);
            pushAction(Utils::make_unique<CreatureActionWalkToTile>(*this));
            return;
        }
    }

    mActionTry.clear();

    // Urgent needs interrupt other activities, including travel, unless a need is already being served.
    bool servingNeed = isActionInList(CreatureActionType::searchFood) ||
        isActionInList(CreatureActionType::searchDrink) || isActionInList(CreatureActionType::eatChicken);
    for(const std::unique_ptr<CreatureAction>& action : mActions)
    {
        if(!CreatureAction::isRoomWorkAction(action->getType()))
            continue;
        const Room* room = static_cast<const CreatureActionUseRoom*>(action.get())->getRoom();
        if(room != nullptr && ((room->getType() == RoomType::hatchery && isHungry()) ||
           (room->getType() == RoomType::tavern &&
            mThirst >= ConfigManager::getSingleton().getTavernConfigDouble("ThirstSeek"))))
            servingNeed = true;
    }
    // A sick creature on its way to the infirmary is not stopped by its needs
    if(!mActions.empty() && !isActionInList(CreatureActionType::searchToilet) &&
       !isActionInList(CreatureActionType::useToilet) && !isActionInList(CreatureActionType::searchInfirmary) &&
       needInterrupt(servingNeed))
    {
        bool foodAvailable = false;
        bool drinkAvailable = false;
        if(!servingNeed && isHungry() && !hasActionBeenTried(CreatureActionType::searchFood))
        {
            for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::hatchery, getSeat()))
                foodAvailable |= room->numCoveredTiles() > 0;
        }
        if(!servingNeed && mDefinition->hasThirst() &&
           mThirst >= ConfigManager::getSingleton().getTavernConfigDouble("ThirstSeek") &&
           !hasActionBeenTried(CreatureActionType::searchDrink))
        {
            for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::tavern, getSeat()))
                drinkAvailable |= room->numCoveredTiles() > 0;
        }
        stopWalking();
        clearActionQueue();
        if(foodAvailable)
            pushAction(Utils::make_unique<CreatureActionSearchFood>(*this, false));
        else if(drinkAvailable)
            pushAction(Utils::make_unique<CreatureActionSearchDrink>(*this, false));
        else
            pushAction(Utils::make_unique<CreatureActionSearchToilet>(*this));
    }

    // A sick creature walks to an infirmary with a free cot when it is not fighting
    handlePlagueWalk();

    // The loopback variable allows creatures to begin processing a new
    // action immediately after some other action happens.
    bool loopBack = false;
    unsigned int loops = 0;

    do
    {
        ++loops;
        loopBack = false;

        if (mActions.empty())
        {
            loopBack = handleIdleAction();
            OD_LOG_DBG("creature=" + getName() + " action queue empty, defaulting to idle, result=" + (loopBack?"1":"0"));
        }
        else
        {
            CreatureAction* act = mActions.back().get();
            // We save the action type here because the action may be removed after calling
            // the action function
            CreatureActionType actType = act->getType();
            std::function<bool()> func = act->action();
            loopBack = func();
            OD_LOG_DBG("creature=" + getName() + " trying action=" + CreatureAction::toString(actType) + ", result=" + std::string(loopBack?"1":"0"));
        }
    } while (loopBack && loops < 20);

    refreshGhostHuntVisuals();
    if(!mActions.empty())
        mActions.back().get()->increaseNbTurnActive();

    for(std::unique_ptr<CreatureAction>& creatureAction : mActions)
        creatureAction.get()->increaseNbTurn();

    if(loops >= 20)
    {
        OD_LOG_INF("> 20 loops in Creature::doUpkeep name:" + getName() +
                " seat id: " + Helper::toString(getSeat()->getId()) + ". Breaking out..");
    }
}

//! \brief Runs the behaviours (fight, flight, ...) of the creature. A raid leader who flees to the Moreya gate, and a
//! member that follows him, runs there and starts neither a fight nor another flight; so does a creature that runs to a
//! guard room to raise the alarm (combat system G7a). A member of a gathered combat group skips the individual flight
//! rules (G10).
void Creature::decidePrioritaryAction()
{
    if(getIsOnServerMap() && getGameMap()->getRaid().isEscaping(getName()))
        return;
    if(getIsOnServerMap() && getGameMap()->getCombatGroups().isAlarmRunner(getName()))
        return;

    const bool patient = isActionInList(CreatureActionType::infirmaryRest);
    const bool tooWeakToRise = getHP() * 100.0 < getMaxHp() * ConfigManager::getSingleton().getRoomConfigDouble("DormitoryWoundedCarryHpPercent");
    if((patient || isActionInList(CreatureActionType::sleep)) && tooWeakToRise)
        return;
    if(patient && getVisibleEnemyObjects().empty())
        return;
    const bool mayFlee = mayFleeOnItsOwn();
    for(const CreatureBehaviour* behaviour : getDefinition()->getCreatureBehaviours())
    {
        // G10: inside a combat group only the group retreat and the flight with the raid leader apply
        if(!mayFlee && (behaviour->getName() == CreatureBehaviourFleeWhenWeak::mNameCreatureBehaviourFleeWhenWeak ||
            behaviour->getName() == CreatureBehaviourFleeWhenOutmatched::mNameCreatureBehaviourFleeWhenOutmatched))
            continue;
        // A patient may answer visible enemies using its configured combat policy, but cannot leave treatment for a job.
        if(patient && behaviour->getName() != CreatureBehaviourAttackEnemy::mNameCreatureBehaviourAttackEnemy &&
            behaviour->getName() != CreatureBehaviourFleeWhenWeak::mNameCreatureBehaviourFleeWhenWeak &&
            behaviour->getName() != CreatureBehaviourFleeWhenOutmatched::mNameCreatureBehaviourFleeWhenOutmatched)
            continue;
        if(!behaviour->processBehaviour(*this))
            return;
    }
}

//! \brief Sends the creature to the heart defence while it is on; a patient and a sick creature on its way to the
//! infirmary stay where they are.
void Creature::handleHeartDefence()
{
    // A patient and a sick creature on its way to a cot of the infirmary stay there
    if(isActionInList(CreatureActionType::infirmaryRest) || isActionInList(CreatureActionType::searchInfirmary) ||
        (isActionInList(CreatureActionType::sleep) && getHP() * 100.0 < getMaxHp() *
            ConfigManager::getSingleton().getRoomConfigDouble("DormitoryWoundedCarryHpPercent")))
        return;
    if(!getDefinition()->isHeartDefenceRunner())
        return;

    Seat* seat = getSeat();
    if(seat == nullptr || !seat->getHeartDefenceActive())
        return;

    if(isActionInList(CreatureActionType::goDefendHeart))
        return;

    // Existing combat and retreat decisions take priority over gathering at the defence point.
    if(isActionInList(CreatureActionType::fight) || isActionInList(CreatureActionType::flee))
        return;

    // The heart defence is on: drop the current job and run to the defence point
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionGoDefendHeart>(*this));
}

//! \brief Serves idle needs before choosing equipment, trade and other actions. The raid order of a raid member comes
//! before the orders of the level script.
bool Creature::handleIdleAction()
{
    setAnimationState(EntityAnimation::idle_anim);
    // Now and then a creature with nothing to do makes the idle sound of its class (the gap of Idle keeps it rare)
    if(Random::Double(0.0, 1.0) < IDLE_VOICE_CHANCE)
        fireCreatureVoice(CreatureVoice::Idle);

    if (mDefinition->isWorker())
    {
        const std::array<CreatureActionType, 6> actions{{
            CreatureActionType::searchTileToDig, CreatureActionType::searchGroundTileToClaim,
            CreatureActionType::searchWallTileToClaim, CreatureActionType::searchEntityToCarry,
            CreatureActionType::searchDirtToClean, CreatureActionType::reloadTrap}};
        std::array<bool, 6> available;
        for(uint32_t job = 0; job < actions.size(); ++job)
            available[job] = !hasActionBeenTried(actions[job]);

        for(uint32_t attempts = 0; attempts < actions.size(); ++attempts)
        {
            WorkerJob job = getWorkerJob();
            if(!isWorkerJobFixed())
            {
                job = WorkerAllocation::chooseForIdle(*getSeat(), *this, available);
                setWorkerJob(job, false);
            }
            // Gold dug before this idle choice is left on the tile when the worker leaves digging.
            if(job != WorkerJob::dig && getGoldCarried() > 0 && getPositionTile() != nullptr)
            {
                Tile* tile = getPositionTile();
                TreasuryObject* gold = new TreasuryObject(getGameMap(), getGoldCarried());
                resetGoldCarried();
                gold->addToGameMap();
                gold->createMesh();
                gold->setPosition(Ogre::Vector3(static_cast<Ogre::Real>(tile->getX()),
                    static_cast<Ogre::Real>(tile->getY()), 0.0f));
            }
            const uint32_t index = static_cast<uint32_t>(job);
            if(index >= actions.size() || !available[index] || getSeat()->getWorkerJobTargets()[index] == 0)
                break;
            switch(job)
            {
                case WorkerJob::dig:
                    pushAction(Utils::make_unique<CreatureActionSearchTileToDig>(*this, false));
                    return true;
                case WorkerJob::claimGround:
                    pushAction(Utils::make_unique<CreatureActionSearchGroundTileToClaim>(*this, false));
                    return true;
                case WorkerJob::claimWall:
                    pushAction(Utils::make_unique<CreatureActionSearchWallTileToClaim>(*this, false));
                    return true;
                case WorkerJob::carry:
                    pushAction(Utils::make_unique<CreatureActionSearchEntityToCarry>(*this, false));
                    return true;
                case WorkerJob::clean:
                    pushAction(Utils::make_unique<CreatureActionSearchDirtToClean>(*this));
                    return true;
                case WorkerJob::reload:
                    if(CreatureActionReloadTrap::tryStart(*this))
                        return true;
                    available[index] = false;
                    break;
                case WorkerJob::none:
                    break;
            }
            if(isWorkerJobFixed())
                break;
        }
    }
    // A raid member follows the raid: its leader leads it to the attacked dungeon, a fleeing leader runs to the gate
    if(getGameMap()->getRaid().doCreatureOrder(*this))
        return false;

    // A standing order of the level script (go to a point, attack a dungeon, wait, ...) comes first
    if(LevelScriptRunner::doCreatureOrder(*this))
        return false;

    // The champion has no needs. It charges at the enemies and waits when there is none
    if(mDefinition->isChampion())
    {
        handleChampionIdle();
        return false;
    }

    // A boss has no needs and does no work: it stays in its boss room and fights what comes
    if(mDefinition->isBoss())
    {
        handleBossIdle();
        return false;
    }

    // We check if we are looking for our fee
    if(!mDefinition->isWorker() &&
       !hasActionBeenTried(CreatureActionType::getFee) &&
       (mGoldFee > 0))
    {
        pushAction(Utils::make_unique<CreatureActionGetFee>(*this));
        return true;
    }

    // If we are hungry, we go to eat
    if (!mDefinition->isWorker() &&
        !hasActionBeenTried(CreatureActionType::searchFood) &&
        (isHungry()))
    {
        pushAction(Utils::make_unique<CreatureActionSearchFood>(*this, false));
        return true;
    }

    // If we are thirsty, we go to a tavern. Without a tavern nothing happens here: the thirst keeps rising and
    // its mood malus acts
    if (!mDefinition->isWorker() &&
        mDefinition->hasThirst() &&
        !hasActionBeenTried(CreatureActionType::searchDrink) &&
        (mThirst >= ConfigManager::getSingleton().getTavernConfigDouble("ThirstSeek")))
    {
        pushAction(Utils::make_unique<CreatureActionSearchDrink>(*this, false));
        return true;
    }

    // If we have to relieve ourselves, we go to a toilet. Without a toilet room nothing happens here: the
    // creature goes on until the urge is too strong
    if (!mDefinition->isWorker() &&
        !hasActionBeenTried(CreatureActionType::searchToilet) &&
        (mUrge >= ConfigManager::getSingleton().getDirtConfigDouble("UrgeSeek")))
    {
        pushAction(Utils::make_unique<CreatureActionSearchToilet>(*this));
        return true;
    }

    // A rampaging creature walks through the rooms of its keeper and hits them. It does not sleep, work or look for
    // pleasure; when there is nothing to destroy it wanders around
    if(!mDefinition->isWorker() && isRampaging() && !hasActionBeenTried(CreatureActionType::rampage))
    {
        pushAction(Utils::make_unique<CreatureActionRampage>(*this));
        return true;
    }

    // Check to see if we have found a "home" tile where we can sleep. Even if we are not sleepy,
    // we want to have a bed
    if (!mDefinition->isWorker() &&
        !hasActionBeenTried(CreatureActionType::findHome) &&
        (mHomeTile == nullptr) &&
        (Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getFindHomeChance()))
    {
        pushAction(Utils::make_unique<CreatureActionFindHome>(*this, false));
        return true;
    }

    // If we are sleepy, we go to sleep
    if (!mDefinition->isWorker() &&
        !isRampaging() &&
        !hasActionBeenTried(CreatureActionType::sleep) &&
        (mHomeTile != nullptr) &&
        (Random::Double(ConfigManager::getSingleton().getSleepSeekWakefulnessMin(), ConfigManager::getSingleton().getSleepSeekWakefulnessMax()) > mWakefulness))
    {
        pushAction(Utils::make_unique<CreatureActionSleep>(*this));
        return true;
    }

    // If we are in a bad mood or have a hangover, we go to a lava spa. Without a spa that can take us nothing
    // happens here and we try again at the next search
    if (wantsSpaBath() &&
        !hasActionBeenTried(CreatureActionType::searchSpa))
    {
        pushAction(Utils::make_unique<CreatureActionSearchSpa>(*this));
        return true;
    }

    decideEquipment();
    if(CreatureMerchantAI::decideTrade(*this))
        return true;
    if(!mDefinition->isWorker() && !hasActionBeenTried(CreatureActionType::pickupItem))
    {
        pushAction(Utils::make_unique<CreatureActionPickupItem>(*this));
        return true;
    }

    if(CreatureMerchantAI::decideSoulCrystal(*this))
        return true;

    // We check if there is a go to war spell reachable
    std::vector<Spell*> callToWars = getGameMap()->getSpellsBySeatAndType(getSeat(), SpellType::callToWar);
    if(!callToWars.empty())
    {
        std::vector<Spell*> reachableCallToWars;
        for(Spell* callToWar : callToWars)
        {
            if(!callToWar->getIsOnMap())
                continue;

            Tile* callToWarTile = callToWar->getPositionTile();
            if(callToWarTile == nullptr)
                continue;

            if (!getGameMap()->pathExists(this, getPositionTile(), callToWarTile))
                continue;

            reachableCallToWars.push_back(callToWar);
        }

        if(!reachableCallToWars.empty())
        {
            // We go there
            uint32_t index = Random::Uint(0,reachableCallToWars.size()-1);
            Spell* callToWar = reachableCallToWars[index];
            Tile* callToWarTile = callToWar->getPositionTile();
            std::list<Tile*> tempPath = getGameMap()->path(this, callToWarTile);
            // If we are 5 tiles from the call to war, we don't go there
            if(tempPath.size() >= 5)
            {
                std::vector<Ogre::Vector2> path;
                tileToVector2(tempPath, path, true, 0.0);
                setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
                pushAction(Utils::make_unique<CreatureActionGoCallToWar>(*this));
                return false;
            }
        }
    }

    // If we are drunk enough, we vomit once per drunk episode (at the next idle turn)
    if (!mDefinition->isWorker() &&
        !mVomited &&
        (mDrunk > 0.0) &&
        (mDrunk >= ConfigManager::getSingleton().getTavernConfigDouble("VomitAt")))
    {
        mVomited = true;
        pushAction(Utils::make_unique<CreatureActionVomit>(*this));
        return true;
    }

    if(!mDefinition->isWorker() && !hasActionBeenTried(CreatureActionType::stealItem) && Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getStealItemChancePerIdle())
    {
        pushAction(Utils::make_unique<CreatureActionStealItem>(*this));
        return true;
    }

    // We try to steal some gold if there is some on the ground. Only creatures
    // with a StealGold amount in their definition (thieves) do that
    if (!mDefinition->isWorker() &&
        (mDefinition->getStealGold() > 0) &&
        !hasActionBeenTried(CreatureActionType::stealFreeGold) &&
        (Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getStealGoldTryChance()))
    {
        pushAction(Utils::make_unique<CreatureActionStealFreeGold>(*this));
        return true;
    }

    // Creatures with a dig rate (tunnellers) dig their way to an enemy heart they cannot reach on foot
    if (!mDefinition->isWorker() &&
        (getDigRate() > 0.0) &&
        !hasActionBeenTried(CreatureActionType::tunnel) &&
        (Random::Double(0.0, 1.0) < ConfigManager::getSingleton().getTunnelTryChance()))
    {
        pushAction(Utils::make_unique<CreatureActionTunnel>(*this));
        return true;
    }

    // Otherwise, we try to work
    if (!mDefinition->isWorker() &&
        !isRampaging() &&
        !hasActionBeenTried(CreatureActionType::searchJob))
    {
        pushAction(Utils::make_unique<CreatureActionSearchJob>(*this, false));
        return true;
    }

    // Any creature.

    // Workers should move around randomly at large jumps.  Non-workers either wander short distances or follow workers.
    Tile* tileDest = nullptr;
    // Define reachable tiles from the tiles within radius
    std::vector<Tile*> reachableTiles;
    for (Tile* tile: mTilesWithinSightRadius)
    {
        // A tile this creature cannot enter (closed door of its own side, fenced room it is not in) is
        // in the same area as the creature for the flood fill but can never be a walking destination
        if (canGoThroughTile(tile) && getGameMap()->pathExists(this, getPositionTile(), tile))
            reachableTiles.push_back(tile);
    }
    // A random walking target must be a tile with a free standing point, not one covered by furniture
    RoomObjectNavigation::keepTilesWithStandingPosition(*this, reachableTiles);

    if (!mDefinition->isWorker())
    {
        // Non-workers only.

        // Check to see if we want to try to follow a worker around or if we want to try to explore.
        double r = Random::Double(0.0, 1.0);
        if (r < 0.7)
        {
            bool workerFound = false;
            // Try to find a worker to follow around.
            for (unsigned int i = 0; !workerFound && i < mReachableAlliedObjects.size(); ++i)
            {
                // Check to see if we found a worker.
                if (mReachableAlliedObjects[i]->getObjectType() == GameEntityType::creature
                    && static_cast<Creature*>(mReachableAlliedObjects[i])->mDefinition->isWorker())
                {
                    // We found a worker so find a tile near the worker to walk to.  See if the worker is digging.
                    Tile* tempTile = mReachableAlliedObjects[i]->getCoveredTile(0);
                    if (static_cast<Creature*>(mReachableAlliedObjects[i])->isActionInList(CreatureActionType::digTile))
                    {
                        // Worker is digging, get near it since it could expose enemies.
                        int x = static_cast<int>(static_cast<double>(tempTile->getX()) + 3.0
                                * Random::gaussianRandomDouble());
                        int y = static_cast<int>(static_cast<double>(tempTile->getY()) + 3.0
                                * Random::gaussianRandomDouble());
                        tileDest = getGameMap()->getTile(x, y);
                    }
                    else
                    {
                        // Worker is not digging, wander a bit farther around the worker.
                        int x = static_cast<int>(static_cast<double>(tempTile->getX()) + 8.0
                                * Random::gaussianRandomDouble());
                        int y = static_cast<int>(static_cast<double>(tempTile->getY()) + 8.0
                                * Random::gaussianRandomDouble());
                        tileDest = getGameMap()->getTile(x, y);
                    }
                    workerFound = true;
                }

                // If there are no workers around, choose tiles far away to "roam" the dungeon.
                if (!workerFound)
                {
                    if (!reachableTiles.empty())
                    {
                        tileDest = reachableTiles[static_cast<unsigned int>(Random::Double(0.6, 0.8)
                                                                           * (reachableTiles.size() - 1))];
                    }
                }
            }
        }
        else
        {
            // Randomly choose a tile near where we are standing to walk to.
            if (!reachableTiles.empty())
            {
                unsigned int tileIndex = static_cast<unsigned int>(reachableTiles.size()
                                                                   * Random::Double(0.1, 0.3));
                tileDest = reachableTiles[tileIndex];
            }
        }
    }
    else
    {
        // Workers only.

        // Choose a tile far away from our current position to wander to.
        if (!reachableTiles.empty())
        {
            tileDest = reachableTiles[Random::Uint(reachableTiles.size() / 2,
                                                   reachableTiles.size() - 1)];
        }
    }

    // A spot picked around a worker is not taken from the reachable tiles. It can be a wall, a tile that
    // cannot be entered or a tile in another closed-off area: then we walk to a reachable tile instead of
    // asking for a route that does not exist every turn
    if((tileDest != nullptr) &&
       (!canGoThroughTile(tileDest) || !getGameMap()->pathExists(this, getPositionTile(), tileDest) ||
        !RoomObjectNavigation::hasStandingPosition(*this, *tileDest)))
    {
        tileDest = nullptr;
        if(!reachableTiles.empty())
            tileDest = reachableTiles[Random::Uint(0, reachableTiles.size() - 1)];
    }

    if(setDestination(tileDest))
        return false;

    // Retry failed wandering next turn, not repeatedly in this upkeep.
    return false;
}

//! \brief Selects existing combat targets and attack tiles, preferring legal body-free stances before crowded fallback.
//! A taunted creature tries the taunting tank first, else a creature tries an enemy its side marked (FOCUS_TARGET),
//! else the enemies of its aggro list in the order of AggroRules::targetOrder (an enemy it cannot reach is skipped for
//! the next one); without aggro it attacks the nearest enemy. A held creature (Hold) only attacks from where it stands.
bool Creature::searchBestTargetInList(const std::vector<GameEntity*>& listObjects, const std::vector<Tile*>& tilesFilter, GameEntity*& attackedEntity,
        Tile*& attackedTile, Tile*& positionTile, CreatureSkillData*& creatureSkillData)
{
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
    {
        OD_LOG_ERR("name=" + getName() + ", position=" + Helper::toString(getPosition()));
        return false;
    }

    // A taunted creature attacks the tank that taunts it, else a creature prefers an enemy marked by its own side
    // (FOCUS_TARGET), as long as it can attack that one; otherwise it chooses as below
    if(!mSearchingForcedTarget && getIsOnServerMap())
    {
        GameEntity* forced = getTaunter();
        for(std::vector<GameEntity*>::const_iterator it = listObjects.begin();
            forced == nullptr && it != listObjects.end(); ++it)
        {
            if((*it)->getObjectType() != GameEntityType::creature)
                continue;
            const std::vector<CreatureEffectCombat*> effects = static_cast<Creature*>(*it)->getRunningCombatEffects();
            for(CreatureEffectCombat* effect : effects)
            {
                Seat* focusSeat = (effect->getFocusSeatId() < 0) ? nullptr :
                    getGameMap()->getSeatById(effect->getFocusSeatId());
                if(focusSeat != nullptr && getSeat() != nullptr && getSeat()->isAlliedSeat(focusSeat))
                {
                    forced = *it;
                    break;
                }
            }
        }
        if(forced != nullptr)
        {
            mSearchingForcedTarget = true;
            const std::vector<GameEntity*> forcedList(1, forced);
            const bool found = searchBestTargetInList(forcedList, tilesFilter, attackedEntity, attackedTile,
                positionTile, creatureSkillData);
            mSearchingForcedTarget = false;
            if(found)
                return true;
        }
    }

    // The aggro list: the enemies of the list among the given ones, the highest aggro first, the current target kept
    // until another enemy exceeds the switch share of its aggro. A creature the keeper possesses attacks whom the
    // keeper chooses.
    if(!mSearchingForcedTarget && getIsOnServerMap() && !isPossessed() && !mAggroList.empty())
    {
        std::vector<AggroRules::Entry> entries;
        std::vector<GameEntity*> entities;
        for(GameEntity* entity : listObjects)
        {
            if(entity->getObjectType() != GameEntityType::creature)
                continue;

            std::map<std::string, double>::const_iterator found = mAggroList.find(entity->getName());
            if(found == mAggroList.end())
                continue;

            AggroRules::Entry entry;
            entry.mName = found->first;
            entry.mAggro = found->second;
            entries.push_back(entry);
            entities.push_back(entity);
        }
        const std::vector<size_t> order = AggroRules::targetOrder(entries, mAggroTargetName,
            AggroRules::switchShare(isRangedAttacker(), getAggroSettings()));
        for(size_t index : order)
        {
            // Only an attack on that enemy counts: when it cannot be reached the next enemy of the list is tried
            mSearchingForcedTarget = true;
            const std::vector<GameEntity*> aggroTarget(1, entities[index]);
            GameEntity* entityFound = nullptr;
            Tile* tileFound = nullptr;
            Tile* positionFound = nullptr;
            CreatureSkillData* skillFound = nullptr;
            const bool found = searchBestTargetInList(aggroTarget, tilesFilter, entityFound, tileFound, positionFound,
                skillFound);
            mSearchingForcedTarget = false;
            if(!found || (entityFound != entities[index]))
                continue;

            attackedEntity = entityFound;
            attackedTile = tileFound;
            positionTile = positionFound;
            creatureSkillData = skillFound;
            mAggroTargetName = entries[index].mName;
            return true;
        }
    }

    GameEntity* entityFlee = nullptr;
    // Closest creature
    GameEntity* entityAttack = nullptr;
    Tile* tileAttack = nullptr;
    CreatureSkillData* skillData = nullptr;
    Tile* tilePosition = nullptr;
    // Squared distance to the nearest target so far: without aggro the nearest enemy is attacked (no weighting by
    // threat or combat class)
    double closestDist = -1.0;
    // We try to attack creatures first
    for(GameEntity* entity : listObjects)
    {
        // Invisible creatures cannot be seen by the enemy and are not targeted
        if((entity->getObjectType() == GameEntityType::creature) &&
           static_cast<Creature*>(entity)->isInvisible())
        {
            continue;
        }

        GameEntity* entityAttackCheck = nullptr;
        Tile* tileAttackCheck = nullptr;
        CreatureSkillData* skillDataCheck = nullptr;
        int closestDistCheck = -1;
        // We check the closest tile of this entity
        std::vector<Tile*> coveredTiles = entity->getCoveredTiles();
        for(Tile* tile : coveredTiles)
        {
            if(std::find(mVisibleTiles.begin(), mVisibleTiles.end(), tile) == mVisibleTiles.end())
                continue;

            int dist = Pathfinding::squaredDistanceTile(*tile, *myTile);
            if((closestDistCheck != -1) && (dist >= closestDistCheck))
                continue;

            // We found a tile closer
            // Note that we don't break because if this entity is on more than 1 tile,
            // we want to attack the closest tile
            closestDistCheck = dist;
            entityAttackCheck = entity;
            tileAttackCheck = tile;
        }

        if((entityAttackCheck == nullptr) || (tileAttackCheck == nullptr))
            continue;

        // We check if this entity is closer than the other one (if any)
        const double closestDistCheckValue = static_cast<double>(closestDistCheck);
        if((closestDist >= 0.0) && (closestDistCheckValue >= closestDist))
            continue;

        // We check if we are supposed to flee from this entity
        if((entityFlee == nullptr) && entityAttackCheck->isDangerous(this, closestDistCheck))
            entityFlee = entityAttackCheck;

        // If we found a suitable enemy, we check if we can attack it
        double skillRangeMax = 0.0;
        for(CreatureSkillData& skillDataTmp : mSkillData)
        {
            if(skillDataTmp.mCooldown > 0.0)
                continue;

            if(!skillDataTmp.mSkill->canBeUsedBy(this))
                continue;

            // A shot or skill that costs more mana than the creature has is skipped, like a skill on cooldown
            if(!hasManaFor(*skillDataTmp.mSkill))
                continue;

            // A creature silenced by the endless monologue of a boss keeps only its plain attacks
            if(isSilenced() && !BossRules::silencedMayUse(skillDataTmp.mSkill->getSkillName(),
                skillDataTmp.mSkill->isTreeSkill(), getSkillManaCost(*skillDataTmp.mSkill)))
                continue;

            double skillRange = skillDataTmp.mSkill->getRangeMax(this, entityAttackCheck);
            if(skillRange <= 0)
                continue;
            if(skillRange < skillRangeMax)
                continue;

            skillRangeMax = skillRange;
            skillDataCheck = &skillDataTmp;
        }
        if(skillRangeMax <= 0)
            continue;

        // Check if we can attack from our position
        int rangeTarget = Pathfinding::squaredDistanceTile(*tileAttackCheck, *myTile);
        const bool inRange = rangeTarget <= (skillRangeMax * skillRangeMax);
        bool freePosition = false;
        if(inRange)
        {
             // We can attack
             tilePosition = myTile;
             entityAttack = entityAttackCheck;
             tileAttack = tileAttackCheck;
             skillData = skillDataCheck;
             closestDist = closestDistCheckValue;
             std::vector<Ogre::Vector2> standing{Ogre::Vector2(getPosition().x, getPosition().y)};
             if(RoomObjectNavigation::separate(*this, standing))
                 continue;
        }

        // A creature held in place (Hold) attacks only what it reaches from where it stands
        if(isRooted())
            continue;

        // We check if we can attack from somewhere. To do that, we check
        // from the target point of view if there is a tile with visibility within range
        int skillRangeMaxInt = static_cast<int>(skillRangeMax);
        int skillRangeMaxIntSquared = skillRangeMaxInt * skillRangeMaxInt;
        int bestScoreAttack = -1;
        std::vector<Tile*> tiles;
        if(tilesFilter.empty())
            tiles = getGameMap()->visibleTiles(tileAttackCheck->getX(), tileAttackCheck->getY(), skillRangeMaxInt);
        else
        {
            float radiusSquared = skillRangeMaxInt * skillRangeMaxInt;
            for(Tile* tile : tilesFilter)
            {
                float dist = Pathfinding::squaredDistanceTile(*tileAttackCheck, *tile);
                if(dist > radiusSquared)
                    continue;

                tiles.push_back(tile);
            }
        }
        for(Tile* tile : tiles)
        {
            if(tile->isFullTile())
                continue;

            if(!getGameMap()->pathExists(this, myTile, tile))
                continue;

            // A tile this creature cannot enter (locked door, barricade, fence) has no walkable path
            if((tile != myTile) && !canGoThroughTile(tile))
                continue;

            std::vector<Ogre::Vector2> standing{tile->getPosition2d()};
            const bool freeTile = RoomObjectNavigation::separate(*this, standing);
            if(!freeTile && (freePosition || inRange))
                continue;
            if(freeTile && !freePosition)
                bestScoreAttack = -1;

            int distFoeTmp = Pathfinding::squaredDistanceTile(*tile, *tileAttackCheck);
            int distAttackTmp = Pathfinding::squaredDistanceTile(*tile, *myTile);
            // We compute a score for each tile. We will choose the best one. Note that we try to be as close as possible
            // from the fightIdleDist but by walking the less possible. We need to find a compromise
            int scoreAttack = std::abs(skillRangeMaxIntSquared - distFoeTmp) * 2 + distAttackTmp;
            // Support creatures keep their distance, flankers prefer to get behind the target
            CreatureDefinition::CombatClass combatClass = getDefinition()->getCombatClass();
            if((combatClass == CreatureDefinition::CombatSupport) && (distFoeTmp < skillRangeMaxIntSquared))
                scoreAttack += (skillRangeMaxIntSquared - distFoeTmp) * 2;
            else if(combatClass == CreatureDefinition::CombatFlanker)
            {
                int behindTarget = (tile->getX() - tileAttackCheck->getX()) * (myTile->getX() - tileAttackCheck->getX()) +
                    (tile->getY() - tileAttackCheck->getY()) * (myTile->getY() - tileAttackCheck->getY());
                if(behindTarget < 0)
                    scoreAttack /= 2;
            }
            if((bestScoreAttack != -1) && (bestScoreAttack <= scoreAttack))
                continue;

            // We found a better target
            bestScoreAttack = scoreAttack;
            freePosition = freeTile;
            tilePosition = tile;
            entityAttack = entityAttackCheck;
            tileAttack = tileAttackCheck;
            skillData = skillDataCheck;
            closestDist = closestDistCheckValue;
            // We don't break because there might be a better spot
        }
    }

    // If there is a dangerous entity and we cannot attack, we should try to get away
    if((entityFlee != nullptr) && (skillData == nullptr))
    {
        // Let's try to run to the closest spot at the distance closest to the fight idle distance
        Tile* tileEntityFlee = entityFlee->getPositionTile();
        if(tileEntityFlee == nullptr)
        {
            OD_LOG_ERR("entity=" + entityFlee->getName() + ", position=" + Helper::toString(entityFlee->getPosition()));
            return false;
        }

        int bestScoreFlee = -1;
        int32_t fightIdleDist = getDefinition()->getFightIdleDist();
        Tile* fleeTile = nullptr;
        std::vector<Tile*> tiles;
        if(tilesFilter.empty())
            tiles = getGameMap()->visibleTiles(tileEntityFlee->getX(), tileEntityFlee->getY(), fightIdleDist);
        else
        {
            float radiusSquared = fightIdleDist * fightIdleDist;
            for(Tile* tile : tilesFilter)
            {
                float dist = Pathfinding::squaredDistanceTile(*tileEntityFlee, *tile);
                if(dist > radiusSquared)
                    continue;

                tiles.push_back(tile);
            }
        }
        int32_t fightIdleDistSquared = fightIdleDist * fightIdleDist;
        for(Tile* tile : tiles)
        {
            if(tile->isFullTile())
                continue;

            if(!getGameMap()->pathExists(this, myTile, tile))
                continue;

            // A tile this creature cannot enter has no walkable path
            if((tile != myTile) && !canGoThroughTile(tile))
                continue;

            int distFoeTmp = Pathfinding::squaredDistanceTile(*tile, *tileEntityFlee);
            int fleeDistTmp = Pathfinding::squaredDistanceTile(*tile, *myTile);
            // We compute a score for each tile. We will choose the best one. Note that we try to be as close as possible
            // from the fightIdleDist but by walking the less possible. We need to find a compromise
            int scoreFlee = std::abs(fightIdleDistSquared - distFoeTmp) * 2 + fleeDistTmp;
            if((bestScoreFlee != -1) && (bestScoreFlee <= scoreFlee))
                continue;

            bestScoreFlee = scoreFlee;
            fleeTile = tile;
        }

        if(fleeTile == nullptr)
            return false;

        attackedEntity = nullptr;
        attackedTile = nullptr;
        positionTile = fleeTile;
    }
    else if ((entityAttack == nullptr) ||
        (tileAttack == nullptr) ||
        (tilePosition == nullptr))
    {
        // We couldn't find an entity to attack
        return false;
    }
    else
    {
        attackedEntity = entityAttack;
        attackedTile = tileAttack;
        creatureSkillData = skillData;
        positionTile = tilePosition;
        // The nearest enemy becomes the current target of the switch share
        if(!mSearchingForcedTarget && getIsOnServerMap() && (entityAttack->getObjectType() == GameEntityType::creature))
            mAggroTargetName = entityAttack->getName();
    }

    return true;
}

void Creature::engageAlliedNaturalEnemy(Creature& attackerCreature)
{
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
    {
        OD_LOG_ERR("name=" + getName() + ", pos=" + Helper::toString(getPosition()));
        return;
    }

    // If we are already fighting, do nothing
    if(isActionInList(CreatureActionType::fight))
        return;

    // When fighting a natural enemy, we always fight to death
    // We want to notify the player that his creatures are fighting
    fightCreature(attackerCreature, false, true);
}

double Creature::getMoveSpeed() const
{
    return getMoveSpeed(getPositionTile());
}

double Creature::getMoveSpeed(Tile* tile) const
{
    if(tile == nullptr)
    {
        OD_LOG_ERR("creature=" + getName());
        return 1.0;
    }

    // A tired creature drags its feet. Server and clients both use the mood bit Tired
    // (see isTired), so both move it at the same slower speed
    double tiredFactor = 1.0;
    if(isTired())
        tiredFactor = ConfigManager::getSingleton().getTiredWalkSpeedFactor();

    // A badly hurt creature limps along: it moves slower too (tired and hurt add up, see getLowHealthWalkFactor)
    tiredFactor *= getLowHealthWalkFactor();

    // A staggering (drunk) creature is slower too (see isStaggering)
    if(isStaggering())
        tiredFactor *= ConfigManager::getSingleton().getTavernConfigDouble("StaggerSpeedFactor");

    // A worker that pulls a hurt creature is slower (clip drag_anim). The pulled creature does not walk
    // by itself: it slides after the worker a bit faster than the worker pulls, so it never falls behind.
    // Server and clients know both by the clip name, so both move them at the same speed
    const std::string& clip = getAnimationStateName();
    if(clip == EntityAnimation::drag_anim)
    {
        tiredFactor *= getDragWorkerSpeedFactor();
    }
    else if(clip == EntityAnimation::dragged_anim)
    {
        const CreatureDefinition* workerDefinition = ConfigManager::getSingleton().getCreatureDefinitionDefaultWorker();
        double workerSpeed = (workerDefinition != nullptr) ? workerDefinition->getMoveSpeedGround() : 1.0;
        // The worker that really pulls (known on the server and the clients by mDragWorkerName) gets faster with its
        // level, skills, items and spells. Measured against the base worker type only, the body fell behind it tile by
        // tile on a long way to the crypt and lay three tiles back (decision 991): it follows the faster of both
        const Creature* worker = (!mDragWorkerName.empty() && (getGameMap() != nullptr)) ?
            getGameMap()->getCreature(mDragWorkerName) : nullptr;
        if((worker != nullptr) && (worker != this))
            workerSpeed = std::max(workerSpeed, worker->getMoveSpeedGround());
        ConfigManager& config = ConfigManager::getSingleton();
        return workerSpeed * getDragWorkerSpeedFactor() *
            std::max(1.0, config.getRoomConfigDoubleOrDefault("DormitoryWoundedDragFollowSpeedFactor", WOUNDED_DRAG_FOLLOW_SPEED_FACTOR_DEFAULT));
    }

    if(getIsOnServerMap())
    {
        // A boss that stands in its boss room never steps out of it, neither on its own nor possessed
        BossRules::Room bossRoom;
        if(getBoundBossRoom(bossRoom))
        {
            const Tile* myTile = getPositionTile();
            const bool standsInRoom = (myTile != nullptr) &&
                BossRules::containsTile(bossRoom, myTile->getX(), myTile->getY());
            if(!BossRules::mayEnterTile(true, standsInRoom, BossRules::containsTile(bossRoom, tile->getX(), tile->getY())))
                return 0.0;
        }

        // Check if the covering building allows this creature to go through
        if(tile->getCoveringBuilding() != nullptr)
            return tile->getCoveringBuilding()->getCreatureSpeed(this, tile) * tiredFactor;
        else
            return tile->getCreatureSpeedDefault(this) * tiredFactor;
    }
    else
    {
        if(tile->getHasBridge())
            return getMoveSpeedGround() * tiredFactor;
        else
            return tile->getCreatureSpeedDefault(this) * tiredFactor;
    }
}

double Creature::getDragWorkerSpeedFactor()
{
    double factor = ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DormitoryWoundedDragWorkerSpeedFactor", WOUNDED_DRAG_WORKER_SPEED_FACTOR_DEFAULT);
    return std::max(0.1, std::min(1.0, factor));
}

bool Creature::isLowHealthWalkStage(uint32_t healthStage)
{
    // The health stage (0 = unhurt, 1 to 6 = lost a sixth more each, 7 = no health left) is known on the
    // server and on the clients. Stage s means the health is below 100 * (1 - (s - 1) / 6) percent, so
    // a creature is badly hurt from the first stage that lies completely below the configured percent
    const double nbSteps = static_cast<double>(NB_OVERLAY_HEALTH_VALUES - 2);
    double thresholdPercent = ConfigManager::getSingleton().getLowHealthWalkThresholdPercent();
    double firstStage = std::ceil((FULL_HEALTH_PERCENT - thresholdPercent) / FULL_HEALTH_PERCENT * nbSteps
        - HEALTH_STAGE_ROUNDING_TOLERANCE) + 1.0;
    return static_cast<double>(healthStage) >= firstStage;
}

double Creature::getLowHealthWalkFactor() const
{
    if(!isLowHealthWalking())
        return 1.0;

    // A creature type can have its own factor (same limits as the global one), the global one is the default
    if((mDefinition != nullptr) && (mDefinition->getLowHealthWalkSpeedFactor() >= 0.0))
        return std::max(0.2, std::min(1.0, mDefinition->getLowHealthWalkSpeedFactor()));

    return ConfigManager::getSingleton().getLowHealthWalkSpeedFactor();
}

double Creature::getTileSpeedRatio() const
{
    // The same tile speed the client moves the creature with (see getMoveSpeed): no covering building on the client
    Tile* tile = getPositionTile();
    double groundSpeed = getMoveSpeedGround();
    if((tile == nullptr) || (groundSpeed <= 0.0))
        return 1.0;

    double tileSpeed = tile->getHasBridge() ? groundSpeed : tile->getCreatureSpeedDefault(this);
    if(tileSpeed <= 0.0)
        return 1.0;

    return std::max(TILE_SPEED_RATIO_MIN, std::min(TILE_SPEED_RATIO_MAX, tileSpeed / groundSpeed));
}

double Creature::getDragGap(const Creature& worker, const Creature& dragged)
{
    const double configured = std::max(0.0, ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DormitoryWoundedDragGap",
        WOUNDED_DRAG_GAP_DEFAULT));
    const double bodies = static_cast<double>(RoomObjectNavigation::clearance(worker) + RoomObjectNavigation::clearance(dragged)) + 0.1;
    return std::max(configured, bodies);
}

//! \brief Resolves late worker visibility and applies animated contact after world poses advance.
void Creature::updateDragTether()
{
    if(getIsOnServerMap() || !getIsOnMap() || mDragWorkerName.empty())
        return;
    const Creature* worker = getGameMap() != nullptr ? getGameMap()->getCreature(mDragWorkerName) : nullptr;
    if(worker == nullptr || !worker->getIsOnMap() || !worker->isAlive() || worker->getKoTurnCounter() != 0)
        return;
    RenderManager::getSingleton().rrApplyDragContact(*this, *worker);
}

//! \brief Clients only: a shot of an archer with the key BowDraw starts its draw clip at the release
void Creature::onClientClipStarted()
{
    BowStringVisuals::clipStarted(*this);
}

//! \brief Clients only: runs the draw clip of an archer with the key BowDraw as its draw cycle (BowStringVisuals)
bool Creature::advanceClientClip(double clipSeconds, double gameSeconds)
{
    return BowStringVisuals::advanceClip(*this, clipSeconds, gameSeconds);
}

void Creature::updateClientPose(double timeSinceLastFrame)
{
    updateGhostHuntVisuals(timeSinceLastFrame);
    if(getAnimationStateName() != EntityAnimation::walk_anim)
    {
        mClientTileSpeedRatio = -1.0;
        return;
    }

    double target = getTileSpeedRatio();
    if(mClientTileSpeedRatio < 0.0)
    {
        mClientTileSpeedRatio = target;
        return;
    }

    // The ratio changes by 4 per second at most, so a step between two tile types takes a fraction of a second
    double maxStep = std::max(0.0, timeSinceLastFrame) * TILE_SPEED_RATIO_MAX_CHANGE_PER_SECOND;
    double diff = target - mClientTileSpeedRatio;
    if(std::abs(diff) <= maxStep)
        mClientTileSpeedRatio = target;
    else
        mClientTileSpeedRatio += (diff > 0.0) ? maxStep : -maxStep;
}

double Creature::getClientPoseSpeedFactor() const
{
    double factor = 1.0;
    if(getAnimationStateName() == EntityAnimation::idle_anim)
    {
        // Hurt creatures breathe a little slower when they stand
        if(mOverlayHealthValue >= IDLE_BREATH_STAGE_HEAVY)
            factor = IDLE_BREATH_FACTOR_HEAVY;
        else if(mOverlayHealthValue == IDLE_BREATH_STAGE_MEDIUM)
            factor = IDLE_BREATH_FACTOR_MEDIUM;
        else if(mOverlayHealthValue == IDLE_BREATH_STAGE_LIGHT)
            factor = IDLE_BREATH_FACTOR_LIGHT;
    }
    else
    {
        // The walk clip keeps up with the slower speed of a badly hurt creature (see getMoveSpeed)
        factor = getLowHealthWalkFactor();
    }

    // A tired creature also walks slower on the server (see getMoveSpeed): the walk clip keeps up
    if((mOverlayMoodValue & CreatureMoodValues::Tired) != 0)
        factor *= ConfigManager::getSingleton().getTiredWalkSpeedFactor();

    // A staggering creature also walks slower (see getMoveSpeed): the walk clip keeps up
    if(isStaggering())
        factor *= ConfigManager::getSingleton().getTavernConfigDouble("StaggerSpeedFactor");

    // The worker that pulls a hurt creature walks slower too (see getMoveSpeed)
    if(getAnimationStateName() == EntityAnimation::drag_anim)
        factor *= getDragWorkerSpeedFactor();

    // The walk clips (Walk, WalkHurt, CarryWalk) of a type can run faster or slower than the move speed so that the
    // feet do not slide (WalkClipRate, WalkHurtClipRate for the clip WalkHurt). Only the shown clip, the move speed is not
    // touched. The rate follows the clip that plays (the client switches it when the health stage crosses the threshold).
    // The rate is measured on the unscaled model: a bigger creature (see RenderManager::rrScaleCreature) takes longer
    // strides, so the scale is divided out
    if((getAnimationStateName() == EntityAnimation::walk_anim) && (mDefinition != nullptr))
    {
        Ogre::AnimationState* clipState = getAnimationState();
        bool playsHurtClip = (clipState != nullptr) && (clipState->getAnimationName() == EntityAnimation::walk_hurt_anim);
        double clipRate = playsHurtClip ? mDefinition->getWalkHurtClipRate() : mDefinition->getWalkClipRate();
        factor *= clipRate / getLevelScale();

        // The creature moves with the speed of the tile it stands on (water, lava, ...) while the clip rate is fitted
        // to the ground speed: the clip keeps up with the ratio (tired and hurt factors above are already in both)
        factor *= (mClientTileSpeedRatio >= 0.0) ? mClientTileSpeedRatio : getTileSpeedRatio();
    }
    return factor;
}

//! \brief Adds Second Wind to movement below its configured health share.
double Creature::getConditionalItemMoveFactor() const
{
    if(mMaxHP <= 0.0 || mHp >= mMaxHP * ConfigManager::getSingleton().getItemSetting("ItemEffects", "SecondWindHealthShare"))
        return 1.0;
    return 1.0 + getItemEffect("SecondWind") / (100.0 + getSkillPassive("move%"));
}

//! \brief Returns ground speed with its current health-dependent equipment bonus.
double Creature::getMoveSpeedGround() const
{
    if(!getIsOnServerMap())
        return mGroundSpeed;
    return mGroundSpeed * getConditionalItemMoveFactor();
}

//! \brief Keeps non-swimmers immobile while applying water equipment speed to swimmers.
double Creature::getMoveSpeedWater() const
{
    if(!getIsOnServerMap())
        return mWaterSpeed;
    return mWaterSpeed * getConditionalItemMoveFactor() * (1.0 + getItemEffect("Wader") / 100.0);
}

//! \brief Keeps creatures unable to cross lava immobile while applying lava speed effects.
double Creature::getMoveSpeedLava() const
{
    if(!getIsOnServerMap())
        return mLavaSpeed;
    return mLavaSpeed * getConditionalItemMoveFactor() * (1.0 + getItemEffect("LavaStride") / 100.0);
}

//! \brief Returns the attack rating scaled by the Dexterity attribute level and the ar% passives, plus the unscaled
//! ratings of both held items.
double Creature::getAttackRating() const
{
    double rating = CreatureProgression::combatStatAt(mDefinition->getAttackRating(), 0.0, getDexterityLevel(),
        CreatureProgression::attackRatingMultiplierAt) * (1.0 + getSkillPassive("ar%") / 100.0);
    if(mWeaponL != nullptr)
        rating += mWeaponL->getAttackRating();
    if(mWeaponR != nullptr)
        rating += mWeaponR->getAttackRating();
    return rating * getPotionFactor("DexterityChange");
}

//! \brief Returns the defense rating scaled by the Dexterity attribute level and the dr% passives, plus the unscaled
//! ratings of both held items.
double Creature::getDefenseRating() const
{
    double rating = CreatureProgression::combatStatAt(mDefinition->getDefenseRating(), 0.0, getDexterityLevel(),
        CreatureProgression::defenseRatingMultiplierAt) * (1.0 + getSkillPassive("dr%") / 100.0);
    if(mWeaponL != nullptr)
        rating += mWeaponL->getDefenseRating();
    if(mWeaponR != nullptr)
        rating += mWeaponR->getDefenseRating();
    return rating * getPotionFactor("DexterityChange");
}

namespace
{
//! \brief The attributes and bonuses an item can add to a creature.
enum class EquipmentAttribute
{
    strength,
    dexterity,
    life,
    mana,
    critChance
};

//! \brief Returns the bonus one item gives for the given attribute (0 for no item).
//! \param weapon The held item, may be null.
//! \param attribute The attribute to read.
double weaponBonus(const Weapon* weapon, EquipmentAttribute attribute)
{
    if(weapon == nullptr)
        return 0.0;
    switch(attribute)
    {
    case EquipmentAttribute::strength:
        return weapon->getStrength();
    case EquipmentAttribute::dexterity:
        return weapon->getDexterity();
    case EquipmentAttribute::life:
        return weapon->getLife();
    case EquipmentAttribute::mana:
        return weapon->getMana();
    case EquipmentAttribute::critChance:
        return weapon->getCritChance();
    }
    return 0.0;
}

//! \brief Returns the summed bonus of both held items for the given attribute.
//! \param weaponL The item in the left hand, may be null.
//! \param weaponR The item in the right hand, may be null.
//! \param attribute The attribute to read.
double equipmentBonus(const Weapon* weaponL, const Weapon* weaponR, EquipmentAttribute attribute)
{
    return weaponBonus(weaponL, attribute) + weaponBonus(weaponR, attribute);
}

//! \brief Returns the attribute level LA of one attribute: 1 + (value - start value) / points per level, which is
//! level + equipment bonus / points per level, at least 1; the creature level when the points per level are 0.
//! \param perLevel Points per level of the attribute.
//! \param level The creature level.
//! \param equipmentBonusValue The summed equipment bonus of the attribute.
double attributeLevel(double perLevel, unsigned int level, double equipmentBonusValue)
{
    if(perLevel == 0.0)
        return static_cast<double>(level);
    return std::max(1.0, static_cast<double>(level) + equipmentBonusValue / perLevel);
}
}

//! \brief Returns the Strength attribute at the current level, including the equipment bonus.
double Creature::getStrength() const
{
    return mDefinition->getStrength() + mDefinition->getStrengthPerLevel() * (mLevel - 1) +
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::strength) + getItemAttribute("Strength");
}

//! \brief Returns the Dexterity attribute at the current level, including the equipment bonus.
double Creature::getDexterity() const
{
    return mDefinition->getDexterity() + mDefinition->getDexterityPerLevel() * (mLevel - 1) +
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::dexterity) + getItemAttribute("Dexterity");
}

//! \brief Returns the Life attribute at the current level, including the equipment bonus.
double Creature::getLife() const
{
    return mDefinition->getLife() + mDefinition->getLifePerLevel() * (mLevel - 1) +
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::life) + getItemAttribute("Life");
}

//! \brief Returns the Mana attribute at the current level, including the equipment bonus.
double Creature::getMana() const
{
    return mDefinition->getMana() + mDefinition->getManaPerLevel() * (mLevel - 1) +
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::mana) + getItemAttribute("Mana");
}

//! \brief Returns the Strength attribute level LA (the creature level plus the equipment bonus in levels).
double Creature::getStrengthLevel() const
{
    return attributeLevel(mDefinition->getStrengthPerLevel(), mLevel,
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::strength) + getItemAttribute("Strength"));
}

//! \brief Returns the Dexterity attribute level LA (the creature level plus the equipment bonus in levels).
double Creature::getDexterityLevel() const
{
    return attributeLevel(mDefinition->getDexterityPerLevel(), mLevel,
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::dexterity) + getItemAttribute("Dexterity"));
}

//! \brief Returns the Life attribute level LA (the creature level plus the equipment bonus in levels).
double Creature::getLifeLevel() const
{
    return attributeLevel(mDefinition->getLifePerLevel(), mLevel,
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::life) + getItemAttribute("Life"));
}

//! \brief Returns the Mana attribute level LA (the creature level plus the equipment bonus in levels).
double Creature::getManaLevel() const
{
    return attributeLevel(mDefinition->getManaPerLevel(), mLevel,
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::mana) + getItemAttribute("Mana"));
}

//! \brief Returns the critical chance bonus in percent that both held items add.
double Creature::getEquipmentCritChance() const
{
    return equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::critChance) + getItemBonus("CritChance") +
        getItemEffect("KeenEye") + getItemEffect("Fortune") + getPotionCritChance();
}

//! \brief Returns the critical chance in percent: CritChancePerDexterity x (start Dexterity of the type + equipment
//! Dexterity) + CritChancePerLevel x (level - 1) + CritChanceBonus + crit passives + equipment critical chance.
double Creature::getCritChance() const
{
    ConfigManager& config = ConfigManager::getSingleton();
    const double dexterity = mDefinition->getDexterity() +
        equipmentBonus(mWeaponL, mWeaponR, EquipmentAttribute::dexterity) + getItemAttribute("Dexterity");
    return config.getCritChancePerDexterity() * dexterity +
        config.getCritChancePerLevel() * static_cast<double>(mLevel - 1) +
        mDefinition->getCritChanceBonus() + getSkillPassive("crit") + getEquipmentCritChance();
}

//! \brief Rolls one critical hit against the critical chance; a chance of 0 or less never rolls, and neither does a
//! blow of a skill that cannot be critical (FLURRY without CAN_CRIT).
bool Creature::rollCritical() const
{
    if(mSkillCriticalBlocked)
        return false;

    const double chance = getCritChance();
    if(chance <= 0.0)
        return false;
    return Random::Double(0.0, 100.0) < chance;
}

//! \brief Returns the claim rate of the creature: the config rate with the level bonus times 1 + claim% / 100.
//! Times the weapon power of a worker.
double Creature::getClaimRate() const
{
    // A worker's weapon power speeds its claiming (plan DROP-ITEMS-ROSTER 11.3f)
    return mClaimRate * (1.0 + getSkillPassive("claim%") / 100.0) * getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::work);
}

//! \brief Returns 1 + dig% / 100: the factor of the dig% passives on the dig rate and on the gold of a dig step.
//! Times the weapon power of a worker.
double Creature::getDigFactor() const
{
    // A worker's weapon power speeds its digging (plan DROP-ITEMS-ROSTER 11.3f)
    return (1.0 + getSkillPassive("dig%") / 100.0) * getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::work);
}

//! \brief Returns true if one of the held items has the weapon type bow.
bool Creature::carriesBow() const
{
    const Weapon* weapons[] = {mWeaponL, mWeaponR};
    for(const Weapon* weapon : weapons)
    {
        if(weapon == nullptr)
            continue;
        const std::string weaponType = weapon->getWeaponType();
        if(weaponType == "bow")
            return true;
    }
    return false;
}

//! \brief Returns the sum of the ranked passive skills of the skill tree for the stat (percentages add up).
//! \param stat The passive stat name (hp%, ar%, dr%, dmg%, spell%, alldmg%, crit, cd%, avoid, move%, ...).
double Creature::getSkillPassive(const std::string& stat) const
{
    double sum = CreatureSkillTree::passiveSum(ConfigManager::getSingleton().getCreatureSkillTree(), mSkillBuild, stat);
    // The tree advantages of the worn weapon items strengthen the passive skills of skilled paths
    sum += getTreeAdvantagePassive(stat);
    static const std::map<std::string, std::string> BONUS_STATS = {
        {"hp%", "MaxHP%"}, {"cd%", "Cooldown%"}, {"avoid", "Avoid"}, {"ar%", "AttackRating%"},
        {"dr%", "DefenseRating%"}, {"move%", "MoveSpeed%"}, {"wake%", "Wakefulness%"},
        {"manacost%", "ManaCost%"}, {"dig%", "Dig%"}, {"claim%", "Claim%"}, {"carry%", "Carry%"}
    };
    std::map<std::string, std::string>::const_iterator bonus = BONUS_STATS.find(stat);
    if(bonus != BONUS_STATS.end())
        sum += getItemBonus(bonus->second);
    // The mage group (the former caster group) gets the Damage% of its items on its spell damage
    const bool caster = mDefinition != nullptr && mDefinition->getSkillGroup() == "mage";
    if((caster && stat == "spell%") || (!caster && stat == "dmg%"))
        sum += getItemBonus("Damage%");
    if(stat == "move%") sum += getItemEffect("SwiftStep");
    else if(stat == "avoid") sum += getItemEffect("LightStep");
    else if(stat == "wake%") sum += getItemEffect("Tireless") + getItemEffect("Stamina");
    else if(stat == "manacost%") sum += getItemEffect("ClearMind");
    else if(stat == "cd%") sum += getItemEffect("Swift");
    else if(stat == "dig%") sum += getItemEffect("GoldNose");
    if(getGameMap() != nullptr)
    {
        if(stat == "dr%") sum += getIsOnServerMap() ? getGameMap()->getItemAura(*this, "GuardWall") : mClientGuardWall;
        else if(stat == "hp%") sum += getIsOnServerMap() ? getGameMap()->getItemAura(*this, "Rally") : mClientRally;
    }
    return sum;
}

//! \brief Returns the rank of the skill tree entry with the given id, 0 when the creature has none.
uint32_t Creature::getSkillRank(const std::string& skillId) const
{
    return CreatureSkillTree::getRank(mSkillBuild, skillId);
}

//! \brief Returns the skill points the level has paid so far (0 for a type without skill group).
uint32_t Creature::getSkillPointsEarned() const
{
    if(mDefinition == nullptr || skillTextOrEmpty(mDefinition->getSkillGroup()).empty())
        return 0;

    return CreatureSkillTree::pointsAtLevel(mLevel, ConfigManager::getSingleton().getSkillPointFirstLevel());
}

//! \brief Returns the skill points the creature has spent in its paths and on its tier 4 skill.
uint32_t Creature::getSkillPointsSpent() const
{
    return CreatureSkillTree::spentPoints(mSkillBuild, getSkillTypeInfo());
}

//! \brief Returns the name of the template the creature follows, empty while it follows none.
std::string Creature::getSkillTemplateName() const
{
    if(mDefinition == nullptr)
        return std::string();

    const CreatureSkillTree::TemplateDef* templ = ConfigManager::getSingleton().getCreatureSkillTree().findTemplate(
        skillTextOrEmpty(mDefinition->getSkillGroup()), mSkillBuild.mTemplate);
    if(templ == nullptr)
        return std::string();

    return templ->mName;
}

//! \brief Text shown for an empty template, skill list or hand in the displays: the text reference of
//! "creature.stats.none" (English "none"), as the server builds these texts for the Dungeonbook of every client.
static std::string displayNoneText()
{
    return Creature::statsLabel("none");
}
//! \brief Number of decimals of the attribute values and the critical chance in the displays.
static const int32_t DISPLAY_DECIMALS = 1;
//! \brief Text a value with DISPLAY_DECIMALS decimals ends with when the decimals are zero.
static const std::string DISPLAY_ZERO_DECIMALS_SUFFIX = ".0";

//! \brief Writes a number with exactly DISPLAY_DECIMALS decimals.
//! \param value The number to write.
static std::string formatFixedNumber(double value)
{
    std::stringstream text;
    text << std::fixed << std::setprecision(DISPLAY_DECIMALS) << value;
    return text.str();
}

//! \brief Writes a number with DISPLAY_DECIMALS decimals; a whole number is written without decimals.
//! \param value The number to write.
static std::string formatDisplayNumber(double value)
{
    std::string result = formatFixedNumber(value);
    if(result.size() > DISPLAY_ZERO_DECIMALS_SUFFIX.size() &&
       result.compare(result.size() - DISPLAY_ZERO_DECIMALS_SUFFIX.size(), DISPLAY_ZERO_DECIMALS_SUFFIX.size(),
           DISPLAY_ZERO_DECIMALS_SUFFIX) == 0)
    {
        result.erase(result.size() - DISPLAY_ZERO_DECIMALS_SUFFIX.size());
    }
    return result;
}

//! \brief Decimals a game value keeps in the statistics text and the Dungeonbook (owner decision 830): the sums of
//! floating point steps are rounded, 51.59700000000005 is shown as 51.6.
static const int32_t ROUNDED_DECIMALS = 2;
//! \brief From this magnitude on a rounded value is written in exponent form, its fixed form would be very long.
static const double ROUNDED_FIXED_MAX = 1e15;

std::string Creature::formatRoundedNumber(double value)
{
    if(!std::isfinite(value))
        return std::isnan(value) ? "nan" : (value < 0.0 ? "-inf" : "inf");

    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    if(std::fabs(value) >= ROUNDED_FIXED_MAX)
        stream << std::scientific;
    else
        stream << std::fixed;
    stream << std::setprecision(ROUNDED_DECIMALS) << value;
    const std::string text = stream.str();
    // The zero decimals at the end go, then a point without decimals ("12.50" -> "12.5", "12.00" -> "12"); with
    // ROUNDED_DECIMALS above zero the text always holds a point, so the zeros of the whole part stay
    const std::string::size_type exponent = text.find('e');
    std::string mantissa = text.substr(0, exponent);
    const std::string suffix = (exponent == std::string::npos) ? std::string() : text.substr(exponent);
    while(!mantissa.empty() && (mantissa[mantissa.size() - 1] == '0'))
        mantissa.erase(mantissa.size() - 1);
    if(!mantissa.empty() && (mantissa[mantissa.size() - 1] == '.'))
        mantissa.erase(mantissa.size() - 1);
    // A small negative value that rounds to zero is shown without its sign
    if(mantissa == "-0")
        mantissa = "0";
    return mantissa + suffix;
}

//! \brief Returns the template name for the displays as a text reference ("none" while the creature follows no
//! template), which every client shows in its own language (Translation::resolve).
std::string Creature::getSkillPathText() const
{
    const std::string templateName = getSkillTemplateName();
    if(templateName.empty())
        return displayNoneText();

    // The internal name identifies the template; the player reads the name of the language files
    const CreatureSkillTree::TemplateDef* templ = ConfigManager::getSingleton().getCreatureSkillTree().findTemplate(
        skillTextOrEmpty(mDefinition->getSkillGroup()), mSkillBuild.mTemplate);
    if(templ == nullptr)
        return templateName;

    return Translation::makeNameReference(templ->getNameKey(), templ->mName);
}

//! \brief Returns the ranked skills for the displays as "<name> <rank>, ..." ("none" while there are none); every
//! part between the ", " is a text reference, which every client shows in its own language (Translation::resolve).
//! A type with an Abilities line (a boss) shows the names of its abilities (creature.<class>.ability.<id>.name) first.
std::string Creature::getSkillListText() const
{
    const CreatureSkillTree::SkillTreeConfig& config = ConfigManager::getSingleton().getCreatureSkillTree();
    std::string result;
    const std::string classKey = Translation::toKeyPart(mDefinition->getClassName());
    for(const std::string& ability : mDefinition->getAbilities())
    {
        if(!result.empty())
            result += ", ";
        result += Translation::makeNameReference("creature." + classKey + ".ability." + ability + ".name", ability);
    }
    for(std::map<std::string, uint32_t>::const_iterator it = mSkillBuild.mRanks.begin();
        it != mSkillBuild.mRanks.end(); ++it)
    {
        if(it->second == 0)
            continue;

        std::string skillName = it->first;
        const CreatureSkillTree::SkillDef* skill = config.findSkill(it->first);
        const CreatureSkillTree::TierFourDef* tierFour = config.findTierFourById(it->first);
        if(skill != nullptr)
            skillName = Translation::makeNameReference(skill->getNameKey(), skill->mName);
        else if(tierFour != nullptr)
            skillName = Translation::makeNameReference(tierFour->getNameKey(), tierFour->mName);

        if(!result.empty())
            result += ", ";
        result += Translation::makeReference("creature.stats.skill_rank",
            {{"name", skillName}, {"rank", Helper::toString(it->second)}});
    }
    if(result.empty())
        return displayNoneText();

    return result;
}

//! \brief Returns the attribute text of the displays as two lines so no value is split by a word wrap:
//! "Strength s - Dexterity d - Life l" and "Mana m - Critical x.x %", in the chosen language.
std::string Creature::getAttributeSummaryText() const
{
    std::map<std::string, std::string> values;
    values["strength"] = formatDisplayNumber(getStrength());
    values["dexterity"] = formatDisplayNumber(getDexterity());
    values["life"] = formatDisplayNumber(getLife());
    values["mana"] = formatDisplayNumber(getMana());
    values["critical"] = formatFixedNumber(getCritChance());
    return Translation::tr("creature.stats.attribute_summary", values);
}

//! \brief Returns the carried items for the displays as "<right> / <left>" ("none" for an empty hand, a text
//! reference).
std::string Creature::getEquipmentText() const
{
    const std::string right = (mWeaponR == nullptr) ? displayNoneText() : mWeaponR->getName();
    const std::string left = (mWeaponL == nullptr) ? displayNoneText() : mWeaponL->getName();
    return right + " / " + left;
}

//! \brief Fills the skill group, family, pre-skill and tier 4 skill of the type of the creature (empty = none).
CreatureSkillTree::TypeInfo Creature::getSkillTypeInfo() const
{
    CreatureSkillTree::TypeInfo type;
    if(mDefinition == nullptr)
        return type;

    type.mGroup = skillTextOrEmpty(mDefinition->getSkillGroup());
    type.mFamily = skillTextOrEmpty(mDefinition->getSkillFamily());
    type.mPreSkill = skillTextOrEmpty(mDefinition->getPreSkill());
    type.mTierFour = skillTextOrEmpty(mDefinition->getTierFourSkill());
    return type;
}

//! \brief Starts the skill build of a new creature: a personal seed, the free rank of the pre-skill and the points the
//! level has paid. A creature that was loaded with its skill state keeps it.
void Creature::initSkillBuild()
{
    if(!getIsOnServerMap() || mDefinition == nullptr)
        return;

    const CreatureSkillTree::TypeInfo type = getSkillTypeInfo();
    if(type.mGroup.empty())
        return;

    if(mSkillBuild.mSeed == 0)
        CreatureSkillTree::startBuild(mSkillBuild, type, Random::Uint(1, SKILL_SEED_MAX));

    updateSkillPoints();
    mTreeSkillsDirty = true;
}

//! \brief Counts the own creatures of the skill group per template; the creature itself counts once it has chosen.
//! \param followers Receives one count per template of the group.
void Creature::countTemplateFollowers(std::vector<uint32_t>& followers) const
{
    const std::string group = skillTextOrEmpty(mDefinition->getSkillGroup());
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    followers.assign(tree.getTemplates(group).size(), 0);
    if(getGameMap() == nullptr || getSeat() == nullptr)
        return;

    const std::vector<Creature*> mates = getGameMap()->getCreaturesBySeat(getSeat());
    for(Creature* mate : mates)
    {
        if(mate == this || mate->mDefinition == nullptr)
            continue;

        if(skillTextOrEmpty(mate->mDefinition->getSkillGroup()) != group)
            continue;

        const int32_t mateTemplate = mate->mSkillBuild.mTemplate;
        if(mateTemplate >= 0 && static_cast<size_t>(mateTemplate) < followers.size())
            ++followers[static_cast<size_t>(mateTemplate)];
    }

    const int32_t ownTemplate = mSkillBuild.mTemplate;
    if(ownTemplate >= 0 && static_cast<size_t>(ownTemplate) < followers.size())
        ++followers[static_cast<size_t>(ownTemplate)];
}

//! \brief Spends the skill points the level has paid. At the first point the template is chosen: weight 1 per template,
//! times 3 for a template that no own creature of the group follows.
void Creature::updateSkillPoints()
{
    if(!getIsOnServerMap() || mDefinition == nullptr || mSkillBuild.mSeed == 0)
        return;

    const CreatureSkillTree::TypeInfo type = getSkillTypeInfo();
    ConfigManager& config = ConfigManager::getSingleton();
    if(type.mGroup.empty() || CreatureSkillTree::pointsAtLevel(mLevel, config.getSkillPointFirstLevel()) == 0)
        return;

    if(mSkillBuild.mTemplate < 0)
    {
        std::vector<uint32_t> followers;
        countTemplateFollowers(followers);
        mSkillBuild.mTemplate = CreatureSkillTree::chooseTemplate(followers, Random::Double(0.0, 1.0));
        if(mSkillBuild.mTemplate < 0)
            return;
    }

    const uint32_t spentBefore = CreatureSkillTree::spentPoints(mSkillBuild, type);
    CreatureSkillTree::spendUpToLevel(config.getCreatureSkillTree(), type, mSkillBuild, mLevel,
        config.getSkillPointFirstLevel(), config.getSkillTemplateDeviationPercent(), config.getSkillRanksPerSkill());
    if(CreatureSkillTree::spentPoints(mSkillBuild, type) != spentBefore)
    {
        mTreeSkillsDirty = true;
        mNeedFireRefresh = true;
    }
}

//! \brief Gives the creature the named template of its skill group: a build that is not started keeps the template
//! for its first point, a started build spends all its points again after it (like a reset of the skills).
bool Creature::setFixedSkillTemplate(const std::string& templateName)
{
    if(!getIsOnServerMap() || mDefinition == nullptr)
        return false;

    const std::string group = skillTextOrEmpty(mDefinition->getSkillGroup());
    if(group.empty())
        return false;

    ConfigManager& config = ConfigManager::getSingleton();
    const CreatureSkillTree::SkillTreeConfig& tree = config.getCreatureSkillTree();
    const std::vector<const CreatureSkillTree::TemplateDef*> templates = tree.getTemplates(group);
    int32_t templateIndex = -1;
    for(size_t i = 0; i < templates.size(); ++i)
    {
        if(templates[i]->mName == templateName)
        {
            templateIndex = static_cast<int32_t>(i);
            break;
        }
    }
    if(templateIndex < 0)
        return false;

    if(mSkillBuild.mTemplate == templateIndex)
        return true;

    if(mSkillBuild.mSeed == 0)
    {
        // The build starts later (initSkillBuild) and spends its points after this template
        mSkillBuild.mTemplate = templateIndex;
        return true;
    }

    CreatureSkillTree::resetBuild(tree, getSkillTypeInfo(), mSkillBuild, templateIndex, mLevel,
        config.getSkillPointFirstLevel(), config.getSkillTemplateDeviationPercent(), config.getSkillRanksPerSkill());
    mSkillBuild.mRespecWindow = 0.0;
    mTreeSkillsDirty = true;
    mNeedFireRefresh = true;

    // The passives of the new ranks change the maximum hit points
    const double previousMaxHP = mMaxHP;
    buildStats();
    if(mHp > 0.0 && previousMaxHP > 0.0)
        mHp = std::min(mMaxHP, mHp * mMaxHP / previousMaxHP);

    return true;
}

//! \brief Counts one eaten chicken; the configured number of chickens opens the reset window of the skills.
void Creature::registerChickenEaten()
{
    if(!getIsOnServerMap() || mDefinition == nullptr || skillTextOrEmpty(mDefinition->getSkillGroup()).empty())
        return;

    ConfigManager& config = ConfigManager::getSingleton();
    CreatureSkillTree::countChicken(mSkillBuild, config.getSkillRespecChickens(), config.getSkillRespecWindowSeconds());
    mNeedFireRefresh = true;
}

//! \brief Lets the reset window run. While it is open, a creature whose template has at least three followers among the
//! own creatures of its group, while another template of the group has none, switches to that template and spends all
//! its points again. A raid member with a fixed template never switches. Then rebuilds the active skills when the ranks
//! changed.
void Creature::upkeepSkillTree()
{
    if(!getIsOnServerMap() || mDefinition == nullptr)
        return;

    if(mSkillBuild.mRespecWindow > 0.0)
    {
        CreatureSkillTree::tickRespecWindow(mSkillBuild, 1.0 / ODApplication::turnsPerSecond);
        if(mSkillBuild.mRespecWindow > 0.0 && mSkillBuild.mTemplate >= 0 &&
           !getGameMap()->getCombatGroups().hasFixedSkillTemplate(getName()))
        {
            std::vector<uint32_t> followers;
            countTemplateFollowers(followers);
            const int32_t newTemplate = CreatureSkillTree::findResetTemplate(mSkillBuild.mTemplate, followers);
            if(newTemplate >= 0)
            {
                ConfigManager& config = ConfigManager::getSingleton();
                CreatureSkillTree::resetBuild(config.getCreatureSkillTree(), getSkillTypeInfo(), mSkillBuild,
                    newTemplate, mLevel, config.getSkillPointFirstLevel(), config.getSkillTemplateDeviationPercent(),
                    config.getSkillRanksPerSkill());
                // One reset per window
                mSkillBuild.mRespecWindow = 0.0;
                mTreeSkillsDirty = true;
                mNeedFireRefresh = true;

                // The passives of the new ranks change the maximum hit points
                const double previousMaxHP = mMaxHP;
                buildStats();
                if(mHp > 0.0 && previousMaxHP > 0.0)
                    mHp = std::min(mMaxHP, mHp * mMaxHP / previousMaxHP);
            }
        }
    }

    if(mTreeSkillsDirty)
        rebuildTreeSkills();
}

//! \brief Returns the sort position of a skill of the skill tree: the tier 4 skill first, then heals, buffs, debuffs
//! and at last damage and control skills.
//! \param skillId The id of the skill tree entry.
//! \param kind The kind token of the entry.
static uint32_t treeSkillPriority(const std::string& skillId, const std::string& kind)
{
    if(skillId.compare(0, CreatureSkillTree::TIER_FOUR_PREFIX.size(), CreatureSkillTree::TIER_FOUR_PREFIX) == 0)
        return TREE_SKILL_PRIORITY_TIER_FOUR;
    if(kind.compare(0, TREE_KIND_HEAL.size(), TREE_KIND_HEAL) == 0)
        return TREE_SKILL_PRIORITY_HEAL;
    if(kind.compare(0, TREE_KIND_BUFF.size(), TREE_KIND_BUFF) == 0 ||
       kind.compare(0, TREE_KIND_AURA.size(), TREE_KIND_AURA) == 0 || kind == TREE_KIND_STRIKE)
    {
        return TREE_SKILL_PRIORITY_BUFF;
    }
    if(kind.compare(0, TREE_KIND_DEBUFF.size(), TREE_KIND_DEBUFF) == 0)
        return TREE_SKILL_PRIORITY_DEBUFF;
    return TREE_SKILL_PRIORITY_DAMAGE;
}

//! \brief Replaces the active skills made from the skill tree ranks. A skill that stays keeps its cooldown and warmup.
//! The skills stand in front of the attack lines of the definition in the order of the AI: tier 4, heals, buffs,
//! debuffs, damage and control skills.
void Creature::rebuildTreeSkills()
{
    mTreeSkillsDirty = false;
    if(!getIsOnServerMap() || mDefinition == nullptr)
        return;

    // Remember the timers of the skills that are replaced
    std::map<std::string, std::pair<double, double> > timers;
    for(std::vector<CreatureSkillData>::iterator it = mSkillData.begin(); it != mSkillData.end();)
    {
        if(it->mTreeSkillId.empty())
        {
            ++it;
            continue;
        }

        timers[it->mTreeSkillId] = std::make_pair(it->mCooldown, it->mWarmup);
        it = mSkillData.erase(it);
    }
    for(CreatureSkill* skill : mTreeSkills)
        delete skill;
    mTreeSkills.clear();
    // The armed blow may point to a skill that was just deleted
    mStrikeSkill = nullptr;
    // The properties of the passive skills follow the new ranks
    rebuildSkillProperties();

    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    std::vector<std::pair<uint32_t, CreatureSkillData> > sorted;
    for(std::map<std::string, uint32_t>::const_iterator it = mSkillBuild.mRanks.begin();
        it != mSkillBuild.mRanks.end(); ++it)
    {
        if(it->second == 0)
            continue;

        CreatureSkill* skill = createTreeSkill(it->first, it->second);
        if(skill == nullptr)
            continue;

        mTreeSkills.push_back(skill);
        std::string kind;
        const CreatureSkillTree::TierFourDef* tierFour = tree.findTierFourById(it->first);
        const CreatureSkillTree::SkillDef* def = tree.findSkill(it->first);
        if(tierFour != nullptr)
            kind = tierFour->mKind;
        else if(def != nullptr)
            kind = def->mKind;
        // The defence boost a passive gains with DEFENSE_BOOST is sorted as a self buff
        if(kind.compare(0, TREE_KIND_PASSIVE.size(), TREE_KIND_PASSIVE) == 0)
            kind = TREE_KIND_BUFF + "Defense";

        CreatureSkillData skillData(skill, getAppliedCooldownNbTurns(*skill), 0);
        skillData.mTreeSkillId = it->first;
        std::map<std::string, std::pair<double, double> >::const_iterator timer = timers.find(it->first);
        if(timer != timers.end())
        {
            skillData.mCooldown = timer->second.first;
            skillData.mWarmup = timer->second.second;
        }
        sorted.push_back(std::make_pair(treeSkillPriority(it->first, kind), skillData));
    }

    // Sorted by priority; inside one priority the order of the ids stays
    std::vector<CreatureSkillData> ordered;
    for(uint32_t priority = TREE_SKILL_PRIORITY_TIER_FOUR; priority <= TREE_SKILL_PRIORITY_DAMAGE; ++priority)
    {
        for(size_t i = 0; i < sorted.size(); ++i)
        {
            if(sorted[i].first == priority)
                ordered.push_back(sorted[i].second);
        }
    }
    mSkillData.insert(mSkillData.begin(), ordered.begin(), ordered.end());
    mNeedFireRefresh = true;
}

//! \brief Creates the active skill of a skill tree entry at the given rank from its table row (kind, rank value,
//! cooldown, duration, radius, range and base line) and gives it the properties of its rank. A passive with the
//! property DEFENSE_BOOST (defence, turns, cooldown, optional mana) gets a DefenseSelf skill of those numbers.
//! \param skillId The id of the skill tree entry (a tier 4 id is T4_<type>).
//! \param rank The rank (ignored for the tier 4 skill).
//! \return The skill, nullptr when the entry is a passive or has no valid skill line. The caller owns the skill.
CreatureSkill* Creature::createTreeSkill(const std::string& skillId, uint32_t rank) const
{
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    std::string line;
    double manaCost = 0.0;
    std::vector<CreatureSkillTree::RankProperty> properties;
    const CreatureSkillTree::TierFourDef* tierFour = tree.findTierFourById(skillId);
    const CreatureSkillTree::SkillDef* def = tree.findSkill(skillId);
    if(tierFour != nullptr)
    {
        line = CreatureSkillTree::buildSkillLine(tierFour->mKind, tierFour->mValue, tierFour->mCooldown,
            tierFour->mDuration, tierFour->mRadius, tierFour->mRange, tierFour->mBaseLine);
        manaCost = tierFour->mMana.mValue;
        properties = tierFour->mProperties;
    }
    else if(def != nullptr && rank > 0 && !def->mValues.empty())
    {
        const size_t index = std::min(static_cast<size_t>(rank), def->mValues.size()) - 1;
        // The tree advantages of the worn weapon items strengthen the rank value (for RAISEDEAD the duration below)
        const double advantage = getTreeAdvantageFactor(skillId);
        // The weapon power strengthens the defense buffs of a tank and the auras and debuffs of a supporter
        const std::string& group = mDefinition->getSkillGroup();
        const double power = ItemAdvantages::weaponPowerScalesSkill(group, def->mKind) ? getWeaponPower() : 1.0;
        const std::string value = def->mKind == "RAISEDEAD" ? def->mValues[index] :
            ItemAdvantages::scaleRankValue(def->mKind, def->mValues[index], advantage * power);
        line = CreatureSkillTree::buildSkillLine(def->mKind, value, def->mCooldown, def->mDuration,
            def->mRadius, def->mRange, def->mBaseLine, def->mMinAllies);
        if(def->mKind == "RAISEDEAD" && advantage != 1.0)
            line = ItemAdvantages::scaleRaiseDeadDuration(line, advantage);
        if(index < def->mMana.size())
            manaCost = def->mMana[index];
        properties = CreatureSkillTree::propertiesAtRank(*def, rank);
        if(line.empty() && def->mKind.compare(0, TREE_KIND_PASSIVE.size(), TREE_KIND_PASSIVE) == 0)
        {
            for(std::vector<CreatureSkillTree::RankProperty>::const_iterator it = properties.begin();
                it != properties.end(); ++it)
            {
                if(it->mToken != TREE_PROPERTY_DEFENSE_BOOST || it->mValues.size() < 3)
                    continue;
                // "DefenseSelf cooldown warmup LevelMin EffectDuration PhyDef MagDef EleDef"; a tank's weapon power
                // strengthens the defence of its boost, never its duration
                const double defence = it->mValues[0] *
                    (ItemAdvantages::weaponPowerScalesSkill(group, "DEFENSE_BOOST") ? getWeaponPower() : 1.0);
                std::ostringstream boost;
                boost << "DefenseSelf " << it->mValues[2] << " 0 0 " << it->mValues[1] << " " << defence
                    << " " << defence << " " << defence;
                line = boost.str();
                manaCost = (it->mValues.size() > 3) ? it->mValues[3] : 0.0;
                break;
            }
        }
    }

    if(line.empty())
        return nullptr;

    std::istringstream lineStream(line);
    CreatureSkill* skill = CreatureSkillManager::load(lineStream);
    if(skill == nullptr)
    {
        OD_LOG_ERR("creature=" + getName() + ", cannot load the skill line of " + skillId + ": " + line);
        return nullptr;
    }

    skill->setTreeSkill(skillId, manaCost);
    skill->setTreeProperties(properties);
    return skill;
}

//! \brief Returns the heal amount of 100 percent of a heal skill: the MinHP of the type times the damage multiplier of
//! the Mana attribute level, times the weapon power of a healer or a tank.
double Creature::getHealBase() const
{
    // The weapon power of a healer (heals and shields) and of a tank (its self heals), plan DROP-ITEMS-ROSTER 11.3f
    return mDefinition->getMinHp() * CreatureProgression::damageMultiplierAt(getManaLevel()) *
        getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::heal);
}

//! \brief Returns the factor on the damage of a damage skill of the skill tree: the damage multiplier of the level, the
//! own MinHP divided by the calibration MinHP, the spell% and alldmg% passives and the weapon power of the damage groups.
//! The SkillDamageFactor of the type is applied by the skills themselves.
double Creature::getTreeSpellDamageFactor() const
{
    ConfigManager& config = ConfigManager::getSingleton();
    double factor = CreatureProgression::damageMultiplierAt(static_cast<double>(mLevel));
    if(config.getSkillSpellReferenceMinHP() > 0.0)
        factor *= mDefinition->getMinHp() / config.getSkillSpellReferenceMinHP();

    // The weapon power of the damage groups on all their damage skills, plan DROP-ITEMS-ROSTER 11.3f
    return factor * (1.0 + (getSkillPassive("spell%") + getSkillPassive("alldmg%")) / 100.0) *
        getWeaponPowerFor(ItemAdvantages::WeaponPowerUse::damageSkill);
}

//! \brief Arms the next melee blow against a creature to do its damage times the factor.
void Creature::armStrike(double factor)
{
    mStrikeMultiplier = factor;
}

//! \brief True while a melee blow is armed.
bool Creature::isStrikeArmed() const
{
    return mStrikeMultiplier > 1.0;
}

//! \brief Returns the factor of the armed melee blow and unarms it; 1 when none is armed.
double Creature::consumeStrikeMultiplier()
{
    const double factor = mStrikeMultiplier;
    mStrikeMultiplier = 1.0;
    return factor;
}

//! \brief Returns the own creatures (same seat, alive, on the map) within the radius in tiles, itself included.
//! \param radius The radius in tiles around the position of the creature.
std::vector<Creature*> Creature::getOwnCreaturesWithin(double radius) const
{
    std::vector<Creature*> found;
    if(getGameMap() == nullptr || getSeat() == nullptr || !getIsOnMap())
        return found;

    const std::vector<Creature*> mates = getGameMap()->getCreaturesBySeat(getSeat());
    for(Creature* mate : mates)
    {
        if(!mate->isAlive() || !mate->getIsOnMap())
            continue;

        const double dx = mate->getPosition().x - getPosition().x;
        const double dy = mate->getPosition().y - getPosition().y;
        if(dx * dx + dy * dy <= radius * radius)
            found.push_back(mate);
    }
    return found;
}

//! \brief True when a running effect of the creature was made by the skill or spell with the given source id.
//! \param sourceId The source id of the effect (the id of a skill tree entry).
bool Creature::hasActiveEffectSource(const std::string& sourceId) const
{
    for(const EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* effect = static_cast<const CreatureParticleEffect*>(entityEffect);
        if(effect->mEffect->getSourceId() == sourceId && effect->mEffect->getNbTurnsEffect() != 0.0)
            return true;
    }
    return false;
}

//! \brief Recomputes the strength modifier as the product of the factors of all running strength effects.
void Creature::updateStrengthModifier()
{
    double modifier = 1.0;
    for(std::map<const CreatureEffect*, double>::const_iterator it = mStrengthContributions.begin();
        it != mStrengthContributions.end(); ++it)
    {
        modifier *= it->second;
    }
    setStrengthModifier(modifier);
}

//! \brief Sets the factor of a running strength effect.
//! \param source The effect that holds the factor.
//! \param factor The damage factor of the effect.
void Creature::setStrengthContribution(const CreatureEffect* source, double factor)
{
    mStrengthContributions[source] = factor;
    updateStrengthModifier();
}

//! \brief Removes the factor of a strength effect that ended; the others stay.
void Creature::removeStrengthContribution(const CreatureEffect* source)
{
    mStrengthContributions.erase(source);
    updateStrengthModifier();
}

//! \brief Recomputes the speed modifier as the product of the factors of all running speed effects.
void Creature::updateSpeedModifier()
{
    double modifier = 1.0;
    for(std::map<const CreatureEffect*, double>::const_iterator it = mSpeedContributions.begin();
        it != mSpeedContributions.end(); ++it)
    {
        modifier *= it->second;
    }
    // Only a change is applied, so that a running effect does not refresh the speeds every turn
    if(modifier != mSpeedModifier)
        setMoveSpeedModifier(modifier);
}

//! \brief Sets the factor of a running speed effect; the speed modifier is the product of all factors.
//! \param source The effect that holds the factor.
//! \param factor The speed factor of the effect.
void Creature::setSpeedContribution(const CreatureEffect* source, double factor)
{
    mSpeedContributions[source] = factor;
    updateSpeedModifier();
}

//! \brief Removes the factor of a speed effect that ended; the others stay.
void Creature::removeSpeedContribution(const CreatureEffect* source)
{
    mSpeedContributions.erase(source);
    updateSpeedModifier();
}

//! \brief Recomputes the defense modifier as the sum of the bonuses of all running defense effects.
void Creature::updateDefenseModifier()
{
    double phy = 0.0;
    double mag = 0.0;
    double ele = 0.0;
    for(std::map<const CreatureEffect*, CreatureDefenseBonus>::const_iterator it = mDefenseContributions.begin();
        it != mDefenseContributions.end(); ++it)
    {
        phy += it->second.mPhy;
        mag += it->second.mMag;
        ele += it->second.mEle;
    }
    setDefenseModifier(phy, mag, ele);
}

//! \brief Sets the bonus of a running defense effect; the defense modifier is the sum of all bonuses.
//! \param source The effect that holds the bonus.
//! \param phy The bonus on the physical defense.
//! \param mag The bonus on the magical defense.
//! \param ele The bonus on the elemental defense.
void Creature::setDefenseContribution(const CreatureEffect* source, double phy, double mag, double ele)
{
    CreatureDefenseBonus& bonus = mDefenseContributions[source];
    bonus.mPhy = phy;
    bonus.mMag = mag;
    bonus.mEle = ele;
    updateDefenseModifier();
}

//! \brief Removes the bonus of a defense effect that ended; the others stay.
void Creature::removeDefenseContribution(const CreatureEffect* source)
{
    mDefenseContributions.erase(source);
    updateDefenseModifier();
}

//! \brief Collects the running effects of the role skills; a used up effect (no turns left) does not count.
std::vector<CreatureEffectCombat*> Creature::getRunningCombatEffects() const
{
    std::vector<CreatureEffectCombat*> effects;
    if(!getIsOnServerMap())
        return effects;

    for(EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        CreatureEffect* effect = static_cast<CreatureParticleEffect*>(entityEffect)->mEffect;
        if(effect->getNbTurnsEffect() <= 0.0)
            continue;

        CreatureEffectCombat* combat = dynamic_cast<CreatureEffectCombat*>(effect);
        if(combat != nullptr)
            effects.push_back(combat);
    }
    return effects;
}

//! \brief Collects the properties of the PASSIVE skills (and a PASSIVE tier 4 skill) at their ranks; the first skill
//! (in the order of the ids) that has a token wins.
void Creature::rebuildSkillProperties()
{
    mSkillProperties.clear();
    const CreatureSkillTree::SkillTreeConfig& tree = ConfigManager::getSingleton().getCreatureSkillTree();
    for(std::map<std::string, uint32_t>::const_iterator it = mSkillBuild.mRanks.begin();
        it != mSkillBuild.mRanks.end(); ++it)
    {
        if(it->second == 0)
            continue;

        std::vector<CreatureSkillTree::RankProperty> properties;
        const CreatureSkillTree::TierFourDef* tierFour = tree.findTierFourById(it->first);
        const CreatureSkillTree::SkillDef* def = tree.findSkill(it->first);
        if(tierFour != nullptr && tierFour->mKind.compare(0, TREE_KIND_PASSIVE.size(), TREE_KIND_PASSIVE) == 0)
            properties = tierFour->mProperties;
        else if(def != nullptr && def->mKind.compare(0, TREE_KIND_PASSIVE.size(), TREE_KIND_PASSIVE) == 0)
            properties = CreatureSkillTree::propertiesAtRank(*def, it->second);

        for(std::vector<CreatureSkillTree::RankProperty>::const_iterator property = properties.begin();
            property != properties.end(); ++property)
        {
            if(mSkillProperties.find(property->mToken) == mSkillProperties.end())
                mSkillProperties[property->mToken] = *property;
        }
    }
}

//! \brief Looks the property up among the properties of the passive skills.
bool Creature::findSkillProperty(const std::string& token, CreatureSkillTree::RankProperty& found) const
{
    std::map<std::string, CreatureSkillTree::RankProperty>::const_iterator it = mSkillProperties.find(token);
    if(it == mSkillProperties.end())
        return false;
    found = it->second;
    return true;
}

//! \brief True when a passive skill of the creature has the property.
bool Creature::hasSkillProperty(const std::string& token) const
{
    return mSkillProperties.find(token) != mSkillProperties.end();
}

//! \brief Returns a number of a property of the passive skills, the fallback when it is not there.
double Creature::getSkillPropertyValue(const std::string& token, size_t index, double fallback) const
{
    std::map<std::string, CreatureSkillTree::RankProperty>::const_iterator it = mSkillProperties.find(token);
    if(it == mSkillProperties.end() || index >= it->second.mValues.size())
        return fallback;
    return it->second.mValues[index];
}

//! \brief Remembers the key for the running fight; true when it was not used in it yet.
bool Creature::useOncePerFight(const std::string& key)
{
    if(std::find(mSkillOncePerFight.begin(), mSkillOncePerFight.end(), key) != mSkillOncePerFight.end())
        return false;
    mSkillOncePerFight.push_back(key);
    return true;
}

//! \brief Doubles the aura once per fight when the creature has AURA_DOUBLE; the doubled aura lasts the turns of the
//! property. Returns true when it doubled the aura.
bool Creature::applyAuraDouble(double& value, double& duration, bool factorValue)
{
    if(!hasSkillProperty("AURA_DOUBLE") || !useOncePerFight("AURA_DOUBLE"))
        return false;

    value = factorValue ? (1.0 + 2.0 * (value - 1.0)) : (2.0 * value);
    duration = getSkillPropertyValue("AURA_DOUBLE", 0, duration);
    return true;
}

//! \brief Waives the mana of the skill that is being cast when the target is below the share of FREE_ON_LOW.
void Creature::waiveSkillManaWhenLow(const Creature& target)
{
    if(!hasSkillProperty("FREE_ON_LOW") || target.getMaxHp() <= 0.0)
        return;
    if(target.getHP() / target.getMaxHp() < getSkillPropertyValue("FREE_ON_LOW", 0, 0.0))
        mSkillManaWaived = true;
}

//! \brief Adds turns that are taken off the cooldown of the skill that is being used.
void Creature::addSkillCooldownCut(double turns)
{
    if(turns > 0.0)
        mSkillCooldownCut += turns;
}

//! \brief Takes the turns off the cooldown of the skill of the skill tree with the id; while that skill is being used
//! (its shot exploded at once) the turns go to the cut it collects, which applySkillTimerProperties applies.
void Creature::cutTreeSkillCooldown(const std::string& treeSkillId, double turns)
{
    if(turns <= 0.0 || treeSkillId.empty())
        return;

    if(mSkillBeingUsed != nullptr && mSkillBeingUsed->getTreeSkillId() == treeSkillId)
    {
        addSkillCooldownCut(turns);
        return;
    }

    for(CreatureSkillData& skillData : mSkillData)
    {
        if(skillData.mSkill->getTreeSkillId() != treeSkillId)
            continue;

        skillData.mCooldown = std::max(0.0, skillData.mCooldown - turns);
        return;
    }
}

//! \brief The living, visible enemy creatures (other team) on the map within the radius of the position, nearest
//! first.
std::vector<Creature*> Creature::getEnemyCreaturesNear(const Ogre::Vector3& center, double radius) const
{
    std::vector<Creature*> found;
    if(getGameMap() == nullptr || getSeat() == nullptr || radius <= 0.0)
        return found;

    std::vector<std::pair<double, Creature*> > sorted;
    const std::vector<Creature*>& creatures = getGameMap()->getCreatures();
    for(Creature* other : creatures)
    {
        if(other == this || !other->isAlive() || !other->getIsOnMap() || other->getSeat() == nullptr)
            continue;
        if(getSeat()->isAlliedSeat(other->getSeat()) || other->isInvisible())
            continue;

        const double dx = other->getPosition().x - center.x;
        const double dy = other->getPosition().y - center.y;
        const double distanceSquared = dx * dx + dy * dy;
        if(distanceSquared <= radius * radius)
            sorted.push_back(std::make_pair(distanceSquared, other));
    }
    std::stable_sort(sorted.begin(), sorted.end(), compareSkillDistance);
    for(size_t i = 0; i < sorted.size(); ++i)
        found.push_back(sorted[i].second);
    return found;
}

//! \brief Counts the running effects with the name and the source id.
uint32_t Creature::countActiveEffects(const std::string& effectName, const std::string& sourceId) const
{
    uint32_t count = 0;
    for(const EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureEffect* effect = static_cast<const CreatureParticleEffect*>(entityEffect)->mEffect;
        if(effect->getEffectName() == effectName && effect->getSourceId() == sourceId &&
           effect->getNbTurnsEffect() > 0.0)
        {
            ++count;
        }
    }
    return count;
}

//! \brief The living enemy that taunts the creature with the most turns left, nullptr if none.
Creature* Creature::getTaunter() const
{
    Creature* taunter = nullptr;
    double turnsLeft = 0.0;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
    {
        if(effect->getTaunterName().empty() || effect->getNbTurnsEffect() <= turnsLeft)
            continue;

        Creature* tank = getGameMap()->getCreature(effect->getTaunterName());
        if(tank == nullptr || !tank->isAlive() || !tank->getIsOnMap() || tank->getSeat() == nullptr ||
           getSeat() == nullptr || getSeat()->isAlliedSeat(tank->getSeat()))
        {
            continue;
        }
        taunter = tank;
        turnsLeft = effect->getNbTurnsEffect();
    }
    return taunter;
}

//! \brief True while a running effect holds the creature in place.
bool Creature::isRooted() const
{
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
    {
        if(effect->isRooted())
            return true;
    }
    return false;
}

//! \brief True while a running effect makes the creature immune to control.
bool Creature::isControlImmune() const
{
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
    {
        if(effect->isControlImmune())
            return true;
    }
    return false;
}

//! \brief The product of the damage taken factors of the running effects.
double Creature::getSkillDamageTakenFactor() const
{
    double factor = 1.0;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
        factor *= effect->getDamageTakenFactor();
    return factor;
}

//! \brief The product of the damage dealt factors of the running effects.
double Creature::getSkillDamageDealtFactor() const
{
    double factor = 1.0;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
        factor *= effect->getDamageDealtFactor();
    return factor;
}

//! \brief The product of the heal factors of the running effects.
double Creature::getSkillHealReceivedFactor() const
{
    double factor = 1.0;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
        factor *= effect->getHealReceivedFactor();
    return factor;
}

//! \brief The product of the attack cooldown factors of the running effects.
double Creature::getSkillAttackCooldownFactor() const
{
    double factor = 1.0;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
        factor *= effect->getAttackCooldownFactor();
    return factor;
}

//! \brief The fighting own creature within the range with the lowest health share and no effect of the source.
Creature* Creature::findWeakestFightingAlly(double range, const std::string& sourceId, const std::string& effectName,
    bool includeSelf) const
{
    Creature* weakest = nullptr;
    double weakestShare = 0.0;
    const std::vector<Creature*> allies = getOwnCreaturesWithin(range);
    for(Creature* ally : allies)
    {
        if((ally == this && !includeSelf) || ally->getMaxHp() <= 0.0 ||
           !ally->isActionInList(CreatureActionType::fight))
        {
            continue;
        }
        if(!sourceId.empty() && ally->countActiveEffects(effectName, sourceId) > 0)
            continue;

        const double share = ally->getHP() / ally->getMaxHp();
        if(weakest != nullptr && share >= weakestShare)
            continue;
        weakest = ally;
        weakestShare = share;
    }
    return weakest;
}

//! \brief The own creature within the range with the lowest health share below the share.
Creature* Creature::findWeakestHurtAlly(double range, double belowShare) const
{
    Creature* weakest = nullptr;
    double weakestShare = belowShare;
    const std::vector<Creature*> allies = getOwnCreaturesWithin(range);
    for(Creature* ally : allies)
    {
        if(ally->getMaxHp() <= 0.0)
            continue;

        const double share = ally->getHP() / ally->getMaxHp();
        if(share >= weakestShare)
            continue;
        weakest = ally;
        weakestShare = share;
    }
    return weakest;
}

//! \brief Puts the absorb shield (and the defence of DEFENSE) of the skill on the target; the shield names this
//! creature as the caster of its heal on break, and the target is noted for the action aggro of the cast.
void Creature::giveSkillShield(Creature& target, const CreatureSkill& skill, double percent, double duration)
{
    const double absorb = percent / 100.0 * getHealBase();
    const double healOnBreak = skill.getPropertyValue("HEAL_ON_BREAK", 0, 0.0) / 100.0 * getHealBase();
    CreatureEffectShield* shield = new CreatureEffectShield(duration, absorb, skill.getPropertyValue("REFLECT", 0, 0.0),
        healOnBreak);
    if(skill.isTreeSkill())
        shield->setSourceId(skill.getTreeSkillId());
    // The heal on break is a heal of this creature: it can be critical and generates heal aggro (CR1, A3)
    shield->setCasterName(getName());
    target.addCreatureEffect(shield);
    // A3: the enemies in the fight of the shielded ally get the action aggro of the cast too
    noteSupportActionAlly(target);

    if(skill.hasProperty("DEFENSE"))
    {
        const double defense = skill.getPropertyValue("DEFENSE", 0, 0.0);
        CreatureEffectDefense* effect = new CreatureEffectDefense(duration, defense, defense, defense,
            "SpellCreatureDefense");
        if(skill.isTreeSkill())
            effect->setSourceId(skill.getTreeSkillId());
        target.addCreatureEffect(effect);
    }

    for(Tile* tile : target.getCoveredTiles())
    {
        Spell::fireSpellEffect(*tile, "Defense", "DefenseCast");
    }
}

//! \brief Puts the heal over time of the skill on the target; the target is noted for the action aggro of the cast.
void Creature::giveSkillHealOverTime(Creature& target, const CreatureSkill& skill, double percent, double duration)
{
    const double turns = std::max(1.0, duration);
    CreatureEffectHealOverTime* effect = new CreatureEffectHealOverTime(turns,
        percent / 100.0 * getHealBase() / turns, getName());
    if(skill.hasProperty("MORE_ON_LOW"))
    {
        effect->setMoreOnLow(skill.getPropertyValue("MORE_ON_LOW", 0, 1.0),
            skill.getPropertyValue("MORE_ON_LOW", 1, 0.0));
    }
    if(skill.hasProperty("BURST_ON_LOW"))
    {
        effect->setBurstOnLow(skill.getPropertyValue("BURST_ON_LOW", 0, 0.0) / 100.0 * getHealBase(),
            skill.getPropertyValue("BURST_ON_LOW", 1, 0.0));
    }
    if(skill.hasProperty("EXTEND_ON_HIT"))
        effect->setExtendOnHit(skill.getPropertyValue("EXTEND_ON_HIT", 0, 0.0));
    if(skill.isTreeSkill())
        effect->setSourceId(skill.getTreeSkillId());
    target.addCreatureEffect(effect);
    // A3: the enemies in the fight of the healed ally get the action aggro of the cast too
    noteSupportActionAlly(target);

    if(skill.hasProperty("CLEANSE") || skill.hasProperty("CLEANSE_ALL"))
        target.cleanseDamageOverTime(skill.hasProperty("CLEANSE_ALL"));

    for(Tile* tile : target.getCoveredTiles())
    {
        Spell::fireSpellEffect(*tile, "Heal", "HealCast");
    }
}

//! \brief Ends the running bleeding (role skill and item) and poison; with curses also the curses.
void Creature::cleanseDamageOverTime(bool curses)
{
    for(EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        CreatureParticleEffect* particle = static_cast<CreatureParticleEffect*>(entityEffect);
        bool cleanse = (particle->mEffect->getEffectName() == "Bleed");
        const CreatureEffectDamageOverTime* damage = dynamic_cast<const CreatureEffectDamageOverTime*>(particle->mEffect);
        if(damage != nullptr)
        {
            cleanse = (damage->getKind() == CreatureEffectDamageOverTime::KIND_BLEED) ||
                (damage->getKind() == CreatureEffectDamageOverTime::KIND_POISON) ||
                (curses && damage->getKind() == CreatureEffectDamageOverTime::KIND_CURSE);
        }
        if(!cleanse)
            continue;

        // The effect ends at the next upkeep of the effects
        particle->mEffect->mNbTurnsEffect = 0.0;
        particle->mNbTurnsEffect = 0;
        mNeedFireRefresh = true;
    }
}

//! \brief Copies the running damage over time of the attacker to the allies of the creature within the radius.
void Creature::spreadDamageOverTimeOf(const std::string& attackerName, double radius)
{
    if(radius <= 0.0)
        return;

    std::vector<const CreatureEffectDamageOverTime*> sources;
    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
    {
        const CreatureEffectDamageOverTime* damage = dynamic_cast<const CreatureEffectDamageOverTime*>(effect);
        if(damage != nullptr && damage->getAttackerName() == attackerName)
            sources.push_back(damage);
    }
    if(sources.empty())
        return;

    const std::vector<Creature*> allies = getOwnCreaturesWithin(radius);
    for(Creature* ally : allies)
    {
        if(ally == this)
            continue;
        for(const CreatureEffectDamageOverTime* damage : sources)
            ally->addCreatureEffect(damage->copyForSpread(0.0));
    }
}

//! \brief Lets every damage over time with a jump radius jump to the nearest ally within that radius (server side).
void Creature::spreadDamageOverTimeOnDeath()
{
    if(!getIsOnServerMap())
        return;

    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    for(CreatureEffectCombat* effect : effects)
    {
        const CreatureEffectDamageOverTime* damage = dynamic_cast<const CreatureEffectDamageOverTime*>(effect);
        if(damage == nullptr || damage->getSpreadRadius() <= 0.0)
            continue;

        Creature* nearest = nullptr;
        double nearestDistance = 0.0;
        const std::vector<Creature*> allies = getOwnCreaturesWithin(damage->getSpreadRadius());
        for(Creature* ally : allies)
        {
            if(ally == this)
                continue;
            const double distance = getPosition().squaredDistance(ally->getPosition());
            if(nearest != nullptr && distance >= nearestDistance)
                continue;
            nearest = ally;
            nearestDistance = distance;
        }
        if(nearest != nullptr)
            nearest->addCreatureEffect(damage->copyForSpread(damage->getSpreadRadius()));
    }
}

//! \brief True while a damage over time runs on the creature (role skills, item bleeding, burns).
bool Creature::hasDamageOverTime() const
{
    for(const EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureEffect* effect = static_cast<const CreatureParticleEffect*>(entityEffect)->mEffect;
        if(effect->getNbTurnsEffect() <= 0.0)
            continue;
        if(effect->getEffectName() == "DamageOverTime" || effect->getEffectName() == "Bleed" ||
           effect->getEffectName() == "Burn")
        {
            return true;
        }
    }
    return false;
}

//! \brief Moves mana from the target to the creature for MANA_DRAIN of the skill.
void Creature::drainSkillMana(Creature& target, double damageDone, const CreatureSkill& skill)
{
    if(!skill.hasProperty("MANA_DRAIN") || damageDone <= 0.0)
        return;

    const double amount = std::min(target.mMana, skill.getPropertyValue("MANA_DRAIN", 0, 0.0) * damageDone);
    if(amount <= 0.0)
        return;
    target.setCurrentMana(target.mMana - amount);
    setCurrentMana(mMana + amount);
}

//! \brief The product of the target bonuses of the rank properties that apply to the target.
double Creature::getSkillTargetDamageFactor(const Creature& target, const CreatureSkill* skill) const
{
    double factor = 1.0;
    if(hasSkillOrCreatureProperty(*this, skill, "EXECUTE") && target.getMaxHp() > 0.0 &&
       target.getHP() / target.getMaxHp() < skillOrCreatureProperty(*this, skill, "EXECUTE", 1, 0.0))
    {
        factor *= skillOrCreatureProperty(*this, skill, "EXECUTE", 0, 1.0);
    }
    if(hasSkillOrCreatureProperty(*this, skill, "BONUS_VS_DOT") && target.hasDamageOverTime())
        factor *= skillOrCreatureProperty(*this, skill, "BONUS_VS_DOT", 0, 1.0);
    if(hasSkillOrCreatureProperty(*this, skill, "BONUS_VS_SLOWED") && target.mSpeedModifier < 1.0)
        factor *= skillOrCreatureProperty(*this, skill, "BONUS_VS_SLOWED", 0, 1.0);
    if(hasSkillOrCreatureProperty(*this, skill, "BONUS_VS_FROZEN") && target.isFrozen())
        factor *= skillOrCreatureProperty(*this, skill, "BONUS_VS_FROZEN", 0, 1.0);
    if(hasSkillOrCreatureProperty(*this, skill, "BONUS_VS_FLEEING") && target.isActionInList(CreatureActionType::flee))
        factor *= skillOrCreatureProperty(*this, skill, "BONUS_VS_FLEEING", 0, 1.0);
    if(hasSkillOrCreatureProperty(*this, skill, "BONUS_VS_BACKLINE") && target.getDefinition() != nullptr)
    {
        // The healers and the ranged fighters stand behind the front (skill groups of the role system)
        const std::string& group = target.getDefinition()->getSkillGroup();
        if(group == "healer" || group == "marksman" || group == "mage")
            factor *= skillOrCreatureProperty(*this, skill, "BONUS_VS_BACKLINE", 0, 1.0);
    }
    return factor;
}

//! \brief Deals one blow of the melee line of the creature with the factor; the armed strike stays armed.
void Creature::skillMeleeBlow(Creature& target, double factor, bool canCrit, bool ko)
{
    const CreatureSkillMeleeFight* melee = nullptr;
    for(const CreatureSkillData& skillData : mSkillData)
    {
        melee = dynamic_cast<const CreatureSkillMeleeFight*>(skillData.mSkill);
        if(melee != nullptr && melee->canBeUsedBy(this))
            break;
        melee = nullptr;
    }
    if(melee == nullptr || target.getPositionTile() == nullptr || !target.isAlive())
        return;

    const double savedFactor = mStrikeMultiplier;
    const CreatureSkill* savedSkill = mStrikeSkill;
    mStrikeMultiplier = factor;
    mStrikeSkill = nullptr;
    mSkillCriticalBlocked = !canCrit;
    melee->tryUseFight(*getGameMap(), this, 1.0f, &target, target.getPositionTile(), ko, false);
    mSkillCriticalBlocked = false;
    mStrikeMultiplier = savedFactor;
    mStrikeSkill = savedSkill;
}

//! \brief Moves the target along the line from or to the creature until a wall or an impassable tile.
bool Creature::pushSkillTarget(Creature& target, double tiles, bool towards)
{
    Tile* startTile = target.getPositionTile();
    if(startTile == nullptr || tiles <= 0.0 || getGameMap() == nullptr)
        return false;

    Ogre::Vector3 direction = target.getPosition() - getPosition();
    direction.z = 0.0f;
    if(direction.squaredLength() < SKILL_MIN_PUSH_SQUARED_LENGTH)
        return false;

    const double distance = direction.length();
    direction.normalise();
    if(towards)
    {
        // A pulled creature stops in front of the creature
        direction = -direction;
        tiles = std::min(tiles, distance - 1.0);
        if(tiles <= 0.0)
            return false;
    }

    Tile* lastTile = startTile;
    const double moveTiles = tiles * ItemEffects::remainingFactor(target, "Brace");
    for(uint32_t i = 1; i <= moveTiles; ++i)
    {
        Ogre::Vector3 pos = target.getPosition() + (direction * static_cast<Ogre::Real>(i));
        Tile* tile = getGameMap()->getTile(Helper::round(pos.x), Helper::round(pos.y));
        if((tile == nullptr) || tile->isFullTile() || !target.canGoThroughTile(tile))
            break;
        lastTile = tile;
    }
    if(lastTile != startTile)
        target.teleportTo(lastTile);
    return true;
}

//! \brief Gives up the fight the creature runs now; the enemy it attacked by its aggro list drops to 0 on that list,
//! the other entries stay.
void Creature::loseSkillFightTarget()
{
    if(!mAggroTargetName.empty())
    {
        mAggroList.erase(mAggroTargetName);
        mAggroTargetName.clear();
    }
    if(!mActions.empty() && mActions.back()->getType() == CreatureActionType::fight)
        popAction();
}

//! \brief Adds the aggro of a living enemy creature to its entry; the fight of this creature goes on.
void Creature::addAggro(const Creature& source, double amount)
{
    if(!getIsOnServerMap() || (amount <= 0.0) || (&source == this) || !isAlive())
        return;

    if((getSeat() == nullptr) || (source.getSeat() == nullptr) || getSeat()->isAlliedSeat(source.getSeat()))
        return;

    if(!source.isAlive() || source.isKo())
        return;

    mAggroList[source.getName()] += amount;
    mAggroQuietSeconds = 0.0;
}

//! \brief AggroPerAction on the entry of the source.
void Creature::addActionAggro(const Creature& source)
{
    addAggro(source, AggroRules::actionAggro(false, getAggroSettings()));
}

//! \brief The aggro of the named enemy, 0 without an entry.
double Creature::getAggro(const std::string& creatureName) const
{
    std::map<std::string, double>::const_iterator it = mAggroList.find(creatureName);
    if(it == mAggroList.end())
        return 0.0;

    return it->second;
}

//! \brief Forgets every entry, the current target and the seconds without an enemy in sight.
void Creature::clearAggroList()
{
    mAggroList.clear();
    mAggroTargetName.clear();
    mAggroQuietSeconds = 0.0;
}

//! \brief Raises the entry of the tank to the highest aggro of the list plus AggroTauntBonus.
void Creature::addTauntAggro(const Creature& tank)
{
    double highest = 0.0;
    for(std::map<std::string, double>::const_iterator it = mAggroList.begin(); it != mAggroList.end(); ++it)
        highest = std::max(highest, it->second);

    const double own = getAggro(tank.getName());
    addAggro(tank, AggroRules::tauntAggro(own, highest, getAggroSettings()) - own);
}

//! \brief Adds the amount for this creature on the list of every enemy in the fight of this creature and the ally.
void Creature::addAggroOnEnemiesInFight(const Creature& ally, double amount)
{
    if(amount <= 0.0)
        return;

    const std::vector<Creature*> enemies = getEnemiesInFight(ally);
    for(Creature* enemy : enemies)
        enemy->addAggro(*this, amount);
}

//! \brief The living, not knocked out enemies on the map that are engaged with the side of the caster (this creature,
//! the ally and the members of their groups): the enemy has a creature of the side on its aggro list or as its
//! current target, sees one of them, is seen by one of them, or is on the aggro list of one of them.
std::vector<Creature*> Creature::getEnemiesInFight(const Creature& ally) const
{
    std::vector<Creature*> enemies;
    if(!getIsOnServerMap() || (getSeat() == nullptr))
        return enemies;

    // The side of the caster: the fight of a group is one fight (its end looks at the sight of the whole group)
    std::set<std::string> sideNames;
    sideNames.insert(getName());
    sideNames.insert(ally.getName());
    const CombatGroupManager& groups = getGameMap()->getCombatGroups();
    const CombatGroup* ownGroup = groups.getGroupOf(getName());
    if(ownGroup != nullptr)
        sideNames.insert(ownGroup->mMembers.begin(), ownGroup->mMembers.end());
    const CombatGroup* allyGroup = groups.getGroupOf(ally.getName());
    if(allyGroup != nullptr)
        sideNames.insert(allyGroup->mMembers.begin(), allyGroup->mMembers.end());

    // What the side does: whom it sees and whom it has on its aggro lists
    const std::vector<Creature*>& creatures = getGameMap()->getCreatures();
    std::set<const GameEntity*> sideEntities;
    std::set<const GameEntity*> seenBySide;
    std::set<std::string> onSideLists;
    for(Creature* creature : creatures)
    {
        if((sideNames.count(creature->getName()) == 0) || (creature->getSeat() == nullptr) ||
           !getSeat()->isAlliedSeat(creature->getSeat()))
            continue;

        sideEntities.insert(creature);
        // The enemies it saw in its last upkeep (the const accessor, no new search)
        const Creature* sideView = creature;
        const std::vector<GameEntity*>& seen = sideView->getVisibleEnemyObjects();
        seenBySide.insert(seen.begin(), seen.end());
        const std::map<std::string, double>& list = creature->getAggroList();
        for(std::map<std::string, double>::const_iterator it = list.begin(); it != list.end(); ++it)
        {
            if(it->second > 0.0)
                onSideLists.insert(it->first);
        }
    }

    for(Creature* creature : creatures)
    {
        if((creature == this) || (creature == &ally) || !creature->isAlive() || creature->isKo() ||
           !creature->getIsOnMap() || (creature->getSeat() == nullptr) || getSeat()->isAlliedSeat(creature->getSeat()))
            continue;

        bool engaged = (onSideLists.count(creature->getName()) > 0) || (seenBySide.count(creature) > 0) ||
            (sideNames.count(creature->getAggroTargetName()) > 0);
        const std::map<std::string, double>& list = creature->getAggroList();
        for(std::map<std::string, double>::const_iterator it = list.begin(); !engaged && (it != list.end()); ++it)
        {
            if((it->second > 0.0) && (sideNames.count(it->first) > 0))
                engaged = true;
        }
        // The creatures of the side it saw in its last upkeep
        const Creature* enemyView = creature;
        const std::vector<GameEntity*>& seen = enemyView->getVisibleEnemyObjects();
        for(std::vector<GameEntity*>::const_iterator it = seen.begin(); !engaged && (it != seen.end()); ++it)
        {
            if(sideEntities.count(*it) > 0)
                engaged = true;
        }
        if(engaged)
            enemies.push_back(creature);
    }
    return enemies;
}

//! \brief AggroPerAction for this creature once on the list of every enemy in its fight and in the fights of the
//! allies its support skill protected or strengthened; the noted allies are forgotten.
void Creature::addSupportActionAggro()
{
    std::vector<Creature*> enemies = getEnemiesInFight(*this);
    for(const std::string& allyName : mSupportActionAllies)
    {
        const Creature* ally = getGameMap()->getCreature(allyName);
        if((ally == nullptr) || (ally == this))
            continue;

        const std::vector<Creature*> allyEnemies = getEnemiesInFight(*ally);
        for(Creature* enemy : allyEnemies)
        {
            if(std::find(enemies.begin(), enemies.end(), enemy) == enemies.end())
                enemies.push_back(enemy);
        }
    }
    mSupportActionAllies.clear();

    const double amount = AggroRules::actionAggro(false, getAggroSettings());
    for(Creature* enemy : enemies)
        enemy->addAggro(*this, amount);
}

//! \brief Notes the ally once for the action aggro of the support skill used now.
void Creature::noteSupportActionAlly(const Creature& ally)
{
    if(std::find(mSupportActionAllies.begin(), mSupportActionAllies.end(), ally.getName()) == mSupportActionAllies.end())
        mSupportActionAllies.push_back(ally.getName());
}

//! \brief Rolls the critical heal of the caster, heals and gives the caster the heal aggro of the hit points healed.
double Creature::healFromCreature(Creature* caster, double amount, bool canCrit)
{
    if((amount <= 0.0) || !isAlive())
        return 0.0;

    bool critical = false;
    if((caster != nullptr) && canCrit && getIsOnServerMap())
    {
        critical = caster->rollCritical();
        if(critical)
            amount *= ConfigManager::getSingleton().getCritDamageMultiplier();
    }

    const double before = mHp;
    heal(amount);
    const double healed = std::max(0.0, mHp - before);
    if((caster != nullptr) && getIsOnServerMap() && (healed > 0.0))
        caster->addAggroOnEnemiesInFight(*this, AggroRules::healAggro(healed, critical, getAggroSettings()));
    return healed;
}

//! \brief Marks the next damage as a critical hit.
void Creature::markIncomingCritical()
{
    mIncomingCritical = true;
}

//! \brief Returns and resets the mark of a hit blocked by BLOCK.
bool Creature::consumeSkillBlocked()
{
    const bool blocked = mSkillBlockedHit;
    mSkillBlockedHit = false;
    return blocked;
}

//! \brief Ranged fighters, casters and healers fight at range (role from the skill group).
bool Creature::isRangedAttacker() const
{
    return AggroRules::isRangedRole(getGameMap()->getCombatGroups().getRole(*this));
}

//! \brief Erases the entry of this creature on every other aggro list and stops being anyone's current target.
void Creature::removeFromAggroLists()
{
    const std::vector<Creature*>& creatures = getGameMap()->getCreatures();
    for(Creature* creature : creatures)
    {
        if(creature == this)
            continue;

        creature->mAggroList.erase(getName());
        if(creature->mAggroTargetName == getName())
            creature->mAggroTargetName.clear();
    }
}

//! \brief The fight goes on while the creature sees a living enemy creature or its group is in a fight; after
//! AggroFightEndSeconds without, the aggro list drops to 0. Aggro does not fade with time.
void Creature::upkeepAggro()
{
    if(!getIsOnServerMap())
        return;

    if(mAggroList.empty())
    {
        mAggroQuietSeconds = 0.0;
        return;
    }

    bool enemyInSight = getGameMap()->getCombatGroups().isInFight(getName());
    for(GameEntity* entity : mVisibleEnemyObjects)
    {
        if(enemyInSight)
            break;

        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        const Creature* enemy = static_cast<const Creature*>(entity);
        if(enemy->isAlive() && !enemy->isKo())
            enemyInSight = true;
    }
    if(enemyInSight)
    {
        mAggroQuietSeconds = 0.0;
        return;
    }

    mAggroQuietSeconds += 1.0 / ODApplication::turnsPerSecond;
    if(!AggroRules::fightEnded(mAggroQuietSeconds, getAggroSettings()))
        return;

    OD_LOG_INF("creature=" + getName() + " ends its fight, its aggro list drops to 0");
    clearAggroList();
}

//! \brief Rolls the melee avoidance against an area skill when the creature has DODGE_AREA.
bool Creature::rollAreaDodge() const
{
    if(!hasSkillProperty("DODGE_AREA"))
        return false;
    return rollMeleeDefence(false) != DefenceChance::none;
}

//! \brief Lets the creature flee from the tile of the source for the turns.
void Creature::fleeFromSkill(const Creature& source, double turns)
{
    if(turns <= 0.0 || !isAlive() || isControlImmune() || source.getPositionTile() == nullptr)
        return;
    fleeFromTile(source.getPositionTile(), turns, true);
}

//! \brief Puts the burning zone of BURNING_GROUND around the tile; the zone is kept by the creature.
void Creature::addSkillBurningGround(const CreatureSkill& skill, Tile* tile)
{
    if(tile == nullptr || !skill.hasProperty("BURNING_GROUND"))
        return;

    const double damage = skill.getPropertyValue("BURNING_GROUND", 0, 0.0) * getTreeSpellDamageFactor();
    const double turns = skill.getPropertyValue("BURNING_GROUND", 1, 0.0);
    const double radius = skill.getPropertyValue("BURNING_GROUND", 2, 0.0);
    if(damage <= 0.0 || turns <= 0.0)
        return;

    addCreatureEffect(new CreatureEffectAreaDamage(turns, tile->getX(), tile->getY(), radius, damage, ""));
}

//! \brief Arms the next melee blow and remembers its skill.
void Creature::armStrike(double factor, const CreatureSkill* skill)
{
    mStrikeMultiplier = factor;
    mStrikeSkill = skill;
}

//! \brief Returns the skill of the armed blow and forgets it.
const CreatureSkill* Creature::consumeStrikeSkill()
{
    const CreatureSkill* skill = mStrikeSkill;
    mStrikeSkill = nullptr;
    return skill;
}

//! \brief Rolls the chance (percent, the rank value) of the PARRY_COUNTER skill of the creature.
bool Creature::rollSkillParry(const CreatureSkill*& parrySkill) const
{
    parrySkill = nullptr;
    if(!getIsOnServerMap() || !isAlive() || isKo() || isPossessed())
        return false;

    for(const CreatureSkill* skill : mTreeSkills)
    {
        const CreatureSkillRole* parry = dynamic_cast<const CreatureSkillRole*>(skill);
        if(parry == nullptr || skill->getSkillName() != "ParryCounter")
            continue;
        if(Random::Double(0.0, 100.0) >= parry->getValue())
            return false;
        parrySkill = skill;
        return true;
    }
    return false;
}

//! \brief True when the creature has CRIT_BEHIND and stands behind the facing of the target.
bool Creature::isSkillCriticalFromBehind(const Creature& target) const
{
    if(!hasSkillProperty("CRIT_BEHIND"))
        return false;

    Ogre::Vector3 facing = target.getWalkDirection();
    facing.z = 0.0f;
    Ogre::Vector3 toAttacker = getPosition() - target.getPosition();
    toAttacker.z = 0.0f;
    if(facing.squaredLength() < SKILL_MIN_DIRECTION_SQUARED_LENGTH ||
       toAttacker.squaredLength() < SKILL_MIN_DIRECTION_SQUARED_LENGTH)
    {
        return false;
    }
    return facing.dotProduct(toAttacker) < 0.0f;
}

//! \brief The rank properties after a melee blow (the counter strike plays the sound Combat/ParryCounter):
//! DODGE_HASTE, DODGE_COOLDOWN and DODGE_TAUNT_RESET of the target that
//! dodged, COUNTER and STUN of its parry skill, STAGGER, HASTE_ON_CRIT and SLOW_ON_CRIT of a critical hit, STUN,
//! KNOCK_DOWN and RESET_ON_KILL of the armed strike.
void Creature::onSkillMeleeResult(Creature& target, DefenceChance::Outcome defence, bool critical, double damageDone,
    const CreatureSkill* strikeSkill, const CreatureSkill* parrySkill)
{
    if(defence == DefenceChance::dodged)
    {
        ++target.mSkillDodgesInRow;
        const double haste = target.getSkillPropertyValue("DODGE_HASTE", 0, 0.0);
        const double cut = target.getSkillPropertyValue("DODGE_COOLDOWN", 0, 0.0);
        const double tauntDodges = target.getSkillPropertyValue("DODGE_TAUNT_RESET", 0, 0.0);
        const bool resetTaunt = (tauntDodges > 0.0) && (static_cast<double>(target.mSkillDodgesInRow) >= tauntDodges);
        for(CreatureSkillData& skillData : target.mSkillData)
        {
            if(haste > 0.0 && dynamic_cast<const CreatureSkillMeleeFight*>(skillData.mSkill) != nullptr)
                skillData.mCooldown -= haste;
            if(cut > 0.0)
                skillData.mCooldown -= cut;
            if(resetTaunt && skillData.mSkill->getSkillName() == "Taunt")
                skillData.mCooldown = 0.0;
        }
        if(resetTaunt)
            target.mSkillDodgesInRow = 0;
    }
    else if(defence == DefenceChance::none && damageDone > 0.0)
        target.mSkillDodgesInRow = 0;

    if(defence == DefenceChance::parried && parrySkill != nullptr && parrySkill->hasProperty("COUNTER") &&
       !sSkillCounterRunning && target.isAlive() && isAlive())
    {
        sSkillCounterRunning = true;
        // The counter strike of the parry skill has a sound of its own
        SoundEvents::fireAtCreature(target, "Combat/ParryCounter");
        target.skillMeleeBlow(*this, parrySkill->getPropertyValue("COUNTER", 0, 1.0), true, false);
        if(parrySkill->hasProperty("STUN") && isAlive() && !isControlImmune())
            stun(parrySkill->getPropertyValue("STUN", 0, 0.0));
        sSkillCounterRunning = false;
    }

    if(critical && damageDone > 0.0 && target.isAlive())
    {
        if(hasSkillProperty("STAGGER") && !target.isControlImmune())
            target.stun(getSkillPropertyValue("STAGGER", 0, 0.0));
        if(hasSkillProperty("HASTE_ON_CRIT"))
        {
            CreatureEffectSpeedChange* haste = new CreatureEffectSpeedChange(
                getSkillPropertyValue("HASTE_ON_CRIT", 1, 0.0), getSkillPropertyValue("HASTE_ON_CRIT", 0, 1.0), "");
            haste->setSourceId("skill:HASTE_ON_CRIT");
            addCreatureEffect(haste);
        }
        if(hasSkillProperty("SLOW_ON_CRIT"))
        {
            CreatureEffectSpeedChange* slow = new CreatureEffectSpeedChange(
                getSkillPropertyValue("SLOW_ON_CRIT", 1, 0.0), getSkillPropertyValue("SLOW_ON_CRIT", 0, 1.0),
                "SpellCreatureSlow");
            slow->setSourceId("skill:SLOW_ON_CRIT");
            target.addCreatureEffect(slow);
        }
    }

    if(strikeSkill != nullptr && defence == DefenceChance::none && damageDone > 0.0)
    {
        const double stunTurns = std::max(strikeSkill->getPropertyValue("STUN", 0, 0.0),
            strikeSkill->getPropertyValue("KNOCK_DOWN", 0, 0.0));
        if(stunTurns > 0.0 && target.isAlive() && !target.isControlImmune())
            target.stun(stunTurns);
        if(!target.isAlive() && strikeSkill->hasProperty("RESET_ON_KILL"))
        {
            for(CreatureSkillData& skillData : mSkillData)
            {
                if(skillData.mSkill == strikeSkill)
                    skillData.mCooldown = 0.0;
            }
        }
    }
}

//! \brief SLOW_ON_CRIT and PIERCE of the shooter after a critical shot of it hit the target.
void Creature::onSkillRangedCritical(Creature& target, double damageDone)
{
    if(hasSkillProperty("SLOW_ON_CRIT") && target.isAlive())
    {
        CreatureEffectSpeedChange* slow = new CreatureEffectSpeedChange(getSkillPropertyValue("SLOW_ON_CRIT", 1, 0.0),
            getSkillPropertyValue("SLOW_ON_CRIT", 0, 1.0), "SpellCreatureSlow");
        slow->setSourceId("skill:SLOW_ON_CRIT");
        target.addCreatureEffect(slow);
    }

    if(hasSkillProperty("PIERCE") && damageDone > 0.0)
    {
        // The shot goes through: the enemy nearest the target within the radius of the property takes the same damage
        const std::vector<Creature*> nearby = getEnemyCreaturesNear(target.getPosition(),
            getSkillPropertyValue("PIERCE", 0, 0.0));
        for(Creature* enemy : nearby)
        {
            if(enemy == &target)
                continue;
            enemy->takeDamage(this, damageDone, 0.0, 0.0, 0.0, enemy->getPositionTile(), false);
            break;
        }
    }
}

//! \brief Gives the creature the mana of MANA_REFUND for one tick of its heal over time.
void Creature::onSkillHealTick()
{
    if(hasSkillProperty("MANA_REFUND"))
        setCurrentMana(mMana + getSkillPropertyValue("MANA_REFUND", 0, 0.0));
}

//! \brief Gives the creature the mana of MANA_REFUND_ON_KILL for a kill by its damage over time.
void Creature::onSkillDamageOverTimeKill()
{
    if(hasSkillProperty("MANA_REFUND_ON_KILL"))
        setCurrentMana(mMana + getSkillPropertyValue("MANA_REFUND_ON_KILL", 0, 0.0));
}

//! \brief The damage factors of the effects, the block, the shields with their reflect, the rescue from a deadly blow
//! and the heals that a hit extends. The creature behind the damage is the attacker, or the shooter of a missile.
double Creature::applySkillDamageRules(GameEntity* attacker, double damage)
{
    if(damage <= 0.0 || !getIsOnServerMap())
        return damage;

    Creature* source = nullptr;
    if(attacker != nullptr && attacker->getObjectType() == GameEntityType::creature)
        source = static_cast<Creature*>(attacker);
    const MissileOneHit* shot = dynamic_cast<const MissileOneHit*>(attacker);
    if(source == nullptr && shot != nullptr && !shot->getShooterName().empty())
        source = getGameMap()->getCreature(shot->getShooterName());

    damage *= getSkillDamageTakenFactor();
    if(source != nullptr)
        damage *= source->getSkillDamageDealtFactor();

    // BLOCK: now and then a hit of a creature is blocked completely. A block is never critical; it is an action of
    // the creature and adds its aggro on the list of the attacker
    if(source != nullptr && hasSkillProperty("BLOCK") &&
       Random::Double(0.0, 100.0) < getSkillPropertyValue("BLOCK", 0, 0.0))
    {
        mSkillBlockedHit = true;
        source->addActionAggro(*this);
        return 0.0;
    }

    const std::vector<CreatureEffectCombat*> effects = getRunningCombatEffects();
    double reflected = 0.0;
    for(CreatureEffectCombat* effect : effects)
    {
        CreatureEffectShield* shield = dynamic_cast<CreatureEffectShield*>(effect);
        if(shield == nullptr || damage <= 0.0)
            continue;
        double absorbed = 0.0;
        damage = shield->absorbDamage(*this, damage, absorbed);
        reflected += absorbed * shield->getReflectShare();
    }
    // REFLECT of a passive: a share of the damage that gets through goes back as well
    reflected += damage * getSkillPropertyValue("REFLECT", 0, 0.0);
    if(source != nullptr && source != this && reflected > 0.0 && !sSkillReflectRunning)
    {
        sSkillReflectRunning = true;
        source->takeDamage(this, reflected, 0.0, 0.0, 0.0, source->getPositionTile(), false);
        sSkillReflectRunning = false;
    }

    if(damage <= 0.0)
        return 0.0;

    for(CreatureEffectCombat* effect : effects)
    {
        CreatureEffectHealOverTime* heal = dynamic_cast<CreatureEffectHealOverTime*>(effect);
        if(heal != nullptr)
            heal->notifyHit();
    }

    // SURVIVE_DEADLY: a protection of an ally's heal, else once per fight the passive, keeps the creature alive
    if(mHp > 0.0 && damage >= mHp)
    {
        double keep = 0.0;
        for(CreatureEffectCombat* effect : effects)
        {
            if(effect->consumeSurviveDeadly())
            {
                keep = 1.0;
                break;
            }
        }
        if(keep <= 0.0 && hasSkillProperty("SURVIVE_DEADLY") && useOncePerFight("SURVIVE_DEADLY"))
            keep = std::max(1.0, getSkillPropertyValue("SURVIVE_DEADLY", 0, 0.0) * mMaxHP);
        if(keep > 0.0)
            damage = std::max(0.0, mHp - std::min(mHp, keep));
    }
    return damage;
}

//! \brief DASH (once per fight a speed burst: factor, turns) and CHASE (faster while an enemy in sight flees: factor)
//! of the creature while it fights. A fight of the skill tree lasts while the creature has a fight action: without
//! one the "once per fight" properties and the dodges in a row start again.
void Creature::upkeepSkillMovement()
{
    if(!isActionInList(CreatureActionType::fight))
    {
        mSkillOncePerFight.clear();
        mSkillDodgesInRow = 0;
        return;
    }

    if(hasSkillProperty("DASH") && useOncePerFight("DASH"))
    {
        CreatureEffectSpeedChange* dash = new CreatureEffectSpeedChange(getSkillPropertyValue("DASH", 1, 0.0),
            getSkillPropertyValue("DASH", 0, 1.0), "");
        dash->setSourceId("skill:DASH");
        addCreatureEffect(dash);
    }

    if(!hasSkillProperty("CHASE"))
        return;
    for(GameEntity* entity : mVisibleEnemyObjects)
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;
        const Creature* enemy = static_cast<const Creature*>(entity);
        if(!enemy->isAlive() || !enemy->isActionInList(CreatureActionType::flee))
            continue;
        // One turn at a time; the same source only refreshes the running burst
        CreatureEffectSpeedChange* chase = new CreatureEffectSpeedChange(1.0, getSkillPropertyValue("CHASE", 0, 1.0),
            "");
        chase->setSourceId("skill:CHASE");
        addCreatureEffect(chase);
        return;
    }
}

//! \brief Writes the skill state (template, ranks, seed, generator state, reset counters) for clients.
void Creature::exportSkillBuildToPacket(ODPacket& os) const
{
    os << mSkillBuild.mTemplate;
    os << mSkillBuild.mSeed;
    os << mSkillBuild.mRngState;
    os << mSkillBuild.mPickCursor;
    os << mSkillBuild.mChickens;
    os << mSkillBuild.mRespecWindow;
    os << static_cast<uint32_t>(mSkillBuild.mRanks.size());
    for(std::map<std::string, uint32_t>::const_iterator it = mSkillBuild.mRanks.begin();
        it != mSkillBuild.mRanks.end(); ++it)
    {
        os << it->first;
        os << it->second;
    }
}

//! \brief Reads the skill state written by exportSkillBuildToPacket. A short packet leaves the state empty.
void Creature::importSkillBuildFromPacket(ODPacket& is)
{
    CreatureSkillTree::SkillBuild build;
    uint32_t nbRanks = 0;
    if(!(is >> build.mTemplate >> build.mSeed >> build.mRngState >> build.mPickCursor >> build.mChickens >>
         build.mRespecWindow >> nbRanks))
    {
        OD_LOG_ERR("creature=" + getName() + ", short skill state in packet");
        return;
    }

    for(uint32_t i = 0; i < nbRanks; ++i)
    {
        std::string skillId;
        uint32_t rank = 0;
        if(!(is >> skillId >> rank))
        {
            OD_LOG_ERR("creature=" + getName() + ", short skill ranks in packet");
            return;
        }
        build.mRanks[skillId] = rank;
    }

    mSkillBuild = build;
}

//! \brief Returns the size of the mana pool: Mana attribute (with equipment) x ManaPerPoint of the type, times
//! 1 + MaxMana% / 100 of the items (the creature advantage of the healer and supporter weapons).
double Creature::getMaxMana() const
{
    return std::max(0.0, getMana() * mDefinition->getManaPerPoint() * getPotionFactor("MaxManaChange") *
        (1.0 + getItemBonus("MaxMana%") / 100.0));
}

//! \brief Returns the mana the creature has right now (0 .. getMaxMana()).
double Creature::getCurrentMana() const
{
    return mMana;
}

//! \brief Sets the current mana, clamped to 0 .. getMaxMana(), and tells the clients when the mana ring changes.
//! \param mana The new current mana.
void Creature::setCurrentMana(double mana)
{
    const double maxMana = getMaxMana();
    mMana = std::max(0.0, std::min(mana, maxMana));

    if(!getIsOnServerMap())
        return;

    const uint32_t step = manaRingStep(mMana, maxMana);
    if(step != mManaRingStepNotified)
    {
        mManaRingStepNotified = step;
        mNeedFireRefresh = true;
    }
}

//! \brief Returns a mana cost after the manacost% passives: baseCost x (1 - manacost% / 100), never below 0.
//! \param baseCost The cost before the passives.
double Creature::getManaCost(double baseCost) const
{
    const double factor = std::max(0.0, 1.0 - getSkillPassive("manacost%") / 100.0);
    return std::max(0.0, baseCost) * factor;
}

//! \brief Returns the mana the skill costs this creature now: the rank cost of a skill of the skill tree, the shot cost
//! of a caster's (mage, healer or supporter group) first MissileLaunch or of a second MissileLaunch line like the
//! Dragon's (all with manacost%), the ManaCost of an ability line of a boss, 0 for
//! every free attack (Melee, the first MissileLaunch of a creature with a bow and the first MissileLaunch
//! of the marksman group, the ranged fighters with weapons). FREE_AREA_CAST and MANA_DISCOUNT of the passives lower
//! the cost of skill tree skills.
//! \param skill The skill or attack line to price.
double Creature::getSkillManaCost(const CreatureSkill& skill) const
{
    // A skill of the skill tree costs its rank cost, whatever its kind (also a MissileLaunch or Grenade). The rank
    // properties of the passives: FREE_AREA_CAST makes the area skills free, MANA_DISCOUNT takes its share off the
    // single target spells.
    if(skill.isTreeSkill())
    {
        if(hasSkillProperty("FREE_AREA_CAST") && isAreaSkill(skill))
            return 0.0;
        double cost = getManaCost(skill.getTreeManaCost());
        if(isSingleTargetSpell(skill))
            cost *= std::max(0.0, 1.0 - getSkillPropertyValue("MANA_DISCOUNT", 0, 0.0));
        return cost;
    }

    // An ability of a boss costs the mana of its own line
    if(skill.getLineManaCost() > 0.0)
        return skill.getLineManaCost();

    // Only the MissileLaunch attack lines cost mana per shot; Melee and the weapon shots of the first line are free
    if(skill.getSkillName() != "MissileLaunch")
        return 0.0;

    // The first line of a creature with a bow and of a marksman (the ranged fighters with weapons, who
    // shoot without mana like the bow) is a free weapon shot
    const bool firstAttack = mDefinition->isFirstAttackSkill(&skill);
    if(firstAttack && (carriesBow() || mDefinition->getSkillGroup() == "marksman"))
        return 0.0;

    // The shot of a caster costs the caster rate. A type with a skill group is
    // told by its group, because a level file may list the Dragon's spell shot before its melee line; a type
    // without a group is told by the line order: the first attack line is the spell shot. The casters are the
    // spell-shooting groups that replaced the caster group: mage, healer and supporter.
    const std::string& group = mDefinition->getSkillGroup();
    bool casterShot = firstAttack;
    if(group != "none")
        casterShot = (group == "mage" || group == "healer" || group == "supporter");

    if(casterShot)
        return getManaCost(ConfigManager::getSingleton().getManaPerCasterShot());

    return getManaCost(ConfigManager::getSingleton().getManaPerDragonSecondShot());
}

//! \brief Returns true if the current mana covers the cost of the skill (a free skill is always affordable); for a
//! boss the mana of its keeper.
//! \param skill The skill or attack line to check.
bool Creature::hasManaFor(const CreatureSkill& skill) const
{
    // A boss has no mana of its own: its keeper pays its abilities
    if(mDefinition->isBoss() && (getSeat() != nullptr))
        return BossRules::keeperCanPay(getSeat()->getMana(), getSkillManaCost(skill));

    return mMana >= getSkillManaCost(skill);
}

//! \brief Subtracts the mana cost of the skill (a boss: from the mana of its keeper); called when the skill or shot
//! starts.
//! \param skill The skill or attack line that starts.
void Creature::payManaFor(const CreatureSkill& skill)
{
    // A skill whose mana a rank property waived (FREE_ON_LOW, FREE_ON_DEBUFFED) costs nothing this time
    if(mSkillManaWaived)
    {
        mSkillManaWaived = false;
        return;
    }

    const double cost = getSkillManaCost(skill);
    if(cost <= 0.0)
        return;

    // A boss has no mana of its own: its keeper pays its abilities
    if(mDefinition->isBoss() && (getSeat() != nullptr))
    {
        getSeat()->takeMana(cost);
        return;
    }

    setCurrentMana(mMana - cost);
}

//! \brief Adds one turn of mana regeneration: max mana / (ManaRefillSeconds x turns per second), capped at max; in a
//! fight times the MANA_REGEN property of the passives.
void Creature::regenerateMana()
{
    const double maxMana = getMaxMana();
    if(mMana >= maxMana)
    {
        // The pool may have shrunk (equipment removed): the mana above the new size is lost
        if(mMana > maxMana)
            setCurrentMana(maxMana);
        return;
    }

    const double refillTurns = ConfigManager::getSingleton().getManaRefillSeconds() * ODApplication::turnsPerSecond;
    if(refillTurns <= 0.0)
    {
        setCurrentMana(maxMana);
        return;
    }

    const double itemFactor = 1.0 + (getItemEffect("Focus") + getItemEffect("ManaSpring")) / 100.0;
    // Rank property MANA_REGEN of a passive: the mana returns its factor times faster during fights
    const double skillFactor = isActionInList(CreatureActionType::fight) ?
        getSkillPropertyValue("MANA_REGEN", 0, 1.0) : 1.0;
    setCurrentMana(mMana + maxMana / refillTurns * itemFactor * getPotionFactor("ManaRegenChange") * skillFactor);
}

double Creature::getPhysicalDefense() const
{
    double defense = mPhysicalDefense;
    if (mWeaponL != nullptr)
        defense += mWeaponL->getPhysicalDefense();
    if (mWeaponR != nullptr)
        defense += mWeaponR->getPhysicalDefense();

    return std::max(0.0, defense * getItemDefenseFactor() + getRelationshipCombatModifier());
}

double Creature::getMagicalDefense() const
{
    double defense = mMagicalDefense;
    if (mWeaponL != nullptr)
        defense += mWeaponL->getMagicalDefense();
    if (mWeaponR != nullptr)
        defense += mWeaponR->getMagicalDefense();

    return std::max(0.0, defense * getItemDefenseFactor() * (1.0 + getItemEffect("SpellWard") / 100.0) + getRelationshipCombatModifier());
}

double Creature::getElementDefense() const
{
    double defense = mElementDefense;
    if (mWeaponL != nullptr)
        defense += mWeaponL->getElementDefense();
    if (mWeaponR != nullptr)
        defense += mWeaponR->getElementDefense();

    return std::max(0.0, defense * getItemDefenseFactor() * (1.0 + getItemEffect("FireWard") / 100.0) + getRelationshipCombatModifier());
}

//! \brief Raises the level as long as the experience reaches the next level; every new level plays the level-up sound of
//! the class. A boss never rises: it keeps the level of the level file.
void Creature::checkLevelUp()
{
    if(!BossRules::gainsExperience(mDefinition->isBoss()))
    {
        mExp = 0.0;
        return;
    }

    while(getLevel() < MAX_LEVEL)
    {
        const double newXP = mDefinition->getXPNeededWhenLevel(getLevel());
        if(!std::isfinite(newXP) || newXP <= 0.0)
        {
            OD_LOG_ERR("creature=" + getName() + ", newXP=" + Helper::toString(newXP));
            return;
        }
        if(mExp < newXP)
            return;

        const double remainingXP = mExp - newXP;
        setLevel(mLevel + 1);
        mExp = remainingXP;
        fireCreatureVoice(CreatureVoice::LevelUp);
    }
    mExp = 0.0;
}

//! \brief Writes changing creature data with public hands and owner-only private item slots; the Invisibility
//! spell state follows the chicken state.
void Creature::exportToPacketForUpdate(ODPacket& os, Seat* seat) 
{
    MovableGameEntity::exportToPacketForUpdate(os, seat);

    int seatId = getSeat()->getId();
    os << mLevel;
    os << seatId;
    os << mOverlayHealthValue;

    // Only allied players should see creature mood (except some states)
    uint32_t moodValue = 0;
    if(seat->isAlliedSeat(getSeat()))
        moodValue = mOverlayMoodValue;
    else if(mSeatPrison != nullptr)
    {
        if(mSeatPrison->isAlliedSeat(seat))
            moodValue = mOverlayMoodValue & CreatureMoodValues::MoodPrisonFiltersPrisonAllies;
        else
            moodValue = mOverlayMoodValue & CreatureMoodValues::MoodPrisonFiltersAllPlayers;
    }

    os << moodValue;
    os << getMoveSpeedGround();
    os << getMoveSpeedWater();
    os << getMoveSpeedLava();
    os << mSpeedModifier;

    int seatPrisonId = -1;
    if(mSeatPrison != nullptr)
        seatPrisonId = mSeatPrison->getId();

    os << seatPrisonId;
    os << isHexenHen();
    // The Invisibility spell (only the own keeper and his allies get the creature while it runs)
    os << isSpellInvisible();
    exportMoodToPacket(os, seat);
    exportActivityToPacket(os, seat);
    exportProgressToPacket(os, seat);
    // Current mana, next to the health value (the maximum follows from type, level and equipment)
    os << mMana;
    // The skill state and carried gold are followed by the visible item slots and active owner contributions, then
    // the needs (urge and creature dirt) as the last fields, followed by the thirst state: only the own seat sees
    // them, every other seat gets 0 for all. The final two fields are public corpse phase counters.
    exportSkillBuildToPacket(os);
    os << mGoldCarried;
    exportItemsToPacket(os, seat);
    os << (seat == getSeat() ? mInfirmaryMood : 0.0);
    if(seat == getSeat())
    {
        os << mUrge;
        os << mCreatureDirt;
        exportThirstStateToPacket(os);
        exportSpaStateToPacket(os);
    }
    else
    {
        os << 0.0;
        os << 0.0;
        // The thirst state of other seats is not sent: every value is 0 (the lava spa state follows the tavern fields)
        os << 0.0;
        os << 0.0;
        os << 0.0;
        os << 0.0;
        os << 0.0;
        os << 0.0;
    }
    exportMoodEffectsToPacket(os, seat);
    os << mCorpseTurns << mDecayTurns;
    os << mGhostBackpack << mGhostBeamTarget << mGhostBoxMode << mGhostThrowTarget << mGhostThrowTurns;
    // The stolen part of the carried gold sizes the thief sack; the live drag worker follows it.
    os << mGoldStolen;
    os << mDragWorkerName;
}

//! \brief Writes the thirst state to a packet: thirst, tavern mood, drunkenness and the turns of the hangover.
void Creature::exportThirstStateToPacket(ODPacket& os) const
{
    os << mThirst;
    os << mTavernMood;
    os << mDrunk;
    os << mHangoverTurns;
}

//! \brief Writes the lava spa state to a packet: the spa mood and the turns of the relaxation.
void Creature::exportSpaStateToPacket(ODPacket& os) const
{
    os << mSpaMood;
    os << mRelaxTurns;
}

//! \brief Writes the running mood effects to a packet. Only the keeper of the creature gets them, for every other seat
//! the list is empty.
void Creature::exportMoodEffectsToPacket(ODPacket& os, const Seat* seat) const
{
    if(seat != getSeat())
    {
        os << static_cast<uint32_t>(0);
        return;
    }

    os << static_cast<uint32_t>(mMoodEffects.size());
    for(const CreatureMoodEffect& effect : mMoodEffects)
        os << effect.mName << effect.mStrength << effect.mTurnsLeft;
}

//! \brief Reads the running mood effects written by exportMoodEffectsToPacket.
void Creature::importMoodEffectsFromPacket(ODPacket& is)
{
    mMoodEffects.clear();
    uint32_t nbEffects = 0;
    OD_ASSERT_TRUE(is >> nbEffects);
    for(uint32_t ii = 0; ii < nbEffects; ++ii)
    {
        CreatureMoodEffect effect;
        OD_ASSERT_TRUE(is >> effect.mName >> effect.mStrength >> effect.mTurnsLeft);
        if(ii < MOOD_SAVE_MAX_ITEMS)
            mMoodEffects.push_back(effect);
    }
}

//! \brief Reads the thirst state written by exportThirstStateToPacket.
void Creature::importThirstStateFromPacket(ODPacket& is)
{
    OD_ASSERT_TRUE(is >> mThirst);
    OD_ASSERT_TRUE(is >> mTavernMood);
    OD_ASSERT_TRUE(is >> mDrunk);
    OD_ASSERT_TRUE(is >> mHangoverTurns);
}

//! \brief Reads the lava spa state written by exportSpaStateToPacket.
void Creature::importSpaStateFromPacket(ODPacket& is)
{
    OD_ASSERT_TRUE(is >> mSpaMood);
    OD_ASSERT_TRUE(is >> mRelaxTurns);
}

//! \brief Reads the changing creature data sent by the server, the skill state last, and refreshes equipment
//! presentation and the half transparent look of the Invisibility spell.
void Creature::updateFromPacket(ODPacket& is)
{
    // What changed in this update can become a post of the feed. The state is only copied
    // for creatures of the local player while the feed is running.
    const bool postSource = isSocialFeedSource();
    social::CreatureSnapshot socialBefore;
    if(postSource)
        fillSocialSnapshot(socialBefore);
    const bool wasStaggering = isStaggering();
    const bool hadHangover = (mHangoverTurns > 0.0);

    MovableGameEntity::updateFromPacket(is);

    int seatId;
    unsigned int oldLevel = mLevel;
    uint32_t oldMoodValue = mOverlayMoodValue;
    uint32_t oldHealthValue = mOverlayHealthValue;
    Seat* oldSeat = getSeat();
    Seat* oldSeatPrison = mSeatPrison;
    OD_ASSERT_TRUE(is >> mLevel);
    OD_ASSERT_TRUE(is >> seatId);
    OD_ASSERT_TRUE(is >> mOverlayHealthValue);
    OD_ASSERT_TRUE(is >> mOverlayMoodValue);
    OD_ASSERT_TRUE(is >> mGroundSpeed);
    OD_ASSERT_TRUE(is >> mWaterSpeed);
    OD_ASSERT_TRUE(is >> mLavaSpeed);
    OD_ASSERT_TRUE(is >> mSpeedModifier);

    // A creature that walks changes between the walk clip and the hurt walk clip when it becomes badly hurt or
    // recovers (the clip is chosen in RenderManager::rrSetObjectAnimationState)
    if(!getIsOnServerMap() && getIsOnMap() && (getAnimationStateName() == EntityAnimation::walk_anim) &&
       (isLowHealthWalkStage(oldHealthValue) != isLowHealthWalking()))
    {
        RenderManager::getSingleton().rrSetObjectAnimationState(this, EntityAnimation::walk_anim, true);
    }

    // We do not scale the creature if it is picked up (because it is already not at its normal size). It will be
    // resized anyway when dropped
    if(getIsOnMap())
        RenderManager::getSingleton().rrScaleCreature(*this);

    if(getSeat()->getId() != seatId)
    {
        Seat* seat = getGameMap()->getSeatById(seatId);
        if(seat == nullptr)
        {
            OD_LOG_ERR("Creature " + getName() + ", wrong seatId=" + Helper::toString(seatId));
        }
        else
        {
            Seat* oldSeat = getSeat();
            setSeat(seat);
            social::PostLog::getSingleton().rosterChanged();
            // A creature that joins the local keeper from another seat was converted
            Player* localPlayer = getGameMap()->getLocalPlayer();
            if(getGameMap()->isRelationshipsEnabled() && (oldSeat != nullptr) && !oldSeat->isRogueSeat()
               && (localPlayer != nullptr) && (seat == localPlayer->getSeat()))
            {
                socialEvent(social::PostCategory::Converted);
            }
        }
    }

    OD_ASSERT_TRUE(is >> seatId);
    if(seatId == -1)
        mSeatPrison = nullptr;
    else
    {
        mSeatPrison = getGameMap()->getSeatById(seatId);
        if(mSeatPrison == nullptr)
        {
            OD_LOG_ERR("Creature " + getName() + ", wrong seatId=" + Helper::toString(seatId));
        }
    }

    OD_ASSERT_TRUE(is >> mIsHexenHen);
    updateHexenHenMesh();
    OD_ASSERT_TRUE(is >> mSpellInvisible);

    importMoodFromPacket(is);
    importActivityFromPacket(is);
    importProgressFromPacket(is);
    OD_ASSERT_TRUE(is >> mMana);
    importSkillBuildFromPacket(is);
    OD_ASSERT_TRUE(is >> mGoldCarried);
    OD_ASSERT_TRUE(importItemsFromPacket(is));
    OD_ASSERT_TRUE(is >> mInfirmaryMood);
    OD_ASSERT_TRUE(is >> mUrge);
    OD_ASSERT_TRUE(is >> mCreatureDirt);
    importThirstStateFromPacket(is);
    importSpaStateFromPacket(is);
    importMoodEffectsFromPacket(is);
    OD_ASSERT_TRUE(is >> mCorpseTurns >> mDecayTurns);
    OD_ASSERT_TRUE(is >> mGhostBackpack >> mGhostBeamTarget >> mGhostBoxMode >> mGhostThrowTarget >> mGhostThrowTurns);
    mGhostThrowClientTurns=mGhostThrowTurns;
    OD_ASSERT_TRUE(is >> mGoldStolen);
    OD_ASSERT_TRUE(is >> mDragWorkerName);
    clampGoldStolen();
    // The thief sack follows the gold carried; the creature mesh may not exist yet
    RenderManager::getSingleton().rrRefreshCreatureGoldSack(this);
    // The body is half transparent while the Invisibility spell hides the creature from its enemies
    updateSpellInvisibleLook();

    if(postSource)
    {
        social::CreatureSnapshot socialAfter;
        fillSocialSnapshot(socialAfter);
        social::CreaturePosts::reportUpdate(getGameMap()->getTurnNumber(), getName(),
            getDefinition()->getClassName(), getDefinition()->isWorker(), socialBefore, socialAfter);
        if(!socialAfter.mFilthyRoom.empty() && (socialAfter.mFilthyRoom != socialBefore.mFilthyRoom))
            socialFilthyRoom(socialAfter.mFilthyRoom);

        // The creature began to stagger (first time of a drunk episode) or woke up with a hangover
        if(!wasStaggering && isStaggering())
        {
            socialEvent(social::PostCategory::Drunk);
            if(CreatureReactions::getSingletonPtr() != nullptr)
                CreatureReactions::getSingleton().trigger(this, "Drunk");
        }
        if(!hadHangover && (mHangoverTurns > 0.0))
        {
            socialEvent(social::PostCategory::Hungover);
            if(CreatureReactions::getSingletonPtr() != nullptr)
                CreatureReactions::getSingleton().trigger(this, "Hangover");
        }
    }

    // Level up and payday are shown as cosmetic reactions of the creature
    if(CreatureReactions::getSingletonPtr() != nullptr)
        CreatureReactions::getSingleton().noteCreatureUpdate(this, oldLevel, oldMoodValue, oldHealthValue, oldSeat, oldSeatPrison);
}

bool Creature::isSocialFeedSource() const
{
    if(!social::PostLog::getSingleton().isActive() || getIsOnServerMap())
        return false;

    Player* localPlayer = getGameMap()->getLocalPlayer();
    return (localPlayer != nullptr) && (getSeat() == localPlayer->getSeat());
}

//! \brief Dirt stage from which a creature's room is filthy (the post "filthy room").
static const uint32_t FILTHY_ROOM_DIRT_STAGE = 3;

//! \brief The dirt stage of a room as the client knows it. The tiles of the client map carry no dirt value; the server
//! tells the dirt stage of every room in sight in the tile dirt cosmetic event, which the room ambience keeps.
//! \param room The room to ask.
//! \return The stage (1 - 3), 0 if the server has not told it (yet).
static uint32_t getClientRoomDirtStage(const Room& room)
{
    if(RoomAmbience::getSingletonPtr() == nullptr)
        return 0;

    return RoomAmbience::getSingleton().getRoomDirtStage(room.getName());
}

void Creature::fillSocialSnapshot(social::CreatureSnapshot& snapshot) const
{
    snapshot.mLevel = mLevel;
    snapshot.mHealthStage = mOverlayHealthValue;
    snapshot.mMoodBits = mOverlayMoodValue;
    snapshot.mMoodLevel = mMoodValue;
    snapshot.mActivity = mActivity;

    // The filthy room the creature stands in (the client map has no tile dirt: the room stage comes from the cosmetic dirt event)
    snapshot.mFilthyRoom.clear();
    const Tile* tile = getPositionTile();
    const Room* room = (tile == nullptr) ? nullptr : tile->getCoveringRoom();
    if((room != nullptr) && (room->getType() != RoomType::prison) && (room->getType() != RoomType::torture) &&
       (room->getType() != RoomType::crypt) && (getClientRoomDirtStage(*room) >= FILTHY_ROOM_DIRT_STAGE))
        snapshot.mFilthyRoom = room->getName();
}

void Creature::socialCreatureAdded()
{
    social::PostLog::getSingleton().rosterChanged();
    socialEvent(social::PostCategory::Arrived);
}

void Creature::socialCreatureRemoved()
{
    social::PostLog::getSingleton().rosterChanged();
    if(!isSocialFeedSource())
        return;

    social::CreaturePosts::reportRemoval(getGameMap()->getTurnNumber(), getName(),
        getDefinition()->getClassName(), getDefinition()->isWorker(), mOverlayMoodValue);
}

//! \brief Adds the mood points of the keeper's margin or a direct gift without an invented cap.
void Creature::addMerchantMood(double points)
{ applyMoodEvent(points, false); }

//! \brief Keeps one owner-only deal notification until its next creature update is written.
void Creature::setLastItemDeal(uint8_t deal, const std::string& name)
{ mLastItemDeal = deal; mLastItemName = name; mNeedFireRefresh = true; }

//! \brief Adds a post of the given category for this creature to the feed. Only creatures of the local player post.
//! \param category What the creature posts about.
//! \param other Profile name of the second creature of the post (the opponent of a duel), empty for other posts.
void Creature::socialEvent(social::PostCategory category, const std::string& other)
{
    if(!isSocialFeedSource())
        return;

    social::PostLog::getSingleton().addPost(getGameMap()->getTurnNumber(), getName(),
        getDefinition()->getClassName(), getDefinition()->isWorker(), category, 0, other);
}

//! \brief Posts "filthy room" for this creature, at most once per FilthyPostSeconds for the same room.
void Creature::socialFilthyRoom(const std::string& roomName)
{
    if(!isSocialFeedSource())
        return;

    int64_t turn = getGameMap()->getTurnNumber();
    int64_t limitTurns = static_cast<int64_t>(
        ConfigManager::getSingleton().getDirtConfigDouble("FilthyPostSeconds") * ODApplication::turnsPerSecond);
    std::map<std::string, int64_t>::iterator it = mFilthyPostTurn.find(roomName);
    if((it != mFilthyPostTurn.end()) && (turn >= it->second) && (turn - it->second < limitTurns))
        return;

    mFilthyPostTurn[roomName] = turn;
    socialEvent(social::PostCategory::Filthy);
}

//! \brief Adds the complaint, wish or thank-you post the server announced for this creature, if it is one of the local
//! player. A thank-you only follows a complaint or wish that was really written (the post limits can drop a post).
void Creature::socialMoodPost(int32_t kind, int32_t value)
{
    if(!isSocialFeedSource())
        return;

    social::PostLog& log = social::PostLog::getSingleton();
    const int64_t turn = getGameMap()->getTurnNumber();
    const std::string& className = getDefinition()->getClassName();
    const bool isWorker = getDefinition()->isWorker();
    const bool validCause = (value >= 0) && (value < static_cast<int32_t>(social::MoodCause::Nb));
    const bool validRoom = (value >= 0) && (value < static_cast<int32_t>(RoomType::nbRooms));
    switch(static_cast<CosmeticMoodPostKind>(kind))
    {
        case CosmeticMoodPostKind::complaint:
            if(validCause)
                log.addComplaint(turn, getName(), className, isWorker, static_cast<social::MoodCause>(value));
            break;
        case CosmeticMoodPostKind::problemEnded:
            if(validCause)
                log.addComplaintThanks(turn, getName(), className, isWorker, static_cast<social::MoodCause>(value));
            break;
        case CosmeticMoodPostKind::wish:
            if(validRoom)
                log.addWish(turn, getName(), className, isWorker, value);
            break;
        case CosmeticMoodPostKind::wishMet:
            if(validRoom)
                log.addWishThanks(turn, getName(), className, isWorker, value);
            break;
        default:
            break;
    }
}

double Creature::getExperienceProgress() const
{
    if(!getIsOnServerMap())
        return mExperienceProgress;
    if(mLevel >= MAX_LEVEL)
        return 1.0;
    const double needed = mDefinition->getXPNeededWhenLevel(mLevel);
    return needed > 0.0 ? std::max(0.0, std::min(1.0, mExp / needed)) : 0.0;
}

//! \brief Sends the active room-work or attack recovery without dropping specialized job progress.
void Creature::exportProgressToPacket(ODPacket& os, const Seat* seat) const
{
    if(!ODServer::getSingleton().supportsCreatureProgress(seat->getPlayer()))
        return;
    const bool working = CreatureAction::isRoomWorkAction(getActivity().action) &&
        mJobCooldown > 0 && mJobCooldownDuration > 0;
    // The attack recovery can be a fraction of a turn, so both values travel as double
    const double remaining = working ? static_cast<double>(mJobCooldown) : mAttackRecoveryTurns;
    const double duration = working ? static_cast<double>(mJobCooldownDuration) : mAttackRecoveryDuration;
    os << getExperienceProgress() << remaining << duration << mAttackRecoverySerial;
}

void Creature::importProgressFromPacket(ODPacket& is)
{
    mHasProgressInformation = false;
    if(!ODClient::getSingleton().supportsCreatureProgress())
        return;
    double experience = 0.0;
    double remaining = 0.0;
    double duration = 0.0;
    uint32_t serial = 0;
    if(!(is >> experience >> remaining >> duration >> serial))
    {
        OD_LOG_ERR("Incomplete creature progress for " + getName());
        return;
    }
    if(!std::isfinite(experience) || experience < 0.0 || experience > 1.0 ||
       !std::isfinite(remaining) || !std::isfinite(duration) || remaining < 0.0 || remaining > duration)
    {
        OD_LOG_ERR("Invalid creature progress for " + getName());
        return;
    }
    mExperienceProgress = experience;
    mAttackRecoveryTurns = remaining;
    mAttackRecoveryDuration = duration;
    mAttackRecoverySerial = serial;
    mHasProgressInformation = true;
}

void Creature::exportMoodToPacket(ODPacket& os, const Seat* seat) const
{
    if(!ODServer::getSingleton().supportsCreatureMood(seat->getPlayer()))
        return;

    int32_t mood = static_cast<int32_t>(seat->isAlliedSeat(getSeat()) ?
        mMoodValue : CreatureMoodLevel::Unknown);
    os << mood;
}

void Creature::importMoodFromPacket(ODPacket& is)
{
    mMoodValue = CreatureMoodLevel::Unknown;
    if(!ODClient::getSingleton().supportsCreatureMood())
        return;

    int32_t mood = static_cast<int32_t>(CreatureMoodLevel::Unknown);
    OD_ASSERT_TRUE(is >> mood);
    if(mood < static_cast<int32_t>(CreatureMoodLevel::Unknown) ||
       mood > static_cast<int32_t>(CreatureMoodLevel::Furious))
    {
        OD_LOG_ERR("Invalid creature mood=" + Helper::toString(mood));
        return;
    }
    mMoodValue = static_cast<CreatureMoodLevel>(mood);
}

//! \brief Derives activity and assigned room from ordinary and specialized room actions.
CreatureActivity Creature::getActivity() const
{
    CreatureActivity activity;
    if(!getIsOnMap() || !isAlive() || isKo())
        return activity;

    if(!getIsOnServerMap())
        return mActivity;

    activity.known = true;
    if(!mActions.empty())
        activity.action = mActions.back()->getType();

    // Walk from the active end of mActions to the oldest action
    std::vector<std::unique_ptr<CreatureAction>>::const_reverse_iterator it;
    for(it = mActions.rbegin(); it != mActions.rend(); ++it)
    {
        const CreatureActionType type = (*it)->getType();
        if(activity.task == CreatureActionType::nb && type != CreatureActionType::walkToTile &&
           type != CreatureActionType::parkToTile)
            activity.task = type;

        if((type == CreatureActionType::useToilet) &&
           (static_cast<const CreatureActionUseToilet*>(it->get())->getSeatTile() != nullptr))
        {
            activity.assignedRoom = RoomType::toilet;
            activity.inAssignedRoom = true;
            break;
        }

        if(!CreatureAction::isRoomWorkAction(type))
            continue;

        const Room* room = static_cast<const CreatureActionUseRoom*>(it->get())->getRoom();
        if(room != nullptr)
        {
            activity.assignedRoom = room->getType();
            const Tile* tile = getPositionTile();
            activity.inAssignedRoom = tile != nullptr && tile->getCoveringRoom() == room;
        }
        break;
    }
    return activity;
}

void Creature::exportActivityToPacket(ODPacket& os, const Seat* seat) const
{
    if(!ODServer::getSingleton().supportsCreatureActivity(seat->getPlayer()))
        return;

    const CreatureActivity activity = seat->isAlliedSeat(getSeat()) ? getActivity() : CreatureActivity();
    os << activity.known;
    if(!activity.known)
        return;

    os << static_cast<int32_t>(activity.action) << static_cast<int32_t>(activity.task)
       << static_cast<int32_t>(activity.assignedRoom) << activity.inAssignedRoom;
}

void Creature::importActivityFromPacket(ODPacket& is)
{
    mActivity = CreatureActivity();
    if(!ODClient::getSingleton().supportsCreatureActivity())
        return;

    CreatureActivity activity;
    if(!(is >> activity.known))
    {
        OD_LOG_ERR("Missing creature activity for " + getName());
        return;
    }
    if(!activity.known)
        return;

    int32_t action = 0;
    int32_t task = 0;
    int32_t room = 0;
    if(!(is >> action >> task >> room >> activity.inAssignedRoom))
    {
        OD_LOG_ERR("Incomplete creature activity for " + getName());
        return;
    }
    if(action < 0 || action > static_cast<int32_t>(CreatureActionType::nb) ||
       task < 0 || task > static_cast<int32_t>(CreatureActionType::nb) ||
       room < 0 || room >= static_cast<int32_t>(RoomType::nbRooms))
    {
        OD_LOG_ERR("Invalid creature activity for " + getName());
        return;
    }
    activity.action = static_cast<CreatureActionType>(action);
    activity.task = static_cast<CreatureActionType>(task);
    activity.assignedRoom = static_cast<RoomType>(room);
    mActivity = activity;
}

void Creature::updateTilesInSight()
{
    Tile* posTile = getPositionTile();
    if (posTile == nullptr)
        return;

    // The tiles with sight radius without constraints
    mTilesWithinSightRadius = getGameMap()->circularRegion(posTile->getX(), posTile->getY(), getTileSightRadius());

    // Only the tiles the creature can "see".
    mVisibleTiles = getGameMap()->visibleTiles(posTile->getX(), posTile->getY(), getTileSightRadius());
}

std::vector<GameEntity*> Creature::getVisibleEnemyObjects()
{
    return getVisibleForce(getSeat(), true);
}

std::vector<GameEntity*> Creature::getReachableAttackableObjects(const std::vector<GameEntity*>& objectsToCheck)
{
    std::vector<GameEntity*> tempVector;
    Tile* myTile = getPositionTile();

    // Loop over the vector of objects we are supposed to check.
    for (unsigned int i = 0; i < objectsToCheck.size(); ++i)
    {
        // Try to find a valid path from the tile this creature is in to the nearest tile where the current target object is.
        GameEntity* entity = objectsToCheck[i];
        // We only consider alive objects
        if(entity->getHP(nullptr) <= 0)
            continue;

        Tile* objectTile = entity->getCoveredTile(0);
        if (getGameMap()->pathExists(this, myTile, objectTile))
            tempVector.push_back(objectsToCheck[i]);
    }

    return tempVector;
}

std::vector<GameEntity*> Creature::getCreaturesFromList(const std::vector<GameEntity*> &objectsToCheck, bool workersOnly)
{
    std::vector<GameEntity*> tempVector;

    // Loop over the vector of objects we are supposed to check.
    for (std::vector<GameEntity*>::const_iterator it = objectsToCheck.begin(); it != objectsToCheck.end(); ++it)
    {
        // Try to find a valid path from the tile this creature is in to the nearest tile where the current target object is.
        GameEntity* entity = *it;
        // We only consider alive objects
        if(entity->getObjectType() != GameEntityType::creature)
            continue;

        if(workersOnly && !static_cast<Creature*>(entity)->getDefinition()->isWorker())
            continue;

        tempVector.push_back(entity);
    }

    return tempVector;
}

std::vector<GameEntity*> Creature::getVisibleAlliedObjects()
{
    return getVisibleForce(getSeat(), false);
}

std::vector<GameEntity*> Creature::getVisibleForce(Seat* seat, bool invert)
{
    return getGameMap()->getVisibleForce(mVisibleTiles, seat, invert);
}

void Creature::computeVisualDebugEntities()
{
    if(!getIsOnServerMap())
        return;

    mHasVisualDebuggingEntities = true;

    updateTilesInSight();

    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::refreshCreatureVisDebug, nullptr);

    const std::string& name = getName();
    serverNotification->mPacket << name;
    serverNotification->mPacket << true;
    if(getIsOnMap())
    {
        uint32_t nbTiles = mVisibleTiles.size();
        serverNotification->mPacket << nbTiles;

        for (Tile* tile : mVisibleTiles)
            getGameMap()->tileToPacket(serverNotification->mPacket, tile);
    }
    else
    {
        uint32_t nbTiles = 0;
        serverNotification->mPacket << nbTiles;
    }

    ODServer::getSingleton().queueServerNotification(serverNotification);
}

void Creature::refreshVisualDebugEntities(const std::vector<Tile*>& tiles)
{
    if(getIsOnServerMap())
        return;

    mHasVisualDebuggingEntities = true;

    for (Tile* tile : tiles)
    {
        // We check if the visual debug is already on this tile
        if(std::find(mVisualDebugEntityTiles.begin(), mVisualDebugEntityTiles.end(), tile) != mVisualDebugEntityTiles.end())
            continue;

        RenderManager::getSingleton().rrCreateCreatureVisualDebug(this, tile);

        mVisualDebugEntityTiles.push_back(tile);
    }

    // now, we check if visual debug should be removed from a tile
    for (std::vector<Tile*>::iterator it = mVisualDebugEntityTiles.begin(); it != mVisualDebugEntityTiles.end();)
    {
        Tile* tile = *it;
        if(std::find(tiles.begin(), tiles.end(), tile) != tiles.end())
        {
            ++it;
            continue;
        }

        it = mVisualDebugEntityTiles.erase(it);

        RenderManager::getSingleton().rrDestroyCreatureVisualDebug(this, tile);
    }
}

void Creature::stopComputeVisualDebugEntities()
{
    if(!getIsOnServerMap())
        return;

    mHasVisualDebuggingEntities = false;

    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::refreshCreatureVisDebug, nullptr);
    const std::string& name = getName();
    serverNotification->mPacket << name;
    serverNotification->mPacket << false;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

void Creature::destroyVisualDebugEntities()
{
    if(getIsOnServerMap())
        return;

    mHasVisualDebuggingEntities = false;

    for (Tile* tile : mVisualDebugEntityTiles)
    {
        if (tile == nullptr)
            continue;

        RenderManager::getSingleton().rrDestroyCreatureVisualDebug(this, tile);
    }
    mVisualDebugEntityTiles.clear();
}

std::vector<Tile*> Creature::getCoveredTiles()
{
    std::vector<Tile*> tempVector;
    tempVector.push_back(getPositionTile());
    return tempVector;
}

Tile* Creature::getCoveredTile(int index)
{
    if(index > 0)
    {
        OD_LOG_ERR("name=" + getName() + ", index=" + Helper::toString(index));
        return nullptr;
    }

    return getPositionTile();
}

uint32_t Creature::numCoveredTiles() const
{
    if(getPositionTile() == nullptr)
        return 0;

    return 1;
}

std::string Creature::getGender() const
{
    return social::SocialProfileCache::getCreatureGender(getName(), getDefinition()->getClassName());
}

//! \brief Seconds of one minute, for the time in the effect lines of the Dungeonbook page.
static const uint32_t PROFILE_SECONDS_PER_MINUTE = 60;

//! \brief The name of a mood effect for the effect line in the chosen language (the language entry
//! "ui.moodeffect.<lower case name>"); a name without an entry gets spaces before the capital letters inside it.
//! \param name The name of the effect without spaces (for example "MakeUnhappy").
//! \return The name as the player sees it (for example "Make Unhappy").
static std::string getMoodEffectDisplayName(const std::string& name)
{
    std::string key = "ui.moodeffect.";
    for(std::string::size_type ii = 0; ii < name.size(); ++ii)
        key += static_cast<char>(std::tolower(static_cast<unsigned char>(name[ii])));
    if(Translation::hasText(key))
        return Translation::tr(key);

    std::string display;
    for(std::string::size_type ii = 0; ii < name.size(); ++ii)
    {
        if((ii > 0) && std::isupper(static_cast<unsigned char>(name[ii])) &&
           !std::isupper(static_cast<unsigned char>(name[ii - 1])))
            display += ' ';

        display += name[ii];
    }
    return display;
}

//! \brief The time of an effect line as minutes:seconds (turns divided by the turns per second, seconds rounded down).
//! \param turns The turns that are left.
static std::string getProfileEffectTime(double turns)
{
    const uint32_t totalSeconds = static_cast<uint32_t>(std::floor(turns / ODApplication::turnsPerSecond));
    const uint32_t seconds = totalSeconds % PROFILE_SECONDS_PER_MINUTE;
    return Helper::toString(totalSeconds / PROFILE_SECONDS_PER_MINUTE) + ":" + (seconds < 10 ? "0" : "") +
        Helper::toString(seconds);
}

//! \brief The explaining hover text of one effect line (owner decision 2026-11-18: every buff and debuff says what it
//! is and what it does): the kind, what changes while it runs and the time that is left.
//! \param buff True for a buff, false for a debuff.
//! \param name The name of the effect as shown.
//! \param what What the effect does, one sentence.
//! \param turns The turns that are left.
static std::string getProfileEffectTooltip(bool buff, const std::string& name, const std::string& what, double turns)
{
    std::map<std::string, std::string> values;
    values["kind"] = Translation::tr(buff ? "ui.profile.buff" : "ui.profile.debuff");
    values["name"] = name;
    values["what"] = what;
    values["time"] = getProfileEffectTime(turns);
    return Translation::tr("ui.profile.effect.tooltip", values);
}

//! \brief The explaining sentence of a state that changes the room points and the experience by a factor, as a
//! percentage ("... it earns 105.67 % of the usual room points ...").
//! \param key The language key of the sentence; it has the placeholder {percent}.
//! \param factor The factor on the room points and the experience.
static std::string getProfileWorkFactorText(const std::string& key, double factor)
{
    std::map<std::string, std::string> values;
    values["percent"] = Creature::formatRoundedNumber(factor * Creature::PERCENT_FACTOR);
    return Translation::tr(key, values);
}

//! \brief The line of an effect: "Buff: <name> (<time>)" or "Debuff: <name> (<time>)".
//! \param buff True for a buff, false for a debuff.
//! \param name The name of the effect as shown.
//! \param turns The turns that are left.
static std::string getProfileEffectLine(bool buff, const std::string& name, double turns)
{
    std::map<std::string, std::string> values;
    values["name"] = name;
    values["time"] = getProfileEffectTime(turns);
    return Translation::tr(buff ? "ui.profile.effect.line.buff" : "ui.profile.effect.line.debuff", values);
}

//! \brief The lines of the active buffs and debuffs of a creature for the Dungeonbook page, buffs first: the buff
//! Relaxed while the relaxation lasts, the buffs and debuffs of the mood effects (a pleasure buff, Make Unhappy) and the
//! debuff Hangover while the hangover lasts. Each line shows the time that is left as minutes:seconds (turns divided by
//! the turns per second, seconds rounded down).
//! \param relaxTurns The turns the relaxation lasts, 0 or less for none.
//! \param hangoverTurns The turns the hangover lasts, 0 or less for none.
//! \param moodEffects The running mood effects.
//! \param relaxWorkFactor The factor on room points and experience while relaxed (Creature::getRelaxWorkFactor).
//! \param hangoverWorkFactor The factor on room points and experience during a hangover (getHangoverWorkFactor).
//! \param tooltips Receives one explaining hover text per line, in the order of the lines.
//! \return The lines separated by a line break, empty when no effect is active.
static std::string getProfileEffectsText(double relaxTurns, double hangoverTurns,
    const std::vector<CreatureMoodEffect>& moodEffects, double relaxWorkFactor, double hangoverWorkFactor,
    std::vector<std::string>& tooltips)
{
    std::vector<std::string> buffs;
    std::vector<std::string> debuffs;
    std::vector<std::string> buffTips;
    std::vector<std::string> debuffTips;

    // The buff Relaxed of a spa visit is a mood effect that runs as long as the relaxation; it is listed once
    bool relaxedEffect = false;
    for(const CreatureMoodEffect& effect : moodEffects)
        relaxedEffect = relaxedEffect || ((effect.mTurnsLeft > 0.0) && (effect.mName == "Relaxed"));

    if((relaxTurns > 0.0) && !relaxedEffect)
    {
        const std::string relaxedName = getMoodEffectDisplayName("Relaxed");
        buffs.push_back(getProfileEffectLine(true, relaxedName, relaxTurns));
        buffTips.push_back(getProfileEffectTooltip(true, relaxedName,
            getProfileWorkFactorText("ui.profile.relaxed.what", relaxWorkFactor), relaxTurns));
    }

    for(const CreatureMoodEffect& effect : moodEffects)
    {
        if(effect.mTurnsLeft <= 0.0)
            continue;

        const bool isBuff = (effect.mStrength >= 0.0);
        const std::string name = getMoodEffectDisplayName(effect.mName);
        (isBuff ? buffs : debuffs).push_back(getProfileEffectLine(isBuff, name, effect.mTurnsLeft));
        // The mood the effect adds or takes every turn, and for the relaxation of the spa its factor on the work
        std::map<std::string, std::string> moodValues;
        moodValues["points"] = Creature::formatRoundedNumber(std::fabs(effect.mStrength));
        moodValues["percent"] = Creature::formatRoundedNumber(relaxWorkFactor * Creature::PERCENT_FACTOR);
        const bool relaxed = (effect.mName == "Relaxed");
        const std::string what = Translation::tr(isBuff ? (relaxed ? "ui.profile.mood.up.relaxed" : "ui.profile.mood.up") :
            (relaxed ? "ui.profile.mood.down.relaxed" : "ui.profile.mood.down"), moodValues);
        (isBuff ? buffTips : debuffTips).push_back(getProfileEffectTooltip(isBuff, name, what, effect.mTurnsLeft));
    }

    if(hangoverTurns > 0.0)
    {
        const std::string hangoverName = getMoodEffectDisplayName("Hangover");
        debuffs.push_back(getProfileEffectLine(false, hangoverName, hangoverTurns));
        debuffTips.push_back(getProfileEffectTooltip(false, hangoverName,
            getProfileWorkFactorText("ui.profile.hangover.what", hangoverWorkFactor), hangoverTurns));
    }

    std::string effects;
    for(const std::string& line : buffs)
        effects += (effects.empty() ? "" : "\n") + line;

    for(const std::string& line : debuffs)
        effects += (effects.empty() ? "" : "\n") + line;

    tooltips = buffTips;
    tooltips.insert(tooltips.end(), debuffTips.begin(), debuffTips.end());
    return effects;
}

//! Colour of the placeholder and the slot symbol of an empty Dungeonbook slot: grey at 40 % opacity, clearly dimmed
//! against the full colour item picture of a filled slot (owner decision 918)
static const char* const EMPTY_ITEM_SLOT_COLOURS = "tl:66A0A0A0 tr:66A0A0A0 bl:66A0A0A0 br:66A0A0A0";

//! \brief Shows actual worn items or permanent hand equipment, with pictures, quality, base values and private-slot locks.
void Creature::fillItemSlotWindows(Creature* creature, const std::vector<CEGUI::Window*>& slots, bool showLocks)
{
    const char* const slotTypes[] = {"Hand", "Hand", "Head", "Armour", "Boots", "Ring",
        "Potion", "Potion", "Potion", "Bag", "Bag", "Bag", "Bag"};
    const Seat* localSeat = nullptr;
    if(creature != nullptr && creature->getGameMap()->getLocalPlayer() != nullptr)
        localSeat = creature->getGameMap()->getLocalPlayer()->getSeat();
    // Only the owning seat receives private slots; foreign copies reveal the two hands.
    for(std::size_t slot = 0; (slot < 13) && (slot < slots.size()); ++slot)
    {
        std::unique_ptr<ItemInstance> spawnFallback;
        const Weapon* heldWeapon = nullptr;
        const ItemInstance* item = nullptr;
        bool locked = false;
        if(creature != nullptr)
        {
            const bool own = (localSeat == creature->getSeat());
            if(slot < creature->mEquipment.size())
                item = creature->mEquipment[slot].get();
            else if(own && slot < 9 && slot - 6 < creature->mPotionSlots.size())
                item = creature->mPotionSlots[slot - 6].get();
            else if(own && slot >= 9)
                item = creature->mInventory[slot - 9].get();
            if(!own && slot >= VISIBLE_ITEM_HAND_SLOTS)
                item = nullptr;
            // Empty worn hand slots retain the creature's visible permanent spawn equipment.
            if(item == nullptr && slot < VISIBLE_ITEM_HAND_SLOTS)
            {
                const Weapon* weapon = slot == 0 ? creature->mWeaponR : creature->mWeaponL;
                if(weapon != nullptr)
                {
                    spawnFallback = ItemDrops::poorWeapon(*weapon);
                    item = spawnFallback.get();
                    heldWeapon = weapon;
                }
            }
            // A worn weapon or shield item shows the base values (damage, defence) of the equipment the creature
            // holds in that hand, which the item inherits (plan DROP-ITEMS-ROSTER 11.3f)
            else if(item != nullptr && slot < VISIBLE_ITEM_HAND_SLOTS && heldWeapon == nullptr)
                heldWeapon = slot == 0 ? creature->mWeaponR : creature->mWeaponL;
            // Every seat knows how many potion slots the creature has unlocked by its level
            locked = showLocks && slot >= 6 && slot < 9 && slot - 6 >= creature->mPotionSlots.size();
        }
        CEGUI::Window* image = slots[slot];
        // The own picture of the item, or its fallback picture while the atlas does not have the own one yet
        const std::string name = item == nullptr ? "" : Gui::itemImage(*item, heldWeapon);
        image->setProperty("Image", !name.empty() && CEGUI::ImageManager::getSingleton().isDefined(name) ?
            name : "OpenDungeonsIcons/ItemSlotEmpty");
        CEGUI::Window* slotType = image->getChild("SlotType");
        slotType->setProperty("Image", std::string("SlotTypes/") + slotTypes[slot]);
        slotType->setVisible(item == nullptr);
        if(item == nullptr)
            Gui::setPlainTooltip(image, "");
        else
            Gui::setItemTooltip(image, *item, creature->getGameMap(), heldWeapon, creature);
        CEGUI::Window* frame = image->getChild("QualityFrame");
        frame->setVisible(item != nullptr);
        if(item != nullptr)
        {
            frame->setProperty("Image", "OpenDungeonsIcons/ItemFrame" + qualityName(item->mQuality));
            // The Common frame shows the quality green (plan DROP-ITEMS-ROSTER 11.8)
            const std::string& tint = ItemInstance::getFrameTint(item->mQuality);
            frame->setProperty("ImageColours", "tl:" + tint + " tr:" + tint + " bl:" + tint + " br:" + tint);
        }
        if(!showLocks)
            continue;

        // A filled slot shows the picture of its item in full colour inside the quality frame; an empty slot shows the
        // placeholder with the slot symbol clearly dimmed, so filled and empty slots differ at a glance (owner decision
        // 918). A locked potion slot keeps its symbol, greyed out, under the lock.
        const char* const colours = locked ? "tl:FF606060 tr:FF606060 bl:FF606060 br:FF606060" :
            (item == nullptr ? EMPTY_ITEM_SLOT_COLOURS : "tl:FFFFFFFF tr:FFFFFFFF bl:FFFFFFFF br:FFFFFFFF");
        image->setProperty("ImageColours", colours);
        slotType->setProperty("ImageColours", colours);
        image->getChild("Lock")->setVisible(locked);
        if(locked)
        {
            const char* const levelKey = (slot == 7) ? "PotionSlotLevel2" : "PotionSlotLevel3";
            const int32_t level = static_cast<int32_t>(ConfigManager::getSingleton().getItemSetting("Potions", levelKey));
            std::map<std::string, std::string> lockValues;
            lockValues["level"] = Helper::toString(level);
            Gui::setPlainTooltip(image, Translation::tr("ui.profile.potionlocked", lockValues));
        }
    }
}

//! \brief Collects the social lines of the Dungeonbook profile with the data the shared profile page showed: likes and
//! dislikes of the profile, for the local player and its allies the friends and the foe (the real relationships with
//! the relationship option on, else the ones derived from the names, cached per roster version), the status line and,
//! for the own seat only, the running buffs and debuffs with an explaining text each; the remarks that match the parts
//! of the composed picture, only while the creature has one.
Creature::ProfileSocialInfo Creature::getProfileSocialInfo()
{
    ProfileSocialInfo info;
    const CreatureDefinition* definition = getDefinition();
    social::SocialProfileCache& cache = social::SocialProfileCache::getSingleton();
    const social::CreatureProfile& profile = cache.getProfile(getName(), definition->getClassName(), definition->isWorker());
    for(std::size_t i = 0; i < PROFILE_LIST_SIZE; ++i)
    {
        if(!profile.mLikes[i].empty())
            info.mLikes.push_back(profile.mLikes[i]);
        if(!profile.mDislikes[i].empty())
            info.mDislikes.push_back(profile.mDislikes[i]);
    }

    // Remarks that match the parts of the picture, only for the composed picture
    if(getCreatureAppearanceImage(getName(), mAppearance) != nullptr)
        info.mRemarks = DungeonbookQuirkLogic::formatRemarks(getCreatureAppearanceRemarks(getName(), mAppearance));

    // Mood, friends and the like are only known for creatures of the local player and its allies
    Seat* localSeat = nullptr;
    if(getGameMap()->getLocalPlayer() != nullptr)
        localSeat = getGameMap()->getLocalPlayer()->getSeat();
    info.mAllied = (localSeat != nullptr) &&
        (getSeat()->isAlliedSeat(localSeat) || ((mSeatPrison != nullptr) && mSeatPrison->isAlliedSeat(localSeat)));
    // The relaxation and hangover effects are only shown for the creatures of the own seat
    const bool isOwn = (localSeat != nullptr) && (getSeat() == localSeat);
    if(isOwn)
    {
        const std::string effects = getProfileEffectsText(mRelaxTurns, mHangoverTurns, mMoodEffects,
            getRelaxWorkFactor(), getHangoverWorkFactor(), info.mEffectTooltips);
        std::string::size_type start = 0;
        while(!effects.empty() && start <= effects.size())
        {
            const std::string::size_type end = effects.find('\n', start);
            info.mEffects.push_back(effects.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if(end == std::string::npos)
                break;
            start = end + 1;
        }
    }
    if(!info.mAllied)
        return info;

    // With the relationship option the real friends and the worst enemy replace the ones derived from the names
    const bool showRelations = getGameMap()->isRelationshipsEnabled() && (getGameMap()->getCreatureRelationships() != nullptr);
    if(showRelations)
    {
        ProfileRelations relations;
        collectProfileRelations(getGameMap(), *getGameMap()->getCreatureRelationships(), getName(), relations);
        for(const std::string& close : relations.mClose)
            info.mFriends.push_back(relations.mTierText[close]);
        if(!relations.mAgainst.empty())
            info.mFoe = relations.mTierText[relations.mAgainst[0]];
    }
    else
    {
        // The friends only change when a creature is added, removed or changes seat, so they are
        // computed again only when the roster version of the post log changed
        uint32_t rosterVersion = social::PostLog::getSingleton().getRosterVersion();
        const social::SocialProfileCache::FriendsAndFoe* cachedFriends = cache.findFriendsAndFoe(getName(), rosterVersion);
        if(cachedFriends == nullptr)
        {
            social::SocialProfileCache::FriendsAndFoe computed;
            computed.mRosterVersion = rosterVersion;
            findFriendsAndFoe(getName(), getGameMap()->getCreaturesBySeat(localSeat), computed.mFriends, computed.mFoe);
            cache.storeFriendsAndFoe(getName(), computed);
            cachedFriends = cache.findFriendsAndFoe(getName(), rosterVersion);
        }
        for(std::size_t i = 0; (cachedFriends != nullptr) && (i < cachedFriends->mFriends.size()) &&
            (info.mFriends.size() < PROFILE_MAX_FRIENDS); ++i)
        {
            const std::string friendName = getProfileNameOfCreature(getGameMap(), cachedFriends->mFriends[i]);
            if(!friendName.empty())
                info.mFriends.push_back(friendName);
        }
        if((cachedFriends != nullptr) && !cachedFriends->mFoe.empty())
            info.mFoe = getProfileNameOfCreature(getGameMap(), cachedFriends->mFoe);
    }

    std::string moodLine = social::SocialGenerator::moodLine(cache.getData(),
        getName(), definition->getClassName(), definition->isWorker(),
        getProfileMoodState(getOverlayMoodValue(), mMoodValue));
    std::map<std::string, std::string> statusValues;
    statusValues["line"] = moodLine.empty() ? Translation::tr("ui.profile.status.nothing") : moodLine;
    if(mMoodValue != CreatureMoodLevel::Unknown)
    {
        std::string moodKey = "ui.mood.";
        const std::string moodState = getProfileMoodState(0, mMoodValue);
        for(std::string::size_type ii = 0; ii < moodState.size(); ++ii)
            moodKey += static_cast<char>(std::tolower(static_cast<unsigned char>(moodState[ii])));
        statusValues["mood"] = Translation::tr(moodKey);
        info.mStatus = Translation::tr("ui.profile.status.withmood", statusValues);
    }
    else
        info.mStatus = Translation::tr("ui.profile.status", statusValues);
    return info;
}

//! \brief The relationship row of the Dungeonbook profile: the real status of a creature of the local player or
//! its allies with the relationship option on, else the relationship of its social profile.
std::string Creature::getProfileRelationshipText()
{
    const CreatureDefinition* definition = getDefinition();
    const social::CreatureProfile& profile = social::SocialProfileCache::getSingleton().getProfile(getName(),
        definition->getClassName(), definition->isWorker());
    Seat* localSeat = nullptr;
    if(getGameMap()->getLocalPlayer() != nullptr)
        localSeat = getGameMap()->getLocalPlayer()->getSeat();
    const bool isAllied = (localSeat != nullptr) &&
        (getSeat()->isAlliedSeat(localSeat) || ((mSeatPrison != nullptr) && mSeatPrison->isAlliedSeat(localSeat)));
    if(!isAllied || !getGameMap()->isRelationshipsEnabled() || (getGameMap()->getCreatureRelationships() == nullptr))
        return profile.mRelationship;

    ProfileRelations relations;
    collectProfileRelations(getGameMap(), *getGameMap()->getCreatureRelationships(), getName(), relations);
    return social::CreaturePosts::getRelationshipStatus(relations.mHasPartner, !relations.mClose.empty(),
        relations.mHasHated, relations.mHasNemesis);
}

//! \brief Gives the Dungeonbook the handle of the profile card without the internal creature name.
std::string Creature::getProfileHandle(const social::CreatureProfile& profile)
{
    return makeProfileHandle(profile);
}

std::string Creature::getRelationshipTooltip()
{
    GameMap* gameMap = getGameMap();
    Player* localPlayer = gameMap->getLocalPlayer();
    if(getIsOnServerMap() || !gameMap->isRelationshipsEnabled() || (gameMap->getCreatureRelationships() == nullptr)
       || (localPlayer == nullptr) || !getSeat()->isAlliedSeat(localPlayer->getSeat()) || isInPrison())
        return std::string();

    ProfileRelations relations;
    collectProfileRelations(gameMap, *gameMap->getCreatureRelationships(), getName(), relations);
    std::string line;
    if(!relations.mClose.empty())
    {
        std::map<std::string, std::string> closeValues;
        closeValues["name"] = relations.mTierText[relations.mClose[0]];
        line += Translation::tr("ui.profile.closest", closeValues);
    }
    if(!relations.mAgainst.empty())
    {
        if(!line.empty())
            line += " - ";
        std::map<std::string, std::string> againstValues;
        againstValues["name"] = relations.mTierText[relations.mAgainst[0]];
        line += Translation::tr("ui.profile.against", againstValues);
    }
    return line;
}

//! \brief Builds the creature stats, including its current infirmary discharge target.
//! \brief Returns the unmasked server-side statistics for existing internal callers.
std::string Creature::getStatsText()
{
    return getStatsText(getSeat());
}

std::string Creature::statsLabel(const std::string& id)
{
    return Translation::makeReference("creature.stats." + id);
}

//! \brief Builds statistics while masking new private item fields for foreign viewing seats. The labels of the
//! player values are text references (statsLabel), so every client reads them in its own language; the developer
//! section "Debugging information" stays English like a log.
std::string Creature::getStatsText(const Seat* viewer)
{
    // The creatures are not refreshed at each turn so this information is relevant in the server
    // GameMap only
    const std::string formatTitleOn = "[font='MedievalSharp-10'][colour='FFF2C860']";
    const std::string formatTitleOff = "[font='MedievalSharp-8'][colour='FFE8DCC0']";
    const bool showPrivateItems = viewer == getSeat();

    std::stringstream tempSS;
    tempSS << formatTitleOn << statsLabel("characteristics") << formatTitleOff << std::endl;
    if(getDefinition()->isChampion())
        tempSS << statsLabel("level") << ": " << CHAMPION_CROWN_MARKUP << std::endl;
    else
        tempSS << statsLabel("level") << ": " << getLevel() << std::endl;
    tempSS << statsLabel("attributes") << ": " << formatDisplayNumber(getStrength()) << " / "
        << formatDisplayNumber(getDexterity()) << " / " << formatDisplayNumber(getLife()) << " / "
        << formatDisplayNumber(getMana()) << std::endl;
    tempSS << statsLabel("critical_chance") << ": " << formatFixedNumber(getCritChance()) << " %" << std::endl;
    tempSS << statsLabel("mana") << ": " << formatDisplayNumber(getCurrentMana()) << " / " << formatDisplayNumber(getMaxMana())
        << std::endl;
    tempSS << statsLabel("equipment") << ": ";
    for(std::size_t index = 0; index < mEquipment.size(); ++index)
    {
        if(index != 0)
            tempSS << " / ";
        const ItemInstance* item = (showPrivateItems || index < VISIBLE_ITEM_HAND_SLOTS) ?
            mEquipment[index].get() : nullptr;
        tempSS << getItemSlotDisplayText(item, getGameMap()) << formatTitleOff;
    }
    tempSS << std::endl << statsLabel("potions") << ": ";
    for(std::size_t index = 0; index < mPotionSlots.size(); ++index)
    {
        if(index != 0)
            tempSS << " / ";
        tempSS << getItemSlotDisplayText(showPrivateItems ? mPotionSlots[index].get() : nullptr, getGameMap())
            << formatTitleOff;
    }
    tempSS << std::endl << statsLabel("inventory") << ": ";
    for(std::size_t index = 0; index < mInventory.size(); ++index)
    {
        if(index != 0)
            tempSS << " / ";
        tempSS << getItemSlotDisplayText(showPrivateItems ? mInventory[index].get() : nullptr, getGameMap())
            << formatTitleOff;
    }
    tempSS << std::endl;
    tempSS << statsLabel("path") << ": " << getSkillPathText() << std::endl;
    tempSS << statsLabel("skills") << ": " << getSkillListText() << std::endl;
    // Rounded to two decimals (owner decision 830), the Dungeonbook shows these values as they are written here
    tempSS << statsLabel("experience") << ": " << formatRoundedNumber(mExp) << std::endl;
    tempSS << statsLabel("hp") << ": " << formatRoundedNumber(getHP()) << " / " << formatRoundedNumber(mMaxHP) << std::endl;
    tempSS << statsLabel("gold") << ": " << formatRoundedNumber(mGoldCarried) << std::endl;
    for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::infirmary, getSeat()))
    {
        RoomInfirmary* infirmary = static_cast<RoomInfirmary*>(room);
        const RoomInfirmary::PatientInfo* patient = infirmary->getPatient(*this);
        if(patient != nullptr && patient->creature == this)
        {
            tempSS << statsLabel("infirmary") << ": " << formatFixedNumber(getHP() * 100.0 / getMaxHp()) << " % -> "
                << infirmary->getDischargeThreshold() << " %" << std::endl;
            break;
        }
    }
    if (!getDefinition()->isWorker())
    {
        tempSS << statsLabel("wakefulness") << ": " << mWakefulness << std::endl;
        tempSS << statsLabel("hunger") << ": " << mHunger << std::endl;
        tempSS << statsLabel("thirst") << ": " << mThirst << std::endl;
        tempSS << statsLabel("drunk") << ": " << mDrunk << std::endl;
        tempSS << statsLabel("hangover") << ": " << mHangoverTurns << std::endl;
        tempSS << statsLabel("urge") << ": " << mUrge << std::endl;
        tempSS << statsLabel("dirt") << ": " << mCreatureDirt << std::endl;
    }
    tempSS << statsLabel("move_speed") << ": " << getMoveSpeedGround() << " / "
        << getMoveSpeedWater() << " / " << getMoveSpeedLava() << std::endl;
    tempSS << statsLabel("weapons") << ":" << std::endl;
    if(mWeaponL == nullptr)
        tempSS << " - " << statsLabel("weapon_left") << ": " << statsLabel("none") << std::endl;
    else
        tempSS << " - " << statsLabel("weapon_left") << ": " << mWeaponL->getName() << " | " << statsLabel("damage")
               << ": " << mWeaponL->getPhysicalDamage()
               << " / " << mWeaponL->getMagicalDamage() << " / " << mWeaponL->getElementDamage() << std::endl;
    if(mWeaponR == nullptr)
        tempSS << " - " << statsLabel("weapon_right") << ": " << statsLabel("none") << std::endl;
    else
        tempSS << " - " << statsLabel("weapon_right") << ": " << mWeaponR->getName() << " | " << statsLabel("damage")
               << ": " << mWeaponR->getPhysicalDamage()
               << " / " << mWeaponR->getMagicalDamage() << " / " << mWeaponR->getElementDamage() << std::endl;
    tempSS << statsLabel("defense") << ": " << getPhysicalDefense() << " / " << getMagicalDefense() << " / " << getElementDefense() << std::endl;
    if (getDefinition()->isWorker())
    {
        tempSS << statsLabel("dig_rate") << ": " << getDigRate() << std::endl;
        tempSS << statsLabel("dance_rate") << ": " << getClaimRate() << std::endl;
    }

    tempSS << formatTitleOn << "\nDebugging information" << formatTitleOff << std::endl;
    tempSS << "Seat and team IDs: " << getSeat()->getId() << " / " << getSeat()->getTeamId() << std::endl;
    tempSS << "Position: " << Helper::toString(getPosition()) << std::endl;
    tempSS << "Actions:";
    for(const std::unique_ptr<CreatureAction>& ca : mActions)
    {
        tempSS << " " << CreatureAction::toString(ca.get()->getType());
    }
    tempSS << std::endl;   
    // The window has a fixed size, so only the next destinations are listed
    const uint32_t maxDestinations = 4;
    tempSS << "Destinations (" << mWalkQueue.size() << "):";
    uint32_t nbDestinations = 0;
    for(const Ogre::Vector2& dest : mWalkQueue)
    {
        if(nbDestinations >= maxDestinations)
        {
            tempSS << " ...";
            break;
        }
        tempSS << " " << Helper::toString(dest);
        ++nbDestinations;
    }
    tempSS << std::endl;
    tempSS << statsLabel("mood") << ": " << CreatureMood::toString(mMoodValue) << std::endl;
    tempSS << statsLabel("mood_points") << ": " << Helper::toString(mMoodPoints) << std::endl;
    return tempSS.str();
}

double Creature::getPitDamageFactor(GameEntity* attacker)
{
    // Fights between creatures inside an arena only hurt a fraction of normal combat
    if((attacker == nullptr) || (attacker->getObjectType() != GameEntityType::creature))
        return 1.0;

    Tile* tileVictim = getPositionTile();
    Tile* tileAttacker = attacker->getPositionTile();
    if((tileVictim == nullptr) || (tileAttacker == nullptr) ||
       (tileVictim->getCoveringRoom() == nullptr) || (tileAttacker->getCoveringRoom() == nullptr))
        return 1.0;

    if((tileVictim->getCoveringRoom()->getType() != RoomType::arena) ||
       (tileAttacker->getCoveringRoom()->getType() != RoomType::arena))
        return 1.0;

    return ConfigManager::getSingleton().getRoomConfigDouble("ArenaDamageTakenPercent");
}

bool Creature::canHaveRelationships() const
{
    bool optionOnServerMap = getIsOnServerMap() && getGameMap()->isRelationshipsEnabled();
    if(!optionOnServerMap)
        return false;

    // The definition is set up after the level is read (GameMap::createAllEntities); until then there is no worker check
    if(getDefinition() == nullptr)
        return false;

    Seat* seat = getSeat();
    bool hasSeat = (seat != nullptr);
    return relationshipsAllowed(optionOnServerMap, hasSeat, hasSeat && seat->isRogueSeat(),
        hasSeat && (seat->getFaction() == "Hero"), getDefinition()->isWorker(), isInPrison());
}

double Creature::getRelationshipCombatModifier() const
{
    if(!canHaveRelationships())
        return 0.0;

    GameMap* gameMap = getGameMap();
    int64_t turn = gameMap->getTurnNumber();
    if(mCombatModifierTurn == turn)
        return mCombatModifier;

    mCombatModifierTurn = turn;
    mCombatModifier = 0.0;
    // Only creatures that fight get a bonus or a penalty
    Tile* myTile = getPositionTile();
    if((myTile == nullptr) || !isAlive() || !isActionInList(CreatureActionType::fight))
        return 0.0;

    CreatureRelationships* relationships = gameMap->getCreatureRelationships();
    double radius = relationships->getSettings().mCombatRadiusTiles;
    std::vector<std::pair<std::string, int32_t> > partners;
    relationships->getPartners(getName(), partners);
    std::vector<std::string> nearbyFighters;
    for(size_t i = 0; i < partners.size(); ++i)
    {
        Creature* partner = gameMap->getCreature(partners[i].first);
        if((partner == nullptr) || (partner->getSeat() != getSeat()) || !partner->isAlive() || partner->isKo()
           || !partner->getIsOnMap() || !partner->isActionInList(CreatureActionType::fight))
        {
            continue;
        }

        Tile* partnerTile = partner->getPositionTile();
        if(partnerTile == nullptr)
            continue;

        double dx = static_cast<double>(partnerTile->getX() - myTile->getX());
        double dy = static_cast<double>(partnerTile->getY() - myTile->getY());
        if((dx * dx + dy * dy) > (radius * radius))
            continue;

        nearbyFighters.push_back(partner->getName());
    }

    mCombatModifier = relationships->combatModifier(getName(), nearbyFighters);
    return mCombatModifier;
}

void Creature::addRelationshipMood(double points)
{
    if(!canHaveRelationships() || (points == 0.0))
        return;

    applyMoodEvent(points, true);
}

void Creature::reportDeathToFriends(GameEntity* killer)
{
    if(!canHaveRelationships())
        return;

    GameMap* gameMap = getGameMap();
    CreatureRelationships* relationships = gameMap->getCreatureRelationships();
    const RelationshipSettings& settings = relationships->getSettings();
    int64_t turn = gameMap->getTurnNumber();
    std::vector<std::string> friends;
    relationships->getFriends(getName(), friends);
    for(size_t i = 0; i < friends.size(); ++i)
    {
        Creature* mourner = gameMap->getCreature(friends[i]);
        if((mourner == nullptr) || (mourner == this) || (mourner->getSeat() != getSeat()) || !mourner->isAlive()
           || !mourner->canHaveRelationships())
        {
            continue;
        }

        // The partner grieves more than a friend
        double penalty = relationships->isLovers(getName(), mourner->getName()) ?
            settings.mPartnerGriefMoodPenalty : settings.mGriefMoodPenalty;
        mourner->addRelationshipMood(-penalty);
        // The grief record is saved with the state; the mood above is saved with the creature, so it is not applied again on load
        static const int32_t GRIEF_RECORD_LIMIT = 100000; // same limit as the loader (CreatureRelationships.cpp)
        int64_t grief = static_cast<int64_t>(mourner->mGriefMood) - std::llround(penalty);
        mourner->mGriefMood = static_cast<int32_t>(std::max<int64_t>(-GRIEF_RECORD_LIMIT, grief));
        if((killer != nullptr) && (killer->getSeat() != nullptr) && (killer->getSeat() != getSeat()))
        {
            mourner->mRageUntilTurn = turn + settings.mGriefRageTurns;
            mourner->mRageSeatId = killer->getSeat()->getId();
        }
    }
}

bool Creature::hasFriendDoing(CreatureActionType action, double maxTiles, bool useHomeTile) const
{
    Tile* myTile = useHomeTile ? getHomeTile() : getPositionTile();
    if(myTile == nullptr)
        return false;

    std::vector<std::string> friends;
    getGameMap()->getCreatureRelationships()->getFriends(getName(), friends);
    for(size_t i = 0; i < friends.size(); ++i)
    {
        Creature* friendCreature = getGameMap()->getCreature(friends[i]);
        if((friendCreature == nullptr) || (friendCreature->getSeat() != getSeat()) || !friendCreature->isAlive()
           || friendCreature->isKo() || !friendCreature->getIsOnMap() || !friendCreature->canHaveRelationships()
           || !friendCreature->isActionInList(action))
        {
            continue;
        }

        Tile* friendTile = useHomeTile ? friendCreature->getHomeTile() : friendCreature->getPositionTile();
        // A sleeping friend lies in its bed
        if((friendTile == nullptr) || (useHomeTile && (friendCreature->getPositionTile() != friendTile)))
            continue;

        double dx = static_cast<double>(friendTile->getX() - myTile->getX());
        double dy = static_cast<double>(friendTile->getY() - myTile->getY());
        if((dx * dx + dy * dy) <= (maxTiles * maxTiles))
            return true;
    }

    return false;
}

void Creature::reportSlapToFriends()
{
    if(!canHaveRelationships())
        return;

    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    double penalty = relationships->getSettings().mSlapFriendsMoodPenalty;
    // Only the friends that can see the slapped creature care
    std::vector<GameEntity*> seers = getGameMap()->getVisibleCreatures(getVisibleTiles(), getSeat(), false);
    for(GameEntity* seer : seers)
    {
        if((seer == this) || (seer->getObjectType() != GameEntityType::creature))
            continue;

        Creature* friendCreature = static_cast<Creature*>(seer);
        if((friendCreature->getSeat() == getSeat()) && friendCreature->isAlive()
           && relationships->isFriend(getName(), friendCreature->getName()))
        {
            friendCreature->addRelationshipMood(-penalty);
        }
    }
}

void Creature::reportSleepingNextToFriends()
{
    if(!canHaveRelationships())
        return;

    const RelationshipSettings& settings = getGameMap()->getCreatureRelationships()->getSettings();
    if(hasFriendDoing(CreatureActionType::sleep, static_cast<double>(settings.mNeighbourBedTiles), true))
        addRelationshipMood(settings.mSleepNextToFriendMood);
}

void Creature::reportEatingWithFriends()
{
    if(!canHaveRelationships())
        return;

    const RelationshipSettings& settings = getGameMap()->getCreatureRelationships()->getSettings();
    if(hasFriendDoing(CreatureActionType::eatChicken, static_cast<double>(settings.mEatTogetherTiles), false))
        addRelationshipMood(settings.mEatTogetherMood);
}

void Creature::reportLeavingToBestFriend()
{
    if(!canHaveRelationships())
        return;

    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    // The partner comes first, then the best friend
    std::string bestFriend = relationships->getPartner(getName());
    bool isPartner = !bestFriend.empty();
    if(!isPartner)
        bestFriend = relationships->getBestFriend(getName());
    if(bestFriend.empty())
        return;

    Creature* friendCreature = getGameMap()->getCreature(bestFriend);
    if((friendCreature == nullptr) || (friendCreature->getSeat() != getSeat()) || !friendCreature->isAlive()
       || friendCreature->isKo() || !friendCreature->getIsOnMap() || friendCreature->isPossessed()
       || !friendCreature->canHaveRelationships()
       || friendCreature->isActionInList(CreatureActionType::leaveDungeon))
    {
        return;
    }

    int32_t chance = isPartner ? relationships->getSettings().mLeavePartnerChancePercent :
        relationships->getSettings().mLeaveTogetherChancePercent;
    // The chance is in percent: a roll from 0 to 99 below it succeeds
    const int32_t maxPercentRoll = 99;
    if(Random::Int(0, maxPercentRoll) >= chance)
        return;

    OD_LOG_INF("creature=" + friendCreature->getName() + " leaves its dungeon together with its " +
        (isPartner ? "partner " : "best friend ") + getName());
    friendCreature->leaveDungeon();
}

double Creature::getRelationshipRageFactor(const Seat* victimSeat) const
{
    if((mRageUntilTurn <= 0) || (victimSeat == nullptr) || (victimSeat->getId() != mRageSeatId)
       || !canHaveRelationships())
    {
        return 1.0;
    }

    if(getGameMap()->getTurnNumber() >= mRageUntilTurn)
        return 1.0;

    return 1.0 + static_cast<double>(getGameMap()->getCreatureRelationships()->getSettings().mGriefRageBonusPercent) / 100.0;
}

//! \brief True if the creature can start a brawl now. The brawl of a rampage does not need the relationships to be on, the
//! other rules (no worker, no rogue, no hero, no prisoner) are the same.
bool Creature::canStartBrawl(bool rampage) const
{
    if(rampage)
    {
        Seat* seat = getSeat();
        const bool hasSeat = (seat != nullptr);
        if(!relationshipsAllowed(getIsOnServerMap(), hasSeat, hasSeat && seat->isRogueSeat(),
            hasSeat && (seat->getFaction() == "Hero"), getDefinition()->isWorker(), isInPrison()))
        {
            return false;
        }
    }
    else if(!canHaveRelationships())
    {
        return false;
    }

    BrawlCandidateState state;
    state.mAllowed = true;
    state.mOnMap = getIsOnMap();
    state.mAlive = isAlive();
    state.mKo = isKo();
    state.mPossessed = isPossessed();
    state.mBrawling = isBrawling();
    state.mHasTile = (getPositionTile() != nullptr);
    state.mFighting = isActionInList(CreatureActionType::fight) || isActionInList(CreatureActionType::fightFriendly);
    Room* room = state.mHasTile ? getPositionTile()->getCoveringRoom() : nullptr;
    state.mInArenaOrCasino = (room != nullptr) && ((room->getType() == RoomType::arena) || (room->getType() == RoomType::casino));
    state.mHp = getHP();
    state.mMaxHp = mMaxHP;
    return ::canStartBrawl(state, getBrawlSettings());
}

//! \brief Starts a brawl with the opponent. In the brawl of a rampage the rampaging creature is the aggressor and the other
//! one is the victim, which loses MoodRampageBrawlVictim when the brawl ends instead of becoming angry.
void Creature::startBrawl(Creature& opponent, bool rampage)
{
    if(!canStartBrawl(rampage) || !opponent.canStartBrawl(rampage))
        return;

    int64_t turn = getGameMap()->getTurnNumber();
    mBrawlOpponent = opponent.getName();
    mBrawlStartTurn = turn;
    opponent.mBrawlOpponent = getName();
    opponent.mBrawlStartTurn = turn;
    mBrawlRampage = rampage;
    opponent.mBrawlRampage = rampage;
    mBrawlRampageVictim = false;
    opponent.mBrawlRampageVictim = false;
    if(rampage)
    {
        // The one that does not rampage is the victim
        if(isRampaging() || !opponent.isRampaging())
            opponent.mBrawlRampageVictim = true;
        else
            mBrawlRampageVictim = true;
    }

    // Both fight to knock the other one out, the fight never kills
    Creature* creatures[2] = {this, &opponent};
    Creature* targets[2] = {&opponent, this};
    for(int i = 0; i < 2; ++i)
    {
        creatures[i]->clearDestinations(EntityAnimation::idle_anim, true, true);
        creatures[i]->clearActionQueue();
        creatures[i]->pushAction(Utils::make_unique<CreatureActionFightFriendly>(*creatures[i], targets[i], true,
            std::vector<Tile*>(), false));
    }
}

void Creature::updateBrawl()
{
    if(mBrawlOpponent.empty())
        return;

    Creature* opponent = getGameMap()->getCreature(mBrawlOpponent);
    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    if((opponent == nullptr) || (!mBrawlRampage && (relationships == nullptr)) || (opponent->mBrawlOpponent != getName()))
    {
        // The opponent is gone (or has already stopped): nothing to end for it
        mBrawlOpponent.clear();
        mBrawlRampage = false;
        mBrawlRampageVictim = false;
        return;
    }

    BrawlFighterState own;
    own.mAlive = isAlive();
    own.mKo = isKo();
    own.mPossessed = isPossessed();
    own.mHp = getHP();
    own.mMaxHp = mMaxHP;
    BrawlFighterState other;
    other.mAlive = opponent->isAlive();
    other.mKo = opponent->isKo();
    other.mPossessed = opponent->isPossessed();
    other.mHp = opponent->getHP();
    other.mMaxHp = opponent->mMaxHP;
    if(shouldStopBrawl(own, other, getGameMap()->getTurnNumber() - mBrawlStartTurn,
        isActionInList(CreatureActionType::fightFriendly), getBrawlSettings()))
    {
        endBrawl();
    }
}

void Creature::endBrawl()
{
    if(mBrawlOpponent.empty())
        return;

    std::string opponentName = mBrawlOpponent;
    mBrawlOpponent.clear();
    Creature* opponent = getGameMap()->getCreature(opponentName);
    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();

    Creature* creatures[2] = {this, nullptr};
    if((opponent != nullptr) && (opponent->mBrawlOpponent == getName()))
    {
        opponent->mBrawlOpponent.clear();
        creatures[1] = opponent;
    }

    for(int i = 0; i < 2; ++i)
    {
        Creature* creature = creatures[i];
        if((creature == nullptr) || !creature->isAlive())
            continue;

        // The fight stops (unless the creature already got something else to do), both stay angry. After the brawl of a
        // rampage only the victim loses mood, the rampaging creature stays as it is.
        if(creature->isActionInList(CreatureActionType::fightFriendly))
        {
            creature->clearDestinations(EntityAnimation::idle_anim, true, true);
            creature->clearActionQueue();
        }
        if(!creature->mBrawlRampage)
            creature->makeAngry();
        else if(creature->mBrawlRampageVictim)
            creature->applyMoodEvent(ConfigManager::getSingleton().getMoodRampageBrawlVictim(), false);
        creature->mBrawlRampage = false;
        creature->mBrawlRampageVictim = false;
    }

    if(relationships != nullptr)
    {
        relationships->changeValue(getName(), opponentName, relationships->getSettings().mBrawlValueChange,
            getGameMap()->getTurnNumber());
    }
}

bool Creature::getRelationshipState(RelationshipCreatureState& state) const
{
    state = RelationshipCreatureState();
    if(!getIsOnServerMap() || !getGameMap()->isRelationshipsEnabled())
        return false;

    GameMap* gameMap = getGameMap();
    int64_t turn = gameMap->getTurnNumber();
    state.mName = getName();
    // The captors belong to creatures that are held prisoner, which cannot have relationships
    state.mCaptors = mCaptors;
    // Every field is saved whether or not the creature can have relationships at the moment (a prisoner keeps its grief,
    // rage and brawl records). The gameplay checks that need eligibility are made where the fields are used.
    state.mGriefMood = mGriefMood;

    if(mRageUntilTurn > turn)
    {
        state.mRageTurnsLeft = mRageUntilTurn - turn;
        state.mRageSeatId = mRageSeatId;
    }

    if(!mBrawlOpponent.empty())
    {
        int64_t maxTurns = gameMap->getCreatureRelationships()->getSettings().mBrawlMaxTurns;
        state.mBrawlOpponent = mBrawlOpponent;
        state.mBrawlTurnsLeft = std::max<int64_t>(1, maxTurns - (turn - mBrawlStartTurn));
    }
    else if(!mBrawlResumeOpponent.empty())
    {
        // Saved again before the restored brawl could start
        state.mBrawlOpponent = mBrawlResumeOpponent;
        state.mBrawlTurnsLeft = std::max<int64_t>(1, mBrawlResumeTurnsLeft);
    }

    return !state.isEmpty();
}

void Creature::setRelationshipState(const RelationshipCreatureState& state)
{
    if(!getIsOnServerMap() || !getGameMap()->isRelationshipsEnabled())
        return;

    GameMap* gameMap = getGameMap();
    // Captors that are not around any more are ignored
    mCaptors.clear();
    for(size_t i = 0; i < state.mCaptors.size() && (mCaptors.size() < RelationshipCreatureState::MAX_CAPTORS); ++i)
    {
        if(gameMap->getCreature(state.mCaptors[i]) != nullptr)
            mCaptors.push_back(state.mCaptors[i]);
    }

    // The grief record is restored only as a record: the mood it came from is already in the saved mood, so no mood is applied here
    mGriefMood = state.mGriefMood;

    // The rage and the brawl are restored whether or not the creature can have relationships now (the same rule as the
    // grief record above). The gameplay checks decide when they have an effect.
    const RelationshipSettings& settings = gameMap->getCreatureRelationships()->getSettings();
    int64_t turn = gameMap->getTurnNumber();
    if((state.mRageTurnsLeft > 0) && (state.mRageSeatId >= 0))
    {
        mRageUntilTurn = turn + state.mRageTurnsLeft;
        mRageSeatId = state.mRageSeatId;
    }

    // The fight itself is not saved: the brawl starts again once both creatures are able to fight
    if(!state.mBrawlOpponent.empty() && (state.mBrawlTurnsLeft > 0) && (state.mBrawlOpponent != getName()))
    {
        static const int64_t RESUME_WAIT_TURNS = 100;
        mBrawlResumeOpponent = state.mBrawlOpponent;
        mBrawlResumeTurnsLeft = std::min(state.mBrawlTurnsLeft, settings.mBrawlMaxTurns);
        mBrawlResumeGiveUpTurn = turn + RESUME_WAIT_TURNS;
    }
}

void Creature::resumeBrawl()
{
    if(mBrawlResumeOpponent.empty())
        return;

    GameMap* gameMap = getGameMap();
    int64_t turn = gameMap->getTurnNumber();
    Creature* opponent = gameMap->getCreature(mBrawlResumeOpponent);
    bool valid = (opponent != nullptr) && (opponent->mBrawlResumeOpponent == getName()) && canHaveRelationships()
        && opponent->canHaveRelationships() && (turn < mBrawlResumeGiveUpTurn);
    if(!valid)
    {
        // The opponent is gone, was not restored as well, or the creatures did not get ready in time
        mBrawlResumeOpponent.clear();
        return;
    }

    // Only one of the two starts the brawl
    if(getName() > opponent->getName())
        return;

    // A brawl between a rampaging creature and one that is not is a rampage brawl again (the rampage itself is saved)
    const bool rampage = (isRampaging() != opponent->isRampaging());
    if(!canStartBrawl(rampage) || !opponent->canStartBrawl(rampage))
        return;

    int64_t turnsLeft = std::min(mBrawlResumeTurnsLeft, opponent->mBrawlResumeTurnsLeft);
    mBrawlResumeOpponent.clear();
    opponent->mBrawlResumeOpponent.clear();
    startBrawl(*opponent, rampage);
    if(isBrawling())
    {
        int64_t maxTurns = gameMap->getCreatureRelationships()->getSettings().mBrawlMaxTurns;
        mBrawlStartTurn = turn - std::max<int64_t>(0, maxTurns - turnsLeft);
        opponent->mBrawlStartTurn = mBrawlStartTurn;
    }
}

void Creature::reportRelationshipEvent(RelationshipEvent event, Creature& creatureA, Creature& creatureB)
{
    if(!relationshipEventAllowed(creatureA.canHaveRelationships(), creatureB.canHaveRelationships(),
        creatureA.getSeat() == creatureB.getSeat()))
    {
        return;
    }

    GameMap* gameMap = creatureA.getGameMap();
    gameMap->getCreatureRelationships()->onRelationshipEvent(event, creatureA.getName(), creatureB.getName(),
        gameMap->getTurnNumber(), creatureA.getDefinition()->getClassName(), creatureB.getDefinition()->getClassName());
}

void Creature::startConvertedRelationships()
{
    std::vector<std::string> captors;
    captors.swap(mCaptors);
    // The prison seat of the converted creature is only cleared later, so canHaveRelationships() cannot be used
    if(!getIsOnServerMap() || !getGameMap()->isRelationshipsEnabled() || (getSeat() == nullptr)
       || getSeat()->isRogueSeat() || getDefinition()->isWorker())
        return;

    GameMap* gameMap = getGameMap();
    std::vector<std::string> sameKeeper;
    for(size_t i = 0; i < captors.size(); ++i)
    {
        Creature* captor = gameMap->getCreature(captors[i]);
        if((captor != nullptr) && (captor->getSeat() == getSeat()) && captor->canHaveRelationships())
            sameKeeper.push_back(captors[i]);
    }
    gameMap->getCreatureRelationships()->startConverted(getName(), sameKeeper, gameMap->getTurnNumber());
}

void Creature::reportFightParticipants(Creature& killer)
{
    if(getDefinition()->isWorker() || !killer.canHaveRelationships() || (killer.getSeat() == getSeat()) || killer.getSeat()->isAlliedSeat(getSeat()))
        return;

    static const size_t MAX_PARTICIPANTS = 8;
    int64_t turn = getGameMap()->getTurnNumber();
    int64_t window = getGameMap()->getCreatureRelationships()->getSettings().mFightParticipantTurns;
    std::vector<Creature*> participants;
    participants.push_back(&killer);
    for(std::map<std::string, int64_t>::const_iterator it = mRecentAttackers.begin(); it != mRecentAttackers.end(); ++it)
    {
        if(participants.size() >= MAX_PARTICIPANTS)
            break;

        if((turn - it->second) > window)
            continue;

        Creature* participant = getGameMap()->getCreature(it->first);
        if((participant == nullptr) || (participant == &killer) || !participant->isAlive()
           || (participant->getSeat() != killer.getSeat()) || !participant->canHaveRelationships())
        {
            continue;
        }

        participants.push_back(participant);
    }
    mRecentAttackers.clear();

    for(size_t i = 0; i < participants.size(); ++i)
    {
        for(size_t j = i + 1; j < participants.size(); ++j)
            reportRelationshipEvent(RelationshipEvent::defeatedEnemiesTogether, *participants[i], *participants[j]);
    }
}

namespace
{
//! \brief Counts script events and records an observed spawn's actual temple tile when it is killed (server only).
void recordScriptEvent(const Creature& creature, const std::string& eventName)
{
    if(!creature.getIsOnServerMap())
        return;

    creature.getGameMap()->getLevelScript().recordEvent(creature.getName(), eventName);
    if(eventName == "killed")
    {
        creature.getGameMap()->getLevelScript().completeShotKill(creature.getName());
        int32_t templeSeat = -1;
        Tile* tile = creature.getPositionTile();
        if(tile != nullptr)
        {
            creature.getGameMap()->getLevelScript().observeCreatureDeath(creature.getName(), tile->getX(), tile->getY());
            Room* room = tile->getCoveringRoom();
            if(room != nullptr && room->getType() == RoomType::dungeonTemple && room->getSeat() != nullptr)
                templeSeat = room->getSeat()->getId();
        }
        creature.getGameMap()->getLevelScript().observeSpawnDeath(creature.getName(), templeSeat);
    }
}
} // namespace

//! \brief Tells whether damage comes from a blow (the attacker is a creature) or a shot (the attacker is a missile).
//! Traps, spells, rooms, burning and lava have no attacker of these kinds and leave no combat dirt.
//! \param attacker The entity that deals the damage, can be null.
static bool isHitByBlowOrShot(const GameEntity* attacker)
{
    if(attacker == nullptr)
        return false;

    return (attacker->getObjectType() == GameEntityType::creature) ||
           (attacker->getObjectType() == GameEntityType::missileObject);
}

//! \brief Adds the dirt of one landed blow or shot to a tile: ArenaDirtPerHit on an arena tile (so that a fight there
//! is not counted twice), CombatDirtPerHit anywhere else. The DirtFactor of the creatures is not used.
//! \param tile The tile the target stands on, can be null.
static void addHitDirt(Tile* tile)
{
    if(tile == nullptr)
        return;

    Room* room = tile->getCoveringRoom();
    if((room != nullptr) && (room->getType() == RoomType::arena))
        tile->addDirt(ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("ArenaDirtPerHit", 1.7723));
    else
        tile->addDirt(ConfigManager::getSingleton().getDirtConfigDouble("CombatDirtPerHit"));
}

//! \brief Deals the damage of an attack after the defenses and counts the fight, the knockout and the death. On the
//! server the role skill rules (applySkillDamageRules) change the damage before it reaches the hit points, the damage
//! adds aggro for the creature behind it (the attacker or the shooter of a missile; a critical hit marked with
//! markIncomingCritical gets the critical factor) on the aggro list of this creature, and a creature that is knocked
//! out or dies drops to 0 on every aggro list. Traps, spells and rooms generate no aggro. A boss that shares one pool of
//! health with the heart of its seat (getSharedBossHeart) passes the damage to that pool.
double Creature::takeDamage(GameEntity* attacker, double absoluteDamage, double physicalDamage, double magicalDamage, double elementDamage,
        Tile *tileTakingDamage, bool ko)
{
    bool wasAlive = isAlive();
    bool wasKo = isKo();
    // The critical mark of this hit (markIncomingCritical) and the block mark of the last hit are consumed here
    const bool criticalHit = mIncomingCritical;
    mIncomingCritical = false;
    mSkillBlockedHit = false;
    mNbTurnsWithoutBattle = 0;
    mFoughtSinceFightEnd = true;
    // The champion cannot be hurt
    if(getDefinition()->isChampion())
        return 0.0;

    // Remember who hurt us, to know who took part in the fight if we are defeated
    Creature* creatureAttacking = nullptr;
    if((attacker != nullptr) && (attacker->getObjectType() == GameEntityType::creature))
        creatureAttacking = static_cast<Creature*>(attacker);
    if((creatureAttacking != nullptr) && getIsOnServerMap() && getGameMap()->isRelationshipsEnabled()
       && (creatureAttacking != this) && creatureAttacking->canHaveRelationships())
    {
        int64_t turn = getGameMap()->getTurnNumber();
        int64_t window = getGameMap()->getCreatureRelationships()->getSettings().mFightParticipantTurns;
        std::map<std::string, int64_t>::iterator itAttacker = mRecentAttackers.begin();
        while(itAttacker != mRecentAttackers.end())
        {
            if((turn - itAttacker->second) > window)
                itAttacker = mRecentAttackers.erase(itAttacker);
            else
                ++itAttacker;
        }
        mRecentAttackers[creatureAttacking->getName()] = turn;
    }
    physicalDamage = std::max(physicalDamage - getPhysicalDefense(), 0.0);
    magicalDamage = std::max(magicalDamage - getMagicalDefense(), 0.0);
    elementDamage = std::max(elementDamage - getElementDefense(), 0.0);
    double totalDamage = (absoluteDamage + physicalDamage + magicalDamage + elementDamage) * getPitDamageFactor(attacker);
    // A creature that grieves for a friend hits harder against the side that killed it
    if(creatureAttacking != nullptr)
        totalDamage *= creatureAttacking->getRelationshipRageFactor(getSeat());
    // The role skill rules (marks, taunts, block, shields, reflect, the rescue from a deadly blow)
    if(wasAlive)
        totalDamage = applySkillDamageRules(attacker, totalDamage);
    double damageDone = std::min(mHp, totalDamage);
    // A boss that shares one pool of health with the heart of its seat (wing 3) passes the damage to the pool: heart
    // and boss fall together
    RoomDungeonTemple* sharedHeart = wasAlive ? getSharedBossHeart() : nullptr;
    if(sharedHeart != nullptr)
        damageDone = sharedHeart->takeSharedDamage(totalDamage, false);
    else
        mHp -= damageDone;
    if(getIsOnServerMap() && damageDone > 0.0)
        ItemEffects::onDamageDealt(attacker, *this, damageDone);
    // The damage adds aggro for the creature behind it: the attacker, or the shooter of a missile
    if(wasAlive && (damageDone > 0.0) && getIsOnServerMap())
    {
        const Creature* aggroSource = creatureAttacking;
        const MissileOneHit* aggroShot = dynamic_cast<const MissileOneHit*>(attacker);
        if((aggroSource == nullptr) && (aggroShot != nullptr) && !aggroShot->getShooterName().empty())
            aggroSource = getGameMap()->getCreature(aggroShot->getShooterName());
        if(aggroSource != nullptr)
            addAggro(*aggroSource, AggroRules::damageAggro(damageDone, criticalHit, getAggroSettings()));
    }
    // A blow or shot that lands dirties the floor where its target stands
    if(wasAlive && (damageDone > 0.0) && getIsOnServerMap() && isHitByBlowOrShot(attacker))
    {
        Tile* hitTile = (tileTakingDamage != nullptr) ? tileTakingDamage : getPositionTile();
        addHitDirt(hitTile);
    }
    if(wasAlive && (damageDone > 0.0))
    {
        recordScriptEvent(*this, "attacked");
        MissileObject* shot = attacker != nullptr && attacker->getObjectType() == GameEntityType::missileObject ?
            static_cast<MissileObject*>(attacker) : nullptr;
        Seat* attackingSeat = creatureAttacking != nullptr ? creatureAttacking->getSeat() : nullptr;
        if(attacker != nullptr && attacker->getObjectType() == GameEntityType::missileObject &&
           static_cast<MissileObject*>(attacker)->isCreatureShot())
            attackingSeat = attacker->getSeat();
        if(getIsOnServerMap() && attackingSeat != nullptr && getSeat() != nullptr && getPositionTile() != nullptr &&
           !attackingSeat->isAlliedSeat(getSeat()))
            getGameMap()->getLevelScript().observeRegionAttack(attackingSeat->getId(),
                getSeat()->getId(), getPositionTile()->getX(), getPositionTile()->getY());
        if(getIsOnServerMap() && getGameMap()->getLevelScript().hasShotObservers())
        {
            LevelScript& script = getGameMap()->getLevelScript();
            const bool ownShot = shot != nullptr && shot->isCreatureShot() && attackingSeat != nullptr &&
                getSeat() != nullptr && !attackingSeat->isAlliedSeat(getSeat());
            if(mHp <= 0)
                script.observeFatalShot(getName(), ownShot ? attackingSeat->getId() : -1);
            if(ownShot && shot->isPossessedShot())
                script.recordEvent("Seat" + std::to_string(attackingSeat->getId()), "possessedshot");
        }
    }

    // A creature that is hurt and stays up cries out; the creature that defeats an enemy laughs (the death sound of
    // the defeated one comes with the knockout or the death)
    if(wasAlive && (damageDone > 0.0) && getIsOnServerMap())
    {
        if(mHp > 0)
            fireCreatureVoice(CreatureVoice::Pain);
        else if((creatureAttacking != nullptr) && (creatureAttacking != this) && (creatureAttacking->getSeat() != nullptr)
            && (getSeat() != nullptr) && !creatureAttacking->getSeat()->isAlliedSeat(getSeat()))
            creatureAttacking->fireCreatureVoice(CreatureVoice::Laugh);
    }

    if(mHp <= 0)
    {
        interruptGhostHunt();
        // A possessed creature is not knocked out, it dies and the keeper loses mana
        if(isPossessed())
        {
            if(wasAlive && (getSeat() != nullptr))
            {
                double manaLoss = ConfigManager::getSingleton().getSpellConfigDouble("PossessDeathManaLoss");
                getSeat()->addMana(-manaLoss);
            }
        }
        // If the attacking entity is a creature and its seat is configured to KO creatures
        // instead of killing, we KO
        else if(ko && !getDefinition()->isWorker() && !getDefinition()->isUndead())
        {
            mHp = 1.0;
            recordScriptEvent(*this, "incapacitated");
            // The loser of a friendly arena fight is only knocked out for ArenaKnockOutSeconds and gets up again
            bool arenaFight = (creatureAttacking != nullptr) && (creatureAttacking->getSeat() != nullptr)
               && creatureAttacking->getSeat()->isAlliedSeat(getSeat())
               && (getPositionTile() != nullptr) && (creatureAttacking->getPositionTile() != nullptr)
               && (getPositionTile()->getCoveringRoom() != nullptr)
               && (creatureAttacking->getPositionTile()->getCoveringRoom() != nullptr)
               && (getPositionTile()->getCoveringRoom()->getType() == RoomType::arena)
               && (creatureAttacking->getPositionTile()->getCoveringRoom()->getType() == RoomType::arena);
            if(arenaFight)
            {
                // It lies ArenaKnockOutSeconds (30 s) and then gets up for CreatureGetUpSeconds (6 s) rounded up to
                // whole turns, like the loser of a tavern slap duel (decision 857)
                mKoTurnCounter = ConfigManager::getSingleton().getRoomConfigDouble("ArenaKnockOutSeconds")
                    * ODApplication::turnsPerSecond
                    + std::ceil(ConfigManager::getSingleton().getRoomConfigDouble("CreatureGetUpSeconds")
                    * ODApplication::turnsPerSecond);
                mArenaKnockOut = true;
            }
            else
            {
                mKoTurnCounter = -ConfigManager::getSingleton().getNbTurnsKoCreatureAttacked() *
                    ItemEffects::remainingFactor(*this, "QuickRise");
            }
            OD_LOG_INF("creature=" + getName() + " has been KO by " + attacker->getName());
            dropItems(false);
            dropCarriedEquipment();

            // Enemies that knock this creature out are remembered in case it is converted later
            static const size_t MAX_CAPTORS = 8;
            if((creatureAttacking != nullptr) && (creatureAttacking->getSeat() != getSeat()) && (mCaptors.size() < MAX_CAPTORS)
               && getIsOnServerMap() && getGameMap()->isRelationshipsEnabled() && creatureAttacking->canHaveRelationships()
               && (std::find(mCaptors.begin(), mCaptors.end(), creatureAttacking->getName()) == mCaptors.end()))
            {
                mCaptors.push_back(creatureAttacking->getName());
            }

            // The loser of a fight in the arena gets a worse relationship with the winner
            if(!wasKo && (creatureAttacking != nullptr) && (getPositionTile() != nullptr)
               && (creatureAttacking->getPositionTile() != nullptr)
               && (getPositionTile()->getCoveringRoom() != nullptr)
               && (creatureAttacking->getPositionTile()->getCoveringRoom() != nullptr)
               && (getPositionTile()->getCoveringRoom()->getType() == RoomType::arena)
               && (creatureAttacking->getPositionTile()->getCoveringRoom()->getType() == RoomType::arena))
            {
                reportRelationshipEvent(RelationshipEvent::arenaLoss, *this, *creatureAttacking);
            }
        }
    }

    // Being knocked out dirties the creature at once; the end of this fight then adds nothing
    if(!wasKo && getIsOnServerMap() && (isKoTemp() || isKoDeath()))
    {
        increaseCreatureDirt(ConfigManager::getSingleton().getDirtConfigDouble("CreatureDirtPerKo"));
        mDirtKoThisFight = true;
    }

    computeCreatureOverlayHealthValue();
    computeCreatureOverlayMoodValue();

    // A creature that is knocked out or dies drops to 0 on every aggro list
    if(wasAlive && !wasKo && getIsOnServerMap() && (isKo() || !isAlive()))
        removeFromAggroLists();

    if(!isAlive())
    {
        // The killing blow counts once for the debriefing (a KO does not get here)
        if(wasAlive && (attacker != nullptr) && (attacker->getSeat() != nullptr))
            attacker->getSeat()->recordCreatureKill(getSeat());
        if(wasAlive && (getSeat() != nullptr))
            ++getSeat()->getStatistics().mCreaturesLost;
        if(wasAlive && (creatureAttacking != nullptr) && getIsOnServerMap() && getGameMap()->isRelationshipsEnabled())
            reportFightParticipants(*creatureAttacking);
        if(wasAlive && getIsOnServerMap() && getGameMap()->isRelationshipsEnabled())
            reportDeathToFriends(attacker);

        if(wasAlive)
        {
            recordScriptEvent(*this, "killed");
            recordScriptEvent(*this, "incapacitated");
            // A damage over time with SPREAD_ON_DEATH jumps to an ally of the dead creature
            spreadDamageOverTimeOnDeath();
        }
        fireEntityDead();
    }

    if(!getIsOnServerMap())
        return damageDone;

    Player* player = getGameMap()->getPlayerBySeat(getSeat());
    if (player == nullptr)
        return damageDone;

    // If we are a worker attacked by a worker, we fight. Otherwise, we flee (if it is a fighter, a trap,
    // or whatever)
    if(!getDefinition()->isWorker())
        return damageDone;

    bool shouldFlee = true;
    if((attacker != nullptr) &&
       (attacker->getObjectType() == GameEntityType::creature))
    {
        Creature* creatureAttacking = static_cast<Creature*>(attacker);
        if(creatureAttacking->getDefinition()->isWorker())
        {
            // We do not flee because of this attack
            shouldFlee = false;
        }
    }

    if(shouldFlee)
    {
        flee();
        return damageDone;
    }
    return damageDone;
}

//! \brief Adds earned experience with the worn Trainer bonus.
void Creature::receiveExp(double experience)
{
    if (!std::isfinite(experience) || experience < 0 || mLevel >= MAX_LEVEL)
        return;

    // A boss keeps the level of the level file and gains no experience
    if(!BossRules::gainsExperience(mDefinition->isBoss()))
        return;

    mExp += experience * (1.0 + getItemEffect("Trainer") / 100.0);
    mNeedFireRefresh = true;
}

namespace
{
//! \brief Tells whether the cooldown of the skill shrinks with the creature level: the melee attack and the
//! ranged attacks (missile, guided bolt, grenade). Support skills and other spells keep their cooldown.
bool isLevelScaledAttack(const CreatureSkill& skill)
{
    if(dynamic_cast<const CreatureSkillMeleeFight*>(&skill) != nullptr)
        return true;

    const std::string& name = skill.getSkillName();
    return (name == "MissileLaunch") || (name == "GuidedBolt") || (name == "Grenade") || (name == "ChainLightning");
}
}

//! \brief Gets the larger skill or weapon cooldown for melee, with level scaling for attacks. The cd% passives
//! shorten the cooldown of the attack lines, FASTER_CAST the cooldown of a skill tree skill and the HASTE of a running
//! aura the cooldown of the attacks.
double Creature::getAppliedCooldownNbTurns(const CreatureSkill& skill) const
{
    uint32_t baseCooldown = skill.getCooldownNbTurns();
    if(dynamic_cast<const CreatureSkillMeleeFight*>(&skill) != nullptr)
    {
        // Melee recovery keeps the larger skill or held-weapon cooldown.
        const Weapon* weapons[2] = {mWeaponL, mWeaponR};
        uint32_t weaponCooldown = 0;
        for(const Weapon* weapon : weapons)
        {
            if(weapon == nullptr)
                continue;

            weaponCooldown = std::max(weaponCooldown, weapon->getCooldownNbTurns());
        }

        if(weaponCooldown != 0)
            baseCooldown = std::max(baseCooldown, weaponCooldown);
    }

    // The rank property FASTER_CAST of a skill of the skill tree shortens its own cooldown
    const double fasterCast = skill.getPropertyValue("FASTER_CAST", 0, 1.0);
    if(!isLevelScaledAttack(skill))
        return baseCooldown * fasterCast;

    // The cd% passives shorten the cooldown of the attack lines, to at least one turn
    double cooldown = CreatureProgression::cooldownAtLevel(baseCooldown, getLevel());
    const double cooldownPassive = getSkillPassive("cd%");
    if(cooldownPassive > 0.0 && cooldown > 0.0)
        cooldown = std::max(1.0, cooldown * (1.0 - cooldownPassive / 100.0));
    // The HASTE of a running aura lets the attacks come faster
    return cooldown * fasterCast * getSkillAttackCooldownFactor();
}

//! \brief The experience of one heal or strengthening cast in a fight (CR7): the fight experience useAttack gives one
//! attack of the creature (ArenaXpPerFightTurn times the recovery turns of the attack times the training hall
//! research) for the first usable attack line, whose recovery is the larger of its warmup and its applied cooldown.
//! The arena factors of useAttack are left out: a cast counts only in a fight (not in a friendly arena fight).
double Creature::getSkillCastExperience() const
{
    double recoveryTurns = 0.0;
    for(const CreatureSkillData& skillData : mSkillData)
    {
        if(!skillData.mTreeSkillId.empty() || !skillData.mSkill->canBeUsedBy(this) ||
           !isLevelScaledAttack(*skillData.mSkill))
        {
            continue;
        }
        recoveryTurns = std::max(static_cast<double>(skillData.mSkill->getWarmupNbTurns()),
            getAppliedCooldownNbTurns(*skillData.mSkill));
        break;
    }
    return ConfigManager::getSingleton().getRoomConfigDouble("ArenaXpPerFightTurn") * recoveryTurns
        * SkillManager::getResearchValue(getSeat(), SkillType::roomTrainingHall, 1.0, ResearchEffect::XpPerHit);
}

//! \brief Shortens the timers a skill just got by its rank properties: FASTER_CAST (the warmup; for a support skill
//! also the cooldown), COOLDOWN_PER_HIT (the cut the skill collected) and, for a heal in a fight, DOUBLE_CAST_ONCE of
//! the creature (once per fight no cooldown).
//! \param skillData The skill and its timers.
//! \param addedCooldown The cooldown that was just added.
//! \param support True for a skill used at the start of the turn (its cooldown is not the applied cooldown).
void Creature::applySkillTimerProperties(CreatureSkillData& skillData, double addedCooldown, bool support)
{
    const double fasterCast = skillData.mSkill->getPropertyValue("FASTER_CAST", 0, 1.0);
    skillData.mWarmup -= skillData.mSkill->getWarmupNbTurns() * (1.0 - fasterCast);
    double cut = mSkillCooldownCut;
    mSkillCooldownCut = 0.0;
    if(support)
    {
        cut += addedCooldown * (1.0 - fasterCast);
        if(isHealSkill(*skillData.mSkill) && isActionInList(CreatureActionType::fight) &&
           hasSkillProperty("DOUBLE_CAST_ONCE") && useOncePerFight("DOUBLE_CAST_ONCE"))
        {
            cut = addedCooldown;
        }
    }
    skillData.mCooldown -= std::max(0.0, std::min(cut, addedCooldown));
}

//! \brief Mean damage per second of the main attack line against an undefended target, without any roll.
double Creature::getRawDamagePerSecond() const
{
    // The main attack line: the melee attack, or for a creature without one its first ranged attack
    const CreatureSkillMeleeFight* melee = nullptr;
    const CreatureSkillMissileLaunch* ranged = nullptr;
    for(const CreatureSkillData& skillData : mSkillData)
    {
        if(!skillData.mSkill->canBeUsedBy(this))
            continue;

        melee = dynamic_cast<const CreatureSkillMeleeFight*>(skillData.mSkill);
        if(melee != nullptr)
            break;
    }
    if(melee == nullptr)
    {
        for(const CreatureSkillData& skillData : mSkillData)
        {
            if(!skillData.mSkill->canBeUsedBy(this) || !isLevelScaledAttack(*skillData.mSkill))
                continue;

            ranged = dynamic_cast<const CreatureSkillMissileLaunch*>(skillData.mSkill);
            if(ranged != nullptr)
                break;
        }
    }

    double minSum = 0.0;
    double maxSum = 0.0;
    const CreatureSkill* attack = nullptr;
    if(melee != nullptr)
    {
        melee->getCreatureDamageRange(*this, minSum, maxSum);
        attack = melee;
    }
    else if(ranged != nullptr)
    {
        ranged->getCreatureDamageRange(*this, minSum, maxSum);
        attack = ranged;
    }
    else
        return 0.0;

    const double hitFactor = ConfigManager::getSingleton().getAiConfigDouble("RawHitFactor");
    return hitFactor * 0.5 * (minSum + maxSum) / std::max(1.0, getAppliedCooldownNbTurns(*attack))
        * ODApplication::turnsPerSecond;
}

//! \brief Uses an attack skill on the target. An attack on an enemy ends the Invisibility spell of the attacker. The
//! rank properties FREE_ON_DEBUFFED, FASTER_CAST and COOLDOWN_PER_HIT change its mana and timers.
void Creature::useAttack(CreatureSkillData& skillData, GameEntity& entityAttack,
        Tile& tileAttack, bool ko, bool notifyPlayerIfHit)
{
    // The Invisibility spell lasts until the creature attacks an enemy or uses a skill against one
    if((entityAttack.getSeat() != nullptr) && !entityAttack.getSeat()->isAlliedSeat(getSeat()))
        endSpellInvisibility();

    // Keep ranged skills visually distinct, including shots at adjacent targets.
    const Ogre::Vector3& pos = getPosition();
    const Ogre::Vector3 target = entityAttack.getObjectType() == GameEntityType::creature ?
        entityAttack.getPosition() : Ogre::Vector3(tileAttack.getX(), tileAttack.getY(), 0);
    Ogre::Vector3 walkDirection(target.x - pos.x, target.y - pos.y, 0);
    walkDirection.normalise();
    fireAttackTurn(entityAttack.getName(), walkDirection);
    const bool ranged = skillData.mSkill->getRangeMax(this, &entityAttack) > 1.0;
    setAnimationState(ranged ? EntityAnimation::ranged_attack_anim :
        EntityAnimation::combat_attack_anim, false, walkDirection, true);
    fireCreatureSound(CreatureSound::Attack);
    setNbTurnsWithoutBattle(0);
    mFoughtSinceFightEnd = true;

    // Calculate how much damage we do.
    Tile* myTile = getPositionTile();
    float range = Pathfinding::distanceTile(*myTile, tileAttack);

    // FREE_ON_DEBUFFED of the creature waives the mana of a damage over time on a target that already carries one;
    // the skill may shorten its own cooldown while it is used (COOLDOWN_PER_HIT)
    mSkillManaWaived = (entityAttack.getObjectType() == GameEntityType::creature) &&
        hasSkillProperty("FREE_ON_DEBUFFED") && isDamageOverTimeSkill(*skillData.mSkill) &&
        static_cast<Creature&>(entityAttack).hasDamageOverTime();
    mSkillCooldownCut = 0.0;

    // The mana is paid when the shot or skill starts
    payManaFor(*skillData.mSkill);

    // We use the skill; a blast shot that explodes at once gives its COOLDOWN_PER_HIT to the collected cut
    mSkillBeingUsed = skillData.mSkill;
    skillData.mSkill->tryUseFight(*getGameMap(), this, range,
        &entityAttack, &tileAttack, ko, notifyPlayerIfHit);
    mSkillBeingUsed = nullptr;
    // The new timers are added, so the remainder of the last turn carries over (fractions are kept)
    skillData.mWarmup += skillData.mSkill->getWarmupNbTurns();
    skillData.mCooldown += getAppliedCooldownNbTurns(*skillData.mSkill);
    // The rank properties FASTER_CAST (warmup; the cooldown already has it) and COOLDOWN_PER_HIT shorten them
    applySkillTimerProperties(skillData, getAppliedCooldownNbTurns(*skillData.mSkill), false);

    // Both timers count down together; either can postpone the next attack.
    mAttackRecoveryDuration = std::max(static_cast<double>(skillData.mWarmup), skillData.mCooldown);
    mAttackRecoveryTurns = mAttackRecoveryDuration;
    ++mAttackRecoverySerial;
    mNeedFireRefresh = true;

    // Fighting is tiring
    decreaseWakefulness(ConfigManager::getSingleton().getFightWakefulnessPerAttack());
    // but gives experience per fighting turn on the training hall level; a dirty arena teaches less, and so does a
    // hangover, while a relaxed creature learns more
    double fightExp = ConfigManager::getSingleton().getRoomConfigDouble("ArenaXpPerFightTurn") * mAttackRecoveryTurns
        * SkillManager::getResearchValue(getSeat(), SkillType::roomTrainingHall, 1.0, ResearchEffect::XpPerHit);
    Room* attackRoom = (myTile == nullptr) ? nullptr : myTile->getCoveringRoom();
    if((attackRoom != nullptr) && (attackRoom->getType() == RoomType::arena))
        receiveExp(fightExp * attackRoom->getDirtOutputFactor() * getHangoverWorkFactor() * getRelaxWorkFactor());
    else
        receiveExp(fightExp);
}

//! \brief Finds an exact queued action, with specialized room work included in ordinary room-use queries.
bool Creature::isActionInList(CreatureActionType action) const
{
    for (const std::unique_ptr<CreatureAction>& ca : mActions)
    {
        if (ca.get()->getType() == action ||
            (action == CreatureActionType::useRoom && CreatureAction::isRoomWorkAction(ca->getType())))
            return true;
    }
    return false;
}

void Creature::clearActionQueue()
{
    interruptGhostHunt();
    mActions.clear();
}

bool Creature::hasActionBeenTried(CreatureActionType actionType) const
{
    if(std::find(mActionTry.begin(), mActionTry.end(), actionType) == mActionTry.end())
        return false;

    return true;
}

void Creature::pushAction(std::unique_ptr<CreatureAction>&& action)
{
    CreatureActionType actionType = action.get()->getType();
    if(std::find(mActionTry.begin(), mActionTry.end(), actionType) == mActionTry.end())
    {
        mActionTry.push_back(actionType);
    }

    // A fight or a flight on top of a toilet use gives the seat back at once
    if((actionType == CreatureActionType::fight) || (actionType == CreatureActionType::fightFriendly) ||
       (actionType == CreatureActionType::flee))
    {
        for(std::unique_ptr<CreatureAction>& lower : mActions)
        {
            if(lower->getType() == CreatureActionType::useToilet)
                static_cast<CreatureActionUseToilet*>(lower.get())->interrupt();
        }
    }

    mActions.emplace_back(std::move(action));
}

void Creature::popAction()
{
    if(mActions.empty())
    {
        OD_LOG_ERR("name=" + getName() + ", trying to pop empty action list");
        return;
    }

    mActions.pop_back();
}

bool Creature::isSandboxHeroFor(const Seat* seat) const
{
    if(!getGameMap()->isSandbox())
        return false;

    if(seat == nullptr)
        return false;

    if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
        return false;

    return SandboxMode::isHeroSeat(getSeat()) && !SandboxMode::isHeroSeat(seat);
}

bool Creature::tryPickup(Seat* seat)
{
    if(!getIsOnMap())
        return false;

    // Cannot pick up dead creatures
    if (!getGameMap()->isInEditorMode() && !isAlive())
        return false;

    if(!getGameMap()->isInEditorMode() && (mSeatPrison == nullptr) && !getSeat()->canOwnedCreatureBePickedUpBy(seat) &&
       !isSandboxHeroFor(seat))
    {
        return false;
    }

    if(!getGameMap()->isInEditorMode() && (mSeatPrison != nullptr) && !mSeatPrison->canOwnedCreatureBePickedUpBy(seat))
        return false;

    // KO creatures cannot be picked up
    if(isKo())
        return false;

    // A creature controlled by a player cannot be picked up
    if(isPossessed())
        return false;

    // The champion cannot be held in the hand
    if(getDefinition()->isChampion())
        return false;

    // A boss never leaves its boss room, so it cannot be held in the hand either
    if(getDefinition()->isBoss())
        return false;

    return true;
}

//! \brief Restores the in-hand state without repeating pickup events or statistics.
void Creature::restoreInHand()
{
    removeEntityFromPositionTile();
    mIsInHand = true;
}

void Creature::pickup()
{
    interruptGhostHunt();
    if(getIsOnServerMap())
        LevelScriptRunner::dropCarriedStone(*this);

    // Stop the creature walking and set it off the map to prevent the AI from running on it.
    removeEntityFromPositionTile();
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    mActivity = CreatureActivity();

    if(!getIsOnServerMap())
        return;

    if(getHasVisualDebuggingEntities())
        computeVisualDebugEntities();

    mIsInHand = true;
    if(getSeat() != nullptr)
        ++getSeat()->getStatistics().mCreaturesPickedUp;

    recordScriptEvent(*this, "pickedup");

    fireCreatureSound(CreatureSound::Pickup);
}

int32_t Creature::getNbRecentSlaps(int32_t nbTurns) const
{
    int64_t turnNumber = getGameMap()->getTurnNumber();
    int32_t nbSlaps = 0;
    for(int64_t slapTurn : mSlapTurns)
    {
        if(turnNumber - slapTurn <= nbTurns)
            ++nbSlaps;
    }

    return nbSlaps;
}

bool Creature::canGoThroughTile(Tile* tile) const
{
    if(tile == nullptr)
        return false;

    return getMoveSpeed(tile) > 0.0;
}

bool Creature::tryDrop(Seat* seat, Tile* tile)
{
    // check whether the tile is a ground tile ...
    if(tile->isFullTile())
        return false;

    // In editor mode, we allow creatures to be dropped anywhere they can walk
    if(getGameMap()->isInEditorMode() && canGoThroughTile(tile))
        return true;

    // we cannot drop a creature on a tile we don't see
    if(!seat->hasVisionOnTile(tile))
        return false;

    // In the sandbox, the heroes taken from the toolbox can be dropped on any ground the seat sees
    if(isSandboxHeroFor(seat) && canGoThroughTile(tile))
        return true;

    // If it is a worker, he can be dropped on dirt
    if (getDefinition()->isWorker() && (tile->getTileVisual() == TileVisual::dirtGround || tile->getTileVisual() == TileVisual::goldGround))
        return true;


    if((tile != nullptr) &&
       (tile->getCoveringRoom() != nullptr))
    {
        Room* room = tile->getCoveringRoom();
        if(room->getType() == RoomType::arena)
            return room->hasOpenCreatureSpot(this);
    }

    
    // Every creature can be dropped on allied claimed tiles
    if(tile->isClaimedForSeat(seat))
        return true;



    return false;
}

//! \brief Drops the creature and lets a worker perform at most one forced task. A creature that is stunned by the drop
//! plays the sound Combat/Stunned.
void Creature::drop(const Ogre::Vector3& v)
{
    interruptGhostHunt();
    if(getIsOnServerMap())
        getGameMap()->getLevelScript().clearFatalShot(getName());
    setPosition(v);
    if(!getIsOnServerMap())
    {
        mDropCooldown = 2;
        updateHexenHenMesh();
        return;
    }

    if(getHasVisualDebuggingEntities())
        computeVisualDebugEntities();

    fireCreatureSound(CreatureSound::Drop);

    mIsInHand = false;
    if(getSeat() != nullptr)
        ++getSeat()->getStatistics().mCreaturesDropped;

    // The creature is temporary KO
    mKoTurnCounter = mDefinition->getTurnsStunDropped();
    // It lands with a thud and is dazed for a moment
    if(getIsOnServerMap() && (mKoTurnCounter > 0))
        SoundEvents::fireAtCreature(*this, "Combat/Stunned");
    computeCreatureOverlayMoodValue();

    // Action queue should be empty but it shouldn't hurt
    clearActionQueue();

    // In editor mode, we do not check for forced actions
    if(getGameMap()->isInEditorMode())
        return;

    if(mDefinition->isWorker())
    {
        // If a worker is dropped, he will search in the tile he is and in the 4 neighboor tiles.
        // 1 - If the tile he is in a treasury and he is carrying gold, he should deposit it
        // 2 - if one of the 4 neighboor tiles is marked, he will dig
        // 3 - if there is a carryable entity where it is dropped, it should try to carry it
        // 4 - if the the tile he is in is not claimed and one of the neigbboor tiles is claimed, he will claim
        // 5 - if the the tile he is in is claimed and one of the neigbboor tiles is not claimed, he will claim
        // 6 - If the tile he is in is claimed and one of the neigbboor tiles is a not claimed wall, he will claim
        Tile* position = getPositionTile();
        Seat* seat = getSeat();
        Tile* tileMarkedDig = nullptr;
        Tile* tileMarkedDigPos = nullptr;
        int bestDigGroup = 5;
        float bestDigDistance = -1.0f;
        bool bestDigHere = false;
        Tile* tileToClaim = nullptr;
        Tile* tileWallNotClaimed = nullptr;
        std::vector<Tile*> dropWalls;
        for (Tile* tile : position->getAllNeighbors())
        {
            if(tile->getMarkedForDigging(getGameMap()->getPlayerBySeat(seat))
                )
            {
                // Check if there is room for digging
                std::vector<Tile*> tiles;
                tile->canWorkerDig(*this, tiles);
                const bool gold = tile->getType() == TileType::gold || tile->getType() == TileType::gem;
                const int group = (seat->getWorkerJobSettings().goldFirst && !gold ? 2 : 0) +
                    (tile->hasWorkerDigging() ? 1 : 0);
                for (Tile* neigh : tiles)
                {
                    float dist = Pathfinding::squaredDistanceTile(*position, *neigh);
                    const bool here = neigh == position;
                    if(tileMarkedDig != nullptr && (group > bestDigGroup ||
                       (group == bestDigGroup && bestDigHere && !here) ||
                       (group == bestDigGroup && bestDigHere == here && dist >= bestDigDistance)))
                        continue;

                    bestDigGroup = group;
                    bestDigHere = here;
                    bestDigDistance = dist;
                    tileMarkedDig = tile;
                    tileMarkedDigPos = neigh;
                }
            }
            else if(tileToClaim == nullptr &&
                tile->isClaimedForSeat(seat) &&
                position->isGroundClaimable(seat)
                )
            {
                tileToClaim = position;
            }
            else if(tileToClaim == nullptr &&
                position->isClaimedForSeat(seat) &&
                tile->isGroundClaimable(seat)
                )
            {
                tileToClaim = tile;
            }
            else if(position->isClaimedForSeat(seat) &&
                tile->isWallClaimable(seat) && tile->canWorkerClaim(*this)
                )
            {
                dropWalls.push_back(tile);
            }
        }
        if(!dropWalls.empty())
            tileWallNotClaimed = dropWalls[Random::Uint(0, dropWalls.size() - 1)];

        // We try to deposit gold if we are on a room while carrying gold
        if((mGoldCarried > 0) && (mDigRate > 0.0) &&
           (position->getCoveringRoom() != nullptr))
        {
            double deposited = position->getCoveringRoom()->depositGold(mGoldCarried, position);
            if(deposited > 0)
            {
                addGoldCarried(-deposited);
                return;
            }
        }

        std::vector<GameEntity*> carryable;
        position->fillWithCarryableEntities(this, carryable);

        // Now, we can decide
        if((tileMarkedDig != nullptr) && (tileMarkedDigPos != nullptr) && (mDigRate > 0.0))
        {
            pushAction(Utils::make_unique<CreatureActionDigTile>(*this, *tileMarkedDig, *tileMarkedDigPos, true));
            return;
        }

        if(!carryable.empty())
        {
            // The forced search uses the keeper's carry order and considers only this tile.
            pushAction(Utils::make_unique<CreatureActionSearchEntityToCarry>(*this, true));
            return;
        }

        if((tileToClaim != nullptr) && (getClaimRate() > 0.0))
        {
            pushAction(Utils::make_unique<CreatureActionClaimGroundTile>(*this, *tileToClaim));
            return;
        }

        if((tileWallNotClaimed != nullptr) && (getClaimRate() > 0.0))
        {
            pushAction(Utils::make_unique<CreatureActionClaimWallTile>(*this, *tileWallNotClaimed));
            return;
        }

        // We couldn't find why we were dropped here. Let's behave as usual
        return;
    }

    // Fighters
    // If we are dropped on a tile with a building, we notify it so that it
    // can do some special actions
    Tile* tile = getPositionTile();
    if((tile != nullptr) &&
       (tile->getCoveringBuilding() != nullptr))
    {
        Building* building = tile->getCoveringBuilding();
        building->creatureDropped(*this);
        return;
    }
}

bool Creature::resizeMeshAfterDrop()
{
    RenderManager::getSingleton().rrScaleCreature(*this);
    return false;
}


bool Creature::wallDigPath(Tile* wallTile, Tile* nTile, uint32_t slot, std::vector<Ogre::Vector2>& path,
    RoomObjectNavigation::RouteCache* routeCache)
{
    if(nTile == nullptr || wallTile == nullptr || getPositionTile() == nullptr || slot >= 3)
        return false;

    const Ogre::Vector2 facing = wallTile->getPosition2d() - nTile->getPosition2d();
    const Ogre::Vector2 sideways(-facing.y, facing.x);
    // All three standing centers stay inside the same floor tile, including narrow corridors.
    const float offset = slot == 0 ? 0.0f : (slot == 1 ? -1.0f / 3.0f : 1.0f / 3.0f);
    const Ogre::Vector2 point = nTile->getPosition2d() + facing * 0.2f + sideways * offset;
    Tile* destination = getGameMap()->getTile(Helper::round(point.x), Helper::round(point.y));
    if(destination == nullptr || !canGoThroughTile(destination) ||
        !getGameMap()->pathExists(this, getPositionTile(), destination))
        return false;
    const std::list<Tile*> tiles = getGameMap()->path(this, destination);
    tileToVector2(tiles, path, true, 0.0f);
    path.push_back(point);
    if(routeCache != nullptr)
        RoomObjectNavigation::refine(*this, path, *routeCache);
    else
        RoomObjectNavigation::refine(*this, path);
    if(!RoomObjectPath::clearPoint(RoomObjectNavigation::bodyObstacles(*this), point, facing) ||
        path.empty() || path.back() != point ||
        RoomObjectNavigation::blocked(*this, path))
    {
        path.clear();
        return false;
    }
    return true;
}

bool Creature::parkToWallTile(Tile* wallTile, Tile* nTile)
{
    const int slot = wallTile == nullptr || nTile == nullptr ? -1 : wallTile->getWorkerDiggingSlot(*this, *nTile);
    if(slot >= 0)
    {
        std::vector<Ogre::Vector2> path;
        if(!wallDigPath(wallTile, nTile, static_cast<uint32_t>(slot), path))
            return false;
        setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, false, true);
        pushAction(Utils::make_unique<CreatureActionParkToTile>(*this));
        return true;
    }
    if(nTile == nullptr || wallTile == nullptr )
        return false;

    Tile *posTile = getPositionTile();
    if(posTile == nullptr)
        return false;

    Ogre::Vector2 parkingPoint;
    // Stay well in front of the wall: the dig animation reaches forward, and 0.4 left only a tenth of a tile
    // to the edge, so the worker stood half inside the block
    static const double parkingShare = 0.2;
    parkingPoint = (wallTile->getPosition2d() - nTile->getPosition2d())*parkingShare + nTile->getPosition2d() ;

    
    std::list<Tile*> result = getGameMap()->path(this, nTile);

    std::vector<Ogre::Vector2> path;
    tileToVector2(result, path, true, 0.0);
    
    path.push_back(parkingPoint);
    
    setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path,false);

    pushAction(Utils::make_unique<CreatureActionParkToTile>(*this));    
    return true;
}

//! \brief Finds an ordinary walking route, keeping spa mud and tavern furniture closed to fallback routes.
bool Creature::setDestination(Tile* tile)
{
    if(tile == nullptr)
        return false;

    Tile *posTile = getPositionTile();
    if(posTile == nullptr)
        return false;

    std::list<Tile*> result = getGameMap()->path(this, tile);

    std::vector<Ogre::Vector2> path;
    tileToVector2(result, path, true, 0.0);
    setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path,true);
    if(!isMoving() && posTile != tile)
    {
        if(path.empty())
        {
            OD_LOG_INF("creature=" + getName() + " has no tile path from " + Tile::displayAsString(posTile)
                + " to " + Tile::displayAsString(tile));
            return false;
        }

        // The plain tile path runs through the middle of its tiles. Tavern furniture stays closed to it: a creature
        // waits for a way around rather than walk through a table, keg or counter. It may only leave its own tile.
        for(Tile* step : result)
        {
            if((step != posTile) && RoomSpa::isPoolTile(step))
                return false;
            Room* room = step->getCoveringRoom();
            if((step != posTile) && (room != nullptr) && (room->getType() == RoomType::tavern) &&
               static_cast<RoomTavern*>(room)->hasFurnitureOn(step))
            {
                OD_LOG_INF("creature=" + getName() + " has no way around the tavern furniture on " + Tile::displayAsString(step));
                return false;
            }
        }

        // The tile path exists but the refinement around room objects found no route
        // (for example because the tile center is covered by an object). We walk the
        // tile path as it is instead of failing the whole action.
        OD_LOG_INF("creature=" + getName() + " walks the unrefined tile path from " + Tile::displayAsString(posTile)
            + " to " + Tile::displayAsString(tile));
        setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true, true);
        if(!isMoving())
            return false;
    }
    pushAction(Utils::make_unique<CreatureActionWalkToTile>(*this));
    return true;
}

bool Creature::keepOffWalls()
{
    if(!getIsOnServerMap() || !getIsOnMap() || !isAlive() || mIsInHand || mIsCarried || mIsBeingDragged ||
       (mJumpTurnsLeft > 0) || getGameMap()->isInEditorMode())
        return false;

    Tile* wallTile = getPositionTile();
    // A tile that holds a building (a door, a cell) is the building's business
    if((wallTile == nullptr) || !wallTile->isFullTile() || (wallTile->getCoveringBuilding() != nullptr))
        return false;

    const Ogre::Vector3 position = getPosition();
    Tile* best = nullptr;
    double bestDistance = 0.0;
    const int range = 8;
    for(int dy = -range; dy <= range; ++dy)
    {
        for(int dx = -range; dx <= range; ++dx)
        {
            Tile* tile = getGameMap()->getTile(wallTile->getX() + dx, wallTile->getY() + dy);
            if((tile == nullptr) || tile->isFullTile() || !canGoThroughTile(tile))
                continue;

            const double distance = (static_cast<double>(tile->getX()) - position.x) * (static_cast<double>(tile->getX()) - position.x) +
                (static_cast<double>(tile->getY()) - position.y) * (static_cast<double>(tile->getY()) - position.y);
            if((best == nullptr) || (distance < bestDistance))
            {
                best = tile;
                bestDistance = distance;
            }
        }
    }
    if(best == nullptr)
        return false;

    OD_LOG_INF("creature=" + getName() + " stood on the wall " + Tile::displayAsString(wallTile) + ", moved to "
        + Tile::displayAsString(best));
    clearActionQueue();
    clearDestinations(EntityAnimation::idle_anim, true, true);
    const Ogre::Vector3 destination(static_cast<Ogre::Real>(best->getX()), static_cast<Ogre::Real>(best->getY()), position.z);
    setPosition(destination);
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::entityTeleported, seat->getPlayer());
        serverNotification->mPacket << getName() << destination;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
    return true;
}

void Creature::checkWalkPathIsStillValid()
{
    if(mWalkQueue.empty())
        return;

    bool isPathBlocked = false;
    for(const Ogre::Vector2& step : mWalkQueue)
    {
        Tile* tile = getGameMap()->getTile(Helper::round(step.x), Helper::round(step.y));
        if(tile == nullptr)
            continue;

        if(canGoThroughTile(tile))
            continue;

        // A building that does not let the creature through (closed door, prison) is meant to stop it
        if(tile->getCoveringBuilding() != nullptr)
            continue;

        isPathBlocked = true;
        break;
    }

    if(!isPathBlocked)
        return;

    const Ogre::Vector2& lastStep = mWalkQueue.back();
    Tile* destination = getGameMap()->getTile(Helper::round(lastStep.x), Helper::round(lastStep.y));

    OD_LOG_INF("creature=" + getName() + " cannot walk its path anymore, destination="
        + Tile::displayAsString(destination));

    // Stop where we are rather than walk into what is now lava or water
    clearDestinations(EntityAnimation::idle_anim, true, true);

    if((destination == nullptr) || !canGoThroughTile(destination))
        return;

    std::list<Tile*> result = getGameMap()->path(this, destination);
    if(result.size() <= 1)
        return;

    std::vector<Ogre::Vector2> path;
    tileToVector2(result, path, true, 0.0);
    setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
}

//! \brief Applies lava damage using the configured level scaling.
void Creature::applyLavaDamage()
{
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return;

    if(myTile->getTileVisual() != TileVisual::lavaGround)
        return;

    if(myTile->getCoveringBuilding() != nullptr)
        return;

    if(getMoveSpeedLava() > 0.0)
        return;

    double lavaDamagePerSecond = ConfigManager::getSingleton().getLavaDamagePerSecond();
    if(ConfigManager::getSingleton().getLavaDamageScalesWithHp())
        lavaDamagePerSecond *= CreatureProgression::hpMultiplier(getLevel());
    takeDamage(nullptr, lavaDamagePerSecond / ODApplication::turnsPerSecond, 0.0, 0.0, 0.0, myTile, false);
}

bool Creature::wanderRandomly(const std::string& animationState)
{
    // We pick randomly a visible tile far away (at the end of visible tiles)
    if(mTilesWithinSightRadius.empty())
        return false;

    // Add reachable tiles only before searching for one of them
    std::vector<Tile*> reachableTiles;
    for (Tile* tile: mTilesWithinSightRadius)
    {
        // Only tiles the creature can enter are valid destinations (see handleIdleAction)
        if (canGoThroughTile(tile) && getGameMap()->pathExists(this, getPositionTile(), tile))
            reachableTiles.push_back(tile);
    }

    if (reachableTiles.empty())
        return false;

    // A random walking target must be a tile with a free standing point, not one covered by furniture
    RoomObjectNavigation::keepTilesWithStandingPosition(*this, reachableTiles);
    Tile* tileDestination = reachableTiles[Random::Uint(0, reachableTiles.size() - 1)];
    setDestination(tileDestination);
    return false;
}

bool Creature::isAttackable(Tile* tile, Seat* seat) const
{
    if(mHp <= 0.0)
        return false;

    // KO Creature to death creatures are not a threat and cannot be attacked. However, temporary KO can be
    if(mKoTurnCounter < 0)
        return false;

    // Creatures in prison are not a treat and cannot be attacked
    if(mSeatPrison != nullptr)
        return false;

    return true;
}

//! \brief Identifies knocked-out patients and intact corpses for transport.
EntityCarryType Creature::getEntityCarryType(Creature* carrier)
{
    // A creature knocked out to death is carried to a prison when it is an enemy. A creature of the seat of the
    // carrier is not carried: it is pulled to its own bed (same priority as before), and without an own bed it is
    // not touched and dies where it lies
    if(mKoTurnCounter < 0)
    {
        if((carrier != nullptr) && (carrier->getSeat() == getSeat()))
            return (isKoToDeathForBedPull() || RoomInfirmary::wouldAccept(*this)) ? EntityCarryType::koCreature : EntityCarryType::notCarryable;

        return EntityCarryType::koCreature;
    }

    // Only an intact, unconsumed body can still be carried.
    if(getHP() <= 0.0 && !getDefinition()->isWorker() && !getDefinition()->isUndead())
        return (mDecayTurns < 0.0 && mDeathCounter != std::numeric_limits<unsigned int>::max()) ?
            EntityCarryType::corpse : EntityCarryType::notCarryable;

    return EntityCarryType::notCarryable;
}

bool Creature::hasOwnBedInDormitory() const
{
    return (mHomeTile != nullptr) && (mHomeTile->getCoveringRoom() != nullptr) &&
        (mHomeTile->getCoveringRoom()->getType() == RoomType::dormitory) &&
        (mHomeTile->getCoveringRoom()->getSeat() == getSeat());
}

//! \brief Determines whether an own knocked-out creature can be pulled to its bed.
bool Creature::isKoToDeathForBedPull() const
{
    if(!getIsOnServerMap() || !getIsOnMap() || !isAlive() || (mKoTurnCounter >= 0) || mIsBeingDragged || mIsInHand ||
       isPossessed() || isInPrison())
    {
        return false;
    }

    // Only a creature with its own bed is pulled to the dormitory.
    if(!hasOwnBedInDormitory())
        return false;

    double enemyRadius = ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("DormitoryWoundedCarryEnemyRadius", WOUNDED_CARRY_ENEMY_RADIUS_DEFAULT);
    return !isHostileNear(enemyRadius);
}

bool Creature::isHostileNear(double radius) const
{
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return false;

    double squaredRadius = radius * radius;
    const std::vector<Creature*>& creatures = getGameMap()->getCreatures();
    for(Creature* other : creatures)
    {
        if((other == this) || !other->isAlive() || !other->getIsOnMap() || other->isKo())
            continue;

        // Workers are no threat
        if(other->getDefinition()->isWorker())
            continue;

        if(getSeat()->isAlliedSeat(other->getSeat()))
            continue;

        Tile* otherTile = other->getPositionTile();
        if(otherTile == nullptr)
            continue;

        if(Pathfinding::squaredDistanceTile(*myTile, *otherTile) <= squaredRadius)
            return true;
    }
    return false;
}

//! \brief Pauses corpse time while the worker carries the creature.
void Creature::notifyEntityCarryOn(Creature* carrier)
{
    mIsCarried = true;
    mCorpseCarrierName = carrier->getName();
    removeEntityFromPositionTile();
}

//! \brief Resumes corpse time at the worker delivery or interruption position.
void Creature::notifyEntityCarryOff(const Ogre::Vector3& position)
{
    mIsCarried = false;
    mCorpseCarrierName.clear();
    mPosition = position;
    addEntityToPositionTile();
}

//! \brief Pauses and records a corpse transport while it is pulled on the map.
void Creature::notifyCorpseDragStart(const Creature& carrier, bool forced)
{
    mIsCarried = true;
    mCorpseCarrierName = forced ? std::string() : carrier.getName();
}

//! \brief Resumes the corpse timer after its ground transport ends.
void Creature::notifyCorpseDragEnd()
{
    mIsCarried = false;
    mCorpseCarrierName.clear();
}

//! \brief Starts a ground pull while retaining the creature's position on the map.
void Creature::notifyDragStart(const Creature& worker, double pullerDirtFactor)
{
    mIsBeingDragged = true;
    mDragWorkerName = worker.getName();
    mNeedFireRefresh = true;
    mDragDirtFactor = pullerDirtFactor;

    // The creature lies on the map and follows the worker's path; a knockout countdown continues.
    if(getIsOnServerMap())
    {
        clearDestinations(EntityAnimation::idle_anim, true, true);
        clearActionQueue();
    }
}

//! \brief Releases animated hand contact while retaining the delivery and saved carrier reservation.
void Creature::notifyDragLaying()
{
    mDragWorkerName.clear();
    mNeedFireRefresh = true;
}

//! \brief Ends a ground pull and permits knocked-out creatures to be picked up again immediately.
void Creature::notifyDragEnd()
{
    if(!mIsBeingDragged)
        return;

    mIsBeingDragged = false;
    mDragWorkerName.clear();
    mNeedFireRefresh = true;
    mDragDirtFactor = 1.0;
}

bool Creature::setDragDestination(Tile* tile)
{
    if(tile == nullptr)
        return false;

    Tile* posTile = getPositionTile();
    if(posTile == nullptr)
        return false;

    std::list<Tile*> result = getGameMap()->path(this, tile);

    std::vector<Ogre::Vector2> path;
    tileToVector2(result, path, true, 0.0);
    setWalkPath(EntityAnimation::drag_anim, EntityAnimation::idle_anim, true, true, path, true);
    return isMoving() || (posTile == tile);
}

//! \brief Returns whether a one-task hand-drop transport is running.
bool Creature::hasForcedWorkerCarry() const
{
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType() == CreatureActionType::carryEntity &&
           static_cast<const CreatureActionCarryEntity&>(*action).isForced())
            return true;
    return false;
}

void Creature::carryEntity(GameEntity* carriedEntity)
{
    if(!getIsOnServerMap())
        return;

    OD_ASSERT_TRUE(carriedEntity != nullptr);
    OD_ASSERT_TRUE(mCarriedEntity == nullptr);
    mCarriedEntity = nullptr;
    if(carriedEntity == nullptr)
        return;

    // We remove the carried entity from the clients gamemaps as well as the carrier
    // and we send the carrier creation message (that will embed the carried)
    carriedEntity->fireRemoveEntityToSeatsWithVision();
    // We only notify seats that already had vision. We copy the seats with vision list
    // because fireRemoveEntityToSeatsWithVision will empty it.
    std::vector<Seat*> seatsWithVision = mSeatsWithVisionNotified;
    // We remove ourself and send the creation
    fireRemoveEntityToSeatsWithVision();
    mCarriedEntity = carriedEntity;
    notifySeatsWithVision(seatsWithVision);
}

void Creature::releaseCarriedEntity()
{
    if(!getIsOnServerMap())
        return;

    GameEntity* carriedEntity = mCarriedEntity;
    mCarriedEntity = nullptr;
    if(carriedEntity == nullptr)
    {
        OD_LOG_ERR("name=" + getName());
        return;
    }

    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::releaseCarriedEntity, seat->getPlayer());
        serverNotification->mPacket << getName() << carriedEntity->getObjectType();
        serverNotification->mPacket << carriedEntity->getName();
        serverNotification->mPacket << mPosition;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief True if the keeper of the given seat may slap this creature now (never a boss, a possessed or a dead one).
bool Creature::canSlap(Seat* seat)
{
    Tile* tile = getPositionTile();
    if(tile == nullptr)
    {
        OD_LOG_ERR("entityName=" + getName());
        return false;
    }

    if(mDropCooldown > 0)
        return false;

    if(getGameMap()->isInEditorMode())
        return true;

    if(getHP() <= 0.0)
        return false;

    // A creature controlled by a player cannot be slapped
    if(isPossessed())
        return false;

    // The keeper's hand never slaps a boss
    if(mDefinition->isBoss())
        return false;

    // If the creature is in prison, it can be slapped by the jail owner only
    if(mSeatPrison != nullptr)
        return (mSeatPrison == seat);

    // Only the owning player can slap a creature
    if(getSeat() != seat)
        return false;

    return true;
}

//! \brief Applies a keeper slap and keeps the configured number of remembered slaps.
void Creature::slap()
{
    if(!getIsOnServerMap())
        return;

    fireCreatureSound(CreatureSound::Slap);

    // In editor mode, we remove the creature
    if(getGameMap()->isInEditorMode())
    {
        removeFromGameMap();
        deleteYourself();
        return;
    }

    // A slap sends the champion away
    if(getDefinition()->isChampion())
    {
        dismissChampion();
        return;
    }

    // A slap stops a brawl
    if(!mBrawlOpponent.empty())
        endBrawl();
    mBrawlResumeOpponent.clear();

    if(getSeat() != nullptr)
        ++getSeat()->getStatistics().mCreaturesSlapped;

    recordScriptEvent(*this, "slapped");

    CreatureEffectSlap* effect = new CreatureEffectSlap(
        ConfigManager::getSingleton().getSlapEffectDuration(), "");
    addCreatureEffect(effect);

    // A slap costs mood, but only while fewer than the allowed number of slaps happened within its time
    for(const CreatureMood* mood : mDefinition->getCreatureMoods())
    {
        const CreatureMoodSlapped* slapped = dynamic_cast<const CreatureMoodSlapped*>(mood);
        if((slapped != nullptr) && (getNbRecentSlaps(slapped->getDurationTurns()) < slapped->getMaxSlaps()))
            applyMoodEvent(slapped->getJump(), true);
    }

    // We remember the slap to count the slaps that cost mood. Only the latest ones are kept
    mSlapTurns.push_back(getGameMap()->getTurnNumber());
    if(mSlapTurns.size() > ConfigManager::getSingleton().getSlapMemoryMax())
        mSlapTurns.erase(mSlapTurns.begin());

    // The friends that see the slap are upset
    reportSlapToFriends();

    mHp -= ConfigManager::getSingleton().getSlapDamage();
    computeCreatureOverlayHealthValue();
}

void Creature::fireAddEntity(Seat* seat, bool async, NodeType nt )
{
    if(async)
    {
        ServerNotification serverNotification(
            ServerNotificationType::addEntity, seat->getPlayer());
        serverNotification.mPacket << nt;          
        exportHeadersToPacket(serverNotification.mPacket);
        exportToPacket(serverNotification.mPacket, seat);
        ODServer::getSingleton().sendAsyncMsg(serverNotification);

        if(mCarriedEntity != nullptr)
        {
            OD_LOG_ERR("Trying to fire add creature in async mode name=" + getName() + " while carrying " + mCarriedEntity->getName());
        }

        // The jump that is running is sent after the entity data (queued: the creature is on the client by then)
        if(isJumping())
            sendJumpNotificationTo(seat);
        return;
    }

    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::addEntity, seat->getPlayer());
    serverNotification->mPacket << nt;      
    exportHeadersToPacket(serverNotification->mPacket);
    exportToPacket(serverNotification->mPacket, seat);
    ODServer::getSingleton().queueServerNotification(serverNotification);

    // A seat that gains sight in the middle of a jump gets the running arc after the entity data
    if(isJumping())
        sendJumpNotificationTo(seat);

    if(mCarriedEntity != nullptr)
    {
        mCarriedEntity->addSeatWithVision(seat, false);

        serverNotification = new ServerNotification(
            ServerNotificationType::carryEntity, seat->getPlayer());
        serverNotification->mPacket << getName() << mCarriedEntity->getObjectType();
        serverNotification->mPacket << mCarriedEntity->getName();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

void Creature::fireRemoveEntity(Seat* seat,NodeType nt)
{
    // If we are carrying an entity, we release it first, then we can remove it and us
    if(mCarriedEntity != nullptr)
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::releaseCarriedEntity, seat->getPlayer());
        serverNotification->mPacket << getName() << mCarriedEntity->getObjectType();
        serverNotification->mPacket << mCarriedEntity->getName();
        serverNotification->mPacket << mPosition;
        ODServer::getSingleton().queueServerNotification(serverNotification);

        mCarriedEntity->removeSeatWithVision(seat);
    }

    const std::string& name = getName();
    ServerNotification *serverNotification = new ServerNotification(
        ServerNotificationType::removeEntity, seat->getPlayer());
    GameEntityType type = getObjectType();
    serverNotification->mPacket << type;
    serverNotification->mPacket << name;
    serverNotification->mPacket << NodeType::MTILES_NODE;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

void Creature::fireCreatureRefreshIfNeeded()
{
    const CreatureActivity activity = getActivity();
    if(!(mActivity == activity))
    {
        mActivity = activity;
        mNeedFireRefresh = true;
    }

    // The carried gold is sent with the update, only when the amount changed
    if(mGoldCarried != mGoldCarriedNotified)
    {
        mGoldCarriedNotified = mGoldCarried;
        mNeedFireRefresh = true;
    }

    if(!mNeedFireRefresh)
        return;

    mNeedFireRefresh = false;
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        const std::string& name = getName();
        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::entitiesRefresh, seat->getPlayer());
        uint32_t nbCreature = 1;
        serverNotification->mPacket << nbCreature;
        serverNotification->mPacket << GameEntityType::creature;
        serverNotification->mPacket << name;
        exportToPacketForUpdate(serverNotification->mPacket, seat);
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgTookFee(int goldTaken)
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureLeft, getPositionTile(), this, -1, static_cast<double>(goldTaken),
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    std::string suffix;
    // We don't display the same message if we have taken all our fee or only a part of it
    if(getGoldFee() <= 0)
        suffix = Translation::makeReference("msg.creature.fee.all", {{"gold", Helper::toString(goldTaken)}});
    else
        suffix = Translation::makeReference("msg.creature.fee.part", {{"gold", Helper::toString(goldTaken)}});

    getSeat()->getPlayer()->notifyCreatureEvent(*this, suffix);
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgLeftDungeon()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureLeft, getPositionTile(), this, -1, 0.0,
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.left"));
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgLeavingDungeon()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureLeft, getPositionTile(), this, -1, 0.0,
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.leaving"));
    getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::CreatureLeaving);
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgBecameRogue()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureLeft, getPositionTile(), this, -1, 0.0,
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.uncontrolled"));
    getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::CreatureUncontrolled);
}

//! \brief Reports the rampage of the creature to its human keeper.
void Creature::fireChatMsgRampaging()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
        return;

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.rampaging"));
    getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::CreatureRampaging);
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgUnhappy()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureMood, getPositionTile(), this, -1, static_cast<double>(getMoodValue()),
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.unhappy"));
    getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::CreatureUnhappy);
}

//! \brief Reports the creature notice to its human keeper or queues the matching AI event.
void Creature::fireChatMsgFurious()
{
    if(getSeat()->getPlayer() == nullptr)
        return;
    if(getSeat()->getPlayer()->getHasLost())
        return;
    if(!getSeat()->getPlayer()->getIsHuman())
    {
        AiEvent event = {AiEventType::CreatureMood, getPositionTile(), this, -1, static_cast<double>(getMoodValue()),
            getGameMap()->getTurnNumber() / static_cast<double>(ODApplication::turnsPerSecond)};
        getGameMap()->notifyAi(*getSeat()->getPlayer(), event);
        return;
    }

    getSeat()->getPlayer()->notifyCreatureEvent(*this, Translation::makeReference("msg.creature.furious"));
    getGameMap()->fireKeeperLine(getSeat()->getPlayer(), SoundRelativeKeeperStatements::CreatureFurious);
}

//! \brief Resolves the definition and builds authoritative server stats while preserving received client summaries.
void Creature::setupDefinition(GameMap& dtc, const CreatureDefinition& defaultWorkerCreatureDefinition)
{
    bool setHpToStrHp = false;
    if(mDefinition == nullptr)
    {
        // If the classname corresponds to the default worker CreatureDefinition, we use
        // the dedicated class. The correct one will be set after the seat is initialized
        if(!mDefinitionString.empty() &&  mDefinitionString.compare(ConfigManager::DefaultWorkerCreatureDefinition) != 0)
        {
            mDefinition = dtc.getClassDescription(mDefinitionString);
        }
        else
        {
            // If we are in editor mode, we take the default worker class. Otherwise, we take
            // the default worker from the seat faction
            if(dtc.isInEditorMode() || !mSeat)
                mDefinition = &defaultWorkerCreatureDefinition;
            else
                mDefinition = getSeat()->getWorkerClassToSpawn();
        }

        if(mDefinition == nullptr)
        {
            OD_LOG_ERR("Definition=" + mDefinitionString);
            return;
        }

        // Non-thirsty types clear ordinary saved thirst; GhostRevival restores the explicitly required value afterwards.
        if(!mDefinition->hasThirst())
            mThirst = 0.0;
        if(mRevivalThirstFromSave)
        { mThirst=mSavedRevivalThirst;mRevivalThirstFromSave=false; }

        if(getIsOnServerMap())
        {
            setHpToStrHp = true;

            // name
            if (getName().compare("autoname") == 0)
            {
                std::string name = getGameMap()->nextUniqueNameCreature(mDefinition->getClassName());
                setName(name);
            }

            // Loaded creature: old saves and creatures spawned without a manifest get a stable appearance
            assignAppearance(false);
        }
    }

    if(getIsOnServerMap())
    {
        for(const CreatureSkill* skill : mDefinition->getCreatureSkills())
        {
            CreatureSkillData skillData(skill, getAppliedCooldownNbTurns(*skill), 0);
            mSkillData.push_back(skillData);
        }

        // The skill tree: personal seed, free rank of the pre-skill and the points the level has paid
        initSkillBuild();
    }

    if(getIsOnServerMap())
        buildStats();
    else
        resizePotionSlots();

    // Now, the max hp is known. If needed, we set it
    if(setHpToStrHp)
    {
        if(mHpString.compare("max") == 0)
            mHp = mMaxHP;
        else
            mHp = Helper::toDouble(mHpString);

        computeCreatureOverlayHealthValue();
        if(!isAlive() && mDeathCounter != 0)
        {
            const std::string& animation = mDecayTurns >= 0.0 ? EntityAnimation::rot_anim : EntityAnimation::die_anim;
            clearDestinations(animation, false, false);
            setAnimationState(animation, false, Ogre::Vector3::ZERO, false);
            // A body lies at once: its death clip starts at the last frame (the decay clip seeks its own time)
            if(animation == EntityAnimation::die_anim)
                setAnimationTime(LOADED_LYING_CLIP_SECONDS);
        }
        else if(isAlive() && (mKoTurnCounter != 0))
        {
            // A creature that was knocked out or lay dying when the game was saved lies at once after loading. It used
            // to stand until it got up or died and only then fell over (decision 991). An arena loser that was already
            // getting up goes on getting up.
            const double getUpTurns = std::ceil(ConfigManager::getSingleton().getRoomConfigDouble("CreatureGetUpSeconds")
                * ODApplication::turnsPerSecond);
            const bool gettingUp = mArenaKnockOut && (mKoTurnCounter > 0.0) && (mKoTurnCounter <= getUpTurns);
            const std::string& animation = gettingUp ? EntityAnimation::getup_anim : EntityAnimation::die_anim;
            clearDestinations(animation, false, false);
            setAnimationState(animation, false, Ogre::Vector3::ZERO, false);
            if(!gettingUp)
                setAnimationTime(LOADED_LYING_CLIP_SECONDS);
        }

        // The mana comes from the save, or the pool is full (old saves and creatures from a level file)
        if(mManaFromSave)
            mMana = std::min(mMana, getMaxMana());
        else
            mMana = getMaxMana();
        mManaRingStepNotified = manaRingStep(mMana, getMaxMana());
    }
}

//! \brief Server side. Sends the shared sound of the event and, for the events with an own sound of the class, that own
//! sound (fireCreatureVoice) to the human seats that see the creature.
void Creature::fireCreatureSound(CreatureSound sound)
{
    Tile* posTile = getPositionTile();
    if(posTile == nullptr)
        return;

    std::string soundFamily;
    // The own sound of the class that plays together with the shared sound (owner decision E19), nbVoices for none
    CreatureVoice voice = CreatureVoice::nbVoices;
    switch(sound)
    {
        case CreatureSound::Pickup:
            soundFamily = getDefinition()->getSoundFamilyPickup();
            voice = CreatureVoice::PickedUp;
            break;
        case CreatureSound::Drop:
            soundFamily = getDefinition()->getSoundFamilyDrop();
            voice = CreatureVoice::Dropped;
            break;
        case CreatureSound::Attack:
            soundFamily = getDefinition()->getSoundFamilyAttack();
            voice = CreatureVoice::AttackGrunt;
            break;
        case CreatureSound::Die:
            soundFamily = getDefinition()->getSoundFamilyDie();
            voice = CreatureVoice::Death;
            break;
        case CreatureSound::Slap:
            soundFamily = getDefinition()->getSoundFamilySlap();
            voice = CreatureVoice::Slapped;
            break;
        case CreatureSound::Dig:
            soundFamily = "Default/Dig";
            break;
        case CreatureSound::Relieve:
            soundFamily = "Default/Relieve";
            break;
        case CreatureSound::Clean:
            soundFamily = "Default/Clean";
            break;
        case CreatureSound::Drink:
            soundFamily = "Default/Drink";
            voice = CreatureVoice::Drink;
            break;
        default:
            OD_LOG_ERR("Wrong CreatureSound value=" + Helper::toString(static_cast<uint32_t>(sound)));
            return;
    }

    if(voice != CreatureVoice::nbVoices)
        fireCreatureVoice(voice);

    std::string soundComplete = "Creatures/" + soundFamily;
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification *serverNotification = new ServerNotification(
            ServerNotificationType::playSpatialSound, seat->getPlayer());
        serverNotification->mPacket << soundComplete << posTile->getX() << posTile->getY();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Server side. Sends the own sound of the class for one category to the human seats that see the creature,
//! unless the class has none or the category played less than its minimum gap ago.
void Creature::fireCreatureVoice(CreatureVoice voice)
{
    if(!getIsOnServerMap() || (voice == CreatureVoice::nbVoices) || (voice == CreatureVoice::Sleep))
        return;

    Tile* posTile = getPositionTile();
    if(posTile == nullptr)
        return;

    const std::string& family = getDefinition()->getVoiceSoundFamily(voice);
    if(family.empty() || (family == NO_VOICE_SOUND))
        return;

    // The minimum gap of the category keeps frequent events from repeating the sound constantly
    const uint32_t index = static_cast<uint32_t>(voice);
    const int64_t turn = getGameMap()->getTurnNumber();
    const int64_t gapTurns = static_cast<int64_t>(std::ceil(VOICE_MIN_GAP_SECONDS[index] * ODApplication::turnsPerSecond));
    std::map<uint32_t, int64_t>::iterator last = mLastVoiceTurns.find(index);
    if((gapTurns > 0) && (last != mLastVoiceTurns.end()) && ((turn - last->second) < gapTurns))
        return;
    mLastVoiceTurns[index] = turn;

    const std::string soundComplete = "Creatures/" + family;
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if((seat->getPlayer() == nullptr) || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::playSpatialSound, seat->getPlayer());
        serverNotification->mPacket << soundComplete << posTile->getX() << posTile->getY();
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }
}

//! \brief Client side. Keeps the snore loop of the class playing while the sleep clip is shown (at most
//! MAX_SLEEP_SOUNDS loops at once on the client) and stops it when the creature wakes up.
void Creature::updateSleepSound()
{
    const std::string& family = getDefinition()->getVoiceSoundFamily(CreatureVoice::Sleep);
    const bool sleeping = (getAnimationStateName() == EntityAnimation::sleep_anim) && !family.empty()
        && (family != NO_VOICE_SOUND);
    if(!sleeping)
    {
        stopSleepSound();
        return;
    }

    SoundEffectsManager* sounds = SoundEffectsManager::getSingletonPtr();
    if(sounds == nullptr)
        return;

    if(mSleepSound != 0)
    {
        sounds->setSpatialLoopPosition(mSleepSound, getPosition().x, getPosition().y);
        return;
    }

    if(gSleepSoundCount >= MAX_SLEEP_SOUNDS)
        return;

    mSleepSound = sounds->startSpatialLoop("Creatures/" + family, getPosition().x, getPosition().y);
    if(mSleepSound != 0)
        ++gSleepSoundCount;
}

//! \brief Client side. Stops the snore loop of the creature if one plays.
void Creature::stopSleepSound()
{
    if(mSleepSound == 0)
        return;

    SoundEffectsManager* sounds = SoundEffectsManager::getSingletonPtr();
    if(sounds != nullptr)
        sounds->stopSpatialLoop(mSleepSound);
    mSleepSound = 0;
    if(gSleepSoundCount > 0)
        --gSleepSoundCount;
}

void Creature::fireCombatImpact(bool weaponClash, bool bodyDamage,
    const Ogre::Vector3& attackerPosition)
{
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* notification = new ServerNotification(
            ServerNotificationType::creatureCombatImpact, seat->getPlayer());
        notification->mPacket << getName() << weaponClash << bodyDamage
            << attackerPosition;
        ODServer::getSingleton().queueServerNotification(notification);
    }
}

void Creature::fireChickenFeeding(const std::string& chickenName,
    const Ogre::Vector3& chickenPosition)
{
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* notification = new ServerNotification(
            ServerNotificationType::creatureChickenFeeding, seat->getPlayer());
        notification->mPacket << getName() << chickenName << chickenPosition;
        ODServer::getSingleton().queueServerNotification(notification);
    }
}

void Creature::fireCosmeticEvent(const CosmeticEvent& event, bool alliedOnly)
{
    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
            continue;

        if(alliedOnly && !seat->isAlliedSeat(getSeat()))
            continue;

        ODServer::getSingleton().sendCosmeticEvent(seat->getPlayer(), event);
    }
}

void Creature::fireCosmeticEvent(int32_t type, int32_t value, int32_t value2, bool alliedOnly)
{
    CosmeticEvent event;
    event.mType = type;
    event.mSubject = getName();
    event.mValue = value;
    event.mValue2 = value2;
    fireCosmeticEvent(event, alliedOnly);
}

void Creature::fireAttackTurn(const std::string& targetName, const Ogre::Vector3& direction)
{
    if(!ConfigManager::getSingleton().getAttackTurnEvents())
        return;

    CosmeticEvent event(CosmeticEventType::attackTurn);
    event.mSubject = getName();
    event.mObject = targetName;
    event.mPosition = direction;
    fireCosmeticEvent(event, false);
}

//! \brief Tells the clients how a blow or shot hit the creature. On the server a critical shot that did damage first
//! lets the shooter act on its rank properties SLOW_ON_CRIT and PIERCE (the shot itself is resolved by the missile).
void Creature::fireHitResult(const std::string& attackerName, double damageDone, double rawDamage, bool missile,
    bool critical)
{
    if(missile && critical && damageDone > 0.0 && getIsOnServerMap() && !attackerName.empty())
    {
        Creature* shooter = getGameMap()->getCreature(attackerName);
        if(shooter != nullptr)
            shooter->onSkillRangedCritical(*this, damageDone);
    }

    if(!ConfigManager::getSingleton().getHitEvents())
        return;

    // The share of the damage that got through the defense decides between a hit, a glancing blow and a blocked one;
    // a critical blow that did damage is reported as critical
    double share = (rawDamage > 0.0) ? damageDone / rawDamage : 0.0;
    share = std::max(0.0, std::min(1.0, share));
    CosmeticHitResult result = CosmeticHitResult::hit;
    if(damageDone <= 0.0)
        result = CosmeticHitResult::blocked;
    else if(critical)
        result = CosmeticHitResult::critical;
    else if(share < ConfigManager::getSingleton().getHitGlanceShare())
        result = CosmeticHitResult::glanced;

    // How hard it hit: the damage in per mille of the maximum health of this creature
    double maxHp = getMaxHp();
    double healthShare = (maxHp > 0.0) ? damageDone / maxHp : 0.0;
    healthShare = std::max(0.0, std::min(1.0, healthShare));

    CosmeticEvent event(CosmeticEventType::hitResult);
    event.mSubject = attackerName;
    event.mObject = getName();
    event.mText = missile ? "missile" : "melee";
    event.mValue = static_cast<int32_t>(result);
    event.mValue2 = static_cast<int32_t>(healthShare * 1000.0 + 0.5);
    event.mPosition = getPosition();
    fireCosmeticEvent(event, false);
}

//! \brief Reports a critical hit of this creature on a building or a wall; the event has no target creature, so the
//! client plays the feedback on this (the attacking) creature.
void Creature::fireCriticalOnStructure(const std::string& kind, const Ogre::Vector3& position)
{
    if(!ConfigManager::getSingleton().getHitEvents())
        return;

    CosmeticEvent event(CosmeticEventType::hitResult);
    event.mSubject = getName();
    event.mText = kind;
    event.mValue = static_cast<int32_t>(CosmeticHitResult::critical);
    event.mValue2 = 0;
    event.mPosition = position;
    fireCosmeticEvent(event, false);
}

//! \brief Reports a critical spell or area damage on this creature (no damage share, the damage follows by effect).
void Creature::fireCriticalSpell(const std::string& attackerName)
{
    if(!ConfigManager::getSingleton().getHitEvents())
        return;

    CosmeticEvent event(CosmeticEventType::hitResult);
    event.mSubject = attackerName;
    event.mObject = getName();
    event.mText = "spell";
    event.mValue = static_cast<int32_t>(CosmeticHitResult::critical);
    event.mValue2 = 0;
    event.mPosition = getPosition();
    fireCosmeticEvent(event, false);
}

//! \brief Sends the missed result for the selected attack kind.
void Creature::fireHitMissed(const std::string& attackerName, bool missile)
{
    if(!ConfigManager::getSingleton().getHitEvents())
        return;

    CosmeticEvent event(CosmeticEventType::hitResult);
    event.mSubject = attackerName;
    event.mObject = getName();
    event.mText = missile ? "missile" : "melee";
    event.mValue = static_cast<int32_t>(CosmeticHitResult::missed);
    event.mValue2 = 0;
    event.mPosition = getPosition();
    fireCosmeticEvent(event, false);
}

//! \brief Reports the single avoidance result for a landed blow or shot.
void Creature::fireHitDefended(const std::string& attackerName, DefenceChance::Outcome outcome, bool missile)
{
    if(!ConfigManager::getSingleton().getHitEvents())
        return;

    if(outcome == DefenceChance::none)
        return;

    CosmeticEvent event(CosmeticEventType::hitResult);
    event.mSubject = attackerName;
    event.mObject = getName();
    event.mText = missile ? "missile" : "melee";
    CosmeticHitResult result = CosmeticHitResult::dodged;
    if(outcome == DefenceChance::parried)
        result = CosmeticHitResult::parried;
    else if(outcome == DefenceChance::shieldBlocked)
        result = CosmeticHitResult::shieldBlocked;
    event.mValue = static_cast<int32_t>(result);
    event.mValue2 = 0;
    event.mPosition = getPosition();
    fireCosmeticEvent(event, false);
}

//! \brief Resolves hit chance against this defender, bypassing the roll for a possessed attacker.
bool Creature::rollAttackHit(double attackRating, uint32_t attackerLevel, bool possessed) const
{
    if(possessed)
        return true;
    return Random::Double(0.0, 100.0) < DefenceChance::hitChance(attackRating, getDefenseRating(),
        attackerLevel, getLevel(), ConfigManager::getSingleton().getHitChanceScale(),
        ConfigManager::getSingleton().getHitChanceMin(), ConfigManager::getSingleton().getHitChanceMax());
}

//! \brief Rolls the avoidance kind that the equipment gives (plan DROP-ITEMS-ROSTER 11.6): a creature carrying a shield
//! blocks, one carrying a parry weapon parries, every other dodges; the avoidance field of creatures.cfg no longer
//! decides it. A parry cannot stop a missile. The avoid passives add to the chance.
DefenceChance::Outcome Creature::rollMeleeDefence(bool missile) const
{
    ConfigManager& config = ConfigManager::getSingleton();
    if(!config.getMeleeDodgeParry())
        return DefenceChance::none;

    // Only a creature that can really move out of the way: alive, awake, on the map, not held or dragged and
    // not possessed by a keeper
    if(!getIsOnServerMap() || !getIsOnMap() || !isAlive() || isKo() || mIsInHand || mIsBeingDragged || isPossessed())
        return DefenceChance::none;

    // The held equipment decides the avoidance kind
    bool hasShield = false;
    const Weapon* parryWeapons[2] = {nullptr, nullptr};
    const Weapon* weapons[2] = {getWeaponL(), getWeaponR()};
    for(uint32_t i = 0; i < 2; ++i)
    {
        if(weapons[i] == nullptr)
            continue;

        const std::string type = weapons[i]->getWeaponType();
        if(DefenceChance::isShieldType(type))
            hasShield = true;
        else if(DefenceChance::isParryWeaponType(type))
            parryWeapons[i] = weapons[i];
    }
    const DefenceChance::Outcome kind = DefenceChance::avoidanceKind(hasShield,
        parryWeapons[0] != nullptr || parryWeapons[1] != nullptr);
    if(missile && kind == DefenceChance::parried)
        return DefenceChance::none;

    double chance = 0.0;
    if(kind == DefenceChance::dodged)
        chance = DefenceChance::dodgeChance(getLevel(), config.getDodgeBase(), config.getDodgePerLevel(), config.getDodgeMax());
    else if(kind == DefenceChance::shieldBlocked)
        chance = DefenceChance::dodgeChance(getLevel(), config.getShieldBlockBase() + getItemEffect("Block"),
            config.getShieldBlockPerLevel(), config.getShieldBlockMax());
    else
    {
        // With two carried parry weapons, keep the larger resulting chance.
        for(uint32_t i = 0; i < 2; ++i)
        {
            if(parryWeapons[i] == nullptr)
                continue;
            chance = std::max(chance, DefenceChance::parryChance(getLevel(), true, parryWeapons[i]->getParryBase(),
                parryWeapons[i]->getParryPerLevel(), parryWeapons[i]->getParryMax()));
        }
    }
    chance += getSkillPassive("avoid") + (missile ? getItemEffect("Deflect") : 0.0);
    // The avoidance kind uses exactly one server roll.
    return DefenceChance::decide(kind, chance, Random::Double(0.0, 100.0));
}

void Creature::fireImpatientIfNeeded()
{
    // The game counts a creature as frustrated from the turns its OutOfWork mood starts at. It is told then,
    // and again every few turns.
    int32_t turnsMin = 10;
    int32_t repeat = 40;
    for(const CreatureMood* mood : getDefinition()->getCreatureMoods())
    {
        const CreatureMoodOutOfWork* outOfWork = dynamic_cast<const CreatureMoodOutOfWork*>(mood);
        if(outOfWork == nullptr)
            continue;

        turnsMin = outOfWork->getTurnsMin();
        break;
    }

    int32_t turns = getNbTurnsOutOfWork();
    if(turns < turnsMin || ((turns - turnsMin) % repeat) != 0)
        return;

    fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::impatient), turns, 0, true);
}

void Creature::fireArrivalEvent()
{
    Player* player = getSeat()->getPlayer();
    if(player == nullptr || !player->getIsHuman())
        return;

    // The creature has no vision yet and the portal belongs to the keeper, so the keeper is told directly.
    // Reading the mood does not change the creature.
    double points = getEffectiveMood();
    CosmeticEvent event(CosmeticEventType::portalArrival);
    event.mSubject = getName();
    event.mValue = static_cast<int32_t>(CreatureMoodManager::getCreatureMoodLevel(points));
    event.mValue2 = points;
    ODServer::getSingleton().sendCosmeticEvent(player, event);
}

//! \brief Seconds between two wishes of the same creature while its keeper still has no pleasure room it may use.
static const double MOOD_WISH_REPEAT_SECONDS = 120.0;

//! \brief True for the room kinds a creature visits to lift its mood (the ones the search for a mood room looks at).
static bool isPleasureRoomType(RoomType type)
{
    return (type == RoomType::casino) || (type == RoomType::tavern) || (type == RoomType::spa) ||
        (type == RoomType::temple);
}

//! \brief Tells the keeper that a lasting mood problem started or ended when it has a post of the Dungeonbook.
void Creature::fireMoodProblemPost(const std::string& modifierName, bool started)
{
    // The names are the ones of the mood modifiers of the creature configuration
    CosmeticMoodCause cause = CosmeticMoodCause::noBed;
    if(modifierName == "NoLair")
        cause = CosmeticMoodCause::noBed;
    else if(modifierName == "Hunger")
        cause = CosmeticMoodCause::hungry;
    else if(modifierName == "Thirst")
        cause = CosmeticMoodCause::thirsty;
    else if(modifierName == "Wakefulness")
        cause = CosmeticMoodCause::tired;
    else if(modifierName == "Fee")
        cause = CosmeticMoodCause::noWage;
    else if(modifierName == "HpLoss")
        cause = CosmeticMoodCause::wounded;
    else if(modifierName == "HeldInHand")
        cause = CosmeticMoodCause::held;
    else if(modifierName == "OutOfWork")
        cause = CosmeticMoodCause::noWork;
    else if(modifierName == "TurnsWithoutFight")
        cause = CosmeticMoodCause::noFight;
    else
        return;

    fireMoodPost(static_cast<int32_t>(started ? CosmeticMoodPostKind::complaint : CosmeticMoodPostKind::problemEnded),
        static_cast<int32_t>(cause));
}

//! \brief Sends a mood post event to the keeper of the creature, if the keeper is a human player.
void Creature::fireMoodPost(int32_t kind, int32_t value)
{
    Player* player = (getSeat() == nullptr) ? nullptr : getSeat()->getPlayer();
    if(player == nullptr || !player->getIsHuman())
        return;

    CosmeticEvent event(CosmeticEventType::moodPost);
    event.mSubject = getName();
    event.mValue = kind;
    event.mValue2 = value;
    ODServer::getSingleton().sendCosmeticEvent(player, event);
}

//! \brief The pleasure room kind with the highest likeness in the room affinity of the creature type; the first one in the
//! configuration wins a tie.
int32_t Creature::getLikedPleasureRoom() const
{
    int32_t liked = -1;
    int32_t likedLikeness = 0;
    for(const CreatureRoomAffinity& affinity : mDefinition->getRoomAffinity())
    {
        if(!isPleasureRoomType(affinity.getRoomType()) || (affinity.getLikeness() <= 0) || (affinity.getEfficiency() <= 0))
            continue;

        if(affinity.getLikeness() > likedLikeness)
        {
            liked = static_cast<int32_t>(affinity.getRoomType());
            likedLikeness = affinity.getLikeness();
        }
    }
    return liked;
}

//! \brief The first pleasure room kind of the room affinity (then the lava spa) of which the keeper has a room with floor
//! that the creature may use. A casino that pays money is not used by creatures.
int32_t Creature::getUsablePleasureRoom() const
{
    std::vector<RoomType> types;
    for(const CreatureRoomAffinity& affinity : mDefinition->getRoomAffinity())
    {
        if(isPleasureRoomType(affinity.getRoomType()) && (affinity.getLikeness() > 0) && (affinity.getEfficiency() > 0))
            types.push_back(affinity.getRoomType());
    }
    types.push_back(RoomType::spa);

    for(RoomType type : types)
    {
        for(Room* room : getGameMap()->getRoomsByTypeAndSeat(type, getSeat()))
        {
            if(room->numCoveredTiles() <= 0)
                continue;

            if((type == RoomType::casino) && (static_cast<RoomCasino*>(room)->getPayout() == CasinoPayout::money))
                continue;

            return static_cast<int32_t>(type);
        }
    }
    return -1;
}

//! \brief Tells the keeper that the creature wishes for the pleasure room it likes most when the keeper has none to use.
void Creature::notePleasureWish()
{
    if((mDefinition == nullptr) || mDefinition->isWorker() || (getSeat() == nullptr) || getSeat()->isRogueSeat())
        return;

    if(getMoodValue() < CreatureMoodLevel::Upset)
        return;

    const int32_t liked = getLikedPleasureRoom();
    if((liked < 0) || (getUsablePleasureRoom() >= 0))
        return;

    const int64_t turn = getGameMap()->getTurnNumber();
    if(mPleasureWished && (turn < mWishNextTurn))
        return;

    mPleasureWished = true;
    mWishNextTurn = turn + static_cast<int64_t>(MOOD_WISH_REPEAT_SECONDS * ODApplication::turnsPerSecond);
    fireMoodPost(static_cast<int32_t>(CosmeticMoodPostKind::wish), liked);
}

//! \brief True when the creature reached the level limit of the training hall of its keeper but may still gain levels in an
//! arena, so the arena is the only place left where it can progress.
bool Creature::canOnlyProgressInArena() const
{
    bool hallAffinity = false;
    bool arenaAffinity = false;
    for(const CreatureRoomAffinity& affinity : mDefinition->getRoomAffinity())
    {
        if((affinity.getLikeness() <= 0) || (affinity.getEfficiency() <= 0))
            continue;

        if(affinity.getRoomType() == RoomType::trainingHall)
            hallAffinity = true;
        else if(affinity.getRoomType() == RoomType::arena)
            arenaAffinity = true;
    }
    if(!hallAffinity || !arenaAffinity)
        return false;

    const double hallCap = std::round(SkillManager::getResearchValue(getSeat(), SkillType::roomTrainingHall,
        ConfigManager::getSingleton().getRoomConfigUInt32("TrainHallMaxTrainingLevel"), ResearchEffect::LevelCap));
    const double arenaCap = std::min(static_cast<double>(MAX_LEVEL), std::round(SkillManager::getResearchValue(getSeat(),
        SkillType::roomArena, ConfigManager::getSingleton().getRoomConfigUInt32("ArenaMaxTrainingLevel"),
        ResearchEffect::LevelCap)));
    return (static_cast<double>(getLevel()) >= hallCap) && (static_cast<double>(getLevel()) < arenaCap);
}

//! \brief Tells the keeper that the creature is bored and wishes for an arena when it can only progress in an arena and the
//! keeper has none. The mood level does not matter here. The wish is told again after the usual wish pause.
void Creature::noteArenaWish()
{
    if((mDefinition == nullptr) || mDefinition->isWorker() || (getSeat() == nullptr) || getSeat()->isRogueSeat())
        return;

    if(!canOnlyProgressInArena())
        return;

    for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::arena, getSeat()))
    {
        if(room->numCoveredTiles() > 0)
            return;
    }

    const int64_t turn = getGameMap()->getTurnNumber();
    if(turn < mWishNextTurn)
        return;

    mWishNextTurn = turn + static_cast<int64_t>(MOOD_WISH_REPEAT_SECONDS * ODApplication::turnsPerSecond);
    fireMoodPost(static_cast<int32_t>(CosmeticMoodPostKind::wish), static_cast<int32_t>(RoomType::arena));
}

//! \brief Tells the keeper that a pleasure room can be used now, once, when the creature had wished for one.
void Creature::noteWishMet()
{
    if(!mPleasureWished)
        return;

    const int32_t room = getUsablePleasureRoom();
    if(room < 0)
        return;

    mPleasureWished = false;
    fireMoodPost(static_cast<int32_t>(CosmeticMoodPostKind::wishMet), room);
}

//! \brief Accrues a wage and records missed wages when the treasury is empty.
void Creature::itsPayDay()
{
    // Rogue creatures do not have to be paid
    if(getSeat()->isRogueSeat())
        return;

    const double wage = mDefinition->getFee(getLevel());
    mGoldFee += wage;
    if(wage > 0.0 && getSeat()->getGold() <= 0)
        mMissedWages = static_cast<uint32_t>(std::ceil(mGoldFee / wage));
}

void Creature::increaseHunger(double value)
{
    if(getSeat()->isRogueSeat())
        return;

    mHunger = std::min(100.0, mHunger + value);
}

//! \brief Lowers the hunger by val and raises the urge by UrgePerChicken.
void Creature::foodEaten(double val)
{
    mHunger -= val;
    if(mHunger < 0.0)
        mHunger = 0.0;

    // A meal lifts the mood a little
    applyMoodEvent(ConfigManager::getSingleton().getMoodMeal(), false);
    increaseUrge(ConfigManager::getSingleton().getDirtConfigDouble("UrgePerChicken"));
}

//! \brief The creature took a drink: the thirst is 0, the urge rises and a beer adds drunkenness. The drink sound plays
//! with the own drink sound of the class.
void Creature::drinkTaken(DrinkKind kind)
{
    ConfigManager& config = ConfigManager::getSingleton();
    mThirst = 0.0;
    // The gulp of every creature and the own drink sound of the class (owner decision E19)
    fireCreatureSound(CreatureSound::Drink);
    if(kind == DrinkKind::beer)
    {
        increaseUrge(config.getTavernConfigDouble("UrgeFromBeer"));
        mDrunk = std::min(THIRST_STATE_MAX, mDrunk + config.getTavernConfigDouble("DrunkPerBeer"));
    }
    else
    {
        increaseUrge(config.getTavernConfigDouble("UrgeFromWater"));
    }
}

//! \brief Raises the thirst, limited to THIRST_STATE_MAX; rogue creatures have none. A creature of a human keeper that
//! is at the limit lets the keeper know when there is no tavern (the keeper limits the notices itself).
void Creature::increaseThirst(double value)
{
    if(getSeat()->isRogueSeat() || !mDefinition->hasThirst())
        return;

    mThirst = std::min(THIRST_STATE_MAX, mThirst + value);
    if((mThirst >= THIRST_STATE_MAX) && getIsOnServerMap() && (getSeat()->getPlayer() != nullptr))
        getSeat()->getPlayer()->notifyTavernEvent();
}

//! \brief Sets the thirst, limited to 0 - THIRST_STATE_MAX; a creature type that cannot get thirsty stays at 0.
void Creature::setThirst(double val)
{
    if(!mDefinition->hasThirst())
    {
        mThirst = 0.0;
        return;
    }
    mThirst = std::min(THIRST_STATE_MAX, std::max(0.0, val));
}

//! \brief Sets the drunkenness, limited to 0 - THIRST_STATE_MAX.
void Creature::setDrunk(double val)
{
    mDrunk = std::min(THIRST_STATE_MAX, std::max(0.0, val));
}

//! \brief Sets the turns a hangover still lasts, not below 0.
void Creature::setHangoverTurns(double turns)
{
    mHangoverTurns = std::max(0.0, turns);
}

//! \brief Adds a tavern mood change to the stored mood: inside a leisure visit it counts toward the PleasureVisitMax of
//! the visit, otherwise (a drink visit, a spectator, a hangover) it is a plain one-time event.
void Creature::addTavernMood(double points)
{
    if(mPleasureVisitKind == static_cast<int32_t>(PleasureRoomKind::tavern))
        addPleasureMood(PleasureRoomKind::tavern, points);
    else
        applyMoodEvent(points, false);
}

//! \brief True if the drunkenness has reached StaggerAt.
bool Creature::isStaggering() const
{
    // A sober creature (nearly always) needs no look into the configuration
    if(mDrunk <= 0.0)
        return false;

    return mDrunk >= ConfigManager::getSingleton().getTavernConfigDouble("StaggerAt");
}

//! \brief Returns HangoverWorkFactor during a hangover, else 1.
double Creature::getHangoverWorkFactor() const
{
    if(mHangoverTurns <= 0.0)
        return 1.0;

    return ConfigManager::getSingleton().getTavernConfigDouble("HangoverWorkFactor");
}

//! \brief Adds mood points of the lava spa to the stored mood; inside a spa visit they count toward its PleasureVisitMax.
void Creature::addSpaMood(double points)
{
    if(mPleasureVisitKind == static_cast<int32_t>(PleasureRoomKind::spa))
        addPleasureMood(PleasureRoomKind::spa, points);
    else
        applyMoodEvent(points, false);
}

//! \brief Takes over the spa mood of an old save, not below 0.
void Creature::setSpaMood(double val)
{
    mSpaMood = std::max(0.0, val);
}

//! \brief Sets the turns the relaxation still lasts, not below 0.
void Creature::setRelaxTurns(double turns)
{
    mRelaxTurns = std::max(0.0, turns);
}

//! \brief Returns SpaRelaxWorkFactor while the creature is relaxed, else 1.
double Creature::getRelaxWorkFactor() const
{
    if(mRelaxTurns <= 0.0)
        return 1.0;

    return ConfigManager::getSingleton().getRoomConfigDouble("SpaRelaxWorkFactor");
}

//! \brief Sets the number of tiles that still get mud, not below 0.
void Creature::setSpaMudTilesLeft(int32_t tiles)
{
    mSpaMudTilesLeft = std::max(0, tiles);
}

//! \brief True for a creature that is no worker, not in prison and not in the hand, has no running pleasure buff and
//! its relaxation (the spa lock) run out, and either has a hangover or is in a bad mood (Upset, Angry, Furious).
bool Creature::wantsSpaBath() const
{
    if((mDefinition == nullptr) || mDefinition->isWorker() || mIsInHand || isInPrison() ||
       (getSeat() == nullptr) || getSeat()->isRogueSeat() || isRampaging())
        return false;

    // A running pleasure buff or the lock of the spa (the relaxation) keeps the creature away, also with a hangover
    if(!canUsePleasureRoom(PleasureRoomKind::spa))
        return false;

    if(mHangoverTurns > 0.0)
        return true;

    const CreatureMoodLevel mood = getMoodValue();
    return (mood == CreatureMoodLevel::Upset) || (mood == CreatureMoodLevel::Angry) || (mood == CreatureMoodLevel::Furious);
}

//! \brief Counts the relaxation down by 1 per turn.
void Creature::upkeepSpaState()
{
    if(mRelaxTurns <= 0.0)
        return;

    if(mRelaxTurns > 0.0)
        mRelaxTurns = std::max(0.0, mRelaxTurns - 1.0);
}

//! \brief Counts the locks of casino, temple and arena down by 1 per turn and ends the visit of an arena spectator that
//! has not watched for ARENA_WATCH_GRACE_TURNS turns.
void Creature::upkeepRoomLocks()
{
    std::map<std::string, double>::iterator it = mRoomLockTurns.begin();
    while(it != mRoomLockTurns.end())
    {
        it->second -= 1.0;
        if(it->second <= 0.0)
            it = mRoomLockTurns.erase(it);
        else
            ++it;
    }

    if(mArenaWatchTurns > 0)
    {
        --mArenaWatchTurns;
        if(mArenaWatchTurns == 0)
            finishPleasureVisit(PleasureRoomKind::arena, false);
    }
}

//! \brief True while a mood effect named like a pleasure buff runs.
bool Creature::hasPleasureBuff() const
{
    for(const CreatureMoodEffect& effect : mMoodEffects)
    {
        if((effect.mTurnsLeft > 0.0) && CreatureMoodPleasure::isBuffName(effect.mName))
            return true;
    }
    return false;
}

//! \brief The turns the given pleasure room is still closed to the creature.
double Creature::getRoomLockTurns(PleasureRoomKind kind) const
{
    switch(kind)
    {
        case PleasureRoomKind::spa:
            return mRelaxTurns;
        case PleasureRoomKind::tavern:
            return static_cast<double>(mTavernCooldownTurns);
        default:
            break;
    }

    std::map<std::string, double>::const_iterator it = mRoomLockTurns.find(CreatureMoodPleasure::lockName(kind));
    return (it == mRoomLockTurns.end()) ? 0.0 : it->second;
}

//! \brief No running pleasure buff, the room not closed and no rampage.
bool Creature::canUsePleasureRoom(PleasureRoomKind kind) const
{
    return !isRampaging() && !hasPleasureBuff() && !isRoomLocked(kind);
}

//! \brief Closes the given pleasure room for the given turns; a longer running lock stays.
void Creature::startRoomLock(PleasureRoomKind kind, double turns)
{
    if(turns <= 0.0)
        return;

    switch(kind)
    {
        case PleasureRoomKind::spa:
            setRelaxTurns(std::max(mRelaxTurns, turns));
            return;
        case PleasureRoomKind::tavern:
            setTavernCooldownTurns(std::max(mTavernCooldownTurns, static_cast<int32_t>(turns)));
            return;
        default:
            break;
    }

    double& lock = mRoomLockTurns[CreatureMoodPleasure::lockName(kind)];
    lock = std::max(lock, turns);
}

//! \brief A visit to the given pleasure room begins with nothing gained inside the room.
void Creature::beginPleasureVisit(PleasureRoomKind kind)
{
    mPleasureVisitKind = static_cast<int32_t>(kind);
    mPleasureVisitGain = 0.0;
}

//! \brief Adds mood gained or lost inside the room of the running visit; a gain is cut at PleasureVisitMax.
void Creature::addPleasureMood(PleasureRoomKind kind, double points)
{
    double applied = points;
    if(points > 0.0)
    {
        // A gain needs the running visit to that room and no running pleasure buff
        if((mPleasureVisitKind != static_cast<int32_t>(kind)) || hasPleasureBuff())
            return;

        const double room = ConfigManager::getSingleton().getRoomConfigDouble("PleasureVisitMax") - mPleasureVisitGain;
        applied = std::max(0.0, std::min(points, room));
    }

    if(mPleasureVisitKind == static_cast<int32_t>(kind))
        mPleasureVisitGain += applied;

    applyMoodEvent(applied, false);
}

//! \brief True when the running visit to the given room has gained PleasureVisitMax.
bool Creature::isPleasureVisitFull(PleasureRoomKind kind) const
{
    return (mPleasureVisitKind == static_cast<int32_t>(kind)) &&
        (mPleasureVisitGain >= ConfigManager::getSingleton().getRoomConfigDouble("PleasureVisitMax") - PLEASURE_GAIN_EPSILON);
}

//! \brief A spectator watches a fight for one turn: the arena visit starts with it and counts toward PleasureVisitMax.
void Creature::addPitSpectatorMood(double points)
{
    if(!canUsePleasureRoom(PleasureRoomKind::arena))
        return;

    // Another running visit (a tavern, a casino) keeps the creature from being a spectator
    if((mPleasureVisitKind >= 0) && (mPleasureVisitKind != static_cast<int32_t>(PleasureRoomKind::arena)))
        return;

    if(mPleasureVisitKind != static_cast<int32_t>(PleasureRoomKind::arena))
        beginPleasureVisit(PleasureRoomKind::arena);

    mArenaWatchTurns = ARENA_WATCH_GRACE_TURNS;
    addPleasureMood(PleasureRoomKind::arena, points);
    if(isPleasureVisitFull(PleasureRoomKind::arena))
        finishPleasureVisit(PleasureRoomKind::arena, false);
}

//! \brief The running visit to the given room ends: the pleasure buff of a visit that gained mood, the room lock.
void Creature::finishPleasureVisit(PleasureRoomKind kind, double buffTurns, double lockTurns, bool lockWithoutGain)
{
    if(mPleasureVisitKind != static_cast<int32_t>(kind))
        return;

    const double gain = mPleasureVisitGain;
    mPleasureVisitKind = -1;
    mPleasureVisitGain = 0.0;
    if(kind == PleasureRoomKind::arena)
        mArenaWatchTurns = 0;

    if(gain > 0.0)
        addMoodEffect(CreatureMoodPleasure::buffName(kind),
            ConfigManager::getSingleton().getRoomConfigDouble("PleasureBuffMood"), buffTurns);

    if((gain > 0.0) || lockWithoutGain)
        startRoomLock(kind, lockTurns);
}

//! \brief The running visit to the given room ends with the buff turns and the lock turns of the configuration.
void Creature::finishPleasureVisit(PleasureRoomKind kind, bool lockWithoutGain)
{
    const ConfigManager& config = ConfigManager::getSingleton();
    std::string lockKey;
    switch(kind)
    {
        case PleasureRoomKind::spa:
            lockKey = "SpaRelaxTurns";
            break;
        case PleasureRoomKind::tavern:
            lockKey = "TavernLeisureCooldownTurns";
            break;
        case PleasureRoomKind::casino:
            lockKey = "CasinoVisitLockTurns";
            break;
        case PleasureRoomKind::temple:
            lockKey = "TempleVisitLockTurns";
            break;
        case PleasureRoomKind::arena:
            lockKey = "ArenaVisitLockTurns";
            break;
    }
    finishPleasureVisit(kind, config.getRoomConfigDouble("SpaRelaxTurns"), config.getRoomConfigDouble(lockKey),
        lockWithoutGain);
}

//! \brief True when a pleasure visit runs or a lock of casino, temple or arena is closed.
bool Creature::hasPleasureState() const
{
    return (mPleasureVisitKind >= 0) || (mArenaWatchTurns > 0) || !mRoomLockTurns.empty();
}

//! \brief The point on the arc: a straight line from the start to the landing point with a parabola on the height
//! that reaches SpaJumpHeight half way.
Ogre::Vector3 Creature::jumpPosition(const Ogre::Vector3& from, const Ogre::Vector3& to, Ogre::Real progress)
{
    const Ogre::Real clamped = std::min(1.0f, std::max(0.0f, progress));
    Ogre::Vector3 position = from + (to - from) * clamped;
    const Ogre::Real height = static_cast<Ogre::Real>(ConfigManager::getSingleton().getRoomConfigDouble("SpaJumpHeight"));
    position.z += height * JUMP_ARC_FACTOR * clamped * (1.0f - clamped);
    return position;
}

//! \brief Starts the jump (the pattern of the hop of a rooster): remembers start and landing point, plays the Jump
//! clip and tells the clients.
void Creature::startJump(const Ogre::Vector3& target)
{
    const uint32_t turns = static_cast<uint32_t>(std::max(1.0,
        ConfigManager::getSingleton().getRoomConfigDouble("SpaJumpTurns")));
    mJumpFrom = getPosition();
    mJumpTo = target;
    mJumpTurns = turns;
    mJumpTurnsLeft = turns;
    mJumpElapsed = 0.0f;
    clearDestinations(EntityAnimation::jump_anim, false, false);
    sendJumpNotification();
}

//! \brief Ends the jump and puts a living creature on the floor again.
void Creature::cancelJump()
{
    if(mJumpTurnsLeft == 0)
        return;

    mJumpTurnsLeft = 0;
    if(!getIsOnServerMap() || !getIsOnMap() || !isAlive())
        return;

    const Ogre::Vector3 position = getPosition();
    if(position.z != 0.0f)
        setPosition(Ogre::Vector3(position.x, position.y, 0.0f));
}

//! \brief Moves the restarted jump to the saved turn and tells the clients where it is now.
void Creature::resumeJump(uint32_t turnsLeft)
{
    if((mJumpTurnsLeft == 0) || (turnsLeft == 0) || (turnsLeft >= mJumpTurns))
        return;

    mJumpTurnsLeft = turnsLeft;
    mJumpElapsed = static_cast<Ogre::Real>(mJumpTurns - mJumpTurnsLeft);
    setPosition(jumpPosition(mJumpFrom, mJumpTo, mJumpElapsed / static_cast<Ogre::Real>(mJumpTurns)));
    sendJumpNotification();
}

//! \brief One step of the jump: the position on the arc after the turns that have passed.
void Creature::continueJump()
{
    if(mJumpTurnsLeft == 0)
        return;

    --mJumpTurnsLeft;
    mJumpElapsed = static_cast<Ogre::Real>(mJumpTurns - mJumpTurnsLeft);
    setPosition(jumpPosition(mJumpFrom, mJumpTo, mJumpElapsed / static_cast<Ogre::Real>(mJumpTurns)));
}

//! \brief Takes over the arc that the server told and shows the Jump clip.
void Creature::startJumpFromServer(const Ogre::Vector3& from, const Ogre::Vector3& to, uint32_t turns, Ogre::Real elapsed)
{
    // The arc sets the whole height; no lift over the rim is left on it
    mSpaStepLift = 0.0f;
    mJumpFrom = from;
    mJumpTo = to;
    mJumpTurns = std::max<uint32_t>(1, turns);
    mJumpElapsed = elapsed;
    mJumpTurnsLeft = 1;
    setAnimationState(EntityAnimation::jump_anim, false, Ogre::Vector3::ZERO, false);
    setPosition(jumpPosition(from, to, elapsed / static_cast<Ogre::Real>(mJumpTurns)));
    showJumpClipPhase();
}

//! \brief Lifts a bather on its leg over the rim by the height SpaLayout::rimStepLift gives for where it stands and
//! shows its step clip at the point of the step, worked out from the same place (the clip sinks it into the mud behind
//! the rim on the way in and lets it rise on the way out). Off such a leg, in the air or in the hand the lift goes.
void Creature::updateSpaStepLift()
{
    // A creature in the hand gets its position from the drop
    if(!getIsOnMap())
    {
        mSpaStepLift = 0.0f;
        return;
    }

    const std::string& clip = getAnimationStateName();
    const bool stepIn = (clip == SPA_STEP_IN_CLIP);
    const bool stepping = (mJumpTurnsLeft == 0) && (stepIn || (clip == SPA_STEP_OUT_CLIP));
    Ogre::Real lift = 0.0f;
    if(stepping)
    {
        double edgeDistance = 0.0;
        bool onPool = false;
        lift = static_cast<Ogre::Real>(RoomSpa::getRimStepLift(getGameMap(), getPosition(), edgeDistance, onPool));
        // On the way in the pool is the side it steps onto, on the way out the rim
        if((getAnimationState() != nullptr) && (getAnimationState()->getAnimationName() == clip))
        {
            const double progress = SpaLayout::rimStepProgress(edgeDistance, onPool == stepIn);
            getAnimationState()->setTimePosition(getAnimationState()->getLength() * static_cast<Ogre::Real>(progress));
        }
    }
    if(lift == mSpaStepLift)
        return;

    Ogre::Vector3 position = getPosition();
    position.z += lift - mSpaStepLift;
    mSpaStepLift = lift;
    setPosition(position);
}

//! \brief Puts the Jump clip at the phase of the arc, so a jump that is already running when the client learns of it
//! (loaded game, seat that gains sight) goes on in the middle of the clip instead of starting it again.
void Creature::showJumpClipPhase()
{
    if((getAnimationState() != nullptr) && (getAnimationState()->getAnimationName() == EntityAnimation::jump_anim))
        getAnimationState()->setTimePosition(static_cast<Ogre::Real>(JUMP_CLIP_SECONDS) * mJumpElapsed / static_cast<Ogre::Real>(mJumpTurns));
}

//! \brief Tells the human seats that see the creature about the jump that has just started (name, from, to, turns
//! and elapsed; the pattern of the rooster hop).
void Creature::sendJumpNotification()
{
    for(Seat* seat : mSeatsWithVisionNotified)
        sendJumpNotificationTo(seat);
}

//! \brief Tells one human seat about the jump that is running: name, from, to, turns and the turns passed so far.
void Creature::sendJumpNotificationTo(Seat* seat)
{
    if(seat->getPlayer() == nullptr || !seat->getPlayer()->getIsHuman())
        return;

    ServerNotification* notification = new ServerNotification(
        ServerNotificationType::creatureJump, seat->getPlayer());
    notification->mPacket << getName() << mJumpFrom << mJumpTo << mJumpTurns << mJumpElapsed;
    ODServer::getSingleton().queueServerNotification(notification);
}

//! \brief Notes that the creature falls asleep drunk, so it wakes up with a hangover.
void Creature::sleepStarted()
{
    mHangoverPending = (mDrunk > 0.0) &&
        (mDrunk > ConfigManager::getSingleton().getTavernConfigDouble("HangoverAt"));
}

//! \brief Starts the hangover of a creature that slept drunk; a running hangover is not shortened.
void Creature::sleepEnded()
{
    if(!mHangoverPending)
        return;

    mHangoverPending = false;
    ConfigManager& config = ConfigManager::getSingleton();
    double hangoverTurns = config.getTavernConfigDouble("HangoverTurns");
    mHangoverTurns = std::max(mHangoverTurns, hangoverTurns);
    addTavernMood(config.getTavernConfigDouble("HangoverMood"));
}

//! \brief Sets the turns until the next leisure visit to a tavern (not below 0).
void Creature::setTavernCooldownTurns(int32_t turns)
{
    mTavernCooldownTurns = std::max(0, turns);
}

//! \brief The creature just left a tavern: no leisure visit for TavernLeisureCooldownTurns turns.
void Creature::startTavernCooldown()
{
    setTavernCooldownTurns(static_cast<int32_t>(ConfigManager::getSingleton().getRoomConfigDouble("TavernLeisureCooldownTurns")));
}

//! \brief Lets the drunkenness fall, resets the vomit mark when sober enough and counts down mood, hangover and the leisure cooldown.
void Creature::upkeepTavernState()
{
    if(mTavernCooldownTurns > 0)
        --mTavernCooldownTurns;

    // Nothing to count for a creature that never visited a tavern
    if((mDrunk <= 0.0) && !mVomited && (mTavernMoodTurns <= 0.0) && (mTavernMood == 0.0) && (mHangoverTurns <= 0.0))
        return;

    ConfigManager& config = ConfigManager::getSingleton();
    if(mDrunk > 0.0)
        mDrunk = std::max(0.0, mDrunk - config.getTavernConfigDouble("DrunkDecayPerTurn"));

    // The next drunk episode vomits again
    if(mVomited && (mDrunk < config.getTavernConfigDouble("VomitAt")))
        mVomited = false;

    // The tavern mood lasts for its turns, then it is gone
    if(mTavernMoodTurns > 0.0)
        mTavernMoodTurns -= 1.0;
    if(mTavernMoodTurns <= 0.0)
    {
        mTavernMoodTurns = 0.0;
        mTavernMood = 0.0;
    }

    if(mHangoverTurns > 0.0)
        mHangoverTurns = std::max(0.0, mHangoverTurns - 1.0);
}

//! \brief Hook for a later bathing room: the creature carries no dirt anymore.
void Creature::washed()
{
    mCreatureDirt = 0.0;
}

//! \brief Raises the urge, limited to NEED_MAX; rogue creatures have none.
void Creature::increaseUrge(double value)
{
    if(getSeat()->isRogueSeat())
        return;

    mUrge = std::min(NEED_MAX, mUrge + value);
}

//! \brief The creature relieves itself where it stands (see CreatureActionUseToilet).
void Creature::relieve()
{
    pushAction(Utils::make_unique<CreatureActionUseToilet>(*this, nullptr));
}

//! \brief Relieves the creature at the highest urge and lets it use a toilet seat it walks over from UrgeOnTheWay on.
void Creature::handleUrge()
{
    if(isActionInList(CreatureActionType::infirmaryRest) ||
        (isActionInList(CreatureActionType::sleep) && getHP() * 100.0 < getMaxHp() *
            ConfigManager::getSingleton().getRoomConfigDouble("DormitoryWoundedCarryHpPercent")))
        return;
    ConfigManager& config = ConfigManager::getSingleton();
    if(mDefinition->isWorker() || (mUrge < config.getDirtConfigDouble("UrgeOnTheWay")))
        return;

    Seat* seat = getSeat();
    if((seat == nullptr) || seat->isRogueSeat() || !getIsOnMap() || !isAlive())
        return;

    // Not while held in the hand, dragged, KO or controlled by a player: at the first turn after that
    if(mIsInHand || mIsBeingDragged || isKo() || isPossessed())
        return;

    // A creature on a toilet seat (or already relieving itself) is busy, and a fight comes first
    if(isActionInList(CreatureActionType::useToilet) || isActionInList(CreatureActionType::fight) ||
       isActionInList(CreatureActionType::fightFriendly))
        return;

    if(mUrge >= config.getDirtConfigDouble("UrgeRelieve"))
    {
        relieve();
        return;
    }

    // From UrgeOnTheWay on, a free toilet seat of a room the creature may use is used when the creature walks over it
    if(mActions.empty() || (mActions.back()->getType() != CreatureActionType::walkToTile))
        return;

    Tile* tile = getPositionTile();
    if(tile == nullptr)
        return;

    Room* room = tile->getCoveringRoom();
    if((room == nullptr) || (room->getType() != RoomType::toilet))
        return;

    RoomToilet* toilet = static_cast<RoomToilet*>(room);
    if(toilet->canBeUsedBy(*this) && toilet->isTileFree(tile, this))
        pushAction(Utils::make_unique<CreatureActionUseToilet>(*this, tile));
}

//! \brief Sets the urge, limited to 0 - NEED_MAX.
void Creature::setUrge(double val)
{
    mUrge = std::min(NEED_MAX, std::max(0.0, val));
}

//! \brief Raises the creature dirt, limited to NEED_MAX.
void Creature::increaseCreatureDirt(double value)
{
    mCreatureDirt = std::min(NEED_MAX, mCreatureDirt + value);
}

//! \brief Sets the creature dirt, limited to 0 - NEED_MAX.
void Creature::setCreatureDirt(double val)
{
    mCreatureDirt = std::min(NEED_MAX, std::max(0.0, val));
}

//! \brief Prison and torture make the creature filthy, otherwise the dirt it carries decays a little every turn.
void Creature::upkeepCreatureDirt()
{
    if(isInPrison() || mTorturedThisTurn)
        mCreatureDirt = NEED_MAX;

    if(mCreatureDirt <= 0.0)
        return;

    double decay = ConfigManager::getSingleton().getDirtConfigDouble("CreatureDirtDecayPerTurn");
    mCreatureDirt = std::max(0.0, mCreatureDirt - decay);
}

//! \brief Adds the trail dirt of this creature to the tile it entered: TrailDirtPerTile times DirtFactor for a load
//! carried or a pulled wounded creature (the DirtFactor of the worker that pulls it), plus the share of it that the creature dirt makes.
//! A creature that just left a mud bath also leaves its share of the mud on each of the next tiles outside a pool.
void Creature::dirtyEnteredTile(Tile* tile)
{
    if((tile == nullptr) || (mDefinition == nullptr))
        return;

    // A creature that left a mud bath carries mud out: each of the next SpaMudTrailTiles tiles outside a pool gets an
    // equal share of SpaDirtPerBath times the DirtFactor; the creature dirt itself does not change
    if((mSpaMudTilesLeft > 0) && !RoomSpa::isPoolTile(tile))
    {
        const ConfigManager& config = ConfigManager::getSingleton();
        tile->addDirt(config.getRoomConfigDouble("SpaDirtPerBath") / config.getRoomConfigDouble("SpaMudTrailTiles") *
            mDefinition->getDirtFactor());
        --mSpaMudTilesLeft;
    }

    if((mCarriedEntity == nullptr) && !mIsBeingDragged && (mCreatureDirt <= 0.0))
        return;

    double trailDirt = ConfigManager::getSingleton().getDirtConfigDouble("TrailDirtPerTile");
    double share = mCreatureDirt / CREATURE_DIRT_SHARE_DIVISOR;
    if((mCarriedEntity != nullptr) || mIsBeingDragged)
        share += 1.0;

    // A pulled creature leaves the trail of the worker that pulls it, so the DirtFactor of the puller counts
    double dirtFactor = mIsBeingDragged ? mDragDirtFactor : mDefinition->getDirtFactor();
    tile->addDirt(trailDirt * share * dirtFactor);
}

//! \brief A corpse adds CombatDirtPerHit to the tile it lies on every turn.
void Creature::dirtyTileByCorpse()
{
    Tile* tile = getPositionTile();
    if(tile == nullptr)
        return;

    tile->addDirt(ConfigManager::getSingleton().getDirtConfigDouble("CombatDirtPerHit"));
}

void Creature::decreaseWakefulness(double value)
{
    if(getSeat()->isRogueSeat())
        return;

    mWakefulness = std::max(0.0, mWakefulness - value);
}

//! \brief Adds the admission mood to the stored mood: InfirmaryMoodWageShare of the wage of the creature, plus when the
//! keeper paid the admission, minus when the creature paid it.
void Creature::setInfirmaryAdmissionMood(bool creaturePaid)
{
    const double wage = getDefinition()->getFee(getLevel());
    const double points = ConfigManager::getSingleton().getRoomConfigDouble("InfirmaryMoodWageShare") * wage;
    applyMoodEvent(creaturePaid ? -points : points, false);
}

//! \brief Adds casino mood points inside the casino visit; a gain counts toward its PleasureVisitMax.
void Creature::addCasinoMood(double points)
{
    addPleasureMood(PleasureRoomKind::casino, points);
}

//! \brief Adds the mood points of the arena to the stored mood.
void Creature::addPitMood(double points)
{
    applyMoodEvent(points, false);
}

bool Creature::isGoodAligned() const
{
    const std::vector<std::string>& heroClasses = ConfigManager::getSingleton().getFactionSpawnPool("Hero");
    return std::find(heroClasses.begin(), heroClasses.end(), mDefinition->getClassName()) != heroClasses.end();
}

uint32_t Creature::getNbHatedCompanyNear() const
{
    // Only creatures that have moods can be annoyed
    if(mDefinition->getCreatureMoods().empty() || !getIsOnMap() || !isAlive())
        return 0;

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return 0;

    uint32_t nbCreatures = 0;
    bool isGood = isGoodAligned();
    double radius = ConfigManager::getSingleton().getRoomConfigDoubleOrDefault("HatedCompanyRadius", DEFAULT_HATED_COMPANY_RADIUS);
    double squaredRadius = radius * radius;
    const std::vector<Creature*>& creatures = getGameMap()->getCreatures();
    for(Creature* other : creatures)
    {
        if((other == this) || !other->isAlive() || !other->getIsOnMap())
            continue;

        // Workers have no alignment
        if(other->getDefinition()->isWorker())
            continue;

        if(!getSeat()->isAlliedSeat(other->getSeat()))
            continue;

        if(other->isGoodAligned() == isGood)
            continue;

        Tile* otherTile = other->getPositionTile();
        if(otherTile == nullptr)
            continue;

        if(Pathfinding::squaredDistanceTile(*myTile, *otherTile) <= squaredRadius)
            ++nbCreatures;
    }
    return nbCreatures;
}

//! \brief Adds the relief of one turn of praying inside the temple visit (it counts toward its PleasureVisitMax) and
//! remembers the prayer for the calmed reaction.
void Creature::addPrayerRelief(double relief)
{
    addPleasureMood(PleasureRoomKind::temple, relief);
    mPrayedSinceMoodLook = true;
}

//! \brief Forgets the annoyance counters of the mood (turns in the hand, without work, tortured, without a fight, slaps).
void Creature::clearMoodCounters()
{
    mNbTurnsInHand = 0;
    mNbTurnsOutOfWork = 0;
    mNbTurnsTortureMood = 0;
    mNbTurnsWithoutBattle = 0;
    mSlapTurns.clear();
}

//! \brief Make Happy: clears the annoyance counters and sets the stored mood to the maximum. Running effects keep running.
//! A running leave clock is reset and a running rampage ends.
void Creature::removeAnnoyance()
{
    clearMoodCounters();
    setStoredMood(ConfigManager::getSingleton().getCreatureBaseMood());
    stopMoodDecision();
}

//! \brief Make Unhappy: takes MakeUnhappyMoodJump at once and starts a debuff of MakeUnhappyMoodFall over MakeUnhappyTurns.
//! Every box acts fully, also a second one while the debuff of the first still runs.
void Creature::makeUnhappy()
{
    const ConfigManager& config = ConfigManager::getSingleton();
    applyMoodEvent(config.getRoomConfigDouble("MakeUnhappyMoodJump"), false);
    addMoodEffect("MakeUnhappy", config.getRoomConfigDouble("MakeUnhappyMoodFall"),
        config.getRoomConfigDouble("MakeUnhappyTurns"));
    mMoodCooldownTurns = 0;
}

//! \brief The end of a nemesis brawl: the stored mood of the creature is at most BrawlEndMoodMax (angry).
void Creature::makeAngry()
{
    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    if((relationships == nullptr) || mDefinition->getCreatureMoods().empty())
        return;

    setStoredMood(std::min(mStoredMood, relationships->getSettings().mBrawlEndMoodMax));
}

//! \brief Returns the stored mood plus the Charisma of all worn items; a captive has no Charisma floor.
double Creature::getEffectiveMood() const
{
    if(isInContainment())
        return mStoredMood;

    return mStoredMood + std::max(0.0, getItemEffect("Charisma"));
}

//! \brief Returns the sensitivity of the creature type to mood problems and losses.
double Creature::getMoodSensitivity() const
{
    if(mDefinition == nullptr)
        return 1.0;

    return mDefinition->getMoodSensitivity();
}

//! \brief Sets the stored mood within 0 .. CreatureBaseMood.
void Creature::setStoredMood(double mood)
{
    mStoredMood = std::max(0.0, std::min(static_cast<double>(ConfigManager::getSingleton().getCreatureBaseMood()), mood));
    mMoodCooldownTurns = 0;
}

//! \brief Adds mood points to the stored mood as they are and keeps it within 0 .. CreatureBaseMood.
void Creature::changeStoredMood(double points)
{
    mStoredMood = std::max(0.0, std::min(static_cast<double>(ConfigManager::getSingleton().getCreatureBaseMood()),
        mStoredMood + points));
}

//! \brief Applies the jump, fall or reward of a problem: scaled by the sensitivity of the creature type and, for a loss,
//! lowered by Iron Will.
void Creature::changeStoredMoodBySensitivity(double points)
{
    double value = points * getMoodSensitivity();
    if(value < 0.0)
        value = ItemEffects::moodModifier(*this, value);

    changeStoredMood(value);
}

//! \brief Adds a one-time mood change; a loss is lowered by Iron Will and, when sensitive, scaled by the sensitivity.
void Creature::applyMoodEvent(double points, bool sensitive)
{
    // Only creatures that have a mood are affected
    if((mDefinition == nullptr) || mDefinition->getCreatureMoods().empty())
        return;

    double value = points;
    if(value < 0.0)
    {
        if(sensitive)
            value *= getMoodSensitivity();
        value = ItemEffects::moodModifier(*this, value);
    }
    changeStoredMood(value);
    // The level is read again soon
    mMoodCooldownTurns = 0;
}

//! \brief Starts a running effect that adds its mood evenly over its turns.
void Creature::addMoodEffect(const std::string& name, double totalPoints, double turns)
{
    if((mDefinition == nullptr) || mDefinition->getCreatureMoods().empty() || (turns <= 0.0))
        return;

    mMoodEffects.push_back(CreatureMoodEffect(name, totalPoints / turns, turns));
    mNeedFireRefresh = true;
}

//! \brief The creature was paid its whole wage.
void Creature::applyPaydayMood()
{
    applyMoodEvent(ConfigManager::getSingleton().getMoodPayday(), false);
}

//! \brief The creature has won a battle.
void Creature::applyBattleWonMood()
{
    applyMoodEvent(ConfigManager::getSingleton().getMoodBattleWon(), false);
}

//! \brief The creature wakes up rested: it gets the Rested mood of its type.
void Creature::applyRestedMood()
{
    for(const CreatureMood* mood : mDefinition->getCreatureMoods())
    {
        const CreatureMoodRested* rested = dynamic_cast<const CreatureMoodRested*>(mood);
        if(rested != nullptr)
            applyMoodEvent(rested->getJump(), false);
    }
}

//! \brief Looks at the lasting problems of the creature type and the problems that come and go: a jump when a lasting
//! problem starts, the fall for the turns that passed while it holds, a reward when it ends. A problem that holds at the
//! first look counts as started without a jump.
void Creature::computeMoodProblems(int32_t turns)
{
    for(const CreatureMood* mood : mDefinition->getCreatureMoods())
    {
        if(mood->getKind() == CreatureMoodKind::Event)
            continue;

        if(mood->getKind() == CreatureMoodKind::ComeAndGo)
        {
            const double fall = mood->getFallPerTurn(*this);
            if(fall != 0.0)
                changeStoredMoodBySensitivity(fall * turns);
            continue;
        }

        const double amount = mood->getAmount(*this);
        std::map<std::string, double>::iterator it = mMoodProblems.find(mood->getModifierName());
        const double previous = (it == mMoodProblems.end()) ? 0.0 : it->second;
        if(mMoodPrimed)
        {
            // The keeper's Dungeonbook gets a complaint when the problem starts and a thank-you when it ends
            if((previous <= 0.0) && (amount > 0.0))
                fireMoodProblemPost(mood->getModifierName(), true);
            else if((previous > 0.0) && (amount <= 0.0))
                fireMoodProblemPost(mood->getModifierName(), false);

            if(amount > previous)
                changeStoredMoodBySensitivity(mood->getJump() * (amount - previous));
            else if(amount < previous)
                changeStoredMoodBySensitivity(mood->getReward() * (previous - amount));
        }

        // The fall runs once while the problem holds, whatever its strength
        if(amount > 0.0)
        {
            changeStoredMoodBySensitivity(mood->getFall() * turns);
            mMoodProblems[mood->getModifierName()] = amount;
        }
        else if(it != mMoodProblems.end())
        {
            mMoodProblems.erase(it);
        }
    }

    // Dirty rooms and dirt piles nearby (no line in the creature configuration, the global dirt values apply to all)
    static const CreatureMoodDirt dirtMood;
    const double dirtFall = dirtMood.getFallPerTurn(*this);
    if(dirtFall != 0.0)
        changeStoredMoodBySensitivity(dirtFall * turns);
}

//! \brief Looks at the partner, the nemesis and the hated creatures of the same keeper: a new partner gives a one-time
//! bonus, a hated creature or nemesis is a lasting problem with a jump, a fall per turn and a reward.
void Creature::computeMoodHatedPairs(int32_t turns)
{
    if(!canHaveRelationships())
    {
        mMoodRelationPairs.clear();
        return;
    }

    CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    const RelationshipSettings& settings = relationships->getSettings();
    std::vector<std::pair<std::string, int32_t> > pairs;
    relationships->getMoodPairs(getName(), pairs);
    std::map<std::string, int32_t> current;
    for(const std::pair<std::string, int32_t>& pair : pairs)
    {
        current[pair.first] = pair.second;
        std::map<std::string, int32_t>::const_iterator old = mMoodRelationPairs.find(pair.first);
        const bool isNew = (old == mMoodRelationPairs.end()) || (old->second != pair.second);
        if(pair.second == CreatureRelationships::MoodPairLovers)
        {
            if(isNew && mMoodPrimed)
                applyMoodEvent(settings.mMoodBonusLovers, false);
            continue;
        }

        const bool nemesis = (pair.second == CreatureRelationships::MoodPairNemesis);
        if(isNew && mMoodPrimed)
            changeStoredMoodBySensitivity(-(nemesis ? settings.mMoodPenaltyNemesis : settings.mMoodPenaltyHated));
        changeStoredMoodBySensitivity(-(nemesis ? settings.mMoodFallNemesis : settings.mMoodFallHated) * turns);
    }

    // A hated creature or nemesis that is gone (or became something else) gives the reward back
    for(const std::pair<const std::string, int32_t>& old : mMoodRelationPairs)
    {
        std::map<std::string, int32_t>::const_iterator now = current.find(old.first);
        if((now != current.end()) && (now->second == old.second))
            continue;

        if(old.second == CreatureRelationships::MoodPairNemesis)
            changeStoredMoodBySensitivity(settings.mMoodPenaltyNemesis);
        else if(old.second == CreatureRelationships::MoodPairHated)
            changeStoredMoodBySensitivity(settings.mMoodPenaltyHated);
    }
    mMoodRelationPairs = current;
}

//! \brief Gives the cleaning reward once when a room the creature uses (the room of its bed, the room it works in) goes
//! from stage 2 or 3 back to stage 1. The reward is the one of the highest stage the room had since it was last clean.
void Creature::computeMoodDirtRooms()
{
    std::vector<Room*> usedRooms;
    if((mHomeTile != nullptr) && (mHomeTile->getCoveringRoom() != nullptr))
        usedRooms.push_back(mHomeTile->getCoveringRoom());

    if(isActionInList(CreatureActionType::useRoom))
    {
        Tile* tile = getPositionTile();
        Room* workRoom = (tile == nullptr) ? nullptr : tile->getCoveringRoom();
        if((workRoom != nullptr) && (std::find(usedRooms.begin(), usedRooms.end(), workRoom) == usedRooms.end()))
            usedRooms.push_back(workRoom);
    }

    std::set<std::string> usedNames;
    for(Room* room : usedRooms)
    {
        const std::string roomName = room->getName();
        usedNames.insert(roomName);
        const uint32_t stage = room->getDirtStage();
        std::map<std::string, uint32_t>::iterator it = mMoodDirtRooms.find(roomName);
        if(stage >= 2)
        {
            if((it == mMoodDirtRooms.end()) || (it->second < stage))
                mMoodDirtRooms[roomName] = stage;
            continue;
        }

        if(it != mMoodDirtRooms.end())
        {
            changeStoredMoodBySensitivity(CreatureMoodDirt::getCleanedReward(*this, it->second));
            mMoodDirtRooms.erase(it);
        }
    }

    // A room the creature does not use any more can not be cleaned for it
    for(std::map<std::string, uint32_t>::iterator it = mMoodDirtRooms.begin(); it != mMoodDirtRooms.end();)
    {
        if(usedNames.count(it->first) == 0)
            it = mMoodDirtRooms.erase(it);
        else
            ++it;
    }
}

//! \brief Lets every running effect act for the turns that passed and drops the ones that ended; the end of the
//! Curse and of the Blessing is heard.
void Creature::computeMoodEffects(int32_t turns)
{
    for(std::vector<CreatureMoodEffect>::iterator it = mMoodEffects.begin(); it != mMoodEffects.end();)
    {
        const double effectTurns = std::min(static_cast<double>(turns), it->mTurnsLeft);
        double points = it->mStrength * effectTurns;
        if(points < 0.0)
            points = ItemEffects::moodModifier(*this, points);

        changeStoredMood(points);
        it->mTurnsLeft -= effectTurns;
        if(it->mTurnsLeft <= 0.0)
        {
            // The Curse and the Blessing of the keeper end with a sound of their own
            if(getIsOnServerMap() && (it->mName == "Curse"))
                SoundEvents::fireAtCreature(*this, "Spells/CurseEnd");
            else if(getIsOnServerMap() && (it->mName == "Blessing"))
                SoundEvents::fireAtCreature(*this, "Spells/BlessingEnd");
            it = mMoodEffects.erase(it);
            mNeedFireRefresh = true;
        }
        else
        {
            ++it;
        }
    }
}

//! \brief Maps the mood of a creature loaded from a save without stored mood to the stored mood: the old formula gives
//! the old mood (with the temporary moods the save held), which is mapped range to range.
void Creature::mapOldSaveMoodToStored()
{
    mMoodFromOldSave = false;
    const double temporary = ItemEffects::moodModifier(*this, mTavernMood) + ItemEffects::moodModifier(*this, mSpaMood) +
        ItemEffects::moodModifier(*this, mInfirmaryMood) + ItemEffects::moodModifier(*this, mMerchantMood) +
        mPrisonMood + mTortureMood;
    mTavernMood = 0.0;
    mTavernMoodTurns = 0.0;
    mSpaMood = 0.0;
    mInfirmaryMood = 0.0;
    mInfirmaryMoodTurns = 0.0;
    mMerchantMood = 0.0;
    mPrisonMood = 0.0;
    mTortureMood = 0.0;
    setStoredMood(CreatureMoodManager::mapOldSaveMood(CreatureMoodManager::computeOldSaveMood(*this, temporary)));
}

//! \brief Advances the stored mood by the turns that passed since the last look and reads the mood level again. A mood
//! that rises to happy or falls to angry plays the happy or angry sound of the class.
void Creature::computeMood()
{
    const bool hasMood = !mDefinition->getCreatureMoods().empty();
    if(mMoodFromOldSave)
    {
        if(hasMood)
            mapOldSaveMoodToStored();
        else
            mMoodFromOldSave = false;
    }

    const int32_t turns = std::max(1, mMoodTurnsPending);
    mMoodTurnsPending = 0;
    if(hasMood)
    {
        computeMoodProblems(turns);
        computeMoodHatedPairs(turns);
        computeMoodDirtRooms();
    }
    computeMoodEffects(turns);
    mMoodPrimed = true;
    noteWishMet();

    mMoodPoints = getEffectiveMood();

    const bool prayed = mPrayedSinceMoodLook;
    mPrayedSinceMoodLook = false;
    CreatureMoodLevel oldMoodValue = mMoodValue;
    mMoodValue = CreatureMoodManager::getCreatureMoodLevel(mMoodPoints);
    if(mMoodValue == oldMoodValue)
        return;

    mNeedFireRefresh = true;

    fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::moodStage), static_cast<int32_t>(mMoodValue),
        static_cast<int32_t>(oldMoodValue), true);

    // The creature lets its mood be heard when it rises to happy or falls to angry (not when the mood was not known)
    if(oldMoodValue != CreatureMoodLevel::Unknown)
    {
        if(mMoodValue == CreatureMoodLevel::Happy)
            fireCreatureVoice(CreatureVoice::Happy);
        else if((mMoodValue >= CreatureMoodLevel::Angry) && (oldMoodValue < CreatureMoodLevel::Angry))
            fireCreatureVoice(CreatureVoice::Angry);
    }

    // The anger fell below the angry level while the relief of a prayer in the temple was working: calmed
    if((oldMoodValue >= CreatureMoodLevel::Angry) && (mMoodValue < CreatureMoodLevel::Angry) &&
       (mMoodValue != CreatureMoodLevel::Unknown) && prayed)
    {
        fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::calmed), static_cast<int32_t>(mMoodValue),
            static_cast<int32_t>(oldMoodValue), true);
    }

    if((mMoodValue >= CreatureMoodLevel::Furious) &&
       (oldMoodValue < CreatureMoodLevel::Furious))
    {
        // We became unhappy
        fireChatMsgFurious();
    }
    else if((mMoodValue > CreatureMoodLevel::Neutral) &&
       (oldMoodValue <= CreatureMoodLevel::Neutral))
    {
        // We became unhappy
        fireChatMsgUnhappy();
    }
}

//! \brief Returns true if the keeper has a portal that this creature can walk to.
bool Creature::hasReachableOwnPortal()
{
    Tile* myTile = getPositionTile();
    if((myTile == nullptr) || (getSeat() == nullptr))
        return false;

    std::vector<Room*> portals = getGameMap()->getRoomsByTypeAndSeat(RoomType::portal, getSeat());
    portals = getGameMap()->getReachableRooms(portals, myTile, this);
    return !portals.empty();
}

//! \brief Resets the leave clock, ends a running rampage and turns back a creature that walks to its portal because of the
//! draw: the mood is back at the Upset level (a solved problem, Make Happy) or a Charisma item was put on.
void Creature::stopMoodDecision()
{
    mLeaveClockRunning = false;
    mLeaveClockSeconds = 0.0;
    if(isRampaging())
        endRampage();

    if(!mLeavingByMood)
        return;

    mLeavingByMood = false;
    if(isActionInList(CreatureActionType::leaveDungeon))
    {
        // The creature turns back and stays
        OD_LOG_INF("creature=" + getName() + " stays, its mood is back");
        clearDestinations(EntityAnimation::idle_anim, true, true);
        clearActionQueue();
    }
}

//! \brief The creature that walks to its portal because of the draw found no portal it can reach: it draws again.
void Creature::drawMoodDecisionAgain()
{
    if(!mLeavingByMood)
        return;

    mLeavingByMood = false;
    drawMoodDecision();
}

//! \brief Once per turn. The leave clock starts when the effective mood reaches 0, counts game time and is reset when the
//! effective mood is back at the Upset level (CreatureMoodAngry) or a Charisma item is put on. It pauses while the creature
//! is held in the hand, knocked out or possessed. When it reaches TimePayDay the creature draws. A running rampage is
//! counted down and ends at once when the mood is back at the Upset level.
void Creature::upkeepMoodDecision()
{
    if((mDefinition == nullptr) || mDefinition->getCreatureMoods().empty() || (getSeat() == nullptr) ||
       getSeat()->isRogueSeat() || !isAlive() || !getIsOnServerMap())
    {
        stopMoodDecision();
        return;
    }

    // A walk to the portal that was interrupted (a fight, a pick up) is over
    if(mLeavingByMood && !isActionInList(CreatureActionType::leaveDungeon))
        mLeavingByMood = false;

    const ConfigManager& config = ConfigManager::getSingleton();
    const double effective = getEffectiveMood();
    const double charisma = effective - mStoredMood;
    const bool charismaPutOn = (mCharismaSeen >= 0.0) && (charisma > mCharismaSeen);
    mCharismaSeen = charisma;
    if((effective >= static_cast<double>(config.getCreatureMoodAngry())) || charismaPutOn)
    {
        stopMoodDecision();
        return;
    }

    if(isRampaging())
    {
        upkeepRampage();
        return;
    }

    const bool paused = mIsInHand || isKo() || isPossessed();
    if(!mLeaveClockRunning)
    {
        if(paused || (effective > 0.0))
            return;

        OD_LOG_INF("creature=" + getName() + " starts its leave clock");
        mLeaveClockRunning = true;
        mLeaveClockSeconds = 0.0;
        return;
    }

    if(paused)
        return;

    mLeaveClockSeconds += getGameMap()->getLastTurnSeconds();
    if((mLeaveClockSeconds >= static_cast<double>(config.getTimePayDay())) &&
       !isActionInList(CreatureActionType::leaveDungeon))
    {
        drawMoodDecision();
    }
}

//! \brief The draw after one pay day at the bottom of the mood, with the chances of the creature type: leave the dungeon
//! (the creature draws again when no own portal is reachable), turn rogue or rampage. The leave clock starts a new period,
//! so a creature that is still at the bottom one pay day later draws again.
void Creature::drawMoodDecision()
{
    mLeaveClockSeconds = 0.0;
    const double leaveChance = std::max(0.0, mDefinition->getMoodLeaveChance());
    const double rampageChance = std::max(0.0, mDefinition->getMoodRampageChance());
    const double rogueChance = std::max(0.0, mDefinition->getMoodRogueChance());
    const double total = leaveChance + rampageChance + rogueChance;
    if(total <= 0.0)
        return;

    // A leave draw without a reachable portal is drawn again; the draws are bounded in case only "leave" is possible
    static const uint32_t MAX_DRAWS = 32;
    for(uint32_t draw = 0; draw < MAX_DRAWS; ++draw)
    {
        const double roll = Random::Double(0.0, total);
        if(roll < leaveChance)
        {
            if(!hasReachableOwnPortal())
                continue;

            OD_LOG_INF("creature=" + getName() + " wants to leave its dungeon");
            mLeavingByMood = true;
            leaveDungeon();
            // The best friend may follow (only with relationships on)
            reportLeavingToBestFriend();
            return;
        }

        if(roll < leaveChance + rampageChance)
        {
            OD_LOG_INF("creature=" + getName() + " starts to rampage");
            startRampage();
            return;
        }

        // The creature turns rogue
        OD_LOG_INF("creature=" + getName() + " becomes rogue");
        fireChatMsgBecameRogue();
        changeSeat(getGameMap()->getSeatRogue());
        return;
    }
}

//! \brief Starts a rampage of one pay day: the creature drops what it does and walks through the rooms of its keeper.
void Creature::startRampage()
{
    const ConfigManager& config = ConfigManager::getSingleton();
    mRampageSecondsLeft = static_cast<double>(config.getTimePayDay());
    mRampageHitTurns = static_cast<int32_t>(std::max(1.0, config.getRampageConfigDouble("RampageHitTurns")));
    mRampagePileTurns = static_cast<int32_t>(std::max(1.0, config.getRampageConfigDouble("RampagePileTurns")));
    clearRampageTarget();
    mLeaveClockSeconds = 0.0;
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    fireChatMsgRampaging();
    mNeedFireRefresh = true;
    computeCreatureOverlayMoodValue();
}

//! \brief Ends the running rampage and forgets its counters.
void Creature::endRampage()
{
    mRampageSecondsLeft = 0.0;
    mRampageHitTurns = 0;
    mRampagePileTurns = 0;
    clearRampageTarget();
    if(isActionInList(CreatureActionType::rampage))
    {
        clearDestinations(EntityAnimation::idle_anim, true, true);
        clearActionQueue();
    }
    mNeedFireRefresh = true;
    computeCreatureOverlayMoodValue();
}

//! \brief Once per turn while the creature rampages. The rampage lasts one pay day; at its end the creature draws again
//! (the mood is still below the Upset level, otherwise the rampage would have ended before). The creature puts a dirt pile
//! on its tile every RampagePileTurns and hits the room tile it stands on every RampageHitTurns.
void Creature::upkeepRampage()
{
    mRampageSecondsLeft -= getGameMap()->getLastTurnSeconds();
    if(mRampageSecondsLeft <= 0.0)
    {
        endRampage();
        drawMoodDecision();
        return;
    }

    Tile* myTile = getPositionTile();
    if(mIsInHand || isKo() || isPossessed() || (myTile == nullptr))
        return;

    const ConfigManager& config = ConfigManager::getSingleton();
    --mRampagePileTurns;
    if(mRampagePileTurns <= 0)
    {
        mRampagePileTurns = static_cast<int32_t>(std::max(1.0, config.getRampageConfigDouble("RampagePileTurns")));
        DirtPileEntity::createOnTile(getGameMap(), myTile, DirtPileKind::pile, mDefinition->getClassName());
    }

    Tile* target = getRampageTarget();
    if((target == nullptr) || (target != myTile))
        return;

    --mRampageHitTurns;
    if(mRampageHitTurns > 0)
        return;

    mRampageHitTurns = static_cast<int32_t>(std::max(1.0, config.getRampageConfigDouble("RampageHitTurns")));
    if(!CreatureActionRampage::hitTile(*this, *target))
        clearRampageTarget();
}

//! \brief Returns the room tile the rampaging creature walks to and hits, nullptr if it has none.
Tile* Creature::getRampageTarget() const
{
    if((mRampageTargetX < 0) || (mRampageTargetY < 0))
        return nullptr;

    return getGameMap()->getTile(mRampageTargetX, mRampageTargetY);
}

//! \brief Sets the room tile the rampaging creature hits and starts the count to the first hit.
void Creature::setRampageTarget(Tile* tile)
{
    if(tile == nullptr)
    {
        clearRampageTarget();
        return;
    }

    mRampageTargetX = tile->getX();
    mRampageTargetY = tile->getY();
    mRampageHitTurns = static_cast<int32_t>(std::max(1.0,
        ConfigManager::getSingleton().getRampageConfigDouble("RampageHitTurns")));
}

//! \brief Forgets the room tile of the rampage.
void Creature::clearRampageTarget()
{
    mRampageTargetX = -1;
    mRampageTargetY = -1;
}

//! \brief The settings of the brawl rules: the ones of the relationships when they are on, otherwise the ones of the
//! configuration (a rampage brawls also when the relationships are switched off).
RelationshipSettings Creature::getBrawlSettings() const
{
    const CreatureRelationships* relationships = getGameMap()->getCreatureRelationships();
    if(relationships != nullptr)
        return relationships->getSettings();

    return RelationshipSettings::fromConfig(ConfigManager::getSingleton().getRelationshipsConfig());
}

void Creature::computeCreatureOverlayHealthValue()
{
    if(!getIsOnServerMap())
        return;

    uint32_t value = 0;
    double hp = getHP();
    // Note that we make a special case for hp = 0 to avoid errors due to roundness
    if(hp <= 0)
    {
        value = NB_OVERLAY_HEALTH_VALUES - 1;
    }
    else
    {
        uint32_t nbSteps = NB_OVERLAY_HEALTH_VALUES - 2;
        double healthStep = getMaxHp() / static_cast<double>(nbSteps);
        double tmpHealth = getMaxHp();
        for(value = 0; value < nbSteps; ++value)
        {
            if(hp >= tmpHealth)
                break;

            tmpHealth -= healthStep;
        }
    }

    if(mOverlayHealthValue != value)
    {
        mOverlayHealthValue = value;
        mNeedFireRefresh = true;
    }
}

void Creature::computeCreatureOverlayMoodValue()
{
    if(!getIsOnServerMap())
        return;

    uint32_t value = 0;
    // The creature mood applies only if the creature is alive
    if(isAlive())
    {
        switch(mMoodValue)
        {
            case CreatureMoodLevel::Angry:
                value |= CreatureMoodValues::Angry;
                break;
            case CreatureMoodLevel::Furious:
                value |= CreatureMoodValues::Furious;
                break;
            default:
                break;
        }

        // A rampaging creature shows the Furious icon
        if(isRampaging())
            value |= CreatureMoodValues::Furious;

        // We update the mood bit array according to actions in the list
        for (const std::unique_ptr<CreatureAction>& ca : mActions)
            value |= ca.get()->updateMoodModifier();

        if(mKoTurnCounter < 0)
            value |= CreatureMoodValues::KoDeath;
        else if(mKoTurnCounter > 0)
            value |= CreatureMoodValues::KoTemp;

        if(isHungry())
            value |= CreatureMoodValues::Hungry;

        if(isTired())
            value |= CreatureMoodValues::Tired;

        if(mSeatPrison != nullptr)
            value |= CreatureMoodValues::InJail;
    }

    if(mOverlayMoodValue != value)
    {
        mOverlayMoodValue = value;
        mNeedFireRefresh = true;
    }
}

//! \brief Adds an effect to the creature. A strength, speed or defense effect of a source that already has a running
//! effect only refreshes the running one.
void Creature::addCreatureEffect(CreatureEffect* effect)
{
    if(effect->getEffectName() == EFFECT_NAME_SPEED || effect->getEffectName() == "Frozen")
        effect->startEffect(*this);
    // A strength, speed or defense effect that a running effect of the same source already provides only refreshes the
    // running one: the same skill or spell cast again does not stack
    if(isStackingEffect(*effect))
    {
        const std::string refreshKey = effectRefreshKey(*effect);
        for(EntityParticleEffect* entityEffect : mEntityParticleEffects)
        {
            if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
                continue;

            CreatureParticleEffect* running = static_cast<CreatureParticleEffect*>(entityEffect);
            if(running->mEffect->getEffectName() != effect->getEffectName() ||
               running->mEffect->getNbTurnsEffect() == 0.0 || effectRefreshKey(*running->mEffect) != refreshKey)
            {
                continue;
            }

            running->mEffect->mNbTurnsEffect = effect->getNbTurnsEffect();
            running->mNbTurnsEffect = static_cast<int32_t>(std::ceil(effect->getNbTurnsEffect()));
            delete effect;
            mNeedFireRefresh = true;
            return;
        }
    }

    std::string effectName = nextParticleSystemsName();

    OD_LOG_INF("Added CreatureEffect name=" + effectName + " on creature=" + getName());

    CreatureParticleEffect* particleEffect = new CreatureParticleEffect(*this, effectName, effect->getParticleEffectScript(),
        static_cast<int32_t>(std::ceil(effect->getNbTurnsEffect())), effect);
    mEntityParticleEffects.push_back(particleEffect);

    mNeedFireRefresh = true;
}

void Creature::addParticleEffect(const std::string& effectScript, int32_t nbTurns)
{
    EntityParticleEffect* effect = new EntityParticleEffect(
        nextParticleSystemsName(), effectScript, nbTurns);
    mEntityParticleEffects.push_back(effect);
}

bool Creature::removeCreatureEffect(CreatureEffect* effectForDeletion)
{
    mNeedFireRefresh = false;
    for(std::vector<EntityParticleEffect*>::iterator it =  mEntityParticleEffects.begin(); it != mEntityParticleEffects.end(); ++it)
    {
        CreatureParticleEffect* effect = static_cast<CreatureParticleEffect*>(*it);
        if(effect->mEffect == effectForDeletion)
        {
            effect->mNbTurnsEffect = 0 ;
            effect->mEffect->mNbTurnsEffect = 0 ;
            mNeedFireRefresh = true;
            return true;
        }
        
    }
    return false;
}

bool Creature::isDefector() const
{
    for(const EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* creatureEffect = static_cast<const CreatureParticleEffect*>(effect);
        if((creatureEffect->mEffect->getEffectName() == "Defector") &&
           (creatureEffect->mEffect->getNbTurnsEffect() > 0))
        {
            return true;
        }
    }

    return false;
}

bool Creature::isHexenHen() const
{
    if(!getIsOnServerMap())
        return mIsHexenHen;

    for(const EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* creatureEffect = static_cast<const CreatureParticleEffect*>(effect);
        if((creatureEffect->mEffect->getEffectName() == "HexenHen") &&
           (creatureEffect->mEffect->getNbTurnsEffect() > 0))
        {
            return true;
        }
    }

    return false;
}

bool Creature::isFrozen() const
{
    if(!getIsOnServerMap())
        return false;

    for(const EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* creatureEffect = static_cast<const CreatureParticleEffect*>(effect);
        if((creatureEffect->mEffect->getEffectName() == "Frozen") &&
           (creatureEffect->mEffect->getNbTurnsEffect() > 0))
        {
            return true;
        }
    }

    return false;
}

//! \brief True (server side) while the Invisible skill or the Invisibility spell hides the creature from enemy
//! creatures.
bool Creature::isInvisible() const
{
    if(!getIsOnServerMap())
        return false;

    for(const EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* creatureEffect = static_cast<const CreatureParticleEffect*>(effect);
        if(((creatureEffect->mEffect->getEffectName() == "Invisible") ||
            (creatureEffect->mEffect->getEffectName() == CreatureEffectSpellInvisible::EFFECT_NAME)) &&
           (creatureEffect->mEffect->getNbTurnsEffect() > 0))
        {
            return true;
        }
    }

    return false;
}

//! \brief True while the Invisibility spell hides the creature (server: running effect; client: state of the server).
bool Creature::isSpellInvisible() const
{
    if(!getIsOnServerMap())
        return mSpellInvisible;

    for(const EntityParticleEffect* effect : mEntityParticleEffects)
    {
        if(effect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        const CreatureParticleEffect* creatureEffect = static_cast<const CreatureParticleEffect*>(effect);
        if((creatureEffect->mEffect->getEffectName() == CreatureEffectSpellInvisible::EFFECT_NAME) &&
           (creatureEffect->mEffect->getNbTurnsEffect() > 0))
        {
            return true;
        }
    }

    return false;
}

//! \brief Server side. Ends every running Invisibility spell effect of the creature; the Invisible skill stays.
void Creature::endSpellInvisibility()
{
    if(!getIsOnServerMap())
        return;

    bool ended = false;
    for(EntityParticleEffect* entityEffect : mEntityParticleEffects)
    {
        if(entityEffect->getEntityParticleEffectType() != EntityParticleEffectType::creature)
            continue;

        CreatureParticleEffect* effect = static_cast<CreatureParticleEffect*>(entityEffect);
        if((effect->mEffect->getEffectName() != CreatureEffectSpellInvisible::EFFECT_NAME) ||
           (effect->mEffect->getNbTurnsEffect() <= 0.0))
        {
            continue;
        }

        effect->mEffect->mNbTurnsEffect = 0.0;
        effect->mNbTurnsEffect = 0;
        ended = true;
    }

    if(ended)
    {
        OD_LOG_INF("Invisibility spell ended on creature=" + getName());
        mNeedFireRefresh = true;
    }
}

//! \brief Sends the creature only to the seats allied to it while the Invisibility spell hides it.
void Creature::notifySeatsWithVision(const std::vector<Seat*>& seats, NodeType nt)
{
    if(!getIsOnServerMap() || !isSpellInvisible())
    {
        MovableGameEntity::notifySeatsWithVision(seats, nt);
        return;
    }

    std::vector<Seat*> allies;
    for(Seat* seat : seats)
    {
        if(seat->isAlliedSeat(getSeat()))
            allies.push_back(seat);
    }
    MovableGameEntity::notifySeatsWithVision(allies, nt);
}

//! \brief Client side. Shows the body half transparent while the Invisibility spell hides the creature.
void Creature::updateSpellInvisibleLook()
{
    if(getIsOnServerMap() || !isMeshExisting())
        return;

    if(mSpellInvisibleShown == mSpellInvisible)
        return;

    mSpellInvisibleShown = mSpellInvisible;
    RenderManager::getSingleton().rrSetCreatureOpacity(this, mSpellInvisible ? SPELL_INVISIBLE_OPACITY : 1.0f);
}

//! \brief Workers (magic beings) and the champion (it cannot be hurt) never get sick; a dead creature neither.
bool Creature::canCatchPlague() const
{
    return isAlive() && !mDefinition->isWorker() && !mDefinition->isChampion();
}

//! \brief Server side. The creature gets sick when it can catch the plague and is not sick yet.
bool Creature::catchPlague(int32_t sourceSeatId)
{
    if(!getIsOnServerMap() || mPlagueSick || !canCatchPlague())
        return false;

    OD_LOG_INF("Creature=" + getName() + " caught the plague");
    mPlagueSick = true;
    mPlagueSeatId = sourceSeatId;
    mNeedFireRefresh = true;
    return true;
}

//! \brief Server side. Cures the plague and ends the green look at once on the clients that see the creature.
void Creature::curePlague()
{
    if(!mPlagueSick)
        return;

    OD_LOG_INF("Creature=" + getName() + " was cured of the plague");
    mPlagueSick = false;
    mPlagueSeatId = -1;
    // The look is permanent on a client until it gets the ended effect, which the next turn deletes on the server:
    // the clients are told at once, while the ended effect is still there
    if(endParticleEffectsByScript(PLAGUE_SCRIPT) > 0)
    {
        mNeedFireRefresh = true;
        fireCreatureRefreshIfNeeded();
    }
}

//! \brief Server side. Damage, infection and look of a sick creature for one turn; now and then it coughs.
void Creature::upkeepPlague()
{
    if(!mPlagueSick || !getIsOnServerMap() || !isAlive())
        return;

    // A creature that cannot be sick (a worker, the champion) does not keep the state
    if(!canCatchPlague())
    {
        mPlagueSick = false;
        mPlagueSeatId = -1;
        return;
    }

    // A sick creature on a cot of an infirmary is in its care: it is cured there, as on its admission (also when it
    // caught the plague while lying on the cot)
    if(isActionInList(CreatureActionType::infirmaryRest))
    {
        curePlague();
        return;
    }

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return;

    // The sick creature coughs now and then
    if(Random::Uint(0, PLAGUE_COUGH_ONE_IN - 1) == 0)
        Spell::fireSpellSound(*myTile, "PlagueCough");

    const ConfigManager& config = ConfigManager::getSingleton();

    // The green look. It is renewed while the creature stands; a knock out removes every look of the creature, so the
    // look comes back when it gets up
    if(mKoTurnCounter == 0)
    {
        EntityParticleEffect* look = nullptr;
        for(EntityParticleEffect* effect : mEntityParticleEffects)
        {
            if((effect->getEntityParticleEffectType() == EntityParticleEffectType::basic) &&
               (effect->mScript == PLAGUE_SCRIPT) && (effect->mNbTurnsEffect > 0))
            {
                look = effect;
            }
        }
        if(look == nullptr)
        {
            addParticleEffect(PLAGUE_SCRIPT, PLAGUE_LOOK_TURNS);
            mNeedFireRefresh = true;
        }
        else if(look->mNbTurnsEffect <= PLAGUE_LOOK_TURNS / 2)
        {
            look->mNbTurnsEffect = PLAGUE_LOOK_TURNS;
            mNeedFireRefresh = true;
        }
    }

    // The infection: every creature within PlagueInfectRadius tiles (own, allied and enemy alike) may catch it
    const int32_t radius = static_cast<int32_t>(config.getSpellConfigUInt32("PlagueInfectRadius"));
    const double chance = config.getSpellConfigDouble("PlagueInfectChancePerTurn");
    std::vector<Creature*> creatures = getGameMap()->getCreatures();
    for(Creature* creature : creatures)
    {
        if((creature == this) || creature->isPlagueSick() || !creature->canCatchPlague() || !creature->getIsOnMap())
            continue;

        Tile* tile = creature->getPositionTile();
        if(tile == nullptr)
            continue;

        if((std::abs(tile->getX() - myTile->getX()) > radius) || (std::abs(tile->getY() - myTile->getY()) > radius))
            continue;

        if(Random::Double(0.0, 1.0) < chance)
            creature->catchPlague(mPlagueSeatId);
    }

    // The damage, every turn until the creature is cured or dies (also while it is knocked out). A death by the plague is
    // a normal death
    const Seat* plagueSeat = getGameMap()->getSeatById(mPlagueSeatId);
    const double damage = SkillManager::getResearchValue(plagueSeat, SkillType::spellPlague,
        config.getSpellConfigDouble("PlagueDamagePerTurn"), ResearchEffect::Damage);
    takeDamage(nullptr, damage, 0.0, 0.0, 0.0, myTile, false);
}

//! \brief Server side. Sends a sick creature of a keeper to the nearest own infirmary with a free cot, unless it is
//! fighting, held, carried, possessed, a prisoner, a chicken, leaving or rampaging.
void Creature::handlePlagueWalk()
{
    if(!mPlagueSick || !getIsOnServerMap() || !isAlive() || isKo() || mIsInHand || mIsBeingDragged || isPossessed() ||
       isInContainment() || isHexenHen() || !canCatchPlague())
    {
        return;
    }

    if(isActionInList(CreatureActionType::searchInfirmary) || isActionInList(CreatureActionType::infirmaryRest))
        return;

    // It does not walk there while it is fighting
    if(isActionInList(CreatureActionType::fight) || isActionInList(CreatureActionType::fightFriendly) ||
       isActionInList(CreatureActionType::flee))
    {
        return;
    }

    if(isActionInList(CreatureActionType::leaveDungeon) || isActionInList(CreatureActionType::rampage) ||
       isActionInList(CreatureActionType::carryEntity))
    {
        return;
    }

    if(CreatureActionSearchInfirmary::findInfirmaryTile(*this) == nullptr)
        return;

    stopWalking();
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionSearchInfirmary>(*this));
}

const std::string& Creature::getCurrentMeshName() const
{
    static const std::string chickenMeshName = "Chicken.mesh";
    if(isHexenHen())
        return chickenMeshName;

    return getDefinition()->getMeshName();
}

//! \brief Client side. Swaps the body for the chicken and back; the new body keeps the look of the Invisibility spell.
void Creature::updateHexenHenMesh()
{
    if(getIsOnServerMap() || !isMeshExisting() || !getIsOnMap())
        return;

    if(mHexenHenMeshShown == mIsHexenHen)
        return;

    destroyMeshWeapons();
    mHexenHenMeshShown = mIsHexenHen;
    RenderManager::getSingleton().rrChangeCreatureMesh(this);
    createMeshWeapons();
    RenderManager::getSingleton().rrScaleCreature(*this);
    // The new body gets the half transparent look of the Invisibility spell again
    mSpellInvisibleShown = false;
    updateSpellInvisibleLook();
}

void Creature::handleHexenHenUpkeep()
{
    if(!mActions.empty())
    {
        clearActionQueue();
        clearDestinations(EntityAnimation::idle_anim, true, true);
    }

    if(isMoving())
        return;

    if(Random::Int(0, 3) != 0)
        return;

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return;

    Tile* destTile = getGameMap()->getTile(myTile->getX() + Random::Int(-2, 2), myTile->getY() + Random::Int(-2, 2));
    // The wandering target must be a tile with a free standing point, not one covered by furniture
    if((destTile == nullptr) || (destTile == myTile) || !canGoThroughTile(destTile) ||
       !RoomObjectNavigation::hasStandingPosition(*this, *destTile))
        return;

    std::list<Tile*> tempPath = getGameMap()->path(this, destTile);
    if(tempPath.empty())
        return;

    std::vector<Ogre::Vector2> path;
    tileToVector2(tempPath, path, true, 0.0);
    setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
}

bool Creature::isHurt() const
{
    //On server side, we test HP
    if(getIsOnServerMap())
        return getHP() < getMaxHp();

    // On client side, we test overlay value. 0 represents full health
    return mOverlayHealthValue > 0;
}

bool Creature::isKo() const
{
    if(getIsOnServerMap())
        return mKoTurnCounter != 0;

    // On client side, we test mood overlay value
    return (mOverlayMoodValue & CreatureMoodValues::KoDeathOrTemp) != 0;
}

bool Creature::isKoDeath() const
{
    if(getIsOnServerMap())
        return mKoTurnCounter < 0;

    // On client side, we test mood overlay value
    return (mOverlayMoodValue & CreatureMoodValues::KoDeath) != 0;
}

bool Creature::isKoTemp() const
{
    if(getIsOnServerMap())
        return mKoTurnCounter > 0;

    // On client side, we test mood overlay value
    return (mOverlayMoodValue & CreatureMoodValues::KoTemp) != 0;
}

bool Creature::isInPrison() const
{
    return mSeatPrison != nullptr;
}

void Creature::correctEntityMovePosition(Ogre::Vector2& position)
{
    static const double offset = 0.3;
    if(position.x > 0)
        position.x += Random::Double(-offset, offset);

    if(position.y > 0)
        position.y += Random::Double(-offset, offset);

    // if(position.z > 0)
    //     position.z += Random::Double(-offset, offset);
}

void Creature::checkWalkPathValid(bool includeWalkDistortion)
{
    bool stop = false;
    for(const Ogre::Vector2& dest : mWalkQueue)
    {
        Tile* tile = getGameMap()->getTile(Helper::round(dest.x), Helper::round(dest.y));
        if(tile == nullptr)
        {
            stop = true;
            break;
        }

        if(!canGoThroughTile(tile))
        {
            stop = true;
            break;
        }
    }

    if(!stop && getIsOnServerMap())
        stop = RoomObjectNavigation::blocked(*this,
            std::vector<Ogre::Vector2>(mWalkQueue.begin(), mWalkQueue.end()), includeWalkDistortion);

    if(!stop)
        return;

    // There is an unpassable tile in our way. We stop what we are doing
    clearDestinations(EntityAnimation::idle_anim, true, true);
}

//! \brief Reports the one-upkeep interval after a worker step; action scheduling remains unchanged.
void Creature::recordWorkerStepRecovery()
{
    mAttackRecoveryDuration = 1;
    mAttackRecoveryTurns = mAttackRecoveryDuration;
    ++mAttackRecoverySerial;
    mNeedFireRefresh = true;
}

//! \brief Sets the job cooldown with the configured slap adjustment.
void Creature::setJobCooldown(int val)
{
    // If the creature has been slapped, its cooldown is decreased
    if(hasSlapEffect())
        val = Helper::round(static_cast<float>(val * ConfigManager::getSingleton().getSlapJobCooldownFactor()));

    mJobCooldown = val;
    mJobCooldownDuration = static_cast<uint32_t>(std::max(0, val));
    if(val > 0)
        ++mAttackRecoverySerial;
    mNeedFireRefresh = true;
}

bool Creature::isTired() const
{
    if(getIsOnServerMap())
        return mWakefulness <= ConfigManager::getSingleton().getTiredWakefulness();

    return (mOverlayMoodValue & CreatureMoodValues::Tired) != 0;
}

//! \brief Returns whether hunger has reached the configured threshold.
bool Creature::isHungry() const
{
    if(getIsOnServerMap())
        return mHunger >= ConfigManager::getSingleton().getHungerSeek();

    return (mOverlayMoodValue & CreatureMoodValues::Hungry) != 0;
}

//! \brief Detects urgent needs unless fighting, fleeing, retreating with its combat group, bathing, held, knocked out,
//! imprisoned or leaving.
bool Creature::needInterrupt(bool servingNeed) const
{
    // A member of a retreating combat group reaches the gathering tile first
    if(mSpaBathing || mIsInHand || isKo() || isInPrison() || isActionInList(CreatureActionType::leaveDungeon) ||
       isActionInList(CreatureActionType::fight) || isActionInList(CreatureActionType::fightFriendly) ||
       isActionInList(CreatureActionType::flee) || isActionInList(CreatureActionType::groupRetreat))
        return false;
    if(mUrge >= ConfigManager::getSingleton().getDirtConfigDouble("UrgeSeek") &&
       !hasActionBeenTried(CreatureActionType::searchToilet) && RoomToilet::hasToiletRoomFor(*this))
        return true;
    if(servingNeed)
        return false;
    if(isHungry() && !hasActionBeenTried(CreatureActionType::searchFood))
    {
        for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::hatchery, getSeat()))
            if(room->numCoveredTiles() > 0)
                return true;
    }
    if(mDefinition->hasThirst() && mThirst >= ConfigManager::getSingleton().getTavernConfigDouble("ThirstSeek") &&
       !hasActionBeenTried(CreatureActionType::searchDrink))
    {
        for(Room* room : getGameMap()->getRoomsByTypeAndSeat(RoomType::tavern, getSeat()))
            if(room->numCoveredTiles() > 0)
                return true;
    }
    return false;
}

//! \brief Ends knockout state and permits one item drop in the next fight.
void Creature::resetKoTurns()
{
    if(getIsOnServerMap())
        getGameMap()->getLevelScript().clearFatalShot(getName());
    mKoTurnCounter = 0;
    mKoDroppedThisFight = false;
    mNeedFireRefresh = true;
}

void Creature::knockOutToDeath()
{
    if(mKoTurnCounter < 0)
        return;

    mKoTurnCounter = -ConfigManager::getSingleton().getNbTurnsKoCreatureAttacked() *
        ItemEffects::remainingFactor(*this, "QuickRise");
    OD_LOG_INF("creature=" + getName() + " has been knocked out");
    dropCarriedEquipment();
    computeCreatureOverlayMoodValue();
    mNeedFireRefresh = true;
}

//! \brief Stuns a living creature for the resisted duration without replacing a longer stun.
void Creature::stun(double nbTurns)
{
    if(!isAlive() || (nbTurns <= 0) || (mKoTurnCounter < 0))
        return;

    const double resisted = nbTurns * ItemEffects::remainingFactor(*this, "ThickSkull") *
        ItemEffects::remainingFactor(*this, "Steadfast");
    mKoTurnCounter = std::max(mKoTurnCounter, resisted);
    computeCreatureOverlayMoodValue();
    clearActionQueue();
    mNeedFireRefresh = true;
}

void Creature::setInJail(Room* prison)
{
    if(prison == nullptr)
    {
        if(mSeatPrison == nullptr)
            return;

        mSeatPrison = nullptr;
        mNeedFireRefresh = true;
        return;
    }

    // Creature is set in prison
    if(mSeatPrison == prison->getSeat())
        return;

    mSeatPrison = prison->getSeat();
    mNeedFireRefresh = true;
}

//! \brief Returns current health weighted by the configured level threat curve.
double Creature::getThreat() const
{
    // Threat multiplier in percent from the configured level table. Above its last
    // level, continue the difference between its last two entries.
    const std::vector<double>& threatPercentByLevel = ConfigManager::getSingleton().getThreatPercentByLevel();
    unsigned int level = (mLevel < 1) ? 1 : mLevel;
    double percent;
    if(level <= threatPercentByLevel.size())
        percent = threatPercentByLevel[level - 1];
    else
        percent = threatPercentByLevel.back() +
            (threatPercentByLevel.back() - threatPercentByLevel[threatPercentByLevel.size() - 2]) *
            static_cast<double>(level - threatPercentByLevel.size());

    return mHp * percent / 100.0;
}

bool Creature::isDangerous(const Creature* creature, int distance) const
{
    if(getDefinition()->isWorker())
        return false;

    if(isHexenHen())
        return false;

    return true;
}

void Creature::clientUpkeep()
{
    MovableGameEntity::clientUpkeep();
    if(mDropCooldown > 0)
        --mDropCooldown;
}

//! \brief Sets the speed modifier of the effects and recomputes the move speeds (the move% passives included).
void Creature::setMoveSpeedModifier(double modifier)
{
    mSpeedModifier = modifier;

    mGroundSpeed = mDefinition->getMoveSpeedGround();
    mWaterSpeed = mDefinition->getMoveSpeedWater();
    mLavaSpeed  = mDefinition->getMoveSpeedLava();

    double multiplier = mLevel - 1;
    if (multiplier > 0.0)
    {
        mGroundSpeed += mDefinition->getGroundSpeedPerLevel() * multiplier;
        mWaterSpeed += mDefinition->getWaterSpeedPerLevel() * multiplier;
        mLavaSpeed += mDefinition->getLavaSpeedPerLevel() * multiplier;
    }

    // The move% passives raise every speed
    const double speedFactor = mSpeedModifier * (1.0 + getSkillPassive("move%") / 100.0);
    mGroundSpeed *= speedFactor;
    mWaterSpeed *= speedFactor;
    mLavaSpeed *= speedFactor;
    mNeedFireRefresh = true;
}

void Creature::clearMoveSpeedModifier()
{
    setMoveSpeedModifier(1.0);
}

//! \brief Adds temporary defense bonuses to the same natural combat curves used by stat creation.
void Creature::setDefenseModifier(double phy, double mag, double ele)
{
    mPhysicalDefense = CreatureProgression::combatStat(mDefinition->getPhysicalDefense(),
        mDefinition->getPhysicalDefPerLevel(), mLevel, CreatureProgression::damageMultiplier);
    mMagicalDefense = CreatureProgression::combatStat(mDefinition->getMagicalDefense(),
        mDefinition->getMagicalDefPerLevel(), mLevel, CreatureProgression::damageMultiplier);
    mElementDefense = CreatureProgression::combatStat(mDefinition->getElementDefense(),
        mDefinition->getElementDefPerLevel(), mLevel, CreatureProgression::damageMultiplier);

    mPhysicalDefense += phy;
    mMagicalDefense += mag;
    mElementDefense += ele;

    // Improve the stats to the current level through the natural combat curves above.

    mNeedFireRefresh = true;
}

void Creature::clearDefenseModifier()
{
    setDefenseModifier(0.0, 0.0, 0.0);
}

void Creature::setStrengthModifier(double modifier)
{
    mModifierStrength = modifier;
    // Since strength is not used on client side, no need to send it
}

void Creature::clearStrengthModifier()
{
    setStrengthModifier(1.0);
}

bool Creature::isWarmup() const
{
    for(const CreatureSkillData& skillData : mSkillData)
    {
        if(skillData.mWarmup > 0.0)
            return true;
    }

    return false;
}

//! \brief Server side. Starts a fight against the enemies around with the battle cry of the class.
void Creature::fight()
{
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    bool ko = getSeat()->getKoCreatures();
    pushAction(Utils::make_unique<CreatureActionFight>(*this, nullptr, ko, true));
    fireCreatureVoice(CreatureVoice::BattleCry);
}

//! \brief Server side. Starts a fight against the given creature with the battle cry of the class.
void Creature::fightCreature(Creature& creature, bool ko, bool notifyPlayerIfHit)
{
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionFight>(*this, &creature, ko, notifyPlayerIfHit));
    fireCreatureVoice(CreatureVoice::BattleCry);
}

//! \brief Server side. The creature flees from its enemies with the flee sound of the class.
void Creature::flee()
{
    recordScriptEvent(*this, "afraid");
    fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::scared), 0, 0, false);
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionFlee>(*this));
    fireCreatureVoice(CreatureVoice::Flee);
}

//! \brief A creature in a gathered combat group does not flee on its own (G10, combat system G9); a member of a keeper's
//! group that does its work and every other creature follow the flight rules.
bool Creature::mayFleeOnItsOwn() const
{
    if(!getIsOnServerMap())
        return true;

    return !getGameMap()->getCombatGroups().isInGatheredGroup(getName());
}

//! \brief Starts fear flight, optionally playing the ghost flinch before moving, with the flee sound of the class.
void Creature::fleeFromTile(Tile* fearTile, double nbTurns, bool scaredPose)
{
    // Fear breaks the possession of the creature
    if(isPossessed())
        endPossession();

    recordScriptEvent(*this, "afraid");
    fireCosmeticEvent(static_cast<int32_t>(CosmeticEventType::scared), 1, 0, false);
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionFlee>(*this, fearTile, nbTurns, scaredPose));
    if(scaredPose)
        setAnimationState("Scared", false, Ogre::Vector3::ZERO, false);
    fireCreatureVoice(CreatureVoice::Flee);
}

//! \brief Applies a resisted temporary stun while retaining fractional duration.
void Creature::stunForTurns(int32_t nbTurns)
{
    // Only living creatures that are not already KO can be stunned
    if(!isAlive() || (mKoTurnCounter != 0))
        return;

    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    mKoTurnCounter = nbTurns * ItemEffects::remainingFactor(*this, "ThickSkull") *
        ItemEffects::remainingFactor(*this, "Steadfast");
    computeCreatureOverlayMoodValue();
}

void Creature::sleep()
{
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionSleep>(*this));
}

void Creature::leaveDungeon()
{
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionLeaveDungeon>(*this));
}

//! \brief Only the keeper whose portal brought the creature gives it a portal place (CampaignLevelRules).
bool Creature::takesPortalPlace() const
{
    if(getSeat() == nullptr)
        return false;
    return CampaignLevelRules::takesPortalPlace(mPortalSeatId, getSeat()->getId());
}

void Creature::changeSeat(Seat* newSeat)
{
    OD_LOG_INF("creature=" + getName() + " changes side from seatId=" + Helper::toString(getSeat()->getId()) + " to seatId=" + Helper::toString(newSeat->getId()));
    OD_ASSERT_TRUE_MSG(getSeat() != newSeat, "creature=" + getName() + ", seatId=" + Helper::toString(newSeat->getId()));
    // A neutral creature that joins a keeper is claimed
    if(getSeat()->isRogueSeat() && !newSeat->isRogueSeat())
        recordScriptEvent(*this, "claimed");

    setSeat(newSeat);
    if(getGameMap()->isRelationshipsEnabled())
        getGameMap()->getCreatureRelationships()->removeCreature(getName());
    // A creature that changes side starts at the lower end of Neutral
    mMoodValue = CreatureMoodLevel::Neutral;
    mStoredMood = ConfigManager::getSingleton().getCreatureMoodUpset();
    mMoodPoints = mStoredMood;
    mMoodPrimed = false;
    mMoodFromOldSave = false;
    mMoodProblems.clear();
    mMoodEffects.clear();
    mMoodDirtRooms.clear();
    mMoodRelationPairs.clear();
    mPrayedSinceMoodLook = false;
    mLeaveClockRunning = false;
    mLeaveClockSeconds = 0.0;
    mLeavingByMood = false;
    mCharismaSeen = -1.0;
    if(isRampaging())
        endRampage();
    mRageUntilTurn = 0;
    mBrawlResumeOpponent.clear();
    mWakefulness = 100;
    mHunger = 0;
    mThirst = 0.0;
    mTavernMood = 0.0;
    mTavernMoodTurns = 0.0;
    mDrunk = 0.0;
    mVomited = false;
    mHangoverTurns = 0.0;
    mTavernCooldownTurns = 0;
    mHangoverPending = false;
    mSpaMood = 0.0;
    mRelaxTurns = 0.0;
    mSpaMudTilesLeft = 0;
    mSpaBathing = false;
    mUrge = 0.0;
    mNbTurnsTorture = 0;
    mNbTurnsPrison = 0;
    mTortureMood = 0.0;
    mPrisonMood = 0.0;
    mTortureBrokenTurns = 0;
    mPrisonBrokenTurns = 0;
    mArenaKnockOut = false;
    mActiveSlapsCount = 0;
    mNbTurnsInHand = 0;
    mIsInHand = false;
    mNbTurnsOutOfWork = 0;
    mNbTurnsTortureMood = 0;
    mTorturedThisTurn = false;
    mSlapTurns.clear();
    clearDestinations(EntityAnimation::idle_anim, true, true);
    clearActionQueue();
    mNeedFireRefresh = true;
    if (getHomeTile() != nullptr)
    {
        RoomDormitory* home = static_cast<RoomDormitory*>(getHomeTile()->getCoveringBuilding());
        home->releaseTileForSleeping(getHomeTile(), this);
    }
}

void Creature::stopWalking()
{
    if(parkingBit)
        parkedBit = true;
    MovableGameEntity::stopWalking();
}

void Creature::teleportTo(Tile* tile)
{
    if((tile == nullptr) || !getIsOnServerMap() || !getIsOnMap())
        return;

    clearDestinations(EntityAnimation::idle_anim, true, true);

    Ogre::Vector3 dest = tile->getPosition();
    setPosition(dest);

    for(Seat* seat : mSeatsWithVisionNotified)
    {
        if(seat->getPlayer() == nullptr)
            continue;
        if(!seat->getPlayer()->getIsHuman())
            continue;

        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::entityTeleported, seat->getPlayer());
        serverNotification->mPacket << getName() << dest;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }

    if(getHasVisualDebuggingEntities())
        computeVisualDebugEntities();
    mNeedFireRefresh = true;
}

Tile* Creature::getWalkDestinationTile() const
{
    if(mWalkQueue.empty())
        return nullptr;

    const Ogre::Vector2& destination = mWalkQueue.back();
    return getGameMap()->getTile(Helper::round(destination.x), Helper::round(destination.y));
}

//! \brief Reserves an intact dead body for Raise Dead and removes it on the next upkeep.
bool Creature::takeCorpse()
{
    if(!getIsOnServerMap() || !getIsOnMap() || isAlive() || getDefinition()->isWorker() || getDefinition()->isUndead())
        return false;

    // A body in a crypt belongs to its grave: the crypt raises liches from it, never skeletons
    Tile* corpseTile = getPositionTile();
    if(corpseTile != nullptr && corpseTile->getCoveringRoom() != nullptr &&
       corpseTile->getCoveringRoom()->getType() == RoomType::crypt)
        return false;

    // The counter is 0 until death drops and notices have run; consumption is deferred safely.
    if(mDeathCounter == 0 || mDeathCounter == std::numeric_limits<unsigned int>::max() ||
       mDecayTurns >= 0.0 || mIsCarried)
        return false;

    mDeathCounter = std::numeric_limits<unsigned int>::max();
    return true;
}


//! \brief Restores a delivered crypt corpse's life and needs after freeing its grave reservation.
bool Creature::reviveFromCorpse(double hpShare)
{
    if(!getIsOnServerMap() || isAlive() || getDefinition()->isWorker() || getDefinition()->isUndead() || mIsCarried ||
       mDeathCounter == 0 || mDeathCounter == std::numeric_limits<unsigned int>::max())
        return false;
    Tile* tile = getPositionTile();
    Room* room = tile == nullptr ? nullptr : tile->getCoveringRoom();
    if(room == nullptr || room->getType() != RoomType::crypt || room->getSeat() != getSeat())
        return false;
    RoomCrypt* crypt = static_cast<RoomCrypt*>(room);
    if(crypt->getCorpseSpot(*this) == nullptr)
        return false;

    Spell::fireSpellEffect(*tile, "GhostRevive", "");
    crypt->removeCorpse(*this);
    clearActionQueue();
    mDeathCounter = 0;
    mCorpseTurns = 0.0;
    mDecayTurns = -1.0;
    mIsCarried = false;
    mCorpseCarrierName.clear();
    resetKoTurns();
    setHP(mMaxHP * hpShare);
    mHunger = 80.0;
    mWakefulness = ConfigManager::getSingleton().getTiredWakefulness();
    mThirst = 80.0;
    mGhostRevived = true;
    // The creature comes back with the stored mood it had when it died
    clearMoodCounters();
    computeMood();
    computeCreatureOverlayMoodValue();
    clearDestinations(EntityAnimation::idle_anim, true, true);
    setAnimationState(EntityAnimation::idle_anim, true, Ogre::Vector3::ZERO, false);
    mNeedFireRefresh = true;
    return true;
}


void Creature::showOutliner()
{
    RenderManager::getSingleton().rrAddOutliner(this);
}


void Creature::removeOutliner()
{
    RenderManager::getSingleton().rrRemoveOutliner(this);
}


//! \brief Marks the creature under the cursor: the thin seat-colour contour (INGAME-QS-10 K7), shown only while hovered.
void Creature::maxAmbient()
{
    showOutliner();
    RenderManager::getSingleton().rrIncreaseAmbient(this);

}

//! \brief Removes the hover contour again, so the creature carries no seat-colour outline when not under the cursor.
void Creature::normalizeAmbient()
{
    RenderManager::getSingleton().rrNormalizeAmbient(this);
    removeOutliner();

}

namespace
{
//! \brief Computes where the possessed creature can walk from the given position in the given
//! direction (unit vector). Returns false if it cannot move at all in this direction.
bool computePossessedDestination(const Creature& creature, const Ogre::Vector2& position,
    const Ogre::Vector2& direction, Ogre::Vector2& destination)
{
    const Ogre::Real stepLength = 0.25f;
    const Ogre::Real maxLength = 2.0f;
    destination = position;
    for(Ogre::Real length = stepLength; length <= maxLength; length += stepLength)
    {
        Ogre::Vector2 next = position + direction * length;
        Tile* nextTile = creature.getGameMap()->getTile(Helper::round(next.x), Helper::round(next.y));
        if(!creature.canGoThroughTile(nextTile))
            break;

        destination = next;
    }

    return (destination != position);
}
}

void Creature::startPossession(Player& player)
{
    mPossessor = &player;
    mPossessionTurns = 0;
    player.setPossessedCreatureName(getName());

    // The creature stops what it is doing. Its actions are kept and will go on after the possession
    clearDestinations(EntityAnimation::idle_anim, true, true);
    pushAction(Utils::make_unique<CreatureActionPossessed>(*this));

    // The own combat group of the creature follows it (combat system A10); the group manager sees the possession at
    // its next update

    if(!player.getIsHuman())
        return;

    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::possessionStart, &player);
    const std::string& name = getName();
    serverNotification->mPacket << name;
    ODServer::getSingleton().queueServerNotification(serverNotification);

    // The skill bar is filled as soon as the possession view opens
    sendPossessionSkillBar();
}

//! \brief Puts back the saved possession of an AI keeper after loading: the turns were read with the creature, the
//! keeper is bound here because players are only known when the game starts. The group that follows the creature is its
//! combat group, saved with the combat groups (combat system A10).
void Creature::restoreSavedPossession()
{
    if(!getIsOnServerMap() || (mSavedPossessorSeatId < 0))
        return;

    const int32_t seatId = mSavedPossessorSeatId;
    mSavedPossessorSeatId = -1;
    Seat* seat = getGameMap()->getSeatById(seatId);
    Player* player = (seat == nullptr) ? nullptr : seat->getPlayer();
    if((player == nullptr) || player->getIsHuman() || player->isPossessing() || (seat != getSeat()) ||
       !isAlive() || isKo() || !getIsOnMap() || isInPrison() || isPossessed())
    {
        OD_LOG_WRN("The saved possession of " + getName() + " by seat " + Helper::toString(seatId)
            + " cannot go on and is dropped");
        mPossessionTurns = 0;
        return;
    }

    mPossessor = player;
    player->setPossessedCreatureName(getName());
    clearDestinations(EntityAnimation::idle_anim, true, true);
    pushAction(Utils::make_unique<CreatureActionPossessed>(*this));
    // The aura is no saved effect: it is started again and lasts until the possession ends
    addParticleEffect(POSSESSION_AURA_SCRIPT, -1);
    mNeedFireRefresh = true;

    OD_LOG_INF("Restored the possession of " + getName() + " by seat " + Helper::toString(seatId) + " after "
        + Helper::toString(mPossessionTurns) + " turns");
}

bool Creature::handleChampionUpkeep()
{
    ++mChampionTurns;

    // The cast price covers the first seconds (price divided by the drain per second). After that
    // the owner pays each turn the share of the drain per second and the champion leaves when the
    // mana cannot pay one second of it
    double price = ConfigManager::getSingleton().getSpellConfigDouble("SummonChampionPrice");
    double drainPerSecond = ConfigManager::getSingleton().getSpellConfigDouble("SummonChampionDrainPerSecond");
    if(drainPerSecond <= 0.0)
        return false;

    double freeSeconds = price / drainPerSecond;
    if(static_cast<double>(mChampionTurns) <= (freeSeconds * ODApplication::turnsPerSecond))
        return false;

    double drainPerTurn = drainPerSecond / ODApplication::turnsPerSecond;
    if((getSeat()->getMana() < drainPerSecond) || !getSeat()->takeMana(drainPerTurn))
    {
        dismissChampion();
        return true;
    }

    return false;
}

//! \brief A boss whose seat has a boss room in the level script is bound to it.
bool Creature::getBoundBossRoom(BossRules::Room& room) const
{
    if((mDefinition == nullptr) || !mDefinition->isBoss() || !getIsOnServerMap() || (getSeat() == nullptr))
        return false;

    const LevelScriptRegion* bossRoom = getGameMap()->getLevelScript().getBossRoom(getSeat()->getId());
    if(bossRoom == nullptr)
        return false;

    room = BossRules::Room(bossRoom->mX1, bossRoom->mY1, bossRoom->mX2, bossRoom->mY2);
    return true;
}

//! \brief A boss bound to a boss room of the variant shared: the living heart of its seat that stands in that room.
RoomDungeonTemple* Creature::getSharedBossHeart() const
{
    BossRules::Room room;
    if(!getBoundBossRoom(room) || !getGameMap()->getLevelScript().isBossRoomShared(getSeat()->getId()))
        return nullptr;

    for(Room* heart : getGameMap()->getRoomsByTypeAndSeat(RoomType::dungeonTemple, getSeat()))
    {
        RoomDungeonTemple* temple = static_cast<RoomDungeonTemple*>(heart);
        if(temple->isSharedWithBoss() && (temple->getHP(nullptr) > 0.0))
            return temple;
    }
    return nullptr;
}

//! \brief A bound boss whose tile lies in its boss room.
bool Creature::isHeldInBossRoom() const
{
    BossRules::Room room;
    if(!getBoundBossRoom(room))
        return false;

    const Tile* myTile = getPositionTile();
    return (myTile != nullptr) && BossRules::containsTile(room, myTile->getX(), myTile->getY());
}

//! \brief Silences the creature up to the next turn, so a monologue that runs on silences it again in time.
void Creature::silenceForTurn()
{
    if(!getIsOnServerMap())
        return;

    mSilencedUntilTurn = getGameMap()->getTurnNumber() + 1;
}

//! \brief Silenced up to the turn the last monologue set.
bool Creature::isSilenced() const
{
    return getIsOnServerMap() && (mSilencedUntilTurn >= 0) && (getGameMap()->getTurnNumber() <= mSilencedUntilTurn);
}

//! \brief The middle of the damage range of the first melee line, as a blow against a creature counts it, with the
//! strength modifier of the creature.
double Creature::getStrikeDamage() const
{
    for(const CreatureSkillData& skillData : mSkillData)
    {
        const CreatureSkillMeleeFight* melee = dynamic_cast<const CreatureSkillMeleeFight*>(skillData.mSkill);
        if(melee == nullptr)
            continue;

        double minSum = 0.0;
        double maxSum = 0.0;
        melee->getCreatureDamageRange(*this, minSum, maxSum);
        return 0.5 * (minSum + maxSum) * getModifierStrength();
    }
    return 0.0;
}

//! \brief A boss in its boss room waits there (its fights come through its behaviours); a boss outside walks to the
//! central tile of the room.
bool Creature::handleBossIdle()
{
    BossRules::Room room;
    if(!getBoundBossRoom(room) || isHeldInBossRoom())
        return false;

    int32_t x = 0;
    int32_t y = 0;
    BossRules::centralTile(room, x, y);
    Tile* centre = getGameMap()->getTile(x, y);
    if(centre == nullptr)
        return false;

    return setDestination(centre);
}

bool Creature::handleChampionIdle()
{
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return false;

    // Enemy creatures first, the nearest reachable one. The dungeon hearts of the enemies come after
    std::vector<std::pair<int, Tile*>> targets;
    for(Creature* creature : getGameMap()->getCreatures())
    {
        if(creature->getSeat()->isAlliedSeat(getSeat()) || !creature->isAlive() || !creature->getIsOnMap() ||
           creature->isInPrison())
        {
            continue;
        }

        Tile* tile = creature->getPositionTile();
        if(tile == nullptr)
            continue;

        int distX = tile->getX() - myTile->getX();
        int distY = tile->getY() - myTile->getY();
        targets.push_back(std::make_pair(distX * distX + distY * distY, tile));
    }
    std::sort(targets.begin(), targets.end());

    std::vector<std::pair<int, Tile*>> heartTargets;
    for(Room* heart : getGameMap()->getRoomsByType(RoomType::dungeonTemple))
    {
        if(heart->getSeat()->isAlliedSeat(getSeat()))
            continue;

        std::vector<Tile*> heartTiles = heart->getCoveredTiles();
        if(heartTiles.empty())
            continue;

        int distX = heartTiles.front()->getX() - myTile->getX();
        int distY = heartTiles.front()->getY() - myTile->getY();
        heartTargets.push_back(std::make_pair(distX * distX + distY * distY, heartTiles.front()));
    }
    std::sort(heartTargets.begin(), heartTargets.end());
    targets.insert(targets.end(), heartTargets.begin(), heartTargets.end());

    // The path check is costly, so only the closest few targets are tried
    uint32_t nbTries = 0;
    for(const std::pair<int, Tile*>& target : targets)
    {
        if(nbTries >= MAX_PATH_CHECK_TARGET_TRIES)
            break;
        ++nbTries;

        if(!getGameMap()->pathExists(this, myTile, target.second))
            continue;

        if(setDestination(target.second))
            return true;
    }

    return false;
}

//! \brief Sends the summoned champion away (with the sound Spells/ChampionLeave) and tells its keeper.
void Creature::dismissChampion()
{
    if(!getIsOnServerMap())
        return;

    OD_LOG_INF("The champion " + getName() + " leaves");
    if((getSeat()->getPlayer() != nullptr) && getSeat()->getPlayer()->getIsHuman() &&
       !getSeat()->getPlayer()->getHasLost())
    {
        ServerNotification* serverNotification = new ServerNotification(
            ServerNotificationType::chatServer, getSeat()->getPlayer());
        const std::string msg = Translation::makeReference("msg.champion.leaves");
        serverNotification->mPacket << msg << EventShortNoticeType::aboutCreatures;
        ODServer::getSingleton().queueServerNotification(serverNotification);
    }

    clearDestinations(EntityAnimation::idle_anim, true, true);
    // The Shadow Lord leaves with a sound of its own
    SoundEvents::fireAtCreature(*this, "Spells/ChampionLeave");
    removeFromGameMap();
    deleteYourself();
}

//! Tolerance that keeps an exact capacity such as 129 from being rounded down to 128 by floating point error.
static const double GOLD_CAPACITY_ROUNDING_EPSILON = 1e-9;

//! \brief Returns the gold the creature can carry before it has to haul it to a treasury. Every reader of the
//! capacity uses this function so that the capacity can depend on more than the definition. A creature with
//! MaxGoldCarryable above 0 carries MaxGoldCarryable x (1 + GoldCarryPerStrength x (Strength - start Strength))
//! x (1 + carry% / 100), rounded down.
int32_t Creature::getGoldCapacity() const
{
    const int32_t baseCapacity = mDefinition->getMaxGoldCarryable();
    if(baseCapacity <= 0)
        return baseCapacity;

    const double strengthGain = std::max(0.0, getStrength() - mDefinition->getStrength());
    const double strengthFactor = 1.0 + ConfigManager::getSingleton().getGoldCarryPerStrength() * strengthGain;
    const double carryFactor = 1.0 + getSkillPassive("carry%") / 100.0;
    const double capacity = static_cast<double>(baseCapacity) * strengthFactor * carryFactor;
    return static_cast<int32_t>(std::floor(capacity + GOLD_CAPACITY_ROUNDING_EPSILON));
}

//! \brief Applies signed gold proceeds or payments and retains the fractional balance.
//! \param gold Positive proceeds or a negative payment.
//! \return The whole part that was added to the carried gold.
int32_t Creature::addGoldCarriedFraction(double gold)
{
    mGoldRemainder += gold;
    double wholePart = std::floor(mGoldRemainder);
    mGoldRemainder -= wholePart;
    int32_t added = static_cast<int32_t>(wholePart);
    addGoldCarried(added);
    return added;
}

//! \brief Drops the carried gold above the capacity as a gold pile on the tile of the creature. Only creatures that
//! can carry gold (capacity above 0) are affected; thieves, wages and casino gold of other creatures stay untouched.
void Creature::dropExcessGold()
{
    int32_t capacity = getGoldCapacity();
    if((capacity <= 0) || (mGoldCarried <= capacity))
        return;

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return;

    TreasuryObject* obj = new TreasuryObject(getGameMap(), mGoldCarried - capacity);
    mGoldCarried = capacity;
    clampGoldStolen();
    Ogre::Vector3 spawnPosition(static_cast<Ogre::Real>(myTile->getX()),
                                static_cast<Ogre::Real>(myTile->getY()), 0.0f);
    obj->addToGameMap();
    obj->createMesh();
    obj->setPosition(spawnPosition);
}

void Creature::endPossession()
{
    if(mPossessor == nullptr)
        return;

    Player* player = mPossessor;
    mPossessor = nullptr;
    player->setPossessedCreatureName(std::string());
    // Whether the creature fell (dead, knocked out or gone), so the client does not have to guess it
    const bool lost = !isAlive() || isKo() || !getIsOnMap();
    endParticleEffectsByScript(POSSESSION_AURA_SCRIPT);
    // The aura is permanent on the clients and a refresh never removes an effect that is missing from it. The turn
    // deletes the ended effect before the refresh of the turn is built, so the clients are told now, while the effect
    // is still there with no turns left
    mNeedFireRefresh = true;
    fireCreatureRefreshIfNeeded();

    // The own combat group does not follow anymore and goes back to its normal behaviour at the next update of the
    // group manager (combat system A10)

    for(std::vector<std::unique_ptr<CreatureAction>>::iterator it = mActions.begin(); it != mActions.end();)
    {
        if((*it)->getType() == CreatureActionType::possessed)
            it = mActions.erase(it);
        else
            ++it;
    }

    if(isAlive() && getIsOnMap())
        clearDestinations(EntityAnimation::idle_anim, true, true);

    if(!player->getIsHuman())
        return;

    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::possessionEnd, player);
    serverNotification->mPacket << lost;
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

//! \brief Puts a member of a gathered combat group into the retreat of its group or into its place in the formation
//! (see the header). An alarm runner runs to its guard room first (combat system G7a). The checks run in this order: a
//! flight of its own ends (G10), then the retreat (only a flight from fear, the heart defence and the infirmary keep
//! their priority), then the formation (a fight and a need that is being served come first). A member of a keeper's
//! group that has not gathered does its work, and the keeper controls a possessed creature.
void Creature::handleCombatGroup()
{
    if(!getIsOnServerMap())
        return;

    CombatGroupManager& groups = getGameMap()->getCombatGroups();
    // G7a: the creature that met enemies runs to the guard room without fighting and raises the alarm there
    if(groups.isAlarmRunner(getName()))
    {
        if(isActionInList(CreatureActionType::groupRetreat))
            return;

        stopWalking();
        clearActionQueue();
        pushAction(Utils::make_unique<CreatureActionGroupRetreat>(*this));
        return;
    }

    if(!groups.isInGatheredGroup(getName()) || isPossessed())
        return;

    // G10: a member does not flee on its own; a flight it started before it joined the group ends here. A flight from
    // fear (a trap or a ghost) is not its own decision and goes on
    bool ownFlight = false;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
    {
        if((action->getType() == CreatureActionType::flee) &&
           !static_cast<const CreatureActionFlee*>(action.get())->isFearFlight())
            ownFlight = true;
    }
    if(ownFlight)
    {
        stopWalking();
        clearActionQueue();
    }

    // A creature fleeing from fear, a runner of the heart defence and a patient stay with what they do
    const bool tooWeakToRise = isActionInList(CreatureActionType::sleep) && (getHP() * 100.0 < getMaxHp() *
        ConfigManager::getSingleton().getRoomConfigDouble("DormitoryWoundedCarryHpPercent"));
    if(isActionInList(CreatureActionType::flee) || isActionInList(CreatureActionType::goDefendHeart) ||
       isActionInList(CreatureActionType::infirmaryRest) || isActionInList(CreatureActionType::searchInfirmary) ||
       tooWeakToRise)
        return;

    // The leader ordered the retreat: the member stops fighting and walks to the gathering tile
    if(groups.isRetreating(*this))
    {
        if(isActionInList(CreatureActionType::groupRetreat))
            return;

        stopWalking();
        clearActionQueue();
        pushAction(Utils::make_unique<CreatureActionGroupRetreat>(*this));
        return;
    }

    if(!groups.shouldKeepFormation(*this) || isActionInList(CreatureActionType::groupFollow))
        return;

    // A fight goes on, and a need that is being served is served first
    if(isActionInList(CreatureActionType::fight) || isActionInList(CreatureActionType::searchFood) ||
       isActionInList(CreatureActionType::eatChicken) || isActionInList(CreatureActionType::searchDrink) ||
       isActionInList(CreatureActionType::searchToilet) || isActionInList(CreatureActionType::useToilet))
        return;

    stopWalking();
    clearActionQueue();
    pushAction(Utils::make_unique<CreatureActionGroupFollow>(*this));
}

//! \brief A fleeing raid leader, and a member that follows him, drops a fight, a flight or its place in a group, so
//! that its raid order (see RaidManager::doCreatureOrder) lets it run to the gate.
void Creature::handleRaidEscape()
{
    if(!getIsOnServerMap())
        return;

    if(!getGameMap()->getRaid().isEscaping(getName()))
        return;

    if(!isActionInList(CreatureActionType::fight) && !isActionInList(CreatureActionType::flee) &&
       !isActionInList(CreatureActionType::groupFollow) && !isActionInList(CreatureActionType::groupRetreat))
        return;

    stopWalking();
    clearActionQueue();
}

void Creature::possessedMove(const Ogre::Vector2& direction)
{
    if(!isPossessed() || !getIsOnMap() || isFrozen())
        return;

    Ogre::Vector2 position(mPosition.x, mPosition.y);
    Ogre::Vector2 destination = position;
    bool canMove = false;
    if(direction.squaredLength() > POSSESSION_MIN_DIRECTION_SQUARED_LENGTH)
    {
        Ogre::Vector2 dir = direction;
        dir.normalise();
        // If the creature is blocked, it tries to slide along the obstacle
        canMove = computePossessedDestination(*this, position, dir, destination);
        if(!canMove)
            canMove = computePossessedDestination(*this, position, Ogre::Vector2(dir.x, 0.0f), destination);
        if(!canMove)
            canMove = computePossessedDestination(*this, position, Ogre::Vector2(0.0f, dir.y), destination);
    }

    if(!canMove)
    {
        if(isMoving())
            clearDestinations(EntityAnimation::idle_anim, true, true);

        return;
    }

    std::vector<Ogre::Vector2> path;
    path.push_back(destination);
    setWalkPath(EntityAnimation::walk_anim, EntityAnimation::idle_anim, true, true, path, true);
}

namespace
{
//! \brief The attacks used with the left mouse button while possessing (melee and ranged).
//! The other skills of the creature are used with the number keys.
bool isPossessedBasicAttack(const CreatureSkill& skill)
{
    return (skill.getSkillName() == "Melee") || (skill.getSkillName() == "MissileLaunch");
}

//! \brief Tells whether a possessed creature can use the skill now: no cooldown (including a fraction of a
//! turn) and no warmup left, the skill is usable by the creature and the creature has the mana for it.
//! \param creature The possessed creature that wants to use the skill.
//! \param skillData The state of the skill (cooldown and warmup turns left).
bool isPossessedSkillReady(const Creature& creature, const CreatureSkillData& skillData)
{
    if(creature.isSilenced() && !BossRules::silencedMayUse(skillData.mSkill->getSkillName(),
        skillData.mSkill->isTreeSkill(), creature.getSkillManaCost(*skillData.mSkill)))
        return false;

    return (skillData.mCooldown <= 0.0) && (skillData.mWarmup <= 0.0) &&
        skillData.mSkill->canBeUsedBy(&creature) && creature.hasManaFor(*skillData.mSkill);
}
}

//! \brief Finds the enemy in front of a possessed creature for the skill; a creature hidden by the Invisibility spell is
//! no target.
bool Creature::possessedFindTarget(const Ogre::Vector2& aim, const CreatureSkillData& skillData,
    GameEntity*& entityAttack, Tile*& tileAttack)
{
    entityAttack = nullptr;
    tileAttack = nullptr;
    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return false;

    if(aim.squaredLength() < POSSESSION_MIN_AIM_SQUARED_LENGTH)
        return false;

    Ogre::Vector2 aimDir = aim;
    aimDir.normalise();

    // The target has to be in front of the creature (45 degrees to each side)
    const Ogre::Real minCos = 0.7f;
    bool bestIsCreature = false;
    Ogre::Real bestDist = 0.0f;
    for(GameEntity* entity : mVisibleEnemyObjects)
    {
        bool isCreature = (entity->getObjectType() == GameEntityType::creature);
        if(isCreature)
        {
            Creature* enemy = static_cast<Creature*>(entity);
            if(!enemy->isAlive())
                continue;

            // A creature hidden by the Invisibility spell cannot be targeted by its enemies
            if(enemy->isSpellInvisible())
                continue;

            // Workers attack workers only
            if(getDefinition()->isWorker() && !enemy->getDefinition()->isWorker())
                continue;
        }
        else if(getDefinition()->isWorker())
            continue;

        if(entity->getHP(nullptr) <= 0)
            continue;

        double skillRange = skillData.mSkill->getRangeMax(this, entity);
        if(skillRange <= 0.0)
            continue;

        for(Tile* tile : entity->getCoveredTiles())
        {
            if(!entity->isAttackable(tile, getSeat()))
                continue;

            // Same range check as in a normal fight
            int squaredDist = Pathfinding::squaredDistanceTile(*tile, *myTile);
            if(static_cast<double>(squaredDist) > (skillRange * skillRange))
                continue;

            Ogre::Vector2 toTile(tile->getX() - mPosition.x, tile->getY() - mPosition.y);
            Ogre::Real dist = toTile.length();
            if(dist > POSSESSION_AIM_MIN_DISTANCE)
            {
                toTile /= dist;
                if(toTile.dotProduct(aimDir) < minCos)
                    continue;
            }

            // Creatures are attacked before the other objects, then the closest one
            if((entityAttack != nullptr) && ((bestIsCreature && !isCreature) ||
               ((bestIsCreature == isCreature) && (dist >= bestDist))))
                continue;

            entityAttack = entity;
            tileAttack = tile;
            bestIsCreature = isCreature;
            bestDist = dist;
        }
    }

    return (entityAttack != nullptr);
}

//! \brief The left mouse button of a possessed creature: the attack on the enemy in front of it as in a normal fight,
//! or, for a worker with no enemy it can attack in front of it, one work step (dig or claim).
void Creature::possessedAttack(const Ogre::Vector2& aim)
{
    if(!isPossessed() || !getIsOnMap() || !isAlive() || isKo() || isFrozen())
        return;

    // The melee attack is preferred. The ranged attack is used if no enemy is within melee range
    CreatureSkillData* bestSkill = nullptr;
    GameEntity* bestEntity = nullptr;
    Tile* bestTile = nullptr;
    double bestRange = 0.0;
    // Whether an enemy the creature can attack stands in front of it, even if no attack is ready yet
    bool enemyInFront = false;
    for(CreatureSkillData& skillData : mSkillData)
    {
        if(!isPossessedBasicAttack(*skillData.mSkill))
            continue;

        if(!skillData.mSkill->canBeUsedBy(this))
            continue;

        GameEntity* entity = nullptr;
        Tile* tile = nullptr;
        if(!possessedFindTarget(aim, skillData, entity, tile))
            continue;

        enemyInFront = true;
        if(!isPossessedSkillReady(*this, skillData))
            continue;

        double range = skillData.mSkill->getRangeMax(this, entity);
        if((bestSkill != nullptr) && (range >= bestRange))
            continue;

        bestSkill = &skillData;
        bestEntity = entity;
        bestTile = tile;
        bestRange = range;
    }

    if(bestSkill != nullptr)
    {
        useAttack(*bestSkill, *bestEntity, *bestTile, false, true);
        return;
    }

    // With an enemy in front of it the creature waits for its attack; without one a worker works
    if(enemyInFront)
        return;

    possessedWork(aim);
}

namespace
{
//! \brief Smallest cosine between the view direction of a possessed worker and the direction of a neighbour tile
//! for that tile to count as the tile in front of the worker (45 degrees to each side).
const Ogre::Real POSSESSION_WORK_FRONT_MIN_COS = 0.7f;

//! \brief Returns the neighbour tile of the given tile that lies the most in the given view direction (unit
//! vector), nullptr if none lies within 45 degrees of it.
//! \param myTile The tile the possessed worker stands on.
//! \param aimDir The normalised view direction of the worker on the ground plane.
Tile* getPossessedTileInFront(Tile& myTile, const Ogre::Vector2& aimDir)
{
    Tile* tileFront = nullptr;
    Ogre::Real bestCos = POSSESSION_WORK_FRONT_MIN_COS;
    for(Tile* tile : myTile.getAllNeighbors())
    {
        Ogre::Vector2 direction(static_cast<Ogre::Real>(tile->getX() - myTile.getX()),
            static_cast<Ogre::Real>(tile->getY() - myTile.getY()));
        if(direction.squaredLength() <= 0.0f)
            continue;

        direction.normalise();
        Ogre::Real cosAngle = direction.dotProduct(aimDir);
        if(cosAngle < bestCos)
            continue;

        bestCos = cosAngle;
        tileFront = tile;
    }
    return tileFront;
}
}

//! \brief One work step of a possessed worker in the order of the possession rules: dig the tile in front if it can
//! be dug (marked or not), else claim the wall in front when standing on own claimed ground, else claim the floor.
bool Creature::possessedWork(const Ogre::Vector2& aim)
{
    if(!mDefinition->isWorker())
        return false;

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return false;

    // One work step per turn, as a worker of the keeper does
    const int64_t turn = getGameMap()->getTurnNumber();
    if(turn == mPossessionWorkTurn)
        return false;

    Tile* tileFront = nullptr;
    if(aim.squaredLength() >= POSSESSION_MIN_AIM_SQUARED_LENGTH)
    {
        Ogre::Vector2 aimDir = aim;
        aimDir.normalise();
        tileFront = getPossessedTileInFront(*myTile, aimDir);
    }

    if((tileFront != nullptr) && tileFront->isFullTile())
    {
        Ogre::Vector3 walkDirection(static_cast<Ogre::Real>(tileFront->getX()) - mPosition.x,
            static_cast<Ogre::Real>(tileFront->getY()) - mPosition.y, 0.0f);
        walkDirection.normalise();

        // The worker digs what it faces, without the tile having to be marked
        if((getDigRate() > 0.0) && tileFront->isDiggable(getSeat()))
        {
            setAnimationState(EntityAnimation::dig_anim, false, walkDirection);
            if(possessedDigStep(*tileFront) <= 0.0)
                return false;

            mPossessionWorkTurn = turn;
            // The worker carries no more than its normal capacity: gold above it falls to the floor
            dropExcessGold();
            if(tileFront->getFullness() > 0.0)
                recordWorkerStepRecovery();
            return true;
        }

        // The wall in front is claimed when the worker stands on its own claimed ground
        if((getClaimRate() > 0.0) && myTile->isClaimedForSeat(getSeat()) && tileFront->isWallClaimable(getSeat()))
        {
            setAnimationState(EntityAnimation::claim_anim, false, walkDirection);
            tileFront->claimForSeat(getSeat(), getClaimRate());
            receiveExp(CreatureActionClaimGroundTile::getClaimExperience(*this));
            recordWorkerStepRecovery();
            mPossessionWorkTurn = turn;
            return true;
        }
    }

    // Otherwise the floor under the worker is claimed
    if((getClaimRate() > 0.0) && myTile->isGroundClaimable(getSeat()))
    {
        setAnimationState(EntityAnimation::claim_anim, false);
        myTile->claimForSeat(getSeat(), getClaimRate());
        receiveExp(CreatureActionClaimGroundTile::getClaimExperience(*this));
        recordWorkerStepRecovery();
        mPossessionWorkTurn = turn;
        return true;
    }

    return false;
}

//! \brief One dig step of a possessed worker with the rate, critical roll, gold and experience of the dig action.
double Creature::possessedDigStep(Tile& tileDig)
{
    ConfigManager& config = ConfigManager::getSingleton();
    // One critical roll per dig step, as in the dig action
    const bool critical = rollCritical();
    const double criticalFactor = critical ? config.getCritDamageMultiplier() : 1.0;
    const double digFactor = getDigFactor();
    const TileType tileType = tileDig.getType();
    double amountDug = 0.0;
    if(tileType == TileType::gold)
        amountDug = tileDig.digOutGold(digFactor * criticalFactor);
    else
        amountDug = tileDig.digOut(getDigRate() * digFactor * criticalFactor);

    if(amountDug <= 0.0)
        return amountDug;

    const Ogre::Vector3 tilePosition(static_cast<Ogre::Real>(tileDig.getX()),
        static_cast<Ogre::Real>(tileDig.getY()), 0.0f);
    if(tileType == TileType::gold)
    {
        CosmeticEvent stroke(CosmeticEventType::digStroke);
        stroke.mSubject = getName();
        stroke.mValue = static_cast<int32_t>(tileType);
        stroke.mPosition = tilePosition;
        fireCosmeticEvent(stroke, false);
    }

    if(critical)
        fireCriticalOnStructure("dig", tilePosition);

    receiveExp(config.getDigXpFactor() * getDigRate() / config.getWorkXpRateDivisor());

    // The gold of a gold or gem wall goes to the carried gold, the statistics and the level script
    double gold = 0.0;
    if(tileType == TileType::gold)
        gold = amountDug;
    else if(tileType == TileType::gem)
        gold = config.getGemGoldPerDigStep() * digFactor * criticalFactor;

    if(gold > 0.0)
    {
        int32_t wholeGold = addGoldCarriedFraction(gold);
        getSeat()->addGoldMined(wholeGold);
        getGameMap()->getLevelScript().observeGoldMined(getSeat()->getId(), tileDig.getX(), tileDig.getY(), wholeGold);
        if((tileType == TileType::gold) && (tileDig.getFullness() <= 0.0))
            ++getSeat()->getStatistics().mGoldTilesMined;

        receiveExp(config.getGoldDigXpFactor() * getDigRate() / config.getWorkXpRateDivisor());
    }

    if(tileDig.getFullness() <= 0.0)
    {
        CosmeticEvent event(CosmeticEventType::digFinished);
        event.mSubject = getName();
        event.mValue = static_cast<int32_t>(tileType);
        event.mPosition = tilePosition;
        fireCosmeticEvent(event, false);
        receiveExp(config.getTileDugXp());
    }

    fireCreatureSound(CreatureSound::Dig);
    return amountDug;
}

//! \brief Stores the gold a possessed worker carries on an own treasury or heart ring tile with room, then picks up
//! the gold lying on its tile up to its normal capacity.
void Creature::possessedHandleGold()
{
    if(!isPossessed() || !mDefinition->isWorker() || !getIsOnMap() || !isAlive() || isKo())
        return;

    Tile* myTile = getPositionTile();
    if(myTile == nullptr)
        return;

    // Stored as gold lying on such a tile is stored: the room takes what it has room for
    Room* room = myTile->getCoveringRoom();
    if((mGoldCarried > 0.0) && (room != nullptr) && (room->getSeat() == getSeat()))
    {
        double deposited = room->depositGold(mGoldCarried, myTile);
        if(deposited > 0.0)
            addGoldCarried(-deposited);
    }

    // Gold lying on the tile is picked up as long as the worker has room for it
    const double capacity = static_cast<double>(getGoldCapacity());
    if(mGoldCarried >= capacity)
        return;

    // The tile entities are copied: taking gold never removes a pile at once, but keeps the loop safe
    std::vector<GameEntity*> entities = myTile->getEntitiesInTile();
    for(GameEntity* entity : entities)
    {
        if(mGoldCarried >= capacity)
            break;

        if((entity->getObjectType() != GameEntityType::treasuryObject) || !entity->getIsOnMap())
            continue;

        TreasuryObject* pile = static_cast<TreasuryObject*>(entity);
        double taken = pile->stealGold(*this, capacity - mGoldCarried);
        if(taken > 0.0)
            addGoldCarried(taken);
    }
}

std::vector<CreatureSkillData*> Creature::getPossessedSkillSlots()
{
    std::vector<CreatureSkillData*> slots;
    for(CreatureSkillData& skillData : mSkillData)
    {
        if(isPossessedBasicAttack(*skillData.mSkill))
            continue;

        if(!skillData.mSkill->canBeUsedBy(this))
            continue;

        slots.push_back(&skillData);
    }
    return slots;
}

void Creature::sendPossessionSkillBar()
{
    if(!getIsOnServerMap() || (mPossessor == nullptr) || !mPossessor->getIsHuman())
        return;

    std::vector<CreatureSkillData*> slots = getPossessedSkillSlots();
    const uint32_t count = static_cast<uint32_t>(std::min<std::size_t>(slots.size(), PossessionBarRules::MAX_SLOTS));
    ServerNotification* serverNotification = new ServerNotification(
        ServerNotificationType::possessionSkillBar, mPossessor);
    serverNotification->mPacket << count;
    for(uint32_t index = 0; index < count; ++index)
    {
        const CreatureSkillData& skillData = *slots[index];
        // The timers keep negative remainders (see doUpkeep); the bar shows only the time still to run
        const double remaining = std::max(0.0, std::max(skillData.mCooldown, skillData.mWarmup));
        const double duration = std::max(remaining, getAppliedCooldownNbTurns(*skillData.mSkill));
        const bool usable = hasManaFor(*skillData.mSkill);
        const std::string icon = PossessionBarRules::iconImage(skillData.mTreeSkillId,
            skillData.mSkill->getSkillName());
        serverNotification->mPacket << icon << remaining << duration << usable;
    }
    ODServer::getSingleton().queueServerNotification(serverNotification);
}

void Creature::possessedUseSkill(uint32_t slot, const Ogre::Vector2& aim)
{
    if(!isPossessed() || !getIsOnMap() || !isAlive() || isKo() || isFrozen())
        return;

    uint32_t index = 0;
    for(CreatureSkillData& skillData : mSkillData)
    {
        if(isPossessedBasicAttack(*skillData.mSkill))
            continue;

        if(!skillData.mSkill->canBeUsedBy(this))
            continue;

        if(index != slot)
        {
            ++index;
            continue;
        }

        if(!isPossessedSkillReady(*this, skillData))
            return;

        // Skills without range (haste, heal, ...) are used on the creature itself
        if(skillData.mSkill->getRangeMax(this, this) <= 0.0)
        {
            if(!skillData.mSkill->tryUseSupport(*getGameMap(), this))
                return;

            // The mana is paid when the skill starts
            payManaFor(*skillData.mSkill);
            // A support skill of the possessed creature generates aggro like any other
            addSupportActionAggro();

            skillData.mCooldown += skillData.mSkill->getCooldownNbTurns();
            skillData.mWarmup += skillData.mSkill->getWarmupNbTurns();
            // Report a successful self-cast exactly as in normal creature control.
            mAttackRecoveryDuration = std::max(static_cast<double>(skillData.mWarmup), skillData.mCooldown);
            mAttackRecoveryTurns = mAttackRecoveryDuration;
            ++mAttackRecoverySerial;
            mNeedFireRefresh = true;
            return;
        }

        GameEntity* entity = nullptr;
        Tile* tile = nullptr;
        if(!possessedFindTarget(aim, skillData, entity, tile))
            return;

        useAttack(skillData, *entity, *tile, false, true);
        return;
    }
}

void Creature::interruptGhostHunt()
{
    if(!getIsOnServerMap()) return;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
            static_cast<CreatureActionHuntGhost*>(action.get())->interrupt();
}

void Creature::refreshGhostHuntVisuals()
{
    bool backpack=false;std::string target,thrown;uint32_t boxMode=0;double turns=0.0;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
        {
            CreatureActionHuntGhost* hunt=static_cast<CreatureActionHuntGhost*>(action.get());
            backpack=hunt->hasBackpack();target=hunt->getBeamTarget();boxMode=hunt->getBoxVisualState();
            thrown=hunt->getThrowGhostName();turns=hunt->getStepTurns();
            // While the box lies under the ghost the clock is the share of the ghost already pulled in (1 once shut).
            if(boxMode==3)
            {
                const double capture=hunt->getCaptureTurns();
                turns=capture>0.0?std::min(1.0,turns/capture):1.0;
            }
            // In the delivery device beside the hunter the clock is the share of the ghost already transferred (decisions 845, 865)
            else if(boxMode==5)
            {
                const double transfer=hunt->getTransferTurns();
                turns=transfer>0.0?std::min(1.0,turns/transfer):1.0;
            }
            // While he lifts the box from the floor the clock is the share of the pick-up already done (decision 936):
            // a loaded game or a keeper who looks on late starts the lift there
            else if(boxMode==7)
            {
                const double pickUp=CreatureActionHuntGhost::getPickUpTurns();
                turns=pickUp>0.0?std::min(1.0,turns/pickUp):1.0;
            }
            break;
        }
    // The throw (1) and the snap (4) send their own step clock, the beam (3) the pulled-in share, the transfer (5) the
    // transferred share, the pick-up (7) the share of the lift.
    if(backpack!=mGhostBackpack || target!=mGhostBeamTarget || boxMode!=mGhostBoxMode || thrown!=mGhostThrowTarget ||
       ((boxMode==1 || boxMode==3 || boxMode==4 || boxMode==5 || boxMode==7) && turns!=mGhostThrowTurns))
    {
        mGhostBackpack=backpack;mGhostBeamTarget=target;mGhostBoxMode=boxMode;
        mGhostThrowTarget=thrown;mGhostThrowTurns=turns;mNeedFireRefresh=true;
    }
}

void Creature::upkeepGhostHunt()
{
    if(!getIsOnServerMap()) return;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
        {
            CreatureActionHuntGhost* hunt=static_cast<CreatureActionHuntGhost*>(action.get());
            hunt->upkeep();
        }
}

void Creature::restoreGhostHunt()
{
    if(!getIsOnServerMap() || !mGhostHuntLoaded) return;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
            static_cast<CreatureActionHuntGhost*>(action.get())->restore();
    mGhostHuntLoaded=false;
}

//! \brief Returns the hand bone that carries the ghost box: the free weapon hand first, then common hand bone names.
static std::string ghostBoxHandBone(const Ogre::Skeleton* skeleton, bool leftFree)
{
    if(skeleton==nullptr) return std::string();
    const char* names[]={leftFree?"Weapon_L":"Weapon_R",leftFree?"Weapon_R":"Weapon_L","LeftHand","RightHand","Hand_L","Hand_R",
        "hand.L","hand.R","Hand.L","Hand.R","L_Hand","R_Hand","hand_l","hand_r"};
    for(const char* name : names)
        if(skeleton->hasBone(name)) return name;
    return std::string();
}

//! \brief Returns the hand bone that holds the capture cannon while the hunter beams (owner decision 791): the right weapon
//! hand first, then the common right and left hand bone names; empty for a creature without hand bones.
static std::string ghostCannonHandBone(const Ogre::Skeleton* skeleton)
{
    if(skeleton==nullptr) return std::string();
    const char* names[]={"Weapon_R","RightHand","Hand_R","hand.R","Hand.R","R_Hand","hand_r",
        "Weapon_L","LeftHand","Hand_L","hand.L","Hand.L","L_Hand","hand_l"};
    for(const char* name : names)
        if(skeleton->hasBone(name)) return name;
    return std::string();
}

//! \brief Returns the world position of the emitter tip of the capture cannon, the top centre of its authored bounds:
//! the beam and its sparks start there for every hunter (GHOSTS-PLAN D20 and section 5 GhostBeam, owner decision 791).
static Ogre::Vector3 ghostCannonTip(const Ogre::Entity& cannon)
{
    const Ogre::AxisAlignedBox& bounds=cannon.getMesh()->getBounds();
    const Ogre::Vector3 tip(bounds.getCenter().x,bounds.getCenter().y,bounds.getMaximum().z);
    return cannon._getParentNodeFullTransform()*tip;
}

//! \brief Returns the point on the ghost's own body the capture beam hits (owner decision 865): its chest below the head,
//! GhostBeamAimShare of the height of the ghost's current world bounds above their bottom. The bounds follow the ghost
//! while the beam shrinks it and the open trap pulls it down, so the beam always ends on the ghost, never on the trap.
static Ogre::Vector3 ghostBeamAimPoint(Ogre::SceneManager* scene, const GameEntity& ghost)
{
    const std::string name=ghost.getOgreNamePrefix()+ghost.getName();
    if(scene->hasEntity(name))
    {
        const Ogre::AxisAlignedBox bounds=scene->getEntity(name)->getWorldBoundingBox(true);
        if(bounds.isFinite())
        {
            const Ogre::Real share=static_cast<Ogre::Real>(ConfigManager::getSingleton().getRoomConfigDouble("GhostBeamAimShare"));
            return Ogre::Vector3(bounds.getCenter().x,bounds.getCenter().y,bounds.getMinimum().z+share*bounds.getSize().z);
        }
    }
    // A ghost without a drawn body yet: its own position, the trap lies below it on the floor
    return ghost.getPosition();
}

//! \brief Keeps the cannon on a visible ghost, stopping once its whole body has entered the floor trap (decision 1078).
static bool ghostAboveTrap(Ogre::SceneManager* scene, const GameEntity& ghost)
{
    if(static_cast<const GhostEntity&>(ghost).getState()!=GhostState::beamed) return false;
    const std::string name=ghost.getOgreNamePrefix()+ghost.getName();
    if(!scene->hasEntity(name)) return true;
    const Ogre::AxisAlignedBox bounds=scene->getEntity(name)->getWorldBoundingBox(true);
    return !bounds.isFinite() || bounds.getMaximum().z>ghost.getPosition().z;
}

//! \brief Returns the unit direction of `direction` with its pitch held between `down` radians below and `up` radians
//! above the horizontal (decision 998). A direction straight up or down keeps the flat heading of `heading`.
static Ogre::Vector3 limitGhostCannonPitch(const Ogre::Vector3& direction, const Ogre::Vector3& heading, Ogre::Real down,
    Ogre::Real up)
{
    const Ogre::Real level=Ogre::Vector3(direction.x,direction.y,0.0f).length();
    Ogre::Vector3 flat(direction.x,direction.y,0.0f);
    if(flat.squaredLength()<1.0e-8f) flat=Ogre::Vector3(heading.x,heading.y,0.0f);
    if(flat.squaredLength()<1.0e-8f) flat=Ogre::Vector3::NEGATIVE_UNIT_Y;
    flat.normalise();
    const Ogre::Real pitch=std::max(-down,std::min(up,static_cast<Ogre::Real>(std::atan2(direction.z,level))));
    return flat*std::cos(pitch)+Ogre::Vector3::UNIT_Z*std::sin(pitch);
}

//! \brief Turns the capture cannon in the hunter's hand towards the aim point (owner decisions 894 and 998). Whatever
//! pose the Beam clip holds the hand in, the barrel (authored along +z, grip at the origin) points from the grip towards
//! the ghost for the whole beam step, but naturally: its pitch stays between GhostCannonMaxDownDegrees below and
//! GhostCannonMaxUpDegrees above the horizontal, so it never points into the floor while the open trap pulls the ghost
//! down, and it follows the ghost smoothly from the direction it showed the frame before (`shown`, zero at the start of
//! the beam) with the time constant GhostCannonAimSeconds, so it never snaps. The mount is the tag point on the hand
//! bone, or the fallback hand node.
//! Middle of the wand's pistol grip as shares of the mesh bounds of models/GhostCaptureGun.mesh (measured once on the
//! export: the round grip bar below the barrel, -0.07 to -0.08 to the side (-y) of -0.086 to 0.086 and 0.13 to 0.22 of
//! 0.425 along the barrel axis, parallel to it), and the end of the wand's rear stock where the cable bundle enters it
//! (0.72 to the side at its rear end). Owner review of 2026-11-28: the fist is closed round the grip.
static const Ogre::Vector3 GHOST_CANNON_GRIP(0.5f,0.065f,0.41f);
static const Ogre::Real GHOST_CANNON_STOCK=0.72f;

//! \brief Returns the middle of the wand's pistol grip in the wand mesh's own space (GHOST_CANNON_GRIP).
static Ogre::Vector3 ghostCannonGrip(const Ogre::Entity& cannon)
{
    const Ogre::AxisAlignedBox& bounds=cannon.getMesh()->getBounds();
    return bounds.getMinimum()+bounds.getSize()*GHOST_CANNON_GRIP;
}

static void aimGhostCannon(Ogre::Entity& body, Ogre::Entity& cannon, Ogre::TagPoint* grip, Ogre::SceneNode* handNode,
    const std::string& bone, const Ogre::Vector3& aim, Ogre::Vector3& shown, double seconds)
{
    const Ogre::Vector3 origin=cannon._getParentNodeFullTransform()*Ogre::Vector3::ZERO;
    const Ogre::Vector3 direction=aim-origin;
    if(direction.squaredLength()<1.0e-8f) return;
    const ConfigManager& config=ConfigManager::getSingleton();
    const Ogre::Real down=Ogre::Degree(static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostCannonMaxDownDegrees"))).valueRadians();
    const Ogre::Real up=Ogre::Degree(static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostCannonMaxUpDegrees"))).valueRadians();
    // The hunter's own heading (creatures face -y of their node) for a ghost straight above or below the grip
    const Ogre::Vector3 heading=body.getParentNode()!=nullptr?
        body.getParentNode()->_getDerivedOrientation()*Ogre::Vector3::NEGATIVE_UNIT_Y:Ogre::Vector3::NEGATIVE_UNIT_Y;
    const Ogre::Vector3 target=limitGhostCannonPitch(direction,heading,down,up);
    if(shown.squaredLength()<1.0e-8f) shown=target;
    else
    {
        // Turned like a held cannon: about the vertical (the shorter way round) and tilted, each eased by the same share
        // of what is left, so the pitch never leaves the natural range on the way
        const double time=config.getRoomConfigDouble("GhostCannonAimSeconds");
        const Ogre::Real follow=time>0.0?static_cast<Ogre::Real>(1.0-std::exp(-std::max(0.0,seconds)/time)):1.0f;
        const Ogre::Vector3 from=limitGhostCannonPitch(shown,heading,down,up);
        Ogre::Real yaw=std::atan2(from.y,from.x);
        Ogre::Real pitch=std::asin(std::max(-1.0f,std::min(1.0f,from.z)));
        Ogre::Real turn=std::atan2(target.y,target.x)-yaw;
        while(turn>Ogre::Math::PI) turn-=Ogre::Math::TWO_PI;
        while(turn<-Ogre::Math::PI) turn+=Ogre::Math::TWO_PI;
        yaw+=follow*turn;
        pitch+=follow*(std::asin(std::max(-1.0f,std::min(1.0f,target.z)))-pitch);
        shown=Ogre::Vector3(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
    }
    Ogre::Quaternion wanted=Ogre::Vector3::UNIT_Z.getRotationTo(shown);
    if(grip!=nullptr && !bone.empty() && body.hasSkeleton() && body.getParentNode()!=nullptr && body.getSkeleton()->hasBone(bone))
    {
        const Ogre::Quaternion parent=body.getParentNode()->_getDerivedOrientation()*body.getSkeleton()->getBone(bone)->_getDerivedOrientation();
        // Turned about the barrel so that the barrel lies above the grip bar in the fist (the wand's +y up), never
        // through the back of the hand
        const Ogre::Vector3 above=Ogre::Vector3::UNIT_Z-shown*shown.z;
        const Ogre::Vector3 barrelSide=wanted*Ogre::Vector3::UNIT_Y;
        if(above.squaredLength()>1.0e-6f)
        {
            const Ogre::Vector3 target=above.normalisedCopy();
            const Ogre::Real angle=std::atan2(barrelSide.crossProduct(target).dotProduct(shown),barrelSide.dotProduct(target));
            wanted=Ogre::Quaternion(Ogre::Radian(angle),shown)*wanted;
        }
        grip->setOrientation(parent.Inverse()*wanted);
        // The wand turns about its pistol grip, which stays in the fist
        grip->setPosition(-(grip->getOrientation()*(ghostCannonGrip(cannon)*grip->getScale())));
    }
    else if(handNode!=nullptr && handNode->getParentSceneNode()!=nullptr)
        handNode->setOrientation(handNode->getParentSceneNode()->_getDerivedOrientation().Inverse()*wanted);
}

//! Four rings per corrugation (32 ribs, decision 936); the vertex count of the dynamic hose never changes.
static const size_t GHOST_HOSE_RINGS=128;
static const size_t GHOST_HOSE_SIDES=8;
//! Every coloured wire on the hose (decision 998) is a thin tube with as many rings as the hose and six sides.
static const size_t GHOST_HOSE_WIRE_SIDES=6;
//! A brass ferrule on a cable is this many cable radii long and this many cable radii wide.
static const Ogre::Real GHOST_FERRULE_LENGTH=2.5f;
static const Ogre::Real GHOST_FERRULE_WIDTH=1.3f;

//! \brief The look of the cable bundle from the pack to the cannon (owner decision 998, since the owner decision of
//! 2026-11-28 the flat bundle of the approved gear template), read once from rooms.cfg, and of other cables shaped by
//! shapeGhostHose with their own look.
struct GhostHoseLook
{
    //! The tint of a cable tube of shapeGhostHose, set by its own look (e.g. the black rubber of the trap's cable)
    Ogre::ColourValue mHose;
    //! GhostHoseWireCount: cables of the bundle, one lane each of the GhostCableBundle texture (red, blue, green, yellow)
    size_t mCables = 0;
    //! GhostHoseWireRadius: radius of a cable of the bundle as a share of the hose radius (the size of the couplings)
    Ogre::Real mWireRadius = 0.0f;
    //! The share of a tube's colour of shapeGhostHose that shines whatever the light, set by its own look
    Ogre::Real mGlow = 0.0f;
    //! GhostHoseWireEndInset: hose radii from each end, inside the steel coupling, where the cables end
    Ogre::Real mEndInset = 0.0f;
};

//! \brief Returns the hose look of the room configuration, read at the first use (the configuration does not change).
static const GhostHoseLook& ghostHoseLook()
{
    static const GhostHoseLook look=[]()
    {
        const ConfigManager& config=ConfigManager::getSingleton();
        GhostHoseLook result;
        result.mCables=config.getRoomConfigUInt32("GhostHoseWireCount");
        result.mWireRadius=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostHoseWireRadius"));
        result.mEndInset=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostHoseWireEndInset"));
        return result;
    }();
    return look;
}

//! \brief The colour of a hose or wire vertex (decision 998): the materials are unlit, so the hose reads the same in every
//! room light; the glow share of the colour always shines and the rest is lit by a light from straight above.
static Ogre::ColourValue shadeGhostHose(const Ogre::ColourValue& colour, const Ogre::Vector3& normal, Ogre::Real glow)
{
    const Ogre::Real light=glow+(1.0f-glow)*(0.5f+0.5f*normal.z);
    return Ogre::ColourValue(colour.r*light,colour.g*light,colour.b*light,1.0f);
}

//! \brief Re-shapes the flexible hose (decision 894) as a tube along a cubic curve from the pack's port to the rear end of
//! the cannon. Both ends leave along the given directions and the middle sags, so the hose follows every movement of the
//! hunter and of the cannon; the textured corrugations reach the given radius in world units. The material is looked up
//! in the Graphics resource group where Ghost.material is loaded; Ogre's default group does not hold it and would leave
//! the hose white. Since the owner decision of 2026-11-28 the pack's cannon is joined by the flat cable bundle of
//! shapeGhostCableBundle instead (no ribbed hose, no wound wires); this tube shapes other cables with their own look
//! (custom: colour) and their own material for the tube (set after it is built, same resource group), e.g. the cable
//! of the technical trap (owner decision of 2026-11-28; its brass ferrules: shapeGhostCableFerrules).
static void shapeGhostHose(Ogre::ManualObject& hose, const Ogre::Vector3& port, const Ogre::Vector3& portOut,
    const Ogre::Vector3& rear, const Ogre::Vector3& rearOut, Ogre::Real radius, const GhostHoseLook* custom=nullptr,
    const char* material=nullptr)
{
    const GhostHoseLook& look=custom!=nullptr?*custom:ghostHoseLook();
    const Ogre::Real span=(rear-port).length();
    const Ogre::Real reach=0.4f*span+4.0f*radius;
    const Ogre::Vector3 sag(0.0f,0.0f,-0.18f*span-2.0f*radius);
    const Ogre::Vector3 control1=port+portOut*reach+sag,control2=rear+rearOut*reach+sag;
    // The centre of the curve at t and the two axes across it
    std::function<Ogre::Vector3(Ogre::Real, Ogre::Vector3&, Ogre::Vector3&, Ogre::Vector3&)> frame=[&](Ogre::Real t,Ogre::Vector3& tangent,Ogre::Vector3& side,Ogre::Vector3& up)
    {
        const Ogre::Real u=1.0f-t;
        tangent=(control1-port)*(3.0f*u*u)+(control2-control1)*(6.0f*u*t)+(rear-control2)*(3.0f*t*t);
        if(tangent.squaredLength()<1.0e-8f) tangent=rear-port;
        if(tangent.squaredLength()<1.0e-8f) tangent=Ogre::Vector3::UNIT_X;
        tangent.normalise();
        side=tangent.crossProduct(Ogre::Vector3::UNIT_Z);
        if(side.squaredLength()<1.0e-6f) side=tangent.crossProduct(Ogre::Vector3::UNIT_X);
        side.normalise();
        up=tangent.crossProduct(side);
        return port*(u*u*u)+control1*(3.0f*u*u*t)+control2*(3.0f*u*t*t)+rear*(t*t*t);
    };
    if(hose.getNumSections()==0) hose.begin("GhostHose",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");
    else hose.beginUpdate(0);
    for(size_t ring=0;ring<=GHOST_HOSE_RINGS;++ring)
    {
        const Ogre::Real t=static_cast<Ogre::Real>(ring)/static_cast<Ogre::Real>(GHOST_HOSE_RINGS);
        Ogre::Vector3 tangent,side,up;
        const Ogre::Vector3 centre=frame(t,tangent,side,up);
        const Ogre::Real ribRadius=radius*(0.86f+0.14f*std::cos(2.0f*Ogre::Math::PI*static_cast<Ogre::Real>(ring)/4.0f));
        for(size_t k=0;k<=GHOST_HOSE_SIDES;++k)
        {
            const Ogre::Real angle=2.0f*Ogre::Math::PI*static_cast<Ogre::Real>(k)/static_cast<Ogre::Real>(GHOST_HOSE_SIDES);
            const Ogre::Vector3 normal=side*std::cos(angle)+up*std::sin(angle);
            hose.position(centre+normal*ribRadius);
            hose.normal(normal);
            hose.colour(shadeGhostHose(look.mHose,normal,look.mGlow));
            hose.textureCoord(static_cast<Ogre::Real>(k)/static_cast<Ogre::Real>(GHOST_HOSE_SIDES),t);
        }
    }
    for(size_t ring=0;ring<GHOST_HOSE_RINGS;++ring)
        for(size_t k=0;k<GHOST_HOSE_SIDES;++k)
        {
            const Ogre::uint32 a=static_cast<Ogre::uint32>(ring*(GHOST_HOSE_SIDES+1)+k),b=a+1;
            const Ogre::uint32 c=a+static_cast<Ogre::uint32>(GHOST_HOSE_SIDES+1),d=c+1;
            hose.triangle(a,c,b);
            hose.triangle(b,c,d);
        }
    hose.end();
    if(material!=nullptr) hose.setMaterialName(0,material,"Graphics");
}

//! \brief Shapes brass ferrules (GhostBrass, the next section of the cable's object) round a cable of shapeGhostHose
//! without wires: short sleeves a little wider than the cable, GHOST_FERRULE_LENGTH cable radii long, at the given shares
//! of its length, on the same cubic curve with sag as the cable (owner decision of 2026-11-28, the trap's cable).
static void shapeGhostCableFerrules(Ogre::ManualObject& cable, const Ogre::Vector3& port, const Ogre::Vector3& portOut,
    const Ogre::Vector3& rear, const Ogre::Vector3& rearOut, Ogre::Real radius, const std::vector<Ogre::Real>& ferrules)
{
    const Ogre::Real span=(rear-port).length();
    const Ogre::Real reach=0.4f*span+4.0f*radius;
    const Ogre::Vector3 sag(0.0f,0.0f,-0.18f*span-2.0f*radius);
    const Ogre::Vector3 control1=port+portOut*reach+sag,control2=rear+rearOut*reach+sag;
    const Ogre::Real half=span>1.0e-6f?0.5f*GHOST_FERRULE_LENGTH*radius/span:0.0f;
    if(cable.getNumSections()<2) cable.begin("GhostBrass",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");
    else cable.beginUpdate(1);
    Ogre::uint32 base=0;
    for(Ogre::Real share : ferrules)
    {
        for(size_t ring=0;ring<2;++ring)
        {
            const Ogre::Real t=std::max(0.0f,std::min(1.0f,share+(ring==0?-half:half))),u=1.0f-t;
            Ogre::Vector3 tangent=(control1-port)*(3.0f*u*u)+(control2-control1)*(6.0f*u*t)+(rear-control2)*(3.0f*t*t);
            if(tangent.squaredLength()<1.0e-8f) tangent=rear-port;
            if(tangent.squaredLength()<1.0e-8f) tangent=Ogre::Vector3::UNIT_X;
            tangent.normalise();
            Ogre::Vector3 side=tangent.crossProduct(Ogre::Vector3::UNIT_Z);
            if(side.squaredLength()<1.0e-6f) side=tangent.crossProduct(Ogre::Vector3::UNIT_X);
            side.normalise();
            const Ogre::Vector3 up=tangent.crossProduct(side);
            const Ogre::Vector3 centre=port*(u*u*u)+control1*(3.0f*u*u*t)+control2*(3.0f*u*t*t)+rear*(t*t*t);
            for(size_t k=0;k<=GHOST_HOSE_SIDES;++k)
            {
                const Ogre::Real angle=2.0f*Ogre::Math::PI*static_cast<Ogre::Real>(k)/static_cast<Ogre::Real>(GHOST_HOSE_SIDES);
                const Ogre::Vector3 normal=side*std::cos(angle)+up*std::sin(angle);
                cable.position(centre+normal*(radius*GHOST_FERRULE_WIDTH));
                cable.normal(normal);
                cable.textureCoord(static_cast<Ogre::Real>(k)/static_cast<Ogre::Real>(GHOST_HOSE_SIDES),static_cast<Ogre::Real>(ring));
            }
        }
        for(size_t k=0;k<GHOST_HOSE_SIDES;++k)
        {
            const Ogre::uint32 a=base+static_cast<Ogre::uint32>(k),b=a+1;
            const Ogre::uint32 c=a+static_cast<Ogre::uint32>(GHOST_HOSE_SIDES+1),d=c+1;
            cable.triangle(a,c,b);
            cable.triangle(b,c,d);
        }
        base+=static_cast<Ogre::uint32>(2*(GHOST_HOSE_SIDES+1));
    }
    cable.end();
}

//! The cable bundle of the pack (owner decision of 2026-11-28, the approved gear template): brass clamps round the bundle
//! at these shares of the curve, each this many hose radii long, reaching this many cable radii beyond the cables (the
//! clamps of the template: about 2.7 cable widths long, reaching about 0.8 cable radii beyond the bundle).
static const std::vector<Ogre::Real> GHOST_BUNDLE_CLAMPS={0.25f,0.5f,0.75f};
static const Ogre::Real GHOST_BUNDLE_CLAMP_LENGTH=0.9f;
static const Ogre::Real GHOST_BUNDLE_CLAMP_MARGIN=0.8f;
//! Texels of one cable lane of GhostCableBundle across and along: a lane spans the visible half of its cable, so one
//! repeat along the cable is this many times half its circumference long.
static const Ogre::Real GHOST_BUNDLE_LANE_REPEAT=256.0f/16.0f;
//! Size of the steel-and-brass couplings at both ends of the bundle in hose radii: as in the template, a little wider
//! than the flat bundle of four cables (its sleeve reaches 1.35 x 0.7 hose radii out and 2 x 0.7 along).
static const Ogre::Real GHOST_BUNDLE_COUPLING=0.7f;
//! How far outside the hunter's mesh, as a share of his height, the bundle passes his hip with the cannon in the hand
//! (measured once for the six hunters in the Beam clip: the bundle then keeps clear of body and legs).
static const Ogre::Real GHOST_BUNDLE_HIP_CLEARANCE=0.12f;
//! Faces of a clamp: a flat brass band round the flat bundle (top, side, bottom, side), like the riveted bands of the
//! template (owner review of 2026-11-28).
static const size_t GHOST_BUNDLE_CLAMP_FACES=4;

//! \brief Re-shapes the cable bundle from the pack's port to the rear end of the cannon (owner decision of 2026-11-28,
//! the approved gear template, in place of the ribbed hose with wound wires of decision 998): GhostHoseWireCount round
//! cables lie flat side by side along the hose curve of shapeGhostHose (both ends leave along the given directions, the
//! middle sags), each GhostHoseWireRadius hose radii thick, from inside the coupling at the pack to inside the coupling
//! at the cannon (section 0, material GhostCableBundle: matt rubber cut from the template, one lane per cable, the
//! lane's top edge on the cable's top, repeating along it). Brass clamps of the template hold them together at
//! GHOST_BUNDLE_CLAMPS (section 1, material GhostCableClamp). Both materials come from the Graphics resource group
//! where the ghost room's material scripts are loaded. Since the owner's review of 2026-11-28 the flat side of the
//! bundle faces the camera (view: the camera's direction; zero keeps it level), so its four cables read in every pose,
//! and with a waypoint (via, beside the hunter's hip) the bundle runs from the port down past the hip to the cannon in
//! two joined curves instead of one, outside the body; portEnd and rearEnd get the directions the bundle leaves its two
//! ends in, for the couplings.
static void shapeGhostCableBundle(Ogre::ManualObject& bundle, const Ogre::Vector3& port, const Ogre::Vector3& portOut,
    const Ogre::Vector3& rear, const Ogre::Vector3& rearOut, Ogre::Real radius, const Ogre::Vector3* via,
    const Ogre::Vector3& view, Ogre::Vector3& portEnd, Ogre::Vector3& rearEnd)
{
    const GhostHoseLook& look=ghostHoseLook();
    // The path: one cubic curve from the port to the cannon that sags between them, or two cubic curves joined at the
    // waypoint, passing it along the line from the port to the cannon (a0..a3 the first, b0..b3 the second; split the
    // share of the whole path where they join)
    Ogre::Vector3 a0=port,a1,a2,a3=rear,b0=rear,b1=rear,b2=rear,b3=rear;
    Ogre::Real split=1.0f;
    if(via==nullptr)
    {
        const Ogre::Real span=(rear-port).length();
        const Ogre::Real reach=0.4f*span+4.0f*radius;
        const Ogre::Vector3 sag(0.0f,0.0f,-0.18f*span-2.0f*radius);
        a1=port+portOut*reach+sag;a2=rear+rearOut*reach+sag;
    }
    else
    {
        const Ogre::Real first=(*via-port).length(),second=(rear-*via).length();
        Ogre::Vector3 through=(rear-port);
        if(through.squaredLength()<1.0e-8f) through=Ogre::Vector3::NEGATIVE_UNIT_Y;
        through.normalise();
        a1=port+portOut*(0.4f*first+2.0f*radius);a2=*via-through*(0.35f*first);a3=*via;
        b0=*via;b1=*via+through*(0.35f*second);b2=rear+rearOut*(0.4f*second+2.0f*radius);b3=rear;
        split=first+second>1.0e-6f?first/(first+second):0.5f;
    }
    // The centre of the path at t and the two axes across it: side lies across the path and the camera's view, so the
    // flat bundle shows the camera its face (level when there is no view or the path runs along it)
    std::function<Ogre::Vector3(Ogre::Real, Ogre::Vector3&, Ogre::Vector3&, Ogre::Vector3&)> frame=[&](Ogre::Real t,Ogre::Vector3& tangent,Ogre::Vector3& side,Ogre::Vector3& up)
    {
        const bool second=t>split && split<1.0f;
        const Ogre::Vector3& p0=second?b0:a0;const Ogre::Vector3& p1=second?b1:a1;
        const Ogre::Vector3& p2=second?b2:a2;const Ogre::Vector3& p3=second?b3:a3;
        const Ogre::Real s=second?(t-split)/(1.0f-split):(split>0.0f?std::min(1.0f,t/split):0.0f);
        const Ogre::Real u=1.0f-s;
        tangent=(p1-p0)*(3.0f*u*u)+(p2-p1)*(6.0f*u*s)+(p3-p2)*(3.0f*s*s);
        if(tangent.squaredLength()<1.0e-8f) tangent=rear-port;
        if(tangent.squaredLength()<1.0e-8f) tangent=Ogre::Vector3::UNIT_X;
        tangent.normalise();
        side=view.squaredLength()>1.0e-8f?tangent.crossProduct(view):Ogre::Vector3::ZERO;
        if(side.squaredLength()<1.0e-4f) side=tangent.crossProduct(Ogre::Vector3::UNIT_Z);
        if(side.squaredLength()<1.0e-6f) side=tangent.crossProduct(Ogre::Vector3::UNIT_X);
        side.normalise();
        up=tangent.crossProduct(side);
        return p0*(u*u*u)+p1*(3.0f*u*u*s)+p2*(3.0f*u*s*s)+p3*(s*s*s);
    };
    portEnd=a1-a0;
    rearEnd=split<1.0f?b2-b3:a2-a3;
    // The whole path's length, for the clamps' length along it
    Ogre::Real span=0.0f;
    {
        Ogre::Vector3 tangent,side,up;
        Ogre::Vector3 previous=frame(0.0f,tangent,side,up);
        for(size_t step=1;step<=32;++step)
        {
            const Ogre::Vector3 next=frame(static_cast<Ogre::Real>(step)/32.0f,tangent,side,up);
            span+=(next-previous).length();
            previous=next;
        }
    }
    const size_t cables=std::max<size_t>(1,look.mCables);
    const Ogre::Real thickness=radius*look.mWireRadius;
    // The cables end GhostHoseWireEndInset hose radii inside both couplings (the curve leaves each end at the speed 3 x
    // the distance to its control point)
    const Ogre::Real speedPort=3.0f*(a1-a0).length()/std::max(1.0e-6f,split);
    const Ogre::Real speedRear=split<1.0f?3.0f*(b3-b2).length()/(1.0f-split):3.0f*(a3-a2).length();
    const Ogre::Real first=speedPort>1.0e-6f?std::min(0.25f,look.mEndInset*radius/speedPort):0.0f;
    const Ogre::Real last=speedRear>1.0e-6f?std::max(0.75f,1.0f-look.mEndInset*radius/speedRear):1.0f;
    // The cables' length, for the texture to repeat at the same rate on every cable whatever the span
    Ogre::Real length=0.0f;
    {
        Ogre::Vector3 tangent,side,up;
        Ogre::Vector3 previous=frame(first,tangent,side,up);
        for(size_t step=1;step<=32;++step)
        {
            const Ogre::Vector3 next=frame(first+(last-first)*static_cast<Ogre::Real>(step)/32.0f,tangent,side,up);
            length+=(next-previous).length();
            previous=next;
        }
    }
    const Ogre::Real repeat=GHOST_BUNDLE_LANE_REPEAT*Ogre::Math::PI*thickness;
    if(bundle.getNumSections()==0) bundle.begin("GhostCableBundle",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");
    else bundle.beginUpdate(0);
    const size_t cableVertices=(GHOST_HOSE_RINGS+1)*(GHOST_HOSE_WIRE_SIDES+1);
    for(size_t cable=0;cable<cables;++cable)
    {
        // Side by side across the bundle, touching each other, the bundle centred on the curve
        const Ogre::Real offset=(static_cast<Ogre::Real>(cable)-0.5f*static_cast<Ogre::Real>(cables-1))*2.0f*thickness;
        for(size_t ring=0;ring<=GHOST_HOSE_RINGS;++ring)
        {
            const Ogre::Real share=static_cast<Ogre::Real>(ring)/static_cast<Ogre::Real>(GHOST_HOSE_RINGS);
            Ogre::Vector3 tangent,side,up;
            const Ogre::Vector3 core=frame(first+(last-first)*share,tangent,side,up)+side*offset;
            for(size_t k=0;k<=GHOST_HOSE_WIRE_SIDES;++k)
            {
                const Ogre::Real angle=2.0f*Ogre::Math::PI*static_cast<Ogre::Real>(k)/static_cast<Ogre::Real>(GHOST_HOSE_WIRE_SIDES);
                const Ogre::Vector3 normal=side*std::cos(angle)+up*std::sin(angle);
                bundle.position(core+normal*thickness);
                bundle.normal(normal);
                // The cable's lane: its top edge on the cable's top, its bottom edge underneath, mirrored on both sides
                const Ogre::Real across=0.5f-0.5f*std::sin(angle);
                bundle.textureCoord((static_cast<Ogre::Real>(cable)+0.06f+0.88f*across)/static_cast<Ogre::Real>(cables),
                    share*length/repeat);
            }
        }
        for(size_t ring=0;ring<GHOST_HOSE_RINGS;++ring)
            for(size_t k=0;k<GHOST_HOSE_WIRE_SIDES;++k)
            {
                const Ogre::uint32 a=static_cast<Ogre::uint32>(cable*cableVertices+ring*(GHOST_HOSE_WIRE_SIDES+1)+k),b=a+1;
                const Ogre::uint32 c=a+static_cast<Ogre::uint32>(GHOST_HOSE_WIRE_SIDES+1),d=c+1;
                bundle.triangle(a,c,b);
                bundle.triangle(b,c,d);
            }
    }
    bundle.end();
    // The brass clamps: a flat band round the flat bundle at each share; the face towards the camera and the one behind
    // show the template's clamp with its two rivets across the bundle, the narrow sides a strip of it
    if(bundle.getNumSections()<2) bundle.begin("GhostCableClamp",Ogre::RenderOperation::OT_TRIANGLE_LIST,"Graphics");
    else bundle.beginUpdate(1);
    const Ogre::Real wide=static_cast<Ogre::Real>(cables)*thickness+GHOST_BUNDLE_CLAMP_MARGIN*thickness;
    const Ogre::Real high=thickness+GHOST_BUNDLE_CLAMP_MARGIN*thickness;
    const Ogre::Real half=span>1.0e-6f?0.5f*GHOST_BUNDLE_CLAMP_LENGTH*radius/span:0.0f;
    Ogre::uint32 base=0;
    for(Ogre::Real share : GHOST_BUNDLE_CLAMPS)
    {
        Ogre::Vector3 centres[2],sides[2],ups[2];
        for(size_t ring=0;ring<2;++ring)
        {
            Ogre::Vector3 tangent;
            centres[ring]=frame(std::max(0.0f,std::min(1.0f,share+(ring==0?-half:half))),tangent,sides[ring],ups[ring]);
        }
        for(size_t face=0;face<GHOST_BUNDLE_CLAMP_FACES;++face)
        {
            // corners of the face across the band (a then b) and its outward direction
            const Ogre::Real sa[4]={-1.0f,1.0f,1.0f,-1.0f},ua[4]={1.0f,1.0f,-1.0f,-1.0f};
            const Ogre::Real sb[4]={1.0f,1.0f,-1.0f,-1.0f},ub[4]={1.0f,-1.0f,-1.0f,1.0f};
            const Ogre::Real u0=face%2==0?0.0f:0.45f,u1=face%2==0?1.0f:0.55f;
            for(size_t ring=0;ring<2;++ring)
            {
                const Ogre::Vector3 normal=face==0?ups[ring]:(face==1?sides[ring]:(face==2?-ups[ring]:-sides[ring]));
                for(size_t corner=0;corner<2;++corner)
                {
                    const Ogre::Real x=corner==0?sa[face]:sb[face],y=corner==0?ua[face]:ub[face];
                    bundle.position(centres[ring]+sides[ring]*(x*wide)+ups[ring]*(y*high));
                    bundle.normal(normal);
                    bundle.textureCoord(corner==0?u0:u1,static_cast<Ogre::Real>(ring));
                }
            }
            bundle.triangle(base,base+2,base+1);
            bundle.triangle(base+1,base+2,base+3);
            base+=4;
        }
    }
    bundle.end();
}

//! \brief Returns the mouth of the suction nozzle of the client cauldron nearest to a delivery device, or the device
//! itself when no cauldron is drawn.
static Ogre::Vector3 ghostCauldronMouthNear(const GameMap& map, const Ogre::Vector3& device)
{
    const RenderedMovableEntity* best=nullptr;Ogre::Real distance=std::numeric_limits<Ogre::Real>::max();
    for(RenderedMovableEntity* entity : map.getRenderedMovableEntities())
    {
        if(entity->getObjectType()!=GameEntityType::buildingObject || entity->getMeshName()!="GhostCauldron") continue;
        const Ogre::Real dx=entity->getPosition().x-device.x,dy=entity->getPosition().y-device.y;
        if(dx*dx+dy*dy<distance) { best=entity;distance=dx*dx+dy*dy; }
    }
    return best==nullptr?device:RoomGhostRoom::getCauldronMouthPosition(best->getPosition());
}

//! \brief Shows or hides the hunter's own weapon meshes by the names RenderManager::rrCreateWeapon gives them.
static void setGhostHunterWeaponsVisible(Ogre::SceneManager* scene, const Creature& hunter, bool visible)
{
    const Weapon* weapons[2]={hunter.getWeaponR(),hunter.getWeaponL()};
    const char* hands[2]={"R","L"};
    for(int i=0;i<2;++i)
    {
        if(weapons[i]==nullptr) continue;
        const std::string name=weapons[i]->getOgreNamePrefix()+hands[i]+"_"+hunter.getName();
        if(scene->hasEntity(name)) scene->getEntity(name)->setVisible(visible);
    }
}

//! \brief Returns the first bone of the skeleton with one of the names, or nullptr.
static Ogre::Bone* ghostPoseBone(Ogre::Skeleton& skeleton, std::initializer_list<const char*> names)
{
    for(const char* name : names)
        if(skeleton.hasBone(name)) return skeleton.getBone(name);
    return nullptr;
}

//! \brief True if the bone lies in the subtree of the ancestor (or is it).
static bool ghostPoseBelow(const Ogre::Node* bone, const Ogre::Node* ancestor)
{
    for(const Ogre::Node* node=bone;node!=nullptr;node=node->getParent())
        if(node==ancestor) return true;
    return false;
}

//! \brief Smooth step 0 to 1 from a to b with zero speed at both ends.
static double ghostEase(double a, double b, double t)
{
    const double x=b>a?std::max(0.0,std::min(1.0,(t-a)/(b-a))):(t>=b?1.0:0.0);
    return x*x*x*(x*(x*6.0-15.0)+10.0);
}

//! \brief Weight of a generated hunter pose (decision 936) at share p of its time: it eases in up to `in`, holds the full
//! pose until `out` and eases back to the Idle clip by the end, with zero speed at every turning point.
static Ogre::Real ghostPoseWeight(double p, double in, double out)
{ return static_cast<Ogre::Real>(ghostEase(0.0,in,p)*(1.0-ghostEase(out,1.0,p))); }

//! \brief One arm of a hunter skeleton for the generated poses: upper arm, forearm and hand (decision 936).
struct GhostPoseArm { Ogre::Bone* upper; Ogre::Bone* lower; Ogre::Bone* tip; };

//! \brief Builds the generated pose of decision 936 as a clip on the shared skeleton of the hunter (one per hunter, named
//! after it), to be laid over his Idle clip with the cumulative blend mode and eased in and out by its weight. It is taken
//! from his live pose, so every rotation is a turn in the space of the mesh, whatever the axes of the single bones:
//! bending (pickUp) he bows 70 degrees at the waist towards the point, bends his knees 50 degrees with his hips lowered so
//! that his feet stay where they are, looks at the point and stretches both arms to it; reaching (put-in) he bows 15
//! degrees and stretches the arm holding the trap (holdingBone) to the point. A skeleton without the bones keeps Idle.
static Ogre::AnimationState* buildGhostPose(Ogre::Entity& body, const std::string& name, const Ogre::Vector3& point,
    bool pickUp, const std::string& holdingBone)
{
    if(!body.hasSkeleton() || body.getParentNode()==nullptr) return nullptr;
    Ogre::SkeletonInstance& live=*body.getSkeleton();
    Ogre::Skeleton& shared=*body.getMesh()->getSkeleton();
    if(body.getAllAnimationStates()->hasAnimationState(name)) body.getAllAnimationStates()->removeAnimationState(name);
    if(shared.hasAnimation(name)) shared.removeAnimation(name);
    // The live pose of this frame, without the pose layer
    live.setAnimationState(*body.getAllAnimationStates());
    live._updateTransforms();
    Ogre::Bone* waist=ghostPoseBone(live,{"Spine_1","spine","belly","spine.01","LowerBack","Spine","Spine1","TorsoUpper","spine1"});
    if(waist==nullptr) return nullptr;
    Ogre::Bone* head=ghostPoseBone(live,{"Head","head","crown"});
    const GhostPoseArm arms[2]={
        {ghostPoseBone(live,{"ArmUpper.L","arm_l","LeftArm","Arm_L","upper_arm.L","upperhand.L","shoulderJointLeft","Upperarm_L"}),
         ghostPoseBone(live,{"ArmLower.L","forearm_l","LeftForeArm","Forearm_L","ForeArm_L","forearm.L","arm.L","ellbowLeft"}),
         ghostPoseBone(live,{"Hand.L","hand_l","LeftHand","Hand_L","hand.L","indexf1.L","wristLeft"})},
        {ghostPoseBone(live,{"ArmUpper.R","arm_r","RightArm","Arm_R","upper_arm.R","upperhand.R","shoulderJointRight","Upperarm_R"}),
         ghostPoseBone(live,{"ArmLower.R","forearm_r","RightForeArm","Forearm_R","ForeArm_R","forearm.R","arm.R","ellbowRight"}),
         ghostPoseBone(live,{"Hand.R","hand_r","RightHand","Hand_R","hand.R","indexf1.R","handJointRight"})}};
    const GhostPoseArm legs[2]={
        {ghostPoseBone(live,{"LegUpper.L","leg_l","LeftUpLeg","thigh.L","leg1.L","hipLeft","UpLeg_L","Thigh_L","Leg_1_L","Leg_L","Upperleg_L"}),
         ghostPoseBone(live,{"LegLower.L","lowleg_l","LeftLeg","Shin_L","shin.L","leg2.L","kneeLeft","Lowerleg_L"}),
         ghostPoseBone(live,{"Foot.L","foot_l","LeftFoot","Foot_L","foot.L","ankleLeft","tarsal.L","Feet_L"})},
        {ghostPoseBone(live,{"LegUpper.R","leg_r","RightUpLeg","thigh.R","leg1.R","hipRight","UpLeg_R","Thigh_R","Leg_1_R","Leg_R","Upperleg_R"}),
         ghostPoseBone(live,{"LegLower.R","lowleg_r","RightLeg","Shin_R","shin.R","leg2.R","kneeRight","Lowerleg_R"}),
         ghostPoseBone(live,{"Foot.R","foot_r","RightFoot","Foot_R","foot.R","ankleRight","tarsal.R","Feet_R"})}};
    // The point in the space of the mesh; his front is -y, up is +z
    const Ogre::Vector3 target=body.getParentNode()->_getFullTransform().inverse()*point;
    const Ogre::Vector3 pivot=waist->_getDerivedPosition();
    Ogre::Vector3 forward(target.x-pivot.x,target.y-pivot.y,0.0f);
    if(forward.squaredLength()<1.0e-6f) forward=Ogre::Vector3::NEGATIVE_UNIT_Y;
    forward.normalise();
    // Turning about this axis by a positive angle tips the upper body towards the point
    const Ogre::Vector3 axis=Ogre::Vector3::UNIT_Z.crossProduct(forward).normalisedCopy();
    const Ogre::Quaternion bow(Ogre::Degree(pickUp?70.0f:15.0f),axis);
    std::map<Ogre::Bone*,Ogre::Quaternion> turns;
    turns[waist]=bow;
    // Bent knees: the thigh swings the knee forward, the shin swings back twice as far, the foot stays flat; the hips
    // go down (and back) by as much as the feet would rise, so the feet keep their place on the floor
    Ogre::Vector3 shift=Ogre::Vector3::ZERO;
    Ogre::Bone* hips=nullptr;
    if(pickUp && legs[0].upper!=nullptr && legs[0].lower!=nullptr && legs[0].tip!=nullptr &&
       legs[1].upper!=nullptr && legs[1].lower!=nullptr && legs[1].tip!=nullptr)
    {
        // The bone that carries both the waist and the legs
        for(Ogre::Node* node=waist;node!=nullptr && hips==nullptr;node=node->getParent())
            if(ghostPoseBelow(legs[0].upper,node) && ghostPoseBelow(legs[1].upper,node)) hips=static_cast<Ogre::Bone*>(node);
        const Ogre::Quaternion thigh(Ogre::Degree(-50.0f),axis),shin(Ogre::Degree(100.0f),axis),foot(Ogre::Degree(-50.0f),axis);
        Ogre::Vector3 rise=Ogre::Vector3::ZERO;
        for(const GhostPoseArm& leg : legs)
        {
            turns[leg.upper]=thigh;turns[leg.lower]=shin;
            if(ghostPoseBelow(leg.tip,leg.lower)) turns[leg.tip]=foot;
            const Ogre::Vector3 hip=leg.upper->_getDerivedPosition(),knee=leg.lower->_getDerivedPosition(),ankle=leg.tip->_getDerivedPosition();
            const Ogre::Vector3 bentKnee=hip+thigh*(knee-hip);
            rise+=bentKnee+(thigh*shin)*(ankle-knee)-ankle;
        }
        if(hips!=nullptr) shift=rise*-0.5f;
    }
    if(pickUp && head!=nullptr && ghostPoseBelow(head,waist)) turns[head]=Ogre::Quaternion(Ogre::Degree(-30.0f),axis);
    // The arms stretch from the bowed shoulders straight to the point: upper arm and forearm in one line
    for(const GhostPoseArm& arm : arms)
    {
        if(arm.upper==nullptr || arm.lower==nullptr || arm.tip==nullptr || !ghostPoseBelow(arm.upper,waist)) continue;
        if(!pickUp && (holdingBone.empty() || !live.hasBone(holdingBone) || !ghostPoseBelow(live.getBone(holdingBone),arm.upper))) continue;
        const Ogre::Vector3 shoulder=arm.upper->_getDerivedPosition(),elbow=arm.lower->_getDerivedPosition(),hand=arm.tip->_getDerivedPosition();
        const Ogre::Vector3 bowedShoulder=pivot+shift+bow*(shoulder-pivot);
        const Ogre::Vector3 aim=(target-bowedShoulder).normalisedCopy();
        const Ogre::Vector3 upperNow=(elbow-shoulder).normalisedCopy(),lowerNow=(hand-elbow).normalisedCopy();
        if(upperNow.squaredLength()<0.5f || lowerNow.squaredLength()<0.5f) continue;
        const Ogre::Quaternion upper=upperNow.getRotationTo(bow.Inverse()*aim);
        turns[arm.upper]=upper;
        turns[arm.lower]=lowerNow.getRotationTo((bow*upper).Inverse()*aim);
    }
    // The clip: every turn is the same turn of the mesh space at its bone (basis of the live pose), as a local key
    Ogre::Animation* clip=shared.createAnimation(name,1.0f);
    for(const std::pair<Ogre::Bone* const,Ogre::Quaternion>& turn : turns)
    {
        Ogre::NodeAnimationTrack* track=clip->createNodeTrack(turn.first->getHandle());
        const Ogre::Quaternion basis=turn.first->_getDerivedOrientation();
        const Ogre::Quaternion local=basis.Inverse()*turn.second*basis;
        Ogre::Vector3 move=Ogre::Vector3::ZERO;
        if(turn.first==hips)
            move=hips->getParent()==nullptr?shift:
                (hips->getParent()->_getDerivedOrientation().Inverse()*shift)/hips->getParent()->_getDerivedScale();
        for(const Ogre::Real time : {0.0f,1.0f})
        {
            Ogre::TransformKeyFrame* key=track->createNodeKeyFrame(time);
            key->setRotation(local);key->setTranslate(move);
        }
    }
    if(hips!=nullptr && turns.find(hips)==turns.end())
    {
        Ogre::NodeAnimationTrack* track=clip->createNodeTrack(hips->getHandle());
        const Ogre::Vector3 move=hips->getParent()==nullptr?shift:
            (hips->getParent()->_getDerivedOrientation().Inverse()*shift)/hips->getParent()->_getDerivedScale();
        for(const Ogre::Real time : {0.0f,1.0f}) track->createNodeKeyFrame(time)->setTranslate(move);
    }
    Ogre::AnimationState* state=body.getAllAnimationStates()->createAnimationState(name,0.0f,1.0f,0.0f,false);
    state->setLoop(false);
    return state;
}

void Creature::stopGhostPose()
{
    mGhostPoseMode=0;
    if(mGhostPoseName.empty()) return;
    Ogre::SceneManager* scene=RenderManager::getSingleton().getSceneManager();
    const std::string bodyName=getOgreNamePrefix()+getName();
    if(scene!=nullptr && scene->hasEntity(bodyName))
    {
        Ogre::Entity* body=scene->getEntity(bodyName);
        if(body->hasSkeleton())
        {
            if(body->getAllAnimationStates()->hasAnimationState(mGhostPoseName))
                body->getAllAnimationStates()->removeAnimationState(mGhostPoseName);
            body->getSkeleton()->setBlendMode(static_cast<Ogre::SkeletonAnimationBlendMode>(mGhostPoseBlend));
            Ogre::Skeleton& shared=*body->getMesh()->getSkeleton();
            if(shared.hasAnimation(mGhostPoseName)) shared.removeAnimation(mGhostPoseName);
        }
    }
    mGhostPose=nullptr;mGhostPoseName.clear();
}

//! \brief Shows or hides the mesh of a lying box entity (GhostBoxEntity) by its name, if it still exists (decision 936).
static void showGhostBoxEntity(GameMap& map, const std::string& name, bool shown)
{
    if(name.empty()) return;
    GameEntity* box=map.getEntityFromTypeAndName(GameEntityType::ghostBoxEntity,name);
    if(box!=nullptr && box->getEntityNode()!=nullptr) box->getEntityNode()->setVisible(shown);
}

//! Where the cable leaves the trap (models/GhostBox.mesh, the plug at its -y end) and where it enters the pedal
//! (models/GhostTrapPedal.mesh, the socket on its -x side), measured on the exports; the pedal lies at the hunter's
//! front right foot, in the units of his node; the cable's radius in tiles
static const Ogre::Vector3 GHOST_TRAP_PLUG(0.0077f,-0.0885f,0.0275f);
static const Ogre::Vector3 GHOST_PEDAL_SOCKET(-0.0488f,-0.0589f,0.0087f);
static const Ogre::Vector3 GHOST_PEDAL_PLACE(0.22f,-0.18f,0.0f);
static const Ogre::Real GHOST_TRAP_CABLE_RADIUS=0.006f;

void Creature::updateGhostTrapCable(Ogre::SceneManager& scene, bool shown)
{
    if(!shown)
    {
        if(mGhostPedalNode!=nullptr) mGhostPedalNode->setVisible(false);
        if(mGhostTrapCableNode!=nullptr) mGhostTrapCableNode->setVisible(false);
        return;
    }
    if(mGhostPedalNode==nullptr)
    {
        Ogre::Entity* pedal=scene.createEntity(getName()+"_GhostTrapPedal","GhostTrapPedal.mesh");
        pedal->setQueryFlags(0);pedal->setCastShadows(true);
        mGhostPedalNode=getEntityNode()->createChildSceneNode(getName()+"_GhostTrapPedalNode",GHOST_PEDAL_PLACE);
        mGhostPedalNode->attachObject(pedal);
        mGhostTrapCable=scene.createManualObject(getName()+"_GhostTrapCable");
        mGhostTrapCable->setDynamic(true);mGhostTrapCable->setCastShadows(false);mGhostTrapCable->setQueryFlags(0);
        mGhostTrapCableNode=scene.getRootSceneNode()->createChildSceneNode(getName()+"_GhostTrapCableNode");
        mGhostTrapCableNode->attachObject(mGhostTrapCable);
    }
    mGhostPedalNode->setVisible(true);mGhostTrapCableNode->setVisible(true);
    // The pedal keeps the trap's size: only the hunter's own scale applies through his node, as for the trap
    const Ogre::Vector3 plug=mGhostBoxNode->_getFullTransform()*GHOST_TRAP_PLUG;
    const Ogre::Vector3 plugOut=mGhostBoxNode->_getDerivedOrientation()*Ogre::Vector3::NEGATIVE_UNIT_Y;
    const Ogre::Vector3 socket=mGhostPedalNode->_getFullTransform()*GHOST_PEDAL_SOCKET;
    const Ogre::Vector3 socketOut=mGhostPedalNode->_getDerivedOrientation()*Ogre::Vector3::NEGATIVE_UNIT_X;
    // Black rubber in its own material (GhostTrapCable), no coloured wires, brass ferrules at both ends and in the middle,
    // as in the approved design
    static const GhostHoseLook rubber=[]()
    {
        GhostHoseLook result;
        result.mHose=Ogre::ColourValue(0.16f,0.16f,0.17f,1.0f);
        result.mGlow=0.35f;
        return result;
    }();
    static const std::vector<Ogre::Real> ferrules={0.04f,0.5f,0.96f};
    const Ogre::Real radius=GHOST_TRAP_CABLE_RADIUS*mGhostBoxNode->_getDerivedScale().z;
    shapeGhostHose(*mGhostTrapCable,plug,plugOut,socket,socketOut,radius,&rubber,"GhostTrapCable");
    shapeGhostCableFerrules(*mGhostTrapCable,plug,plugOut,socket,socketOut,radius,ferrules);
}

//! The suction stream from the trap into the nozzle (owner decision of 2026-11-28): it leaves the trap at this share of
//! the trap's height (inside its opening) and goes this far in tiles on up into the nozzle beyond its mouth, where the
//! nozzle hides it; its width in tiles at the trap (the soft glow fills the whole opening of the 0.18 long trap, like
//! a broad waterfall running upwards) and in the nozzle; the elements of each band, the wavering strands,
//! the rising motes, how fast the light runs up the stream and how fast the motes rise (shares of the way a second).
static const Ogre::Real GHOST_STREAM_INSET=0.8f;
static const Ogre::Real GHOST_STREAM_DEPTH=0.1f;
static const Ogre::Real GHOST_STREAM_BASE_WIDTH=0.32f;
static const Ogre::Real GHOST_STREAM_TOP_WIDTH=0.1f;
static const size_t GHOST_STREAM_SEGMENTS=16;
static const size_t GHOST_STREAM_STRANDS=4;
static const size_t GHOST_STREAM_MOTES=24;
static const double GHOST_STREAM_FLOW=1.6;
static const double GHOST_STREAM_MOTE_SPEED=0.9;

//! Share of the pack mesh's depth, from its outer face, at which its back plate lies (models/GhostBackpack.mesh, measured
//! once on the export: the plate of the box at 0.229 of 0.435; beyond it only the straps reach round the wearer).
static const Ogre::Real GHOST_PACK_PLATE=0.54f;

//! At most this many points of the hunter's back are kept as contacts of the pack (every frame they are skinned).
static const size_t GHOST_PACK_CONTACTS=400;

//! \brief Returns the rearmost point (largest y, creatures face -y) of a creature mesh in the binding pose within a
//! box behind its back: at most halfWidth to either side of its middle and between bottom and top; the given fallback
//! when no vertex lies there. The ghost pack's back plate is laid on it (owner decision of 2026-11-28). The vertices
//! in that box at most depth in front of that point (the back, not the chest), with their bone weights, are the
//! contacts of the pack (at most GHOST_PACK_CONTACTS, evenly picked).
static Ogre::Real ghostMeshBackY(const Ogre::MeshPtr& mesh, Ogre::Real halfWidth, Ogre::Real bottom, Ogre::Real top,
    Ogre::Real depth, Ogre::Real fallback, std::vector<GhostPackContact>& contacts)
{
    Ogre::Real back=-Ogre::Math::POS_INFINITY;
    std::vector<GhostPackContact> found;
    for(unsigned int sub=0;sub<mesh->getNumSubMeshes();++sub)
    {
        Ogre::SubMesh* part=mesh->getSubMesh(sub);
        Ogre::VertexData* data=part->useSharedVertices?mesh->sharedVertexData:part->vertexData;
        if(data==nullptr) continue;
        const Ogre::VertexElement* element=data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
        if(element==nullptr) continue;
        const Ogre::Mesh::VertexBoneAssignmentList& assignments=part->useSharedVertices?
            mesh->getBoneAssignments():part->getBoneAssignments();
        Ogre::HardwareVertexBufferSharedPtr buffer=data->vertexBufferBinding->getBuffer(element->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer,Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes=static_cast<unsigned char*>(lock.pData);
        for(size_t index=0;index<data->vertexCount;++index)
        {
            float* vertex=nullptr;
            element->baseVertexPointerToElement(bytes+(data->vertexStart+index)*buffer->getVertexSize(),&vertex);
            if(std::fabs(vertex[0])>halfWidth || vertex[2]<bottom || vertex[2]>top) continue;
            if(vertex[1]>back) back=vertex[1];
            GhostPackContact contact;
            contact.mPosition=Ogre::Vector3(vertex[0],vertex[1],vertex[2]);
            typedef Ogre::Mesh::VertexBoneAssignmentList::const_iterator AssignmentIterator;
            std::pair<AssignmentIterator,AssignmentIterator> range=assignments.equal_range(index);
            for(AssignmentIterator it=range.first;it!=range.second;++it)
                contact.mBones.push_back(std::make_pair(it->second.boneIndex,it->second.weight));
            if(!contact.mBones.empty()) found.push_back(contact);
        }
    }
    std::vector<GhostPackContact> rear;
    for(const GhostPackContact& contact : found)
        if(contact.mPosition.y>=back-depth) rear.push_back(contact);
    contacts.clear();
    const size_t step=rear.size()>GHOST_PACK_CONTACTS?(rear.size()+GHOST_PACK_CONTACTS-1)/GHOST_PACK_CONTACTS:1;
    for(size_t index=0;index<rear.size();index+=step) contacts.push_back(rear[index]);
    return back>-Ogre::Math::POS_INFINITY?back:fallback;
}

//! \brief Returns how far a creature mesh reaches out to one side (sign -1 for -x, 1 for +x) in the binding pose
//! between bottom and top, at least 0: the cable bundle passes the hip outside it (owner review of 2026-11-28).
static Ogre::Real ghostMeshSideReach(const Ogre::MeshPtr& mesh, Ogre::Real sign, Ogre::Real bottom, Ogre::Real top)
{
    Ogre::Real reach=0.0f;
    for(unsigned int sub=0;sub<mesh->getNumSubMeshes();++sub)
    {
        Ogre::SubMesh* part=mesh->getSubMesh(sub);
        Ogre::VertexData* data=part->useSharedVertices?mesh->sharedVertexData:part->vertexData;
        if(data==nullptr) continue;
        const Ogre::VertexElement* element=data->vertexDeclaration->findElementBySemantic(Ogre::VES_POSITION);
        if(element==nullptr) continue;
        Ogre::HardwareVertexBufferSharedPtr buffer=data->vertexBufferBinding->getBuffer(element->getSource());
        Ogre::HardwareBufferLockGuard lock(buffer,Ogre::HardwareBuffer::HBL_READ_ONLY);
        unsigned char* bytes=static_cast<unsigned char*>(lock.pData);
        for(size_t index=0;index<data->vertexCount;++index)
        {
            float* vertex=nullptr;
            element->baseVertexPointerToElement(bytes+(data->vertexStart+index)*buffer->getVertexSize(),&vertex);
            if(vertex[2]>=bottom && vertex[2]<=top) reach=std::max(reach,sign*vertex[0]);
        }
    }
    return reach;
}

void Creature::updateGhostSuctionStream(Ogre::SceneManager& scene, double share, const Ogre::Vector3& opening,
    const Ogre::Vector3& mouth, double seconds)
{
    const GhostTransferPath::Stream stream=GhostTransferPath::stream(std::max(0.0,share));
    if(share<0.0 || stream.head<=stream.tail || stream.density<=0.0)
    {
        if(mGhostStreamNode!=nullptr) mGhostStreamNode->setVisible(false);
        return;
    }
    if(mGhostStreamNode==nullptr)
    {
        mGhostStreamNode=scene.getRootSceneNode()->createChildSceneNode(getName()+"_GhostStreamNode");
        // Chain 0 the soft glow of the stream, chain 1 its bright core, then the wavering strands
        mGhostStreamChain=scene.createBillboardChain(getName()+"_GhostStream");
        mGhostStreamChain->setNumberOfChains(2+GHOST_STREAM_STRANDS);mGhostStreamChain->setMaxChainElements(GHOST_STREAM_SEGMENTS+1);
        mGhostStreamChain->setMaterialName("GhostBeam");mGhostStreamChain->setCastShadows(false);mGhostStreamChain->setQueryFlags(0);
        mGhostStreamNode->attachObject(mGhostStreamChain);
        mGhostStreamMotes=scene.createBillboardSet(getName()+"_GhostStreamMotes",GHOST_STREAM_MOTES);
        mGhostStreamMotes->setMaterialName("GhostBeam");mGhostStreamMotes->setCastShadows(false);mGhostStreamMotes->setQueryFlags(0);
        for(size_t mote=0;mote<GHOST_STREAM_MOTES;++mote) mGhostStreamMotes->createBillboard(Ogre::Vector3::ZERO);
        mGhostStreamNode->attachObject(mGhostStreamMotes);
    }
    mGhostStreamNode->setVisible(true);
    mGhostStreamClock+=seconds*getGameMap()->getGameSpeedFactor();
    const Ogre::Vector3 end=mouth+Ogre::Vector3(0.0f,0.0f,GHOST_STREAM_DEPTH);
    const Ogre::Real density=static_cast<Ogre::Real>(stream.density);
    const double tau=2.0*Ogre::Math::PI;
    // Two directions across the stream for the wavering of the strands and the swirl of the motes
    Ogre::Vector3 up=end-opening;
    if(up.squaredLength()<1.0e-8f) up=Ogre::Vector3::UNIT_Z;
    up.normalise();
    const Ogre::Vector3 side=up.perpendicular();
    const Ogre::Vector3 across=up.crossProduct(side);
    for(size_t chain=0;chain<2+GHOST_STREAM_STRANDS;++chain)
    {
        mGhostStreamChain->clearChain(chain);
        const double phase=static_cast<double>(chain)*0.37;
        for(size_t i=0;i<=GHOST_STREAM_SEGMENTS;++i)
        {
            // Only the part between the tail and the head is there; it narrows from the trap up into the nozzle
            const double way=stream.tail+(stream.head-stream.tail)*static_cast<double>(i)/static_cast<double>(GHOST_STREAM_SEGMENTS);
            const Ogre::Real along=static_cast<Ogre::Real>(way);
            const Ogre::Real width=GHOST_STREAM_BASE_WIDTH+(GHOST_STREAM_TOP_WIDTH-GHOST_STREAM_BASE_WIDTH)*along;
            // Light runs up the stream in bands, the ends of the stream fade out softly
            const double pulse=0.5+0.5*std::sin(tau*(4.0*way-GHOST_STREAM_FLOW*mGhostStreamClock+phase));
            const double ends=std::min(1.0,std::min(static_cast<double>(i),static_cast<double>(GHOST_STREAM_SEGMENTS-i))/3.0);
            Ogre::Vector3 point=opening+(end-opening)*along;
            Ogre::ColourValue colour;
            Ogre::Real thickness;
            if(chain==0)
            {
                colour=Ogre::ColourValue(0.2f,1.0f,0.3f,static_cast<float>(0.7*(0.75+0.25*pulse)*ends)*density);
                thickness=width;
            }
            else if(chain==1)
            {
                colour=Ogre::ColourValue(0.45f,1.0f,0.5f,static_cast<float>(0.8*(0.6+0.4*pulse)*ends)*density);
                thickness=0.4f*width;
            }
            else
            {
                // Each strand runs on its own side of the stream, spread over its width, wavers there and carries its
                // own streaks of light upwards
                const double sway=std::sin(tau*(1.5*way-0.8*mGhostStreamClock+phase));
                const double turn=tau*static_cast<double>(chain-2)/static_cast<double>(GHOST_STREAM_STRANDS);
                const Ogre::Real offset=static_cast<Ogre::Real>(0.25+0.12*sway)*width;
                point+=(side*static_cast<Ogre::Real>(std::cos(turn))+across*static_cast<Ogre::Real>(std::sin(turn)))*offset;
                colour=Ogre::ColourValue(0.3f,1.0f,0.4f,static_cast<float>(0.9*pulse*pulse*ends)*density);
                thickness=0.22f*width;
            }
            mGhostStreamChain->addChainElement(chain,Ogre::BillboardChain::Element(point,thickness,0.5f,colour,Ogre::Quaternion::IDENTITY));
        }
    }
    // Motes rise along the stream in a slow swirl, each on its own place of the way; only those inside the stream shine
    for(size_t mote=0;mote<GHOST_STREAM_MOTES;++mote)
    {
        Ogre::Billboard* billboard=mGhostStreamMotes->getBillboard(static_cast<unsigned int>(mote));
        const double start=std::fmod(static_cast<double>(mote)*0.618034,1.0);
        const double way=std::fmod(start+GHOST_STREAM_MOTE_SPEED*mGhostStreamClock,1.0);
        if(way<stream.tail || way>stream.head)
        {
            billboard->setColour(Ogre::ColourValue(0.0f,0.0f,0.0f,0.0f));
            continue;
        }
        const Ogre::Real along=static_cast<Ogre::Real>(way);
        const Ogre::Real width=GHOST_STREAM_BASE_WIDTH+(GHOST_STREAM_TOP_WIDTH-GHOST_STREAM_BASE_WIDTH)*along;
        const double angle=tau*(static_cast<double>(mote)*0.381966+2.0*way);
        const Ogre::Real radius=0.3f*width;
        billboard->setPosition(opening+(end-opening)*along+(side*static_cast<Ogre::Real>(std::cos(angle))+
            across*static_cast<Ogre::Real>(std::sin(angle)))*radius);
        const Ogre::Real size=0.02f*(1.0f-0.4f*along);
        billboard->setDimensions(size,size);
        const double fade=std::min(1.0,std::min(way-stream.tail,stream.head-way)*12.0);
        billboard->setColour(Ogre::ColourValue(0.5f,1.0f,0.55f,static_cast<float>(fade)*density));
    }
}

void Creature::clearGhostHuntVisuals()
{
    if(getIsOnServerMap()) return;
    stopGhostPose();
    showGhostBoxEntity(*getGameMap(),mGhostHiddenBox,true);mGhostHiddenBox.clear();
    Ogre::SceneManager* scene=RenderManager::getSingleton().getSceneManager();
    if(!mGhostShrinkTarget.empty())
    {
        GhostEntity* ghost=static_cast<GhostEntity*>(getGameMap()->getEntityFromTypeAndName(GameEntityType::ghostEntity,mGhostShrinkTarget));
        if(ghost!=nullptr) ghost->setCaptureProgress(0.0);
        mGhostShrinkTarget.clear();
    }
    if(mGhostBoxNode!=nullptr)
    {
        while(mGhostBoxNode->numAttachedObjects()>0)
        {
            Ogre::MovableObject* object=mGhostBoxNode->getAttachedObject(static_cast<unsigned short>(0));
            mGhostBoxNode->detachObject(object);scene->destroyMovableObject(object);
        }
        scene->destroySceneNode(mGhostBoxNode);mGhostBoxNode=nullptr;
    }
    // The trap's pedal and its cable go with the trap
    if(mGhostPedalNode!=nullptr)
    {
        while(mGhostPedalNode->numAttachedObjects()>0)
        {
            Ogre::MovableObject* object=mGhostPedalNode->getAttachedObject(static_cast<unsigned short>(0));
            mGhostPedalNode->detachObject(object);scene->destroyMovableObject(object);
        }
        scene->destroySceneNode(mGhostPedalNode);mGhostPedalNode=nullptr;
    }
    if(mGhostTrapCable!=nullptr)
    {
        mGhostTrapCable->detachFromParent();scene->destroyManualObject(mGhostTrapCable);mGhostTrapCable=nullptr;
        scene->destroySceneNode(mGhostTrapCableNode);mGhostTrapCableNode=nullptr;
    }
    if(mGhostHeldBox!=nullptr)
    {
        // The box in the hand hangs on a bone of the creature entity, or on the fallback hand node.
        const std::string body=getOgreNamePrefix()+getName();
        if(mGhostHeldBox->isAttached() && mGhostHandNode==nullptr && scene->hasEntity(body))
            scene->getEntity(body)->detachObjectFromBone(mGhostHeldBox);
        else if(mGhostHandNode!=nullptr && mGhostHeldBox->isAttached())
            mGhostHandNode->detachObject(mGhostHeldBox);
        scene->destroyEntity(mGhostHeldBox);mGhostHeldBox=nullptr;
    }
    if(mGhostHandNode!=nullptr) { scene->destroySceneNode(mGhostHandNode);mGhostHandNode=nullptr; }
    if(mGhostCaptureGun!=nullptr)
    {
        // The cannon in the hand hangs on a bone of the creature entity, or on the fallback hand node.
        const std::string body=getOgreNamePrefix()+getName();
        if(mGhostCaptureGun->isAttached() && mGhostGunHandNode==nullptr && scene->hasEntity(body))
            scene->getEntity(body)->detachObjectFromBone(mGhostCaptureGun);
        else if(mGhostGunHandNode!=nullptr && mGhostCaptureGun->isAttached())
            mGhostGunHandNode->detachObject(mGhostCaptureGun);
        scene->destroyEntity(mGhostCaptureGun);mGhostCaptureGun=nullptr;mGhostCaptureGrip=nullptr;
    }
    mGhostCannonAim=Ogre::Vector3::ZERO;
    if(mGhostGunHandNode!=nullptr) { scene->destroySceneNode(mGhostGunHandNode);mGhostGunHandNode=nullptr; }
    // The hunter's own weapons come back as its combat look wants them.
    if(mGhostOwnWeaponsHidden) { CreatureCombatReactions::showWeaponsForClip(this);mGhostOwnWeaponsHidden=false; }
    mGhostCaptureShown=0.0;
    mGhostLidShown=0.0;
    mGhostTransferShown=0.0;
    mGhostDeliveryGhost.clear();mGhostDeliveryClock=0.0;
    // The hose from the pack to the cannon goes with the hunt (decision 894)
    if(mGhostHose!=nullptr) { mGhostHose->detachFromParent();scene->destroyManualObject(mGhostHose);mGhostHose=nullptr; }
    if(mGhostHoseNode!=nullptr)
    {
        for(size_t end=0;end<2;++end)
        {
            const std::string name=getName()+"_GhostHoseCoupling"+std::to_string(end);
            if(scene->hasEntity(name)) scene->destroyEntity(name);
        }
        mGhostHoseNode->removeAndDestroyAllChildren();
        scene->destroySceneNode(mGhostHoseNode);mGhostHoseNode=nullptr;
    }
    // The light of the open trap goes with the box
    if(mGhostTrapGlow!=nullptr) { scene->destroyBillboardSet(mGhostTrapGlow);mGhostTrapGlow=nullptr; }
    if(mGhostTrapCone!=nullptr) { scene->destroyBillboardChain(mGhostTrapCone);mGhostTrapCone=nullptr; }
    if(mGhostTrapNode!=nullptr) { scene->destroySceneNode(mGhostTrapNode);mGhostTrapNode=nullptr; }
    // The suction stream goes with the box
    if(mGhostStreamChain!=nullptr) { scene->destroyBillboardChain(mGhostStreamChain);mGhostStreamChain=nullptr; }
    if(mGhostStreamMotes!=nullptr) { scene->destroyBillboardSet(mGhostStreamMotes);mGhostStreamMotes=nullptr; }
    if(mGhostStreamNode!=nullptr) { scene->destroySceneNode(mGhostStreamNode);mGhostStreamNode=nullptr; }
    mGhostStreamClock=0.0;
    if(mGhostBeamSound!=0) { SoundEffectsManager::getSingleton().stopSpatialLoop(mGhostBeamSound);mGhostBeamSound=0; }
    if(mGhostBeamSparks!=nullptr) { scene->destroyParticleSystem(mGhostBeamSparks);mGhostBeamSparks=nullptr; }
    if(mGhostSparkNode!=nullptr) { scene->destroySceneNode(mGhostSparkNode);mGhostSparkNode=nullptr; }
    if(mGhostBeamImpact!=nullptr) { scene->destroyBillboardSet(mGhostBeamImpact);mGhostBeamImpact=nullptr; }
    if(mGhostBeamChain!=nullptr) { scene->destroyBillboardChain(mGhostBeamChain);mGhostBeamChain=nullptr; }
    if(mGhostBeamNode!=nullptr) { scene->destroySceneNode(mGhostBeamNode);mGhostBeamNode=nullptr; }
    if(mGhostBackpackNode!=nullptr)
    {
        // The holstered cannon hangs on a child node of the pack.
        if(mGhostPackGun!=nullptr)
        {
            if(mGhostPackGun->getParentSceneNode()!=nullptr) mGhostPackGun->getParentSceneNode()->detachObject(mGhostPackGun);
            scene->destroyEntity(mGhostPackGun);mGhostPackGun=nullptr;
        }
        mGhostBackpackNode->removeAndDestroyAllChildren();
        while(mGhostBackpackNode->numAttachedObjects()>0)
        {
            Ogre::MovableObject* object=mGhostBackpackNode->getAttachedObject(static_cast<unsigned short>(0));
            mGhostBackpackNode->detachObject(object);scene->destroyMovableObject(object);
        }
        scene->destroySceneNode(mGhostBackpackNode);mGhostBackpackNode=nullptr;
    }
}

//! \brief Keeps hunter equipment sized to the hunter, the backpack on the back, the box in the hand and the capture cannon
//! in the hand while beaming (in its holster on the pack otherwise), and starts capture effects at the cannon's emitter tip.
//! Stops the cannon clip and effects as soon as the ghost has visibly entered the trap (decision 1078).
//! The equipment meshes come from the ghost room package: without it the hunter shows no equipment.
void Creature::updateGhostHuntVisuals(double seconds)
{
    if(getIsOnServerMap() || getEntityNode()==nullptr) return;
    if(!mGhostBackpack || !RoomPackages::isRoomAvailable(RoomType::ghostRoom)) { clearGhostHuntVisuals();return; }
    Ogre::SceneManager* scene=RenderManager::getSingleton().getSceneManager();
    if(mGhostBackpackNode==nullptr)
    {
        Ogre::Entity* pack=scene->createEntity(getName()+"_GhostBackpack","GhostBackpack.mesh");
        pack->setQueryFlags(0);pack->setCastShadows(true);
        Ogre::Entity* creatureEntity=scene->getEntity(getOgreNamePrefix()+getName());
        const Ogre::AxisAlignedBox creatureBounds=creatureEntity->getBoundingBox();
        const Ogre::Real creatureHeight=creatureBounds.getSize().z;
        // Sized to the hunter (decision 791): the pack is 36 % of the hunter's height and sits between 38 % and 74 % of
        // it, whatever the size of the creature mesh; the creature's level growth applies through the entity node.
        const Ogre::AxisAlignedBox packBounds=pack->getMesh()->getBounds();
        const Ogre::Vector3 packSize=packBounds.getSize();
        const Ogre::Real fit=0.36f*creatureHeight/packSize.z;
        // Worn on the back (decision 733): creatures face the negative y axis of their node, so the back is +y. The
        // pack's straps sit on its +y side and turn half round to lie against the hunter's back. Since the owner
        // decision of 2026-11-28 the pack's back plate (GHOST_PACK_PLATE) lies on the rearmost point of the hunter's own
        // mesh behind it (the middle 60 % of the pack's width, over its height), without a gap and without the body
        // poking into it; without such a point on the rear of the body bounds, at most 12 % of the height behind the
        // centre, so wings or tails do not push it away.
        const Ogre::Real bottom=0.38f*creatureHeight;
        const Ogre::Real back=ghostMeshBackY(creatureEntity->getMesh(),0.3f*fit*packSize.x,bottom+0.05f*fit*packSize.z,
            bottom+0.95f*fit*packSize.z,0.1f*creatureHeight,std::min(creatureBounds.getMaximum().y,0.12f*creatureHeight),
            mGhostPackContacts);
        mGhostPackPlate=fit*(packBounds.getMinimum().y+GHOST_PACK_PLATE*packSize.y);
        mGhostBackpackNode=getEntityNode()->createChildSceneNode(getName()+"_GhostPackNode",
            Ogre::Vector3(0.0f,back+fit*(packBounds.getMinimum().y+GHOST_PACK_PLATE*packSize.y),bottom),
            Ogre::Quaternion(Ogre::Degree(180.0f),Ogre::Vector3::UNIT_Z));
        mGhostBackpackNode->setScale(Ogre::Vector3(fit,fit,fit));
        mGhostBackpackNode->attachObject(pack);
        // The capture cannon waits upright in the holster cup on the pack's side, at the end of the pack's hose: its rear
        // end where the docked wand of the approved gear stands (0.108 of the pack's width from its holster side, 0.068
        // of its depth from the outer face, 0.24 of its height), as long as 0.89 of the pack's height.
        mGhostPackGun=scene->createEntity(getName()+"_GhostPackGun","GhostCaptureGun.mesh");
        mGhostPackGun->setQueryFlags(0);mGhostPackGun->setCastShadows(true);
        const Ogre::Real holster=0.89f*packSize.z/mGhostPackGun->getMesh()->getBounds().getSize().z;
        Ogre::SceneNode* holsterNode=mGhostBackpackNode->createChildSceneNode(getName()+"_GhostHolsterNode",
            Ogre::Vector3(packBounds.getMinimum().x+0.108f*packSize.x,packBounds.getMinimum().y+0.068f*packSize.y,0.24f*packSize.z));
        holsterNode->setScale(Ogre::Vector3(holster,holster,holster));
        holsterNode->attachObject(mGhostPackGun);
        // The pack is strapped to the chest bone (owner decision of 2026-11-28: it lies on the back in every clip, the
        // straps over the shoulders): the place above is its place in the binding pose, kept as an offset in the frame
        // of that bone; below, the node follows the bone every frame, so the pack bends and turns with the torso
        mGhostPackBone.clear();
        if(creatureEntity->hasSkeleton())
        {
            const char* names[]={"Spine","Spine1","Chest","spine","chest","Spine01","Spine02"};
            for(const char* name : names)
                if(creatureEntity->getSkeleton()->hasBone(name)) { mGhostPackBone=name;break; }
        }
        // The waypoint of the cable bundle while the cannon is in the hand (owner review of 2026-11-28): beside the hip
        // on the side of the pack's port, GHOST_BUNDLE_HIP_CLEARANCE of the height outside the hunter's own mesh at the
        // hip bone's height, kept in the frame of the hip bone, so the bundle runs round the body, not through it
        mGhostHipBone.clear();
        if(creatureEntity->hasSkeleton())
        {
            const char* hips[]={"Hips","hips","Pelvis","pelvis"};
            for(const char* name : hips)
                if(creatureEntity->getSkeleton()->hasBone(name)) { mGhostHipBone=name;break; }
        }
        if(!mGhostHipBone.empty())
        {
            const Ogre::Bone* hip=creatureEntity->getSkeleton()->getBone(mGhostHipBone);
            const Ogre::Vector3 hipPlace=-hip->_getBindingPoseInversePosition();
            const Ogre::Vector3 portPlace=mGhostBackpackNode->getPosition()+mGhostBackpackNode->getOrientation()*
                (Ogre::Vector3(packBounds.getMinimum().x+0.727f*packSize.x,packBounds.getMinimum().y+0.103f*packSize.y,
                packBounds.getMinimum().z+0.16f*packSize.z)*fit);
            const Ogre::Real sign=portPlace.x<0.0f?-1.0f:1.0f;
            const Ogre::Real reach=ghostMeshSideReach(creatureEntity->getMesh(),sign,hipPlace.z-0.08f*creatureHeight,
                hipPlace.z+0.08f*creatureHeight);
            const Ogre::Vector3 waypoint(sign*(reach+GHOST_BUNDLE_HIP_CLEARANCE*creatureHeight),hipPlace.y,hipPlace.z);
            mGhostHipOffset=hip->_getBindingPoseInverseOrientation()*(waypoint+hip->_getBindingPoseInversePosition());
        }
        if(!mGhostPackBone.empty())
        {
            const Ogre::Bone* bone=creatureEntity->getSkeleton()->getBone(mGhostPackBone);
            mGhostPackBoneTurn=bone->_getBindingPoseInverseOrientation()*mGhostBackpackNode->getOrientation();
            mGhostPackBoneOffset=bone->_getBindingPoseInverseOrientation()*
                (mGhostBackpackNode->getPosition()+bone->_getBindingPoseInversePosition());
        }
    }
    // The pack follows its chest bone in every clip (a hunter entity built anew has its own skeleton, looked up by name)
    if(!mGhostPackBone.empty() && scene->hasEntity(getOgreNamePrefix()+getName()))
    {
        Ogre::Entity* wearer=scene->getEntity(getOgreNamePrefix()+getName());
        if(wearer->hasSkeleton() && wearer->getSkeleton()->hasBone(mGhostPackBone))
        {
            Ogre::Skeleton* skeleton=wearer->getSkeleton();
            const Ogre::Bone* bone=skeleton->getBone(mGhostPackBone);
            Ogre::Vector3 position=bone->_getDerivedPosition()+bone->_getDerivedOrientation()*mGhostPackBoneOffset;
            const Ogre::Quaternion turn=bone->_getDerivedOrientation()*mGhostPackBoneTurn;
            // The back bends over several bones: the points of the back behind the plate are skinned as the clip poses
            // them and the pack moves along its inward axis until the nearest one touches the plate, so there is no
            // gap and the body never pokes into the pack
            if(!mGhostPackContacts.empty())
            {
                const Ogre::Vector3 inward=turn*Ogre::Vector3::UNIT_Y;
                const Ogre::Vector3 plate=position+inward*mGhostPackPlate;
                std::map<unsigned short,Ogre::Affine3> offsets;
                Ogre::Real nearest=Ogre::Math::POS_INFINITY;
                for(const GhostPackContact& contact : mGhostPackContacts)
                {
                    Ogre::Vector3 posed=Ogre::Vector3::ZERO;
                    for(const std::pair<unsigned short,float>& weight : contact.mBones)
                    {
                        if(weight.first>=skeleton->getNumBones()) continue;
                        std::map<unsigned short,Ogre::Affine3>::iterator found=offsets.find(weight.first);
                        if(found==offsets.end())
                        {
                            Ogre::Affine3 offset;
                            skeleton->getBone(weight.first)->_getOffsetTransform(offset);
                            found=offsets.insert(std::make_pair(weight.first,offset)).first;
                        }
                        posed+=(found->second*contact.mPosition)*weight.second;
                    }
                    nearest=std::min(nearest,(posed-plate).dotProduct(inward));
                }
                if(nearest<Ogre::Math::POS_INFINITY) position+=inward*nearest;
            }
            mGhostBackpackNode->setPosition(position);
            mGhostBackpackNode->setOrientation(turn);
        }
    }
    if(!mGhostShrinkTarget.empty() && mGhostShrinkTarget!=mGhostThrowTarget)
    {
        GhostEntity* previous=static_cast<GhostEntity*>(getGameMap()->getEntityFromTypeAndName(GameEntityType::ghostEntity,mGhostShrinkTarget));
        if(previous!=nullptr) previous->setCaptureProgress(0.0);
        mGhostShrinkTarget.clear();
    }
    // The carried box sits in the hunter's hand: it hangs on the free hand bone and follows every arm movement.
    if(!scene->hasEntity(getOgreNamePrefix()+getName())) return;
    Ogre::Entity* body=scene->getEntity(getOgreNamePrefix()+getName());
    if(mGhostHeldBox==nullptr)
    {
        mGhostHeldBox=scene->createEntity(getName()+"_HeldGhostBox","GhostBox.mesh");
        mGhostHeldBox->setQueryFlags(0);mGhostHeldBox->setCastShadows(true);
    }
    if(!mGhostHeldBox->isAttached())
    {
        const std::string bone=ghostBoxHandBone(body->hasSkeleton()?body->getSkeleton():nullptr,getWeaponL()==nullptr);
        if(!bone.empty())
        {
            // Same grip as the tavern mug: the box stands upright in the palm of the hand bone. Its up axis runs
            // along the bone, so the half box height along the bone puts the box middle into the palm.
            Ogre::Quaternion grip;grip.FromAngleAxis(Ogre::Degree(-90.0),Ogre::Vector3::UNIT_X);
            const Ogre::Real boxHeight=mGhostHeldBox->getMesh()->getBounds().getSize().z;
            Ogre::TagPoint* palm=body->attachObjectToBone(bone,mGhostHeldBox,grip,Ogre::Vector3(0.0f,-0.5f*boxHeight,0.0f));
            // The hand-sized mesh keeps its size: a scaled rig bone must not blow it up, only the creature's own
            // level growth applies, the same as for its body.
            palm->setInheritScale(false);
        }
        else
        {
            // A creature without hand bones holds the box in front of its body at hand height, still moving with it.
            const Ogre::Real height=body->getBoundingBox().getSize().z;
            if(mGhostHandNode==nullptr)
                mGhostHandNode=getEntityNode()->createChildSceneNode(getName()+"_GhostHandNode",Ogre::Vector3(0.22f,0.28f,0.42f*height));
            mGhostHandNode->attachObject(mGhostHeldBox);
        }
    }
    mGhostHeldBox->setVisible(mGhostBoxMode==2);
    // The capture cannon (GHOSTS-PLAN D20, decision 791): every hunter, also one without a weapon of its own, holds it
    // while the beam is on; then it takes the place of the hunter's own weapons. Otherwise it waits in its holster.
    GameEntity* target=mGhostBeamTarget.empty()?nullptr:getGameMap()->getEntityFromTypeAndName(GameEntityType::ghostEntity,mGhostBeamTarget);
    // The client sees the ghost enter the trap before the server beam timer ends. Lower the cannon and stop its
    // clip at that visible boundary (decision 1078), keeping the accepted throw, pull and snap clocks unchanged.
    const bool beaming=target!=nullptr && mGhostBoxMode==3 && ghostAboveTrap(scene,*target);
    if(!beaming && getAnimationStateName()==EntityAnimation::beam_anim)
        setAnimationState(EntityAnimation::idle_anim,true,Ogre::Vector3::ZERO,false);
    if(mGhostCaptureGun==nullptr)
    {
        mGhostCaptureGun=scene->createEntity(getName()+"_GhostCaptureGun","GhostCaptureGun.mesh");
        mGhostCaptureGun->setQueryFlags(0);mGhostCaptureGun->setCastShadows(true);
        // The cannon is 30 % of the hunter's height in every hand; only the creature's level growth applies.
        const Ogre::Real height=body->getBoundingBox().getSize().z;
        const Ogre::Real scale=0.30f*height/mGhostCaptureGun->getMesh()->getBounds().getSize().z;
        const std::string bone=ghostCannonHandBone(body->hasSkeleton()?body->getSkeleton():nullptr);
        if(!bone.empty())
        {
            // The weapon mount of the game (RenderManager::getWeaponMount): -90 degrees about x puts the barrel, authored
            // along +z with the grip at the origin, along the hand bone like a sword blade.
            Ogre::Quaternion mount;mount.FromAngleAxis(Ogre::Degree(-90.0),Ogre::Vector3::UNIT_X);
            Ogre::TagPoint* grip=body->attachObjectToBone(bone,mGhostCaptureGun,mount,Ogre::Vector3::ZERO);
            grip->setInheritScale(false);
            grip->setScale(Ogre::Vector3(scale,scale,scale));
            // The pistol grip in the fist (owner review of 2026-11-28), not the wand's rear end
            grip->setPosition(-(mount*(ghostCannonGrip(*mGhostCaptureGun)*scale)));
            mGhostCaptureGrip=grip;
        }
        else
        {
            // A creature without hand bones holds the cannon in front of its body at chest height, aimed forward (-y).
            mGhostGunHandNode=getEntityNode()->createChildSceneNode(getName()+"_GhostGunHandNode",
                Ogre::Vector3(0.15f*height,-0.2f*height,0.45f*height),Ogre::Quaternion(Ogre::Degree(90.0f),Ogre::Vector3::UNIT_X));
            mGhostGunHandNode->setScale(Ogre::Vector3(scale,scale,scale));
            mGhostGunHandNode->attachObject(mGhostCaptureGun);
        }
    }
    mGhostCaptureGun->setVisible(beaming);
    if(mGhostPackGun!=nullptr) mGhostPackGun->setVisible(!beaming);
    // Decision 894: the cannon points at the ghost for the whole beam step, whatever the Beam clip does with the hand;
    // decision 998: smoothly and within a natural pitch, never into the floor. The next beam starts afresh.
    if(beaming) aimGhostCannon(*body,*mGhostCaptureGun,mGhostCaptureGrip,mGhostGunHandNode,
        ghostCannonHandBone(body->hasSkeleton()?body->getSkeleton():nullptr),ghostBeamAimPoint(scene,*target),
        mGhostCannonAim,seconds*getGameMap()->getGameSpeedFactor());
    else mGhostCannonAim=Ogre::Vector3::ZERO;
    // Decision 894: the flexible hose runs from the port on the pack to the rear end of the cannon, in its holster or in
    // the hand, and follows both; since the owner decision of 2026-11-28 it is the flat bundle of four coloured cables
    // with brass clamps of the approved gear template (shapeGhostCableBundle). The port is the round cable outlet at the
    // lower corner of the pack's outer face opposite the holster (0.727 of the width, 0.103 of the depth, 0.16 of the
    // height); the bundle leaves it outward.
    Ogre::Entity* hoseGun=beaming?mGhostCaptureGun:mGhostPackGun;
    if(hoseGun!=nullptr && mGhostBackpackNode!=nullptr && scene->hasEntity(getName()+"_GhostBackpack"))
    {
        if(mGhostHose==nullptr)
        {
            mGhostHose=scene->createManualObject(getName()+"_GhostHose");
            mGhostHose->setDynamic(true);mGhostHose->setCastShadows(false);mGhostHose->setQueryFlags(0);
            mGhostHoseNode=scene->getRootSceneNode()->createChildSceneNode(getName()+"_GhostHoseNode");
            mGhostHoseNode->attachObject(mGhostHose);
            for(size_t end=0;end<2;++end)
            {
                const std::string name=getName()+"_GhostHoseCoupling"+std::to_string(end);
                Ogre::Entity* coupling=scene->createEntity(name,"GhostHoseCoupling.mesh");
                // Knurled brass like the wand's coupling in the approved gear template (owner decision of 2026-11-28)
                coupling->setMaterialName("GhostCableCoupling","Graphics");
                coupling->setCastShadows(false);coupling->setQueryFlags(0);
                mGhostHoseNode->createChildSceneNode(name+"Node")->attachObject(coupling);
            }
        }
        const Ogre::AxisAlignedBox packBounds=scene->getEntity(getName()+"_GhostBackpack")->getMesh()->getBounds();
        const Ogre::Vector3 port=mGhostBackpackNode->_getFullTransform()*Ogre::Vector3(packBounds.getMinimum().x+0.727f*packBounds.getSize().x,
            packBounds.getMinimum().y+0.103f*packBounds.getSize().y,packBounds.getMinimum().z+0.16f*packBounds.getSize().z);
        const Ogre::Vector3 portOut=mGhostBackpackNode->_getDerivedOrientation()*Ogre::Vector3::NEGATIVE_UNIT_Y;
        const Ogre::AxisAlignedBox gunBounds=hoseGun->getMesh()->getBounds();
        const Ogre::Matrix4 gunTransform=hoseGun->_getParentNodeFullTransform();
        // The bundle enters the wand at the end of its rear stock, behind the fist (the template: into the wand's lower end)
        const Ogre::Vector3 rear=gunTransform*Ogre::Vector3(gunBounds.getCenter().x,
            gunBounds.getMinimum().y+GHOST_CANNON_STOCK*gunBounds.getSize().y,gunBounds.getMinimum().z);
        const Ogre::Vector3 barrel=gunTransform*Ogre::Vector3::UNIT_Z-gunTransform*Ogre::Vector3::ZERO;
        const Ogre::Real radius=0.025f*body->getBoundingBox().getSize().z*getEntityNode()->_getDerivedScale().z;
        const Ogre::Vector3 rearOut=barrel.squaredLength()>1.0e-8f?-barrel.normalisedCopy():Ogre::Vector3::NEGATIVE_UNIT_Z;
        // With the cannon in the hand the bundle passes the hip outside the body (its waypoint follows the hip bone)
        Ogre::Vector3 waypoint=Ogre::Vector3::ZERO;
        const Ogre::Vector3* via=nullptr;
        if(beaming && !mGhostHipBone.empty() && body->hasSkeleton() && body->getSkeleton()->hasBone(mGhostHipBone))
        {
            const Ogre::Bone* hip=body->getSkeleton()->getBone(mGhostHipBone);
            waypoint=getEntityNode()->_getFullTransform()*(hip->_getDerivedPosition()+hip->_getDerivedOrientation()*mGhostHipOffset);
            via=&waypoint;
        }
        // The flat bundle turns its face to the camera
        Ogre::Viewport* viewport=RenderManager::getSingleton().getViewport();
        const Ogre::Vector3 view=viewport!=nullptr && viewport->getCamera()!=nullptr?
            viewport->getCamera()->getDerivedDirection():Ogre::Vector3::ZERO;
        Ogre::Vector3 portEnd,rearEnd;
        shapeGhostCableBundle(*mGhostHose,port,portOut,rear,rearOut,radius,via,view,portEnd,rearEnd);
        // The couplings sit on both ends, along the bundle's own ends (decision 936)
        for(size_t end=0;end<2;++end)
        {
            Ogre::SceneNode* coupling=scene->getSceneNode(getName()+"_GhostHoseCoupling"+std::to_string(end)+"Node");
            const Ogre::Vector3 direction=end==0?portEnd:rearEnd;
            coupling->setPosition(end==0?port:rear);
            coupling->setOrientation(Ogre::Vector3::UNIT_Z.getRotationTo(direction));
            coupling->setScale(Ogre::Vector3::UNIT_SCALE*(GHOST_BUNDLE_COUPLING*radius));
        }
    }
    if(beaming) { setGhostHunterWeaponsVisible(scene,*this,false);mGhostOwnWeaponsHidden=true; }
    else if(mGhostOwnWeaponsHidden) { CreatureCombatReactions::showWeaponsForClip(this);mGhostOwnWeaponsHidden=false; }
    // The thrown box leaves from the hand it was held in.
    const Ogre::Vector3 hand=mGhostHeldBox->getWorldBoundingBox(true).getCenter();
    // Where and how the trap in the hand stands this frame (also while it is hidden): the pick-up ends in it and the
    // put-in starts from it, so the trap changes between hand and floor or seat without a jump (decision 936)
    const Ogre::Vector3 heldOrigin=mGhostHeldBox->_getParentNodeFullTransform()*Ogre::Vector3::ZERO;
    // (a tag point on a hand bone already includes the turn of the hunter's node)
    const Ogre::Quaternion heldTurn=mGhostHeldBox->getParentNode()==nullptr?Ogre::Quaternion::IDENTITY:
        mGhostHeldBox->getParentNode()->_getDerivedOrientation();
    const Ogre::Real boxHeight=mGhostHeldBox->getMesh()->getBounds().getSize().z*getEntityNode()->getScale().z;
    // The generated pose of this frame (decision 936): none, the pick-up (7) or the put-in (5), its weight and target
    uint32_t poseMode=0;Ogre::Real poseWeight=0.0f;Ogre::Vector3 poseTarget=Ogre::Vector3::ZERO;
    Ogre::Quaternion boxTurn=Ogre::Quaternion::IDENTITY;
    // The box also stands shut in the delivery device beside the hunter at the cauldron during the transfer (5,
    // decisions 845 and 865), lies shut under the caught ghost until it is picked up (6, decision 865) and comes off
    // the floor into the hand of the bending hunter (7, decision 936).
    const bool lyingBox=mGhostBoxMode==1 || mGhostBoxMode==3 || mGhostBoxMode==4 || mGhostBoxMode==5 || mGhostBoxMode==6 || mGhostBoxMode==7;
    if(mGhostBoxMode!=5)
    {
        // The delivery is over (or not begun): the next delivery starts with its put-in
        mGhostTransferShown=0.0;
        mGhostDeliveryGhost.clear();mGhostDeliveryClock=0.0;
        mGhostFlowGhost.clear();mGhostFlowClock=0.0;mGhostFlowCorrection=0.0;mGhostFlowSeen=-1.0;
    }
    // The client clock of the pick-up, advanced every frame; it starts at the share the server has already done (0 for
    // a fresh pick-up, more after loading a game in the middle of it, decision 936)
    if(mGhostBoxMode==7)
    {
        if(mGhostPoseClock<0.0) mGhostPoseClock=mGhostThrowTurns*ConfigManager::getSingleton().getRoomConfigDouble("GhostPickUpSeconds");
        else mGhostPoseClock+=seconds*getGameMap()->getGameSpeedFactor();
    }
    else mGhostPoseClock=-1.0;
    if(lyingBox && mGhostBoxNode==nullptr)
    {
        Ogre::Entity* box=scene->createEntity(getName()+"_ThrownGhostBox","GhostBox.mesh");
        box->setQueryFlags(0);box->setCastShadows(true);
        mGhostBoxNode=scene->getRootSceneNode()->createChildSceneNode(getName()+"_ThrownGhostBoxNode");mGhostBoxNode->attachObject(box);
    }
    // The thrown and lying box keeps the size it had in the hand (mesh size times the hunter's level growth).
    if(mGhostBoxNode!=nullptr) mGhostBoxNode->setScale(getEntityNode()->getScale());
    // How far the trap is open and how bright its light shines this frame (decisions 801 and 806)
    double lidTarget=0.0,trapLight=0.0;
    // The share of the suction into the cauldron shown this frame, below 0 while there is none
    double suction=-1.0;
    const ConfigManager& config=ConfigManager::getSingleton();
    if(mGhostBoxNode!=nullptr)
    {
        mGhostBoxNode->setVisible(lyingBox);
        // no trap on the floor, no pedal and cable (they are shown again below while it lies there for the catch)
        updateGhostTrapCable(*scene,false);
        GhostEntity* ghost=static_cast<GhostEntity*>(getGameMap()->getEntityFromTypeAndName(GameEntityType::ghostEntity,mGhostThrowTarget));
        // Decision 936 point 2, state 8: the hunter lifts a previously dropped lying box (GhostBoxEntity) from the floor.
        // Its own mesh is hidden while his trap shows the lift from the place where it lay; once the server has taken
        // it away the lift goes on from that place, and an interrupted lift shows the lying box again.
        bool droppedBox=false;
        if(mGhostBoxMode==7 && ghost==nullptr)
        {
            GameEntity* dropped=getGameMap()->getEntityFromTypeAndName(GameEntityType::ghostBoxEntity,mGhostThrowTarget);
            if(dropped!=nullptr)
            {
                if(mGhostHiddenBox!=dropped->getName()) { showGhostBoxEntity(*getGameMap(),mGhostHiddenBox,true);mGhostHiddenBox=dropped->getName(); }
                mGhostPickFloor=dropped->getPosition();
                if(dropped->getEntityNode()!=nullptr) dropped->getEntityNode()->setVisible(false);
            }
            droppedBox=!mGhostHiddenBox.empty();
        }
        else if(!mGhostHiddenBox.empty()) { showGhostBoxEntity(*getGameMap(),mGhostHiddenBox,true);mGhostHiddenBox.clear(); }
        if(mGhostBoxMode==7 && ghost==nullptr && !droppedBox) mGhostBoxNode->setVisible(false);
        if((ghost!=nullptr || droppedBox) && lyingBox)
        {
            // The box lands on the floor under the ghost, never in the air; a dropped box starts where it lies.
            const Ogre::Vector3 floor=ghost==nullptr?mGhostPickFloor:Ogre::Vector3(ghost->getPosition().x,ghost->getPosition().y,0.0f);
            Ogre::Vector3 position=floor;
            if(mGhostBoxMode==1)
            {
                mGhostThrowClientTurns+=seconds*ODApplication::turnsPerSecond*getGameMap()->getGameSpeedFactor();
                const double duration=config.getRoomConfigDouble("GhostBoxThrowSeconds")*ODApplication::turnsPerSecond;
                const float progress=static_cast<float>(std::min(1.0,mGhostThrowClientTurns/duration));
                position=hand+(floor-hand)*progress;
                position.z+=4.0f*progress*(1.0f-progress)*0.5f;
                mGhostCaptureShown=0.0;
                // The lid stays shut in flight
                mGhostLidShown=0.0;
            }
            else if(mGhostBoxMode==4)
            {
                // The box snaps shut over the fully pulled-in ghost for GhostBoxSnapSeconds: the lid slams down within
                // GhostLidSnapSeconds with the bang, a hard jolt, then it rocks and settles until the catch is complete;
                // the light of the trap fades within GhostTrapFadeSeconds.
                mGhostThrowClientTurns+=seconds*ODApplication::turnsPerSecond*getGameMap()->getGameSpeedFactor();
                const double duration=config.getRoomConfigDouble("GhostBoxSnapSeconds")*ODApplication::turnsPerSecond;
                const float progress=static_cast<float>(std::min(1.0,mGhostThrowClientTurns/duration));
                const double snapped=mGhostThrowClientTurns/ODApplication::turnsPerSecond;
                mGhostLidShown=std::max(0.0,1.0-snapped/config.getRoomConfigDouble("GhostLidSnapSeconds"));
                lidTarget=mGhostLidShown;
                trapLight=std::max(0.0,1.0-snapped/config.getRoomConfigDouble("GhostTrapFadeSeconds"));
                const float settle=(1.0f-progress)*(1.0f-progress);
                const float rock=settle*std::sin(progress*6.0f*Ogre::Math::PI);
                position.z+=0.08f*settle*std::fabs(std::sin(progress*4.0f*Ogre::Math::PI));
                Ogre::Vector3 squash=getEntityNode()->getScale();
                squash.z*=1.0f-0.3f*settle*std::fabs(rock);
                mGhostBoxNode->setScale(squash);
                mGhostBoxNode->setOrientation(Ogre::Quaternion(Ogre::Radian(0.25f*rock),Ogre::Vector3::UNIT_Y));
                mGhostCaptureShown=1.0;
            }
            else if(mGhostBoxMode==5)
            {
                // Decision 894: the hunter stands on his place at the cauldron. The trap seat on the cauldron's rim
                // (RoomGhostRoom::getTrapSocketPosition) lies within reach of his hand, where the server keeps the
                // ghost. Over the first GhostPutInSeconds the hunter reaches out with the shut trap and sets it down onto
                // the seat by hand (decision 936 point 3: his generated reach pose, the trap leaves his hand only near the
                // seat and comes down onto it from above, eased, bottom on the seat); then the trap opens on the shelf,
                // the ghost stays inside and the content of the trap is drawn straight up out of it into the suction
                // nozzle as a green stream (updateGhostSuctionStream) until the trap is empty, and the trap shuts again
                // (owner decisions of 2026-11-28); the glow of the seat shines. The whole delivery of one
                // ghost is the transfer time, GhostTransferSeconds times the CatchTime research (20, 16, 13.3 s).
                // Further ghosts of the pack follow without a new put-in.
                const Ogre::Vector3 seat=ghost->getPosition();
                const double putIn=config.getRoomConfigDouble("GhostPutInSeconds");
                const double transferSeconds=SkillManager::getResearchValue(getSeat(),SkillType::roomGhostRoom,
                    config.getRoomConfigDouble("GhostTransferSeconds"),"CatchTime");
                const double frame=seconds*getGameMap()->getGameSpeedFactor();
                if(mGhostDeliveryGhost.empty())
                {
                    // A new delivery. One that is already past its put-in (a loaded game, a keeper who looks on late)
                    // finds the trap in the seat.
                    mGhostDeliveryGhost=mGhostThrowTarget;
                    mGhostDeliveryClock=mGhostThrowTurns*transferSeconds>=putIn?putIn:0.0;
                    mGhostDeliveryMouth=ghostCauldronMouthNear(*getGameMap(),seat);
                }
                else mGhostDeliveryClock+=frame;
                const double placed=putIn>0.0?std::max(0.0,std::min(1.0,mGhostDeliveryClock/putIn)):1.0;
                const float inserted=static_cast<float>(placed);
                // The trap stays in the hand while the arm reaches out, then goes on one curve from the hand over a point
                // just above the seat down onto it (a quadratic curve, eased: no jump, no stop on the way)
                const float release=static_cast<float>(ghostEase(0.3,0.62,placed));
                const Ogre::Vector3 above=seat+Ogre::Vector3(0.0f,0.0f,0.08f);
                position=heldOrigin*((1.0f-release)*(1.0f-release))+above*(2.0f*(1.0f-release)*release)+seat*(release*release);
                boxTurn=Ogre::Quaternion::Slerp(release,heldTurn,Ogre::Quaternion::IDENTITY,true);
                if(placed<1.0)
                {
                    poseMode=5;poseWeight=ghostPoseWeight(placed,0.35,0.6);
                    poseTarget=seat+Ogre::Vector3(0.0f,0.0f,0.5f*boxHeight);
                }
                // Decision 936 point 4: the flow runs on a client clock advanced every frame, the server's share (sent
                // 1.4 times a second) only corrects it gently; a new ghost of the pack starts its own clock at 0.
                const double serverSeconds=mGhostThrowTurns*transferSeconds;
                if(mGhostFlowGhost!=mGhostThrowTarget)
                {
                    mGhostFlowGhost=mGhostThrowTarget;mGhostFlowClock=serverSeconds;
                    mGhostFlowCorrection=0.0;mGhostFlowSeen=mGhostThrowTurns;mGhostTransferShown=0.0;
                }
                else
                {
                    mGhostFlowClock+=frame;
                    if(mGhostThrowTurns!=mGhostFlowSeen)
                    {
                        mGhostFlowSeen=mGhostThrowTurns;
                        const double error=serverSeconds-mGhostFlowClock;
                        if(std::fabs(error)>1.5) { mGhostFlowClock=serverSeconds;mGhostFlowCorrection=0.0; }
                        else mGhostFlowCorrection=error;
                    }
                    // At most half the speed of time is added or taken away, so the ghost never stops or turns back
                    const double step=std::max(-0.5*frame,std::min(0.5*frame,mGhostFlowCorrection*std::min(1.0,seconds)));
                    mGhostFlowClock+=step;mGhostFlowCorrection-=step;
                }
                // Only the ghost that came first waits for the put-in; its flow takes the rest of the transfer time.
                double share=transferSeconds>0.0?mGhostFlowClock/transferSeconds:1.0;
                if(mGhostThrowTarget==mGhostDeliveryGhost && transferSeconds>putIn)
                    share=(mGhostFlowClock-putIn)/(transferSeconds-putIn);
                if(inserted<1.0f) share=0.0;
                mGhostTransferShown=std::max(mGhostTransferShown,std::max(0.0,std::min(1.0,share)));
                // At the cauldron the trap opens for each ghost and shuts after it (owner decision of 2026-11-28, in place
                // of decision 865's shut trap there; caught traps elsewhere stay shut), with the lid clip of the catch;
                // the glow of the seat shines while the ghost flows
                mGhostLidShown=inserted>=1.0f?GhostTransferPath::lid(mGhostTransferShown):0.0;
                lidTarget=mGhostLidShown;
                trapLight=inserted>=1.0f?1.0:0.0;
                mGhostCaptureShown=0.0;
                // The ghost stays in the trap: while the flaps are open its content is drawn up into the nozzle as the
                // green stream (owner decision of 2026-11-28), from the trap's opening to the nozzle's mouth
                if(inserted>=1.0f) suction=mGhostTransferShown;
            }
            else if(mGhostBoxMode==7)
            {
                // Decision 936 point 2: the hunter stands before the shut trap and bends down to it (his generated
                // pick-up pose, GhostPickUpSeconds); while his hands are down at it the trap comes off the floor into
                // his hand, then he straightens up with it. At the end it is the trap in his hand (mode 2), in the same
                // place and turn.
                const double pickUp=config.getRoomConfigDouble("GhostPickUpSeconds");
                const double lifted=pickUp>0.0?std::min(1.0,mGhostPoseClock/pickUp):1.0;
                const float grip=static_cast<float>(ghostEase(0.38,0.52,lifted));
                position=floor+(heldOrigin-floor)*grip;
                boxTurn=Ogre::Quaternion::Slerp(grip,Ogre::Quaternion::IDENTITY,heldTurn,true);
                poseMode=7;poseWeight=ghostPoseWeight(lifted,0.4,0.6);
                poseTarget=floor+Ogre::Vector3(0.0f,0.0f,0.5f*boxHeight);
                mGhostLidShown=0.0;
                mGhostCaptureShown=1.0;
            }
            else if(mGhostBoxMode==6)
            {
                // The trap snapped shut over the caught ghost lies shut under it until the hunter picks it up and stays
                // shut from now on (decision 865): no lid opening, no light, the ghost is inside.
                mGhostLidShown=0.0;
                mGhostCaptureShown=1.0;
            }
            else
            {
                // The beam weakens the ghost to half its size, then the open trap pulls it down into its opening
                // (GhostEntity::updateLook). The lid opens at the start of the beam step within GhostLidOpenSeconds and
                // stays open while the ghost is pulled in; the trap shines as far as it is open. The beam lasts as long
                // as on the server: GhostBeamSeconds times the CatchTime research divided by the hunter efficiency
                // (decisions 855, 857).
                const double beamed=mGhostThrowTurns*CreatureActionHuntGhost::getBeamSeconds(*this);
                const double beamSeconds=CreatureActionHuntGhost::getBeamSeconds(*this);
                const double lidOpen=config.getRoomConfigDouble("GhostLidOpenSeconds");
                lidTarget=std::min(1.0,beamed/config.getRoomConfigDouble("GhostLidOpenSeconds"));
                mGhostLidShown+=(lidTarget-mGhostLidShown)*std::min(1.0,seconds*12.0);
                trapLight=mGhostLidShown;
                // Decision 865: the trap opens first, only then is the ghost pulled in. Until the lid is fully open the
                // ghost keeps its size and height; the shrink and the pull take the rest of the beam step, so the ghost
                // is fully inside when the step ends and the lid snaps shut. The share follows smoothly.
                const double pulled=beamSeconds>lidOpen?std::max(0.0,(beamed-lidOpen)/(beamSeconds-lidOpen)):mGhostThrowTurns;
                mGhostCaptureShown+=(pulled-mGhostCaptureShown)*std::min(1.0,seconds*6.0);
            }
            // Only the snap rocks the box; thrown, lying and delivered boxes stand upright (the seat takes the trap as it is).
            if(mGhostBoxMode!=4) mGhostBoxNode->setOrientation(boxTurn);
            mGhostBoxNode->setPosition(position);
            if(ghost!=nullptr)
            {
                ghost->setCaptureProgress(mGhostCaptureShown);mGhostShrinkTarget=mGhostThrowTarget;
            }
            // The trap's cable (owner decision of 2026-11-28): while the trap lies on the floor for the catch - the beam,
            // the snap, lying shut and the pick-up - its foot pedal lies at the hunter's feet and the cable runs from the
            // trap to it, as long as the distance is
            updateGhostTrapCable(*scene,mGhostBoxMode==3 || mGhostBoxMode==4 || mGhostBoxMode==6 || mGhostBoxMode==7);
            // The hinged lid of the box mesh turns open on its "Open" clip: 0 shut, the clip end fully open.
            Ogre::Entity* trap=static_cast<Ogre::Entity*>(mGhostBoxNode->getAttachedObject(static_cast<unsigned short>(0)));
            if(trap->hasSkeleton() && trap->hasAnimationState("Open"))
            {
                Ogre::AnimationState* open=trap->getAnimationState("Open");
                open->setEnabled(true);open->setLoop(false);
                open->setTimePosition(static_cast<Ogre::Real>(mGhostLidShown)*open->getLength());
            }
            // The suction stream rises out of the trap's opening, just below its top, into the nozzle's mouth
            const Ogre::Real trapTop=trap->getMesh()->getBounds().getMaximum().z*mGhostBoxNode->getScale().z;
            updateGhostSuctionStream(*scene,suction,position+Ogre::Vector3(0.0f,0.0f,GHOST_STREAM_INSET*trapTop),
                mGhostDeliveryMouth,seconds);
            // The open trap lights up in the green-white of the beam (decision 806): a bright glow in its opening and a
            // light cone shining up out of it, for the whole time it is open, fading when the lid snaps shut.
            if(trapLight>0.0)
            {
                if(mGhostTrapNode==nullptr)
                {
                    mGhostTrapNode=scene->getRootSceneNode()->createChildSceneNode(getName()+"_GhostTrapLightNode");
                    mGhostTrapGlow=scene->createBillboardSet(getName()+"_GhostTrapGlow",2);
                    mGhostTrapGlow->setMaterialName("GhostBeam");mGhostTrapGlow->setCastShadows(false);mGhostTrapGlow->setQueryFlags(0);
                    mGhostTrapGlow->createBillboard(Ogre::Vector3::ZERO);mGhostTrapGlow->createBillboard(Ogre::Vector3::ZERO);
                    mGhostTrapNode->attachObject(mGhostTrapGlow);
                    mGhostTrapCone=scene->createBillboardChain(getName()+"_GhostTrapCone");
                    mGhostTrapCone->setNumberOfChains(1);mGhostTrapCone->setMaxChainElements(6);
                    mGhostTrapCone->setMaterialName("GhostBeam");mGhostTrapCone->setCastShadows(false);mGhostTrapCone->setQueryFlags(0);
                    mGhostTrapNode->attachObject(mGhostTrapCone);
                }
                mGhostTrapNode->setVisible(true);
                const Ogre::Real top=trap->getMesh()->getBounds().getMaximum().z*mGhostBoxNode->getScale().z;
                mGhostTrapNode->setPosition(position+Ogre::Vector3(0.0f,0.0f,top));
                const Ogre::Real light=static_cast<Ogre::Real>(trapLight);
                const Ogre::Real flicker=static_cast<Ogre::Real>(Random::Double(0.85,1.0));
                const Ogre::Real glow=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostTrapGlowSize"));
                // A wide soft halo and a small white-hot heart in the opening
                mGhostTrapGlow->getBillboard(0)->setDimensions(glow*light*flicker,glow*light*flicker);
                mGhostTrapGlow->getBillboard(0)->setColour(Ogre::ColourValue(0.55f,1.0f,0.65f,0.75f*light));
                mGhostTrapGlow->getBillboard(1)->setDimensions(0.4f*glow*light*flicker,0.4f*glow*light*flicker);
                mGhostTrapGlow->getBillboard(1)->setColour(Ogre::ColourValue(0.92f,1.0f,0.94f,light));
                // The cone widens upwards and fades out at its top
                const Ogre::Real height=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostTrapConeHeight"));
                const Ogre::Real base=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostTrapConeBaseWidth"));
                const Ogre::Real wide=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostTrapConeTopWidth"));
                mGhostTrapCone->clearChain(0);
                for(size_t i=0;i<6;++i)
                {
                    const Ogre::Real up=static_cast<Ogre::Real>(i)/5.0f;
                    mGhostTrapCone->addChainElement(0,Ogre::BillboardChain::Element(Ogre::Vector3(0.0f,0.0f,height*up),
                        (base+(wide-base)*up)*flicker,0.5f,Ogre::ColourValue(0.7f,1.0f,0.78f,0.6f*light*(1.0f-up)),Ogre::Quaternion::IDENTITY));
                }
            }
        }
    }
    if(trapLight<=0.0 && mGhostTrapNode!=nullptr) mGhostTrapNode->setVisible(false);
    if(suction<0.0 && mGhostStreamNode!=nullptr) mGhostStreamNode->setVisible(false);
    // Decision 936 points 2 and 3: the generated pose layer over the Idle clip, built when its phase begins (again if the
    // hunter has turned since), eased in and out by its weight every frame, removed when its phase ends
    // (the state is looked up by its name every frame: a hunter entity built anew has lost it and gets it again)
    const bool poseLost=mGhostPose!=nullptr && !body->getAllAnimationStates()->hasAnimationState(mGhostPoseName);
    if(poseLost) mGhostPose=nullptr;
    if(poseMode!=mGhostPoseMode || poseLost || (mGhostPose!=nullptr &&
       !getEntityNode()->_getDerivedOrientation().equals(mGhostPoseFacing,Ogre::Radian(Ogre::Degree(1.0f)))))
    {
        stopGhostPose();
        if(poseMode!=0 && body->hasSkeleton())
        {
            mGhostPoseBlend=static_cast<int>(body->getSkeleton()->getBlendMode());
            mGhostPoseName=getName()+"_GhostPose";
            mGhostPose=buildGhostPose(*body,mGhostPoseName,poseTarget,poseMode==7,
                ghostBoxHandBone(body->getSkeleton(),getWeaponL()==nullptr));
            if(mGhostPose!=nullptr) body->getSkeleton()->setBlendMode(Ogre::ANIMBLEND_CUMULATIVE);
            mGhostPoseFacing=getEntityNode()->_getDerivedOrientation();
        }
        mGhostPoseMode=poseMode;
    }
    if(mGhostPose!=nullptr)
    {
        // Another clip request disables every other clip of the entity; the layer comes back on the next frame
        Ogre::AnimationState* pose=body->getAnimationState(mGhostPoseName);
        pose->setEnabled(true);pose->setTimePosition(0.0f);pose->setWeight(poseWeight);
    }
    if(!beaming)
    {
        if(mGhostBeamSound!=0) { SoundEffectsManager::getSingleton().stopSpatialLoop(mGhostBeamSound);mGhostBeamSound=0; }
        if(mGhostBeamSparks!=nullptr) { scene->destroyParticleSystem(mGhostBeamSparks);mGhostBeamSparks=nullptr; }
        if(mGhostSparkNode!=nullptr) { scene->destroySceneNode(mGhostSparkNode);mGhostSparkNode=nullptr; }
        if(mGhostBeamImpact!=nullptr) { scene->destroyBillboardSet(mGhostBeamImpact);mGhostBeamImpact=nullptr; }
        if(mGhostBeamChain!=nullptr) { scene->destroyBillboardChain(mGhostBeamChain);mGhostBeamChain=nullptr; }
        if(mGhostBeamNode!=nullptr) { scene->destroySceneNode(mGhostBeamNode);mGhostBeamNode=nullptr; }
        return;
    }
    // The capture beam (decision 805, GHOSTS-PLAN section 16.4 GhostBeam): a soft glow round the beam, a thick bright
    // core, GhostBeamBolts jagged lightning bolts at once with GhostBeamBranches forks each, all re-shaped every
    // GhostBeamFlickerSeconds, sparks at the cannon tip and a flickering impact glow on the ghost, for the whole beam step.
    const size_t segments=config.getRoomConfigUInt32("GhostBeamSegments");
    const size_t bolts=config.getRoomConfigUInt32("GhostBeamBolts");
    const size_t branches=config.getRoomConfigUInt32("GhostBeamBranches");
    if(mGhostBeamChain==nullptr)
    {
        mGhostBeamChain=scene->createBillboardChain(getName()+"_GhostBeam");
        // Chain 0 the glow, chain 1 the core, then the bolts, then the forks of every bolt
        mGhostBeamChain->setNumberOfChains(2+bolts+bolts*branches);mGhostBeamChain->setMaxChainElements(segments+1);
        mGhostBeamChain->setMaterialName("GhostBeam");mGhostBeamChain->setCastShadows(false);mGhostBeamChain->setQueryFlags(0);
        mGhostBeamNode=scene->getRootSceneNode()->createChildSceneNode(getName()+"_GhostBeamNode");mGhostBeamNode->attachObject(mGhostBeamChain);
        mGhostBeamSparks=scene->createParticleSystem(getName()+"_GhostBeamSparks","GhostBeam");
        mGhostBeamSparks->setQueryFlags(0);
        // The tip keeps spraying sparks for the whole beam step
        const Ogre::Real spark=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamTipSparkSize"));
        mGhostBeamSparks->setDefaultDimensions(spark,spark);
        for(unsigned short i=0;i<mGhostBeamSparks->getNumEmitters();++i)
        {
            mGhostBeamSparks->getEmitter(i)->setEmissionRate(static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamTipSparkRate")));
            mGhostBeamSparks->getEmitter(i)->setDuration(0.0f);
        }
        mGhostSparkNode=mGhostBeamNode->createChildSceneNode(getName()+"_GhostSparkNode");mGhostSparkNode->attachObject(mGhostBeamSparks);
        mGhostBeamImpact=scene->createBillboardSet(getName()+"_GhostBeamImpact",2);
        mGhostBeamImpact->setMaterialName("GhostBeam");mGhostBeamImpact->setCastShadows(false);mGhostBeamImpact->setQueryFlags(0);
        mGhostBeamImpact->createBillboard(Ogre::Vector3::ZERO);mGhostBeamImpact->createBillboard(Ogre::Vector3::ZERO);
        mGhostBeamNode->attachObject(mGhostBeamImpact);
        mGhostBeamSample=config.getRoomConfigDouble("GhostBeamFlickerSeconds");
        mGhostBeamSound=SoundEffectsManager::getSingleton().startSpatialLoop("Rooms/GhostRoom/Beam",getPosition().x,getPosition().y);
    }
    SoundEffectsManager::getSingleton().setSpatialLoopPosition(mGhostBeamSound,getPosition().x,getPosition().y);
    // The beam and its sparks leave the emitter tip of the capture cannon in the hunter's hand (decision 791) and hit
    // the ghost itself, its chest below the head, never the trap under it (decision 865).
    const Ogre::Vector3 end=ghostBeamAimPoint(scene,*target);
    const Ogre::Vector3 start=ghostCannonTip(*mGhostCaptureGun);
    if(mGhostSparkNode!=nullptr) mGhostSparkNode->setPosition(start);
    const double flickerSeconds=config.getRoomConfigDouble("GhostBeamFlickerSeconds");
    mGhostBeamSample+=seconds;
    if(mGhostBeamSample<flickerSeconds) return;
    mGhostBeamSample=std::fmod(mGhostBeamSample,flickerSeconds);
    const Ogre::Real core=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamCoreWidth"));
    const Ogre::Real boltWidth=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamBoltWidth"));
    const Ogre::Real glowWidth=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamGlowWidth"));
    const double jitter=config.getRoomConfigDouble("GhostBeamJitter");
    const double branchStep=config.getRoomConfigDouble("GhostBeamBranchLength");
    const Ogre::Real impact=static_cast<Ogre::Real>(config.getRoomConfigDouble("GhostBeamImpactSize"));
    const Ogre::ColourValue glowColour(0.35f,0.9f,0.45f,0.4f),coreColour(0.92f,1.0f,0.94f,1.0f),boltColour(0.55f,1.0f,0.65f,1.0f);
    const float last=static_cast<float>(segments);
    // The glow: straight and wide; the core: almost straight, thick and white-hot
    for(size_t chain=0;chain<2;++chain)
    {
        mGhostBeamChain->clearChain(chain);
        const double wobble=chain==0?0.0:0.25*jitter;
        const Ogre::Real width=(chain==0?glowWidth:core)*static_cast<Ogre::Real>(Random::Double(0.8,1.2));
        for(size_t i=0;i<=segments;++i)
        {
            const float fraction=static_cast<float>(i)/last;
            Ogre::Vector3 point=start+(end-start)*fraction;
            if(i!=0 && i!=segments) point+=Ogre::Vector3(Random::Double(-wobble,wobble),Random::Double(-wobble,wobble),Random::Double(-wobble,wobble));
            mGhostBeamChain->addChainElement(chain,Ogre::BillboardChain::Element(point,width,fraction,chain==0?glowColour:coreColour,Ogre::Quaternion::IDENTITY));
        }
    }
    // The jagged bolts, each flickering in its own brightness, and their forks
    std::vector<Ogre::Vector3> points(segments+1);
    for(size_t bolt=0;bolt<bolts;++bolt)
    {
        const size_t chain=2+bolt;
        mGhostBeamChain->clearChain(chain);
        Ogre::ColourValue colour=boltColour;colour.a=static_cast<float>(Random::Double(0.6,1.0));
        for(size_t i=0;i<=segments;++i)
        {
            const float fraction=static_cast<float>(i)/last;
            points[i]=start+(end-start)*fraction;
            if(i!=0 && i!=segments) points[i]+=Ogre::Vector3(Random::Double(-jitter,jitter),Random::Double(-jitter,jitter),Random::Double(-jitter,jitter));
            mGhostBeamChain->addChainElement(chain,Ogre::BillboardChain::Element(points[i],boltWidth,fraction,colour,Ogre::Quaternion::IDENTITY));
        }
        for(size_t branch=0;branch<branches;++branch)
        {
            const size_t fork=2+bolts+bolt*branches+branch;
            mGhostBeamChain->clearChain(fork);
            if(segments<3) continue;
            // A fork leaves a random inner point of its bolt sideways for two or three short jagged steps
            Ogre::Vector3 point=points[static_cast<size_t>(Random::Uint(1,static_cast<unsigned int>(segments-2)))];
            const Ogre::Vector3 away(Random::Double(-1.0,1.0),Random::Double(-1.0,1.0),Random::Double(-0.5,1.0));
            const size_t steps=static_cast<size_t>(Random::Uint(2,3));
            Ogre::ColourValue forkColour=colour;forkColour.a*=0.7f;
            for(size_t i=0;i<=steps;++i)
            {
                if(i!=0) point+=away.normalisedCopy()*static_cast<Ogre::Real>(branchStep)+
                    Ogre::Vector3(Random::Double(-jitter,jitter),Random::Double(-jitter,jitter),Random::Double(-jitter,jitter))*0.5f;
                mGhostBeamChain->addChainElement(fork,Ogre::BillboardChain::Element(point,0.6f*boltWidth,
                    static_cast<float>(i)/static_cast<float>(steps),forkColour,Ogre::Quaternion::IDENTITY));
            }
        }
    }
    // The impact glow flickers on the ghost: a wide halo and a white-hot heart
    const Ogre::Real flare=impact*static_cast<Ogre::Real>(Random::Double(0.7,1.15));
    mGhostBeamImpact->getBillboard(0)->setPosition(end);
    mGhostBeamImpact->getBillboard(0)->setDimensions(flare,flare);
    mGhostBeamImpact->getBillboard(0)->setColour(Ogre::ColourValue(0.55f,1.0f,0.65f,static_cast<float>(Random::Double(0.6,0.9))));
    mGhostBeamImpact->getBillboard(1)->setPosition(end);
    mGhostBeamImpact->getBillboard(1)->setDimensions(0.4f*flare,0.4f*flare);
    mGhostBeamImpact->getBillboard(1)->setColour(coreColour);
}

void Creature::transferGhostHuntRoom(const std::string& previous, const std::string& current, bool hook, bool empty)
{
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
            static_cast<CreatureActionHuntGhost*>(action.get())->transferRoom(previous,current,hook,empty);
}

void Creature::restoreGhostHuntLayout()
{
    if(!getIsOnServerMap() || !mGhostHuntLoaded) return;
    for(const std::unique_ptr<CreatureAction>& action : mActions)
        if(action->getType()==CreatureActionType::huntGhost)
            static_cast<CreatureActionHuntGhost*>(action.get())->restoreLayout();
}
