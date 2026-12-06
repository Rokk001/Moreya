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

#include "render/GroupsWindow.h"
#include "render/Gui.h"

#include "game/CombatGroupRules.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "network/ODClient.h"
#include "social/CreatureProfile.h"
#include "social/SocialProfileCache.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

#include <CEGUI/CEGUI.h>
#include <CEGUI/InputEvent.h>
#include <CEGUI/widgets/FrameWindow.h>
#include <CEGUI/widgets/ProgressBar.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/Scrollbar.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>
#include <string>

namespace
{
//! Language keys of the roles in the order of CombatGroupRules::Role
const char* const ROLE_KEYS[] = {"ui.groups.role.tank", "ui.groups.role.melee", "ui.groups.role.supporter",
    "ui.groups.role.ranged", "ui.groups.role.healer"};
//! Number of roles
const uint32_t ROLE_COUNT = 5;
//! Language keys of the places of a group of five in the order of CombatGroupRules::Place
const char* const PLACE_KEYS[] = {"ui.groups.place.tank", "ui.groups.place.healer", "ui.groups.place.damage"};
//! Number of places
const uint32_t PLACE_COUNT = 3;
//! Colour of the lit texts (the active mode, the leader), the same as in the Workers window
const char* const COLOUR_LIT = "FFF2C860";
//! Colour of the normal texts, the same as in the Workers window
const char* const COLOUR_NORMAL = "FFE8DCC0";
//! Colour of a text that tells what is missing
const char* const COLOUR_MISSING = "FFE0805A";
//! The scrollbars and row containers of the layout
const char* const GROUP_SCROLL = "GroupScroll";
const char* const UNASSIGNED_SCROLL = "UnassignedScroll";
const char* const GROUP_ROWS_NAME = "GroupRows";
const char* const MEMBER_ROWS_NAME = "MemberRows";
const char* const UNASSIGNED_ROWS_NAME = "UnassignedRows";

//! \brief Lets the mouse wheel of every window below the given one reach it.
void propagateMouseInput(CEGUI::Window* window)
{
    for(std::size_t i = 0; i < window->getChildCount(); ++i)
    {
        CEGUI::Window* child = window->getChildAtIdx(i);
        child->setMouseInputPropagationEnabled(true);
        propagateMouseInput(child);
    }
}

//! \brief Shows a share from 0 to 1 in a progress bar.
void setProgress(CEGUI::Window* bar, double share)
{
    const double clamped = std::max(0.0, std::min(1.0, share));
    static_cast<CEGUI::ProgressBar*>(bar)->setProgress(static_cast<float>(clamped));
}

//! \brief Writes what a row shows of a member to the shown state of the window.
void writeMember(std::ostringstream& state, const CombatGroupMemberView& member)
{
    state << '|' << member.mName << ',' << member.mRole << ',' << member.mLevel << ',' << member.mHp << ','
        << member.mMaxHp;
}

//! \brief The share as whole percent (0 to 100).
uint32_t toPercent(double share)
{
    const double clamped = std::max(0.0, std::min(1.0, share));
    return static_cast<uint32_t>(std::floor(clamped * 100.0 + 0.5));
}
}

