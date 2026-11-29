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

#ifndef ROOMAMBIENCE_H
#define ROOMAMBIENCE_H

#include "render/RoomAmbienceConfig.h"
#include "render/RoomAmbienceExtras.h"
#include "render/WallTorchView.h"

#include <OgrePrerequisites.h>
#include <OgreQuaternion.h>
#include <OgreSingleton.h>
#include <OgreVector3.h>

#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

class GameMap;
class MovableGameEntity;
class RenderedMovableEntity;
class Seat;
class Tile;

//! \brief Default seconds a new flight (bolt or projectile) needs to arrive
const double DEFAULT_FLIGHT_DURATION = 0.4;
//! \brief Default flickers per second of a new bolt
const double DEFAULT_FLIGHT_FLICKER_RATE = 20.0;

/*! \brief Cosmetic life in the rooms (dust, glow, sparks, moving objects), client side only.
 *
 * Nothing here is known to the server or saved: the effects are derived from what the client map
 * already shows (room tiles, the objects in the rooms, creatures standing close, things that appear
 * or vanish). Which effect belongs to which room or object is read from config/roomAmbience.cfg.
 * Only what is in view and close to the camera is animated, and the number of particle systems and
 * moving objects is limited. The option "Room ambience" (full / reduced / off) switches the amount.
 */
class RoomAmbience : public Ogre::Singleton<RoomAmbience>
{
public:
    enum class Mode
    {
        //! Everything is shown
        full,
        //! Few effects, no more than a handful of particle systems, shorter distance
        reduced,
        //! Nothing is shown
        off
    };

    //! \brief Creates client room effects for the map using the configuration directory.
    RoomAmbience(GameMap* gameMap, const std::string& configPath);
    //! \brief Releases spatial sound loops owned by this instance.
    //! \brief Stops the spatial sound loops owned by this ambience instance.
    ~RoomAmbience();

    //! \brief Called every frame while the game is running
    void update(Ogre::Real timeSinceLastFrame);

    //! \brief Removes every running effect, stops owned sound loops and puts the moved objects back
    void stopAll();

    void setMode(Mode mode);
    inline Mode getMode() const
    { return mMode; }
    static Mode modeFromString(const std::string& text);
    static std::string modeToString(Mode mode);

    bool reloadConfig();
    inline const RoomAmbienceConfig& getConfig() const
    { return mConfig; }

    //! \brief Shows the one-shot effects of the given event at the given place.
    //! forced ignores the chance, the view test and the mode "reduced". visualName is the tile visual
    //! (room) the event is about; empty = the one of the tile at the position. noThrottle lets the same event
    //! start again within a tenth of a second (a spell cast on several creatures at once).
    //! owner is the seat the thing of the event belongs to: effects with OwnerOnly are only shown to the keeper of
    //! that seat (never when the owner is not given).
    //! creatureName is the creature the event is about (empty = none); only the effects of kind CreatureClip use it.
    //! Returns the number of effects started
    uint32_t triggerEvent(const std::string& eventName, const Ogre::Vector3& position, bool forced,
        const std::string& visualName = std::string(), bool noThrottle = false, const Seat* owner = nullptr,
        const std::string& creatureName = std::string());

    //! \brief The grain levels of a hatchery as the server told them (cosmetic event hatcheryGrain): maxLevel the
    //! level of a full tile, validSeconds how long the list may be trusted, text "x,y,level;..." the tiles that are
    //! not full. Effects with "GrainMin" follow the levels; a tile that lost grain since the last message shows
    //! the event GrainPecked.
    void notifyHatcheryGrain(const std::string& roomName, int32_t maxLevel, int32_t validSeconds, const std::string& text);

    //! \brief The dirt of the floor tiles and rooms as the server told them (cosmetic event tileDirt): text
    //! "x,y,stage;...|roomName,stage;..." (see CosmeticEventType::tileDirt). A tile with stage 0 is clean. Effects with
    //! "DirtStage" and "DirtStageMin" follow the stages of the tiles.
    void notifyTileDirt(const std::string& text);

