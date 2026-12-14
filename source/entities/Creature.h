/*!
 * \file   Creature.h
 * \brief  Creature class
 *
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

#ifndef CREATURE_H
#define CREATURE_H

#include "game/WorkerJobs.h"

#include "entities/MovableGameEntity.h"
#include "entities/CreatureActivity.h"
#include "entities/DefenceChance.h"
#include "eventsystem/CreatureMoved.h"
#include "creaturemood/CreatureMoodEffect.h"
#include "creaturemood/CreatureMoodPleasure.h"
#include "creatureskill/CreatureSkillTree.h"
#include "eventsystem/Subject.h"
#include "game/BossRules.h"
#include "game/CreatureAppearance.h"
#include "entities/ItemInstance.h"
#include "entities/ItemAdvantages.h"


#include <Ogre.h>
#include <Ogre.h>
#include <CEGUI/EventArgs.h>

#include <map>
#include <array>
#include <memory>
#include <string>
#include <vector>

enum class RelationshipEvent;
struct RelationshipCreatureState;
struct RelationshipSettings;
class Building;
//! \brief A point of a ghost hunter's back behind his pack (owner decision of 2026-11-28): its place in the binding pose
//! and its bone weights (skeleton bone handle, weight), skinned every frame to keep the pack on the back.
struct GhostPackContact
{
    Ogre::Vector3 mPosition;
    std::vector<std::pair<unsigned short, float>> mBones;
};

class Creature;
class CreatureAction;
class CreatureActionHuntGhost;
class CreatureEffectDigTile;
class CreatureEffect;
class CreatureEffectCombat;
class CreatureDefinition;
class CreatureOverlayStatus;
class CreatureSkill;
class DraggableTileContainer;
class GameMap;
class ODPacket;
class Player;
class Room;
class RoomDungeonTemple;
class Weapon;

struct CosmeticEvent;

enum class CreatureActionType;
enum class CreatureMoodLevel;
enum class CreatureVoice;
enum class SkillType;

namespace CEGUI
{
class Window;
}

namespace social
{
enum class PostCategory : uint8_t;
struct CreatureProfile;
struct CreatureSnapshot;
}

namespace Ogre
{
class ParticleSystem;
class BillboardChain;
class BillboardSet;
class Entity;
}

namespace RoomObjectNavigation
{
class RouteCache;
}

//! \brief The kinds of drink a creature can take (see Creature::drinkTaken).
enum class DrinkKind
{
    //! Quenches the thirst, raises the urge a little, no mood and no drunkenness.
    water,
    //! Quenches the thirst, raises the mood and the urge, adds drunkenness.
    beer
};

//! \brief The shared creature sounds (sounds/Spatial/Creatures/Default/... or the family of the definition). Pickup, Drop,
//! Attack, Die, Slap and Drink also play the own sound of the class of that event (CreatureVoice) together with it.
enum class CreatureSound
{
    Pickup,
    Drop,
    Attack,
    Die,
    Slap,
    Dig,
    Relieve,
    Clean,
    //! The creature drinks in the tavern (Default/Drink and the own drink sound of the class).
    Drink
};

//! \brief A skill of a creature together with its running cooldown and warmup counters.
class CreatureSkillData
{
public:
    //! \brief Creates the counters for the given skill.
    //! \param skill The skill (not owned).
    //! \param cooldown Turns left until the skill can be used again (may be a fraction of a turn).
    //! \param warmup Turns left of the warmup before the skill takes effect (may be a fraction of a turn).
    CreatureSkillData(const CreatureSkill* skill, double cooldown, double warmup) :
        mSkill(skill),
        mCooldown(cooldown),
        mWarmup(warmup)
    {
    }

    const CreatureSkill* mSkill;
    //! \brief Id of the skill tree entry the skill was made from (empty for a line of the creature definition)
    std::string mTreeSkillId;
    //! \brief Turns left until the skill can be used again; fractions of a turn are possible (level scaled cooldown)
    double mCooldown;
    //! \brief Turns left of the warmup before the skill takes effect; fractions of a turn are kept like in mCooldown
    double mWarmup;
};

//! \brief Defense bonus of one running defense effect on the three damage channels.
struct CreatureDefenseBonus
{
    CreatureDefenseBonus() :
        mPhy(0.0),
        mMag(0.0),
        mEle(0.0)
    {}

    double mPhy;
    double mMag;
    double mEle;
};

//! Class used on server side to link creature effects (spells, slap, ...) with particle effects
class CreatureParticleEffect : public EntityParticleEffect
{
public:
    CreatureParticleEffect(Creature& creature, const std::string& name, const std::string& script, int32_t nbTurnsEffect,
        CreatureEffect* effect);

    virtual ~CreatureParticleEffect();

    virtual EntityParticleEffectType getEntityParticleEffectType() const override
    { return EntityParticleEffectType::creature; }

    CreatureEffect* mEffect;
    Creature& mCreature;
};

/*! \class Creature Creature.h
 *  \brief Position, status, and AI state for a single game creature.
 *
 *  The creature class is the place where an individual creature's state is
 *  stored and manipulated.  The creature class is also used to store creature
 *  class descriptions, since a class decription is really just a subset of the
 *  overall creature information.  This is not really an optimal design and
 *  will probably be refined later but it works fine for now and the code
 *  affected by this change is relatively limited.
 */
class Creature: public MovableGameEntity, public Subject
{
    friend class ODClient;
public:
    
    //! \brief Reports whether the creature is currently in a keeper hand.
    bool isInHand() const { return mIsInHand; }
    //! \brief Returns the worker job held across turns and saves.
    WorkerJob getWorkerJob() const { return mWorkerJob; }
    //! \brief Reports whether this worker holds its job as a fixed assignment.
    bool isWorkerJobFixed() const { return mWorkerJobFixed; }
    //! \brief Sets the worker's current job and whether it is fixed.
    void setWorkerJob(WorkerJob job, bool fixed) { mWorkerJob = job; mWorkerJobFixed = fixed; }
    //! \brief Reports whether the digger left its wall to deliver a full load and has not chosen a wall since
    //! (WorkerDigOrder).
    bool isDigAfterDelivery() const { return mDigAfterDelivery; }
    //! \brief Sets whether the digger left its wall to deliver a full load and has not chosen a wall since.
    void setDigAfterDelivery(bool afterDelivery) { mDigAfterDelivery = afterDelivery; }

    bool parkingBit;
    
    bool parkedBit;
    
    CreatureEffectDigTile* mDiggingEffect;
    
    static const int32_t NB_TURNS_BEFORE_CHECKING_TASK;

    //! \brief Constructor for creatures. It generates an unique name
    Creature(GameMap* gameMap, const CreatureDefinition* definition, Seat* seat, Ogre::Vector3 position = Ogre::Vector3(0.0f,0.0f,0.0f));
    //! \brief Releases active skill data and unregisters held Epics when this holder is deleted.
    virtual ~Creature();

    static const uint32_t NB_OVERLAY_HEALTH_VALUES;

    //! \brief Number of steps of the mana ring: the clients are updated whenever the mana crosses a step
    static const uint32_t MANA_RING_STEPS;

    //! The script of the aura of a possessed creature, which ends with the possession
    static const std::string POSSESSION_AURA_SCRIPT;

    //! The script of the sickly green look of a creature sick with the plague, which ends with the cure
    static const std::string PLAGUE_SCRIPT;

    //! \brief Defaults of the dormitory settings for carrying and pulling hurt creatures to their bed. They are used
    //! when the key is missing in the room config (the name of each key is the one without the _DEFAULT suffix).
    //! Number of turns a pulled creature may take to slide into its bed (DormitoryWoundedDragLayTurns)
    static const double WOUNDED_DRAG_LAY_TURNS_DEFAULT;
    //! Radius in tiles around a hurt creature in which a hostile creature stops the carrying (DormitoryWoundedCarryEnemyRadius)
    static const double WOUNDED_CARRY_ENEMY_RADIUS_DEFAULT;
    //! Number of turns after which a worker gives up pulling (DormitoryWoundedCarryMaxTurns)
    static const double WOUNDED_CARRY_MAX_TURNS_DEFAULT;
    //! Distance in tiles at which the worker lets go of a creature that is left behind (DormitoryWoundedDragMaxDistance)
    static const double WOUNDED_DRAG_MAX_DISTANCE_DEFAULT;
    //! Distance in tiles the pulled creature keeps behind the worker (DormitoryWoundedDragGap)
    static const double WOUNDED_DRAG_GAP_DEFAULT;

    //! Distance in tiles the pulled creature lies behind the worker (centre to centre): the configured gap, but never less
    //! than the two bodies need. Server and clients use it (decision 892).
    static double getDragGap(const Creature& worker, const Creature& dragged);
    //! Speed factor of the pulled creature against a worker, so that it can follow (DormitoryWoundedDragFollowSpeedFactor)
    static const double WOUNDED_DRAG_FOLLOW_SPEED_FACTOR_DEFAULT;
    //! Speed factor of a worker that pulls a creature (DormitoryWoundedDragWorkerSpeedFactor)
    static const double WOUNDED_DRAG_WORKER_SPEED_FACTOR_DEFAULT;
    //! Factor that turns a fraction into percent
    static const double PERCENT_FACTOR;

    virtual GameEntityType getObjectType() const override;

    virtual void addToGameMap(GameMap* gameMap = nullptr) override;
    //! \brief Removes the creature and releases all crypt delivery reservations for its body.
    virtual void removeFromGameMap(GameMap* gameMap = nullptr) override;
    //! \brief Restores the base visual state and the exact saved corpse decay progress.
    void restoreEntityState() override;

    //! \brief The social lines of the Dungeonbook profile under the quote and under the portrait (owner decision
    //! 2026-11-18: they stay in the book). Lists are empty and texts empty when nothing is known.
    struct ProfileSocialInfo
    {
        //! \brief Nothing known yet.
        ProfileSocialInfo() : mAllied(false) {}

        //! \brief Likes and dislikes of the social profile
        std::vector<std::string> mLikes;
        std::vector<std::string> mDislikes;
        //! \brief Friends (with the tier of the relationship when the relationship option is on) and the foe
        std::vector<std::string> mFriends;
        std::string mFoe;
        //! \brief "Status (Happy): <mood line>", empty for a creature of another keeper
        std::string mStatus;
        //! \brief The running buffs and debuffs ("Buff: Relaxed (1:23)") of an own creature, and per line the text
        //! that explains it
        std::vector<std::string> mEffects;
        std::vector<std::string> mEffectTooltips;
        //! \brief The remarks that match the parts of the composed picture, empty without one
        std::string mRemarks;
        //! \brief True for a creature of the local player or its allies (friends, foe and status are known)
        bool mAllied;
    };
    //! \brief Client side. The social lines of the Dungeonbook profile, the data the shared profile page showed before.
    ProfileSocialInfo getProfileSocialInfo();
    //! \brief Fills 13 item slot windows (right hand, left hand, head, armour, boots, ring, three potions, four
    //! inventory slots; each with the children "SlotType" and "QualityFrame") with the item picture, quality frame and
    //! tooltip, or with the painted slot-type symbol when the slot is empty. Used by the Dungeonbook inventory page. A null creature (items not known) shows every slot empty. With showLocks every slot
    //! window also has a child "Lock": a potion slot the creature has not unlocked by its level is greyed out and shows it.
    static void fillItemSlotWindows(Creature* creature, const std::vector<CEGUI::Window*>& slots, bool showLocks);

    //! \brief Gender of the creature ("Female", "Male" or empty), derived from its name and class. Same
    //! value as the profile gender shown on the client, so it can be used on the server.
    std::string getGender() const;

    //! \brief Dungeonbook appearance (catalog id plus chosen option per slot). Chosen once on the server
    //! when the creature spawns (or derived from the name for old saves) and never changed afterwards.
    //! Empty for creatures without a catalog id or while no manifest exists.
    const CreatureAppearance& getAppearance() const
    { return mAppearance; }

    //! \brief Client side. Takes over the appearance the server sent in the creature message of
    //! ServerNotificationType::creatureAppearance. Ignored on the server.
    void setAppearanceFromServer(const CreatureAppearance& appearance);
    //! \brief Returns creature characteristics, equipment, needs and debug information.
    std::string getStatsText();
    //! \brief Returns statistics with only hand items visible to a foreign viewing seat.
    std::string getStatsText(const Seat* viewer);
    //! \brief The label of a line "<label>: <value>" of the statistics text (getStatsText): the text reference
    //! "@creature.stats.<id>", the same in every language. The server writes it, the client finds a value by it
    //! (SocialWindow) and shows the label in its own language with Translation::resolve.
    static std::string statsLabel(const std::string& id);
    //! \brief Writes a value rounded to at most two decimals, without zeros at the end: "51.6" for 51.59700000000005,
    //! "70", "4.59", "-1234.5", "0"; from 1e15 on in exponent form ("9.88e+20"). Used for the game values of the
    //! statistics text and of the Dungeonbook, which are sums of floating point steps (owner decision 830).
    static std::string formatRoundedNumber(double value);

    //! \brief Client side. One line with the strongest friend and the worst enemy of a creature of the
    //! local player or its allies, e.g. "Closest: Name (friend) - Against: Name (nemesis)". Empty if the
    //! option is off, the creature belongs to somebody else or it has no relationships.
    std::string getRelationshipTooltip();
    //! brief Client side. The relationship row of the Dungeonbook profile: for a creature of the local player or its
    //! allies with the relationship option on, its real status ("Single", "In a relationship" ...), otherwise the
    //! relationship of its social profile.
    std::string getProfileRelationshipText();
    //! brief The made-up handle of a social profile ("Mold the Damp" -> "@mold47"), never the internal creature name.
    static std::string getProfileHandle(const social::CreatureProfile& profile);

    //! \brief Get the level of the object
    inline unsigned int getLevel() const
    { return mLevel; }

    //! \brief Experience gathered towards the next level (the group leader rule compares it on equal level)
    inline double getExp() const
    { return mExp; }

    //! \brief Shown size of the creature relative to its base size: 1 at level 1, growing linearly with the level to
    //! 1 + CreatureLevelGrowthMax (global.cfg) at the highest level
    double getLevelScale() const;

    inline double getHP(Tile *tile) const override
    { return mHp; }

    bool isAlive() const;

    //! \brief Gets the maximum HP the creature can have currently
    inline double getMaxHp() const
    { return mMaxHP; }

    //! \brief Gets the maximum HP the creature can have currently
    inline double getHP() const
    { return mHp; }

    //! \brief Rough combat strength used for fear and target priority. It grows with
    //! the current health and the level.
    double getThreat() const;

    //! \brief Gets the current dig rate
    inline double getDigRate() const
    { return mDigRate; }

    //! \brief Gets the current claim rate: the rate of the creature type and level times 1 + claim% / 100 (claim% passives
    //! of the skill tree). Every reader of the claim rate uses this value.
    double getClaimRate() const;

    //! \brief Gets pointer to the Weapon in left hand
    inline const Weapon* getWeaponL() const
    { return mWeaponL; }

    //! \brief Gets pointer to the Weapon in right hand
    inline const Weapon* getWeaponR() const
    { return mWeaponR; }

    //! \brief Pointer to the creatures home tile, where its bed is located
    inline Tile* getHomeTile() const
    { return mHomeTile; }

    //! \brief Pointer to the creature type specification
    inline const CreatureDefinition* getDefinition() const
    { return mDefinition; }

    inline CreatureMoodLevel getMoodValue() const
    { return mMoodValue; }

    //! \brief Returns the effective mood of the last mood computation: the stored mood plus the Charisma of all worn
    //! items (for a captive only the stored mood). Prison and torture use it to tell when a captured creature is broken.
    inline double getMoodPoints() const
    { return mMoodPoints; }

    //! \brief Returns the stored mood of the creature, 0 .. CreatureBaseMood (the Charisma of the worn items is not
    //! included).
    inline double getStoredMood() const
    { return mStoredMood; }

    //! \brief Returns the stored mood plus the Charisma of all worn items, the value the mood levels are read from. A
    //! captive in a prison or a torture chamber has no Charisma floor, its effective mood is the stored mood.
    double getEffectiveMood() const;

    //! \brief Sets the stored mood, limited to 0 .. CreatureBaseMood, and reads the mood level again at once.
    //! \param mood The new stored mood.
    void setStoredMood(double mood);

    //! \brief Adds a one-time mood change to the stored mood. A loss is lowered by Iron Will and, when sensitive, scaled
    //! by the sensitivity of the creature type; the stored mood stays within 0 .. CreatureBaseMood.
    //! \param points The mood change, negative for a loss.
    //! \param sensitive True if the sensitivity of the creature type multiplies a loss (problem and event losses).
    void applyMoodEvent(double points, bool sensitive);

    //! \brief Starts a running effect (buff or debuff) that adds its mood evenly over the given turns. Effects are
    //! separate instances and add up, also the same effect several times.
    //! \param name The name of the effect without spaces, for the effect line of the profile page (for example
    //! "MakeUnhappy").
    //! \param totalPoints The mood the effect adds in total, negative for a debuff.
    //! \param turns The turns the effect runs.
    void addMoodEffect(const std::string& name, double totalPoints, double turns);

    //! \brief The running mood effects (buffs and debuffs) of the creature.
    inline const std::vector<CreatureMoodEffect>& getMoodEffects() const
    { return mMoodEffects; }

    //! \brief The sensitivity of the creature type to mood problems and losses (1 for a creature without definition).
    double getMoodSensitivity() const;

    //! \brief Server side. The creature was paid its whole wage: it gets MoodPayday once.
    void applyPaydayMood();

    //! \brief Server side. The creature has won a battle: it gets MoodBattleWon once.
    void applyBattleWonMood();

    //! \brief Server side. The creature wakes up rested in its lair: it gets the Rested mood of its type once.
    void applyRestedMood();

    //! \brief What the creature is doing, for the creature panel. On the server it is derived from the
    //! creature actions, on a client it is the last value received from the server.
    CreatureActivity getActivity() const;

    //! \brief Experience gathered towards the next level, between 0 and 1 (1 at the maximum level)
    double getExperienceProgress() const;
    //! \brief Turns left until the creature can attack again (may be a fraction of a turn)
    double getAttackRecoveryTurns() const { return mAttackRecoveryTurns; }
    //! \brief Turns the recovery after the last attack lasts in total (may be a fraction of a turn)
    double getAttackRecoveryDuration() const { return mAttackRecoveryDuration; }
    //! \brief Counter increased for each attack or job-pause restart, distinguishing equal remaining values
    uint32_t getAttackRecoverySerial() const { return mAttackRecoverySerial; }
    //! \brief Whether experience and attack recovery were received from the server. Only a client sets it,
    //! and only if the server sent them.
    bool hasProgressInformation() const { return mHasProgressInformation; }

    //! \brief Number of turns the creature has been held in the hand (decreases after being dropped)
    inline int32_t getNbTurnsInHand() const
    { return mNbTurnsInHand; }

    //! \brief Number of times the creature wanted to work but found no job (reset when it works)
    inline int32_t getNbTurnsOutOfWork() const
    { return mNbTurnsOutOfWork; }

    //! \brief Counts one more turn in which the creature wanted to work but found no job
    inline void increaseNbTurnsOutOfWork()
    { ++mNbTurnsOutOfWork; }

    //! \brief Forgets the turns without a job, called when the creature works again
    inline void resetNbTurnsOutOfWork()
    { mNbTurnsOutOfWork = 0; }

    //! \brief Number of turns of torture still weighing on the mood (fades after the torture stops)
    inline int32_t getNbTurnsTortureMood() const
    { return mNbTurnsTortureMood; }

    //! \brief Good creatures are the ones of the hero faction, all others are evil
    bool isGoodAligned() const;

    //! \brief Number of creatures of the opposite alignment of an allied seat that are close
    uint32_t getNbHatedCompanyNear() const;

    //! \brief Adds the mood points the arena gives to the creature (positive) or takes from it (negative) to the stored mood
    void addPitMood(double points);

    //! \brief Number of slaps received during the last nbTurns turns
    int32_t getNbRecentSlaps(int32_t nbTurns) const;

    void setPosition(const Ogre::Vector3& v, GameMap *gameMap = nullptr ) override;

    //! \brief Gets the move speed on the current tile.
    virtual double getMoveSpeed() const override;

    //! \brief Gets the move speed on the current tile.
    double getMoveSpeed(Tile* tile) const;

    //! \brief Share of its normal speed a worker walks at while it pulls a hurt creature (from the room
    //! configuration, between 0.1 and 1)
    static double getDragWorkerSpeedFactor();

    //! \brief Gets the creature depending the terrain type.
    double getMoveSpeedGround() const;
    //! \brief Returns water speed with terrain-specific equipment effects.
    double getMoveSpeedWater() const;
    //! \brief Returns lava speed with terrain-specific equipment effects.
    double getMoveSpeedLava() const;

    //! \brief Restores the remaining knockout countdown after a treatment is lost.
    inline void setKoTurnCounter(double counter)
    { mKoTurnCounter = counter; }

    //! \brief Returns fractional knockout turns, negative for a lethal knockout.
    inline double getKoTurnCounter() const
    { return mKoTurnCounter; }

