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

#ifndef MOVABLEGAMEENTITY_H
#define MOVABLEGAMEENTITY_H

#include "entities/GameEntity.h"

#include <Ogre.h>

#include <deque>
#include <cstdint>
#include <list>

class Tile;

namespace EntityAnimation
{
    static const std::string idle_anim = "Idle";
    static const std::string flee_anim = "Flee";
    static const std::string die_anim = "Die";
    static const std::string rot_anim = "Rot";
    static const std::string dig_anim = "Dig";
    static const std::string attack_anim = "Attack1";
    static const std::string claim_anim = "Claim";
    //! A worker sweeps the dirt off a floor tile with the cleaning broom (INGAME-QS-10 K26); a skeleton without this
    //! clip plays the claim clip
    static const std::string clean_anim = "Clean";
    static const std::string walk_anim = "Walk";
    //! Clip of a creature that walks with something in its arms (clients only, chosen where the Walk clip is
    //! applied when the skeleton has it, the entity state stays Walk)
    static const std::string carry_walk_anim = "CarryWalk";
    //! Clip of a badly hurt creature that walks (limping walk, same length and key times as Walk; clients only, chosen
    //! where the Walk clip is applied when the skeleton has it, the entity state stays Walk). CarryWalk wins over it
    static const std::string walk_hurt_anim = "WalkHurt";
    static const std::string sleep_anim = "Sleep";
    static const std::string drop_anim = "Drop";
    static const std::string getup_anim = "GetUp";
    static const std::string combat_attack_anim = "CombatAttack";
    static const std::string ranged_attack_anim = "RangedAttack";
    static const std::string eat_chicken_anim = "EatChicken";
    //! The former floor squat; nothing requests it any more, a skeleton without RelievePit still falls back to it
    //! (a skeleton without the clip plays Idle)
    static const std::string relieve_anim = "Relieve";
    //! A creature stands bent over with half bent knees and its hands on its thighs to relieve itself, over the hole
    //! of a toilet seat or on the floor; a skeleton without the clip plays Relieve. The clip loops only the bent over
    //! pose with its gentle pushes: the client blends the body down into it once and up out of it once (isBentOverClip).
    static const std::string relieve_pit_anim = "RelievePit";
    //! A creature sits low in the mud bath; a skeleton without the clip plays Idle.
    static const std::string bathe_anim = "Bathe";
    //! A creature tucks into a cannonball jump; a skeleton without the clip plays Idle.
    static const std::string jump_anim = "Jump";
    //! A creature sniffs at food it was given (server action state; the client shows the idle clip and a reaction)
    static const std::string sniff_anim = "Sniff";
    //! A worker pulls a hurt creature backwards by the legs (the clip it plays while walking; the room
    //! configuration names the clip of the skeleton, see DormitoryWoundedDragWorkerClip)
    static const std::string drag_anim = "Drag";
    //! The hurt creature that is pulled lies on the ground and slides behind the worker (see
    //! DormitoryWoundedDragCreatureClip)
    static const std::string dragged_anim = "Dragged";
    //! Clip of a drunk creature that walks (swaying walk, same length and key times as Walk; clients only, chosen
    //! where the Walk clip is applied when the skeleton has it, the entity state stays Walk)
    static const std::string stagger_anim = "Stagger";
    //! A drunk creature vomits (server action state; a skeleton without the clip plays Idle)
    static const std::string vomit_anim = "Vomit";
    //! Idle clip of a creature with a hangover (clients only, chosen where the Idle clip is applied when the
    //! skeleton has it, the entity state stays Idle)
    static const std::string hangover_anim = "Hangover";
    //! A creature raises a mug to its mouth in a tavern, with the mug in its right hand (a skeleton without the clip
    //! plays Idle)
    static const std::string drink_anim = "Drink";
    //! Two guests of a tavern arm-wrestle (a skeleton without the clip plays the attack clip)
    static const std::string armwrestle_anim = "ArmWrestle";
    //! A guest of a tavern slaps its opponent in a slap duel (a skeleton without the clip plays the attack clip)
    static const std::string slap_anim = "Slap";
    //! Two guests of a tavern shake and throw dice (a skeleton without the clip plays Idle)
    static const std::string dice_anim = "Dice";
    //! A boss looks reproachfully at a hero (ability BossGlare; a skeleton without the clip plays the attack clip)
    static const std::string stare_anim = "Stare";
    //! A boss breathes fire forward (ability BossFireCone; a skeleton without the clip plays the attack clip)
    static const std::string fire_breath_anim = "FireBreath";
    //! A boss talks without a pause and waves (ability BossMonologue; a skeleton without the clip plays the attack clip)
    static const std::string monologue_anim = "Monologue";
    //! A boss reads out his last will (ability BossFear; a skeleton without the clip plays the attack clip)
    static const std::string last_will_anim = "LastWill";
    //! A boss reaches out with his cold dead hand (ability BossSlow; a skeleton without the clip plays the attack clip)
    static const std::string dead_hand_anim = "DeadHand";
    //! A boss stirs up a quarrel over the inheritance (ability BossTurn; a skeleton without the clip plays the attack clip)
    static const std::string feud_anim = "Feud";
    //! The loser of a slap duel lies on the floor (a skeleton without the clip plays Dragged, then Idle)
    static const std::string knockedout_anim = "KnockedOut";
    //! A guest of a tavern sits on a bench (a skeleton without the clip plays Idle)
    static const std::string sit_anim = "Sit";
    //! A seated guest of a tavern drinks from a mug in its right hand (a skeleton without the clip plays Drink)
    static const std::string sit_drink_anim = "SitDrink";
    //! A seated guest of a tavern swings at its opponent in a slap duel (a skeleton without the clip plays Slap)
    static const std::string sit_slap_anim = "SitSlap";
    //! A seated guest of a tavern reels from a slap (a skeleton without the clip plays Sit)
    static const std::string sit_slapped_anim = "SitSlapped";
    //! Two seated guests of a tavern arm-wrestle (a skeleton without the clip plays ArmWrestle)
    static const std::string sit_armwrestle_anim = "SitArmWrestle";
    //! Two seated guests of a tavern shake and throw dice (a skeleton without the clip plays Dice)
    static const std::string sit_dice_anim = "SitDice";
    //! The seated loser of a slap duel with no free floor around it slumps on its seat (a skeleton without the clip plays Sit)
    static const std::string sit_slumped_anim = "SitSlumped";
    //! The winner of an arm wrestling game in its last turns (a skeleton without the clip plays SitArmWrestle)
    static const std::string armwrestle_win_anim = "ArmWrestleWin";
    //! The loser of an arm wrestling game in its last turns (a skeleton without the clip plays SitArmWrestle)
    static const std::string armwrestle_lose_anim = "ArmWrestleLose";
    //! The seated winner of an arm wrestling game in its last turns (a skeleton without the clip plays SitArmWrestle, or
    //! ArmWrestleWin when it has no seated clips)
    static const std::string sit_armwrestle_win_anim = "SitArmWrestleWin";
    //! The seated loser of an arm wrestling game in its last turns (a skeleton without the clip plays SitArmWrestle, or
    //! ArmWrestleLose when it has no seated clips)
    static const std::string sit_armwrestle_lose_anim = "SitArmWrestleLose";
    //! The seated winner of a dice game in its last turns (a skeleton without the clip plays SitDice)
    static const std::string sit_dice_win_anim = "SitDiceWin";
    //! The seated loser of a dice game in its last turns (a skeleton without the clip plays SitDice)
    static const std::string sit_dice_lose_anim = "SitDiceLose";
    //! \brief True for the seated tavern clips (Sit, SitDrink and the others).
    inline bool isSeatClip(const std::string& clip)
    {
        return clip.compare(0, sit_anim.size(), sit_anim) == 0;
    }
    //! \brief True for the clip that holds a creature bent over (RelievePit): it loops the bent over pose only, so the
    //! client blends from the clip before into it and from it into the clip after it, like sitting down and getting up.
    inline bool isBentOverClip(const std::string& clip)
    {
        return clip == relieve_pit_anim;
    }
    //! \brief True for the two clips in which a tavern guest drinks from its mug (Drink and SitDrink).
    inline bool isDrinkClip(const std::string& clip)
    {
        return (clip == drink_anim) || (clip == sit_drink_anim);
    }
    //! \brief True for the clip in which a worker sweeps with the cleaning broom in its right hand (Clean, INGAME-QS-10
    //! K26): the client shows the broom and puts the worker's own tool away while it plays.
    inline bool holdsBroom(const std::string& clip)
    {
        return clip == clean_anim;
    }
    //! Idle moments of a worker (cosmetic reaction clips, source/render/CreatureReactions.cpp): it sweeps the floor,
    //! leans on its pick or whets a blade, each with that prop in its hands
    static const std::string sweep_idle_anim = "Sweep";
    static const std::string lean_anim = "Lean";
    static const std::string sharpen_anim = "Sharpen";
    //! The infirmary shaman smells at a bundle of herbs
    static const std::string herb_sniff_anim = "HerbSniff";
    //! The infirmary shaman shakes her rattle over a patient
    static const std::string rattle_shake_anim = "RattleShake";
    //! The infirmary shaman stumbles over a bucket and falls
    static const std::string trip_over_bucket_anim = "TripOverBucket";
    //! The infirmary shaman tastes a potion from a small flask
    static const std::string potion_taste_anim = "PotionTaste";
    //! A frightened creature flinches and hops back; the client falls back to Idle when absent.
    static const std::string scared_anim = "Scared";
    //! A hunter holds the capture nozzle forward; the client falls back to Attack when absent.
    static const std::string beam_anim = "Beam";
    //! A hunter throws its capture box underhand; the client falls back to Attack when absent.
    static const std::string throw_anim = "Throw";
    //! A hunter tips its box over the press rim; the client falls back to Attack when absent.
    static const std::string empty_anim = "Empty";
    //! A resting creature lies on the floor (cosmetic reaction clip, source/render/CreatureReactions.cpp)
    static const std::string ambient_lie_anim = "AmbientLie";
    //! A creature dances (cosmetic reaction clip; the infirmary shaman dances too)
    static const std::string dance_anim = "Dance";
    //! A creature cheers (cosmetic reaction clip)
    static const std::string happy_anim = "Happy";
    //! A creature stretches its limbs (cosmetic reaction clip)
    static const std::string stretch_anim = "Stretch";
    //! \brief True for the clips in which a creature lies, sleeps, bathes, relieves itself, vomits, dances, cheers,
    //! stretches or throws (AmbientLie, Sleep, Bathe, RelievePit, Vomit, Dance, Happy, Stretch, Throw): its hands and
    //! body move so far that a weapon or shield in its hands would reach through its own body or the floor.
    inline bool hidesWeaponsAtRest(const std::string& clip)
    {
        return (clip == ambient_lie_anim) || (clip == sleep_anim) || (clip == bathe_anim) ||
            (clip == relieve_pit_anim) || (clip == vomit_anim) || (clip == dance_anim) || (clip == happy_anim) ||
            (clip == stretch_anim) || (clip == throw_anim);
    }
    //! \brief True for the clips that show no attached weapon: the seated tavern clips (a sword or a staff would reach
    //! through the table), the standing Drink (the mug sits on the same hand bone as the weapon, decision 863) and the
    //! lying, sleeping, bathing, toilet, vomiting, dance, cheer, stretch and throw clips (hidesWeaponsAtRest).
    inline bool hidesWeapons(const std::string& clip)
    {
        return isSeatClip(clip) || (clip == drink_anim) || hidesWeaponsAtRest(clip);
    }
};