    //! \brief The dirt stage (1 clean, 2 dirty, 3 filthy) of a room as the server last told it, 0 if it is not known.
    //! \param roomName The name of the room.
    uint32_t getRoomDirtStage(const std::string& roomName) const;

    //! \brief A trap or door effect sent by the server (ServerNotificationType::trapEffect): kind is a
    //! TrapEffectKind, typeName the type of the trap or door, fraction the health left of a door.
    //! Kinds reloading and ready only set the state for the effects "When Reloading" and "When Ready".
    //! Shows the events TrapFired, TrapLinked, DoorHit, DoorHurt (health at half or less) or DoorWrecked
    //! at the tile; the type name is matched like a tile visual in "Match" of the event effects.
    void notifyTrapEffect(int32_t kind, int32_t tileX, int32_t tileY, const std::string& typeName, float fraction);

    //! \brief Replaces the wall torches that are shown by the list the server sent. The client
    //! derives nothing; the torches are drawn as they are listed (see WallTorchView)
    void setWallTorchSpots(const std::vector<WallTorchSpot>& spots);

    //! \brief The local keeper has sent a spell cast: shows the event SpellFxHandCast at the place of the keeper's hand
    void noteHandCast(const Ogre::Vector3& handPosition);

    //! \brief Plays the sound of the family (a folder below sounds/Spatial) at the position
    void playSound(const std::string& family, const Ogre::Vector3& position);

    //! \brief Moves the camera by the current shake. Called just before the frame is rendered; clearShake()
    //! takes it away again after the frame, so nothing else ever sees the shaken camera.
    void applyShake();
    //! \brief Takes the offset of applyShake() from the camera again; does nothing when no shake was applied
    void clearShake();

    //! \brief The number of particle systems that run now (for the console)
    inline uint32_t getNbParticleSystems() const
    { return static_cast<uint32_t>(mEmitters.size() + mOneShots.size() + mMarks.size()); }
    inline uint32_t getNbMovedObjects() const
    { return static_cast<uint32_t>(mMotionNodes.size() + mTurrets.size()); }

    //! \brief Forgets the beat of all hearts (the extras tell them again after every scan)
    inline void clearHeartRates()
    { mHeartRates.clear(); }

    //! \brief Speed factor of the effects marked "HeartRate" that sit at the heart at position (1 = calm
    //! heart, more = hurt heart). Every heart beats on its own; effects far from all told hearts stay calm.
    inline void addHeartRate(const Ogre::Vector3& position, double factor)
    { mHeartRates.push_back(HeartRate(position, factor)); }

private:
    struct Emitter
    {
        Emitter() :
            mEffect(0), mNode(nullptr), mSystem(nullptr), mEntity(nullptr), mFade(-1.0), mBaseWidth(1.0),
            mBaseHeight(1.0), mPhase(0.0), mCycle(0.0), mSeen(false)
        {}

        uint32_t mEffect;
        Ogre::SceneNode* mNode;
        Ogre::ParticleSystem* mSystem;
        //! The decoration mesh of an effect of the kind model (no particle system then)
        Ogre::Entity* mEntity;
        Ogre::Quaternion mBaseOrientation;
        Ogre::Vector3 mBasePosition;
        //! Seconds since the emitter was told to stop, negative while it is running
        double mFade;
        double mBaseWidth;
        double mBaseHeight;
        double mPhase;
        //! Cycles of the flicker so far (only used by effects that follow the heart rate)
        double mCycle;
        bool mSeen;
    };

    struct OneShot
    {
        OneShot() :
            mNode(nullptr), mSystem(nullptr), mLife(0.0)
        {}

        Ogre::SceneNode* mNode;
        Ogre::ParticleSystem* mSystem;
        double mLife;
    };

    //! \brief The remains of a destroyed door, which plays the clip Collapse (barricade) or Destroyed (every other
    //! door) and then sinks into the floor
    struct Collapse
    {
        //! \brief Creates remains that are not attached to a scene node yet
        Collapse() :
            mNode(nullptr), mEntity(nullptr), mAge(0.0), mBaseHeight(0.0)
        {}