//! \brief Finds the window and the HUD button, hides both and connects all events of the window.
GroupsWindow::GroupsWindow(CEGUI::Window* rootWindow, GameMap& gameMap) :
    mGameMap(gameMap),
    mWindow(rootWindow->getChild("GroupsWindow")),
    mButton(rootWindow->getChild("GroupsButton")),
    mSelectedGroup(0),
    mRowGroups(GROUP_ROWS, 0),
    mRowMembers(MEMBER_ROWS),
    mRowUnassigned(UNASSIGNED_ROWS),
    mUpdatingRows(false),
    mLanguageListener(0)
{
    mWindow->hide();
    mButton->hide();

    connect(mWindow, CEGUI::FrameWindow::EventCloseClicked, CEGUI::Event::Subscriber(&GroupsWindow::onCloseClicked, this));
    connect(mButton, CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GroupsWindow::onButtonClicked, this));
    connect(mWindow->getChild("ModeAutomatic"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GroupsWindow::onModeClicked, this));
    connect(mWindow->getChild("ModeManual"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GroupsWindow::onModeClicked, this));
    connect(mWindow->getChild("NewGroup"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GroupsWindow::onNewGroupClicked, this));
    connect(mWindow->getChild("RemoveGroup"), CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GroupsWindow::onRemoveGroupClicked, this));
    connect(mWindow->getChild(GROUP_SCROLL), CEGUI::Scrollbar::EventScrollPositionChanged,
        CEGUI::Event::Subscriber(&GroupsWindow::onScrolled, this));
    connect(mWindow->getChild(UNASSIGNED_SCROLL), CEGUI::Scrollbar::EventScrollPositionChanged,
        CEGUI::Event::Subscriber(&GroupsWindow::onScrolled, this));
    connect(mWindow->getChild(GROUP_ROWS_NAME), CEGUI::Window::EventMouseWheel,
        CEGUI::Event::Subscriber(&GroupsWindow::onGroupWheel, this));
    connect(mWindow->getChild(UNASSIGNED_ROWS_NAME), CEGUI::Window::EventMouseWheel,
        CEGUI::Event::Subscriber(&GroupsWindow::onUnassignedWheel, this));
    propagateMouseInput(mWindow->getChild(GROUP_ROWS_NAME));
    propagateMouseInput(mWindow->getChild(UNASSIGNED_ROWS_NAME));

    for(std::size_t i = 0; i < GROUP_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(GROUP_ROWS_NAME) + "/Row" + std::to_string(i));
        row->getChild("Button")->setUserString("Row", std::to_string(i));
        row->getChild("Add")->setUserString("Row", std::to_string(i));
        row->getChild("Add")->setTooltipText(Gui::trCegui("ui.groups.add.tooltip"));
        connect(row->getChild("Button"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onGroupRowClicked, this));
        connect(row->getChild("Add"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onAddClicked, this));
    }
    for(std::size_t i = 0; i < MEMBER_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(MEMBER_ROWS_NAME) + "/Row" + std::to_string(i));
        row->getChild("Button")->setUserString("Row", std::to_string(i));
        row->getChild("Lead")->setUserString("Row", std::to_string(i));
        row->getChild("Out")->setUserString("Row", std::to_string(i));
        connect(row->getChild("Button"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onMemberRowClicked, this));
        connect(row->getChild("Lead"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onLeadClicked, this));
        connect(row->getChild("Out"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onOutClicked, this));
    }
    for(std::size_t i = 0; i < UNASSIGNED_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(UNASSIGNED_ROWS_NAME) + "/Row" + std::to_string(i));
        row->getChild("Button")->setUserString("Row", std::to_string(i));
        connect(row->getChild("Button"), CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GroupsWindow::onUnassignedRowClicked, this));
    }
    // A new language redraws the role names and the texts built by the window at the next refresh
    const std::function<void()> languageChanged = std::bind(&GroupsWindow::onLanguageChanged, this);
    mLanguageListener = Translation::addListener(languageChanged);
}

//! \brief Disconnects every event.
GroupsWindow::~GroupsWindow()
{
    Translation::removeListener(mLanguageListener);
    for(CEGUI::Event::Connection& connection : mConnections)
        connection->disconnect();
}

//! \brief Subscribes the event and keeps its connection for the destructor.
void GroupsWindow::connect(CEGUI::Window* window, const CEGUI::String& event, const CEGUI::Event::Subscriber& subscriber)
{
    mConnections.push_back(window->subscribeEvent(event, subscriber));
}

//! \brief Makes the next refresh() draw the window again, so that the texts show in the new language.
void GroupsWindow::onLanguageChanged()
{
    mShownState.clear();
    if(mWindow != nullptr)
    {
        for(std::size_t i = 0; i < GROUP_ROWS; ++i)
        {
            mWindow->getChild(std::string(GROUP_ROWS_NAME) + "/Row" + std::to_string(i) + "/Add")->setTooltipText(
                Gui::trCegui("ui.groups.add.tooltip"));
        }
    }
}

//! \brief Names the local keeper's seat, nullptr when the client has no keeper seat.
Seat* GroupsWindow::getSeat() const
{
    Player* player = mGameMap.getLocalPlayer();
    if(player == nullptr)
        return nullptr;
    return player->getSeat();
}

//! \brief Opens the window on top of the others; a client without a keeper seat gets nothing.
void GroupsWindow::show()
{
    if(getSeat() == nullptr)
        return;
    mPicked.clear();
    mShownState.clear();
    mWindow->show();
    mWindow->moveToFront();
    refresh();
}