    //! \brief Updates the entity path, movement, and direction, and creature attack time
    //! \param timeSinceLastFrame the elapsed time since last displayed frame in seconds.
    virtual void update(Ogre::Real timeSinceLastFrame) override;

    //! \brief Walks to the tile next to a wall tile and parks a fifth of a tile towards the wall, so that a digging
    //! worker stands well in front of the wall and not half inside it.
    //! \param wallTile the wall tile the creature works on.
    //! \param nTile the neighbouring tile the creature walks to first.
    //! \return false if a tile is missing or the creature has no position tile, true once the walk and the parking action are set.
    bool parkToWallTile(Tile* wallTile, Tile* nTile);
    //! \brief Computes the walk to dig place slot of the face of wallTile next to nTile; false if it cannot be reached.
    //! \param routeCache Failed route searches of this creature from earlier calls in the same unchanged game state,
    //! reused and extended (see RoomObjectNavigation::RouteCache); null for a call on its own.
    bool wallDigPath(Tile* wallTile, Tile* nTile, uint32_t slot, std::vector<Ogre::Vector2>& path,
        RoomObjectNavigation::RouteCache* routeCache = nullptr);
    
    bool setDestination(Tile* tile);

    //! \brief Server side. Checks that the creature can still walk the path it is following and,
    //! if a tile of it lost its ground (for example a sold or burnt bridge), stops and looks for
    //! another way to the same destination. Stays stopped when there is none.
    void checkWalkPathIsStillValid();

    //! \brief Server side. Hurts the creature for one turn when it stands on lava without a bridge
    //! and cannot walk on lava. The damage per second is the LavaDamagePerSecond config value.
    void applyLavaDamage();

    //! \brief Picks a destination far away in the visible tiles and goes there
    //! Returns true if a valid Tile was found. The creature will go there
    //! Returns false if no reachable Tile was found
    bool wanderRandomly(const std::string& animationState);

    void setHP(double nHP);

    void heal(double hp);

    inline void setHomeTile(Tile* ht)
    { mHomeTile = ht; }

    //! \brief Set the level of the creature
    void setLevel(unsigned int level);

    //! \brief Called when the creature dies or is KO to death. triggers death animation, stops
    //! the creature job and drops what it is carrying
    //! Preserves the non-looping death state for players who discover the corpse later.
    //! Item loss on knockout is triggered only by takeDamage; a dead creature drops all held items here.
    void dropCarriedEquipment();

    /*! \brief The main AI routine which decides what the creature will do and carries out that action.
     *
     * The doUpkeep routine is the heart of the Creature AI subsystem.  The other,
     * higher level, functions such as GameMap::doUpkeep() ultimately just call this
     * function to make the creatures act.
     *
     * The function begins in a pre-cognition phase which prepares the creature's
     * brain state for decision making.  This involves generating lists of known
     * about creatures, either through sight, hearing, keeper knowledge, etc, as
     * well as some other bookkeeping stuff.
     *
     * Next the function enters the cognition phase where the creature's current
     * state is examined and a decision is made about what to do.  The state of the
     * creature is in the form of a queue, which is really used more like a stack.
     * If the queue is empty,  the 'idle' action is used. It acts as a "last resort"
     * for when the creature completely runs out of things to do. Other actions such
     * as 'walkToTile' or 'job' can be pushed to  determine the what the creature
     * will do. Once the action is finished (because the creature is tired or there is
     * nothing related to do), the action will be popped and the previous one will be
     * used (if any - idle otherwise). This allows actions to be carried out recursively,
     * i.e. if a creature is trying to dig a tile and it is not nearby it can begin
     * walking toward the tile as a new action, and when it arrives at the tile it will
     * revert to the 'digTile' action.
     */
    //! brief Updates creature actions and recovery display for AI and player possession, including actual death
    //! observations when a lethal knockout expires. Spaces standing bodies while retaining action targets.
    //! \brief Advances needs, activities and timed mood effects once per turn.
    void doUpkeep() override;

    //! \brief Computes the visible tiles and tags them to know which are visible
    //! Records direct owner sight separately so allied and scripted reveals cannot reset its age.
    void computeVisibleTiles();

    virtual bool isAttackable(Tile* tile, Seat* seat) const override;

    double getPhysicalDefense() const;
    double getMagicalDefense() const;
    double getElementDefense() const;

    //! \brief Returns attack rating at the current level, including both held items.
    double getAttackRating() const;
    //! \brief Returns defense rating at the current level, including both held items.
    double getDefenseRating() const;

    //! \brief Returns the Strength attribute: start value + points per level x (level - 1) + equipment bonus.
    double getStrength() const;
    //! \brief Returns the Dexterity attribute: start value + points per level x (level - 1) + equipment bonus.
    double getDexterity() const;
    //! \brief Returns the Life attribute: start value + points per level x (level - 1) + equipment bonus.
    double getLife() const;
    //! \brief Returns the Mana attribute: start value + points per level x (level - 1) + equipment bonus.
    double getMana() const;
    //! \brief Returns the Strength attribute level LA: 1 + (attribute - start value) / points per level, at least 1
    //! (the creature level when the points per level are 0). Equals the creature level without equipment.
    double getStrengthLevel() const;
    //! \brief Returns the Dexterity attribute level LA (see getStrengthLevel).
    double getDexterityLevel() const;
    //! \brief Returns the Life attribute level LA (see getStrengthLevel).
    double getLifeLevel() const;
    //! \brief Returns the Mana attribute level LA (see getStrengthLevel).
    double getManaLevel() const;
    //! \brief Returns the critical chance bonus in percent that the carried items add.
    double getEquipmentCritChance() const;
    //! \brief Returns the critical chance in percent: CritChancePerDexterity x (start Dexterity of the type + equipment
    //! Dexterity) + CritChancePerLevel x (level - 1) + CritChanceBonus of the type + crit passives + equipment
    //! critical chance. There is no upper limit.
    double getCritChance() const;
    //! \brief Server side. Rolls once whether the next damage this creature causes is a critical hit (chance in
    //! getCritChance()). The caller rolls it only for a landed, not avoided blow or for damage without a hit roll.
    //! \return True if the damage is critical.
    bool rollCritical() const;
    //! \brief Returns the factor (1 + dig% / 100) of the dig% passives. It multiplies the dig rate on dirt and walls
    //! and the gold of a dig step on gold and gem walls; the experience of a dig step does not use it.
    double getDigFactor() const;
    //! \brief Returns true if a carried item is a bow (its weapon type), which makes the
    //! missile attack lines of the creature use the Dexterity attribute level.
    bool carriesBow() const;
    //! \brief Returns the summed value of all ranked passive skills for the given stat ("hp%", "ar%", "dr%", "dmg%",
    //! "spell%", "alldmg%", ...), 0 while the creature has no passive skill of that stat.
    //! \param stat The passive stat name.
    double getSkillPassive(const std::string& stat) const;

    //! \brief Returns the six worn slots in right-hand, left-hand, head, armour, boots, ring order.
    const std::array<std::unique_ptr<ItemInstance>, 6>& getEquipment() const { return mEquipment; }
    //! \brief Returns the creature's unstacked potion slots.
    const std::vector<std::unique_ptr<ItemInstance>>& getPotionSlots() const { return mPotionSlots; }
    //! \brief Returns the four carried inventory slots.
    const std::array<std::unique_ptr<ItemInstance>, 4>& getInventory() const { return mInventory; }
    //! \brief Changes one worn slot and returns its previous item to the caller.
    std::unique_ptr<ItemInstance> setEquipment(size_t slot, std::unique_ptr<ItemInstance> item);
    //! \brief Changes one inventory slot and returns its previous item.
    std::unique_ptr<ItemInstance> setInventorySlot(size_t slot, std::unique_ptr<ItemInstance> item);
    //! \brief Changes one potion slot and returns its previous potion.
    std::unique_ptr<ItemInstance> setPotionSlot(size_t slot, std::unique_ptr<ItemInstance> item);
    //! \brief Grows the potion slot vector at the two level thresholds, never shrinking it.
    void resizePotionSlots();
    //! \brief Sums a bonus over the six worn items.
    double getItemBonus(const std::string& kind) const;
    //! \brief Sums a special effect over the six worn items.
    double getItemEffect(const std::string& id) const;
    //! \brief Returns a level-equivalent item bonus converted into the creature's attribute points.
    double getItemAttribute(const std::string& attribute) const;
    //! \brief Rebuilds derived item stats and notifies clients after a holder changes.
    void itemsChanged();
    //! \brief Returns the wearer's target slot for an item, or -1 when its weapon class cannot be worn.
    int32_t getItemEquipmentSlot(const ItemInstance& item) const;
    //! \brief Tests slot compatibility and the item's minimum level.
    bool isItemEquippable(const ItemInstance& item) const;
    //! \brief Tests whether saving a full XP step is worth the supplied crystal price.
    bool wantsSoulCrystal(double price) const;
    //! \brief Consumes a crystal below the level cap and grants exactly one level; a boss keeps its level and leaves
    //! the crystal.
    bool breakSoulCrystal(std::unique_ptr<ItemInstance>& item);
    //! \brief Rates rolled bonuses with configured weights and identifies worthwhile crystals.
    double rateItem(const ItemInstance& item) const;
    //! \brief The facts the weapon advantage rules need about this creature as a wearer: its class and the skill
    //! paths in which it has at least one skill point (the free pre-skill rank not counted).
    ItemAdvantages::Wearer getItemWearer() const;
    //! \brief The item lines whose advantages can act for this creature now: every worn item line with its quality and,
    //! while no weapon item is worn, the creature's own weapon (the first weapon item line of its class, as Poor).
    std::vector<std::pair<const ItemDefinition*, Quality>> getAdvantageItems() const;
    //! \brief The creature advantage of the worn weapon for a bonus kind: its value when the weapon worn (or the own
    //! weapon held while no weapon item is worn) belongs to this creature's class, else 0.
    double getCreatureAdvantageBonus(const std::string& kind) const;
    //! \brief The factor (1 + percent / 100) of the tree advantages of the worn items on a skill of a skilled path.
    double getTreeAdvantageFactor(const std::string& skillId) const;
    //! \brief The part of a passive stat that the tree advantages of the worn items add to the passive skills of that
    //! stat: rank value times the advantage percent / 100, for skilled paths only.
    double getTreeAdvantagePassive(const std::string& stat) const;
    //! \brief The weapon power of the weapon the creature fights with (plan DROP-ITEMS-ROSTER 11.3f): the factor of the
    //! quality of its worn weapon item, of Poor for its own weapon in the hand, 1 without a weapon.
    double getWeaponPower() const;
    //! \brief The weapon power on one use (normal attacks, damage skills, heals, work) when it acts on that use for the
    //! creature's skill group (ItemAdvantages::weaponPowerApplies), else 1.
    double getWeaponPowerFor(ItemAdvantages::WeaponPowerUse use) const;
    //! \brief The weapon advantages that act now, as one line for the Dungeonbook values page (empty when none).
    std::string describeWeaponAdvantages() const;
    //! \brief Accepts an owned instance, equipping upgrades outside combat and retaining or dropping overflow.
    bool acceptItem(std::unique_ptr<ItemInstance> item, bool equip = true);
    //! \brief Equips carried upgrades outside combat, retaining items below their level gate.
    void decideEquipment();
    //! \brief Drops eligible rolled items on knockout or all held items on death.
    void dropItems(bool dead);
    //! \brief Adds the mood points of a merchant deal or keeper gift to the stored mood.
    void addMerchantMood(double points);
    //! \brief Returns carried gold including the fractional proceeds retained by the existing gold helper.
    double getGoldCarriedAmount() const { return mGoldCarried + mGoldRemainder; }
    //! \brief Records the prescribed pending deal byte and item name for the owner's next update.
    void setLastItemDeal(uint8_t deal, const std::string& name);
    //! \brief Sets the multiplicative contribution of one running potion effect.
    void setPotionContribution(const CreatureEffect* source, const std::string& kind, double value);
    //! \brief Removes only the contribution of a potion that ended.
    void removePotionContribution(const CreatureEffect* source);
    //! \brief Returns the product of potion multipliers of one kind, or one when absent.
    double getPotionFactor(const std::string& kind) const;
    //! \brief Returns the critical chance points of active dexterity potions.
    double getPotionCritChance() const;
    //! \brief Returns the defense multiplier from item bonuses and conditional effects.
    double getItemDefenseFactor() const;
    //! \brief Adds Second Wind to the same movement percentage sum without caching its health condition.
    double getConditionalItemMoveFactor() const;
    //! \brief Ends all running freeze effects when a thaw potion is drunk.
    void endFreeze();
    //! \brief Drinks eligible carried potions and refills slots only outside combat.
    void decidePotion();
    //! \brief Drinks a useful keeper gift or stores it; false leaves ownership with the caller.
    bool receiveGiftedPotion(std::unique_ptr<ItemInstance>& item);
    //! \brief Returns whether a timed potion of the given effect kind is still active.
    bool hasPotionEffect(const std::string& kind) const;
    //! \brief Consumes one eligible potion and starts its existing effect implementation.
    bool drinkPotion(std::unique_ptr<ItemInstance>& item);
    //! \brief Returns the natural sight radius plus the equipment sight bonus.
    int32_t getTileSightRadius() const;

    //! \brief Returns the size of the mana pool: Mana attribute (with equipment) x ManaPerPoint of the type.
    double getMaxMana() const;
    //! \brief Returns the mana the creature has right now (0 .. getMaxMana()).
    double getCurrentMana() const;
    //! \brief Sets the current mana, clamped to 0 .. getMaxMana(), and tells the clients when the mana ring changes.
    //! \param mana The new current mana.
    void setCurrentMana(double mana);
    //! \brief Returns a mana cost after the manacost% passives: baseCost x (1 - manacost% / 100), never below 0.
    //! \param baseCost The cost before the passives.
    double getManaCost(double baseCost) const;
    //! \brief Returns the mana the skill costs this creature now: the rank cost of a skill tree skill, the shot cost
    //! of a caster's first MissileLaunch or of a second MissileLaunch line (all with manacost%), the ManaCost of an
    //! ability line of a boss, 0 for every free attack.
    //! \param skill The skill or attack line to price.
    double getSkillManaCost(const CreatureSkill& skill) const;
    //! \brief Returns true if the current mana covers the cost of the skill (a free skill is always affordable); a boss
    //! has no mana of its own, the mana of its keeper must cover it.
    //! \param skill The skill or attack line to check.
    bool hasManaFor(const CreatureSkill& skill) const;
    //! \brief Subtracts the mana cost of the skill (a boss: from the mana of its keeper); called when the skill or shot
    //! starts.
    //! \param skill The skill or attack line that starts.
    void payManaFor(const CreatureSkill& skill);
    //! \brief Adds one turn of mana regeneration: max mana / (ManaRefillSeconds x turns per second), capped at max.
    void regenerateMana();
    //! \brief Returns the skill state of the creature (template, ranks, personal seed, reset counters).
    inline const CreatureSkillTree::SkillBuild& getSkillBuild() const
    { return mSkillBuild; }
    //! \brief Returns the rank of the skill tree entry with the given id (0 when the creature has none).
    uint32_t getSkillRank(const std::string& skillId) const;
    //! \brief Returns the skill points the creature has earned so far (one per level from the first point level).
    uint32_t getSkillPointsEarned() const;
    //! \brief Returns the skill points the creature has spent (the free rank of the pre-skill does not count).
    uint32_t getSkillPointsSpent() const;
    //! \brief Returns the name of the template the creature follows, empty while it follows none.
    std::string getSkillTemplateName() const;
    //! \brief Returns the template name for the displays ("none" while the creature follows no template).
    std::string getSkillPathText() const;
    //! \brief Returns the ranked skills for the displays as "<name> <rank>, ..." ("none" while there are none).
    std::string getSkillListText() const;
    //! \brief Returns the attribute line of the displays: "Strength s - Dexterity d - Life l - Mana m -
    //! Critical x.x %".
    std::string getAttributeSummaryText() const;
    //! \brief Returns the carried items for the displays as "<right> / <left>" ("none" for an empty hand).
    std::string getEquipmentText() const;
    //! \brief Fills what the skill rules need to know about the type of the creature.
    CreatureSkillTree::TypeInfo getSkillTypeInfo() const;
    //! \brief Counts one eaten chicken for the skill reset (server side).
    void registerChickenEaten();
    //! \brief Server side. The creature follows the named template of its skill group for good (the fixed template of
    //! a raid member): a started build spends all its points again after that template, a build that is not started
    //! yet follows it from its first point. The reset window cannot change a fixed template.
    //! \param templateName The name of a template of the creature's skill group.
    //! \return false when the creature has no skill group or the group has no template of that name.
    bool setFixedSkillTemplate(const std::string& templateName);
    //! \brief Returns the heal amount of 100 percent of a heal skill: the MinHP times the damage multiplier of the
    //! Mana attribute level.
    double getHealBase() const;
    //! \brief Returns the factor on the damage of a damage skill of the skill tree: damage multiplier of the level,
    //! own MinHP divided by SkillSpellReferenceMinHP, and the spell% and alldmg% passives.
    double getTreeSpellDamageFactor() const;
    //! \brief Arms the next melee blow against a creature to do its damage times the factor.
    void armStrike(double factor);
    //! \brief True while a melee blow is armed.
    bool isStrikeArmed() const;
    //! \brief Returns the factor of the armed melee blow and unarms it (1 when none is armed).
    double consumeStrikeMultiplier();
    //! \brief Returns the own creatures (same seat, alive, on the map) within the radius in tiles, the creature itself
    //! included.
    std::vector<Creature*> getOwnCreaturesWithin(double radius) const;
    //! \brief True when a running effect of the creature was made by the skill or spell with the given source id.
    bool hasActiveEffectSource(const std::string& sourceId) const;

    //! \brief Sets the factor of a running strength effect; the strength modifier is the product of all factors.
    void setStrengthContribution(const CreatureEffect* source, double factor);
    //! \brief Removes the factor of a strength effect that ended.
    void removeStrengthContribution(const CreatureEffect* source);
    //! \brief Sets the factor of a running speed effect; the speed modifier is the product of all factors.
    void setSpeedContribution(const CreatureEffect* source, double factor);
    //! \brief Removes the factor of a speed effect that ended.
    void removeSpeedContribution(const CreatureEffect* source);
    //! \brief Sets the bonus of a running defense effect; the defense modifier is the sum of all bonuses.
    void setDefenseContribution(const CreatureEffect* source, double phy, double mag, double ele);
    //! \brief Removes the bonus of a defense effect that ended.
    void removeDefenseContribution(const CreatureEffect* source);

    // Skill hooks of the role skill kinds and rank properties (creatureSkills.cfg). Properties of a PASSIVE skill act
    // on the whole creature and are read with the three getters below; properties of an active skill are read by the
    // skill itself (CreatureSkill::getPropertyValue).

    //! \brief Looks for a property of the PASSIVE skills (and a PASSIVE tier 4 skill) at their ranks (server side).
    //! \param token The property token.
    //! \param found Receives the property.
    //! \return false when no passive skill of the creature has the property.
    bool findSkillProperty(const std::string& token, CreatureSkillTree::RankProperty& found) const;
    //! \brief True when a passive skill of the creature has the property (server side).
    bool hasSkillProperty(const std::string& token) const;
    //! \brief Returns a number of a property of the passive skills, the fallback when it is not there.
    double getSkillPropertyValue(const std::string& token, size_t index, double fallback) const;
    //! \brief Returns true the first time per fight it is called with the key ("once per fight" properties); the keys
    //! are forgotten while the creature has no fight action (upkeepSkillMovement).
    bool useOncePerFight(const std::string& key);
    //! \brief AURA_DOUBLE of the creature: once per fight the aura is doubled (a factor value v becomes 1 + 2 (v - 1),
    //! any other value twice the value) and lasts the turns of the property.
    //! \param value The value of the aura, changed in place.
    //! \param duration The turns of the aura, changed in place.
    //! \param factorValue True when the value is a factor around 1 (strength aura).
    //! \return True when the aura was doubled.
    bool applyAuraDouble(double& value, double& duration, bool factorValue);
    //! \brief FREE_ON_LOW of the creature: the skill that is being cast costs no mana when the health share of the
    //! target is below the first number of the property.
    void waiveSkillManaWhenLow(const Creature& target);
    //! \brief Shortens the cooldown the skill that is being used gets by the turns (COOLDOWN_PER_HIT).
    void addSkillCooldownCut(double turns);
    //! \brief Takes the turns off the cooldown of the skill of the skill tree with the id (COOLDOWN_PER_HIT of a blast
    //! shot whose hits come when it explodes). While that skill is being used the turns go to its collected cut.
    //! \param treeSkillId The id of the skill tree entry (e.g. MRK_C1).
    //! \param turns The turns to take off; the cooldown does not drop below 0.
    void cutTreeSkillCooldown(const std::string& treeSkillId, double turns);