        //! The scene node of the ghost copy of the door
        Ogre::SceneNode* mNode;
        //! The ghost copy of the door that plays the clip
        Ogre::Entity* mEntity;
        //! Seconds since the clip started
        double mAge;
        //! Height of the node at the start, from which it sinks
        double mBaseHeight;
        //! Name of the clip that is played
        std::string mClip;
    };

    //! \brief A cannon (or another object of an effect of kind turn) that follows creatures in range with its barrel
    struct Turret
    {
        //! \brief Creates a turret that is not attached to an object yet
        Turret() :
            mEffect(0), mPosition(Ogre::Vector3::ZERO), mRestFront(Ogre::Vector3::NEGATIVE_UNIT_Y), mSeat(nullptr),
            mGeneration(0)
        {}

        //! Name of the scene node of the object that is turned
        std::string mNodeName;
        //! Index of the effect (kind turn) that drives the turret
        uint32_t mEffect;
        //! Where the object stands
        Ogre::Vector3 mPosition;
        //! Direction (flat) the object looked in when it was first seen, where it turns back to
        Ogre::Vector3 mRestFront;
        //! The seat the object belongs to, to tell enemies from friends
        Seat* mSeat;
        //! Scan in which the object was last seen; an older turret is sent back to rest and removed
        uint32_t mGeneration;
    };

    //! \brief A rolling object (kind roll) with its dust trail, which breaks up at the end of its way
    struct Roller
    {
        Roller() :
            mNode(nullptr), mEntity(nullptr), mTrailNode(nullptr), mTrail(nullptr), mEffect(0), mStart(Ogre::Vector3::ZERO),
            mDirection(Ogre::Vector3::UNIT_X), mAge(0.0)
        {}

        Ogre::SceneNode* mNode;
        Ogre::Entity* mEntity;
        Ogre::SceneNode* mTrailNode;
        Ogre::ParticleSystem* mTrail;
        uint32_t mEffect;
        Ogre::Vector3 mStart;
        Ogre::Vector3 mDirection;
        double mAge;
    };

    //! \brief One animated crawling creature of an effect of the kind crawl (a maggot, a worm or a beetle)
    struct Crawler
    {
        //! \brief Creates a crawler that is not in the scene yet and appears at time mDue
        Crawler() :
            mNode(nullptr), mEntity(nullptr), mEffect(0), mStart(Ogre::Vector3::ZERO), mDirection(Ogre::Vector3::UNIT_X),
            mDue(0.0), mAge(0.0), mSpeedFactor(1.0), mSizeFactor(1.0), mPhase(0.0)
        {}

        Ogre::SceneNode* mNode;
        Ogre::Entity* mEntity;
        uint32_t mEffect;
        Ogre::Vector3 mStart;
        Ogre::Vector3 mDirection;
        //! Clock time at which the crawler appears
        double mDue;
        //! Seconds since it appeared
        double mAge;
        //! Own share of the speed of the effect, so that the crawlers do not move in step
        double mSpeedFactor;
        //! Own share of the size of the effect, so that the crawlers of one kind differ in size
        double mSizeFactor;
        //! Phase of the sideways wiggle
        double mPhase;
    };

    //! \brief Where a creature was at the last scan and whose it is
    struct CreatureSpot
    {
        //! \brief Creates a spot at the origin that belongs to nobody
        CreatureSpot() :
            mPosition(Ogre::Vector3::ZERO), mSeat(nullptr)
        {}

        //! Where the creature was
        Ogre::Vector3 mPosition;
        //! The seat the creature belongs to
        Seat* mSeat;
    };

    //! \brief A bolt (kind beam) or a flying object (kind projectile) on its way to the target
    struct Flight
    {
        //! \brief Creates a flight that is not attached to a scene node yet
        Flight() :
            mNode(nullptr), mEntity(nullptr), mTrailNode(nullptr), mTrailSystem(nullptr), mBeam(false),
            mStart(Ogre::Vector3::ZERO), mEnd(Ogre::Vector3::ZERO), mAge(0.0), mDuration(DEFAULT_FLIGHT_DURATION), mWidth(1.0),
            mArc(0.0), mFlickerRate(DEFAULT_FLIGHT_FLICKER_RATE), mFlickerClock(0.0)
        {}

