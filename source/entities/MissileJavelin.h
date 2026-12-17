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

#ifndef MISSILEJAVELIN_H
#define MISSILEJAVELIN_H

#include "entities/MissileOneHit.h"

#include <cstdint>
#include <map>
#include <string>
#include <iosfwd>

class GameMap;
class ODPacket;
class Tile;

//! \brief The javelin a creature type with the key ThrownJavelin throws with its MissileLaunch skill. It hurts like
//! every one hit missile, but it leaves the hand only at the release of the thrower's attack clip, so its hit comes
//! after the release.
//! Server: the javelin stays in the hand for the hold turns of the key, then it is aimed at the target where it stands
//! now and flies like every missile. A thrower that dies or leaves the map before that throws nothing.
//! Clients: the javelin in the hand is shown only from the grip to the release of the attack clip; at the release the
//! flying javelin leaves the hand and reaches the target when the server lets it hit. Without an attack clip the
//! javelin leaves the hand at the latest release time.
class MissileJavelin: public MissileOneHit
{
public:
    //! \brief Client: part of a turn the flight takes at least
    static const double MIN_FLIGHT_TURNS;
    //! \brief Height of the flying javelin above the ground (the height of the other missiles)
    static const double FLIGHT_HEIGHT;
    //! \brief Bone of the thrower the javelin is held at
    static const std::string HAND_BONE;

    //! \brief Steps of the throw on a client
    enum class ThrowPhase
    {
        windUp,
        flight,
        landed
    };

    //! \brief Creates the javelin on the server side, thrown by senderName at entityTarget. handMaterial names the
    //! material of the javelin model in the hand (empty for none), gripShare and releaseShare the shares of the attack
    //! clip where the hand takes the javelin and lets it go, holdTurns the turns the javelin stays in the hand.
    MissileJavelin(GameMap* gameMap, Seat* seat, const std::string& senderName, const std::string& meshName,
        const std::string& particleScript, const Ogre::Vector3& direction, double speed, double physicalDamage,
        double magicalDamage, double elementDamage, GameEntity* entityTarget, bool damageAllies, bool koEnemyCreature,
        bool notifyPlayerIfHit, const std::string& handMaterial, double gripShare, double releaseShare,
        uint32_t holdTurns);
    //! \brief Creates an empty javelin that is filled by importFromStream or importFromPacket
    MissileJavelin(GameMap* gameMap);

    //! \brief Gives the hand of the thrower back if this javelin still holds it (client)
    virtual ~MissileJavelin();

    //! \brief Returns the type used to identify this missile in saved games and packets.
    virtual MissileObjectType getMissileType() const override
    { return MissileObjectType::thrownJavelin; }

    //! \brief Server: keeps the javelin in the hand for the hold turns, then aims it once and moves it like every
    //! missile. A thrower that is dead or off the map during the hold throws nothing: the javelin is removed.
    virtual void doUpkeep() override;

    //! \brief Server: moves the javelin like every missile. Client: plays the hand, the release and the flight.
    virtual void update(Ogre::Real timeSinceLastFrame) override;

    //! \brief Client: true when the javelin in the hand is shown at the played share of the attack clip. clipShare
    //! below 0 means the thrower plays no attack clip (the hand keeps its javelin); clipStarted tells whether the
    //! attack clip of this throw has begun (an attack clip that is already past the release is the one before).
    static bool handShownAt(double clipShare, bool clipStarted, double gripShare, double releaseShare);

    //! \brief Client: true when the javelin leaves the hand. With the attack clip of this throw at releaseShare, at the
    //! latest one MIN_FLIGHT_TURNS before the server lets it hit (holdTurns after it appeared). seconds are the game
    //! seconds since the javelin appeared on the client.
    static bool releasedAt(double clipShare, bool clipStarted, double releaseShare, double seconds,
        double holdTurns, double turnSeconds);