    //! \brief Returns the living enemy creatures on the map within the radius in tiles of the position, nearest first.
    std::vector<Creature*> getEnemyCreaturesNear(const Ogre::Vector3& center, double radius) const;
    //! \brief Counts the running effects with the name whose source is the given skill or spell id.
    uint32_t countActiveEffects(const std::string& effectName, const std::string& sourceId) const;
    //! \brief Returns the living enemy tank that taunts the creature (the taunt with the most turns left), nullptr if
    //! none.
    Creature* getTaunter() const;
    //! \brief True while a Hold effect keeps the creature in place.
    bool isRooted() const;
    //! \brief True while an effect makes the creature immune to stun, knock down, hold and freeze.
    bool isControlImmune() const;
    //! \brief Factor on the damage the creature takes from its running role skill effects (marks, protections).
    double getSkillDamageTakenFactor() const;
    //! \brief Factor on the damage the creature deals from its running role skill effects (taunts).
    double getSkillDamageDealtFactor() const;
    //! \brief Factor on every heal the creature receives from its running role skill effects (damage over time).
    double getSkillHealReceivedFactor() const;
    //! \brief Factor on the cooldown of the attacks of the creature from its running role skill effects (HASTE).
    double getSkillAttackCooldownFactor() const;
    //! \brief Returns the own fighting creature within the range with the lowest health share that carries no effect
    //! of the name and source, nullptr if none.
    //! \param includeSelf True when the creature itself may be chosen.
    Creature* findWeakestFightingAlly(double range, const std::string& sourceId, const std::string& effectName,
        bool includeSelf) const;
    //! \brief Returns the own creature within the range (the creature itself included) with the lowest health share
    //! below the share, nullptr if none.
    Creature* findWeakestHurtAlly(double range, double belowShare) const;
    //! \brief Gives the target an absorb shield of percent of the own heal base for the turns, with the DEFENSE,
    //! HEAL_ON_BREAK and REFLECT properties of the skill.
    void giveSkillShield(Creature& target, const CreatureSkill& skill, double percent, double duration);
    //! \brief Gives the target a heal over time of percent of the own heal base spread over the turns, with the
    //! CLEANSE, MORE_ON_LOW, BURST_ON_LOW and EXTEND_ON_HIT properties of the skill.
    void giveSkillHealOverTime(Creature& target, const CreatureSkill& skill, double percent, double duration);
    //! \brief Ends the running bleeding and poison of the creature, with curses also the curses and burns.
    void cleanseDamageOverTime(bool curses);
    //! \brief Copies the running damage over time of the named attacker to the allies of the creature within the
    //! radius (SPREAD_DOT).
    void spreadDamageOverTimeOf(const std::string& attackerName, double radius);
    //! \brief True while a damage over time of the role skills runs on the creature.
    bool hasDamageOverTime() const;
    //! \brief MANA_DRAIN of the skill: the target loses the first number times the damage as mana and the creature
    //! gains it.
    void drainSkillMana(Creature& target, double damageDone, const CreatureSkill& skill);
    //! \brief Factor on the damage against the target from the rank properties EXECUTE, BONUS_VS_DOT,
    //! BONUS_VS_SLOWED, BONUS_VS_FROZEN, BONUS_VS_FLEEING and BONUS_VS_BACKLINE (of the skill when it has them, else
    //! of the passive skills of the creature).
    //! \param skill The skill that deals the damage (may be nullptr).
    double getSkillTargetDamageFactor(const Creature& target, const CreatureSkill* skill) const;
    //! \brief Deals one melee blow of the creature to the target with the factor on its damage (FLURRY, COUNTER).
    //! \param canCrit False when the blow cannot be critical.
    void skillMeleeBlow(Creature& target, double factor, bool canCrit, bool ko);
    //! \brief Moves the target the tiles away from the creature (towards it when towards is true) until something
    //! blocks the way; the Brace effect of the target shortens it. Returns false when there is no direction.
    bool pushSkillTarget(Creature& target, double tiles, bool towards);
    //! \brief The creature gives up the fight it runs now (LOSE_TARGET); the enemy it attacked drops to 0 on its aggro
    //! list, the other entries stay.
    void loseSkillFightTarget();

    //! \brief Server: the enemy creature source generated the amount of aggro against this creature; it is added to
    //! the entry of source on the aggro list. Nothing for an allied or the own creature, for a source that is knocked
    //! out or dead, or for an amount of 0 or less.
    void addAggro(const Creature& source, double amount);
    //! \brief Server: the enemy creature source acted against this creature without an amount (it blocked, parried or
    //! dodged a blow or shot of this creature): AggroPerAction on the entry of source.
    void addActionAggro(const Creature& source);
    //! \brief Returns the aggro of the named enemy on the aggro list, 0 when it has no entry.
    double getAggro(const std::string& creatureName) const;
    //! \brief Returns the aggro list: the enemy creatures that generated aggro against this creature, by name.
    inline const std::map<std::string, double>& getAggroList() const
    { return mAggroList; }
    //! \brief Returns the name of the enemy the creature attacks by its aggro list, empty when there is none.
    inline const std::string& getAggroTargetName() const
    { return mAggroTargetName; }
    //! \brief Drops the whole aggro list to 0 (the fight is over).
    void clearAggroList();
    //! \brief Server: the tank taunts this creature; its entry gets the taunt aggro (AggroRules::tauntAggro), so that
    //! it leads the list right after the taunt.
    void addTauntAggro(const Creature& tank);
    //! \brief Server: an action of the creature on the ally (a heal, a shield, a strengthening, a self buff) adds the
    //! amount of aggro for this creature on the list of every enemy in the fight (getEnemiesInFight).
    void addAggroOnEnemiesInFight(const Creature& ally, double amount);
    //! \brief Server: the enemy creatures in the fight of this creature and the ally (combat system A3, K-D4): living,
    //! not knocked out enemies on the map that are engaged with the side of the caster, that is the caster, the ally
    //! and every member of their groups: the enemy has one of them on its aggro list or as its current target, sees
    //! one of them (the sight of the whole group, as at the end of a fight), or is on the aggro list of one of them.
    std::vector<Creature*> getEnemiesInFight(const Creature& ally) const;
    //! \brief Server: the flat aggro of an action without an amount (AggroPerAction) once on the list of every enemy in
    //! the fight of the creature and of every ally its support skill protected or strengthened
    //! (noteSupportActionAlly); called after a support skill of the creature was used. Forgets the noted allies.
    void addSupportActionAggro();
    //! \brief Server: a support skill of the creature put a shield, a heal over time or a strengthening on the ally; the
    //! enemies in the fight of that ally get the action aggro too (addSupportActionAggro).
    void noteSupportActionAlly(const Creature& ally);
    //! \brief Server: a heal of the caster on this creature. When canCrit is true the heal rolls the critical chance of
    //! the caster and a critical heal is multiplied by CritDamageMultiplier; the hit points healed generate heal aggro
    //! for the caster on the lists of the enemies in the fight. Without a caster (a keeper spell, a potion) it is a
    //! plain heal without critical and without aggro.
    //! \return The hit points healed.
    double healFromCreature(Creature* caster, double amount, bool canCrit);
    //! \brief Server: the next damage this creature takes is a critical hit (its aggro gets AggroCriticalFactor). Set by
    //! the code that rolled the critical hit right before takeDamage, which consumes it.
    void markIncomingCritical();
    //! \brief Server: true when the last hit the creature took was blocked completely by its BLOCK property; resets the
    //! mark. A blocked hit is never critical.
    bool consumeSkillBlocked();
    //! \brief True when the creature fights at range (its role is a ranged fighter, a caster or a healer): it switches
    //! its target at AggroSwitchShareRanged instead of AggroSwitchShareMelee.
    bool isRangedAttacker() const;
    //! \brief DODGE_AREA of the creature: rolls the melee dodge against an area skill; true when it dodged.
    bool rollAreaDodge() const;
    //! \brief Lets the creature flee from the source for the turns (FEAR); nothing while it is immune to control.
    void fleeFromSkill(const Creature& source, double turns);
    //! \brief BURNING_GROUND of the skill: a zone of the first number of damage per turn (scaled like the skill tree
    //! spells) for the second number of turns within the third number of tiles of the tile.
    void addSkillBurningGround(const CreatureSkill& skill, Tile* tile);
    //! \brief Arms the next melee blow and remembers the skill whose rank properties act when it lands.
    void armStrike(double factor, const CreatureSkill* skill);
    //! \brief Returns the skill of the armed blow and forgets it (nullptr when none).
    const CreatureSkill* consumeStrikeSkill();
    //! \brief Rolls the parry of a PARRY_COUNTER skill of the creature against a melee blow.
    //! \param parrySkill Receives the skill that parried.
    //! \return true when the blow is parried.
    bool rollSkillParry(const CreatureSkill*& parrySkill) const;
    //! \brief CRIT_BEHIND of the creature: true when it strikes the target from behind.
    bool isSkillCriticalFromBehind(const Creature& target) const;
    //! \brief Acts on the rank properties after a melee blow of the creature on the target: the dodge properties of
    //! the target, the counter of a skill parry, the critical hit properties and the armed strike properties.
    void onSkillMeleeResult(Creature& target, DefenceChance::Outcome defence, bool critical, double damageDone,
        const CreatureSkill* strikeSkill, const CreatureSkill* parrySkill);
    //! \brief SLOW_ON_CRIT and PIERCE of the creature after a critical shot of it hit the target.
    void onSkillRangedCritical(Creature& target, double damageDone);
    //! \brief A heal over time of the creature healed someone (MANA_REFUND).
    void onSkillHealTick();
    //! \brief A damage over time of the creature killed its target (MANA_REFUND_ON_KILL).
    void onSkillDamageOverTimeKill();

    //! \brief Check whether a creature has earned one level. If yes, handle leveling it up
    void checkLevelUp();

    //! \brief Updates the lists of tiles within sight radius.
    //! And the tiles the creature can "see" (removing the ones behind walls).
    void updateTilesInSight();

    //! \brief Loops over the visibleTiles and adds all enemy creatures in each tile to a list which it returns.
    std::vector<GameEntity*> getVisibleEnemyObjects();

    //! \brief Loops over objectsToCheck and returns a vector containing all the ones which can be reached via a valid path.
    std::vector<GameEntity*> getReachableAttackableObjects(const std::vector<GameEntity*> &objectsToCheck);

    //! \brief Loops over objectsToCheck and returns a vector containing all the creatures in the list.
    std::vector<GameEntity*> getCreaturesFromList(const std::vector<GameEntity*> &objectsToCheck, bool workersOnly);

    //! \brief Loops over the visibleTiles and adds all allied creatures in each tile to a list which it returns.
    std::vector<GameEntity*> getVisibleAlliedObjects();

    //! \brief Loops over the visibleTiles and returns any creatures in those tiles
    //! allied with the given seat (or if invert is true, does not allied)
    std::vector<GameEntity*> getVisibleForce(Seat* seat, bool invert);

    //! \brief Conform: GameEntity functions handling covered tiles
    std::vector<Tile*> getCoveredTiles() override;
    Tile* getCoveredTile(int index) override;
    uint32_t numCoveredTiles() const override;

    //! \brief Conform: AttackableObject - Deducts a given amount of HP from this creature.
    //! \brief Share of the damage taken from the attacker: reduced when both fight inside an arena
    double getPitDamageFactor(GameEntity* attacker);

    //! brief Server side. True if the creature can take part in relationships: the option is on,
    //! it belongs to a keeper (no hero, no neutral creature), is not a worker and not a prisoner.
    bool canHaveRelationships() const;

    //! brief Server side. Reports a relationship event between two creatures of the same keeper. Does
    //! nothing if the option is off or one of them cannot have relationships.
    static void reportRelationshipEvent(RelationshipEvent event, Creature& creatureA, Creature& creatureB);

    //! brief Server side. Called right after a prisoner was converted to a new keeper: the creatures
    //! of that keeper that captured it become its first (negative) relationships.
    void startConvertedRelationships();

    //! brief Server side. Called when this creature was defeated: every pair of creatures of the
    //! killer's keeper that hit it recently (and the killer itself) fought together.
    void reportFightParticipants(Creature& killer);

    //! Server side. Defense added (or taken away) because of the creatures that fight next to this
    //! one, 0 if the option is off. Added to all three defense values.
    double getRelationshipCombatModifier() const;

    //! Server side. Adds a one-time mood change from a relationship event (grief, a slap seen, a friend near) to the
    //! stored mood, does nothing if the creature cannot have relationships. A loss is scaled by the sensitivity.
    void addRelationshipMood(double points);

    //! Server side. Called when this creature died: its friends grieve, and get a rage against
    //! the side of the killer (may be nullptr).
    void reportDeathToFriends(GameEntity* killer);

    //! Server side. Called when this creature was slapped: its friends that see it lose mood.
    void reportSlapToFriends();

    //! Server side. Called while this creature sleeps in its bed: a friend sleeping in a bed close by
    //! raises its mood a little.
    void reportSleepingNextToFriends();

    //! Server side. Called when this creature eats: a friend that eats at the same time close by
    //! raises its mood a little.
    void reportEatingWithFriends();

    //! Server side. Called when this creature starts to leave the dungeon unhappy: its best friend
    //! may leave with it (chance from the settings).
    void reportLeavingToBestFriend();

    //! Server side. Factor for the damage this creature deals to a creature of victimSeat: more
    //! than 1.0 while it is enraged about the death of a friend killed by that side.
    double getRelationshipRageFactor(const Seat* victimSeat) const;

    //! Server side. True if the creature is part of a nemesis brawl.
    inline bool isBrawling() const
    { return !mBrawlOpponent.empty(); }

    //! Server side. Starts a brawl with the opponent: both fight to knock the other one out
    //! (never to kill) until updateBrawl ends it.
    //! \param opponent The creature to brawl with.
    //! \param rampage True for the brawl of a rampage: this creature rampages, the opponent is its victim (it loses
    //! MoodRampageBrawlVictim when the brawl ends) and relationships do not have to be switched on.
    void startBrawl(Creature& opponent, bool rampage = false);

    //! Server side. Checks the end conditions of the brawl (low health, interrupted, too long).
    void updateBrawl();

    //! Server side. Ends the brawl of this creature and of its opponent: both calm down but stay
    //! angry, and the relationship gets worse.
    void endBrawl();

    //! Server side. True if the creature can start a brawl now (idle, not in a fight and not hurt).
    //! \param rampage True when the brawl is the brawl of a rampage, which does not need relationships to be on.
    bool canStartBrawl(bool rampage = false) const;

    //! \brief Server side. True while the creature rampages in its dungeon.
    inline bool isRampaging() const
    { return mRampageSecondsLeft > 0.0; }

    //! \brief Server side. True while the leave clock counts (the mood reached 0 and has not come back to the Upset level).
    inline bool isLeaveClockRunning() const
    { return mLeaveClockRunning; }

    //! \brief Server side. Game seconds the leave clock has counted.
    inline double getLeaveClockSeconds() const
    { return mLeaveClockSeconds; }

    //! \brief Server side. Game seconds the running rampage still lasts.
    inline double getRampageSecondsLeft() const
    { return mRampageSecondsLeft; }

    //! \brief Server side. The room tile the rampaging creature walks to and hits, nullptr if it has none.
    Tile* getRampageTarget() const;

    //! \brief Server side. Sets the room tile the rampaging creature hits and starts the count to the first hit.
    //! \param tile The target tile.
    void setRampageTarget(Tile* tile);

    //! \brief Server side. Forgets the room tile of the rampage (destroyed, sold or lost).
    void clearRampageTarget();

    //! \brief Server side. Resets the leave clock, ends a running rampage and turns back a creature that walks to its portal
    //! because of the draw (the mood is back at the Upset level, Make Happy, a Charisma item).
    void stopMoodDecision();

    //! \brief Server side. True if the keeper has a portal this creature can reach.
    bool hasReachableOwnPortal();

    //! \brief Server side. True while the creature walks to its portal because of the draw after one pay day at the
    //! bottom of its mood (not when the keeper dropped it on the portal or a friend follows it).
    inline bool isLeavingByMood() const
    { return mLeavingByMood; }

    //! \brief Server side. The creature that walks to its portal because of the draw found no portal it can reach: it draws
    //! again.
    void drawMoodDecisionAgain();

    //! Server side. Fills state with what has to be saved of the relationships of this creature
    //! (grief mood, rage, brawl). Returns false if there is nothing to save.
    bool getRelationshipState(RelationshipCreatureState& state) const;

    //! Server side. Restores what getRelationshipState saved. A saved brawl is only resumed
    //! when the opponent was restored too and both are able to fight again soon (see resumeBrawl).
    void setRelationshipState(const RelationshipCreatureState& state);

    //! Server side. Starts the brawl restored by setRelationshipState once both fighters can take
    //! part, gives up after a while.
    void resumeBrawl();
    //! \brief Applies damage and records actual hostile creature hits for regional script observers. On the server it
    //! also counts the attacked, incapacitated and killed events for the conditions of the level script and the
    //! creatures lost in the statistics of the seat.
    //! \brief Applies damage and drops hunting equipment immediately on knockout or death.
    double takeDamage(GameEntity* attacker, double absoluteDamage, double physicalDamage, double magicalDamage, double elementDamage,
        Tile *tileTakingDamage, bool ko) override;

    //! \brief Conform: AttackableObject - Adds experience to this creature; a boss gains none (it keeps the level of
    //! the level file).
    void receiveExp(double experience);

    //! \brief Gets the number of cooldown turns that really applies after the given skill was used.
    //! For the melee skill, the larger skill or held-weapon cooldown applies
    //! (weapons without one, like shields, are ignored). Without such a weapon, and for every other skill,
    //! it is the cooldown from the creature definition. The melee and ranged attacks then get shorter with the
    //! creature level (0.75 percent per level above 1, not rounded, never below 1 turn).
    //! \param skill The skill that was used.
    //! \return The cooldown in turns (may be a fraction) that is applied and shown on the recovery clock.
    double getAppliedCooldownNbTurns(const CreatureSkill& skill) const;

    //! \brief The mean damage per second of the creature against an undefended target (heart, rooms): its main attack
    //! line (the melee attack, or for a creature without one its first ranged attack), scaled as the fight scales it,
    //! times RawHitFactor of ai.cfg, divided by the applied cooldown and times the turns per second. No hit roll,
    //! avoidance, critical hit, item or strike factor.
    //! \return The damage per second, 0 for a creature without an attack line
    double getRawDamagePerSecond() const;

    //! \brief performs the given attack on the given target
    void useAttack(CreatureSkillData& skillData, GameEntity& entityAttack,
        Tile& tileAttack, bool ko, bool notifyPlayerIfHit);

    //! \brief Returns whether an action is queued; room-use queries also include its specialized work actions.
    bool isActionInList(CreatureActionType action) const;

    //! \brief Drops a hunter's boxed ghosts and releases its equipment without removing queued actions.
    void interruptGhostHunt();
    //! \brief Decision 658: a creature never stands on a wall. Server only. When the creature is found on a full tile (a
    //! wall) it is put on the nearest floor tile it can walk on, its path is dropped and the clients are told.
    //! \return true when the creature was moved
    bool keepOffWalls();
    //! \brief Rebinds a hunt when its equipment or occupied cauldron moves to another room.
    void transferGhostHuntRoom(const std::string& previous, const std::string& current, bool hook, bool empty);
    //! \brief Returns whether the current hunt wears its equipment.
    bool hasGhostBackpack() const { return mGhostBackpack; }
    //! \brief Copies the current hunting presentation into the replicated creature state.
    void refreshGhostHuntVisuals();
    //! \brief Advances the backpack, box and dynamic connecting beam on a client.
    void updateGhostHuntVisuals(double seconds);
    //! \brief Destroys this hunter's cosmetic scene objects and looping sound.
    void clearGhostHuntVisuals();
    //! \brief Shows or hides the trap's foot pedal at the hunter's feet and shapes the cable from the trap's plug to it.
    void updateGhostTrapCable(Ogre::SceneManager& scene, bool shown);
    //! \brief Shows the green suction stream at a share of the transfer (owner decision of 2026-11-28, see
    //! GhostTransferPath::stream) from the trap's opening up into the nozzle's mouth, or hides it for a share below 0.
    void updateGhostSuctionStream(Ogre::SceneManager& scene, double share, const Ogre::Vector3& opening,
        const Ogre::Vector3& mouth, double seconds);
    //! \brief Ends the generated pose layer of decision 936 (pick-up or put-in) and restores the skeleton blend mode.
    void stopGhostPose();
    //! \brief Pins all saved occupied cauldrons before the global equipment rebind pass.
    void restoreGhostHuntLayout();
    //! \brief Rebinds saved hunt reservations after every entity and crypt has loaded.
    void restoreGhostHunt();
    //! \brief Restores a pending hunt and awards its exact training-hall XP each turn.
    void upkeepGhostHunt();
    //! \brief Clears queued actions after releasing hunt ownership without destructor reentrancy.
    void clearActionQueue();

    //! \brief Computes the tiles visible for the creature and sends a message to the clients to mark those tiles. This function
    //! should be called on server side only
    void computeVisualDebugEntities();

    //! \brief Displays a mesh on all of the tiles in the list. This function should be called on client side only
    void refreshVisualDebugEntities(const std::vector<Tile*>& tiles);