        //! The scene node that carries the mesh
        Ogre::SceneNode* mNode;
        //! The mesh of the bolt or of the flying object (none for a trail only)
        Ogre::Entity* mEntity;
        //! The scene node of the trail
        Ogre::SceneNode* mTrailNode;
        //! The particle system that trails behind a projectile
        Ogre::ParticleSystem* mTrailSystem;
        //! True for a bolt, false for a projectile
        bool mBeam;
        //! Where it starts
        Ogre::Vector3 mStart;
        //! The target
        Ogre::Vector3 mEnd;
        //! Seconds since the start
        double mAge;
        //! Seconds it needs to arrive (a bolt stays that long)
        double mDuration;
        //! Width of a bolt
        double mWidth;
        //! Height of the arc of a projectile
        double mArc;
        //! Flickers per second of a bolt
        double mFlickerRate;
        //! Seconds since the last flicker of a bolt
        double mFlickerClock;
        //! Event raised at the target on arrival (projectile)
        std::string mLand;
    };

    //! \brief A sound that waits for its time (Delay of an event effect)
    struct PendingSound
    {
        PendingSound() :
            mPosition(Ogre::Vector3::ZERO), mDue(0.0)
        {}

        std::string mFamily;
        Ogre::Vector3 mPosition;
        double mDue;
    };

    struct MotionInstance
    {
        MotionInstance() :
            mEffect(0), mPhase(0.0), mCycle(0.0), mIntensity(0.0), mWanted(false)
        {}

        uint32_t mEffect;
        double mPhase;
        //! Cycles of the motion so far (only used by effects that follow the heart rate)
        double mCycle;
        double mIntensity;
        bool mWanted;
    };

    //! \brief An object that is moved, with what is needed to put it back
    struct MotionNode
    {
        MotionNode() :
            mMovesPosition(false), mMovesOrientation(false), mMovesScale(false),
            mBasePosition(Ogre::Vector3::ZERO), mBaseScale(Ogre::Vector3::UNIT_SCALE), mClock(0.0), mSeen(false)
        {}

        std::string mNodeName;
        //! Which parts of the node are driven by the motions (put back only these)
        bool mMovesPosition;
        bool mMovesOrientation;
        bool mMovesScale;
        Ogre::Quaternion mBaseOrientation;
        Ogre::Vector3 mBasePosition;
        Ogre::Vector3 mBaseScale;
        double mClock;
        bool mSeen;
        std::vector<MotionInstance> mMotions;
    };

    //! \brief A place where an effect could be shown, found by the scan
    struct Candidate
    {
        Candidate() :
            mEffect(0), mPosition(Ogre::Vector3::ZERO), mDistance(0.0), mPriority(0), mYaw(0.0), mActive(false)
        {}

        uint32_t mEffect;
        //! Name of the entity (objects) or the tile (tiles)
        std::string mTarget;
        //! Name of the scene node to move when the target is not an entity (bridge of a tile)
        std::string mNodeName;
        Ogre::Vector3 mPosition;
        double mDistance;
        int32_t mPriority;
        //! Degrees around the vertical axis (kind model): the decoration looks away from the wall
        double mYaw;
        bool mActive;
    };

    struct BusyInfo
    {
        BusyInfo() :
            mLastBusy(0.0), mLastTouched(0.0), mEverBusy(false)
        {}

        double mLastBusy;
        double mLastTouched;
        //! A creature was close at some time (used for "Vacated")
        bool mEverBusy;
    };

