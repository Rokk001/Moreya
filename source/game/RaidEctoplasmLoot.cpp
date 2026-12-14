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

#include "game/RaidEctoplasmLoot.h"

#include <ostream>
#include <sstream>

// The definition of the in-class constant, for uses that bind it to a reference (C++11)
const uint32_t RaidEctoplasmLoot::ECTOPLASM_PER_MEMBER;

//! \brief A member with fewer pieces than the limit may take one more.
bool RaidEctoplasmLoot::mayTake(const std::string& member) const
{
    std::map<std::string, std::vector<Piece> >::const_iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return true;
    return it->second.size() < ECTOPLASM_PER_MEMBER;
}

//! \brief Adds the piece to the member when it may take one more.
bool RaidEctoplasmLoot::take(const std::string& member, int32_t seatId, int32_t x, int32_t y)
{
    if(member.empty() || (seatId < 0) || !mayTake(member))
        return false;

    Piece piece;
    piece.mSeatId = seatId;
    piece.mX = x;
    piece.mY = y;
    mHeld[member].push_back(piece);
    return true;
}

//! \brief Moves every piece of the member to the tile.
void RaidEctoplasmLoot::moved(const std::string& member, int32_t x, int32_t y)
{
    std::map<std::string, std::vector<Piece> >::iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return;
    for(Piece& piece : it->second)
    {
        piece.mX = x;
        piece.mY = y;
    }
}

//! \brief Copies the pieces of the member.
std::vector<RaidEctoplasmLoot::Piece> RaidEctoplasmLoot::getPieces(const std::string& member) const
{
    std::map<std::string, std::vector<Piece> >::const_iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return std::vector<Piece>();
    return it->second;
}

//! \brief Lists the names of the map keys (they are in name order).
std::vector<std::string> RaidEctoplasmLoot::getHolders() const
{
    std::vector<std::string> holders;
    for(const std::pair<const std::string, std::vector<Piece> >& held : mHeld)
        holders.push_back(held.first);
    return holders;
}

//! \brief Takes the pieces away from the member and returns them.
std::vector<RaidEctoplasmLoot::Piece> RaidEctoplasmLoot::release(const std::string& member)
{
    std::vector<Piece> pieces = getPieces(member);
    mHeld.erase(member);
    return pieces;
}

//! \brief Adds the member's pieces to the pieces carried off and forgets them.
std::vector<RaidEctoplasmLoot::Piece> RaidEctoplasmLoot::carryOff(const std::string& member)
{
    std::vector<Piece> pieces = release(member);
    mCarriedOff += static_cast<uint32_t>(pieces.size());
    return pieces;
}

//! \brief Forgets everything.
void RaidEctoplasmLoot::clear()
{
    mHeld.clear();
    mCarriedOff = 0;
}

//! \brief One line per held piece, then the pieces carried off.
void RaidEctoplasmLoot::exportToStream(std::ostream& os) const
{
    for(const std::pair<const std::string, std::vector<Piece> >& held : mHeld)
    {
        for(const Piece& piece : held.second)
            os << "Ectoplasm\t" << held.first << "\t" << piece.mSeatId << "\t" << piece.mX << "\t" << piece.mY << "\n";
    }
    if(mCarriedOff > 0)
        os << "EctoplasmCarriedOff\t" << mCarriedOff << "\n";
}

//! \brief Reads member, seat and tile; the member must be able to hold the piece.
bool RaidEctoplasmLoot::importPieceLine(const std::string& rest)
{
    std::istringstream line(rest);
    std::string member;
    int32_t seatId = -1;
    int32_t x = 0;
    int32_t y = 0;
    std::string trailing;
    if(!(line >> member >> seatId >> x >> y) || (line >> trailing))
        return false;
    return take(member, seatId, x, y);
}

//! \brief Reads the pieces carried off.
bool RaidEctoplasmLoot::importCarriedOffLine(const std::string& rest)
{
    std::istringstream line(rest);
    uint32_t pieces = 0;
    std::string trailing;
    if(!(line >> pieces) || (line >> trailing))
        return false;
    mCarriedOff = pieces;
    return true;
}