//! \brief Moves and animates an entity while keeping deferred strikes synchronized with its displayed pose.
class MovableGameEntity : public GameEntity
{
public:
    //! \brief Creates a movable entity with no pending visual animation request.
    MovableGameEntity(GameMap* gameMap);

    virtual ~MovableGameEntity()
    {}

    //! \brief Checks if the destination queue is empty
    bool isMoving();


    /*! \brief Replaces an object's current walk queue with a new path. During the
     * walk, the entity will play walkAnim (looped). When it gets to the wanted position,
     * it will play endAnim (looped or not depending on loopEndAnim).
     * pathAlreadyRefined is for fully validated interaction routes with an exact endpoint.
     * Normal creature endpoints are spaced on the server and sent identically to every client.
     */
    void setWalkPath(const std::string& walkAnim, const std::string& endAnim, bool loopEndAnim,
                     bool playIdleWhenAnimationEnds, const std::vector<Ogre::Vector2>& path, bool walkDistortion,
                     bool pathAlreadyRefined = false);

    /*! \brief Converts a tile list to a vector of Ogre::Vector3
     *
     * If skipFirst is true, the first tile in the list will be skipped
     */
    static void tileToVector2(const std::list<Tile*>& tiles, std::vector<Ogre::Vector2>& path, bool skipFirst, Ogre::Real z);
    static void tileToVector3(const std::list<Tile*>& tiles, std::vector<Ogre::Vector3>& path, bool skipFirst, Ogre::Real z);