    void buildIndex();
    //! \brief Collects visible effects and occupants using their logical animation states.
    void scan();
    //! \brief Hands the torch list of the client map to mWallTorches when it has changed
    void syncWallTorches();
    //! \brief Finds the objects near the camera that have effects and collects the candidates for them
    void scanObjects(Ogre::Camera* camera, const Ogre::Vector3& cameraPosition);
    //! \brief Finds the tiles near the camera that have effects and collects the candidates for them. A sound of a tile
    //! (Kind Sound on Target Tile: the hum of a mana well, the loop of a lava lake) is heard from the nearest matching
    //! tile only, so a large lake or rock face gives one sound and not one per tile.
    void scanTiles(Ogre::Camera* camera, const Ogre::Vector3& cameraPosition, const Ogre::Vector3& lookPoint);
    void scanEntityEvents(Ogre::Camera* camera, const Ogre::Vector3& cameraPosition);
    //! \brief Detects creature events using logical sleep states rather than rendered clip names.
    void scanCreatureEvents();
    //! \brief Raises HeartHit (and the state for "When Hit") when the health of the own dungeon heart, as the heart badge
    //! shows it, has gone down since the last scan
    void scanHeartHit();
    void reconcile();
    //! \brief Plays due object clips and sounds and maintains visible looping room sounds
    //! \brief Plays due object clips and sounds, and maintains configured sound loops.
    //! \brief Plays timed object clips and sounds, and reconciles visible looping sounds.
    void playClips();
    //! \brief Starts visible sound loops and stops loops whose targets no longer qualify.
    void updateSoundLoops();
    //! \brief Stops and releases all sound loops owned by the room ambience.
    //! \brief Stops and forgets every spatial sound loop owned by this ambience instance.
    void stopSoundLoops();
    void updateEmitters(double timeSinceLastFrame);
    //! \brief Ends the one-shot effects of the list whose time is over
    void updateOneShots(std::vector<OneShot>& oneShots, double timeSinceLastFrame);
    void updatePendingSounds();
    //! \brief Lets a destroyed door (the door entity of the given type on the tile, which the server is about to
    //! remove) play the clip Collapse (barricade) or Destroyed (every other door) of its skeleton on a ghost copy
    void startCollapse(int32_t tileX, int32_t tileY, const std::string& typeName);
    //! \brief Moves the clips of the remains of destroyed doors on, lets them lie a moment and sinks them
    void updateCollapses(double timeSinceLastFrame);
    //! \brief Removes the ghost copy of a destroyed door from the scene
    void destroyCollapse(Collapse& collapse);
    //! \brief Lets the objects of effects of kind turn follow the creatures near them, or go back to rest
    void updateTurrets(double timeSinceLastFrame);
    //! \brief Turns the object of a turret back to the direction it looked in when it was first seen
    void restoreTurret(const Turret& turret);
    //! \brief Starts a rolling object of the effect (kind roll) at the given place; true if it was started
    bool startRoll(const AmbienceEffect& effect, uint32_t effectIndex, const Ogre::Vector3& position);
    void updateRollers(double timeSinceLastFrame);
    //! \brief Ends a roller: the object goes; with leaveEffects its fragments and the last dust stay for a moment
    void finishRoller(Roller& roller, bool leaveEffects);
    //! \brief Plans the crawlers of an effect of the kind crawl at the given place; true if any were planned
    bool startCrawl(const AmbienceEffect& effect, uint32_t effectIndex, const Ogre::Vector3& eventPosition);
    //! \brief Creates the crawlers that are due, moves and animates the running ones and removes those that are done
    void updateCrawlers(double timeSinceLastFrame);
    //! \brief Removes the mesh and the scene node of a crawler from the scene
    void destroyCrawler(Crawler& crawler);
    //! \brief Lets a running view shake fade out and moves its phase on
    void updateShake(double timeSinceLastFrame);
    //! \brief Starts a beam or a projectile (effect kinds beam and projectile) for an event at the given place
    void startFlight(const AmbienceEffect& effect, const Ogre::Vector3& position);
    //! \brief Moves the bolts and flying objects on and raises the landing events of those that arrived
    void updateFlights(double timeSinceLastFrame);
    //! \brief Removes the scene objects of a bolt or flying object
    void destroyFlight(Flight& flight);
    //! \brief Starts a view shake of the effect (kind shake) for an event at the given place
    //! \param effect The shake effect; Amount is its strength at the middle of the view.
    //! \param position Where the event happened.
    //! \param lookPoint The point on the floor the camera looks at, from which the distance is measured.
    void startShake(const AmbienceEffect& effect, const Ogre::Vector3& position, const Ogre::Vector3& lookPoint);
    void updateMotions(double timeSinceLastFrame);
    void destroyEmitter(Emitter& emitter);
    bool createModel(const std::string& mesh, const Ogre::Vector3& position, double yaw, const std::string& baseName,
        Ogre::SceneNode*& node, Ogre::Entity*& entity);
    void moveModel(Emitter& emitter, const AmbienceEffect& effect, double timeSinceLastFrame);
    void restoreMotionNode(MotionNode& motionNode);