//! \brief Closes the window and forgets the picked creature.
void GroupsWindow::hide()
{
    mPicked.clear();
    mWindow->hide();
}

//! \brief True while the window is open.
bool GroupsWindow::isVisible() const
{
    return mWindow->isVisible();
}

//! \brief Key U and the HUD button: opens the closed window and closes the open one.
void GroupsWindow::toggle()
{
    if(isVisible())
        hide();
    else
        show();
}

//! \brief Frame update: the HUD button belongs to a keeper only, the open window follows the stored groups.
void GroupsWindow::update()
{
    const bool keeper = (getSeat() != nullptr);
    if(mButton->isVisible() != keeper)
        mButton->setVisible(keeper);
    if(!keeper)
    {
        if(isVisible())
            hide();
        return;
    }
    if(isVisible())
        refresh();
}

//! \brief Close button and Esc; handled so that Esc closes only this window.
bool GroupsWindow::onCloseClicked(const CEGUI::EventArgs&)
{
    hide();
    return true;
}

//! \brief HUD button.
bool GroupsWindow::onButtonClicked(const CEGUI::EventArgs&)
{
    toggle();
    return true;
}

//! \brief Mode switch: sends the other mode when it is not the stored one; the picked creature is dropped.
bool GroupsWindow::onModeClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    if(seat == nullptr)
        return true;
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(e);
    const bool manual = (args.window->getName() == "ModeManual");
    mPicked.clear();
    mShownState.clear();
    if(seat->getCombatGroupsView().mManual == manual)
        return true;
    ODClient::getSingleton().sendCombatGroupMode(manual);
    return true;
}

//! \brief "New group": asks the server for an empty group (manual mode only).
bool GroupsWindow::onNewGroupClicked(const CEGUI::EventArgs&)
{
    Seat* seat = getSeat();
    if(seat == nullptr || !seat->getCombatGroupsView().mManual)
        return true;
    ODClient::getSingleton().sendCombatGroupCreate();
    return true;
}

//! \brief "Remove group": asks the server to remove the selected group (manual mode only).
bool GroupsWindow::onRemoveGroupClicked(const CEGUI::EventArgs&)
{
    Seat* seat = getSeat();
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || mSelectedGroup == 0)
        return true;
    if(findGroup(seat->getCombatGroupsView(), mSelectedGroup) == nullptr)
        return true;
    ODClient::getSingleton().sendCombatGroupRemove(mSelectedGroup);
    mPicked.clear();
    return true;
}

//! \brief A group row: its group becomes the shown one.
bool GroupsWindow::onGroupRowClicked(const CEGUI::EventArgs& e)
{
    const int32_t row = getRowId(e);
    if(row < 0 || row >= static_cast<int32_t>(GROUP_ROWS) || mRowGroups[static_cast<std::size_t>(row)] == 0)
        return true;
    mSelectedGroup = mRowGroups[static_cast<std::size_t>(row)];
    mShownState.clear();
    return true;
}

//! \brief "+" of a group row: the picked creature goes into that group; the server refuses a full group.
bool GroupsWindow::onAddClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    const int32_t row = getRowId(e);
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || mPicked.empty() || row < 0 ||
       row >= static_cast<int32_t>(GROUP_ROWS) || mRowGroups[static_cast<std::size_t>(row)] == 0)
        return true;
    const uint32_t groupId = mRowGroups[static_cast<std::size_t>(row)];
    ODClient::getSingleton().sendCombatGroupMove(mPicked, groupId);
    mPicked.clear();
    mSelectedGroup = groupId;
    mShownState.clear();
    return true;
}

//! \brief A member row: picks the member (manual mode); a click on the picked member drops it.
bool GroupsWindow::onMemberRowClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    const int32_t row = getRowId(e);
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || row < 0 || row >= static_cast<int32_t>(MEMBER_ROWS))
        return true;
    const std::string& name = mRowMembers[static_cast<std::size_t>(row)];
    if(name.empty())
        return true;
    mPicked = (mPicked == name) ? std::string() : name;
    mShownState.clear();
    return true;
}