    //! \brief Clears all future destinations from the walk queue, stops the object where it is, and sets its animation state.
    //! This is a server side function
    void clearDestinations(const std::string& animation, bool loopAnim, bool playIdleWhenAnimationEnds);

    //! \brief Stops the object where it is, activating its queued animation as the same visual request.
    virtual void stopWalking();

    //! \brief Clients side function that corrects entities moves to allow several entities
    //! to be on the same tile
    virtual void correctEntityMovePosition(Ogre::Vector2& position)
    {}

    virtual void correctDropPosition(Ogre::Vector3& position) override;

    virtual double getMoveSpeed() const
    { return 1.0; }

    //! \brief Requests an animation and identifies it so delayed cosmetic hits cannot follow a later action.
    virtual void setAnimationState(const std::string& state, bool loop = true, const Ogre::Vector3& direction = Ogre::Vector3::ZERO, bool playIdleWhenAnimationEnds = true);

    //! \brief Like setAnimationState, but the whole clip takes clipSeconds game seconds on screen: a length chosen
    //! while the game runs (a slap of the tavern slap duel, 4 to 10 s). The server sends the length to the clients.
    //! The timing holds until another clip is requested; 0 plays the clip at its normal or configured rate.
    void setTimedAnimationState(const std::string& state, double clipSeconds, bool loop, const Ogre::Vector3& direction,
        bool playIdleWhenAnimationEnds);