    //! \brief Sends a message to the clients to stop displaying the tiles this creature sees
    void stopComputeVisualDebugEntities();

    //! \brief Destroy the meshes created by createVisualDebuggingEntities(). This function should be called on client side only
    void destroyVisualDebugEntities();

    //! \brief An accessor to return whether or not the creature has OGRE entities for its visual debugging entities.
    inline bool getHasVisualDebuggingEntities() const
    { return mHasVisualDebuggingEntities; }

    inline CreatureOverlayStatus* getOverlayStatus() const
    { return mOverlayStatus; }

    inline void setOverlayStatus(CreatureOverlayStatus* overlayStatus)
    { mOverlayStatus = overlayStatus; }

    //! \brief Get the text format of creatures in level files (already spawned at startup).
    //! \returns A string describing the IO format the creatures need to have in file.
    static std::string getCreatureStreamFormat();

    //! \brief Get a creature from a stream
    static Creature* getCreatureFromStream(GameMap* gameMap, std::istream& is);
    //! \brief Get a creature from a packet
    static Creature* getCreatureFromPacket(GameMap* gameMap, ODPacket& is);
    //! \brief Checks if the creature can be picked up. If yes, this function does the needed
    //! to prepare for the pickup (removing creature from GameMap, changing states, ...).
    //! Returns true if the creature can be picked up
    bool tryPickup(Seat* seat) override;

    //! \brief In a sandbox level, the player can pick up and drop the heroes of the hero seat
    bool isSandboxHeroFor(const Seat* seat) const;
    //! \brief Picks up the creature, leaving any carried portal stone on its current ground tile. It also counts the
    //! pickup in the statistics of the seat and the pickedup event for the level script.
    //! \brief Drops captured ghosts before the creature is lifted out of the world.
    void pickup() override;

    //! \brief Restores the in-hand state of a creature loaded from a save without pickup effects.
    void restoreInHand();
    bool tryDrop(Seat* seat, Tile* tile) override;
    //! \brief Drops the creature and clears stale lethal-shot credit when the knockout changes. It also counts the
    //! drop in the statistics of the seat.
    //! \brief Drops the creature without retaining interrupted hunting reservations.
    void drop(const Ogre::Vector3& v) override;
    bool resizeMeshAfterDrop() override;

    //! \brief sets the speed modifier (coef)
    void setMoveSpeedModifier(double modifier);
    void clearMoveSpeedModifier();

    //! \brief sets the defense modifier
    //! \brief Adds temporary defense bonuses to the natural level-scaled defenses.
    void setDefenseModifier(double phy, double mag, double ele);
    void clearDefenseModifier();

    //! \brief sets the strength modifier (coef)
    void setStrengthModifier(double modifier);
    void clearStrengthModifier();

    virtual double getAnimationSpeedFactor() const override
    { return mSpeedModifier; }

    //! \brief Walk clips keep up with the slower speed of tired and badly hurt creatures, hurt creatures breathe a little slower when standing (clients only)
    virtual double getClientPoseSpeedFactor() const override;

    //! \brief Clients only: blends the tile speed ratio of the walk clips (see mClientTileSpeedRatio)
    virtual void updateClientPose(double timeSinceLastFrame) override;

    //! \brief Clients only: a shot of an archer with the key BowDraw starts its draw clip at the release
    virtual void onClientClipStarted() override;

    //! \brief Clients only: runs the draw clip of an archer with the key BowDraw as its draw cycle (BowStringVisuals)
    virtual bool advanceClientClip(double clipSeconds, double gameSeconds) override;

    //! Client: resolves animated contact after all creatures have moved (decision 892)
    void updateDragTether();

    //! \brief Speed of the tile under the creature divided by its ground speed (1 when unknown), client side, no tired or hurt factor
    double getTileSpeedRatio() const;

    inline void jobDone(double val)
    {
        mWakefulness -= val;
        if(mWakefulness < 0.0)
            mWakefulness = 0.0;
    }
    //! \brief Advances the real job pause and refreshes its displayed countdown.
    inline bool decreaseJobCooldown()
    {
        if(mJobCooldown <= 0)
            return true;

        --mJobCooldown;
        mNeedFireRefresh = true;
        return false;
    }
    //! \brief Sets the existing job pause and records its duration for the progress ring.
    void setJobCooldown(int val);
    //! \brief Reports the existing one-turn interval between worker dig or claim steps without delaying work.
    void recordWorkerStepRecovery();
    inline int getJobCooldown() const
    { return mJobCooldown; }

    //! \brief Lowers the hunger by val (the creature ate) and raises the urge by UrgePerChicken (global.cfg [Dirt]).
    //! \param val The hunger the meal takes away.
    void foodEaten(double val);

    //! \brief The creature took a drink (server side): the thirst is 0, the urge rises by UrgeFromBeer or UrgeFromWater
    //! and a beer adds DrunkPerBeer to the drunkenness (global.cfg [Tavern]). The mood of a beer is the caller's job
    //! (addTavernMood).
    //! \param kind Water or beer.
    void drinkTaken(DrinkKind kind);

    //! \brief Returns the thirst (0 = not thirsty, 100 = parched).
    inline double getThirst() const
    { return mThirst; }

    //! \brief Sets the thirst (0 - 100, limited), used when a creature is loaded or by the console.
    void setThirst(double val);

    //! \brief Returns the turns that must still pass before the creature may start a leisure visit to a tavern (0 = may).
    inline int32_t getTavernCooldownTurns() const
    { return mTavernCooldownTurns; }

    //! \brief Sets the turns until the next leisure visit to a tavern (not below 0), used when a creature is loaded.
    void setTavernCooldownTurns(int32_t turns);

    //! \brief Server side. The creature just left a tavern: the cooldown of TavernLeisureCooldownTurns (rooms.cfg) starts.
    void startTavernCooldown();

    //! \brief Returns the drunkenness (0 = sober, 100 = dead drunk).
    inline double getDrunk() const
    { return mDrunk; }

    //! \brief Sets the drunkenness (0 - 100, limited), used when a creature is loaded.
    void setDrunk(double val);

    //! \brief Returns the turns a hangover still lasts (0 = none).
    inline double getHangoverTurns() const
    { return mHangoverTurns; }

    //! \brief Sets the turns a hangover still lasts (not below 0), used when a creature is loaded.
    void setHangoverTurns(double turns);

    //! \brief Returns true once the creature vomited in the current drunk episode (it vomits once per episode).
    inline bool getVomited() const
    { return mVomited; }

    //! \brief Sets whether the creature vomited in the current drunk episode, used when a creature is loaded.
    inline void setVomited(bool vomited)
    { mVomited = vomited; }

    //! \brief Mood points of the tavern the creature held in an old save (always 0 otherwise, the tavern now changes the
    //! stored mood). The value stays in the save and stream layout.
    inline double getTavernMood() const
    { return mTavernMood; }

    //! \brief Returns the turns the tavern mood lasts.
    inline double getTavernMoodTurns() const
    { return mTavernMoodTurns; }

    //! \brief Adds a one-time tavern mood change (a beer, a game, a hangover) to the stored mood.
    //! \param points The mood (negative for a malus). During a leisure visit to a tavern it counts toward the
    //! PleasureVisitMax of the visit, otherwise (a drink visit, a spectator, a hangover) it is a plain event.
    void addTavernMood(double points);

    //! \brief True if the creature is drunk enough to stagger (StaggerAt). On a client only the own seat's creatures
    //! know their drunkenness.
    bool isStaggering() const;

    //! \brief True while the creature has a hangover.
    inline bool isHungover() const
    { return mHangoverTurns > 0.0; }

    //! \brief Returns the factor on the room points and the experience the creature earns: HangoverWorkFactor
    //! during a hangover, else 1.
    double getHangoverWorkFactor() const;

    //! \brief Server side. The creature starts to sleep in its bed: with a drunkenness above HangoverAt it will
    //! wake up with a hangover.
    void sleepStarted();

    //! \brief Server side. The creature has slept until it is rested: a pending hangover starts now
    //! (HangoverTurns, mood HangoverMood once). A hangover that still runs is not shortened.
    void sleepEnded();

    //! \brief Mood points of the lava spa the creature held in an old save (always 0 otherwise, the spa now changes the
    //! stored mood). The value stays in the save and stream layout.
    inline double getSpaMood() const
    { return mSpaMood; }

    //! \brief Adds mood points of the lava spa to the stored mood; inside a spa visit they count toward the
    //! PleasureVisitMax of the visit.
    //! \param points The mood points to add (the jump of the bath start SpaMoodJump, one turn of a bath SpaMoodPerTurn).
    void addSpaMood(double points);

    //! \brief Takes over the spa mood an old save held, used when a creature is loaded from such a save.
    //! \param val The mood points.
    void setSpaMood(double val);

    //! \brief Returns the turns the relaxation after a bath still lasts (0 = not relaxed).
    inline double getRelaxTurns() const
    { return mRelaxTurns; }

    //! \brief Sets the turns the relaxation still lasts (not below 0), used when a bath ends and when a creature is loaded.
    //! \param turns The turns left.
    void setRelaxTurns(double turns);

    //! \brief True while the creature is relaxed after a bath.
    inline bool isRelaxed() const
    { return mRelaxTurns > 0.0; }

    //! \brief Returns the factor on the room points and the experience the creature earns: SpaRelaxWorkFactor
    //! while it is relaxed, else 1. It is used at the places where the hangover factor is used and never in combat.
    double getRelaxWorkFactor() const;

    //! \brief True while the creature has a running pleasure buff (Relaxed or Pleasure). A creature with a pleasure
    //! buff looks for no pleasure room and enters none, and no pleasure room gives it new mood.
    bool hasPleasureBuff() const;

    //! \brief Returns the turns the given pleasure room is still closed to the creature (0 = open). The spa lock is the
    //! relaxation, the tavern lock the leisure cooldown, the others are kept in the room locks.
    //! \param kind The pleasure room.
    double getRoomLockTurns(PleasureRoomKind kind) const;

    //! \brief True while the given pleasure room is closed to the creature (only that room).
    //! \param kind The pleasure room.
    inline bool isRoomLocked(PleasureRoomKind kind) const
    { return getRoomLockTurns(kind) > 0.0; }

    //! \brief True when the creature may look for and enter the given pleasure room: no running pleasure buff and
    //! the room is not locked.
    //! \param kind The pleasure room.
    bool canUsePleasureRoom(PleasureRoomKind kind) const;

    //! \brief Server side. Closes the given pleasure room to the creature for the given turns.
    //! \param kind The pleasure room.
    //! \param turns The turns the lock lasts, 0 or less changes nothing.
    void startRoomLock(PleasureRoomKind kind, double turns);

    //! \brief Server side. A visit to the given pleasure room begins: the mood gained inside the room starts at 0.
    //! \param kind The pleasure room.
    void beginPleasureVisit(PleasureRoomKind kind);

    //! \brief Server side. Adds mood gained or lost inside the room of the running visit. A gain is cut so that the
    //! visit gains at most PleasureVisitMax in total; a loss is taken as it is and lowers what the visit gained.
    //! Without a running visit to that room, or with a running pleasure buff, a gain is not given.
    //! \param kind The pleasure room.
    //! \param points The mood change, negative for a loss.
    void addPleasureMood(PleasureRoomKind kind, double points);

    //! \brief True when the running visit to the given room has gained PleasureVisitMax, so the visit ends.
    //! \param kind The pleasure room.
    bool isPleasureVisitFull(PleasureRoomKind kind) const;

    //! \brief Server side. A spectator watches a fight in the arena for one turn: the visit starts with the first
    //! turn, ends when the creature has not watched for a few turns, and counts toward PleasureVisitMax.
    //! \param points The mood of the turn (PitMoodSpectator per turn).
    void addPitSpectatorMood(double points);

    //! \brief Server side. The running visit to the given room ends. A visit that gained mood starts the pleasure buff
    //! (PleasureBuffMood over the given turns) and closes the room for the given turns. A visit that gained nothing
    //! only closes the room when lockWithoutGain is set. Nothing happens without a running visit to that room.
    //! \param kind The pleasure room.
    //! \param buffTurns The turns the pleasure buff runs.
    //! \param lockTurns The turns the room stays closed.
    //! \param lockWithoutGain True when the room is closed also if the visit gained no mood.
    void finishPleasureVisit(PleasureRoomKind kind, double buffTurns, double lockTurns, bool lockWithoutGain);

    //! \brief Server side. The running visit to the given room ends with the buff turns of SpaRelaxTurns and the lock
    //! turns of the room as the configuration says (TavernLeisureCooldownTurns, CasinoVisitLockTurns,
    //! TempleVisitLockTurns, ArenaVisitLockTurns).
    //! \param kind The pleasure room.
    //! \param lockWithoutGain True when the room is closed also if the visit gained no mood.
    void finishPleasureVisit(PleasureRoomKind kind, bool lockWithoutGain);

    //! \brief True when a pleasure visit runs or a casino, temple or arena lock is closed, so there is something to save.
    bool hasPleasureState() const;

    //! \brief Returns how many of the next tiles the creature enters outside a pool still get a share of the mud
    //! it carries out of a bath.
    inline int32_t getSpaMudTilesLeft() const
    { return mSpaMudTilesLeft; }

    //! \brief Sets the number of tiles that still get mud (not below 0), used when a bath ends and when a creature is loaded.
    //! \param tiles The number of tiles left.
    void setSpaMudTilesLeft(int32_t tiles);

    //! \brief Server side. True when the creature wants a lava spa bath now: it is no worker, not in prison, not in
    //! the hand and has a hangover, or is Upset, Angry or Furious with its relaxation run out.
    bool wantsSpaBath() const;

    //! \brief Server side. Called when an Upset (or worse) creature looked for a pleasure room and found none to use. When the
    //! keeper has no pleasure room the creature may use at all (a room that is only locked, busy or far away still counts as
    //! one), the keeper is told that the creature wishes for the pleasure room it likes most (cosmetic only: a post of the
    //! Dungeonbook). The wish is told again every 120 seconds while the keeper still has none.
    void notePleasureWish();

    //! \brief Server side. A creature that reached the training limit of the training hall and can only progress in an arena
    //! is bored when its keeper has no arena: the keeper is told that the creature wishes for an arena (cosmetic only: a post
    //! of the Dungeonbook), whatever the mood level of the creature. It shares the wish pause of notePleasureWish.
    void noteArenaWish();

    //! \brief Server side. Starts a jump from the position of the creature to the target and tells the clients
    //! that see it (see sendJumpNotification). The jump lasts SpaJumpTurns turns and reaches SpaJumpHeight tiles.
    //! \param target The point the creature lands on.
    void startJump(const Ogre::Vector3& target);

    //! \brief Server side, once per turn while the creature jumps: moves it one step along the arc; the last step
    //! puts it on the target.
    void continueJump();

    //! \brief True while the creature is in a jump (on the server until its last step, on a client until the arc is over).
    inline bool isJumping() const
    { return mJumpTurnsLeft > 0; }

    //! \brief Server side. Ends a running jump where the creature is (the bath it belongs to was broken off) and puts a
    //! living creature that is on the map back on the floor, so that it does not stay in the air. A client ends its arc
    //! by itself as soon as the clip of the creature is no longer the jump clip (see update).
    void cancelJump();

    //! \brief Returns the turns of the running jump that are left (0 = no jump); the room saves them.
    inline uint32_t getJumpTurnsLeft() const
    { return mJumpTurnsLeft; }

    //! \brief Server side. Goes on with a jump that has just been started again (startJump) at the turn it had when the
    //! room was saved: moves the creature along the arc to that turn and tells the clients.
    //! \param turnsLeft The turns of the jump that are left; a value of 0 or not below the length of the jump changes nothing.
    void resumeJump(uint32_t turnsLeft);

    //! \brief Server side. Marks whether the creature sits in a lava spa bath. While it does, the spa mood does not
    //! change (the bath gives its mood per turn up to PleasureVisitMax); this flag only marks that the bath runs.
    //! \param bathing True while the bath runs.
    inline void setSpaBathing(bool bathing)
    { mSpaBathing = bathing; }

    //! \brief Client side. Starts the arc that the server told: the clip Jump and the interpolated position.
    //! \param from The start of the jump.
    //! \param to The landing point.
    //! \param turns The length of the jump in turns.
    //! \param elapsed The turns of the jump that have passed already.
    void startJumpFromServer(const Ogre::Vector3& from, const Ogre::Vector3& to, uint32_t turns, Ogre::Real elapsed);

    //! \brief Client side: puts the Jump clip of a running jump at the phase of the arc (loaded game, seat that gains sight,
    //! every frame), so the clip does not start again in the middle of the arc.
    void showJumpClipPhase();

    //! \brief Client side, every frame: while a bather walks its leg over the rim of a spa pool (clips SpaStepIn and
    //! SpaStepOut, see RoomSpa::walkBather) it is lifted over the rim and its step clip shows the point of the step it has
    //! reached, so that it sinks into the mud behind the rim or rises out of it (decision 902(3)). Off such a leg the
    //! lift is taken away again.
    void updateSpaStepLift();

    //! \brief Hook for a later bathing room: the creature is clean again (creature dirt 0).
    void washed();

    //! \brief Raises the urge (0 - 100) by value, server side. Rogue creatures have no urge.
    void increaseUrge(double value);

    //! \brief Sets the urge (0 - 100, limited), used when a creature is loaded.
    void setUrge(double val);

    //! \brief Server side. Makes the creature relieve itself where it stands: a squat of ToiletUseTurns turns and a pile
    //! on the floor afterwards. In a treasury, the dungeon heart room or a temple it first steps out of the room.
    //! The urge is 0 afterwards.
    void relieve();

    //! \brief Server side, once per turn. At UrgeRelieve the creature relieves itself (not while it fights, is held in the
    //! hand, KO, dragged, possessed or already on a toilet seat; then at the first turn after that). From UrgeOnTheWay on,
    //! a creature that walks over a free toilet seat of a room it may use stops and uses it.
    //! \brief Starts toilet use without interrupting lying patients.
    void handleUrge();

    //! \brief Returns the urge to use a toilet (0 = none, 100 = cannot hold it any longer).
    inline double getUrge() const
    { return mUrge; }

    //! \brief Raises the dirt the creature carries (0 - 100) by value, server side.
    void increaseCreatureDirt(double value);

    //! \brief Sets the dirt the creature carries (0 - 100, limited), used when a creature is loaded.
    void setCreatureDirt(double val);

    //! \brief Returns the dirt the creature carries (0 = clean, 100 = filthy).
    inline double getCreatureDirt() const
    { return mCreatureDirt; }

    //! \brief Sets the hunger (0 = full, 100 = starving), server side
    inline void setHunger(double val)
    {
        mHunger = val;
        if(mHunger < 0.0)
            mHunger = 0.0;
        else if(mHunger > 100.0)
            mHunger = 100.0;
    }

    //! \brief Tells whether the creature can go through the given tile.
    bool canGoThroughTile(Tile* tile) const;

    //! \brief Keeps own knockout bed/infirmary eligibility and refuses decaying or consumed bodies.
    virtual EntityCarryType getEntityCarryType(Creature* carrier) override;
    //! \brief Pauses the body lie time while a worker carries it.
    virtual void notifyEntityCarryOn(Creature* carrier) override;
    //! \brief Resumes body lie time at the delivery or interrupted carry position.
    virtual void notifyEntityCarryOff(const Ogre::Vector3& position) override;
    //! \brief Pauses and records a corpse transport while it is pulled on the map.
    void notifyCorpseDragStart(const Creature& carrier, bool forced);
    //! \brief Resumes the corpse timer after its ground transport ends.
    void notifyCorpseDragEnd();

    //! \brief Server side. True if the creature is knocked out to death and a worker may pull it to its
    //! bed: alive, own bed in a dormitory of its seat, no hostile creature close, not in jail, not
    //! possessed or in the hand. Without an own bed it is not moved at all.
    bool isKoToDeathForBedPull() const;

    //! \brief True if the creature owns a bed (home tile) in a dormitory of its seat
    bool hasOwnBedInDormitory() const;

    //! \brief Server side. True while a worker pulls this creature over the ground
    inline bool isBeingDragged() const
    { return mIsBeingDragged; }

    //! \brief Server side. A worker starts pulling this creature by the legs: it stops what it did, stays on the
    //! map and lies on the ground (clip dragged_anim). It moves with the paths the worker gives it.
    //! \param pullerDirtFactor DirtFactor of the pulling worker, used for the trail dirt of the pulled creature
    void notifyDragStart(const Creature& worker, double pullerDirtFactor);

    //! \brief Server side. The worker stopped pulling (arrived, gave up, the creature died or was picked up):
    //! starts the pause before it can be pulled again
    void notifyDragEnd();

    //! \brief Ends hand contact before the independent laying path begins.
    void notifyDragLaying();

    //! \brief Server side. Walks the worker to the tile with the clip of a worker that pulls somebody (drag_anim)
    //! and without queuing a walk action, so the caller keeps its turn. Returns false if there is no way.
    bool setDragDestination(Tile* tile);

    //! \brief Server side. True if a living creature of a seat that is not allied is within the radius (tiles)
    bool isHostileNear(double radius) const;

