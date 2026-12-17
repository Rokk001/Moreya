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

#ifndef BOWSTRINGVISUALS_H
#define BOWSTRINGVISUALS_H

#include <cstdint>
#include <string>

class Creature;

/*! \brief Client side look of an archer whose type has the key BowDraw: the bow string moves with the pulling hand and
 * an arrow lies on it while it is drawn.
 *
 * The draw clip (Attack1 of the Elf) runs as a cycle instead of from its start: a shot starts it at the release share,
 * so the string and the arrow snap away at the moment the server launches the arrow missile, and the missile flies as
 * before. After the follow through the clip goes on from its start: the hand takes a new arrow, grips the string at
 * the grip share, draws it and holds it at the hold share until the next shot. Without a shot for a while the archer
 * goes back to the idle clip with the string at rest. Between the grip and the release the middle of the string
 * follows the pulling hand (the weapon bone of the other hand) and the arrow lies from the string over the grip of the
 * bow; after the release the string snaps straight back within a short time.
 *
 * The string of the bow model is its submesh String: it is hidden and drawn here instead between its two ends, read
 * from that submesh. A bow without that submesh keeps its fixed string.
 *
 * A bow model with its own skeleton and an animation named like the draw clip draws itself: that animation plays in
 * step with the archer's draw clip (limbs bending, string following the fingers, the drawn arrow on its own bone), and
 * nothing is drawn, placed or turned here for it. The cycle above still sets the time of the archer's clip.
 *
 * Nothing here touches the game: the shot, its damage and its timing stay as they are, only the clients draw this.
 */
class BowStringVisuals
{
public:
    //! \brief Where in the draw clip the hand holds the new arrow, grips the string, holds it fully drawn and lets it go
    //! (shares 0 to 1)
    struct Timing
    {
        Timing() :
            mTake(0.0),
            mGrip(0.0),
            mHold(0.0),
            mRelease(0.0)
        {}

        double mTake;
        double mGrip;
        double mHold;
        double mRelease;
    };

    //! \brief The step of the draw cycle: off (another clip), the follow through after a shot, the draw of the next
    //! arrow from the clip start, and the hold at full draw
    enum class Phase
    {
        off,
        followThrough,
        draw,
        hold
    };

    //! \brief The state of the draw cycle of one archer (clip time in clip seconds, the other times in game seconds)
    struct Cycle
    {
        Cycle() :
            mPhase(Phase::off),
            mClipTime(0.0),
            mHeld(0.0),
            mSinceShot(SHOT_MEMORY),
            mShotInterval(0.0),
            mDrawSpeed(1.0)
        {}

        Phase mPhase;
        double mClipTime;
        //! Game seconds the string has been held at full draw
        double mHeld;
        //! Game seconds since the last shot (SHOT_MEMORY when there was none lately)
        double mSinceShot;
        //! Game seconds between the last two shots, 0 when unknown
        double mShotInterval;
        //! How many times faster than normal the draw runs so that it is done before the next shot
        double mDrawSpeed;
    };

    //! Game seconds after which a shot no longer tells the time between shots
    static const double SHOT_MEMORY;
    //! Game seconds the string is held at full draw without a new shot before the archer lowers the bow (idle clip)
    static const double HOLD_LIMIT;
    //! The draw is done this many game seconds before the expected next shot
    static const double HOLD_MARGIN;
    //! The draw never runs faster than this many times the normal clip rate
    static const double MAX_DRAW_SPEED;
    //! Game seconds the released string takes to snap back to its straight rest line
    static const double SNAP_SECONDS;
    //! Game seconds the middle of the string takes to come to the hand that grips it
    static const double GRIP_SECONDS;

    //! \brief A shot: the clip starts at the release share and the time since the last shot gives the shot interval
    static void startShot(Cycle& cycle, const Timing& timing, double clipLength);

    //! \brief Advances the cycle by one frame: clipSeconds is the clip time of this frame at the normal rate,
    //! gameSeconds the game time. Returns false when the cycle has ended and the archer goes back to idle.
    static bool stepCycle(Cycle& cycle, const Timing& timing, double clipLength, double clipSeconds, double gameSeconds);

    //! \brief True while the pulling hand holds the string (from the grip share in the draw, and in the hold)
    static bool followsHand(const Cycle& cycle, const Timing& timing, double clipLength);

    //! \brief True while the pulling hand carries the new arrow from the quiver to the string (from the take share to the
    //! grip share of the draw)
    static bool carriesArrow(const Cycle& cycle, const Timing& timing, double clipLength);

    //! \brief How far the bow is turned from its mount to its aim (limbs upright, string toward the pulling hand): from
    //! the grip it turns until halfway to the hold, stays turned through the hold and the shot and turns back over the
    //! follow through; 0 out of the cycle
    static double aimShare(const Cycle& cycle, const Timing& timing, double clipLength);

    //! \brief How far the released string still is from its rest line (1 at the release, 0 once it has snapped back)
    static double snapShare(double sinceRelease);

    //! \brief How far the middle of the string has come to the gripping hand (0 at the grip, 1 once it is there)
    static double gripShare(double sinceGrip);

    //! \brief Clients: the clip of the creature was (re)started; a shot of an archer with BowDraw starts the cycle
    static void clipStarted(Creature& creature);

    //! \brief Clients: runs the draw clip of an archer with BowDraw as the cycle. Returns true when it advanced the
    //! clip itself (the caller does not advance it then).
    static bool advanceClip(Creature& creature, double clipSeconds, double gameSeconds);

    //! \brief Clients: shapes the string and places the arrow of an archer with BowDraw for this frame
    static void update(Creature& creature, double gameSeconds);

    //! \brief Clients: removes the string and the arrow of the creature and shows the string of the bow model again
    static void destroy(Creature& creature);
};

#endif // BOWSTRINGVISUALS_H