    virtual double getAnimationSpeedFactor() const
    { return 1.0; }

    //! \brief Game seconds the whole clip takes on screen (the plans give clip lengths in seconds), 0 for the normal
    //! rate of one clip unit per game turn. The default reads the room configuration key ClipSeconds<clip>.
    virtual double getClipSeconds(const std::string& clip) const;

    //! \brief True once the current strike reaches the contact fraction, or its animation was interrupted.
    //! A strike queued behind movement or waiting for its facing turn has not reached contact yet.
    //! \param share Fraction of the displayed strike clip at which contact occurs.
    bool hasReachedAnimationContact(double share) const;

    //! \brief Returns the local visual request identity; queued activation retains the same value.
    uint64_t getAnimationSequence() const
    { return mAnimationSequence; }

    //! \brief Only the clients: how fast the walk and idle clips play on screen (cosmetic, the movement
    //! speed and every timing of the game stay as they are)
    virtual double getClientPoseSpeedFactor() const
    { return 1.0; }

    //! \brief Only the clients: called every frame before the clip time is advanced (cosmetic blending of getClientPoseSpeedFactor)
    virtual void updateClientPose(double timeSinceLastFrame)
    {}

    //! \brief Only the clients: a clip has just been started on screen (an archer starts its shot at the release)
    virtual void onClientClipStarted()
    {}

    //! \brief Only the clients: lets the entity run its clip itself this frame (the draw cycle of an archer).
    //! clipSeconds is the clip time of the frame at the normal rate, gameSeconds the game time. Returns true when it
    //! did; the clip is then neither advanced nor ended here.
    virtual bool advanceClientClip(double clipSeconds, double gameSeconds)
    { return false; }