    bool canSlap(Seat* seat) override;
    //! \brief Server side: the creature is slapped. It also counts the slap in the statistics of the seat and the
    //! slapped event for the level script.
    void slap() override;

    //! \brief Server side. Plays the shared sound of the event at the creature for the seats that see it and, for the
    //! events with an own sound of the class (pickup, drop, attack, death, slap, drink), that own sound with it.
    void fireCreatureSound(CreatureSound sound);
    //! \brief Server side. Plays only the own sound of the class for the given category at the creature for the seats
    //! that see it. Nothing plays when the class has no sound of that category or the same category played less than
    //! its minimum gap ago (so frequent events do not repeat the sound constantly).
    void fireCreatureVoice(CreatureVoice voice);
    //! \brief Tells the clients that see this creature that it was hit, so they can show the reaction.
    //! weaponClash is true when both fighters carry weapons, bodyDamage when the hit did damage.
    void fireCombatImpact(bool weaponClash, bool bodyDamage,
        const Ogre::Vector3& attackerPosition);
    //! \brief Tells the clients that see this creature that it starts to eat the given chicken.
    void fireChickenFeeding(const std::string& chickenName,
        const Ogre::Vector3& chickenPosition);

    //! \brief Sends a cosmetic event to the human players that see the creature (and negotiated cosmetic events).
    //! With alliedOnly, only to the keeper of the creature and its allies. It only reports, it changes nothing.
    void fireCosmeticEvent(const CosmeticEvent& event, bool alliedOnly);
    //! \brief Sends a cosmetic event of the given kind with this creature as subject
    void fireCosmeticEvent(int32_t type, int32_t value, int32_t value2, bool alliedOnly);
    //! \brief This creature was just hit by a blow or a shot of the attacker (cosmetic event hitResult). damageDone
    //! is what takeDamage returned and rawDamage the damage before the defense; missile tells a shot from a
    //! melee blow. Only reports what the damage calculation gave, it changes nothing. With critical set, a blow that
    //! did damage is reported as CosmeticHitResult::critical instead of hit or glanced.
    void fireHitResult(const std::string& attackerName, double damageDone, double rawDamage, bool missile,
        bool critical = false);
    //! \brief Tells the keepers who see this creature that it landed a critical hit on a building or a wall (cosmetic
    //! event hitResult with the value critical and an empty mObject, so the client plays the feedback on this creature).
    //! \param kind "melee", "missile" or "dig" (mText of the event).
    //! \param position The position of the struck building or wall tile.
    void fireCriticalOnStructure(const std::string& kind, const Ogre::Vector3& position);
    //! \brief This creature was just hit by a critical spell or area damage of the attacker (cosmetic event hitResult
    //! with the value critical, mText "spell"). Used where the damage is done later by an effect, so there is no
    //! damage share to report. Only reports, it changes nothing.
    void fireCriticalSpell(const std::string& attackerName);
    //! \brief Reports a missed melee blow or missile without changing combat timing.
    void fireHitMissed(const std::string& attackerName, bool missile = true);
    //! \brief Server: this creature is about to strike at the target in the given direction and turns to it first
    //! (cosmetic event attackTurn). Only reports, it changes nothing.
    void fireAttackTurn(const std::string& targetName, const Ogre::Vector3& direction);
    //! \brief Tells the keepers who see this creature that it avoided a landed blow or shot.
    void fireHitDefended(const std::string& attackerName, DefenceChance::Outcome outcome, bool missile = false);
    //! \brief Server only: rolls the configured avoidance kind after a landed blow or shot, before its damage is
    //! calculated. Only a living, not knocked out creature on the map that nobody holds or drags, and that no
    //! keeper possesses, can defend itself. Gives DefenceChance::none if MeleeDodgeParry is off.
    //! The parry chance comes from the carried weapon (larger chance with two weapons); parry is melee only.
    //! Shield carriers use the shield block settings and require an actual shield.
    DefenceChance::Outcome rollMeleeDefence(bool missile = false) const;
    //! \brief Server only: rolls a shot or blow against this defender using saved attacker stats.
    //! Possessed attackers always hit; the defender's avoidance is resolved separately.
    bool rollAttackHit(double attackRating, uint32_t attackerLevel, bool possessed) const;
    //! \brief The creature found no job again: tells the keeper when it has waited as long as the game
    //! counts as frustrated (cosmetic only)
    void fireImpatientIfNeeded();
    //! \brief The creature arrived through a portal: tells the keeper what mood it would have (cosmetic only)
    void fireArrivalEvent();

    void itsPayDay();

    inline const std::vector<Tile*>& getVisibleTiles() const
    { return mVisibleTiles; }

    inline const std::vector<Tile*>& getTilesWithinSightRadius() const
    { return mTilesWithinSightRadius; }

    inline const std::vector<GameEntity*>& getVisibleEnemyObjects() const
    { return mVisibleEnemyObjects; }

    inline const std::vector<GameEntity*>& getVisibleAlliedObjects() const
    { return mVisibleAlliedObjects; }

    inline const std::vector<GameEntity*>& getReachableAlliedObjects() const
    { return mReachableAlliedObjects; }

    inline const std::vector<std::unique_ptr<CreatureAction>>& getActions() const
    { return mActions; }
    //! \brief Returns whether a one-task hand-drop transport is running.
    bool hasForcedWorkerCarry() const;

    inline double getWakefulness() const
    { return mWakefulness; }

    inline void increaseWakefulness(double value)
    {
        mWakefulness += value;
        if(mWakefulness > 100.0)
            mWakefulness = 100.0;
    }

    void decreaseWakefulness(double value);

    inline double getHunger() const
    { return mHunger; }

    //! \brief Returns any wage still owed, retaining partial payments from a fractional pile.
    inline double getGoldFee() const
    { return mGoldFee; }

    //! \brief Returns the number of unpaid wages.
    uint32_t getMissedWages() const { return mMissedWages; }

    //! \brief Records the number of unpaid wages.
    void setMissedWages(uint32_t count) { mMissedWages = count; }

    //! \brief Credits the exact amount of wage received.
    void decreaseGoldFee(double value)
    {
        mGoldFee -= value;
        if(mGoldFee < 0)
            mGoldFee = 0;
    }

    //! \brief Gold given by the player. It pays the whole wage owed until the next pay day
    //! (clearing the pay day annoyance). Never more than the wage owed is used and there is
    //! no credit. Returns the gold that was used, the rest is left to the caller.
    double receiveTreat(double gold)
    {
        double used = (gold < mGoldFee) ? gold : mGoldFee;
        if(used <= 0)
            return 0;

        mGoldFee = 0;
        mMissedWages = 0;
        mMoodCooldownTurns = 0;
        return used;
    }

    //! \brief Returns purse gold without discarding fractional admissions.
    inline double getGoldCarried() const
    { return mGoldCarried; }

    inline void resetGoldCarried()
    { mGoldCarried = 0; mGoldStolen = 0; }

    //! \brief Adds or spends purse gold, including fractional admission fees. Spending takes the other gold first
    //! and the stolen gold last, so the stolen part never exceeds the purse.
    inline void addGoldCarried(double gold)
    {
        mGoldCarried += gold;
        clampGoldStolen();
    }

    //! \brief Gold that was stolen (from the ground or by a level script) and is still carried, part of the purse.
    inline double getGoldStolen() const
    { return mGoldStolen; }

    //! \brief Adds stolen gold to the purse and to the stolen part.
    inline void addGoldStolen(double gold)
    {
        if(gold <= 0)
            return;
        mGoldCarried += gold;
        mGoldStolen += gold;
        clampGoldStolen();
    }

    //! \brief Sets the stolen part from a save or a packet; it never exceeds the purse.
    inline void setGoldStolen(double gold)
    {
        mGoldStolen = gold;
        clampGoldStolen();
    }

    //! \brief Keeps the stolen part between 0 and the purse.
    inline void clampGoldStolen()
    {
        if(mGoldStolen > mGoldCarried)
            mGoldStolen = mGoldCarried;
        if(mGoldStolen < 0)
            mGoldStolen = 0;
    }

    //! \brief Returns how much gold the creature can carry before it has to haul it to a treasury: MaxGoldCarryable
    //! x (1 + GoldCarryPerStrength x (Strength - start Strength)) x (1 + carry% / 100), rounded down (0 for a
    //! creature that cannot carry gold).
    int32_t getGoldCapacity() const;

    //! \brief Adds gold proceeds or subtracts a payment, preserving the saved fractional balance.
    //! \return The signed whole amount applied to carried gold.
    int32_t addGoldCarriedFraction(double gold);

    inline uint32_t getOverlayHealthValue() const
    { return mOverlayHealthValue; }

    inline uint32_t getOverlayMoodValue() const
    { return mOverlayMoodValue; }

    //! \brief Called on the client when the creature was added to or is about to be removed
    //! from the game map, updates the roster version of the creature profiles and, for a
    //! creature of the local player, adds an arrival or a leaving/death post to the feed.
    void socialCreatureAdded();
    void socialCreatureRemoved();

    //! \brief Adds a post of this category to the feed if the creature belongs to the local player.
    void socialEvent(social::PostCategory category, const std::string& other = std::string());

    //! \brief Client side. The creature of the local player entered a filthy room: posts about it unless it posted about
    //! the same room less than FilthyPostSeconds ago.
    //! \param roomName The name of the filthy room.
    void socialFilthyRoom(const std::string& roomName);

    //! \brief Client side. The server told that a lasting mood problem of this creature started or ended, or that it wishes
    //! for a pleasure room or can use one now: adds the complaint, wish or thank-you post if the creature belongs to the
    //! local player (see CosmeticEventType::moodPost).
    //! \param kind The CosmeticMoodPostKind.
    //! \param value The CosmeticMoodCause (complaint, problem ended) or the RoomType of the pleasure room (wish, wish met).
    void socialMoodPost(int32_t kind, int32_t value);

    inline int32_t getNbTurnsWithoutBattle() const
    { return mNbTurnsWithoutBattle; }

    inline void setNbTurnsWithoutBattle(int32_t nbTurnsWithoutBattle)
    { mNbTurnsWithoutBattle = nbTurnsWithoutBattle; }

    //! \brief Adds the mood points the casino gives to the creature (positive) or takes from it (negative) to the stored mood
    void addCasinoMood(double points);

    //! \brief Returns the admission mood an old save held (always 0 otherwise, the admission now changes the stored
    //! mood). The value stays in the save and stream layout.
    double getInfirmaryMood() const { return mInfirmaryMood; }
    //! \brief Adds the mood of an infirmary admission to the stored mood: InfirmaryMoodWageShare of the wage of the
    //! creature, plus when the keeper paid, minus when the creature paid.
    //! \param creaturePaid True if the creature paid the admission itself.
    void setInfirmaryAdmissionMood(bool creaturePaid);

    inline GameEntity* getCarriedEntity() const
    { return mCarriedEntity; }

    //! \brief Client side only: true while the carry message of the server is in effect for this creature
    inline bool getClientCarrying() const
    { return mClientCarrying; }

    inline void setClientCarrying(bool carrying)
    { mClientCarrying = carrying; }

    void carryEntity(GameEntity* carriedEntity);

    void releaseCarriedEntity();

    bool hasActionBeenTried(CreatureActionType actionType) const;

    void pushAction(std::unique_ptr<CreatureAction>&& action);
    void popAction();

    void fireCreatureRefreshIfNeeded();

    //! \brief Reports a collected fee using the client profile name.
    void fireChatMsgTookFee(int goldTaken);
    //! \brief Reports departure using the client profile name.
    void fireChatMsgLeftDungeon();
    //! \brief Reports imminent departure using the client profile name.
    void fireChatMsgLeavingDungeon();
    //! \brief Reports loss of control using the client profile name.
    void fireChatMsgBecameRogue();
    //! \brief Reports a rampage using the client profile name.
    void fireChatMsgRampaging();
    //! \brief Reports unhappiness using the client profile name.
    void fireChatMsgUnhappy();
    //! \brief Reports fury using the client profile name.
    void fireChatMsgFurious();

    //! \brief Load creature definition according to @mDefinitionString
    //! This should be called before createMesh. This was formerly in CreateMesh
    //! but is now split out since this is needed on the server, while the mesh isn't.
    //! This is normally called by the constructor, but creatures loaded from the map files
    //! use a different constructor, and this is then called by the gameMap when other details have been loaded.
    //! \brief Resolves the definition and preserves explicitly saved revival needs.
    void setupDefinition(GameMap& dtc, const CreatureDefinition& defaultWorkerCreatureDefinition);

    //! \brief Server side. Chooses the Dungeonbook appearance: random on the first spawn (no duplicate among
    //! the creatures of the same seat), stable from the name for loaded creatures that have none, and
    //! replaces options that no longer exist. Does nothing without catalog id or manifest.
    void assignAppearance(bool firstSpawn);

    //! \brief Server side, called from doUpkeep while the creature has no appearance. Tries again every
    //! few turns (the manifest may be available now), and sends a new appearance once to the clients
    //! that already know the creature.
    void retryAppearance();

    //! Called on server side to add an effect (spell, slap, ...) to this creature
    void addCreatureEffect(CreatureEffect* effect);

    //! Called on server side to add a presentation-only particle effect. A negative number of turns means
    //! that the effect stays until something ends it (see GameEntity::endParticleEffectsByScript).
    void addParticleEffect(const std::string& effectScript, int32_t nbTurns);

    bool removeCreatureEffect(CreatureEffect* effectForDeletion);

    //! \brief Returns true (server side) if the creature is temporarily converted by the Defector spell
    bool isDefector() const;

    //! \brief Returns true if the creature is temporarily turned into a chicken by the Hexen Hen spell. On server
    //! side, it is deduced from the active effect. On client side, from the state sent by the server
    bool isHexenHen() const;

    //! \brief Returns true (server side) if the creature is paralysed by the Freeze trap. A frozen creature
    //! can neither move nor fight
    bool isFrozen() const;

    //! \brief Returns true (server side) if the creature is made invisible by the Invisible skill or the Invisibility
    //! spell. Enemy creatures do not target an invisible creature
    bool isInvisible() const;

    //! \brief Returns true if the creature is made invisible by the Invisibility spell: on the server side from the
    //! running effect, on the client side from the state the server sent. Its enemies do not see it (the server does
    //! not send it to them) and their creatures, aiming traps and spells cannot target it; tile traps still hit it.
    bool isSpellInvisible() const;

    //! \brief Server side. Ends the Invisibility spell on the creature; called when it starts an attack or uses a
    //! skill against an enemy. The Invisible skill (Shadow Veil) is not touched.
    void endSpellInvisibility();

    //! \brief Only the seats allied to the creature get it while the Invisibility spell hides it; every seat that
    //! sees the tile gets it otherwise (see GameEntity::notifySeatsWithVision).
    void notifySeatsWithVision(const std::vector<Seat*>& seats, NodeType nt = NodeType::MTILES_NODE) override;

    //! \brief True (server side) while the creature is sick with the plague of the Plague spell.
    inline bool isPlagueSick() const
    { return mPlagueSick; }

    //! \brief True if the creature can get sick with the plague: a living creature that is no worker (workers are
    //! magic beings) and no champion (it cannot be hurt).
    bool canCatchPlague() const;

    //! \brief Server side. Makes the creature sick with the plague when it can catch it and is not sick yet.
    //! \param sourceSeatId The id of the seat that cast the plague (its research sets the damage), -1 when unknown.
    //! \return true when the creature got sick by this call.
    bool catchPlague(int32_t sourceSeatId);

    //! \brief Server side. Cures the plague (the creature was admitted to an infirmary cot) and ends its green look.
    void curePlague();

    //! \brief Name of the mesh to display (the chicken mesh while the creature is a chicken)
    const std::string& getCurrentMeshName() const;

    //! \brief Called on server side to tell that something changed that needs to be sent to the clients
    void requestRefresh()
    { mNeedFireRefresh = true; }

    //! \brief Called on client side. Replaces the displayed mesh if the chicken state changed
    void updateHexenHenMesh();

    //!\brief Returns true if the creature has an active slap effect
    bool hasSlapEffect() const
    { return mActiveSlapsCount > 0; }

    void addActiveSlapCount()
    { ++mActiveSlapsCount; }

    void removeActiveSlapCount()
    { --mActiveSlapsCount; }

    virtual void correctEntityMovePosition(Ogre::Vector2& position) override;

    //! \brief Called on client side and server side. true if the creature is hurt and false
    //! if at max HP or above
    bool isHurt() const;

    //! \brief Called on client side and server side. true if the creature is ko and false if not
    bool isKo() const;
    bool isKoDeath() const;
    bool isKoTemp() const;

    //! \brief Called on client side and server side. true if the creature is in prison and false if not
    bool isInPrison() const;

    //! Checks if the creature current walk path is still valid. This will be called if tiles passability changes (for
    //! example if a door is closed)
    void checkWalkPathValid(bool includeWalkDistortion = false);

    //! \brief True if the creature is tired: on the server when its wakefulness is at or below the configured
    //! limit, on the client when the mood bit Tired is set.
    bool isTired() const;

    //! \brief Share of its normal speed this creature walks at because it is badly hurt (1 = not slowed).
    //! Uses the health stage that server and clients both know, so both move it at the same speed
    double getLowHealthWalkFactor() const;

    //! \brief True if a creature with this health stage counts as badly hurt for walking (the stage test of
    //! getLowHealthWalkFactor, without the factor). The client shows the clip WalkHurt for it
    static bool isLowHealthWalkStage(uint32_t healthStage);

    //! \brief True if this creature is badly hurt for walking (see isLowHealthWalkStage)
    bool isLowHealthWalking() const
    { return isLowHealthWalkStage(mOverlayHealthValue); }

    bool isHungry() const;

    //! \brief Returns whether an urgent need interrupts the current activity.
    bool needInterrupt(bool servingNeed) const;

    //! \brief Clears knockout, lethal-shot credit and the prior fight item-drop guard after recovery or revival.
    void resetKoTurns();

    //! \brief Knocks the creature out so that it can be carried away (used when
    //! the last enemy standing in an arena has won its fights)
    void knockOutToDeath();

    //! \brief Knocks the creature down for the given number of turns (server side). Does nothing if dead or KO.
    //! \param nbTurns How many turns the creature stays knocked down; values of zero or less are ignored.
    void stun(double nbTurns);

    //! \brief Called when the creature is set in jail by dropping or brought by
    //! a worker. if prison is nullptr, the creature is freed
    void setInJail(Room* prison);

    inline Seat* getSeatPrison() const
    { return mSeatPrison; }

    inline bool isInContainment() const
    { return (mSeatPrison != nullptr); }

    //! \brief Adds the relief of one turn of praying in a temple to the stored mood.
    //! \param relief The mood points of the turn (TemplePrayerReliefPerTurn).
    void addPrayerRelief(double relief);

    //! \brief Make Happy special: clears the annoyance the creature has gathered and sets the stored mood to the maximum;
    //! a running leave clock is reset and a running rampage ends
    void removeAnnoyance();

    //! \brief Make Unhappy special: takes MakeUnhappyMoodJump from the stored mood at once and starts a debuff of
    //! MakeUnhappyMoodFall over MakeUnhappyTurns turns
    void makeUnhappy();

    //! \brief Brawl end of two creatures that fought each other: the stored mood is at most the mood of an angry creature
    void makeAngry();

    inline int32_t getNbTurnsTorture() const
    { return mNbTurnsTorture; }

    inline void increaseTurnsTorture()
    {
        ++mNbTurnsTorture;
        mTorturedThisTurn = true;
    }

    inline int32_t getNbTurnsPrison() const
    { return mNbTurnsPrison; }

    inline void increaseTurnsPrison()
    { ++mNbTurnsPrison; }

    //! \brief Takes mood points from the stored mood (the torture chamber adds a negative amount every turn). Captive
    //! rates are not scaled by the sensitivity.
    //! \param points The mood points to add.
    inline void addTortureMood(double points)
    { changeStoredMood(points); }

    //! \brief Clears the counter of the turns the creature has been broken in the torture chamber.
    inline void resetTortureMood()
    {
        mTortureBrokenTurns = 0;
    }

    //! \brief Takes mood points from the stored mood (the prison adds a negative amount every turn). Captive rates are
    //! not scaled by the sensitivity.
    //! \param points The mood points to add.
    inline void addPrisonMood(double points)
    { changeStoredMood(points); }

    //! \brief Clears the counter of the turns the creature has been broken in the prison.
    inline void resetPrisonMood()
    {
        mPrisonBrokenTurns = 0;
    }

    //! \brief Counts one more turn the creature is broken in the torture chamber and returns the new count.
    inline int32_t increaseTortureBrokenTurns()
    { return ++mTortureBrokenTurns; }

    //! \brief Counts one more turn the creature is broken in the prison and returns the new count.
    inline int32_t increasePrisonBrokenTurns()
    { return ++mPrisonBrokenTurns; }

    //! \brief Restarts the count of the turns the creature is broken in the prison (its mood is above the border again).
    inline void resetPrisonBrokenTurns()
    { mPrisonBrokenTurns = 0; }

