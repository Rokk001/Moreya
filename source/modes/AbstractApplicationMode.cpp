/*!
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

#include "modes/AbstractApplicationMode.h"

#include "network/ODClient.h"
#include "network/ODServer.h"
#include "render/Gui.h"
#include "utils/ResourceManager.h"

#include <OgreRenderWindow.h>
#include "render/ODFrameListener.h"
#include "sound/SoundEvents.h"

#include <CEGUI/System.h>
#include <CEGUI/GUIContext.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/FrameWindow.h>
#include <CEGUI/widgets/Combobox.h>
#include <CEGUI/widgets/PopupMenu.h>
#include <CEGUI/widgets/Titlebar.h>

#include <algorithm>

#if defined OIS_WIN32_PLATFORM
#include <windows.h>
#endif

namespace
{
//! Collects the visible, enabled windows that Escape may close (frame windows, popup menus
//! and combo boxes with an open drop-down list), searching the given window recursively.
void collectEscapeWindows(CEGUI::Window* window, std::vector<CEGUI::Window*>& windows)
{
    if(window == nullptr || !window->isVisible() || window->isDisabled())
        return;

    CEGUI::Combobox* combo = dynamic_cast<CEGUI::Combobox*>(window);
    if(dynamic_cast<CEGUI::FrameWindow*>(window) != nullptr ||
       dynamic_cast<CEGUI::PopupMenu*>(window) != nullptr ||
       (combo != nullptr && combo->isDropDownListVisible()))
        windows.push_back(window);

    for(size_t i = 0; i < window->getChildCount(); ++i)
        collectEscapeWindows(window->getChildAtIdx(i), windows);
}

//! Ordering for std::sort: the window in front of the other one comes first.
bool isEscapeWindowInFront(CEGUI::Window* left, CEGUI::Window* right)
{
    return left->isInFront(*right);
}
}

AbstractApplicationMode::~AbstractApplicationMode()
{
    //Disconnect all event connections.
    for(CEGUI::Event::Connection& c : mEventConnections)
    {
        c->disconnect();
    }
}

bool AbstractApplicationMode::isConnected()
{
    return (ODServer::getSingleton().isConnected() || ODClient::getSingleton().isConnected());
}

//! \brief Injects pointer input and records real movement separately from wheel events.
bool AbstractApplicationMode::mouseMoved(const OIS::MouseEvent& arg)
{

    if(arg.state.Z.rel != 0)
    {
        AbstractApplicationMode::wheelMovedN(toSFMLMouseWheel(arg));
    }
    const bool handled = mouseMovedN(toSFMLMouseMove(arg));
    if(arg.state.Z.rel == 0 || arg.state.X.rel != 0 || arg.state.Y.rel != 0)
    {
        FrameStatistics::PointerArea area = FrameStatistics::Outside;
        if(mModeType >= ModeManager::MENU_MAIN && mModeType < ModeManager::GAME)
            area = FrameStatistics::Menu;
        else if(mModeType == ModeManager::GAME)
        {
            CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
            CEGUI::Window* window = context.getWindowContainingMouse();
            if(window != nullptr && window != context.getRootWindow())
                area = FrameStatistics::GameWindow;
        }
        ODFrameListener::getSingleton().getFrameStatistics().pointerMoved(arg.state.X.abs, arg.state.Y.abs, area);
    }
    return handled;
}

bool AbstractApplicationMode::mouseMovedN(const MouseMoveEvent& arg)
{
    return CEGUI::System::getSingleton().getDefaultGUIContext().injectMousePosition(
              static_cast<float>(arg.x), static_cast<float>(arg.y));
}

bool AbstractApplicationMode::wheelMovedN(const MouseWheelEvent& arg)
{
    // TODO: Handle multiple mouse wheels
    return CEGUI::System::getSingleton().getDefaultGUIContext().injectMouseWheelChange(
              static_cast<float>(arg.delta) / 100.0f);
}

//! \brief Starts titlebar drag statistics at the press before GUI capture changes the hit window.
bool AbstractApplicationMode::mousePressed(const OIS::MouseEvent& arg, OIS::MouseButtonID id)
{
    CEGUI::Window* window = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();
    CEGUI::Titlebar* titlebar = dynamic_cast<CEGUI::Titlebar*>(window);
    const bool handled = CEGUI::System::getSingleton().getDefaultGUIContext().injectMouseButtonDown(Gui::convertButton(id));
    if(id == OIS::MB_Left && titlebar != nullptr && titlebar->isDragged())
        ODFrameListener::getSingleton().getFrameStatistics().beginDrag();
    return handled;
}

//! \brief Ends drag statistics on left release, including releases outside the originating window.
bool AbstractApplicationMode::mouseReleased(const OIS::MouseEvent& arg, OIS::MouseButtonID id)
{
    if(id == OIS::MB_Left)
        ODFrameListener::getSingleton().getFrameStatistics().endDrag();
    return CEGUI::System::getSingleton().getDefaultGUIContext().injectMouseButtonUp(
        Gui::convertButton(id));
}

//! \brief Drops GUI capture and held buttons without dispatching click or release actions.
void AbstractApplicationMode::cancelMouseInput()
{
    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mLMouseDown = inputManager.mRMouseDown = inputManager.mMMouseDown = false;
    inputManager.mMouseDownOnCEGUIWindow = false;
    inputManager.mMouseDownOnDraggableTileContainer = false;
    inputManager.mCommandState = InputCommandState::infoOnly;
    CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
    CEGUI::Window* capture = context.getInputCaptureWindow();
    std::vector<CEGUI::Window*> released;
    while(capture != nullptr)
    {
        // Scrollbars can restore an older dropdown capture. Cancel the whole chain;
        // a capture-lost subscriber must not keep this loop alive by recapturing.
        if(std::find(released.begin(), released.end(), capture) != released.end())
        {
            context.setInputCaptureWindow(nullptr);
            break;
        }
        released.push_back(capture);
        capture->releaseInput();
        capture = context.getInputCaptureWindow();
    }
    // CEGUI has no cancel-button injection. Clear its actual held-button state without
    // injecting an up: injectMouseButtonUp can also generate a click on capture loss.
    CEGUI::SystemKeys& keys = const_cast<CEGUI::SystemKeys&>(context.getSystemKeys());
    for(int button = 0; button < 5; ++button)
        keys.mouseButtonReleased(Gui::convertButton(static_cast<OIS::MouseButtonID>(button)));
    ODFrameListener::getSingleton().getFrameStatistics().endDrag();
}

bool AbstractApplicationMode::keyPressed(const OIS::KeyEvent& arg)
{
    if(handleScreenshotKey(arg))
        return true;

    if(handleDesktopKey(arg))
        return true;
    switch (arg.key)
    {
    case OIS::KC_ESCAPE:
        if(!CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyDown(CEGUI::Key::Escape) &&
           !closeTopWindow())
            goBack();
        break;
    default:
        CEGUI::System::getSingleton().getDefaultGUIContext().injectChar(
            static_cast<CEGUI::String::value_type>(arg.text));
        CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyDown(
            static_cast<CEGUI::Key::Scan>(arg.key));
        break;
    }
    return true;
}

//! \brief Takes a screenshot on the Print key, with the shutter sound.
bool AbstractApplicationMode::handleScreenshotKey(const OIS::KeyEvent& arg)
{
    if(arg.key != OIS::KC_SYSRQ)
        return false;

    ResourceManager::getSingleton().takeScreenshot(ODFrameListener::getSingleton().getRenderWindow());
    SoundEvents::playInterface(SoundInterface::Screenshot);
    return true;
}

bool AbstractApplicationMode::handleDesktopKey(const OIS::KeyEvent& arg)
{
#if defined OIS_WIN32_PLATFORM
    if(arg.key == OIS::KC_LWIN || arg.key == OIS::KC_RWIN)
    {
        size_t windowHandle = 0;
        ODFrameListener::getSingleton().getRenderWindow()->getCustomAttribute("WINDOW", &windowHandle);
        const HWND window = reinterpret_cast<HWND>(windowHandle);
        if(window != nullptr && GetForegroundWindow() == window)
            ShowWindow(window, SW_MINIMIZE);
        return true;
    }
#endif
    return false;
}

bool AbstractApplicationMode::keyReleased(const OIS::KeyEvent& arg)
{
    return CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyUp(
      static_cast<CEGUI::Key::Scan>(arg.key));
}

void AbstractApplicationMode::giveFocus()
{
    mModeManager->getInputManager().setCurrentAMode(*this);
}

bool AbstractApplicationMode::goBack(const CEGUI::EventArgs&)
{
    mModeManager->requestPreviousMode();
    return true;
}

bool AbstractApplicationMode::closeTopWindow()
{
    CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
    std::vector<CEGUI::Window*> windows;
    collectEscapeWindows(context.getModalWindow() != nullptr ?
        context.getModalWindow() : context.getRootWindow(), windows);
    std::sort(windows.begin(), windows.end(), isEscapeWindowInFront);

    for(CEGUI::Window* window : windows)
    {
        if(CEGUI::Combobox* combo = dynamic_cast<CEGUI::Combobox*>(window))
        {
            combo->hideDropList();
            return true;
        }
        if(CEGUI::PopupMenu* popup = dynamic_cast<CEGUI::PopupMenu*>(window))
        {
            popup->closePopupMenu();
            return true;
        }
        CEGUI::WindowEventArgs args(window);
        window->fireEvent(CEGUI::FrameWindow::EventCloseClicked, args);
        if(args.handled != 0)
            return true;
    }
    return false;
}