    //! \brief Updates the entity path, movement, and direction. Note that entities
    //! are not expected to remove themselves or other entities from the gamemap
    //! in the update function. If they do, it might lead to crashes as the gamemap
    //! will iterate the movable entities vector. On the clients, the animation and the walking
    //! follow the game speed of the game settings.
    //! \param timeSinceLastFrame the elapsed time since last displayed frame in seconds.
    //! Deferred strikes use the same game-time scale as movement and skeletal clips.
    //! \brief Advances animation and walking; only real server walk steps feed crossing observers.
    virtual void update(Ogre::Real timeSinceLastFrame);

    void setWalkDirection(const Ogre::Vector3& direction);
    const Ogre::Vector3& getWalkDirection() const
    { return mWalkDirection; }

    virtual void setPosition(const Ogre::Vector3& v, GameMap *gameMap = nullptr ) override;

    inline void setAnimationState(Ogre::AnimationState* animationState)
    { mAnimationState = animationState; }

    inline Ogre::AnimationState* getAnimationState() const
    { return mAnimationState; }

    //! \brief Name of the animation the entity was last told to play (empty if none yet)
    inline const std::string& getAnimationStateName() const
    { return mPrevAnimationState; }

    //! \brief The points the entity still has to walk to (the first one is the next)
    inline const std::deque<Ogre::Vector2>& getWalkQueue() const
    { return mWalkQueue; }

    virtual void restoreEntityState() override;

    static std::string getMovableGameEntityStreamFormat();

protected:
    virtual void exportToStream(std::ostream& os) const override;
    virtual bool importFromStream(std::istream& is) override;
    virtual void exportToPacket(ODPacket& os, const Seat* seat) const override;
    virtual void importFromPacket(ODPacket& is) override;

    //! \brief Server: sets the time the current clip has already run (in turns, like the server counts it). The time is
    //! sent to a client with the full entity data, so a clip that was restored in the middle goes on from there.
    //! \param time The turns the clip has run; negative values count as 0.
    void setAnimationTime(double time);

    //! \brief Server: the time the current clip has really run (in turns, like the server counts it), the value a save
    //! keeps so that a clip can go on exactly where it was.
    //! \return The turns the current clip has run.
    double getAnimationTime() const;

    std::deque<Ogre::Vector2> mWalkQueue;
    std::string mPrevAnimationState;
    bool mPrevAnimationStateLoop;

private:
    //! Client: starts the clip of mPrevAnimationState on the model and tells the reactions
    void startAnimationClip();
    void fireObjectAnimationState(const std::string& state, bool loop, const Ogre::Vector3& direction, bool playIdleWhenAnimationEnds,
        double clipSeconds);
    Ogre::AnimationState* mAnimationState;
    std::string mDestinationAnimationState;
    bool mDestinationAnimationLoop;
    bool mDestinationPlayIdleWhenAnimationEnds;
    Ogre::Vector3 mDestinationAnimationDirection;
    Ogre::Vector3 mWalkDirection;
    double mAnimationTime;
    //! The clip name for which mClipSeconds was looked up in the room configuration.
    std::string mClipSecondsFor;
    //! Playing time in seconds that the room configuration (ClipSeconds<Clip>) gives the clip
    //! mClipSecondsFor, 0 when the clip plays at the normal rate of one clip unit per game turn.
    double mClipSeconds;
    //! The clip that setTimedAnimationState gave a playing time chosen at run time (empty: none).
    std::string mTimedClip;
    //! Game seconds the clip mTimedClip takes on screen; it wins over ClipSeconds<Clip>. Not saved: the tavern starts
    //! the next slap of a loaded duel with its own timing.
    double mTimedClipSeconds;
    //! The playing time setTimedAnimationState hands to the next setAnimationState call (0 = an untimed request).
    double mPendingTimedClipSeconds;
    //! Client: seconds the strike clip still waits for the turn to the target (0 = nothing waits). Not saved.
    double mBlowStartDelay;
    //! Local-only request identity for pending impacts; never serialized or sent to the server.
    uint64_t mAnimationSequence;
};


#endif // MOVABLEGAMEENTITY_H