    bool isCreatureNear(double x, double y, double radius) const;
    //! \brief True if a creature that sleeps is within the radius of the point
    bool isSleeperNear(double x, double y, double radius) const;
    //! \brief True if the skeleton of the entity has the clip (remembered per mesh, so a missing clip costs nothing)
    bool hasClip(MovableGameEntity* entity, const std::string& clip);
    //! \brief Plays the clip of an event effect (kind clip) once on the nearest object of Object within Amount tiles of
    //! the position; false when there is none or it has no such clip
    bool playEventClip(const AmbienceEffect& effect, const Ogre::Vector3& position);
    //! \brief Plays the clip of an event effect (kind creatureClip) once on the creature; false when it is on its way,
    //! unknown or has no such clip
    //! \brief Plays an ambient clip only on an idle creature that is alive and conscious.
    bool playCreatureClip(const AmbienceEffect& effect, const std::string& creatureName);
    //! \brief Lets an object that loops the clip of the effect (kind clip with Loop) finish on the last pose of the clip,
    //! which is its pose at rest
    void stopLoopClip(RenderedMovableEntity* entity, const AmbienceEffect& effect);
    //! \brief True if the dungeon heart at the position belongs to the local keeper and its health fraction (as the
    //! heart badge shows it) is below the given value
    //! \param position Where the heart stands.
    //! \param below The health fraction (0 to 1) under which the heart counts as low.
    bool isLocalHeartBelow(const Ogre::Vector3& position, double below) const;
    //! \brief Updates and returns the state "no creature for a while" of a target
    bool isIdleLongEnough(const std::string& key, bool busy, double after);
    //! \brief The state "Empty" (When Empty) or "Vacated" (When Vacated) of a target, depending on the effect
    //! \param effect The effect; mWhen tells which of the two is asked and mAfter is the time in seconds.
    //! \param key The key under which the state of the target is kept.
    //! \param busy True if a creature is close to the target now.
    //! \return For When Empty true once no creature was close for mAfter seconds; for When Vacated the same, but only
    //! for a target that was used at some time while it was watched.
    bool isIdleState(const AmbienceEffect& effect, const std::string& key, bool busy);
    //! \brief The distance up to which the effect is shown: shorter in the mode "reduced", except for a sound, which
    //! is heard as in the mode "full" in every mode.
    double getDistanceLimit(const AmbienceEffect& effect) const;
    //! \brief Whether the mode lets the effect run. A sound (kind sound) runs in every mode: the setting of the room
    //! ambience changes only the visual effects, the sounds go by their volume sliders (SoundVolumes). A visual
    //! effect runs in the mode "full", only the reduced ones in "reduced" and none in "off".
    bool isEffectUsable(const AmbienceEffect& effect) const;
    //! \brief Creates a particle system from the named template at the position and attaches it to a new scene node.
    //! Returns false if the template is unknown; on success node and particleSystem are set
    bool createParticleSystem(const std::string& system, const Ogre::Vector3& position, const std::string& baseName,
        Ogre::SceneNode*& node, Ogre::ParticleSystem*& particleSystem);
    //! \brief The effects of the given kind for the objects with the given mesh name, remembered per mesh
    const std::vector<uint32_t>& getObjectEffects(const std::string& meshName, const std::string& kind);
    //! \brief The effects for a bridge tile, found by the mesh of its bridge and the visual of the ground under it
    std::vector<uint32_t> getBridgeEffects(Tile* tile) const;
    //! \brief True if the position is at most limit away from the camera position and a box of the given radius
    //! around it is inside the view of the camera
    bool isVisibleNear(Ogre::Camera* camera, const Ogre::Vector3& cameraPosition, const Ogre::Vector3& position,
        double radius, double limit) const;

