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

#ifndef GROUPSWINDOW_H
#define GROUPSWINDOW_H

#include "game/CombatGroupView.h"

#include <CEGUI/Event.h>
#include <CEGUI/EventArgs.h>
#include <CEGUI/String.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class GameMap;
class Seat;

namespace CEGUI
{
class Window;
}

//! \brief The group window of a keeper (combat system W1-W5): the groups of his dungeon with their members (name,
//! role, level, health), leader, size, whether they are complete, the missing roles and the health of the group; the
//! fighters in no group; the switch automatic / manual for the whole dungeon; and in manual mode the editing of the
//! groups (move a member, assign an unassigned fighter, create and remove a group, name the leader). The window comes
//! from gui/WindowGroups.layout, the HUD button from gui/ModeGame.layout. Like the Workers window it only shows what
//! the server stored (the CombatGroupsView of the seat update): every change is sent as an askCombatGroupEdit command
//! and the server checks it.
class GroupsWindow
{
public:
    //! \brief Number of group rows in the layout.
    static const std::size_t GROUP_ROWS = 6;
    //! \brief Number of member rows in the layout (the size of a full group).
    static const std::size_t MEMBER_ROWS = 5;
    //! \brief Number of rows of unassigned fighters in the layout.
    static const std::size_t UNASSIGNED_ROWS = 3;

    //! \brief Finds the window and the HUD button in the root window and connects their events.
    GroupsWindow(CEGUI::Window* rootWindow, GameMap& gameMap);
    //! \brief Disconnects the events.
    ~GroupsWindow();

    //! \brief Opens the window on top of the others; does nothing without a keeper seat.
    void show();
    //! \brief Closes the window and forgets the picked creature.
    void hide();
    //! \brief True while the window is open.
    bool isVisible() const;
    //! \brief Opens the closed window, closes the open one (key U and HUD button).
    void toggle();
    //! \brief Called every frame by the game mode: shows the HUD button for a keeper only and redraws the open window
    //! when what it shows has changed.
    void update();

    //! \brief The close button and Esc.
    bool onCloseClicked(const CEGUI::EventArgs& e);
    //! \brief The HUD button.
    bool onButtonClicked(const CEGUI::EventArgs& e);
    //! \brief Mode switch: Automatic or Manual, for the whole dungeon.
    bool onModeClicked(const CEGUI::EventArgs& e);
    //! \brief "New group" (manual mode).
    bool onNewGroupClicked(const CEGUI::EventArgs& e);
    //! \brief "Remove group" of the selected group (manual mode); its members become unassigned.
    bool onRemoveGroupClicked(const CEGUI::EventArgs& e);
    //! \brief A group row: selects the group whose members are shown.
    bool onGroupRowClicked(const CEGUI::EventArgs& e);
    //! \brief "+" of a group row: puts the picked creature into that group (manual mode).
    bool onAddClicked(const CEGUI::EventArgs& e);
    //! \brief A member row: picks the member for a move to another group (manual mode); a second click drops it.
    bool onMemberRowClicked(const CEGUI::EventArgs& e);
    //! \brief "Lead" of a member row: names the member the leader of its group (manual mode).
    bool onLeadClicked(const CEGUI::EventArgs& e);
    //! \brief "Out" of a member row: takes the member out of its group (manual mode).
    bool onOutClicked(const CEGUI::EventArgs& e);
    //! \brief A row of the unassigned fighters: picks the fighter for a group (manual mode); a second click drops it.
    bool onUnassignedRowClicked(const CEGUI::EventArgs& e);
    //! \brief A scrollbar moved: the rows are filled again.
    bool onScrolled(const CEGUI::EventArgs& e);
    //! \brief The mouse wheel over the group rows moves their scrollbar.
    bool onGroupWheel(const CEGUI::EventArgs& e);
    //! \brief The mouse wheel over the unassigned rows moves their scrollbar.
    bool onUnassignedWheel(const CEGUI::EventArgs& e);