//! \brief "Lead" of a member row: the member becomes the leader of the shown group.
bool GroupsWindow::onLeadClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    const int32_t row = getRowId(e);
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || mSelectedGroup == 0 || row < 0 ||
       row >= static_cast<int32_t>(MEMBER_ROWS))
        return true;
    const std::string& name = mRowMembers[static_cast<std::size_t>(row)];
    if(name.empty())
        return true;
    ODClient::getSingleton().sendCombatGroupLeader(mSelectedGroup, name);
    return true;
}

//! \brief "Out" of a member row: the member leaves its group and becomes unassigned (group 0).
bool GroupsWindow::onOutClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    const int32_t row = getRowId(e);
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || row < 0 || row >= static_cast<int32_t>(MEMBER_ROWS))
        return true;
    const std::string name = mRowMembers[static_cast<std::size_t>(row)];
    if(name.empty())
        return true;
    ODClient::getSingleton().sendCombatGroupMove(name, 0);
    if(mPicked == name)
        mPicked.clear();
    return true;
}

//! \brief A row of the unassigned fighters: picks the fighter (manual mode); a click on the picked one drops it.
bool GroupsWindow::onUnassignedRowClicked(const CEGUI::EventArgs& e)
{
    Seat* seat = getSeat();
    const int32_t row = getRowId(e);
    if(seat == nullptr || !seat->getCombatGroupsView().mManual || row < 0 ||
       row >= static_cast<int32_t>(UNASSIGNED_ROWS))
        return true;
    const std::string& name = mRowUnassigned[static_cast<std::size_t>(row)];
    if(name.empty())
        return true;
    mPicked = (mPicked == name) ? std::string() : name;
    mShownState.clear();
    return true;
}

//! \brief A scrollbar moved by the keeper: the rows are drawn again at the next refresh.
bool GroupsWindow::onScrolled(const CEGUI::EventArgs&)
{
    if(!mUpdatingRows)
        mShownState.clear();
    return true;
}

//! \brief The wheel over the group rows.
bool GroupsWindow::onGroupWheel(const CEGUI::EventArgs& e)
{
    return scrollByWheel(GROUP_SCROLL, e);
}

//! \brief The wheel over the unassigned rows.
bool GroupsWindow::onUnassignedWheel(const CEGUI::EventArgs& e)
{
    return scrollByWheel(UNASSIGNED_SCROLL, e);
}

//! \brief Moves a visible scrollbar by the wheel change; an invisible one leaves the wheel to the camera.
bool GroupsWindow::scrollByWheel(const char* scrollName, const CEGUI::EventArgs& e)
{
    const CEGUI::MouseEventArgs& args = static_cast<const CEGUI::MouseEventArgs&>(e);
    CEGUI::Scrollbar* bar = static_cast<CEGUI::Scrollbar*>(mWindow->getChild(scrollName));
    if(!bar->isVisible())
        return false;
    bar->setScrollPosition(bar->getScrollPosition() - args.wheelChange);
    return true;
}

//! \brief The row index of the row button of an event (user string "Row" set at construction), -1 if none.
int32_t GroupsWindow::getRowId(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(e);
    if(args.window == nullptr || !args.window->isUserStringDefined("Row"))
        return -1;
    std::istringstream parser(args.window->getUserString("Row").c_str());
    int32_t row = -1;
    if(!(parser >> row))
        return -1;
    return row;
}

//! \brief Sets the range of a row scrollbar (one step per row) and returns the first shown row.
std::size_t GroupsWindow::setupRowScroll(const char* scrollName, std::size_t count, std::size_t rows)
{
    CEGUI::Scrollbar* bar = static_cast<CEGUI::Scrollbar*>(mWindow->getChild(scrollName));
    mUpdatingRows = true;
    bar->setDocumentSize(static_cast<float>(count));
    bar->setPageSize(static_cast<float>(rows));
    bar->setStepSize(1.0f);
    bar->setVisible(count > rows);
    const float maximum = count > rows ? static_cast<float>(count - rows) : 0.0f;
    const float position = std::floor(std::max(0.0f, std::min(bar->getScrollPosition(), maximum)) + 0.5f);
    if(position != bar->getScrollPosition())
        bar->setScrollPosition(position);
    mUpdatingRows = false;
    return static_cast<std::size_t>(position);
}