    //! \brief Restarts the count of the turns the creature is broken in the torture chamber.
    inline void resetTortureBrokenTurns()
    { mTortureBrokenTurns = 0; }

    //! \brief True while the creature lies knocked out after an arena fight and gets up with ArenaGetUpHpShare.
    inline bool isArenaKnockOut() const
    { return mArenaKnockOut; }

    virtual bool isDangerous(const Creature* creature, int distance) const override;

    virtual void clientUpkeep() override;

    //! \brief Sends changing creature state with admission mood visible only to its keeper.
    virtual void exportToPacketForUpdate(ODPacket& os, Seat* seat) override;
    //! \brief Applies changing creature state and admission mood from the server.
    virtual void updateFromPacket(ODPacket& is) override;

    //! \brief Called when an angry creature wants to attack a natural enemy
    void engageAlliedNaturalEnemy(Creature& attacker);

    inline double getModifierStrength() const
    { return mModifierStrength; }

    void fight();

    void fightCreature(Creature& creature, bool ko, bool notifyPlayerIfHit);

    void flee();

    //! \brief Server side. False while the creature is a member of a combat group: inside a group it does not flee on
    //! its own (no FleeWhenOutmatched, no FleeWhenWeak, no flight out of anger), only the retreat of its group and the
    //! flight with its fleeing raid leader apply (G10). True outside a group and on a client.
    bool mayFleeOnItsOwn() const;

    //! \brief Makes the creature flee for nbTurns, optionally showing the ghost flinch first.
    void fleeFromTile(Tile* fearTile, double nbTurns, bool scaredPose = false);

    //! \brief Stuns the creature for nbTurns turns (lightning trap). A stunned creature does nothing,
    //! like a creature that was just dropped. Does nothing if the creature is dead or already KO.
    //! Unlike stun(), which can lengthen a stun that is already running, this only starts a stun on a
    //! creature that is not KO, sets the counter to nbTurns and also stops the walking of the creature.
    //! \param nbTurns How many turns the creature stays stunned.
    void stunForTurns(int32_t nbTurns);

    void sleep();

    void leaveDungeon();

    bool isWarmup() const;

    void computeCreatureOverlayHealthValue();

    //! \brief Search within listObjects the closest attackable one.
    //! If a target is found and can be attacked, returns true and
    //! attackedEntity, attackedTile will be set to the target closest tile and positionTile will
    //! be set to the best spot.
    //! If the creature should flee (ranged units attacked by melee), true is returned, positionTile is
    //! set to the tile where it should flee and attackedEntity = nullptr and attackedTile = nullptr
    //! If tilesFilter is empty, the creature will consider moving on visible tiles. If not, it will consider
    //! moving on the given tiles only
    //! If no suitable target is found, returns false. Prefers body-free legal attack positions before crowded fallback.
    //! Never returns a position tile the creature cannot enter (locked door, barricade, fence), because no path leads there.
    bool searchBestTargetInList(const std::vector<GameEntity*>& listObjects, const std::vector<Tile*>& tilesFilter, GameEntity*& attackedEntity,
        Tile*& attackedTile, Tile*& positionTile, CreatureSkillData*& creatureSkillData);

    //! \brief Called when the creature changes seat (for example when it becomes rogue or after torture). A neutral
    //! creature that joins a keeper counts as claimed for the level script.
    void changeSeat(Seat* newSeat);

    //! \brief Marks the creature as brought by a portal of the given seat (the portal rule): it takes a portal place
    //! of that seat as long as it serves it. -1 for a creature that no portal brought.
    inline void setPortalSeatId(int32_t seatId)
    { mPortalSeatId = seatId; }

    //! \brief The seat whose portal brought the creature, -1 when no portal brought it.
    inline int32_t getPortalSeatId() const
    { return mPortalSeatId; }

    //! \brief True when the creature takes a portal place of the keeper it serves now: a portal of that keeper brought
    //! it. A creature that joined in another way (Torture Chamber, Prison, Crypt, a spell, the level file) or that
    //! changed sides takes none; it counts only for the absolute limit. A creature that the Defector spell gives back
    //! to the keeper whose portal brought it takes its place again.
    bool takesPortalPlace() const;

    void stopWalking();

    //! \brief Server side. Moves the creature to the given tile at once, without walking, and tells the
    //! players that see it. The creature stops walking, its actions are left as they are
    void teleportTo(Tile* tile);

    //! \brief Server side. Returns the tile the creature is walking to, nullptr if it does not walk
    Tile* getWalkDestinationTile() const;

    //! \brief Server side. Takes the dead body of this creature so it cannot be used again (Raise Dead).
    //! Returns false before death handling, during decay, while carried, or for a worker or consumed body
    bool takeCorpse();

    //! \brief Revives a delivered own crypt corpse without changing its level, experience or seat.
    //! \param hpShare The configured fraction of maximum health restored.
    //! \return False if this body is no longer a valid delivered corpse.
    bool reviveFromCorpse(double hpShare);

    //! \brief Returns whether the body has entered its uncarryable decay phase.
    bool isCorpseDecaying() const
    { return mDecayTurns >= 0.0; }

    //! \brief Returns elapsed decay turns, or -1 before decay; also used to restore the client look.
    double getDecayTurns() const
    { return mDecayTurns; }

    //! \brief Returns whether a worker carries the body, pausing its lie countdown.
    bool isCorpseCarried() const
    { return mIsCarried; }

    //! \brief Returns the saved or current worker name used to restore a corpse carry.
    const std::string& getCorpseCarrierName() const
    { return mCorpseCarrierName; }
    
    void showOutliner();

    void removeOutliner();

    void maxAmbient();

    void normalizeAmbient();

    //! \brief Server side. The boss room this creature is bound to: true and the room when it is a boss (Boss 1 in
    //! creatures.cfg) and the level script marks a boss room for its seat (BossRoom line), false otherwise.
    bool getBoundBossRoom(BossRules::Room& room) const;

    //! \brief Server side. True if the creature is bound to a boss room and stands in it (see BossRules::mayEnterTile).
    bool isHeldInBossRoom() const;

    //! \brief Server side. The living dungeon heart of the seat that shares one pool of health with this boss (boss
    //! room variant shared, wing 3), nullptr for every other creature.
    RoomDungeonTemple* getSharedBossHeart() const;

    //! \brief Server side. The creature is silenced for this turn and the next one by the endless monologue of a boss:
    //! it can use only its plain attacks (see BossRules::silencedMayUse).
    void silenceForTurn();

    //! \brief Server side. True while the creature is silenced by the endless monologue of a boss.
    bool isSilenced() const;

    //! \brief The damage of one strike of the creature: the middle of the damage range of its melee line with its
    //! strength modifier, 0 without a melee line.
    double getStrikeDamage() const;

    //! Called on server side. True if a player controls this creature (possession)
    inline bool isPossessed() const
    { return mPossessor != nullptr; }

    //! Called on server side. The player that controls this creature, nullptr if nobody does
    inline Player* getPossessor() const
    { return mPossessor; }

    //! Called on server side. Puts the creature under the control of the given player. Its
    //! current actions are paused and replaced by the possessed action.
    void startPossession(Player& player);

    //! Called on server side. Counts one more turn of the current possession and returns the
    //! number of turns it has lasted so far.
    inline uint32_t nextPossessionTurn()
    { return ++mPossessionTurns; }

    //! Called on server side. Gives the creature back to the AI and tells the player
    //! the possession is over.
    void endPossession();

    //! Called on server side. Makes the possessed creature walk in the given direction (world
    //! x/y, does not need to be normalized). A zero vector makes it stop.
    void possessedMove(const Ogre::Vector2& direction);

    //! Called on server side. The left mouse button attack of the possessed creature: it uses
    //! its melee or ranged attack on the enemy in front of it (aim is the view direction on
    //! the ground plane). Same range, damage and cooldown as in a normal fight. A possessed
    //! worker with no enemy it can attack in front of it works instead (see possessedWork).
    void possessedAttack(const Ogre::Vector2& aim);

    //! \brief Called on server side once per turn of a possession. A possessed worker stores the gold it carries
    //! when it stands on an own treasury or heart ring tile with room, then picks up the gold lying on its tile up
    //! to its normal gold capacity.
    void possessedHandleGold();

    //! \brief Called on server side when a saved game has been loaded (GameMap::createAllEntities). Puts back the
    //! possession of an AI keeper that was running when the game was saved: possessor, turns, aura and follow
    //! group. A saved possession whose keeper is no AI any more is dropped.
    void restoreSavedPossession();

    //! \brief Reports recovery for successful possessed self-casts as well as targeted attacks.
    //! Called on server side. Uses the creature skill (other than melee and ranged attack) of
    //! the given slot (0 is the first one the creature can use). Skills that need a target
    //! use the enemy in front of the creature.
    void possessedUseSkill(uint32_t slot, const Ogre::Vector2& aim);

    //! \brief Called on server side. The skills on the skill keys of the possessed creature in the order of the keys:
    //! every skill the creature can use other than its melee and ranged attack (those are on the left mouse button),
    //! counted the same way as possessedUseSkill counts the slots.
    std::vector<CreatureSkillData*> getPossessedSkillSlots();

    //! \brief Called on server side. Sends the skill bar of the possession view (possessionSkillBar) to the human
    //! player that possesses the creature: per key slot its icon, the recovery still to run and whether the
    //! creature can use the skill. Nothing is sent for an AI keeper or a creature that is not possessed.
    void sendPossessionSkillBar();

protected:
    //! \brief Sends initial creature state with admission mood visible only to its keeper.
    virtual void exportToPacket(ODPacket& os, const Seat* seat) const override;
    //! \brief Reads initial creature state and admission mood.
    virtual void importFromPacket(ODPacket& is) override;
    //! \brief Saves exact health, purse and optional state, including admission mood.
    virtual void exportToStream(std::ostream& os) const override;
    //! \brief Loads creature state and optional tagged blocks in any order.
    virtual bool importFromStream(std::istream& is) override;

    virtual void createMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;
    //! \brief Releases hunter visual children before the creature mesh is removed.
    virtual void destroyMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;
    virtual void fireAddEntity(Seat* seat,  bool async, NodeType nt) override;
    virtual void fireRemoveEntity(Seat* seat,NodeType nt = NodeType::MTILES_NODE) override;
private:
    //! \brief Assigned worker job and fixed/free status, saved with the creature.
    WorkerJob mWorkerJob = WorkerJob::none;
    bool mWorkerJobFixed = false;
    //! \brief The digger left its wall to deliver a full load and has not chosen a wall since (not saved)
    bool mDigAfterDelivery = false;
    
    enum ForceAction
    {
        forcedActionNone,
        forcedActionSearchAction,
        forcedActionDigTile,
        forcedActionClaimTile,
        forcedActionClaimWallTile
    };

    void createMeshWeapons();
    void destroyMeshWeapons();

    //! \brief Constructor for sending creatures through network. It should not be used in game.
    Creature(GameMap* gameMap);

    //! \brief Natural physical and magical attack and defense (without equipment)
    double mPhysicalDefense;
    double mMagicalDefense;
    double mElementDefense;

    //! \brief Strength modifiers (can be changed by effects like spells)
    double mModifierStrength;

    //! \brief The weapon the creature is holding in its left hand or nullptr if none. It will be set by a pointer
    //! managed by the game map and thus, should not be deleted by the creature class
    const Weapon* mWeaponL;

    //! \brief The weapon the creature is holding in its right hand or nullptr if none. It will be set by a pointer
    //! managed by the game map and thus, should not be deleted by the creature class
    const Weapon* mWeaponR;

    //! \brief The creatures home tile (where its bed is located)
    Tile *mHomeTile;

    //! Class name of the creature. The CreatureDefinition will be set from this name
    //! when the creature will be initialized
    std::string     mDefinitionString;
    //! \brief Dungeonbook appearance, see getAppearance()
    CreatureAppearance mAppearance;
    //! \brief Server side. Upkeeps left until the next try to assign a missing appearance
    uint32_t mAppearanceRetryTurns = 0;
    //! True once the appearance was checked against a valid manifest (server). A creature loaded or spawned without
    //! a manifest is checked as soon as one exists, see retryAppearance.
    bool mAppearanceValidated = false;
    //! True if no catalog id exists for this creature (the plan: no appearance). It is not looked at again until the
    //! catalog generation of the registry changes.
    bool mAppearanceNoCatalog = false;
    uint32_t mAppearanceNoCatalogGeneration = 0;
    //! \brief Pointer to the struct holding the general type of the creature with its values
    const CreatureDefinition* mDefinition;
    //! \brief Rolled equipment and unstacked carried items, owned by this creature.
    std::array<std::unique_ptr<ItemInstance>, 6> mEquipment;
    std::vector<std::unique_ptr<ItemInstance>> mPotionSlots;
    std::array<std::unique_ptr<ItemInstance>, 4> mInventory;
    //! \brief Prevents repeated knockout drops until the creature stands up again.
    bool mKoDroppedThisFight = false;
    //! \brief Multipliers of running potion effects, keyed by their independent effect objects.
    std::map<const CreatureEffect*, std::pair<std::string, double>> mPotionContributions;
    //! \brief Owner-only active potion contributions received from the server, without effect-object pointers.
    std::vector<std::pair<std::string, double>> mClientPotionContributions;
    //! \brief Authoritative same-seat aura sums; clients cannot reconstruct hidden or unseen givers.
    double mClientGuardWall = 0.0;
    double mClientRally = 0.0;

    bool            mHasVisualDebuggingEntities;
    double          mWakefulness;
    double          mHunger;
    //! \brief The urge to use a toilet (0 - 100). Grows by UrgeGrowth/Turn of the type, +UrgePerChicken per meal.
    double          mUrge;
    //! \brief The dirt the creature carries (0 - 100). Fights, prison and torture raise it, it decays, and it dirties
    //! every tile the creature enters.
    double          mCreatureDirt;

    //! \brief The level of the creature
    unsigned int    mLevel;

    //! \brief The creature stats
    std::string     mHpString;
    double          mHp;
    double          mMaxHP;
    double          mExp;
    double          mGroundSpeed;
    double          mWaterSpeed;
    double          mLavaSpeed;

    //! \brief Workers only
    double          mDigRate;
    double          mClaimRate;

    //! \brief Counter to let the creature stay some turns after its death
    unsigned int    mDeathCounter;
    //! \brief Elapsed uncarried corpse turns and decay turns (-1 before decay starts).
    double          mCorpseTurns;
    double          mDecayTurns;
    //! \brief Whether a worker currently carries this creature.
    bool            mIsCarried;
    //! \brief Worker name saved with a carried body and rebound by its reserved crypt after loading.
    std::string     mCorpseCarrierName;
    //! \brief Current mana. Starts full, regenerates every turn, is saved and sent to the clients
    double          mMana;
    //! \brief True when the mana was read from a save, so the creature does not start with a full pool
    bool            mManaFromSave;
    //! \brief Server side: the mana ring step (0 .. MANA_RING_STEPS) the clients were last told about
    uint32_t        mManaRingStepNotified;
    //! \brief Server side. Turns since the champion was summoned (see handleChampionUpkeep); saved in the optional
    //! [Champion] block of the creature line so the free period goes on after a load
    uint32_t        mChampionTurns;
    int             mJobCooldown;
    //! Total duration of the current job pause, used only by the existing progress ring.
    uint32_t mJobCooldownDuration = 0;

    //! \brief At pay day, mGoldFee will be set to the creature fee and decreased when the creature gets gold
    double          mGoldFee;
    //! \brief Number of whole wages still owed.
    uint32_t        mMissedWages;
    //! \brief Gold carried by the creature that will be dropped if it gets killed
    double          mGoldCarried;
    //! \brief The part of mGoldCarried that was stolen (saved, sent to the clients for the thief sack)
    double          mGoldStolen = 0.0;
    //! \brief Server side. The fraction of mined gold that is not carried yet (below 1, not saved)
    double          mGoldRemainder;
    //! \brief The merchant mood an old save held, only read from old saves (the merchant now changes the stored mood).
    double mMerchantMood = 0.0;
    //! \brief Pending owner-only deal payload, consumed when its update is written.
    mutable uint8_t mLastItemDeal = 0;
    mutable std::string mLastItemName;
    //! \brief Server side: the amount of carried gold the clients were last told about
    double          mGoldCarriedNotified;
    //! \brief Server side. The gold carried that the clients were told last (cosmetic events only, not saved)
    double          mGoldCarriedCosmeticNotified;
    //! \brief Server side. Whether the clients were told that the creature has a bed: -1 not yet, 0 no, 1 yes
    //! (cosmetic events only, not saved)
    int32_t         mBedNotified;
    //! \brief Server side. True while the creature wishes for a pleasure room and the keeper was told (cosmetic events only,
    //! not saved)
    bool            mPleasureWished;
    //! \brief Server side. The turn from which the wish is told again (cosmetic events only, not saved)
    int64_t         mWishNextTurn;
    //! \brief Client side. The turn of the last Filthy post of this creature, by room name (not saved)
    std::map<std::string, int64_t> mFilthyPostTurn;

    //! Skill type that will be dropped when the creature dies
    SkillType       mSkillTypeDropDeath;

    //! Weapon that will be dropped when the creature dies
    std::string     mWeaponDropDeath;

    //! \brief True if the creature belongs to the local player and the feed is running.
    bool isSocialFeedSource() const;
    void fillSocialSnapshot(social::CreatureSnapshot& snapshot) const;

    int32_t         mNbTurnsWithoutBattle;

    //! \brief Runtime only (not saved): true when this creature was knocked out in the current fight, so the fight end adds no extra creature dirt
    bool            mDirtKoThisFight;

    //! \brief Runtime only (not saved): true once the creature took or dealt a hit since the last fight end, so a creature that never fought gets no creature dirt when the battle counter first counts up
    bool            mFoughtSinceFightEnd;

    //! \brief The admission mood and its remaining lifetime an old save held, only read from old saves.
    double          mInfirmaryMood;
    double          mInfirmaryMoodTurns;

    //! \brief The thirst (0 - 100). Grows by ThirstGrowth/Turn of the type, a drink sets it to 0.
    double          mThirst;
    //! \brief The tavern mood an old save held, only read from old saves (the tavern now changes the stored mood).
    double          mTavernMood;
    //! \brief Turns the tavern mood of an old save lasted; falls by 1 per turn.
    double          mTavernMoodTurns;
    //! \brief The drunkenness (0 - 100). A beer adds DrunkPerBeer, it falls by DrunkDecayPerTurn per turn.
    double          mDrunk;
    //! \brief True once the creature vomited in the current drunk episode; reset when mDrunk falls below VomitAt.
    bool            mVomited;
    //! \brief Turns a hangover still lasts; falls by 1 per turn.
    double          mHangoverTurns;
    //! \brief Turns until the creature may start a leisure visit to a tavern again; falls by 1 per turn (server side, saved).
    int32_t         mTavernCooldownTurns;
    //! \brief Runtime only (not saved): true when the creature fell asleep with a drunkenness above HangoverAt and has not woken up yet.
    bool            mHangoverPending;

    //! \brief The spa mood an old save held, only read from old saves (the spa now changes the stored mood).
    double          mSpaMood;
    //! \brief Turns the relaxation after a bath still lasts; falls by 1 per turn.
    double          mRelaxTurns;
    //! \brief Number of tiles outside a pool that still get mud after a bath.
    int32_t         mSpaMudTilesLeft;
    //! \brief Runtime only (not saved): true while the creature sits in a lava spa bath, the spa mood does not fade then.
    bool            mSpaBathing;
    //! \brief The mood the running pleasure visit gained inside the room (saved with the room locks).
    double          mPleasureVisitGain;
    //! \brief The pleasure room of the running visit as a PleasureRoomKind, -1 when no visit runs (saved).
    int32_t         mPleasureVisitKind;
    //! \brief Turns left before a spectator of the arena counts as gone, kept up while it watches (saved).
    int32_t         mArenaWatchTurns;
    //! \brief The turns the pleasure rooms casino, temple and arena are still closed, by lock name (saved). The spa
    //! lock is mRelaxTurns, the tavern lock mTavernCooldownTurns.
    std::map<std::string, double> mRoomLockTurns;
    //! \brief Runtime only (not saved): start of the running jump.
    Ogre::Vector3   mJumpFrom;
    //! \brief Runtime only (not saved): landing point of the running jump.
    Ogre::Vector3   mJumpTo;
    //! \brief Runtime only (not saved): length of the running jump in turns.
    uint32_t        mJumpTurns;
    //! \brief Runtime only (not saved): turns of the running jump that are left (0 = no jump).
    uint32_t        mJumpTurnsLeft;
    //! Live ground-drag worker identity, independent of saved corpse reservations.
    std::string mDragWorkerName;
    //! Contact history is unnecessary: the renderer samples the current animated skeletons.
    //! \brief Runtime only (not saved): turns of the running jump that have passed (fractions on a client).
    Ogre::Real      mJumpElapsed;
    //! \brief Runtime only, client side (not saved): the height the creature is lifted by to step over the rim of a spa
    //! pool (see updateSpaStepLift).
    Ogre::Real      mSpaStepLift;