    //! \brief The health of a group as the share of the summed health points of its members in their summed maximum
    //! (0 to 1); 0 for a group without members or without maximum health.
    static double getGroupHealth(const CombatGroupView& group);
    //! \brief The health of one member as the share of its health points in its maximum (0 to 1).
    static double getMemberHealth(const CombatGroupMemberView& member);
    //! \brief True when the group has the members of a full group (CombatGroupRules::GROUP_SIZE); the missing roles
    //! are shown apart (a full group may still miss its healer, K-D23).
    static bool isComplete(const CombatGroupView& group);
    //! \brief The missing roles of a group in the chosen language, separated by commas, a role missing more than once
    //! with its number (text ui.groups.missing.count, "2 x Damage dealer"); empty when no role is missing.
    static std::string getMissingText(const CombatGroupView& group);
    //! \brief Name of a role (the value of CombatGroupRules::Role) in the chosen language (UTF-8).
    static std::string getRoleName(uint32_t role);
    //! \brief Name of a place of a group of five (the value of CombatGroupRules::Place) in the chosen language (UTF-8).
    static std::string getPlaceName(uint32_t place);

private:
    //! \brief The seat of the local keeper, or nullptr without a keeper seat.
    Seat* getSeat() const;
    //! \brief The group with the given id in the view, or nullptr.
    static const CombatGroupView* findGroup(const CombatGroupsView& view, uint32_t groupId);
    //! \brief The name the keeper sees for a fighter: the full name of its profile.
    static std::string getDisplayName(const CombatGroupMemberView& member);
    //! \brief Everything the window shows as one text, to see when a redraw is needed.
    std::string getShownState(const CombatGroupsView& view) const;
    //! \brief Redraws everything from the stored groups of the seat when it changed.
    void refresh();
    //! \brief Fills the window from the view.
    void draw(const CombatGroupsView& view);
    //! \brief Fills the group rows from the scroll position on.
    void drawGroupRows(const CombatGroupsView& view);
    //! \brief Fills the header and the member rows of the selected group.
    void drawMembers(const CombatGroupsView& view);
    //! \brief Fills the rows of the unassigned fighters from the scroll position on.
    void drawUnassigned(const CombatGroupsView& view);
    //! \brief Fills the name, role, level and health parts of a row.
    static void drawMemberParts(CEGUI::Window* row, const CombatGroupMemberView& member);
    //! \brief Reads the row index the layout gave a row button (user string "Row"), -1 if there is none.
    static int32_t getRowId(const CEGUI::EventArgs& e);
    //! \brief Sets the range of a row scrollbar (one step per row) and returns the first shown row.
    std::size_t setupRowScroll(const char* scrollName, std::size_t count, std::size_t rows);
    //! \brief Moves the named scrollbar by the wheel of the event.
    bool scrollByWheel(const char* scrollName, const CEGUI::EventArgs& e);
    //! \brief Connects an event of a window of the group window.
    void connect(CEGUI::Window* window, const CEGUI::String& event, const CEGUI::Event::Subscriber& subscriber);
    //! \brief Called when the language changed: the window is drawn again at the next refresh.
    void onLanguageChanged();

    GameMap& mGameMap;
    CEGUI::Window* mWindow;
    CEGUI::Window* mButton;
    std::vector<CEGUI::Event::Connection> mConnections;
    //! The group whose members are shown, 0 if none
    uint32_t mSelectedGroup;
    //! The creature picked for a move (manual mode), empty if none
    std::string mPicked;
    //! The groups shown per group row (0 for an empty row), as drawn last
    std::vector<uint32_t> mRowGroups;
    //! The members shown per member row (empty for an empty row), as drawn last
    std::vector<std::string> mRowMembers;
    //! The fighters shown per unassigned row (empty for an empty row), as drawn last
    std::vector<std::string> mRowUnassigned;
    //! What was drawn last, empty if the window has to be drawn
    std::string mShownState;
    //! True while the scrollbars are set by the window itself, so that their events do not draw again
    bool mUpdatingRows;
    //! Id of the listener that calls onLanguageChanged when the language changes (Translation::addListener)
    unsigned int mLanguageListener;
};

#endif // GROUPSWINDOW_H