//! \brief The summed health points of the members in their summed maximum.
double GroupsWindow::getGroupHealth(const CombatGroupView& group)
{
    double hp = 0.0;
    double maxHp = 0.0;
    for(const CombatGroupMemberView& member : group.mMembers)
    {
        hp += std::max(0.0, member.mHp);
        maxHp += std::max(0.0, member.mMaxHp);
    }
    if(maxHp <= 0.0)
        return 0.0;
    return std::min(1.0, hp / maxHp);
}

//! \brief The health points of the member in its maximum.
double GroupsWindow::getMemberHealth(const CombatGroupMemberView& member)
{
    if(member.mMaxHp <= 0.0)
        return 0.0;
    return std::max(0.0, std::min(1.0, member.mHp / member.mMaxHp));
}

//! \brief A group is complete with the members of a full group.
bool GroupsWindow::isComplete(const CombatGroupView& group)
{
    return group.mMembers.size() >= CombatGroupRules::GROUP_SIZE;
}

//! \brief The missing places counted per place, in the order tank, healer, damage dealer.
std::string GroupsWindow::getMissingText(const CombatGroupView& group)
{
    std::string text;
    for(uint32_t place = 0; place < PLACE_COUNT; ++place)
    {
        const std::size_t count = static_cast<std::size_t>(std::count(group.mMissingPlaces.begin(),
            group.mMissingPlaces.end(), place));
        if(count == 0)
            continue;
        if(!text.empty())
            text += ", ";
        if(count > 1)
        {
            std::map<std::string, std::string> countValues;
            countValues["count"] = std::to_string(count);
            countValues["role"] = getPlaceName(place);
            text += Translation::tr("ui.groups.missing.count", countValues);
        }
        else
        {
            text += getPlaceName(place);
        }
    }
    return text;
}

//! \brief Name of a role.
std::string GroupsWindow::getRoleName(uint32_t role)
{
    return role < ROLE_COUNT ? Translation::tr(ROLE_KEYS[role]) : std::string();
}

//! \brief Name of a place.
std::string GroupsWindow::getPlaceName(uint32_t place)
{
    return place < PLACE_COUNT ? Translation::tr(PLACE_KEYS[place]) : std::string();
}

//! \brief The group of the id in the view.
const CombatGroupView* GroupsWindow::findGroup(const CombatGroupsView& view, uint32_t groupId)
{
    for(const CombatGroupView& group : view.mGroups)
    {
        if(group.mId == groupId)
            return &group;
    }
    return nullptr;
}

//! \brief The full name of the profile of the fighter (fighters are no workers).
std::string GroupsWindow::getDisplayName(const CombatGroupMemberView& member)
{
    if(member.mClassName.empty())
        return member.mName;
    return social::SocialProfileCache::getSingleton().getProfile(member.mName, member.mClassName, false).getFullName();
}

//! \brief Everything the window shows: the stored view, the selection, the picked creature and the scroll positions.
std::string GroupsWindow::getShownState(const CombatGroupsView& view) const
{
    std::ostringstream state;
    state << view.mManual << '|' << mSelectedGroup << '|' << mPicked << '|'
        << static_cast<CEGUI::Scrollbar*>(mWindow->getChild(GROUP_SCROLL))->getScrollPosition() << '|'
        << static_cast<CEGUI::Scrollbar*>(mWindow->getChild(UNASSIGNED_SCROLL))->getScrollPosition();
    for(const CombatGroupView& group : view.mGroups)
    {
        state << "|G" << group.mId << ',' << group.mLeader << ',' << group.mGathered;
        for(uint32_t place : group.mMissingPlaces)
            state << ",m" << place;
        for(const CombatGroupMemberView& member : group.mMembers)
            writeMember(state, member);
    }
    state << "|U";
    for(const CombatGroupMemberView& member : view.mUnassigned)
        writeMember(state, member);
    return state.str();
}

//! \brief Draws the window again when the stored groups, the selection or a scroll position changed.
void GroupsWindow::refresh()
{
    Seat* seat = getSeat();
    if(seat == nullptr)
        return;
    const CombatGroupsView& view = seat->getCombatGroupsView();
    // Automatic mode allows no editing, so nothing stays picked
    if(!view.mManual)
        mPicked.clear();
    // The shown group follows the stored groups: a removed group gives way to the first group
    if(findGroup(view, mSelectedGroup) == nullptr)
        mSelectedGroup = view.mGroups.empty() ? 0 : view.mGroups.front().mId;
    const std::string state = getShownState(view);
    if(state == mShownState)
        return;
    mShownState = state;
    draw(view);
}