    //! \brief Client: game seconds of the flight from the release to the hit on the server. The server lets the javelin
    //! hit holdTurns after it appeared plus one turn for each full speed of tiles to the target; the flight takes at
    //! least MIN_FLIGHT_TURNS.
    static double flightSeconds(double releaseSeconds, double holdTurns, double distance, double speed,
        double turnSeconds);

    //! \brief Name of the creature that threw the javelin
    const std::string& getThrowerName() const
    { return mThrowerName; }

    //! \brief Material of the javelin model in the thrower's hand (empty for none)
    const std::string& getHandMaterial() const
    { return mHandMaterial; }

    //! \brief Turns the javelin still stays in the hand on the server
    uint32_t getHoldTurns() const
    { return mHoldTurns; }

    //! \brief Creates a javelin from the saved game stream
    static MissileJavelin* getMissileJavelinFromStream(GameMap* gameMap, std::istream& is);
    //! \brief Creates a javelin from the network packet
    static MissileJavelin* getMissileJavelinFromPacket(GameMap* gameMap, ODPacket& is);

protected:
    //! \brief Client side: the javelin is still in the hand, the flying javelin is not seen before the release.
    //! The javelin takes the hand of the thrower over from an earlier javelin.
    virtual void createMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;
    //! \brief Client side: ends the flight at once and gives the hand back (the javelin left the view or was removed).
    virtual void destroyMeshLocal(NodeType nt = NodeType::MTILES_NODE) override;

    //! \brief Writes the one hit missile and the thrower, hand material, clip shares, hold turns and aim to the stream.
    void exportToStream(std::ostream& os) const override;
    //! \brief Reads what exportToStream wrote. Returns false if the stream is malformed.
    bool importFromStream(std::istream& is) override;
    //! \brief Sends the thrower, the hand material, the clip shares, the hold turns left and the target.
    void exportToPacket(ODPacket& os, const Seat* seat) const override;
    //! \brief Reads what exportToPacket sent.
    void importFromPacket(ODPacket& is) override;

private:
    //! \brief Client: the played share (0 to 1) of the attack clip the thrower shows now, or -1 when the thrower is
    //! gone or plays no attack clip
    double throwerClipShare() const;

    //! \brief Client: shows or hides the javelin model in the thrower's hand while this javelin holds the hand
    void showHand(bool shown);

    //! \brief Client: shows the javelin in the hand again and lets the hand go
    void returnHand();

    //! \brief Client: the javelin leaves the hand and starts its flight from the hand to the target
    void release();

    //! \brief Client: the flight is over, the flying javelin is hidden
    void land();

    std::string mThrowerName;
    std::string mHandMaterial;
    double mGripShare;
    double mReleaseShare;
    //! \brief Turns the javelin stays in the hand (server: turns left; clients: turns left when it appeared)
    uint32_t mHoldTurns;
    //! \brief Server: the javelin was aimed at the target at the end of the hold
    bool mAimed;
    //! \brief Name of the creature the javelin is thrown at (empty for none)
    std::string mFlightTargetName;

    //! \brief Client: step of the throw and game seconds since the javelin appeared
    ThrowPhase mThrowPhase;
    double mThrowSeconds;
    //! \brief Client: game seconds since the javelin appeared at which it left the hand and the flight lasts
    double mReleaseSeconds;
    double mFlightSeconds;
    //! \brief Client: the attack clip of this throw has begun
    bool mClipStarted;
    //! \brief Client: the share of the attack clip in the frame before (-1 for none)
    double mLastClipShare;
    //! \brief Client: the javelin model in the hand is shown now (while this javelin holds the hand)
    bool mHandShown;
    //! \brief Client: start and end of the flight
    Ogre::Vector3 mReleasePosition;
    Ogre::Vector3 mLandingPosition;
    //! \brief Client side: the javelin that holds the hand of each thrower (by thrower name)
    static std::map<std::string, MissileJavelin*> sHandHolders;
};

#endif // MISSILEJAVELIN_H
