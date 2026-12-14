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

#ifndef RAIDECTOPLASMLOOT_H
#define RAIDECTOPLASMLOOT_H

#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <vector>

//! \brief The ectoplasm raid members took from the floor of the attacked dungeon (wing 3 plan E3, J3), as they steal
//! herb bundles (RaidHerbLoot): a member holds the ectoplasm with the seat of the keeper it belonged to and carries it
//! along; when the member falls, the ectoplasm is dropped where the member was last seen, so that the keeper's workers
//! can bring it back; when the member escapes through the gate, the ectoplasm is carried off and lost for the keeper.
//! A member holds at most ECTOPLASM_PER_MEMBER pieces, as a worker carries one. The engine side (RaidManager) finds the
//! ectoplasm, removes and creates its item bags, counts the thefts for the level script and applies the results. This
//! file only depends on the standard library so that the Boost test 00-RaidEctoplasmLoot can check it on its own.
class RaidEctoplasmLoot
{
public:
    //! \brief The pieces of ectoplasm a raid member holds at most at once, as a worker carries one.
    static const uint32_t ECTOPLASM_PER_MEMBER = 1;

    //! \brief One piece of ectoplasm a raid member holds: the seat of the keeper it was taken from and the tile the
    //! member was last seen on.
    struct Piece
    {
        //! \brief Creates a piece of no seat on the tile 0, 0.
        Piece() :
            mSeatId(-1),
            mX(0),
            mY(0)
        {}

        int32_t mSeatId;
        int32_t mX;
        int32_t mY;
    };

    //! \brief True if the member may take one more piece (it holds fewer than ECTOPLASM_PER_MEMBER).
    bool mayTake(const std::string& member) const;

    //! \brief The member takes a piece of ectoplasm of the keeper seat on the tile. Refused (false) for an empty member
    //! name, a negative seat or a member that cannot take one more.
    bool take(const std::string& member, int32_t seatId, int32_t x, int32_t y);

    //! \brief The member that holds ectoplasm was seen on the tile: a fall drops it there.
    void moved(const std::string& member, int32_t x, int32_t y);

    //! \brief The pieces the member holds, empty if none.
    std::vector<Piece> getPieces(const std::string& member) const;

    //! \brief The members that hold at least one piece, in name order.
    std::vector<std::string> getHolders() const;

    //! \brief The member fell: it lets go of its pieces, which are returned to be dropped on their tile.
    std::vector<Piece> release(const std::string& member);

    //! \brief The member escaped through the gate: its pieces are carried off and returned, so that the engine can
    //! count them for the keepers they belonged to.
    std::vector<Piece> carryOff(const std::string& member);

    //! \brief The pieces raid members carried off through the gate so far.
    inline uint32_t getCarriedOff() const
    { return mCarriedOff; }

    //! \brief Forgets every held piece and the pieces carried off (a new level).
    void clear();

    //! \brief Writes one "Ectoplasm <member> <seatId> <x> <y>" line per held piece and an "EctoplasmCarriedOff
    //! <pieces>" line when pieces were carried off (lines of the [Raid] section of a saved game).
    void exportToStream(std::ostream& os) const;

    //! \brief Reads the rest of an Ectoplasm line (after the token). False for a broken line.
    bool importPieceLine(const std::string& rest);

    //! \brief Reads the rest of an EctoplasmCarriedOff line (after the token). False for a broken line.
    bool importCarriedOffLine(const std::string& rest);

private:
    //! \brief The pieces each member holds, by member name.
    std::map<std::string, std::vector<Piece> > mHeld;
    //! \brief The pieces carried off through the gate.
    uint32_t mCarriedOff = 0;
};

#endif // RAIDECTOPLASMLOOT_H
