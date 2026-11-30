/*
 *  Copyright (C) 2011-2016  OpenDungeons Team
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

#ifndef CONFIGMANAGER_H
#define CONFIGMANAGER_H

#include "ai/AiSettings.h"
#include "ai/KeeperAIType.h"
#include "creatureskill/CreatureSkillTree.h"
#include "entities/PotionDefinition.h"
#include "game/WorkerJobs.h"

#include <OgreSingleton.h>
#include <OgreColourValue.h>

#include <boost/filesystem.hpp>
#include <boost/circular_buffer.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>


class CreatureDefinition;
class ItemDefinition;
class Weapon;
class SpawnCondition;
class Skill;
class TileSet;
class TileSetValue;

enum class TileVisual;

namespace Config
{
//! \brief Config options names
// Categories
enum Ctg : std::size_t
{
    NONE  = 0,
    VIDEO = 1,
    AUDIO = 2,
    GAME  = 3,
    INPUT = 4,
    TOTAL = 5
};

// Video
const std::string RENDERER = "Renderer";
const std::string VIDEO_MODE = "Video Mode";
const std::string VSYNC = "VSync";
const std::string FULL_SCREEN = "Full Screen";
const std::string SHADOWS = "Dynamic Shadows";    
// Audio
//! Volume of all audio in percent (slider "Overall"). Before the volume groups existed, MUSIC_VOLUME held
//! this value; a config without this key takes that old value as the overall volume (SettingsWindow::initConfig).
const std::string MASTER_VOLUME = "MasterVolume";
//! Volume of the music only in percent (slider "Music", SoundVolumes::Group::music)
const std::string MUSIC_VOLUME = "Music Volume";
//! Volume of the keeper lines in percent (slider "Keeper voice", SoundVolumes::Group::keeperLines)
const std::string KEEPER_LINES_VOLUME = "KeeperLinesVolume";
//! Volume of every sound of the rooms in percent (slider "Room sounds", SoundVolumes::Group::roomSounds)
const std::string ROOM_SOUNDS_VOLUME = "RoomSoundsVolume";
//! Volume of every other sound in percent (slider "Effects", SoundVolumes::Group::effects)
const std::string EFFECTS_VOLUME = "EffectsVolume";
// Input
const std::string KEYBOARD_GRAB = "Keyboard Grab";
const std::string MOUSE_GRAB = "Mouse Grab";
const std::string AUTOSCROLL = "Autoscroll";
const std::string PAN_SPEED = "Pan Speed";
const std::string ZOOM_LEVELS = "Zoom Levels";
const std::string ZOOM_MIN_HEIGHT = "Zoom Min Height";
const std::string ZOOM_MAX_HEIGHT = "Zoom Max Height";
const std::string ZOOM_SPEED = "Zoom Speed";
// Game
const std::string NICKNAME = "Nickname";
//! Code of the language chosen in the settings (Translation); missing until the player chooses one
const std::string LANGUAGE = "Language";
const std::string MINIMAP_TYPE = "MinimapType";
const std::string LIGHT_FACTOR = "LightFactor";
const std::string CREATURE_REACTIONS = "CreatureReactions";
const std::string UI_SCALE = "UI Scale";
const std::string BLOOD_EFFECTS = "Blood Effects";
//! The game option that sets how many room effects are shown (full, reduced or off)
const std::string ROOM_AMBIENCE = "RoomAmbience";
const std::string TREASURY_DETAIL = "TreasuryDetail";
}

//! \brief Lowest walk speed factor of a badly hurt creature (1 = no slowdown), also used for the per type factor
static const double LOW_HEALTH_WALK_SPEED_FACTOR_MIN = 0.2;

//! \brief Highest walk speed factor of a badly hurt creature (1 = no slowdown)
static const double LOW_HEALTH_WALK_SPEED_FACTOR_MAX = 1.0;

//! \brief Lowest health percent that can be set as the limit below which a creature is badly hurt
static const double LOW_HEALTH_WALK_THRESHOLD_PERCENT_MIN = 1.0;

//! \brief Percent value of the full health, highest limit of the threshold below which a creature is badly hurt
static const double FULL_HEALTH_PERCENT = 100.0;

typedef std::map<TileVisual,std::map<int,float>> HighMap;

//! \brief This class is used to manage global configuration such as network configuration, global creature stats, ...
//! It should NOT be used to load level specific stuff. For that, there is GameMap.
class ConfigManager : public Ogre::Singleton<ConfigManager>
{
    friend class SettingsWindow;
public:
    //! \brief Loads the game configuration files.
    //! \param configPath The system configuration path.
    //! \param userConfigPath The user profile config path or empty if not used.
    //! \param soundPath The sound folder of the game data; not read any more since there is no keeper voice to choose.
    //! \note In server mode, the configuration doesn't load the user config and thus,
    //! doesn't set the userConfigPath.
    //! \brief Loads configuration, including dodge and shield block defaults.
    ConfigManager(const std::string& configPath, const std::string& userConfigPath,
        const std::string& soundPath);
    //! \brief Releases configuration-owned creature, equipment and item definitions.
    ~ConfigManager();

    static const std::string DefaultWorkerCreatureDefinition;
    static const std::string DEFAULT_TILESET_NAME;
    static const std::string DEFAULT_KEEPER_VOICE;

    //! Lowest and highest angular speed in degrees per second of the turn to the target before a blow
    static const double AttackTurnSpeedMin;
    static const double AttackTurnSpeedMax;
    //! Lowest and highest number of seconds the strike clip waits for the turn to the target
    static const double AttackTurnMaxDelayMin;
    static const double AttackTurnMaxDelayMax;
    //! Lowest value of the glancing and strong hit shares
    static const double HitShareMin;
    //! Highest value of the glancing hit share
    static const double HitGlanceShareMax;
    //! Highest value of the strong hit share
    static const double HitStrongShareMax;
    //! Lowest and highest value of a dodge, parry or shield block chance in percent
    static const double ChanceMin;
    static const double ChanceMax;
    //! Highest value of the chance in percent that every level adds
    static const double ChancePerLevelMax;

    const Ogre::ColourValue& getColorFromId(const std::string& id) const;

    inline const std::map<std::string, CreatureDefinition*>& getCreatureDefinitions() const
    { return mCreatureDefs; }
    const CreatureDefinition* getCreatureDefinition(const std::string& name) const;

    inline const std::vector<const Weapon*>& getWeapons() const
    { return mWeapons; }
    const Weapon* getWeapon(const std::string& name) const;

    //! \brief Returns all item lines in their configuration order.
    const std::vector<const ItemDefinition*>& getItems() const { return mItems; }
    //! \brief Finds an item line by its unique id, or returns null.
    const ItemDefinition* getItem(const std::string& id) const;
    //! \brief Returns all potion recipes in their configuration order.
    const std::vector<PotionDefinition>& getPotions() const { return mPotions; }
    //! \brief Finds a potion recipe, or returns null.
    const PotionDefinition* getPotion(const std::string& id) const;
    //! \brief Returns all herb definitions in configuration order.
    const std::vector<HerbDefinition>& getHerbs() const { return mHerbs; }
    //! \brief Finds a herb definition, or returns null.
    const HerbDefinition* getHerb(const std::string& id) const;
    //! \brief Returns a configured item-drop, item-rating or potion rule value.
    double getItemSetting(const std::string& section, const std::string& key) const;

    //! \brief Returns the configured GhostLifetimeSeconds value.
    double getGhostLifetimeSeconds() const { return mGhostLifetimeSeconds; }

    //! \brief Returns the configured GhostFloatSpeed value.
    double getGhostFloatSpeed() const { return mGhostFloatSpeed; }

    //! \brief Returns the configured GhostWanderRadius value.
    double getGhostWanderRadius() const { return mGhostWanderRadius; }

    //! \brief Returns the configured gold equivalent of research points.
    double getGhostAiGoldPerResearchPoint() const { return mGhostAiGoldPerResearchPoint; }
    //! \brief Returns the configured gold equivalent of training experience.
    double getGhostAiGoldPerXp() const { return mGhostAiGoldPerXp; }
    //! \brief Returns the configured soul crystal price.
    double getSoulCrystalPrice() const { return mSoulCrystalPrice; }
    //! \brief Returns the XP progress below which a carried crystal is broken.
    double getSoulCrystalBreakBelow() const { return mSoulCrystalBreakBelow; }
    //! \brief Returns the normal XP per second used to value a crystal.
    double getSoulCrystalNormalXpPerSecond() const { return mSoulCrystalNormalXpPerSecond; }
    //! \brief Returns the hero rare-item chance at the first level.
    double getSoulCrystalHeroRareStart() const { return mSoulCrystalHeroRareStart; }
    //! \brief Returns the hero rare-item chance at the maximum level.
    double getSoulCrystalHeroRareEnd() const { return mSoulCrystalHeroRareEnd; }
    //! \brief Returns the seconds a body lies before decay, excluding worker transport.
    double getCorpseLieSeconds() const
    { return mCorpseLieSeconds; }
    //! \brief Returns the decay duration in seconds, the same inside and outside crypts.
    double getCorpseDecaySeconds() const
    { return mCorpseDecaySeconds; }

    inline uint32_t getCreatureDeathCounter() const
    { return mCreatureDeathCounter; }

    inline uint32_t getMaxCreaturesPerSeatAbsolute() const
    { return mMaxCreaturesPerSeatAbsolute; }

    inline uint32_t getMaxCreaturesPerSeatDefault() const
    { return mMaxCreaturesPerSeatDefault; }

    //! \brief Creatures more a seat can control for each of its portals (global.cfg CreaturesPerPortal)
    inline uint32_t getCreaturesPerPortal() const
    { return mCreaturesPerPortal; }

    inline int32_t getCreatureBaseMood() const
    { return mCreatureBaseMood; }

    inline int32_t getCreatureMoodHappy() const
    { return mCreatureMoodHappy; }

    inline int32_t getCreatureMoodUpset() const
    { return mCreatureMoodUpset; }

    inline int32_t getCreatureMoodAngry() const
    { return mCreatureMoodAngry; }

    inline int32_t getCreatureMoodFurious() const
    { return mCreatureMoodFurious; }

    //! \brief Mood a creature gets once when its wage is paid ([GameConfig] MoodPayday)
    inline double getMoodPayday() const
    { return mMoodPayday; }

    //! \brief Mood a creature gets once for a meal ([GameConfig] MoodMeal)
    inline double getMoodMeal() const
    { return mMoodMeal; }

    //! \brief Mood a creature gets once when it has won a battle ([GameConfig] MoodBattleWon)
    inline double getMoodBattleWon() const
    { return mMoodBattleWon; }

    //! \brief Mood an own creature loses once when it was in a brawl with a rampaging creature ([GameConfig]
    //! MoodRampageBrawlVictim, a negative number)
    inline double getMoodRampageBrawlVictim() const
    { return mMoodRampageBrawlVictim; }

    //! \brief HP a slap of the keeper hand takes from every creature (fixed amount, [GameConfig] SlapDamage)
    inline double getSlapDamage() const
    { return mSlapDamage; }

    //! \brief Damage per second a creature takes while standing on lava without a bridge
    inline double getLavaDamagePerSecond() const
    { return mLavaDamagePerSecond; }

    inline uint32_t getSlapEffectDuration() const
    { return mSlapEffectDuration; }

    //! \brief A creature whose wakefulness is at or below this value is tired (mood bit Tired)
    inline double getTiredWakefulness() const
    { return mTiredWakefulness; }

    //! \brief Factor on the walking speed of a tired creature (1 = no slowdown), limited to 0.2 - 1
    inline double getTiredWalkSpeedFactor() const
    {
        // Slowest speed factor a tired creature can be given
        const double minTiredWalkSpeedFactor = 0.2;
        return std::max(minTiredWalkSpeedFactor, std::min(1.0, mTiredWalkSpeedFactor));
    }

    //! \brief How much bigger than its base size a creature of the highest level is shown (0.10 = 10 percent), limited to 0 - 1
    inline double getCreatureLevelGrowthMax() const
    { return std::max(0.0, std::min(1.0, mCreatureLevelGrowthMax)); }
    //! \brief Growth factor of the creature damage curve (CreatureDamageGrowth in global.cfg)
    inline double getCreatureDamageGrowth() const
    { return mCreatureDamageGrowth; }
    //! \brief Exponent of the creature damage curve (CreatureDamageExponent in global.cfg)
    inline double getCreatureDamageExponent() const
    { return mCreatureDamageExponent; }
    //! \brief Extra health growth per level on top of the damage curve (CreatureHpGrowthPerLevel in global.cfg)
    inline double getCreatureHpGrowthPerLevel() const
    { return mCreatureHpGrowthPerLevel; }
    //! \brief Share of an attack or skill cooldown saved per level above 1 (CooldownReductionPerLevel in global.cfg), limited to 0 - 1
    inline double getCooldownReductionPerLevel() const
    { return std::max(0.0, std::min(1.0, mCooldownReductionPerLevel)); }
    //! \brief Critical chance in percent for every point of start Dexterity of the creature type (plus equipment Dexterity) (CritChancePerDexterity in global.cfg)
    inline double getCritChancePerDexterity() const
    { return mCritChancePerDexterity; }
    //! \brief Critical chance in percent that every creature level above 1 adds (CritChancePerLevel in global.cfg)
    inline double getCritChancePerLevel() const
    { return mCritChancePerLevel; }
    //! \brief Factor on every damage value of a critical hit, applied before the target's defense (CritDamageMultiplier in global.cfg)
    inline double getCritDamageMultiplier() const
    { return mCritDamageMultiplier; }
    //! \brief Seconds an empty mana pool needs to refill completely (ManaRefillSeconds in global.cfg)
    inline double getManaRefillSeconds() const
    { return mManaRefillSeconds; }
    //! \brief Mana a caster pays for every shot of its first MissileLaunch attack (ManaPerCasterShot in global.cfg)
    inline double getManaPerCasterShot() const
    { return mManaPerCasterShot; }
    //! \brief Mana the second MissileLaunch of the Dragon costs per shot (ManaPerDragonSecondShot in global.cfg)
    inline double getManaPerDragonSecondShot() const
    { return mManaPerDragonSecondShot; }
    //! \brief Creature level at which the first skill point is earned (one point per level from there on) (SkillPointFirstLevel in global.cfg)
    inline uint32_t getSkillPointFirstLevel() const
    { return mSkillPointFirstLevel; }
    //! \brief Highest rank of a skill (SkillRanksPerSkill in global.cfg)
    inline uint32_t getSkillRanksPerSkill() const
    { return mSkillRanksPerSkill; }
    //! \brief Chance in percent that a skill point goes to the alternative path of the template (SkillTemplateDeviationPercent in global.cfg)
    inline double getSkillTemplateDeviationPercent() const
    { return mSkillTemplateDeviationPercent; }
    //! \brief Number of eaten chickens that opens the reset window (SkillRespecChickens in global.cfg)
    inline uint32_t getSkillRespecChickens() const
    { return mSkillRespecChickens; }
    //! \brief Seconds the reset window stays open (SkillRespecWindowSeconds in global.cfg)
    inline double getSkillRespecWindowSeconds() const
    { return mSkillRespecWindowSeconds; }
    //! \brief Calibration constant of the skill damage scaling: own MinHP divided by this value scales creature spells (SkillSpellReferenceMinHP in global.cfg)
    inline double getSkillSpellReferenceMinHP() const
    { return mSkillSpellReferenceMinHP; }
    //! \brief Own health fraction below which a creature uses a self heal skill (SkillHealSelfBelow in global.cfg)
    inline double getSkillHealSelfBelow() const
    { return mSkillHealSelfBelow; }
    //! \brief Health fraction of an own creature below which an ally heal skill is used (SkillHealAllyBelow in global.cfg)
    inline double getSkillHealAllyBelow() const
    { return mSkillHealAllyBelow; }
    //! \brief Health fraction below which own creatures count for an area heal skill (SkillHealAreaBelow in global.cfg)
    inline double getSkillHealAreaBelow() const
    { return mSkillHealAreaBelow; }
    //! \brief Number of own creatures (self included) below the area heal limit that make a creature use an area heal skill (SkillHealAreaMinCreatures in global.cfg)
    inline uint32_t getSkillHealAreaMinCreatures() const
    { return mSkillHealAreaMinCreatures; }
    //! \brief The creature skill trees, tier 4 skills and templates read from creatureSkills.cfg
    inline const CreatureSkillTree::SkillTreeConfig& getCreatureSkillTree() const
    { return mCreatureSkillTree; }
    //! \brief Share of its gold capacity a worker gains for every Strength point above its start Strength (GoldCarryPerStrength in global.cfg)
    inline double getGoldCarryPerStrength() const
    { return mGoldCarryPerStrength; }
    //! \brief Limits a walk speed factor of a badly hurt creature to LOW_HEALTH_WALK_SPEED_FACTOR_MIN - LOW_HEALTH_WALK_SPEED_FACTOR_MAX
    //! \param factor The factor to limit (1 = no slowdown)
    //! \return The limited factor
    static inline double limitLowHealthWalkSpeedFactor(double factor)
    { return std::max(LOW_HEALTH_WALK_SPEED_FACTOR_MIN, std::min(LOW_HEALTH_WALK_SPEED_FACTOR_MAX, factor)); }

    //! \brief Factor on the walking speed of a badly hurt creature (1 = no slowdown), limited to 0.2 - 1
    inline double getLowHealthWalkSpeedFactor() const
    { return limitLowHealthWalkSpeedFactor(mLowHealthWalkSpeedFactor); }

    //! \brief A creature with less than this percent of its health is badly hurt and walks slower, limited to 1 - 100
    inline double getLowHealthWalkThresholdPercent() const
    { return std::max(LOW_HEALTH_WALK_THRESHOLD_PERCENT_MIN, std::min(FULL_HEALTH_PERCENT, mLowHealthWalkThresholdPercent)); }

    //! \brief Number of steps of the heart health that the keepers who see a heart are told, limited to 2 - 20
    inline int32_t getHeartHealthStages() const
    { return std::max(2, std::min(20, mHeartHealthStages)); }

    //! \brief True if the steps of the hearts are sent to the keepers who see them (cosmetic event heartHealthStage)
    inline bool getHeartHealthStageEvents() const
    { return mHeartHealthStageEvents; }

    //! \brief True if the server tells the keepers what a blow or shot really did (cosmetic event hitResult)
    inline bool getHitEvents() const
    { return mHitEvents; }

    //! \brief A blow that lets through less than this share of its damage counts as glancing (0.01 - 0.9)
    inline double getHitGlanceShare() const
    { return std::max(HitShareMin, std::min(HitGlanceShareMax, mHitGlanceShare)); }

    //! \brief A hit that takes at least this share of the maximum health of its target is a strong one (0.01 - 1)
    inline double getHitStrongShare() const
    { return std::max(HitShareMin, std::min(HitStrongShareMax, mHitStrongShare)); }

    //! \brief True if the server tells the keepers that a creature turns to its target before a blow (cosmetic event attackTurn)
    inline bool getAttackTurnEvents() const
    { return mAttackTurnEvents; }

    //! \brief Angular speed in degrees per second of the turn to the target before a blow (client, 90 - 1440)
    inline double getAttackTurnSpeed() const
    { return std::max(AttackTurnSpeedMin, std::min(AttackTurnSpeedMax, mAttackTurnSpeed)); }

    //! \brief The most seconds the strike clip waits for the turn to the target (client, 0 - 0.6, 0 = no waiting)
    inline double getAttackTurnMaxDelay() const
    { return std::max(AttackTurnMaxDelayMin, std::min(AttackTurnMaxDelayMax, mAttackTurnMaxDelay)); }

    //! \brief Master switch for creature dodge, parry and shield block, decided by the server.
    inline bool getMeleeDodgeParry() const
    { return mMeleeDodgeParry; }

    //! \brief Base dodge chance of creature types configured to dodge, in percent (0 - 100).
    inline double getDodgeBase() const
    { return std::max(ChanceMin, std::min(ChanceMax, mDodgeBase)); }

    //! \brief Dodge chance in percent that every level adds (0 - 10)
    inline double getDodgePerLevel() const
    { return std::max(ChanceMin, std::min(ChancePerLevelMax, mDodgePerLevel)); }

    //! \brief Highest dodge chance in percent (0 - 100)
    inline double getDodgeMax() const
    { return std::max(ChanceMin, std::min(ChanceMax, mDodgeMax)); }

    //! \brief Parry chance with a weapon in percent, base value (0 - 100)
    inline double getParryBase() const
    { return std::max(ChanceMin, std::min(ChanceMax, mParryBase)); }

    //! \brief Parry chance in percent that every level adds (0 - 10)
    inline double getParryPerLevel() const
    { return std::max(ChanceMin, std::min(ChancePerLevelMax, mParryPerLevel)); }

    //! \brief Highest parry chance with a weapon in percent (0 - 100)
    inline double getParryMax() const
    { return std::max(ChanceMin, std::min(ChanceMax, mParryMax)); }

    //! \brief Base chance of blocking with a shield, in percent (0 - 100).
    inline double getShieldBlockBase() const
    { return std::max(ChanceMin, std::min(ChanceMax, mShieldBlockBase)); }

    //! \brief Shield block chance added per level, in percent (0 - 10).
    inline double getShieldBlockPerLevel() const
    { return std::max(ChanceMin, std::min(ChancePerLevelMax, mShieldBlockPerLevel)); }

    //! \brief Highest shield block chance, in percent (0 - 100).
    inline double getShieldBlockMax() const
    { return std::max(ChanceMin, std::min(ChanceMax, mShieldBlockMax)); }

    inline int64_t getTimePayDay() const
    { return mTimePayDay; }

    inline uint32_t getNetworkPort() const
    { return mNetworkPort; }

    inline uint32_t getClientConnectionTimeout() const
    { return mClientConnectionTimeout; }

    inline uint32_t getBaseSpawnPoint() const
    { return mBaseSpawnPoint; }

    inline double getMaxManaPerSeat() const
    { return mMaxManaPerSeat; }

    //! \brief Returns the extra mana per second each claimed mana well tile gives its owner
    inline double getManaWellBonusPerTile() const
    { return mManaWellBonusPerTile; }

    //! \brief Most claimed tiles that count for the mana income (global.cfg ManaIncomeTilesCap)
    inline double getManaIncomeTilesCap() const
    { return mManaIncomeTilesCap; }

    //! \brief Mana per second every claimed tile gives (global.cfg ManaPerClaimedTilePerSecond)
    inline double getManaPerClaimedTilePerSecond() const
    { return mManaPerClaimedTilePerSecond; }

    //! \brief Mana per second each worker above the free ones costs (global.cfg WorkerManaUpkeepPerSecond)
    inline double getWorkerManaUpkeepPerSecond() const
    { return mWorkerManaUpkeepPerSecond; }

    //! \brief Seconds the mana must stay too low before the workers above the free ones are doomed (global.cfg WorkerManaShortageSeconds)
    inline double getWorkerManaShortageSeconds() const
    { return mWorkerManaShortageSeconds; }

    //! \brief Seconds the doomed workers have left before they pop (global.cfg WorkerPopCountdownSeconds)
    inline double getWorkerPopCountdownSeconds() const
    { return mWorkerPopCountdownSeconds; }

    //! \brief Seconds the living dungeon heart waits between two workers it creates (global.cfg AutoWorkerIntervalSeconds)
    inline double getAutoWorkerIntervalSeconds() const
    { return mAutoWorkerIntervalSeconds; }

    //! \brief Mana a gift box of the kind mana gives (global.cfg GiftBoxMana)
    inline uint32_t getGiftBoxMana() const
    { return mGiftBoxMana; }

    //! \brief Gold a gift box of the kind gold gives (global.cfg GiftBoxGold)
    inline uint32_t getGiftBoxGold() const
    { return mGiftBoxGold; }

    //! \brief Levels a gift box of the kind level up gives (global.cfg GiftBoxLevels)
    inline uint32_t getGiftBoxLevels() const
    { return mGiftBoxLevels; }

    //! \brief Workers a gift box of the kind workers gives (global.cfg GiftBoxWorkers)
    inline uint32_t getGiftBoxWorkers() const
    { return mGiftBoxWorkers; }

    //! \brief Seconds the enemy workers stay down after the gift box Stun workers (global.cfg GiftBoxStunSeconds)
    inline double getGiftBoxStunSeconds() const
    { return mGiftBoxStunSeconds; }

    inline double getBedStepMaxHeight() const
    { return mBedStepMaxHeight; }

    inline double getClaimingWallPenalty() const
    { return mClaimingWallPenalty; }

    //! \brief Returns the gold held by one gold seam tile at density 100 percent
    inline double getGoldPerSeamTile() const
    { return mGoldPerSeamTile; }

    //! \brief Returns the gold a worker mines from a gold tile in one dig step at density 100 percent
    inline double getGoldPerDigStep() const
    { return mGoldPerDigStep; }

    //! \brief Returns the gold a worker mines from a gem tile in one dig step
    inline double getGemGoldPerDigStep() const
    { return mGemGoldPerDigStep; }

    //! \brief Returns the share of the carry capacity one dig step must reach to make a worker cheer
    inline double getWorkerCheerGoldShare() const
    { return mWorkerCheerGoldShare; }

    inline double getDigCoefClaimedWall() const
    { return mDigCoefClaimedWall; }

    //! \brief Returns the seconds for natural healing from zero to full health.
    inline double getNaturalFullHealSeconds() const { return mNaturalFullHealSeconds; }
    //! \brief Returns the natural healing factor for undead creatures.
    inline double getUndeadHealFactor() const { return mUndeadHealFactor; }
    //! \brief Returns whether lava damage follows the health curve.
    inline bool getLavaDamageScalesWithHp() const { return mLavaDamageScalesWithHp; }

    //! \brief Returns the configured FindHomeChance value.
    double getFindHomeChance() const { return mFindHomeChance; }

    //! \brief Returns the configured SleepSeekWakefulnessMin value.
    double getSleepSeekWakefulnessMin() const { return mSleepSeekWakefulnessMin; }

    //! \brief Returns the configured SleepSeekWakefulnessMax value.
    double getSleepSeekWakefulnessMax() const { return mSleepSeekWakefulnessMax; }

    //! \brief Returns the configured StealGoldTryChance value.
    double getStealGoldTryChance() const { return mStealGoldTryChance; }

    //! \brief Returns the configured TunnelTryChance value.
    double getTunnelTryChance() const { return mTunnelTryChance; }

    //! \brief Returns the configured StealItemChancePerIdle value.
    double getStealItemChancePerIdle() const { return mStealItemChancePerIdle; }

    //! \brief Returns the configured HungerSeek value.
    double getHungerSeek() const { return mHungerSeek; }

    //! \brief Wakefulness a creature loses for every attack it makes (global.cfg FightWakefulnessPerAttack).
    inline double getFightWakefulnessPerAttack() const { return mFightWakefulnessPerAttack; }
    //! \brief Factor on the experience for digging (global.cfg DigXpFactor).
    inline double getDigXpFactor() const { return mDigXpFactor; }
    //! \brief Divisor of the work rate in the experience of digging, claiming and cleaning (global.cfg WorkXpRateDivisor).
    inline double getWorkXpRateDivisor() const { return mWorkXpRateDivisor; }
    //! \brief Factor on the experience for digging a gold tile (global.cfg GoldDigXpFactor).
    inline double getGoldDigXpFactor() const { return mGoldDigXpFactor; }
    //! \brief Experience for finishing a dug tile (global.cfg TileDugXp).
    inline double getTileDugXp() const { return mTileDugXp; }
    //! \brief Factor on the experience for claiming or repairing a tile (global.cfg ClaimXpFactor).
    inline double getClaimXpFactor() const { return mClaimXpFactor; }
    //! \brief Base of the level divisor of the claiming experience (global.cfg ClaimXpDivisorBase).
    inline double getClaimXpDivisorBase() const { return mClaimXpDivisorBase; }
    //! \brief Part of that divisor that grows with each creature level (global.cfg ClaimXpDivisorPerLevel).
    inline double getClaimXpDivisorPerLevel() const { return mClaimXpDivisorPerLevel; }

    //! \brief Returns the configured AngryFleeChancePercent value.
    double getAngryFleeChancePercent() const { return mAngryFleeChancePercent; }

    //! \brief Returns the configured ResearchCostFactorLevel2 value.
    double getResearchCostFactorLevel2() const { return mResearchCostFactorLevel2; }

    //! \brief Returns the configured ResearchCostFactorLevel3 value.
    double getResearchCostFactorLevel3() const { return mResearchCostFactorLevel3; }

    //! \brief Returns the configured ResearchLevel2TabShare value.
    double getResearchLevel2TabShare() const { return mResearchLevel2TabShare; }

    //! \brief Returns the configured ResearchLevel3TabShare value.
    double getResearchLevel3TabShare() const { return mResearchLevel3TabShare; }

    //! \brief Returns the configured AuraAllyMinAllies value.
    int32_t getAuraAllyMinAllies() const { return mAuraAllyMinAllies; }

    //! \brief Returns the configured SkeletonArmyRadius value.
    int32_t getSkeletonArmyRadius() const { return mSkeletonArmyRadius; }

    //! \brief Returns the configured FleeMaxTurns value.
    int32_t getFleeMaxTurns() const { return mFleeMaxTurns; }

    //! \brief Returns the configured HitChanceMax value.
    double getHitChanceMax() const { return mHitChanceMax; }

    //! \brief Returns the configured HitChanceMin value.
    double getHitChanceMin() const { return mHitChanceMin; }

    //! \brief Returns the configured HitChanceScale value.
    double getHitChanceScale() const { return mHitChanceScale; }

    //! \brief Returns the configured NaturalEnemyEngageChance value.
    double getNaturalEnemyEngageChance() const { return mNaturalEnemyEngageChance; }

    //! \brief Returns the configured SkillDeviationPoints value.
    double getSkillDeviationPoints() const { return mSkillDeviationPoints; }

    //! \brief Returns the configured SkillResetMinFollowers value.
    double getSkillResetMinFollowers() const { return mSkillResetMinFollowers; }

    //! \brief Returns the configured SkillUnfollowedWeight value.
    double getSkillUnfollowedWeight() const { return mSkillUnfollowedWeight; }

    //! \brief Returns the configured SkillTier2UnlockRanks value.
    double getSkillTier2UnlockRanks() const { return mSkillTier2UnlockRanks; }

    //! \brief Returns the configured SkillTier3UnlockRanks value.
    double getSkillTier3UnlockRanks() const { return mSkillTier3UnlockRanks; }

    //! \brief Returns the configured SkillTier4MinSpent value.
    double getSkillTier4MinSpent() const { return mSkillTier4MinSpent; }

    //! \brief Returns the configured SlapJobCooldownFactor value.
    double getSlapJobCooldownFactor() const { return mSlapJobCooldownFactor; }

    //! \brief Returns the configured SlapMemoryMax value.
    double getSlapMemoryMax() const { return mSlapMemoryMax; }

    //! \brief Returns the configured SupportTargetDistanceFactor value.
    double getSupportTargetDistanceFactor() const { return mSupportTargetDistanceFactor; }

    //! \brief Returns the configured TargetThreatFactorMax value.
    double getTargetThreatFactorMax() const { return mTargetThreatFactorMax; }

    //! \brief Returns the configured TargetThreatFactorMin value.
    double getTargetThreatFactorMin() const { return mTargetThreatFactorMin; }

    //! \brief Returns the configured WeakFleeChancePercent value.
    double getWeakFleeChancePercent() const { return mWeakFleeChancePercent; }

    //! \brief Returns the configured SandboxHeroLevelMax value.
    int32_t getSandboxHeroLevelMax() const { return mSandboxHeroLevelMax; }

    //! \brief Returns the configured SandboxHeroLevelMin value.
    int32_t getSandboxHeroLevelMin() const { return mSandboxHeroLevelMin; }

    //! \brief Returns the configured SandboxHeroesPerWave value.
    int32_t getSandboxHeroesPerWave() const { return mSandboxHeroesPerWave; }

    //! \brief Returns the configured SandboxWaves value.
    int32_t getSandboxWaves() const { return mSandboxWaves; }

    //! \brief Returns the configured BuildingDamageCurve anchors.
    const std::vector<double>& getBuildingDamageCurve() const { return mBuildingDamageCurve; }

    //! \brief Returns the configured ThreatPercentByLevel anchors.
    const std::vector<double>& getThreatPercentByLevel() const { return mThreatPercentByLevel; }

    inline int32_t getNbTurnsKoCreatureAttacked() const
    { return mNbTurnsKoCreatureAttacked; }

    //! \brief The system configuration path, with the trailing separator
    inline const std::string& getConfigPath() const
    { return mConfigPath; }

    inline const std::string& getMainMenuMusic() const
    { return mMainMenuMusic; }

    inline const std::string& getMasterServerUrl() const
    { return mMasterServerUrl; }

    const std::vector<const SpawnCondition*>& getCreatureSpawnConditions(const CreatureDefinition* def) const;

    //! \brief Get the fighter creature definition spawnable in portals according to the given faction.
    const std::vector<std::string>& getFactionSpawnPool(const std::string& faction) const;

    //! \brief Get the default worker creature definition spawnable according to the given faction.
    const std::string& getFactionWorkerClass(const std::string& faction) const;

    const std::string& getRogueWorkerClass() const
    { return mDefaultWorkerRogue; }

    inline const std::vector<std::string>& getFactions() const
    { return mFactions; }

    //! Rooms configuration
    const std::string& getRoomConfigString(const std::string& param) const;
    uint32_t getRoomConfigUInt32(const std::string& param) const;
    int32_t getRoomConfigInt32(const std::string& param) const;
    double getRoomConfigDouble(const std::string& param) const;
    //! \brief Same as getRoomConfigDouble but returns defaultValue instead of
    //! logging an error when the parameter is not in the configuration file.
    //! Useful for newly introduced parameters older config files do not have.
    double getRoomConfigDoubleOrDefault(const std::string& param, double defaultValue) const;
    //! \brief Tells whether the parameter is in the rooms configuration
    bool hasRoomConfig(const std::string& param) const;
    //! \brief Returns the value of a key of the [LegacyMood] block of global.cfg (the old mood values that map the
    //! mood of an old save to the stored mood); logs an error and returns 0 when the key is unknown.
    double getLegacyMoodConfigDouble(const std::string& param) const;
    //! \brief Returns the value of a key of the [Dirt] block of global.cfg (stages, moods, urge, cleaning, blood);
    //! logs an error and returns 0 when the key is unknown.
    double getDirtConfigDouble(const std::string& param) const;
    //! \brief Returns the value of a key of the [Tavern] block of global.cfg (thirst, drinks, drunkenness, hangover,
    //! games); logs an error and returns 0 when the key is unknown.
    double getTavernConfigDouble(const std::string& param) const;
    //! \brief Returns the value of a key of the [Rampage] block of global.cfg (damage to a room tile, turns between
    //! hits, turns between piles); logs an error and returns 0 when the key is unknown.
    double getRampageConfigDouble(const std::string& param) const;
    //! \brief Returns the number of a key of the [GroupCombat] block of global.cfg (forming distance, retreat
    //! condition, formation and aggro values of the combat groups); logs an error and returns 0 when the key is unknown.
    double getGroupCombatConfigDouble(const std::string& param) const;
    //! \brief Returns the words of a key of the [GroupCombat] block of global.cfg (the path and skill group lists of
    //! the role rules); logs an error and returns an empty list when the key is unknown.
    std::vector<std::string> getGroupCombatConfigWords(const std::string& param) const;
    //! \brief Returns the value of a key of the [Raid] block of global.cfg (countdown, interval between the raid groups,
    //! escape share of a raid leader, plundering, gate); logs an error and returns 0 when the key is unknown.
    double getRaidConfigDouble(const std::string& param) const;
    //! \brief Returns the words of a key of the [Raid] block of global.cfg (the classes of the large raid members);
    //! logs an error and returns an empty list when the key is unknown.
    std::vector<std::string> getRaidConfigWords(const std::string& param) const;
    //! \brief Returns the value of a key of the [HandLimit] block of global.cfg (fighting creatures in the hand and the
    //! cooldown after a drop in a campaign level); logs an error and returns 0 when the key is unknown.
    double getHandLimitConfigDouble(const std::string& param) const;
    //! \brief Same as getRoomConfigString but returns defaultValue instead of logging an error when the
    //! parameter is not in the configuration file (or has no value).
    std::string getRoomConfigStringOrDefault(const std::string& param, const std::string& defaultValue) const;

    //! \brief Key/value pairs of config/relationships.cfg (empty if the file is missing).
    //! \brief Key/value pairs of config/relationships.cfg (empty if the file is missing).
    const std::map<std::string, std::string>& getRelationshipsConfig() const
    { return mRelationshipsConfig; }

    //! Traps configuration
    const std::string& getTrapConfigString(const std::string& param) const;
    uint32_t getTrapConfigUInt32(const std::string& param) const;
    int32_t getTrapConfigInt32(const std::string& param) const;
    double getTrapConfigDouble(const std::string& param) const;
    //! \brief Same as getTrapConfigDouble but returns defaultValue instead of
    //! logging an error when the parameter is not in the configuration file.
    double getTrapConfigDoubleOrDefault(const std::string& param, double defaultValue) const;

    //! Spells configuration
    const std::string& getSpellConfigString(const std::string& param) const;
    uint32_t getSpellConfigUInt32(const std::string& param) const;
    int32_t getSpellConfigInt32(const std::string& param) const;
    double getSpellConfigDouble(const std::string& param) const;
    //! \brief Reads a spell setting and logs a missing key before using its shipped default.
    double getSpellConfigDoubleOrDefault(const std::string& param, double defaultValue) const;

    //! \brief One line of the [Actions] section of ai.cfg: a hand action of the keeper AI.
    struct AiAction
    {
        std::string mName;
        //! \brief Clicks the action takes from the click budget
        uint32_t mClicks;
        //! \brief Seconds the hand is busy with the action
        double mSeconds;
    };

    //! \brief One line of the [RowClasses] section of ai.cfg: the mistake class of one keeper AI decision.
    struct AiRowClass
    {
        std::string mId;
        //! \brief One of routine, rule, complex, unfamiliar, rare
        std::string mClass;
        //! \brief Factor on the base mistake rate of the class; 0 marks a hard limit without a mistake roll
        double mMultiplier;
    };

    //! \brief The values of a keeper AI level: its column of the [KeeperAILevels] section of ai.cfg.
    //! An unknown level logs an error and gives the values of the normal level.
    AiSettings getAiLevel(KeeperAIType type) const;
    //! Keeper AI configuration: the [KeeperAI] section of ai.cfg
    int32_t getAiConfigInt32(const std::string& param) const;
    double getAiConfigDouble(const std::string& param) const;
    //! \brief The [RoomPlan] section of ai.cfg: room name and tiles in build order. Empty when ai.cfg is missing;
    //! the keeper AI then uses its compiled room plan (KeeperAI::getRoomPlan).
    inline const std::vector<std::pair<std::string, uint32_t>>& getAiRoomPlan() const
    { return mAiRoomPlan; }
    //! \brief The [Actions] section of ai.cfg in file order.
    inline const std::vector<AiAction>& getAiActions() const
    { return mAiActions; }
    //! \brief The action of the [Actions] section of ai.cfg with the given name.
    //! \return The action, or nullptr (logged as an error) when ai.cfg has none of that name
    const AiAction* getAiAction(const std::string& name) const;
    //! \brief The [RowClasses] section of ai.cfg in file order.
    inline const std::vector<AiRowClass>& getAiRowClasses() const
    { return mAiRowClasses; }
    //! \brief The line of the [RowClasses] section of ai.cfg with the given decision id.
    //! \return The line, or nullptr (logged as an error) when ai.cfg has none for that id
    const AiRowClass* getAiRowClass(const std::string& id) const;

    //! \brief Level-1 research cost of the skill with the given name (tier cost, see skills.cfg).
    //! A missing entry is logged as an error and costs SKILL_POINTS_MISSING_ENTRY.
    int32_t getSkillPoints(const std::string& res) const;

    //! \brief True when the skill with the given name is listed in the [FreeLevelOne] block of skills.cfg:
    //! every seat starts with it at level 1 (its level 1 costs no research points).
    bool isSkillFreeLevelOne(const std::string& res) const;

    //! \brief How a line of the [ResearchEffects] block of skills.cfg changes the base value:
    //! mul = base x value, add = base + value, dev = 1 + (base - 1) x value.
    enum class ResearchEffectMode
    {
        mul,
        add,
        dev
    };

    //! \brief One line of the [ResearchEffects] block of skills.cfg: the mode and the values for research levels 1, 2 and 3
    struct ResearchEffectLine
    {
        ResearchEffectLine() :
            mMode(ResearchEffectMode::mul)
        {
            for(uint32_t i = 0; i < RESEARCH_LEVELS; ++i)
                mValues[i] = 1.0;
        }

        ResearchEffectMode mMode;
        double mValues[3];
    };

    //! \brief Number of research levels of a skill (the number of values of a [ResearchEffects] line)
    static const uint32_t RESEARCH_LEVELS = 3;

    //! \brief The [ResearchEffects] line of skills.cfg for the skill with the given name and the given effect.
    //! \return The line, or nullptr when skills.cfg has none for them (the effect then leaves the base unchanged)
    const ResearchEffectLine* getResearchEffect(const std::string& skill, const std::string& effect) const;

    //! \brief All [ResearchEffects] lines of the skill with the given name, in the order of skills.cfg:
    //! pairs of the effect name and the line.
    void getResearchEffects(const std::string& skill,
        std::vector<std::pair<std::string, ResearchEffectLine> >& effects) const;

    //! \brief Research cost used when skills.cfg has no entry for a skill
    static const int32_t SKILL_POINTS_MISSING_ENTRY = 1500;

    inline const CreatureDefinition* getCreatureDefinitionDefaultWorker() const
    { return mCreatureDefinitionDefaultWorker; }

    //! \brief Returns the configured initial worker preferences.
    const WorkerJobSettings& getDefaultWorkerJobSettings() const { return mWorkerJobDefaults; }
    //! \brief Returns the priority shares for the six ranks.
    const std::array<uint32_t, 6>& getWorkerPriorityParts() const { return mWorkerPriorityParts; }
    //! \brief Returns room tiles per allowed cleaner.
    uint32_t getWorkerCleanTilesPerCleaner() const { return mWorkerCleanTilesPerCleaner; }

    inline uint32_t getNbWorkersDigSameFaceTile() const
    { return mNbWorkersDigSameFaceTile; }

    inline uint32_t getNbWorkersClaimSameTile() const
    { return mNbWorkersClaimSameTile; }

    //! Returns the tileset for the given name. If the tileset is not found, returns the default tileset
    const TileSet* getTileSet(const std::string& tileSetName) const;

    const HighMap* getHighMap(const std::string& tileSetName) const;

    
    //! \brief Set a config value. Only permits predetermined types.
    void setAudioValue(const std::string& param, const std::string& value)
    { mUserConfig[Config::Ctg::AUDIO][param] = value; }
    void setVideoValue(const std::string& param, const std::string& value)
    { mUserConfig[Config::Ctg::VIDEO][param] = value; }
    void setInputValue(const std::string& param, const std::string& value)
    { mUserConfig[Config::Ctg::INPUT][param] = value; }
    void setGameValue(const std::string& param, const std::string& value)
    { mUserConfig[Config::Ctg::GAME][param] = value; }

    //! \brief Get a config value.
    inline const std::string getAudioValue(const std::string& param,
                                            const std::string& defaultValue = std::string(),
                                            bool triggerError = true) const
    { return getUserValue(Config::Ctg::AUDIO, param, defaultValue, triggerError); }
    inline const std::string getVideoValue(const std::string& param,
                                            const std::string& defaultValue = std::string(),
                                            bool triggerError = true) const
    { return getUserValue(Config::Ctg::VIDEO, param, defaultValue, triggerError); }
    inline const std::string getInputValue(const std::string& param,
                                            const std::string& defaultValue = std::string(),
                                            bool triggerError = true) const
    { return getUserValue(Config::Ctg::INPUT, param, defaultValue, triggerError); }
    inline const std::string getGameValue(const std::string& param,
                                           const std::string& defaultValue = std::string(),
                                           bool triggerError = true) const
    { return getUserValue(Config::Ctg::GAME, param, defaultValue, triggerError); }

    //! \brief Save the user configuration file.
    bool saveUserConfig();
    //! \brief Save the editor configuration file.
    bool saveEditorSettings();

    
    //! \brief Tries to restore the previous video config
    //! To be called at startup once the user config has been loaded.
    bool initVideoConfig(Ogre::Root& ogreRoot);


    boost::circular_buffer<boost::filesystem::path>& getRecentlyUsedFiles()
    { return recentlyUsedLevels; }

private:
    //! \brief Function used to load the global configuration. They should return true if the configuration
    //! is ok and false if a mandatory parameter is missing
    bool loadGlobalConfig(const std::string& configPath);
    bool loadGlobalConfigSeatColors(std::stringstream& configFile);
    //! \brief Reads the configured filenames, including item and potion catalogues.
    bool loadGlobalConfigDefinitionFiles(std::stringstream& configFile);
    //! \brief Reads global game settings and the settings of each creature avoidance kind.
    bool loadGlobalGameConfig(std::stringstream& configFile);
    //! \brief Reads the [Dirt] block of global.cfg into mDirtConfig.
    bool loadGlobalDirtConfig(std::stringstream& configFile);
    //! \brief Reads the [LegacyMood] block of global.cfg into mLegacyMoodConfig.
    bool loadGlobalLegacyMoodConfig(std::stringstream& configFile);
    //! \brief Reads the [Tavern] block of global.cfg into mTavernConfig.
    bool loadGlobalTavernConfig(std::stringstream& configFile);
    //! \brief Reads the [Rampage] block of global.cfg into mRampageConfig.
    bool loadGlobalRampageConfig(std::stringstream& configFile);
    //! \brief Reads the [GroupCombat] block of global.cfg into mGroupCombatConfig: one key and the rest of its line.
    bool loadGlobalGroupCombatConfig(std::stringstream& configFile);
    //! \brief Reads the [Raid] block of global.cfg into mRaidConfig.
    bool loadGlobalRaidConfig(std::stringstream& configFile);
    //! \brief Reads the [HandLimit] block of global.cfg into mHandLimitConfig.
    bool loadGlobalHandLimitConfig(std::stringstream& configFile);
    bool loadCreatureDefinitions(const std::string& fileName);
    //! \brief Loads equipment definitions and their numeric balance settings.
    bool loadEquipements(const std::string& fileName);
    bool loadSpawnConditions(const std::string& fileName);
    bool loadFactions(const std::string& fileName);
    bool loadRooms(const std::string& fileName);
    //! \brief Loads all item lines without modifying their supplied values.
    bool loadItems(const std::string& fileName);
    //! \brief Loads potion recipes and herb definitions in file order.
    bool loadPotions(const std::string& fileName);
    //! \brief Reads one named numeric item-system rule block.
    bool loadItemSettings(std::stringstream& stream, const std::string& section);
    bool loadTraps(const std::string& fileName);
    bool loadSpellConfig(const std::string& fileName);
    //! \brief Loads research costs, tab shares and research effects.
    bool loadSkills(const std::string& fileName);
    //! \brief Reads config/creatureSkills.cfg (skill trees, tier 4 skills and templates of the creatures).
    bool loadCreatureSkills(const std::string& fileName);
    //! \brief Loads every registered tile visual, including the infirmary floor masks.
    //! \brief Reads config/tilesets.cfg: the tile links and the floor and wall pieces of every tile visual, rooms included.
    //! \brief Loads tilesets by consuming every visual block in its configured sequence.
    //! \brief Reads each registered tileset in its matching appended visual-block order.
    bool loadTilesets(const std::string& fileName);
    bool loadTilesetValues(std::istream& defFile, TileVisual tileVisual, std::vector<std::vector<TileSetValue>>& tileValues, std::map<TileVisual,std::map<int,float>>& highMap);
    bool loadEditorSettings(const std::string& fileName);
    //! \brief Reads config/relationships.cfg. A missing file is not an error: the relationship
    //! system then uses the defaults from the code.
    void loadRelationships(const std::string& fileName);
    //! \brief Reads config/treasury.cfg into the treasury settings. A missing file is not an error:
    //! the treasury then uses the defaults from the code (see rooms/TreasurySettings.h).
    void loadTreasury(const std::string& fileName);
    //! \brief Reads config/ai.cfg (the keeper AI levels and values). A missing file is not an error: the keeper
    //! AI then uses the compiled defaults, which equal the file.
    //! \return false when the file has an unknown section, key or word or a line with a wrong number of values
    bool loadAiConfig(const std::string& fileName);
    //! \brief Sets every keeper AI value to its compiled default.
    void setAiConfigDefaults();
    //! \brief Reads one line of a section of ai.cfg into the keeper AI values.
    //! \param section The section tag of the line, e.g. "[KeeperAI]"
    //! \param words The words of the line
    //! \return false when the key or a word is unknown or the number of words does not fit the section
    bool readAiConfigLine(const std::string& section, const std::vector<std::string>& words);
    //! \brief Loads the user configuration values, and use default ones if it cannot do it.
    void loadUserConfig(const std::string& fileName);

   //! \brief Loads Default values for user config file    
    void loadDefaultValuesForUserConfig(void);

    
    //! \brief Get a config value.
    const std::string getUserValue(Config::Ctg category,
                                    const std::string& param,
                                    const std::string& defaultValue = std::string(),
                                    bool triggerError = true) const;

    std::map<std::string, Ogre::ColourValue> mSeatColors;
    std::map<std::string, CreatureDefinition*> mCreatureDefs;
    std::vector<const Weapon*> mWeapons;
    //! \brief Catalogue definitions owned by the configuration manager.
    std::vector<const ItemDefinition*> mItems;
    std::vector<PotionDefinition> mPotions;
    std::vector<HerbDefinition> mHerbs;
    std::map<std::string, std::map<std::string, double>> mItemSettings;
    std::string mFilenameItems;
    std::string mFilenamePotions;
    std::string mConfigPath;
    std::string mFilenameCreatureDefinition;
    std::string mFilenameEquipmentDefinition;
    std::string mFilenameSpawnConditions;
    std::string mFilenameFactions;
    std::string mFilenameRooms;
    std::string mFilenameTraps;
    std::string mFilenameSpells;
    std::string mFilenameSkills;
    std::string mFilenameCreatureSkills;
    std::string mFilenameTilesets;
    std::string mFilenameEditor;
    std::string mFilenameUserCfg;
    uint32_t mNetworkPort;
    uint32_t mClientConnectionTimeout;
    uint32_t mBaseSpawnPoint;
    uint32_t mCreatureDeathCounter;
    double mGhostLifetimeSeconds;
    double mGhostFloatSpeed;
    double mGhostWanderRadius;
    double mGhostAiGoldPerResearchPoint;
    double mGhostAiGoldPerXp;
    double mSoulCrystalPrice;
    double mSoulCrystalBreakBelow;
    double mSoulCrystalNormalXpPerSecond;
    double mSoulCrystalHeroRareStart;
    double mSoulCrystalHeroRareEnd;
    double mCorpseLieSeconds;
    double mCorpseDecaySeconds;
    uint32_t mMaxCreaturesPerSeatAbsolute;
    uint32_t mMaxCreaturesPerSeatDefault;
    //! \brief Creatures more a seat can control for each of its portals
    uint32_t mCreaturesPerPortal;
    int32_t mCreatureBaseMood;
    int32_t mCreatureMoodHappy;
    int32_t mCreatureMoodUpset;
    int32_t mCreatureMoodAngry;
    int32_t mCreatureMoodFurious;
    double mMoodPayday;
    double mMoodMeal;
    double mMoodBattleWon;
    double mMoodRampageBrawlVictim;
    double mSlapDamage;
    double mLavaDamagePerSecond;
    uint32_t mSlapEffectDuration;
    double mTiredWakefulness;
    double mTiredWalkSpeedFactor;
    double mLowHealthWalkSpeedFactor;
    double mCreatureLevelGrowthMax;
    //! Growth factor of the creature damage curve (global.cfg CreatureDamageGrowth)
    double mCreatureDamageGrowth;
    //! Exponent of the creature damage curve (global.cfg CreatureDamageExponent)
    double mCreatureDamageExponent;
    //! Extra health growth per level on top of the damage curve (global.cfg CreatureHpGrowthPerLevel)
    double mCreatureHpGrowthPerLevel;
    //! Share of the cooldown saved per level above 1 (global.cfg CooldownReductionPerLevel)
    double mCooldownReductionPerLevel;
    //! Critical chance in percent for every point of start Dexterity of the creature type (plus equipment Dexterity) (global.cfg CritChancePerDexterity)
    double mCritChancePerDexterity;
    //! Critical chance in percent that every creature level above 1 adds (global.cfg CritChancePerLevel)
    double mCritChancePerLevel;
    //! Factor on every damage value of a critical hit, applied before the target's defense (global.cfg CritDamageMultiplier)
    double mCritDamageMultiplier;
    //! Seconds an empty mana pool needs to refill completely (global.cfg ManaRefillSeconds)
    double mManaRefillSeconds;
    //! Mana a caster pays for every shot of its first MissileLaunch attack (global.cfg ManaPerCasterShot)
    double mManaPerCasterShot;
    //! Mana the second MissileLaunch of the Dragon costs per shot (global.cfg ManaPerDragonSecondShot)
    double mManaPerDragonSecondShot;
    //! Creature level at which the first skill point is earned (one point per level from there on) (global.cfg SkillPointFirstLevel)
    uint32_t mSkillPointFirstLevel;
    //! Highest rank of a skill (global.cfg SkillRanksPerSkill)
    uint32_t mSkillRanksPerSkill;
    //! Chance in percent that a skill point goes to the alternative path of the template (global.cfg SkillTemplateDeviationPercent)
    double mSkillTemplateDeviationPercent;
    //! Number of eaten chickens that opens the reset window (global.cfg SkillRespecChickens)
    uint32_t mSkillRespecChickens;
    //! Seconds the reset window stays open (global.cfg SkillRespecWindowSeconds)
    double mSkillRespecWindowSeconds;
    //! Calibration constant of the skill damage scaling: own MinHP divided by this value scales creature spells (global.cfg SkillSpellReferenceMinHP)
    double mSkillSpellReferenceMinHP;
    //! Own health fraction below which a creature uses a self heal skill (global.cfg SkillHealSelfBelow)
    double mSkillHealSelfBelow;
    //! Health fraction of an own creature below which an ally heal skill is used (global.cfg SkillHealAllyBelow)
    double mSkillHealAllyBelow;
    //! Health fraction below which own creatures count for an area heal skill (global.cfg SkillHealAreaBelow)
    double mSkillHealAreaBelow;
    //! Number of own creatures (self included) below the area heal limit that make a creature use an area heal skill (global.cfg SkillHealAreaMinCreatures)
    uint32_t mSkillHealAreaMinCreatures;
    //! The creature skill trees, tier 4 skills and templates (creatureSkills.cfg)
    CreatureSkillTree::SkillTreeConfig mCreatureSkillTree;
    //! Share of its gold capacity a worker gains for every Strength point above its start Strength (global.cfg GoldCarryPerStrength)
    double mGoldCarryPerStrength;
    double mLowHealthWalkThresholdPercent;
    int32_t mHeartHealthStages;
    bool mHeartHealthStageEvents;
    bool mHitEvents;
    double mHitGlanceShare;
    double mHitStrongShare;
    bool mAttackTurnEvents;
    double mAttackTurnSpeed;
    double mAttackTurnMaxDelay;
    bool mMeleeDodgeParry;
    double mDodgeBase;
    double mDodgePerLevel;
    double mDodgeMax;
    double mParryBase;
    double mParryPerLevel;
    double mParryMax;
    //! \brief Global shield block base, per-level increase and maximum in percent.
    double mShieldBlockBase;
    double mShieldBlockPerLevel;
    double mShieldBlockMax;
    int64_t mTimePayDay;
    double mMaxManaPerSeat;
    //! \brief Extra mana per second for each claimed mana well tile
    double mManaWellBonusPerTile;
    double mManaIncomeTilesCap;
    double mManaPerClaimedTilePerSecond;
    double mWorkerManaUpkeepPerSecond;
    double mWorkerManaShortageSeconds;
    double mWorkerPopCountdownSeconds;
    double mAutoWorkerIntervalSeconds;
    uint32_t mGiftBoxMana;
    uint32_t mGiftBoxGold;
    uint32_t mGiftBoxLevels;
    uint32_t mGiftBoxWorkers;
    double mGiftBoxStunSeconds;
    double mBedStepMaxHeight;
    double mClaimingWallPenalty;
    //! \brief Gold of one gold seam tile at density 100 percent (GoldPerSeamTile)
    double mGoldPerSeamTile;
    //! \brief Gold mined from a gold tile in one dig step at density 100 percent (GoldPerDigStep)
    double mGoldPerDigStep;
    //! \brief Gold mined from a gem tile in one dig step (GemGoldPerDigStep)
    double mGemGoldPerDigStep;
    //! \brief Share of the carry capacity a dig step must reach to make a worker cheer (WorkerCheerGoldShare)
    double mWorkerCheerGoldShare;
    double mDigCoefClaimedWall;
    double mNaturalFullHealSeconds;
    double mUndeadHealFactor;
    bool mLavaDamageScalesWithHp;
    double mFindHomeChance;
    double mSleepSeekWakefulnessMin;
    double mSleepSeekWakefulnessMax;
    double mStealGoldTryChance;
    double mTunnelTryChance;
    double mStealItemChancePerIdle;
    double mHungerSeek;
    double mFightWakefulnessPerAttack;
    double mDigXpFactor;
    double mWorkXpRateDivisor;
    double mGoldDigXpFactor;
    double mTileDugXp;
    double mClaimXpFactor;
    double mClaimXpDivisorBase;
    double mClaimXpDivisorPerLevel;
    double mAngryFleeChancePercent;
    double mResearchCostFactorLevel2;
    double mResearchCostFactorLevel3;
    double mResearchLevel2TabShare;
    double mResearchLevel3TabShare;
    int32_t mAuraAllyMinAllies;
    int32_t mSkeletonArmyRadius;
    int32_t mFleeMaxTurns;
    double mHitChanceMax;
    double mHitChanceMin;
    double mHitChanceScale;
    double mNaturalEnemyEngageChance;
    double mSkillDeviationPoints;
    double mSkillResetMinFollowers;
    double mSkillUnfollowedWeight;
    double mSkillTier2UnlockRanks;
    double mSkillTier3UnlockRanks;
    double mSkillTier4MinSpent;
    double mSlapJobCooldownFactor;
    double mSlapMemoryMax;
    double mSupportTargetDistanceFactor;
    double mTargetThreatFactorMax;
    double mTargetThreatFactorMin;
    double mWeakFleeChancePercent;
    int32_t mSandboxHeroLevelMax;
    int32_t mSandboxHeroLevelMin;
    int32_t mSandboxHeroesPerWave;
    int32_t mSandboxWaves;
    std::vector<double> mBuildingDamageCurve;
    std::vector<double> mThreatPercentByLevel;
    int32_t mNbTurnsKoCreatureAttacked;
    std::string mDefaultWorkerRogue;
    std::string mMainMenuMusic;
    std::string mMasterServerUrl;
    std::map<const CreatureDefinition*, std::vector<const SpawnCondition*> > mCreatureSpawnConditions;
    std::map<const std::string, std::vector<std::string> > mFactionSpawnPool;

    //! \brief Stores the faction default worker creature definition.
    std::map<const std::string, std::string> mFactionDefaultWorkerClass;

    std::vector<std::string> mFactions;
    std::map<const std::string, std::string> mRoomsConfig;
    //! \brief The keys of the [Dirt] block of global.cfg
    std::map<std::string, double> mDirtConfig;
    //! \brief The keys of the [LegacyMood] block of global.cfg
    std::map<std::string, double> mLegacyMoodConfig;
    //! \brief The keys of the [Tavern] block of global.cfg
    std::map<std::string, double> mTavernConfig;
    //! \brief The keys of the [Rampage] block of global.cfg
    std::map<std::string, double> mRampageConfig;
    //! \brief The keys of the [GroupCombat] block of global.cfg with the text of their value
    std::map<std::string, std::string> mGroupCombatConfig;
    //! \brief The keys of the [Raid] block of global.cfg
    std::map<std::string, double> mRaidConfig;
    //! \brief The keys of the [Raid] block of global.cfg with the text of their value (word lists)
    std::map<std::string, std::string> mRaidConfigWords;
    //! \brief The keys of the [HandLimit] block of global.cfg
    std::map<std::string, double> mHandLimitConfig;
    std::map<std::string, std::string> mRelationshipsConfig;
    std::map<const std::string, std::string> mTrapsConfig;
    std::map<const std::string, std::string> mSpellConfig;
    //! \brief The [KeeperAI] section of ai.cfg
    std::map<std::string, std::string> mAiConfig;
    //! \brief The [KeeperAILevels] section of ai.cfg, one entry per level in the display order easy, medium,
    //! normal, hard, hell
    std::array<AiSettings, 5> mAiLevels;
    //! \brief The [RoomPlan] section of ai.cfg
    std::vector<std::pair<std::string, uint32_t>> mAiRoomPlan;
    //! \brief The [Actions] section of ai.cfg
    std::vector<AiAction> mAiActions;
    //! \brief The [RowClasses] section of ai.cfg
    std::vector<AiRowClass> mAiRowClasses;
    std::map<const std::string, int32_t> mSkillPoints;
    //! \brief Names of the skills of the [FreeLevelOne] block of skills.cfg
    std::set<std::string> mSkillsFreeLevelOne;
    //! \brief The [ResearchEffects] block of skills.cfg: skill name, effect name and the line, in file order
    std::vector<std::pair<std::pair<std::string, std::string>, ResearchEffectLine> > mResearchEffects;

    //! \brief Default definition for the editor. At map loading, it will spawn a creature from
    //! the default seat worker depending on seat faction
    CreatureDefinition* mCreatureDefinitionDefaultWorker;

    //! \brief Defaults and allocation constants read from global.cfg.
    WorkerJobSettings mWorkerJobDefaults;
    std::array<uint32_t, 6> mWorkerPriorityParts{};
    uint32_t mWorkerCleanTilesPerCleaner{};

    uint32_t mNbWorkersDigSameFaceTile;
    uint32_t mNbWorkersClaimSameTile;

    //! \brief Allowed tilesets
    std::map<std::string, const TileSet*> mTileSets;

    std::map<std::string, const HighMap*> mHighMaps;

    //! \brief User config values
    //! < category, < param, value > >
    std::vector< std::map<std::string, std::string> > mUserConfig;

    
    //! \brief Last opened file levels in editor mode
    boost::circular_buffer<boost::filesystem::path> recentlyUsedLevels;
};

#endif //CONFIGMANAGER_H