    //! \brief Every tiles within the creature sight radius, used for common actions.
    std::vector<Tile*>              mTilesWithinSightRadius;

    //! \brief Only visible tiles, not hidden for other tiles,
    //! used for actions linked to enemies.
    std::vector<Tile*>              mVisibleTiles;

    std::vector<GameEntity*>        mVisibleEnemyObjects;
    std::vector<GameEntity*>        mVisibleAlliedObjects;
    std::vector<GameEntity*>        mReachableAlliedObjects;
    bool mGhostRevived = false;
    bool mRevivalThirstFromSave = false;
    double mSavedRevivalThirst = 0.0;
    bool mGhostHuntLoaded = false;
    bool mGhostBackpack = false;
    std::string mGhostBeamTarget;
    uint32_t mGhostBoxMode = 0;
    std::string mGhostThrowTarget;
    std::string mGhostShrinkTarget;
    double mGhostThrowTurns = 0.0;
    double mGhostThrowClientTurns = 0.0;
    Ogre::SceneNode* mGhostBoxNode = nullptr;
    //! \brief The foot pedal of the technical trap at the hunter's feet and the cable from the trap on the floor to it
    //! (owner decision of 2026-11-28), shown while the trap lies on the floor for the catch.
    Ogre::SceneNode* mGhostPedalNode = nullptr;
    Ogre::ManualObject* mGhostTrapCable = nullptr;
    Ogre::SceneNode* mGhostTrapCableNode = nullptr;
    //! \brief The box held in the hunter's hand, attached to a hand bone (or to mGhostHandNode without hand bones).
    Ogre::Entity* mGhostHeldBox = nullptr;
    Ogre::SceneNode* mGhostHandNode = nullptr;
    //! \brief The capture cannon of the backpack (owner decision 791): mGhostCaptureGun is held in the hunter's hand while
    //! the beam is on (on a hand bone, or on mGhostGunHandNode without hand bones), mGhostPackGun hangs in its holster
    //! on the pack otherwise. mGhostOwnWeaponsHidden is true while the cannon hides the hunter's own weapons.
    Ogre::Entity* mGhostCaptureGun = nullptr;
    Ogre::SceneNode* mGhostGunHandNode = nullptr;
    Ogre::Entity* mGhostPackGun = nullptr;
    //! \brief The mount of the cannon on the hand bone (decision 894): its orientation is set every frame of the beam so
    //! that the barrel points at the ghost, whatever pose the Beam clip holds the hand in.
    Ogre::TagPoint* mGhostCaptureGrip = nullptr;
    //! \brief The world direction the cannon's barrel points in this frame of the beam (decision 998): it follows the
    //! ghost smoothly and never pitches below GhostCannonMaxDownDegrees; zero while no beam is on.
    Ogre::Vector3 mGhostCannonAim = Ogre::Vector3::ZERO;
    //! \brief The flexible hose from the pack to the cannon (decision 894): re-shaped every frame between the pack's port
    //! and the rear end of the cannon, wherever the cannon is (holster or hand); since the owner decision of 2026-11-28
    //! the flat bundle of four coloured cables (decision 998) with brass clamps of the approved gear template.
    Ogre::SceneNode* mGhostHoseNode = nullptr;
    Ogre::ManualObject* mGhostHose = nullptr;
    bool mGhostOwnWeaponsHidden = false;
    //! \brief Client-smoothed share of the ghost already pulled into the lying box.
    double mGhostCaptureShown = 0.0;
    double mGhostBeamSample = 0.0;
    uint32_t mGhostBeamSound = 0;
    //! \brief Client side. Handle of the snore loop of the sleeping creature (SoundFamilySleep), 0 when none plays.
    uint32_t mSleepSound = 0;
    //! \brief Server side. The turn each own sound category of the class (CreatureVoice) last played, for the gaps of
    //! fireCreatureVoice; a category that never played is missing.
    std::map<uint32_t, int64_t> mLastVoiceTurns;
    //! \brief Client side. Starts the snore loop while the sleep clip is shown, moves it with the creature and stops it
    //! when the creature wakes up.
    void updateSleepSound();
    //! \brief Client side. Stops the snore loop if one plays.
    void stopSleepSound();
    Ogre::SceneNode* mGhostBackpackNode = nullptr;
    //! \brief The chest bone the pack is strapped to (owner decision of 2026-11-28), empty without a skeleton, and the
    //! pack node's place and turn in that bone's frame, taken from the binding pose; the node follows the bone every frame.
    std::string mGhostPackBone;
    Ogre::Vector3 mGhostPackBoneOffset = Ogre::Vector3::ZERO;
    Ogre::Quaternion mGhostPackBoneTurn = Ogre::Quaternion::IDENTITY;
    //! \brief The points of the hunter's back behind the pack's back plate in the binding pose with their bone weights,
    //! skinned every frame so that the plate rests on the nearest one, and the plate's distance from the pack node along
    //! its inward axis.
    std::vector<GhostPackContact> mGhostPackContacts;
    Ogre::Real mGhostPackPlate = 0.0f;
    //! \brief The hip bone the cable bundle's waypoint follows while the cannon is in the hand (owner review of
    //! 2026-11-28), empty without a skeleton, and the waypoint beside the hip in that bone's frame.
    std::string mGhostHipBone;
    Ogre::Vector3 mGhostHipOffset = Ogre::Vector3::ZERO;
    Ogre::SceneNode* mGhostBeamNode = nullptr;
    Ogre::BillboardChain* mGhostBeamChain = nullptr;
    Ogre::SceneNode* mGhostSparkNode = nullptr;
    Ogre::ParticleSystem* mGhostBeamSparks = nullptr;
    //! \brief The flickering impact glow of the beam on the ghost (decision 805), on mGhostBeamNode.
    Ogre::BillboardSet* mGhostBeamImpact = nullptr;
    //! \brief The light of the open trap (decision 806): a bright glow in its opening and a light cone shining up, on
    //! mGhostTrapNode at the lying box; shown while the lid is open, fading when it snaps shut.
    Ogre::SceneNode* mGhostTrapNode = nullptr;
    Ogre::BillboardSet* mGhostTrapGlow = nullptr;
    Ogre::BillboardChain* mGhostTrapCone = nullptr;
    //! \brief The green suction stream from the trap on the cauldron's shelf up into the nozzle (owner decision of
    //! 2026-11-28): glowing bands and wavering strands on mGhostStreamChain, rising motes on mGhostStreamMotes, and the
    //! client seconds that move the light and the motes up the stream.
    Ogre::SceneNode* mGhostStreamNode = nullptr;
    Ogre::BillboardChain* mGhostStreamChain = nullptr;
    Ogre::BillboardSet* mGhostStreamMotes = nullptr;
    double mGhostStreamClock = 0.0;
    //! \brief Open share of the lying box's lid shown on the client, 0 closed, 1 open (decision 801).
    double mGhostLidShown = 0.0;
    //! \brief Client-smoothed share of the transfer of the ghost from the delivery device into the cauldron (decisions 845, 865).
    double mGhostTransferShown = 0.0;
    //! \brief Client seconds since the delivery began (the put-in runs over its first GhostPutInSeconds), the ghost that
    //! came first in the trap (only its transfer waits for the put-in) and the middle of the cauldron's mouth. The trap
    //! goes into the permanent trap seat of the cauldron (decision 894, RoomGhostRoom::getTrapSocketPosition).
    double mGhostDeliveryClock = 0.0;
    std::string mGhostDeliveryGhost;
    Ogre::Vector3 mGhostDeliveryMouth = Ogre::Vector3::ZERO;
    //! \brief Decision 936 point 4: the client clock of the flow of the ghost now in the trap seat, in seconds since its
    //! delivery began, advanced every frame (the server sends its share only 1.4 times a second); mGhostFlowSeen is the
    //! last server share taken in, mGhostFlowCorrection the remaining difference to it, worked off gently over a second.
    std::string mGhostFlowGhost;
    double mGhostFlowClock = 0.0;
    double mGhostFlowCorrection = 0.0;
    double mGhostFlowSeen = -1.0;
    //! \brief Decision 936 points 2 and 3: the generated pose layer over the hunter's Idle clip (bending down to the trap on
    //! the floor, mode 7, or reaching out to the trap seat, mode 5), its clip name on the shared skeleton, the box mode it
    //! belongs to, its client clock in seconds, the hunter's turn it was built for and the skeleton blend mode to restore.
    Ogre::AnimationState* mGhostPose = nullptr;
    std::string mGhostPoseName;
    uint32_t mGhostPoseMode = 0;
    double mGhostPoseClock = -1.0;
    Ogre::Quaternion mGhostPoseFacing = Ogre::Quaternion::IDENTITY;
    int mGhostPoseBlend = 0;
    //! \brief Decision 936 point 2, state 8: the previously dropped lying box (GhostBoxEntity) this hunter lifts from the
    //! floor, hidden while his own trap shows the lift in its place, and where it lay (the lift starts there).
    std::string mGhostHiddenBox;
    Ogre::Vector3 mGhostPickFloor = Ogre::Vector3::ZERO;
    //! \brief The running mood effects (buffs and debuffs). Saved on the server, sent to the keeper for the effect line.
    //! Declared before mActions, so that it is still alive when the actions of the creature end a pleasure visit (the
    //! pleasure buff starts then).
    std::vector<CreatureMoodEffect> mMoodEffects;
    std::vector<std::unique_ptr<CreatureAction>>    mActions;
    std::vector<Tile*>              mVisualDebugEntityTiles;

    //! \brief Contains the actions that have already been tested to avoid trying several times same action
    std::vector<CreatureActionType> mActionTry;

    GameEntity*                     mCarriedEntity;

    //! \brief Client side only: the creature carries something (set by the carry and release messages)
    bool                            mClientCarrying;

    //! \brief The mood do not have to be computed at every turn. This cooldown will
    //! count how many turns the creature should wait before computing it
    int32_t                         mMoodCooldownTurns;

    //! \brief Mood value. Depending on this value, the creature will be in bad mood and
    //! might attack allied creatures or refuse to work or to go to combat
    CreatureMoodLevel               mMoodValue;
    //! \brief Last activity sent to the clients (server) or received from the server (client). The server
    //! compares it with the current one to know when to send an update.
    CreatureActivity                mActivity;
    //! \brief The effective mood of the last mood computation (stored mood plus Charisma). It is promoted to class
    //! variable for debug purposes and should not be used to check mood. If the mood is to be tested, mMoodValue should
    //! be used
    double                          mMoodPoints;

    //! \brief The stored mood, 0 .. CreatureBaseMood. It only changes through problems, events and effects, never by itself.
    double                          mStoredMood;

    //! \brief Server side. True once the lasting problems of the creature were looked at for the first time (a problem that
    //! holds then counts as started, without a jump). Saved with the problems.
    bool                            mMoodPrimed;

    //! \brief Server side. True when the creature was loaded from a save without a stored mood: the first mood
    //! computation maps the old mood to the stored one.
    bool                            mMoodFromOldSave;

    //! \brief Server side. Turns that passed since the mood was computed the last time (the falls and effects count them).
    int32_t                         mMoodTurnsPending;

    //! \brief Server side, saved. The lasting problems that held at the last look: the name of the modifier and how
    //! strong it was (the number of missed wages for the wage problem, otherwise 1).
    std::map<std::string, double>   mMoodProblems;

    //! \brief Server side, saved. The rooms the creature uses (its bed room, its work room) that were dirty at stage 2 or
    //! 3 since they were last clean: the room name and the highest stage. The cleaning reward is given once when such a
    //! room is clean again.
    std::map<std::string, uint32_t> mMoodDirtRooms;

    //! \brief Server side, saved. The creatures of the same keeper that affect the mood through the relationships: the
    //! creature name and the kind (CreatureRelationships::MoodPairKind: hated, nemesis or partner). Hated and nemesis
    //! count as lasting problems, a new partner gives a one-time bonus.
    std::map<std::string, int32_t>  mMoodRelationPairs;

    //! \brief Server side. True if the creature prayed in a temple since the mood level was read the last time (the
    //! prayer calmed it, for the calmed reaction).
    bool                            mPrayedSinceMoodLook;

    //! \brief Server side, saved. True while the leave clock counts. It starts when the effective mood reaches 0 and stops
    //! (reset) when the effective mood is back at the Upset level (CreatureMoodAngry).
    bool                            mLeaveClockRunning;

    //! \brief Server side, saved. Game seconds the leave clock has counted. At TimePayDay the creature draws.
    double                          mLeaveClockSeconds;

    //! \brief Server side. True while the creature walks to its portal because of the draw (and not because the keeper
    //! dropped it on the portal or a friend followed it): it turns back when the mood is back at the Upset level.
    bool                            mLeavingByMood;

    //! \brief Server side. The Charisma of the worn items at the last look, -1 before the first look. A rise is a Charisma
    //! item put on.
    double                          mCharismaSeen;

    //! \brief Server side, saved. Game seconds the running rampage still lasts, 0 if the creature does not rampage.
    double                          mRampageSecondsLeft;

    //! \brief Server side, saved. Turns until the rampaging creature hits the room tile it stands on (counts while it stands
    //! on its target tile).
    int32_t                         mRampageHitTurns;

    //! \brief Server side, saved. Turns until the rampaging creature puts a dirt pile on its tile.
    int32_t                         mRampagePileTurns;

    //! \brief Server side, saved. The room tile the rampaging creature hits, -1 / -1 if it has none.
    int32_t                         mRampageTargetX;
    int32_t                         mRampageTargetY;

    //! \brief Server side. True for the brawl of a rampage (set on both fighters).
    bool                            mBrawlRampage;

    //! \brief Server side. True for the own creature that a rampaging creature brawls with: it loses
    //! MoodRampageBrawlVictim when the brawl ends.
    bool                            mBrawlRampageVictim;

    //! \brief Represents the life value displayed on client side. We do not notify each HP change
    //! to avoid too many communication. But when mOverlayHealthValue changes, we will
    uint32_t                        mOverlayHealthValue;

    //! \brief Represents the mood of the creature. It is a bit array
    uint32_t                        mOverlayMoodValue;

    //! \brief Clients only (cosmetic): ratio between the speed of the tile the creature walks on and its ground speed,
    //! blended over a short time when the tile changes, so that the walk clips keep up with the real ground speed. Negative
    //! while no walk clip plays (the next value is taken over without blending)
    double                          mClientTileSpeedRatio;

    //! Used by the renderer to save this entity's overlay. It is its responsibility
    //! to allocate/delete this pointer
    CreatureOverlayStatus*          mOverlayStatus;

    //! Used on server side to indicate if a change that needs to be notified to the clients happened (like changing
    //! level or HP)
    bool                            mNeedFireRefresh;

    //! \brief Used on client side. When a creature is dropped, this cooldown will be set to a value > 0
    //! and decreased at each turn. Until it is > 0, the creature cannot be slapped. That's to avoid
    //! slapping creatures to death when dropping many.
    //! Note that this is done on client side and not checked on server side because it is just to be
    //! player friendly
    uint32_t                        mDropCooldown;

    //! \brief Speed modifier that will apply to both animation speed and move speed. If
    //! 1.0, it will be default speed
    double                          mSpeedModifier;

    //! \brief Counter when the creature is KO. If = 0, the creature is not KO.
    //! If > 0, the creature is temporary KO (after being drooped for example). Each
    //! turn, the counter will decrease and the creature will wake up when the counter
    //! reaches 0.
    //! If < 0, the creature is KO to death. The counter will increase each turn and
    //! if it reaches 0, the creature will die.
    //! While KO to death, a worker pulls the creature over the ground to its own bed (it stays on
    //! the map, so the counter keeps running during the way) and the counter is reset to 0 when
    //! the creature reaches its bed.
    double                          mKoTurnCounter;

    //! brief Creatures that recently hurt this creature (name and turn), used to find who took part
    //! in defeating it for the relationships. Only filled when the option is on.
    std::map<std::string, int64_t>  mRecentAttackers;

    //! Names of enemy creatures that knocked this creature out (captors for a later conversion), at most
    //! MAX_CAPTORS. Only filled when the option is on.
    std::vector<std::string>        mCaptors;

    //! Name of the creature this one brawls with (relationships), empty if there is no brawl
    std::string                     mBrawlOpponent;
    //! Turn on which the current brawl started (relationships), used to end it after the longest allowed time
    int64_t                         mBrawlStartTurn = 0;
    //! Brawl restored from a saved game: the opponent and the turns it may still last. Starts as
    //! soon as both creatures can fight (see resumeBrawl), empty if there is none.
    std::string                     mBrawlResumeOpponent;
    int64_t                         mBrawlResumeTurnsLeft = 0;
    int64_t                         mBrawlResumeGiveUpTurn = 0;

    //! Combat modifier of the relationships, computed at most once per turn
    mutable int64_t                 mCombatModifierTurn = -1;
    mutable double                  mCombatModifier = 0.0;

    //! Server side. True if a friend of the same keeper that is doing action is within maxTiles tiles,
    //! measured between the home tiles (sleeping) or the positions.
    bool hasFriendDoing(CreatureActionType action, double maxTiles, bool useHomeTile) const;

    //! Rage after the death of a friend: until which turn it lasts and the id of the seat it is against
    int64_t                         mRageUntilTurn = 0;
    int32_t                         mRageSeatId = -1;
    //! Grief record: the mood points (negative) this creature lost from the deaths of its friends, rounded to whole points.
    //! The mood itself is saved with the creature, so restoring this record never applies the mood again.
    int32_t                         mGriefMood = 0;

    //! \brief If nullptr, the creature is not in prison. If not, it is in the prison of
    //! the given seat
    Seat*                           mSeatPrison;

    //! \brief allows to know how many turns a creature has been tortured
    int32_t                         mNbTurnsTorture;

    //! \brief allows to know how many turns a creature has been in prison
    int32_t                         mNbTurnsPrison;

    //! \brief The torture mood an old save held, only read from old saves (the torture chamber now changes the stored mood)
    double                          mTortureMood;

    //! \brief The prison mood an old save held, only read from old saves (the prison now changes the stored mood)
    double                          mPrisonMood;

    //! \brief Turns the creature has been broken (mood at or below Furious) in the torture chamber; saved
    int32_t                         mTortureBrokenTurns;

    //! \brief Turns the creature has been broken (mood at or below Furious) in the prison; saved
    int32_t                         mPrisonBrokenTurns;

    //! \brief True while the creature is knocked out after an arena fight (temporary KO); saved
    bool                            mArenaKnockOut;

    //! \brief Counts the number of active slaps affecting the creature
    uint32_t                        mActiveSlapsCount;

    //! \brief Used on server side for the mood. Turns spent in the hand (decreases when not held)
    int32_t                         mNbTurnsInHand;

    //! \brief Used on server side. True while the creature is held in the hand
    bool                            mIsInHand;

    //! \brief Used on server side. True while a worker pulls the creature to its bed (not saved: actions are not saved)
    bool                            mIsBeingDragged;

    //! \brief Used on server side (not saved). DirtFactor of the worker that pulls the creature, used for the trail dirt while it is pulled
    double                          mDragDirtFactor;

    //! \brief Used on server side. No worker pulls the creature to its bed again before this turn (not saved)

    //! \brief Used on server side for the mood. Failed job searches (reset when the creature works)
    int32_t                         mNbTurnsOutOfWork;

    //! \brief Used on server side for the mood. Turns of torture, growing while it lasts and fading afterwards
    int32_t                         mNbTurnsTortureMood;
    bool                            mTorturedThisTurn;

    //! \brief Used on server side for the mood. Turn numbers of the latest slaps
    std::vector<int64_t>            mSlapTurns;

    //! \brief Used on client side. True if the server told us that the creature is a chicken
    bool                            mIsHexenHen;

    //! \brief Used on client side. True if the mesh currently displayed is the chicken one
    bool                            mHexenHenMeshShown;

    //! \brief Used on server side. True while the creature is sick with the plague (saved in the [Plague] block)
    bool                            mPlagueSick = false;

    //! \brief Used on server side. The seat that cast the plague the creature carries (-1 when unknown); its research
    //! of the Plague spell sets the damage, and the creatures it infects carry the same seat
    int32_t                         mPlagueSeatId = -1;

    //! \brief Used on server side. The seat whose portal brought the creature (-1 when no portal brought it), saved in
    //! the [Portal] block; see takesPortalPlace
    int32_t                         mPortalSeatId = -1;

    //! \brief Used on client side. True if the server told us that the Invisibility spell hides the creature
    bool                            mSpellInvisible = false;

    //! \brief Used on client side. True if the body is currently shown half transparent for the Invisibility spell
    bool                            mSpellInvisibleShown = false;

    //! \brief Server side. The turn of a sick creature: the plague damage, the infection of the creatures around it
    //! and the green look. Prisoners and heroes stay sick; a knocked out creature takes no plague damage.
    void upkeepPlague();

    //! \brief Server side. A sick creature of a keeper that is not fighting walks to the nearest own infirmary with a
    //! free cot it can be admitted to (CreatureActionSearchInfirmary).
    void handlePlagueWalk();

    //! \brief Client side. Shows the body half transparent while the server reports the Invisibility spell, solid
    //! otherwise. Only the own keeper and his allies get the creature at all while it is invisible.
    void updateSpellInvisibleLook();

