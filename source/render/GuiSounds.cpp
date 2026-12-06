/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "render/GuiSounds.h"

#include "sound/SoundEffectsManager.h"
#include "sound/SoundEvents.h"

#include <CEGUI/CEGUI.h>
#include <CEGUI/GlobalEventSet.h>
#include <CEGUI/widgets/Combobox.h>
#include <CEGUI/widgets/Listbox.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/Slider.h>
#include <CEGUI/widgets/TabControl.h>
#include <CEGUI/widgets/ToggleButton.h>

#include <chrono>
#include <map>

namespace
{
//! \brief Shortest time in seconds between two sounds of the same kind (the pointer that runs over many buttons, a
//! slider that is dragged)
const double MIN_REPEAT_SECONDS = 0.08;
//! \brief The window type of the selection buttons of the build tabs
const std::string GAME_TAB_BUTTON_TYPE = "OD/GameTabButton";

//! \brief The game windows that sound when they open and close (the names of their layouts).
const char* const SOUNDING_WINDOWS[] = {"ObjectivesWindow", "SkillTreeWindow", "SocialWindow", "WorkersWindow",
    "GroupsWindow",
    "RoomManagerWindow", "MapWindow", "StatsWindow", "GameHelpWindow", "GameOptionsWindow", "ConsoleWindow",
    "SettingsWindow", "UserCamerasWindow", "SandboxWindow"};

//! \brief Plays the interface sound unless the same sound played less than MIN_REPEAT_SECONDS ago.
//! \param family The family below sounds/Relative/<voice>.
void playThrottled(const std::string& family)
{
    static std::map<std::string, std::chrono::steady_clock::time_point> lastPlayed;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    std::map<std::string, std::chrono::steady_clock::time_point>::iterator it = lastPlayed.find(family);
    if(it != lastPlayed.end())
    {
        const std::chrono::duration<double> since = now - it->second;
        if(since.count() < MIN_REPEAT_SECONDS)
            return;
    }
    lastPlayed[family] = now;
    SoundEvents::playInterface(family);
}

//! \brief The window of the event, or nullptr if the event is not about a window.
CEGUI::Window* windowOf(const CEGUI::EventArgs& args)
{
    const CEGUI::WindowEventArgs* windowArgs = dynamic_cast<const CEGUI::WindowEventArgs*>(&args);
    return (windowArgs != nullptr) ? windowArgs->window : nullptr;
}

//! \brief True when the pointer is on the window or on one of its children: the player uses the widget (the game
//! that sets a widget itself makes no sound).
bool isUnderPointer(const CEGUI::Window* window)
{
    if((window == nullptr) || !CEGUI::System::getSingletonPtr())
        return false;

    const CEGUI::Window* hovered = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();
    return (hovered != nullptr) && ((hovered == window) || hovered->isAncestor(window));
}

//! \brief The pointer enters a push button: a soft tick.
bool onMouseEnters(const CEGUI::EventArgs& args)
{
    CEGUI::Window* window = windowOf(args);
    if((dynamic_cast<CEGUI::PushButton*>(window) == nullptr) || window->isDisabled() || !window->isEffectiveVisible())
        return false;

    playThrottled(SoundInterface::Hover);
    return false;
}

//! \brief A checkbox is switched by the player.
bool onToggle(const CEGUI::EventArgs& args)
{
    if(isUnderPointer(windowOf(args)))
        playThrottled(SoundInterface::Checkbox);
    return false;
}

//! \brief A slider is moved by the player.
bool onSlider(const CEGUI::EventArgs& args)
{
    if(isUnderPointer(windowOf(args)))
        playThrottled(SoundInterface::SliderNotch);
    return false;
}

//! \brief A combo box or list entry is chosen by the player.
bool onListSelection(const CEGUI::EventArgs& args)
{
    if(isUnderPointer(windowOf(args)))
        playThrottled(SoundInterface::ListSelect);
    return false;
}

//! \brief Another tab of a tab control is chosen by the player.
bool onTabSelection(const CEGUI::EventArgs& args)
{
    if(isUnderPointer(windowOf(args)))
        playThrottled(SoundInterface::TabSwitch);
    return false;
}

//! \brief A game window opens.
bool onShown(const CEGUI::EventArgs& args)
{
    CEGUI::Window* window = windowOf(args);
    if((window != nullptr) && GuiSounds::isSoundingWindow(window->getName().c_str()))
        playThrottled(SoundInterface::WindowOpen);
    return false;
}

//! \brief A game window closes.
bool onHidden(const CEGUI::EventArgs& args)
{
    CEGUI::Window* window = windowOf(args);
    if((window != nullptr) && GuiSounds::isSoundingWindow(window->getName().c_str()))
        playThrottled(SoundInterface::WindowClose);
    return false;
}
}

