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

#ifndef COMBATGROUPVIEW_H
#define COMBATGROUPVIEW_H

#include <cstdint>
#include <string>
#include <vector>

//! \brief One creature as the keeper's client sees it in the groups of its seat (combat system W2): name, class, role
//! (the value of CombatGroupRules::Role), level and health.
struct CombatGroupMemberView
{
    //! \brief Creates a melee member of level 0 without health.
    CombatGroupMemberView() :
        mRole(1),
        mLevel(0),
        mHp(0.0),
        mMaxHp(0.0)
    {}

    std::string mName;
    std::string mClassName;
    //! \brief The role, the value of CombatGroupRules::Role.
    uint32_t mRole;
    uint32_t mLevel;
    double mHp;
    double mMaxHp;
};

//! \brief One group of the keeper's seat as its client sees it: id, leader, members, the places it misses against
//! 1-1-3 (values of CombatGroupRules::Place) and whether it has gathered (after an alarm or around a possessed member).
struct CombatGroupView
{
    //! \brief Creates group 0 without members that has not gathered.
    CombatGroupView() :
        mId(0),
        mGathered(false)
    {}

    uint32_t mId;
    //! \brief Name of the leader, empty while the group has none on the map.
    std::string mLeader;
    std::vector<CombatGroupMemberView> mMembers;
    //! \brief The missing places, values of CombatGroupRules::Place.
    std::vector<uint32_t> mMissingPlaces;
    bool mGathered;
};

//! \brief The groups of one keeper's seat as its client gets them with the regular seat update (server stores, client
//! shows, like the worker settings): the mode of the seat, its groups and the fighters in no group (manual mode).
struct CombatGroupsView
{
    //! \brief Creates the view of a seat in automatic mode without groups.
    CombatGroupsView() :
        mManual(false)
    {}

    //! \brief True in manual mode, false in automatic mode.
    bool mManual;
    std::vector<CombatGroupView> mGroups;
    //! \brief The fighters of the seat that are in no group (only in manual mode).
    std::vector<CombatGroupMemberView> mUnassigned;
};

#endif // COMBATGROUPVIEW_H