    GameMap* mGameMap;
    std::string mConfigPath;
    RoomAmbienceConfig mConfig;
    Mode mMode;
    double mClock;
    double mScanTimer;
    double mPruneTimer;
    uint32_t mUniqueNumber;
    //! Names of missing particle systems and meshes already reported
    std::set<std::string> mMissingSystems;

    //! Effects per tile visual (indexed by the TileVisual value), per mesh name (memo) and per event
    std::vector<std::vector<uint32_t> > mTileEffects;
    std::map<std::string, std::vector<uint32_t> > mObjectEffectsMemo;
    std::map<std::string, std::vector<uint32_t> > mEventEffects;
    //! Effects of bridge tiles, per bridge mesh and per tile visual (lavaGround, waterGround)
    std::map<std::string, std::vector<uint32_t> > mBridgeEffects;
    std::vector<uint32_t> mNoEffects;
    std::vector<uint32_t> mObjectWildcardEffects;
    double mScanRadius;
    //! \brief How fast a dungeon heart beats, as told by RoomAmbienceExtras
    struct HeartRate
    {
        //! \brief Creates the beat of the heart at the given position
        //! \param position Where the heart stands.
        //! \param factor Beats per second as a multiple of the calm beat.
        HeartRate(const Ogre::Vector3& position, double factor) :
            mPosition(position), mFactor(factor)
        {}

        //! Where the heart stands
        Ogre::Vector3 mPosition;
        //! Beats per second as a multiple of the calm beat
        double mFactor;
    };

    //! \brief Beat factor of the heart nearest to position, 1 if there is none within a few tiles
    double getHeartRateFactor(const Ogre::Vector3& position) const;

    //! How fast the dungeon hearts beat, found at the last scan
    std::vector<HeartRate> mHeartRates;

    //! The grain of one hatchery as last told by the server
    struct GrainRoom
    {
        GrainRoom() :
            mMax(0), mExpire(0.0)
        {}

        //! Level of the tiles that are not full, by x * 65536 + y
        std::map<int64_t, int32_t> mLevels;
        int32_t mMax;
        //! Clock time after which the list is not trusted any more
        double mExpire;
    };

    //! \brief Grain level of the floor of a hatchery tile; 0 (no grain shown) while the server has not told the grain of its hatchery yet
    int32_t getGrainLevel(Tile* tile) const;

    std::map<std::string, GrainRoom> mGrainRooms;

    //! \brief The dirt stage (0 - 3) of a floor tile as the server last told it; 0 when it never did (clean)
    //! \param tile The floor tile.
    int32_t getTileDirtStage(Tile* tile) const;

    //! The dirt stage (1 - 3) of every dirty floor tile as last told by the server, by x * 65536 + y
    std::map<int64_t, int32_t> mDirtStages;
    //! The dirt stage (1 - 3) of every room as last told by the server, by room name
    std::map<std::string, int32_t> mRoomDirtStages;
    RoomAmbienceExtras mExtras;
    WallTorchView mWallTorches;
    //! Version of GameMap::getWallTorches() that was handed to mWallTorches last
    uint32_t mWallTorchesVersion;