//! \brief Subscribes the hover, checkbox, slider, list, tab and window sounds to the CEGUI global events.
void GuiSounds::subscribe()
{
    CEGUI::GlobalEventSet& ges = CEGUI::GlobalEventSet::getSingleton();
    ges.subscribeEvent(CEGUI::Window::EventNamespace + "/" + CEGUI::Window::EventMouseEntersArea,
        CEGUI::Event::Subscriber(&onMouseEnters));
    ges.subscribeEvent(CEGUI::ToggleButton::EventNamespace + "/" + CEGUI::ToggleButton::EventSelectStateChanged,
        CEGUI::Event::Subscriber(&onToggle));
    ges.subscribeEvent(CEGUI::Slider::EventNamespace + "/" + CEGUI::Slider::EventValueChanged,
        CEGUI::Event::Subscriber(&onSlider));
    ges.subscribeEvent(CEGUI::Combobox::EventNamespace + "/" + CEGUI::Combobox::EventListSelectionAccepted,
        CEGUI::Event::Subscriber(&onListSelection));
    ges.subscribeEvent(CEGUI::Listbox::EventNamespace + "/" + CEGUI::Listbox::EventSelectionChanged,
        CEGUI::Event::Subscriber(&onListSelection));
    ges.subscribeEvent(CEGUI::TabControl::EventNamespace + "/" + CEGUI::TabControl::EventSelectionChanged,
        CEGUI::Event::Subscriber(&onTabSelection));
    ges.subscribeEvent(CEGUI::Window::EventNamespace + "/" + CEGUI::Window::EventShown,
        CEGUI::Event::Subscriber(&onShown));
    ges.subscribeEvent(CEGUI::Window::EventNamespace + "/" + CEGUI::Window::EventHidden,
        CEGUI::Event::Subscriber(&onHidden));
}

//! \brief SelectRoom, SelectTrap or SelectSpell for a selection button of the build tabs, MenuBack for a back button,
//! MenuStart for a button that starts or loads a game or the editor, else the click.
std::string GuiSounds::clickFamilyOf(const CEGUI::Window* window)
{
    if(window == nullptr)
        return SoundRelativeInterface::Click;

    const std::string name = window->getName().c_str();
    if((name == "BackButton") || (name == "CancelButton"))
        return SoundInterface::MenuBack;
    if((name.compare(0, 6, "Launch") == 0) || (name.compare(0, 5, "Start") == 0) || (name == "BriefingStartButton") ||
       (name == "LoadGameButton"))
        return SoundInterface::MenuStart;

    if(window->getType() != GAME_TAB_BUTTON_TYPE)
        return SoundRelativeInterface::Click;

    for(const CEGUI::Window* parent = window->getParent(); parent != nullptr; parent = parent->getParent())
    {
        if(parent->getName() == "Rooms")
            return SoundInterface::SelectRoom;
        if(parent->getName() == "Traps")
            return SoundInterface::SelectTrap;
        if(parent->getName() == "Spells")
            return SoundInterface::SelectSpell;
    }
    return SoundRelativeInterface::Click;
}

//! \brief Looks the name up in the list of the sounding game windows.
bool GuiSounds::isSoundingWindow(const std::string& name)
{
    for(const char* sounding : SOUNDING_WINDOWS)
    {
        if(name == sounding)
            return true;
    }
    return false;
}
