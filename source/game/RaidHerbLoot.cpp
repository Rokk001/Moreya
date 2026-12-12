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

#include "game/RaidHerbLoot.h"

#include <ostream>
#include <sstream>

// The definition of the in-class constant, for uses that bind it to a reference (C++11)
const uint32_t RaidHerbLoot::BUNDLES_PER_MEMBER;

//! \brief A member with fewer bundles than the limit may take one more.
bool RaidHerbLoot::mayTake(const std::string& member) const
{
    std::map<std::string, std::vector<Bundle> >::const_iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return true;
    return it->second.size() < BUNDLES_PER_MEMBER;
}

//! \brief Adds the bundle to the member when it may take one more.
bool RaidHerbLoot::take(const std::string& member, const std::string& herb, uint32_t count, int32_t x, int32_t y)
{
    if(member.empty() || herb.empty() || (count == 0) || !mayTake(member))
        return false;

    Bundle bundle;
    bundle.mHerb = herb;
    bundle.mCount = count;
    bundle.mX = x;
    bundle.mY = y;
    mHeld[member].push_back(bundle);
    return true;
}

//! \brief Moves every bundle of the member to the tile.
void RaidHerbLoot::moved(const std::string& member, int32_t x, int32_t y)
{
    std::map<std::string, std::vector<Bundle> >::iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return;
    for(Bundle& bundle : it->second)
    {
        bundle.mX = x;
        bundle.mY = y;
    }
}

//! \brief Copies the bundles of the member.
std::vector<RaidHerbLoot::Bundle> RaidHerbLoot::getBundles(const std::string& member) const
{
    std::map<std::string, std::vector<Bundle> >::const_iterator it = mHeld.find(member);
    if(it == mHeld.end())
        return std::vector<Bundle>();
    return it->second;
}

//! \brief Lists the names of the map keys (they are in name order).
std::vector<std::string> RaidHerbLoot::getHolders() const
{
    std::vector<std::string> holders;
    for(const std::pair<const std::string, std::vector<Bundle> >& held : mHeld)
        holders.push_back(held.first);
    return holders;
}

//! \brief Takes the bundles away from the member and returns them.
std::vector<RaidHerbLoot::Bundle> RaidHerbLoot::release(const std::string& member)
{
    std::vector<Bundle> bundles = getBundles(member);
    mHeld.erase(member);
    return bundles;
}

//! \brief Adds the units of the member's bundles to the units carried off and forgets the bundles.
uint32_t RaidHerbLoot::carryOff(const std::string& member)
{
    uint32_t units = 0;
    for(const Bundle& bundle : release(member))
        units += bundle.mCount;
    mUnitsCarriedOff += units;
    return units;
}

//! \brief Forgets everything.
void RaidHerbLoot::clear()
{
    mHeld.clear();
    mUnitsCarriedOff = 0;
}

//! \brief One line per held bundle, then the units carried off.
void RaidHerbLoot::exportToStream(std::ostream& os) const
{
    for(const std::pair<const std::string, std::vector<Bundle> >& held : mHeld)
    {
        for(const Bundle& bundle : held.second)
            os << "HerbBundle\t" << held.first << "\t" << bundle.mHerb << "\t" << bundle.mCount << "\t" << bundle.mX
               << "\t" << bundle.mY << "\n";
    }
    if(mUnitsCarriedOff > 0)
        os << "HerbsCarriedOff\t" << mUnitsCarriedOff << "\n";
}

//! \brief Reads member, herb, units and tile; the member must be able to hold the bundle.
bool RaidHerbLoot::importBundleLine(const std::string& rest)
{
    std::istringstream line(rest);
    std::string member;
    std::string herb;
    uint32_t count = 0;
    int32_t x = 0;
    int32_t y = 0;
    std::string trailing;
    if(!(line >> member >> herb >> count >> x >> y) || (line >> trailing))
        return false;
    return take(member, herb, count, x, y);
}

//! \brief Reads the units carried off.
bool RaidHerbLoot::importCarriedOffLine(const std::string& rest)
{
    std::istringstream line(rest);
    uint32_t units = 0;
    std::string trailing;
    if(!(line >> units) || (line >> trailing))
        return false;
    mUnitsCarriedOff = units;
    return true;
}