    std::map<std::string, Emitter> mEmitters;
    std::vector<OneShot> mOneShots;
    //! Ground marks (kind mark), oldest first
    std::vector<OneShot> mMarks;
    std::map<std::string, MotionNode> mMotionNodes;
    //! Objects that follow creatures (kind turn), per entity name
    std::map<std::string, Turret> mTurrets;
    //! Time until which a trap (key "x,y" of its tile) keeps its turn, because the server aims it for a shot
    std::map<std::string, double> mTurretHoldUntil;
    std::vector<Roller> mRollers;
    //! Crawling creatures (kind crawl), waiting for their time or running
    std::vector<Crawler> mCrawlers;
    //! Where the creatures were at the last scan
    std::vector<CreatureSpot> mCreatureSpots;
    std::map<std::string, BusyInfo> mBusy;
    std::map<std::string, double> mLastEventTime;
    //! View shake: seconds left and in total, strength in world units at the start, shakes per second, phase
    double mShakeTime;
    double mShakeTotal;
    double mShakeAmount;
    double mShakeSpeed;
    double mShakePhase;
    //! Offset the camera node was moved by in applyShake (zero when not applied)
    Ogre::Vector3 mShakeApplied;
    //! Time until which a door (key "x,y" of its tile) counts as hit, for the effects "When Hit"
    std::map<std::string, double> mHitUntil;
    //! Time until which a trap (key "x,y" of its tile) counts as reloading or empty, for the effects
    //! "When Reloading" and "When Ready"
    std::map<std::string, double> mReloadingUntil;
    //! Time until which a door (key "x,y" of its tile) counts as destroyed, so that it is not also reported as sold
    std::map<std::string, double> mWreckedUntil;
    std::vector<PendingSound> mPendingSounds;
    //! The remains of destroyed doors that are shown
    std::vector<Collapse> mCollapses;
    //! The bolts and flying objects that are on their way
    std::vector<Flight> mFlights;

    //! Positions of the creatures on the map at the last scan
    std::vector<Ogre::Vector3> mCreaturePositions;
    //! Positions of the creatures that sleep at the last scan
    std::vector<Ogre::Vector3> mSleeperPositions;
    std::vector<Candidate> mParticleCandidates;
    std::vector<Candidate> mMotionCandidates;
    std::vector<Candidate> mClipCandidates;
    //! Time at which an object plays its next clip (kind clip)
    std::map<std::string, double> mClipTimers;
    //! Spatial sound loop handles, keyed by object name and effect name.
    //! Sound-loop handles by object and effect, stopped when that visible effect disappears.
    //! \brief Spatial sound handles keyed by target and effect, owned until the target leaves view.
    std::map<std::string, uint32_t> mSoundLoops;
    //! Time until which an object plays a clip of an event (a bed that wakes up) and must not be restarted by a looping clip
    std::map<std::string, double> mClipHoldUntil;
    //! Clips that a mesh has (key "mesh|clip"), so that the skeleton is asked only once
    std::map<std::string, bool> mClipKnown;
    //! Dice of its own, so the game random sequence is untouched
    std::mt19937 mRandom;

    //! Tile visual seen at the last scan per tile (255 = never seen), used to find rooms built or sold
    std::vector<uint8_t> mSeenVisual;
    int32_t mSeenSizeX;
    int32_t mSeenSizeY;
    uint32_t mEventsThisScan;

    struct EntitySnapshot
    {
        EntitySnapshot() :
            mType(0), mPosition(Ogre::Vector3::ZERO), mGeneration(0)
        {}

        uint32_t mType;
        Ogre::Vector3 mPosition;
        uint32_t mGeneration;
    };
    //! What was seen of a creature at the last scan (dormitory wake-up, enemy in a guard room, healing)
    struct CreatureSnapshot
    {
        CreatureSnapshot() :
            mHp(0.0), mSleeping(false), mPrisoner(false), mSeat(nullptr), mEnemyInGuardRoom(false),
            mLastHealed(-100.0), mGeneration(0)
        {}

        double mHp;
        bool mSleeping;
        //! Is in jail (a prison or a torture chamber)
        bool mPrisoner;
        //! The seat the creature belonged to (a change in a torture chamber is a conversion)
        Seat* mSeat;
        bool mEnemyInGuardRoom;
        double mLastHealed;
        uint32_t mGeneration;
    };
    std::map<std::string, CreatureSnapshot> mKnownCreatures;
    bool mCreaturesInitialized;
    std::map<std::string, EntitySnapshot> mKnownEntities;
    uint32_t mGeneration;
    bool mEntitiesInitialized;
    //! Heart health (points) of the badge at the last scan, negative while unknown
    double mLastHeartHP;
};

#endif // ROOMAMBIENCE_H