//! \brief Fills the mode switch, the summary, the group rows, the members of the shown group and the unassigned rows.
void GroupsWindow::draw(const CombatGroupsView& view)
{
    // Mode switch: the active mode is lit, like the mode selector of the Workers window
    for(int32_t mode = 0; mode < 2; ++mode)
    {
        const bool active = ((mode == 1) == view.mManual);
        CEGUI::Window* button = mWindow->getChild(mode == 0 ? "ModeAutomatic" : "ModeManual");
        button->getChild("Hand")->setProperty("Image", active ? "OpenDungeonsIcons/WorkerHandActive" :
            "OpenDungeonsIcons/WorkerHandInactive");
        button->getChild("Label")->setProperty("TextColours", active ? COLOUR_LIT : COLOUR_NORMAL);
    }
    mWindow->getChild("NewGroup")->setEnabled(view.mManual);

    std::map<std::string, std::string> summaryValues;
    summaryValues["groups"] = std::to_string(view.mGroups.size());
    summaryValues["unassigned"] = std::to_string(view.mUnassigned.size());
    mWindow->getChild("Summary")->setText(Gui::toCeguiText(Translation::tr("ui.groups.summary", summaryValues)));
    mWindow->getChild("Hint")->setText(Gui::trCegui(view.mManual ? "ui.groups.hint.manual" :
        "ui.groups.hint.automatic"));

    drawGroupRows(view);
    drawMembers(view);
    drawUnassigned(view);
}

//! \brief Fills the group rows: number, size, complete or not, missing roles, health and the "+" of manual mode.
void GroupsWindow::drawGroupRows(const CombatGroupsView& view)
{
    const std::size_t first = setupRowScroll(GROUP_SCROLL, view.mGroups.size(), GROUP_ROWS);
    for(std::size_t i = 0; i < GROUP_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(GROUP_ROWS_NAME) + "/Row" + std::to_string(i));
        const std::size_t index = first + i;
        const CombatGroupView* group = index < view.mGroups.size() ? &view.mGroups[index] : nullptr;
        mRowGroups[i] = (group != nullptr) ? group->mId : 0;
        row->setVisible(group != nullptr);
        if(group == nullptr)
            continue;

        row->getChild("Highlight")->setVisible(group->mId == mSelectedGroup);
        std::map<std::string, std::string> nameValues;
        nameValues["number"] = std::to_string(group->mId);
        row->getChild("Name")->setText(Gui::toCeguiText(Translation::tr("ui.groups.group", nameValues)));
        row->getChild("Size")->setText(std::to_string(group->mMembers.size()) + " / " +
            std::to_string(CombatGroupRules::GROUP_SIZE));
        const bool complete = isComplete(*group);
        row->getChild("State")->setText(Gui::trCegui(complete ? "ui.groups.complete" : "ui.groups.incomplete"));
        row->getChild("State")->setProperty("TextColours", complete ? COLOUR_NORMAL : COLOUR_MISSING);
        const std::string missing = getMissingText(*group);
        std::map<std::string, std::string> missingValues;
        missingValues["roles"] = missing;
        row->getChild("Missing")->setText(missing.empty() ? CEGUI::String() :
            Gui::toCeguiText(Translation::tr("ui.groups.missing", missingValues)));
        setProgress(row->getChild("Health"), getGroupHealth(*group));
        // "+" takes the picked creature into this group when it has a free place and the creature is not in it
        bool pickedInGroup = false;
        for(const CombatGroupMemberView& member : group->mMembers)
        {
            if(member.mName == mPicked)
                pickedInGroup = true;
        }
        row->getChild("Add")->setEnabled(view.mManual && !mPicked.empty() && !pickedInGroup && !complete);
    }
}

