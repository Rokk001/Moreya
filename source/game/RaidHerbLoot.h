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

#ifndef RAIDHERBLOOT_H
#define RAIDHERBLOOT_H

#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <vector>

//! \brief The herb bundles raid members took from the floor of the attacked dungeon, as they take gold from its
//! treasuries: a member holds the herb of the bundle and its units and carries it along; when the member falls, the
//! bundle is dropped where it was last seen; when the member escapes through the gate, the herbs are carried off and
//! lost for the keeper. A member holds at most BUNDLES_PER_MEMBER bundles, as a worker carries one. The engine side
//! (RaidManager) finds the bundles, removes and creates the bundle entities and applies the results. This file only
//! depends on the standard library so that the Boost test 00-RaidHerbLoot can check it on its own.
class RaidHerbLoot
{
public:
    //! \brief The bundles a raid member holds at most at once, as a worker carries one.
    static const uint32_t BUNDLES_PER_MEMBER = 1;

    //! \brief One bundle a raid member holds: the herb id, its recipe units and the tile the member was last seen on.
    struct Bundle
    {
        //! \brief Creates an empty bundle on the tile 0, 0.
        Bundle() :
            mCount(0),
            mX(0),
            mY(0)
        {}

        std::string mHerb;
        uint32_t mCount;
        int32_t mX;
        int32_t mY;
    };

    //! \brief True if the member may take one more bundle (it holds fewer than BUNDLES_PER_MEMBER).
    bool mayTake(const std::string& member) const;

    //! \brief The member takes a bundle of the herb with that many units on the tile. Refused (false) for an empty
    //! member name or herb, no units, or a member that cannot take one more.
    bool take(const std::string& member, const std::string& herb, uint32_t count, int32_t x, int32_t y);

    //! \brief The member that holds bundles was seen on the tile: a fall drops them there.
    void moved(const std::string& member, int32_t x, int32_t y);

    //! \brief The bundles the member holds, empty if none.
    std::vector<Bundle> getBundles(const std::string& member) const;

    //! \brief The members that hold at least one bundle, in name order.
    std::vector<std::string> getHolders() const;

    //! \brief The member fell: it lets go of its bundles, which are returned to be dropped on their tile.
    std::vector<Bundle> release(const std::string& member);

    //! \brief The member escaped through the gate: its bundles are carried off. Returns the herb units it carried off.
    uint32_t carryOff(const std::string& member);

    //! \brief The herb units raid members carried off through the gate so far.
    inline uint32_t getUnitsCarriedOff() const
    { return mUnitsCarriedOff; }

    //! \brief Forgets every held bundle and the units carried off (a new level).
    void clear();

    //! \brief Writes one "HerbBundle <member> <herb> <count> <x> <y>" line per held bundle and a "HerbsCarriedOff
    //! <units>" line when units were carried off (lines of the [Raid] section of a saved game).
    void exportToStream(std::ostream& os) const;

    //! \brief Reads the rest of a HerbBundle line (after the token). False for a broken line.
    bool importBundleLine(const std::string& rest);

    //! \brief Reads the rest of a HerbsCarriedOff line (after the token). False for a broken line.
    bool importCarriedOffLine(const std::string& rest);

private:
    //! \brief The bundles each member holds, by member name.
    std::map<std::string, std::vector<Bundle> > mHeld;
    //! \brief The herb units carried off through the gate.
    uint32_t mUnitsCarriedOff = 0;
};

#endif // RAIDHERBLOOT_H