    //! \brief Skills the creature can use
    std::vector<CreatureSkillData> mSkillData;
    //! \brief Whether an enemy was in attack range on the previous potion decision.
    bool mPotionEnemyInRange = false;

    //! \brief Skill points spent, template, ranks and reset counters of the skill tree (saved and sent to clients)
    CreatureSkillTree::SkillBuild mSkillBuild;
    //! \brief The active skills made from the skill tree ranks; owned by the creature (server side)
    std::vector<CreatureSkill*> mTreeSkills;
    //! \brief True when the ranks changed and mSkillData has to be rebuilt at the start of the next turn
    bool mTreeSkillsDirty = false;
    //! \brief Damage factor of the armed melee blow (1 when no blow is armed)
    double mStrikeMultiplier = 1.0;
    //! \brief Factors of the running strength effects; the strength modifier is their product
    std::map<const CreatureEffect*, double> mStrengthContributions;
    //! \brief Factors of the running speed effects; the speed modifier is their product
    std::map<const CreatureEffect*, double> mSpeedContributions;
    //! \brief Bonuses of the running defense effects; the defense modifier is their sum
    std::map<const CreatureEffect*, CreatureDefenseBonus> mDefenseContributions;
    //! \brief The properties of the PASSIVE skills at their ranks, rebuilt with the tree skills (server side)
    std::map<std::string, CreatureSkillTree::RankProperty> mSkillProperties;
    //! \brief Keys of the "once per fight" properties used in the running fight (forgotten without a fight action)
    std::vector<std::string> mSkillOncePerFight;
    //! \brief True when the skill that is being cast costs no mana (FREE_ON_LOW, FREE_ON_DEBUFFED)
    bool mSkillManaWaived = false;
    //! \brief Turns taken off the cooldown of the skill that is being used (COOLDOWN_PER_HIT)
    double mSkillCooldownCut = 0.0;
    //! \brief The attack skill whose tryUseFight is running (nullptr otherwise), for cutTreeSkillCooldown
    const CreatureSkill* mSkillBeingUsed = nullptr;
    //! \brief The skill of the armed melee blow (nullptr when none or when it was armed without a skill)
    const CreatureSkill* mStrikeSkill = nullptr;
    //! \brief Melee blows dodged in a row since the last blow that landed (DODGE_TAUNT_RESET)
    uint32_t mSkillDodgesInRow = 0;
    //! \brief True while a skill blow that cannot be critical is dealt (FLURRY without CAN_CRIT)
    bool mSkillCriticalBlocked = false;
    //! \brief True while the target choice looks at the taunting or marked creature only
    bool mSearchingForcedTarget = false;
    //! \brief The aggro list: the aggro every enemy creature generated against this creature, by name (saved)
    std::map<std::string, double> mAggroList;
    //! \brief The enemy the creature attacks by its aggro list, empty when none (saved; the switch share compares
    //! with it)
    std::string mAggroTargetName;
    //! \brief Seconds without an enemy in sight of the creature or of its group (saved; the fight ends at
    //! AggroFightEndSeconds)
    double mAggroQuietSeconds = 0.0;
    //! \brief True when the next damage the creature takes is a critical hit (set right before takeDamage)
    bool mIncomingCritical = false;
    //! \brief True when the last hit was blocked completely by the BLOCK property of the creature
    bool mSkillBlockedHit = false;
    //! \brief Server, transient: the allies the support skill used now protected or strengthened (names; read and
    //! cleared by addSupportActionAggro)
    std::vector<std::string> mSupportActionAllies;

    //! \brief Server: drops the entry of this creature on the aggro list of every creature (knocked out or dead).
    void removeFromAggroLists();
    //! \brief Server, once per turn: counts the seconds without an enemy in sight of the creature or of its group and
    //! drops the aggro list to 0 when they reach AggroFightEndSeconds.
    void upkeepAggro();

    //! \brief Applies the role skill rules to damage the creature is about to take: the damage factors of the
    //! effects, the block, the absorb shields with their reflect, the rescue from a deadly blow and the heals that
    //! a hit extends.
    //! \param attacker The entity that deals the damage (a creature, or a missile whose shooter counts), may be nullptr.
    //! \param damage The damage after the defense.
    //! \return The damage that reaches the hit points (unchanged off the server).
    double applySkillDamageRules(GameEntity* attacker, double damage);
    //! \brief Lets the damage over time with SPREAD_ON_DEATH of a creature that died jump to an ally near it.
    void spreadDamageOverTimeOnDeath();
    //! \brief Rebuilds mSkillProperties from the ranks of the PASSIVE skills.
    void rebuildSkillProperties();
    //! \brief The running effects of the role skills (CreatureEffectCombat) of the creature (server side).
    std::vector<CreatureEffectCombat*> getRunningCombatEffects() const;
    //! \brief The experience of one heal or strengthening cast in a fight: the fight experience of one attack of the
    //! first attack line of the creature (CR7).
    double getSkillCastExperience() const;
    //! \brief Shortens the timers a skill just got by FASTER_CAST, COOLDOWN_PER_HIT and DOUBLE_CAST_ONCE.
    //! \param addedCooldown The cooldown that was just added.
    //! \param support True for a skill used at the start of the turn.
    void applySkillTimerProperties(CreatureSkillData& skillData, double addedCooldown, bool support);
    //! \brief DASH and CHASE of the creature: the speed bursts while it fights; without a fight action the "once per
    //! fight" properties start again (server side, every turn).
    void upkeepSkillMovement();

    //! \brief Starts the skill build of a new creature (personal seed, free rank of the pre-skill) and spends the points
    //! it has earned (server side). Does nothing for a creature whose build was started or loaded.
    void initSkillBuild();
    //! \brief Spends the skill points the level pays for; chooses the template at the first point (server side).
    void updateSkillPoints();
    //! \brief Counts the own creatures of the skill group per template (the creature itself included once it chose).
    //! \param followers Receives one count per template of the group.
    void countTemplateFollowers(std::vector<uint32_t>& followers) const;
    //! \brief Lets the reset window run, resets the skills when the conditions are met and rebuilds the active skills
    //! after a change of the ranks (server side, at the start of every turn).
    void upkeepSkillTree();
    //! \brief Replaces the skills made from the skill tree in mSkillData by the ones of the current ranks.
    void rebuildTreeSkills();
    //! \brief Creates the active skill of a skill tree entry at its rank.
    //! \return The skill (owned by the creature), nullptr when the entry has no active skill.
    CreatureSkill* createTreeSkill(const std::string& skillId, uint32_t rank) const;
    //! \brief Writes the skill build for clients.
    void exportSkillBuildToPacket(ODPacket& os) const;
    //! \brief Reads the skill build sent by exportSkillBuildToPacket.
    void importSkillBuildFromPacket(ODPacket& is);
    //! \brief Writes the thirst state for clients: thirst, tavern mood, drunkenness and hangover turns.
    void exportThirstStateToPacket(ODPacket& os) const;
    //! \brief Reads the thirst state sent by exportThirstStateToPacket.
    void importThirstStateFromPacket(ODPacket& is);
    //! \brief Writes the lava spa state for clients (after the thirst state): spa mood and relaxation turns.
    void exportSpaStateToPacket(ODPacket& os) const;
    //! \brief Reads the lava spa state sent by exportSpaStateToPacket.
    void importSpaStateFromPacket(ODPacket& is);
    //! \brief Multiplies the three move speeds by the move% passives of the skills.
    void applyMovePassive();
    //! \brief Recomputes the strength modifier as the product of the factors of all running strength effects.
    void updateStrengthModifier();
    //! \brief Recomputes the speed modifier as the product of the factors of all running speed effects.
    void updateSpeedModifier();
    //! \brief Recomputes the defense modifier as the sum of the bonuses of all running defense effects.
    void updateDefenseModifier();

    //! \brief Turns left until the creature can attack again (may be a fraction of a turn)
    double mAttackRecoveryTurns = 0.0;
    //! \brief Turns the recovery after the last attack lasts in total (longest of warmup and cooldown, may be a fraction)
    double mAttackRecoveryDuration = 0.0;
    //! \brief Number of recovery-display restarts so far (wraps around), see getAttackRecoverySerial()
    uint32_t mAttackRecoverySerial = 0;
    //! \brief Experience progress received from the server. Only used on a client.
    double mExperienceProgress = 0.0;
    //! \brief Whether the progress values above were received from the server. Only used on a client.
    bool mHasProgressInformation = false;
    //! \brief Used on server side. The player controlling the creature (possession), nullptr if none
    Player*                         mPossessor = nullptr;

    //! \brief Used on server side. Turns the current possession has lasted (the first seconds are free)
    uint32_t                        mPossessionTurns = 0;

    //! \brief Used on server side. The turn of the last work step of a possessed worker (one step per turn at most)
    int64_t                         mPossessionWorkTurn = -1;

    //! \brief Used on server side. The last turn the creature is silenced by the endless monologue of a boss, -1 if
    //! never (not saved: the monologue silences again every turn it runs)
    int64_t                         mSilencedUntilTurn = -1;

    //! \brief Used on server side. The idle of a boss: it stays in its boss room and walks back into it when it stands
    //! outside; it has no needs and does no work. Returns true when it started to walk.
    bool handleBossIdle();

    //! \brief Used on server side while a saved game is loaded. The seat of the AI keeper whose possession of this
    //! creature was saved, -1 if none. Read by restoreSavedPossession.
    int32_t                         mSavedPossessorSeatId = -1;

    //! \brief Used on server side by the possession. A possessed worker digs the tile in front of it if it can be
    //! dug, else claims the wall in front of it when it stands on its own claimed ground, else claims the floor
    //! under it. One work step per turn at most. Returns true if the worker did a work step.
    bool possessedWork(const Ogre::Vector2& aim);

    //! \brief Used on server side by the possession. One dig step of a possessed worker on the given wall, with the
    //! same rate, critical roll, gold and experience as a dig step of the dig action. Returns the amount dug.
    double possessedDigStep(Tile& tileDig);

    //! \brief Used on server side by the possession. Searches the enemy in front of the creature
    //! (view direction aim) the given skill can reach. Returns true if one is found.
    bool possessedFindTarget(const Ogre::Vector2& aim, const CreatureSkillData& skillData,
        GameEntity*& entityAttack, Tile*& tileAttack);

    //! \brief A sub-function called by doTurn()
    //! This one checks if there is something prioritary to do (like fighting). If it is the case,
    //! it should empty the action list before adding what to do.
    //! \brief Keeps weak patients lying and preserves configured combat responses when they can rise.
    //! \brief A raid leader who flees to the Moreya gate runs no behaviour (no fight, no other flight), nor does a
    //! creature that runs to a guard room to raise the alarm (combat system G7a).
    void decidePrioritaryAction();

    //! \brief A sub-function called by doTurn()
    //! While the seat's heart defence is on, the runners (the workers and the two cheap,
    //! fast scout creatures) drop their current job and run to the seat's fighters, or to
    //! the heart while it is damaged. A runner that is already fighting or fleeing keeps doing so.
    //! \brief Sends healthy available defenders to the heart without moving resting patients.
    void handleHeartDefence();

    //! \brief A sub-function called by doUpkeep() on the server. A creature that runs to a guard room to raise the
    //! alarm drops what it does and runs there (combat system G7a). A member of a gathered combat group whose group
    //! retreats drops what it does (its fight too) and walks to the gathering tile; a member that keeps the formation
    //! (or gathers after an alarm) drops its job and keeps its place behind the leader. A flight the member started on
    //! its own ends (G10); a flight from fear, the heart defence and the infirmary keep their priority, a fight is not
    //! interrupted by the formation. Does nothing for a creature in no group, a member of a keeper's group that has not
    //! gathered (it does its work) and a possessed creature.
    void handleCombatGroup();

    //! \brief A sub-function called by doUpkeep() on the server. A raid leader who flees to the Moreya gate, and a
    //! member of his group that follows him there, drops a fight, a flight or its place in a combat group and runs to
    //! the gate. Does nothing for any other creature.
    void handleRaidEscape();

    //! \brief A sub-function called by doTurn()
    //! This functions will handle the creature idle action logic. A standing order of the level
    //! script comes before the needs of the creature.
    //! \return true when another action should handled after that one.
    bool handleIdleAction();

    //! \brief Restores the creature's stats according to its current level
    void buildStats();
    //! \brief Writes the optional tagged item block after the other creature save fields.
    void exportItemsToStream(std::ostream& stream) const;
    //! \brief Reads the contents of a tagged item block transactionally.
    bool importItemsFromStream(std::istream& stream);
    //! \brief Writes all own item data, exposing only hand slots to foreign seats.
    void exportItemsToPacket(ODPacket& packet, const Seat* seat) const;
    //! \brief Reads the item payload before adopting any slot changes.
    bool importItemsFromPacket(ODPacket& packet);

    void increaseHunger(double value);

    //! \brief Server side. Raises the thirst (0 - 100) by value. Rogue creatures have none.
    void increaseThirst(double value);

    //! \brief Server side, once per turn. Lets the drunkenness fall by DrunkDecayPerTurn, resets the vomit mark when
    //! the creature is sober enough again and counts down the tavern mood, the hangover and the leisure cooldown.
    void upkeepTavernState();

    //! \brief Server side, once per turn. Counts the relaxation down.
    void upkeepSpaState();

    //! \brief Server side, once per turn. Counts the locks of casino, temple and arena down and ends the visit of an
    //! arena spectator that has stopped watching.
    void upkeepRoomLocks();

    //! \brief Server side, once per turn. Runs the leave clock (start at mood 0, pause while held, knocked out or possessed,
    //! reset at the Upset level) and the draw when it reaches TimePayDay, and the running rampage.
    void upkeepMoodDecision();

    //! \brief Server side. Draws once with the chances of the creature type: leave the dungeon (draws again when no own
    //! portal is reachable), turn rogue or rampage.
    void drawMoodDecision();

    //! \brief Server side. Starts a rampage of one pay day in the dungeon of the keeper.
    void startRampage();

    //! \brief Server side. Ends the running rampage and forgets its counters.
    void endRampage();

    //! \brief Server side, once per turn while the creature rampages: lets the pay day run out, puts the dirt piles and hits
    //! the room tile the creature stands on.
    void upkeepRampage();

    //! \brief Server side. The settings of the brawl rules: the ones of the relationships when they are on, otherwise the
    //! ones of the configuration.
    RelationshipSettings getBrawlSettings() const;

    //! \brief Server side. Tells the clients that see the creature about the jump that has just started
    //! (ServerNotificationType::creatureJump with name, from, to, turns and elapsed); seats without a human
    //! player are skipped.
    void sendJumpNotification();

    //! \brief Server side. Tells one seat about the jump that is running (the same message as sendJumpNotification, with
    //! the turns that have passed so far), so a seat that gains sight in the middle of a jump continues the arc. A seat
    //! without a human player gets nothing.
    //! \param seat The seat that gains sight of the creature.
    void sendJumpNotificationTo(Seat* seat);

    //! \brief The position on the arc of a jump.
    //! \param from The start of the jump.
    //! \param to The landing point.
    //! \param progress How far the jump is, 0 (start) to 1 (landing).
    static Ogre::Vector3 jumpPosition(const Ogre::Vector3& from, const Ogre::Vector3& to, Ogre::Real progress);

    //! \brief Server side, once per turn: sets the creature dirt to the maximum while the creature is in prison or
    //! tortured, then lets it decay by CreatureDirtDecayPerTurn.
    void upkeepCreatureDirt();

    //! \brief Server side: dirties a tile the creature has just entered (the dirt it carries, a load it carries or
    //! the trail of a wounded creature that is pulled over the floor, the mud of a bath for a few tiles outside a pool).
    //! \param tile The tile that was entered.
    void dirtyEnteredTile(Tile* tile);

    //! \brief Server side: a corpse dirties the tile it lies on by CombatDirtPerHit every turn.
    void dirtyTileByCorpse();

    //! \brief Server side. Advances the stored mood by the turns that passed: looks at the lasting problems (jump, fall,
    //! reward), the problems that come and go, the hated creatures, the dirt of the used rooms and the running effects,
    //! then reads the mood level again.
    void computeMood();

    //! \brief Server side. Adds mood points to the stored mood as they are (no sensitivity, no Iron Will) and keeps it
    //! within 0 .. CreatureBaseMood.
    //! \param points The mood change.
    void changeStoredMood(double points);

    //! \brief Server side. Applies the jump, fall or reward of a problem: scaled by the sensitivity, a loss also by Iron Will.
    //! \param points The mood change of the problem at sensitivity 1.0.
    void changeStoredMoodBySensitivity(double points);

    //! \brief Server side. Forgets the annoyance counters of the mood (turns in the hand, without work, tortured, without a
    //! fight, slaps).
    void clearMoodCounters();

    //! \brief Server side. Looks at the lasting problems of the creature type.
    //! \param turns The turns that passed since the last look.
    void computeMoodProblems(int32_t turns);

    //! \brief Server side. Tells the keeper that a lasting mood problem started or ended when the problem has a post of the
    //! Dungeonbook (cosmetic only).
    //! \param modifierName The name of the mood modifier of the problem.
    //! \param started True when the problem started, false when it ended.
    void fireMoodProblemPost(const std::string& modifierName, bool started);

    //! \brief Server side. Tells the keeper about a mood post of the Dungeonbook (cosmetic only, see CosmeticEventType::moodPost).
    //! \param kind The CosmeticMoodPostKind.
    //! \param value The CosmeticMoodCause or the RoomType.
    void fireMoodPost(int32_t kind, int32_t value);

    //! \brief Server side. The pleasure room kind the creature likes most by its room affinity (casino, tavern, temple).
    //! \return The RoomType as a number, -1 if the creature likes none.
    int32_t getLikedPleasureRoom() const;

    //! \brief Server side. A pleasure room kind of which the keeper has a room the creature may use (the kinds of its room
    //! affinity and the lava spa). A lock or a full room does not matter, only that there is one.
    //! \return The RoomType of such a room as a number, -1 if the keeper has none.
    int32_t getUsablePleasureRoom() const;

    //! \brief Server side. True when the creature reached the level limit of the training hall of its keeper but may still
    //! gain levels in an arena.
    bool canOnlyProgressInArena() const;

    //! \brief Server side. Tells the keeper that a pleasure room can be used now when the creature had wished for one.
    void noteWishMet();

    //! \brief Server side. Looks at the hated creatures and nemeses of the same keeper (relationships).
    //! \param turns The turns that passed since the last look.
    void computeMoodHatedPairs(int32_t turns);

    //! \brief Server side. Gives the cleaning reward when a room the creature uses was cleaned.
    void computeMoodDirtRooms();

    //! \brief Server side. Lets the running effects act for the turns that passed and removes the ones that ended.
    //! \param turns The turns that passed since the last look.
    void computeMoodEffects(int32_t turns);

    //! \brief Server side. Maps the mood of a creature loaded from a save without stored mood to the stored mood.
    void mapOldSaveMoodToStored();

    //! \brief Optional packet blocks, written only for clients that agreed to them. The mood is
    //! sent as unknown for creatures of non-allied seats.
    void exportMoodToPacket(ODPacket& os, const Seat* seat) const;
    void importMoodFromPacket(ODPacket& is);
    //! \brief Writes the running mood effects to a packet, only the keeper of the creature gets them (others get none).
    void exportMoodEffectsToPacket(ODPacket& os, const Seat* seat) const;
    //! \brief Reads the running mood effects written by exportMoodEffectsToPacket.
    void importMoodEffectsFromPacket(ODPacket& is);
    //! \brief The activity is sent as unknown for creatures of non-allied seats.
    void exportActivityToPacket(ODPacket& os, const Seat* seat) const;
    void importActivityFromPacket(ODPacket& is);
    //! \brief Sends experience and the currently active room-work or attack recovery through the existing payload.
    void exportProgressToPacket(ODPacket& os, const Seat* seat) const;
    //! \brief Client only: reads the experience progress and the attack recovery (remaining and total turns,
    //! both may be fractions of a turn) sent by the server. Invalid values are logged and ignored.
    void importProgressFromPacket(ODPacket& is);

    void computeCreatureOverlayMoodValue();

    //! \brief Called on server side each turn when the creature is a chicken. It only wanders around,
    //! and only to tiles with a free standing point (not covered by furniture)
    void handleHexenHenUpkeep();

    //! \brief Called on server side each turn for the champion. The cast price covers the first seconds, then the owner pays
    //! the mana drain per second. Returns true if the champion left because the mana cannot pay it
    bool handleChampionUpkeep();

    //! \brief Idle action of the champion: walks to the nearest reachable enemy creature, or to the nearest enemy dungeon heart.
    //! Returns true if a destination was set
    bool handleChampionIdle();

    //! \brief Removes the champion from the map (slap, or not enough mana)
    void dismissChampion();

    //! \brief Server side. A creature that can carry gold (capacity above 0) but carries more than getGoldCapacity()
    //! (old save) drops the excess as a gold pile on its tile. Creatures with capacity 0 (thieves, wages, casino gold) are untouched
    void dropExcessGold();
};

#endif // CREATURE_H