//! \brief Fills the header of the shown group (number, leader, health, "Remove group") and its member rows.
void GroupsWindow::drawMembers(const CombatGroupsView& view)
{
    const CombatGroupView* group = findGroup(view, mSelectedGroup);
    CEGUI::Window* title = mWindow->getChild("MembersTitle");
    CEGUI::Window* leader = mWindow->getChild("LeaderText");
    if(group == nullptr)
    {
        title->setText(Gui::trCegui("ui.groups.nogroup"));
        leader->setText("");
        mWindow->getChild("GroupHealthText")->setText("");
        setProgress(mWindow->getChild("GroupHealth"), 0.0);
    }
    else
    {
        std::map<std::string, std::string> nameValues;
        nameValues["number"] = std::to_string(group->mId);
        title->setText(Gui::toCeguiText(Translation::tr("ui.groups.group", nameValues)));
        std::string leaderName;
        for(const CombatGroupMemberView& member : group->mMembers)
        {
            if(member.mName == group->mLeader)
                leaderName = getDisplayName(member);
        }
        std::map<std::string, std::string> leaderValues;
        leaderValues["name"] = leaderName;
        leader->setText(leaderName.empty() ? Gui::trCegui("ui.groups.noleader") :
            Gui::toCeguiText(Translation::tr("ui.groups.leader", leaderValues)));
        const double health = getGroupHealth(*group);
        std::map<std::string, std::string> healthValues;
        healthValues["percent"] = std::to_string(toPercent(health));
        mWindow->getChild("GroupHealthText")->setText(Gui::toCeguiText(Translation::tr("ui.groups.health", healthValues)));
        setProgress(mWindow->getChild("GroupHealth"), health);
    }
    mWindow->getChild("RemoveGroup")->setEnabled(view.mManual && group != nullptr);

    for(std::size_t i = 0; i < MEMBER_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(MEMBER_ROWS_NAME) + "/Row" + std::to_string(i));
        const CombatGroupMemberView* member = (group != nullptr && i < group->mMembers.size()) ? &group->mMembers[i] :
            nullptr;
        mRowMembers[i] = (member != nullptr) ? member->mName : std::string();
        row->setVisible(member != nullptr);
        if(member == nullptr)
            continue;

        drawMemberParts(row, *member);
        const bool isLeader = (member->mName == group->mLeader);
        row->getChild("Highlight")->setVisible(member->mName == mPicked);
        row->getChild("LeaderMark")->setVisible(isLeader);
        row->getChild("Name")->setProperty("TextColours", isLeader ? COLOUR_LIT : COLOUR_NORMAL);
        row->getChild("Lead")->setEnabled(view.mManual && !isLeader);
        row->getChild("Out")->setEnabled(view.mManual);
    }
}

//! \brief Fills the rows of the fighters in no group from the scroll position on.
void GroupsWindow::drawUnassigned(const CombatGroupsView& view)
{
    std::map<std::string, std::string> countValues;
    countValues["count"] = std::to_string(view.mUnassigned.size());
    mWindow->getChild("UnassignedTitle")->setText(Gui::toCeguiText(Translation::tr("ui.groups.unassigned", countValues)));
    const std::size_t first = setupRowScroll(UNASSIGNED_SCROLL, view.mUnassigned.size(), UNASSIGNED_ROWS);
    for(std::size_t i = 0; i < UNASSIGNED_ROWS; ++i)
    {
        CEGUI::Window* row = mWindow->getChild(std::string(UNASSIGNED_ROWS_NAME) + "/Row" + std::to_string(i));
        const std::size_t index = first + i;
        const CombatGroupMemberView* member = index < view.mUnassigned.size() ? &view.mUnassigned[index] : nullptr;
        mRowUnassigned[i] = (member != nullptr) ? member->mName : std::string();
        row->setVisible(member != nullptr);
        if(member == nullptr)
            continue;

        drawMemberParts(row, *member);
        row->getChild("Highlight")->setVisible(member->mName == mPicked);
    }
}

//! \brief Name, role, level, health bar and health points of a member or unassigned row.
void GroupsWindow::drawMemberParts(CEGUI::Window* row, const CombatGroupMemberView& member)
{
    row->getChild("Name")->setText(Gui::toCeguiText(getDisplayName(member)));
    row->getChild("Role")->setText(Gui::toCeguiText(getRoleName(member.mRole)));
    std::map<std::string, std::string> levelValues;
    levelValues["level"] = std::to_string(member.mLevel);
    row->getChild("Level")->setText(Gui::toCeguiText(Translation::tr("ui.groups.level", levelValues)));
    setProgress(row->getChild("Health"), getMemberHealth(member));
    row->getChild("HealthText")->setText(std::to_string(static_cast<int64_t>(std::ceil(std::max(0.0, member.mHp)))) +
        " / " + std::to_string(static_cast<int64_t>(std::ceil(std::max(0.0, member.mMaxHp)))));
}
