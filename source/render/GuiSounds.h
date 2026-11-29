/*
 * Copyright (C) 2026 OpenDungeons Team
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef GUISOUNDS_H
#define GUISOUNDS_H

#include <string>

namespace CEGUI
{
    class EventArgs;
    class Window;
}

//! \brief The interface sounds of the widgets of every menu and of the game: the pointer that enters a button, a
//! checkbox, a slider, a list or combo box selection, a tab and the game windows that open and close. They are
//! subscribed once for all windows (CEGUI global events) and only answer what the player does with the pointer, not
//! the widgets the game sets itself.
namespace GuiSounds
{
    //! \brief Subscribes the interface sounds to the global events of the widgets. Called once by the Gui.
    void subscribe();

    //! \brief The interface sound of a clicked push button: a selection button of the rooms, traps or spells tab sounds
    //! like its kind, a back button and a button that starts a game have the sounds of the menus, every other button
    //! sounds like the click.
    //! \param window The clicked button.
    //! \return The family below sounds/Relative/<voice>.
    std::string clickFamilyOf(const CEGUI::Window* window);

    //! \brief True when the window is one of the game windows that sound when they open and close.
    //! \param name The name of the window.
    bool isSoundingWindow(const std::string& name);
}

#endif // GUISOUNDS_H
