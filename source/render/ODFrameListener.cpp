/*!
 * \file   ODFrameListener.cpp
 * \date   09 April 2011
 * \author Ogre team, andrewbuck, oln, StefanP.MUC
 * \brief  Handles the input and rendering request
 *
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

#include "render/ODFrameListener.h"
#include "render/FrameStallTrace.h"

#include "entities/Creature.h"
#include "entities/Tile.h"
#include "eventsystem/ClockTick.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/DraggableTileContainer.h"
#include "modes/AbstractApplicationMode.h"
#include "modes/EditorMode.h"
#include "modes/GameEditorModeConsole.h"
#include "modes/GameMode.h"
#include "modes/ModeManager.h"
#include "network/ODServer.h"
#include "network/ODClient.h"
#include "network/MultiplayerClientRules.h"
#include "render/DebugDrawer.h"
#include "render/CreatureOverlayStatus.h"
#include "render/CreatureReactions.h"
#include "render/TreasuryGoldMesh.h"
#include "render/MovableTextOverlay.h"
#include "render/Gui.h"
#include "render/LoadingScreen.h"
#include "render/RenderManager.h"
#include "render/RoomAmbience.h"
#include "render/TextRenderer.h"
#include "renderscene/RenderSceneMenu.h"
#include "sound/MusicPlayer.h"
#include "sound/SoundEffectsManager.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/ConfigManager.h"
#include "utils/LogManager.h"
#include "utils/RunLevelTest.h"
#include "utils/MakeUnique.h"
#include "utils/Translation.h"

#include <OgreCamera.h>
#include <OgreEntity.h>
#include <OgreRenderWindow.h>
#include <OgreRenderSystem.h>
#include <OgreRoot.h>
#include <OgreSceneManager.h>
#include <OgreStringConverter.h>
#include <OgreViewport.h>
#include <Overlay/OgreOverlaySystem.h>

#include <CEGUI/EventArgs.h>
#include <CEGUI/Window.h>
#include <CEGUI/Size.h>
#include <CEGUI/System.h>

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <iostream>
#include <cmath>
#include <limits>

#include <signal.h>

template<> ODFrameListener* Ogre::Singleton<ODFrameListener>::msSingleton = nullptr;

//! Half the side of a tile; tile (x, y) covers x +/- this around its centre.
static const float TILE_HALF_SIZE = 0.5f;
//! Small step past the point where a picking ray enters the map, so that the first tile is the one entered.
static const float RAY_ENTRY_EPSILON = 0.0001f;

//! Returns the rendered wall of a full tile (its unrevealed representation when it has no
//! own mesh), or nullptr when nothing is rendered for it.
static Ogre::MovableObject* findTileWall(Tile* tile, Ogre::SceneManager* scene)
{
    const std::string name = tile->getOgreNamePrefix() + tile->getName() + "_tileMesh";
    if(scene->hasEntity(name))
        return scene->getEntity(name);
    return tile->getFogOfWarMesh();
}



namespace
{
    const unsigned int DEFAULT_FRAME_RATE = 60;
}

/*! \brief This constructor is where the OGRE rendering system is initialized and started.
 *
 * The primary function of this routine is to initialize variables, and start
 * up the OGRE system.
 */
ODFrameListener::ODFrameListener(const std::string& mainSceneFileName, Ogre::RenderWindow* renderWindow, Ogre::OverlaySystem* overLaySystem, Gui* gui) :
    lastSecondFrameRenderingQueued(0),
    mInitialized(false),
    mWindow(renderWindow),
    mPrimaryWindow(renderWindow),
    mRenderWindowRecreationPending(false),
    mRenderWindowSequence(0),
    mGui(gui),
    mRenderManager(RenderManager::getSingletonPtr()),
    mGameMap(Utils::make_unique<GameMap>(false)),
    mCreatureReactions(Utils::make_unique<CreatureReactions>(mGameMap.get(), ConfigManager::getSingleton().getConfigPath())),
    mRoomAmbience(Utils::make_unique<RoomAmbience>(mGameMap.get(), ConfigManager::getSingleton().getConfigPath())),
    mModeManager(Utils::make_unique<ModeManager>(renderWindow, gui)),
    mMainScene(Utils::make_unique<RenderSceneMenu>()),
    mShowDebugInfo(false),
    mContinue(true),
    mEventMaxTimeDisplay(20.0f),
    mExitRequested(false),
    mCameraManager(mRenderManager->getSceneManager(), mGameMap.get(), renderWindow),
    mFpsLimiter(DEFAULT_FRAME_RATE),
    mIsMainMenuCreated(false),
    currentSeconds(0),
    currentMinutes(0)    
{
    OD_LOG_INF("Creating frame listener...");

    // Frame time measurements of a level test run without the frame rate cap
    if(RunLevelTest::isActive() && std::getenv("OD_RUN_LEVEL_UNCAPPED") != nullptr)
        mFpsLimiter.setFrameRate(1000);

    mCreatureReactions->setMode(CreatureReactions::modeFromString(
        ConfigManager::getSingleton().getGameValue(Config::CREATURE_REACTIONS, "full", false)));
    mRoomAmbience->setMode(RoomAmbience::modeFromString(
        ConfigManager::getSingleton().getGameValue(Config::ROOM_AMBIENCE, "full", false)));
    TreasuryGoldMesh::setDetail(TreasuryGoldMesh::detailFromString(
        ConfigManager::getSingleton().getGameValue(Config::TREASURY_DETAIL, "full", false)));

    mRenderManager->createScene(mCameraManager.getViewport());

    mRenderManager->getSceneManager()->addRenderQueueListener(this);
    //Set initial mouse clipping size
    windowResized(mWindow);

    //Register as a Window listener
    Ogre::WindowEventUtilities::addWindowEventListener(mWindow, this);

    readMainScene(mainSceneFileName);

    mInitialized = true;
   
}

void ODFrameListener::windowResized(Ogre::RenderWindow* rw)
{
    unsigned int width, height;
    int left, top;
    rw->getMetrics(width, height, left, top);

    if(width == 0 || height == 0)
        return;

    mCameraManager.setViewportSize(width, height);

    mModeManager->getInputManager().setWidthAndHeight(width, height);
    //Notify CEGUI that the display size has changed.
    CEGUI::System::getSingleton().notifyDisplaySizeChanged(CEGUI::Size<float>(
            static_cast<float> (width), static_cast<float> (height)));
}

//! \brief Requests the exit for the X button and keeps the window: destroying it here would take the rendering context
//! that the shutdown still needs to release meshes, buffers and textures, and the process would end with a crash.
bool ODFrameListener::windowClosing(Ogre::RenderWindow*)
{
    requestExit();
    return false;
}

void ODFrameListener::windowClosed(Ogre::RenderWindow*)
{
    // Stop the render loop: we are about to destroy the mode manager, which
    // frameStarted() dereferences unconditionally.
    requestExit();

    // We remove the mode manager to make sure it is destroyed before the window is. That
    // allows to release all taken resources in the mode
    mModeManager = nullptr;
}

//! \brief Detaches scene callbacks before releasing the frame listener and its game map.
ODFrameListener::~ODFrameListener()
{
    mRenderManager->getSceneManager()->removeRenderQueueListener(this);
    OD_LOG_INF("destructor of ODFrameListener");
    if (mInitialized)
        exitApplication();

    mGameMap->clearAll();
}

void ODFrameListener::requestExit()
{
    mExitRequested = true;
}

//! \brief Lets a new Win32 render window send its messages through Ogre's window events, so the X button reaches
//! windowClosed() and ends the game; Ogre's render windows use the default window procedure unless one is given.
void ODFrameListener::addWindowEventProcedure(Ogre::NameValuePairList& miscParams)
{
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
    miscParams["windowProc"] = Ogre::StringConverter::toString(
        reinterpret_cast<size_t>(&Ogre::WindowEventUtilities::_WndProc));
#else
    (void)miscParams;
#endif
}

void ODFrameListener::requestRenderWindowRecreation(
    const std::map<std::string, std::string>& previousRendererOptions,
    const std::map<std::string, std::string>& previousVideoConfig)
{
    mPreviousRendererOptions = previousRendererOptions;
    mPreviousVideoConfig = previousVideoConfig;
    mRenderWindowRecreationPending = true;
}

void ODFrameListener::restoreVideoSettings(const std::map<std::string, std::string>& rendererOptions,
    const std::map<std::string, std::string>& videoConfig)
{
    Ogre::RenderSystem* renderer = Ogre::Root::getSingleton().getRenderSystem();
    // The full screen flag and the video mode go first because other options depend on them.
    std::map<std::string, std::string>::const_iterator fullscreen = rendererOptions.find(Config::FULL_SCREEN);
    if(fullscreen != rendererOptions.end())
        renderer->setConfigOption(fullscreen->first, fullscreen->second);
    std::map<std::string, std::string>::const_iterator videoMode = rendererOptions.find(Config::VIDEO_MODE);
    if(videoMode != rendererOptions.end())
        renderer->setConfigOption(videoMode->first, videoMode->second);
    for(const std::pair<const std::string, std::string>& option : rendererOptions)
    {
        if(option.first == Config::FULL_SCREEN || option.first == Config::VIDEO_MODE)
            continue;
        renderer->setConfigOption(option.first, option.second);
    }

    ConfigManager& config = ConfigManager::getSingleton();
    for(const std::pair<const std::string, std::string>& option : videoConfig)
        config.setVideoValue(option.first, option.second);
    config.saveUserConfig();
}

void ODFrameListener::restorePreviousVideoSettings()
{
    restoreVideoSettings(mPreviousRendererOptions, mPreviousVideoConfig);
    mPreviousRendererOptions.clear();
    mPreviousVideoConfig.clear();
}

void ODFrameListener::applyPendingRenderWindowRecreation()
{
    if(!mRenderWindowRecreationPending)
        return;
    mRenderWindowRecreationPending = false;

    Ogre::Root& root = Ogre::Root::getSingleton();
    Ogre::RenderSystem* renderer = root.getRenderSystem();
    Ogre::RenderWindow* previousWindow = mWindow;
    Ogre::RenderWindow* replacementWindow = nullptr;
    unsigned int previousWidth = 0;
    unsigned int previousHeight = 0;
    int previousLeft = 0;
    int previousTop = 0;
    previousWindow->getMetrics(previousWidth, previousHeight, previousLeft, previousTop);
    const bool previousWasFullScreen = previousWindow->isFullScreen();
    bool guiMoved = false;
    bool cameraMoved = false;
    bool inputMoved = false;
    bool listenerMoved = false;
    bool windowRegistered = false;

    try
    {
        Ogre::RenderWindowDescription description = renderer->getRenderWindowDescription();
        description.name = "OpenDungeonsLiveSettings" + Helper::toString(++mRenderWindowSequence);
        description.miscParams["title"] = mPrimaryWindow->getName();
        description.miscParams["hidden"] = "true";
        // The replacement window must also report the X button, like the primary window
        addWindowEventProcedure(description.miscParams);
        if(!description.useFullScreen && !previousWasFullScreen)
        {
            description.miscParams["left"] = Helper::toString(previousLeft);
            description.miscParams["top"] = Helper::toString(previousTop);
        }

        replacementWindow = root.createRenderWindow(description);
        replacementWindow->setAutoUpdated(false);
        replacementWindow->setActive(false);
        Ogre::WindowEventUtilities::_addRenderWindow(replacementWindow);
        windowRegistered = true;

        renderer->_setRenderTarget(replacementWindow);
        mCameraManager.setRenderWindow(replacementWindow);
        cameraMoved = true;
        mRenderManager->setViewport(mCameraManager.getViewport());
        mGui->setRenderTarget(*replacementWindow);
        guiMoved = true;
        if(!mModeManager->getInputManager().setRenderWindow(replacementWindow))
            throw std::runtime_error("input initialization failed for the replacement window");
        mModeManager->getInputManager().refreshSettings();
        inputMoved = true;

        Ogre::WindowEventUtilities::removeWindowEventListener(previousWindow, this);
        Ogre::WindowEventUtilities::addWindowEventListener(replacementWindow, this);
        listenerMoved = true;
        mWindow = replacementWindow;

        previousWindow->setAutoUpdated(false);
        previousWindow->setActive(false);
        previousWindow->setVisible(false);
        if(previousWasFullScreen)
        {
            previousWindow->setFullscreen(false, previousWidth, previousHeight);
            if(description.useFullScreen)
            {
                replacementWindow->setFullscreen(false, description.width, description.height);
                replacementWindow->setFullscreen(true, description.width, description.height);
            }
        }
        replacementWindow->setVisible(true);
        replacementWindow->setActive(true);
        replacementWindow->setAutoUpdated(true);
        replacementWindow->windowMovedOrResized();
        windowResized(replacementWindow);

        if(previousWindow != mPrimaryWindow)
        {
            Ogre::WindowEventUtilities::_removeRenderWindow(previousWindow);
            root.destroyRenderTarget(previousWindow);
        }
        mPreviousRendererOptions.clear();
        mPreviousVideoConfig.clear();
        OD_LOG_INF("Applied video settings without restarting the game");
    }
    catch(const std::exception& error)
    {
        OD_LOG_ERR("Could not apply video settings: " + std::string(error.what()));
        renderer->_setRenderTarget(previousWindow);
        if(listenerMoved)
        {
            Ogre::WindowEventUtilities::removeWindowEventListener(replacementWindow, this);
            Ogre::WindowEventUtilities::addWindowEventListener(previousWindow, this);
            mWindow = previousWindow;
        }
        if(inputMoved)
            mModeManager->getInputManager().setRenderWindow(previousWindow);
        if(guiMoved)
            mGui->setRenderTarget(*previousWindow);
        if(cameraMoved)
        {
            mCameraManager.setRenderWindow(previousWindow);
            mRenderManager->setViewport(mCameraManager.getViewport());
        }
        if(replacementWindow != nullptr)
        {
            if(windowRegistered)
                Ogre::WindowEventUtilities::_removeRenderWindow(replacementWindow);
            root.destroyRenderTarget(replacementWindow);
        }
        if(previousWasFullScreen && !previousWindow->isFullScreen())
            previousWindow->setFullscreen(true, previousWidth, previousHeight);
        restorePreviousVideoSettings();
        previousWindow->setVisible(true);
        previousWindow->setActive(true);
        previousWindow->setAutoUpdated(true);
        windowResized(previousWindow);
    }
}

void ODFrameListener::prepareRenderWindowShutdown()
{
    if(mInitialized)
        exitApplication();
    mModeManager.reset();

    if(mWindow != mPrimaryWindow)
    {
        Ogre::WindowEventUtilities::_removeRenderWindow(mWindow);
        Ogre::Root& root = Ogre::Root::getSingleton();
        root.getRenderSystem()->_setRenderTarget(mPrimaryWindow);
        mGui->setRenderTarget(*mPrimaryWindow);
        root.destroyRenderTarget(mWindow);
        mWindow = mPrimaryWindow;
    }
    Ogre::WindowEventUtilities::_removeRenderWindow(mPrimaryWindow);
}

//! \brief Releases the native menu while its renderer and camera are alive, then shuts down the session.
void ODFrameListener::exitApplication()
{
    OD_LOG_INF("Closing down.");
    mFrameStatistics.finish();

    ODClient::getSingleton().notifyExit();
    ODServer::getSingleton().notifyExit();
    freeMainMenuScene();
    mGameMap->clearAll();

    OD_LOG_INF("Remove listener registration");
    //Remove ourself as a Window listener
    Ogre::WindowEventUtilities::removeWindowEventListener(mWindow, this);

    OD_LOG_INF("Frame listener uninitialization done.");
    mInitialized = false;
}

//! \brief Keeps interface time independent while advancing world effects at the game speed.
//! Advances world poses before resolving animated drag contacts.
void ODFrameListener::updateAnimations(Ogre::Real timeSinceLastFrame)
{
    updateMenuScene(timeSinceLastFrame);
    MusicPlayer::getSingleton().update(static_cast<float>(timeSinceLastFrame));
    mRenderManager->rrResetDragContacts();
    mRenderManager->updateRenderAnimations(timeSinceLastFrame);
    mGameMap->processDeletionQueues();

    mGameMap->updateAnimations(timeSinceLastFrame);
    mRenderManager->rrUpdateDragContacts();

    const Ogre::Real gameTime = timeSinceLastFrame * static_cast<Ogre::Real>(mGameMap->getGameSpeedFactor());

    // Cosmetic creature reactions. Like the animations, they stand still while the game is paused.
    if(!mGameMap->getGamePaused())
        mCreatureReactions->update(gameTime);
    // Cosmetic life in the rooms. Like the animations, it stands still while the game is paused.
    if(!mGameMap->getGamePaused())
        mRoomAmbience->update(gameTime);
}

//! \brief Opens the main menu with its multiplayer sub-menu after the server of a multiplayer game was lost and keeps
//! the message for it. Leaving the game or lobby mode stops the local server, if one runs, as on the quit path. A join
//! the server refused for missing room packages shows the names of the missing packages instead.
void ODFrameListener::returnToMenuAfterLostServer()
{
    OD_LOG_WRN("The connection to the server was lost, returning to the main menu");
    const std::string refusal = ODClient::getSingleton().consumeRefusalMessage();
    mModeManager->setMainMenuNotice(refusal.empty() ? Translation::tr(MultiplayerClientRules::LOST_SERVER_MESSAGE) : refusal);
    mModeManager->requestMainMenuWithMultiplayerSubMenu();
}

//! \brief Advances the interface and world while preserving any active loading presentation. In multiplayer the
//! server is read while the local pause menu is open, and a lost server leads back to the main menu.
bool ODFrameListener::frameRenderingQueued(const Ogre::FrameEvent& evt)
{
    FrameStallTrace::get().setPhase(FrameStallTrace::FrameQueued);
    CEGUI::MouseCursor& mouseCursor = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor();
    CEGUI::Vector2<float> mousePos = mouseCursor.getDisplayIndependantPosition();
    RenderManager::getSingleton().moveCursor(mousePos.d_x, mousePos.d_y);

    if (mWindow->isClosed() || !mModeManager)
        return false;

    // Sleep to limit the framerate to the max value
    FrameStallTrace::get().setPhase(FrameStallTrace::Limiter);
    mFpsLimiter.sleepIfEarly();
    RunLevelTest::recordFrame(evt.timeSinceLastFrame);
    

    // A dialog that rose above the tooltip since the last frame must not hide it (owner decision 920)
    FrameStallTrace::get().setPhase(FrameStallTrace::GuiPulse);
    Gui::keepTooltipInFront();
    CEGUI::System::getSingleton().injectTimePulse(evt.timeSinceLastFrame);
    CEGUI::System::getSingleton().getDefaultGUIContext().injectTimePulse(evt.timeSinceLastFrame);

    FrameStallTrace::get().setPhase(FrameStallTrace::ModeUpdate);
    mModeManager->update(evt);
    applyPendingRenderWindowRecreation();

    FrameStallTrace::get().setPhase(FrameStallTrace::Animations);
    int64_t currentTurn = mGameMap->getTurnNumber();

    if(!mExitRequested)
    {
        // Updates animations independent from the server new turn event
        updateAnimations(evt.timeSinceLastFrame);
    }

    FrameStallTrace::get().setPhase(FrameStallTrace::CameraAudio);
    LoadingScreen::update();
    mCameraManager.updateCameraFrameTime(evt.timeSinceLastFrame);
    mCameraManager.onFrameStarted();

    SoundEffectsManager::getSingleton().updateListener(
        evt.timeSinceLastFrame,
        mCameraManager.getActiveCameraPosition(),
        mCameraManager.getActiveCameraOrientation());

    
    currentMinutes = ODClient::getSingleton().getGameTimeMillis() / 60000;
    currentSeconds = (ODClient::getSingleton().getGameTimeMillis() % 60000)/1000;
    std::stringstream ss ;
    // ss << currentMinutes<< " " << lastMinuteFrameRenderingQueued;
    // OD_LOG_INF(ss.str());
    if( currentSeconds != lastSecondFrameRenderingQueued  )
        // trigger observers dependent on time
    {
        // OD_LOG_INF("Another second of gameplay has passed, triggering dependent events");
        notifyObservers(ClockTick(currentMinutes,currentSeconds));
    }
    lastSecondFrameRenderingQueued = currentSeconds;
    FrameStallTrace::get().setPhase(FrameStallTrace::Present);
    // A paused single player game stops reading the server, which holds the server's turns. In multiplayer the
    // pause menu only covers this player's screen: the client keeps reading and acknowledging the turns, or the
    // server's turn barrier would stop every player.
    if(MultiplayerClientRules::pauseStopsNetwork(currentTurn != -1, mGameMap->getGamePaused(), mExitRequested,
        ODClient::getSingleton().isMultiplayerSession()))
        return true;

    //If an exit has been requested, start cleaning up.
    if(mExitRequested == true || mContinue == false)
    {
        exitApplication();
        mContinue = false;
        return mContinue;
    }

    FrameStallTrace::get().setPhase(FrameStallTrace::FrameQueued);
    printDebugInfo();

    FrameStallTrace::get().setPhase(FrameStallTrace::SocketMessages);
    mGameMap.get()->processDeletionQueues();
    // Timeout 0: the frame reads every server message that has arrived but never waits for one
    ODClient::getSingleton().processClientSocketMessages(0);
    // The client has already stopped itself; this leaves the game or lobby once
    if(ODClient::getSingleton().consumeServerLost())
        returnToMenuAfterLostServer();
    FrameStallTrace::get().setPhase(FrameStallTrace::Notifications);
    ODClient::getSingleton().processClientNotifications();
    LoadingScreen::update();


    
    FrameStallTrace::get().setPhase(FrameStallTrace::Present);
    return mContinue;
}

//! \brief Times end-of-frame cleanup separately from presentation and the event pump.
bool ODFrameListener::frameEnded(const Ogre::FrameEvent& evt)
{
    FrameStallTrace::get().setPhase(FrameStallTrace::FrameEnded);
    if(!mModeManager)
        return true;

    AbstractApplicationMode* currentMode = mModeManager->getCurrentMode();
    if(currentMode)
        currentMode->onFrameEnded(evt);

    mCameraManager.onFrameEnded();
    mRoomAmbience->clearShake();

    FrameStallTrace::get().setPhase(FrameStallTrace::EventPump);
    return true;
}

//! \brief Samples real frame intervals once, independently of pause and repeated mode updates.
//! A return-to-menu test run is stepped before the game's render target is updated.
//! Frames drawn while the loading picture of a map load still covers the game count as load, not as game frames;
//! each sampled frame also lets the loading picture end once the map has settled (LoadingScreen::onFrame).
bool ODFrameListener::frameStarted(const Ogre::FrameEvent& evt)
{
    // The mode manager is gone once the window has been closed (windowClosed)
    if(!mModeManager)
        return true;
    // The first mode is created by ModeManager::update() in frameRenderingQueued, after the
    // first frameStarted, so the current mode is null here on the first rendered frame.
    const AbstractApplicationMode* sampledMode = mModeManager->getCurrentMode();
    const bool inGame = sampledMode != nullptr &&
        sampledMode->getModeType() == ModeManager::GAME && mGameMap->getTurnNumber() != -1 &&
        !LoadingScreen::isShown();
    const float frameSeconds = mFrameStatistics.sampleFrame(inGame, mGameMap->getTurnNumber(), mWindow->isActive());
    FrameStallTrace::get().setPhase(FrameStallTrace::FrameStarted);
    LoadingScreen::onFrame(frameSeconds, mGameMap->getTurnNumber(), mGameMap->getGamePaused());
    if(mIsMainMenuCreated)
        mMainScene->recordFrameStatistics(frameSeconds);
    if(RunLevelTest::isActive())
        RunLevelTest::onFrame(evt.timeSinceLastFrame);
    if(RunLevelTest::isReturnToMenuRun())
        stepReturnToMenuTest(evt.timeSinceLastFrame);
    AbstractApplicationMode* currentMode = mModeManager->getCurrentMode();
    if(currentMode)
        currentMode->onFrameStarted(evt);
    // View shake of the spell effects, only while this frame is rendered (see clearShake in frameEnded)
    mRoomAmbience->applyShake();
    if(mRenderManager  && mRenderManager->mRenderTarget != nullptr)
    {
        // preRenderTargetUpdate:
        // getOverlayStatus() is null for every creature whose mesh is not currently
        // created, so it has to be checked here the same way Creature::update() does.
        // Remember the overlays we actually hid rather than walking the creature list a
        // second time: that kept the two loops in lockstep only as long as no creature
        // gained or lost its overlay in between.
        for (Creature* creature : mGameMap->getCreatures())
        {
            CreatureOverlayStatus* tmp = creature->getOverlayStatus();
            if(tmp == nullptr)
                continue;

            MovableTextOverlay* overlay = tmp->getMovableTextOverlay();
            if(overlay == nullptr || !overlay->isVisible())
                continue;

            overlay->setVisible(false);
            mTemporaryHiddenOverlays.push_back(overlay);
        }
        mRenderManager->mRenderTarget->update();
        // postRenderTargetUpdate:
        for (MovableTextOverlay* overlay : mTemporaryHiddenOverlays)
            overlay->setVisible(true);

        mTemporaryHiddenOverlays.clear();
    }
   
    FrameStallTrace::get().setPhase(FrameStallTrace::RenderTargets);
    return true;
}

//! \brief Hands the current mode and the state of the game's render target to the return-to-menu run, then leaves
//! the game or editor through the Yes handler of its quit dialog, or asks for the main menu from another menu.
void ODFrameListener::stepReturnToMenuTest(Ogre::Real seconds)
{
    AbstractApplicationMode* mode = mModeManager->getCurrentMode();
    const ModeManager::ModeType type = (mode != nullptr) ? mode->getModeType() : ModeManager::NONE;
    const bool inPlayedMode = (type == ModeManager::GAME) || (type == ModeManager::EDITOR);
    const bool inMainMenu = type == ModeManager::MENU_MAIN;
    const bool renderTargetsValid = (mRenderManager == nullptr) || !mRenderManager->hasRenderTargetWithDestroyedCamera();
    const RunLevelTest::ReturnStep step = RunLevelTest::onReturnToMenuFrame(static_cast<double>(seconds),
        inPlayedMode, inMainMenu, renderTargetsValid);
    if(step == RunLevelTest::returnStepLeave)
    {
        GameMode* gameMode = dynamic_cast<GameMode*>(mode);
        EditorMode* editorMode = dynamic_cast<EditorMode*>(mode);
        if(gameMode != nullptr)
            gameMode->quitToMenu();
        else if(editorMode != nullptr)
            editorMode->onClickYesQuitMenu();
        else
            RunLevelTest::fail(RunLevelTest::codeRunError, "run error: the played mode to leave is neither game nor editor");
    }
    else if(step == RunLevelTest::returnStepMainMenu)
    {
        mModeManager->requestMode(ModeManager::MENU_MAIN);
    }
}

//! \brief Draws the interface only in overlay-enabled views, leaving scene-only texture views untouched.
void ODFrameListener::renderQueueStarted(Ogre::uint8 queueGroupId, const Ogre::String& cameraName,
    bool&)
{
    // Ogre 14 passes the camera name here; shadow-texture passes are detected via the render stage (was invocation == "SHADOWS" in Ogre 13).
    Ogre::SceneManager* scene = mRenderManager->getSceneManager();
    Ogre::Viewport* viewport = scene->getCurrentViewport();
    if(queueGroupId == RenderManager::OD_RENDER_QUEUE_ID_GUI &&
        scene->_getCurrentRenderStage() != Ogre::SceneManager::IRS_RENDER_TO_TEXTURE &&
        viewport != nullptr && viewport->getOverlaysEnabled())
    {
        Ogre::Root::getSingleton().getRenderSystem()->clearFrameBuffer(Ogre::FBT_DEPTH);
        FrameStallTrace::Scope trace(FrameStallTrace::GuiRender);
        CEGUI::System::getSingleton().renderAllGUIContexts();
        // The static menu background must not inherit the last widget's clip.
        Ogre::Root::getSingleton().getRenderSystem()->setScissorTest(false);
    }
    else if(queueGroupId == Ogre::RenderQueueGroupID::RENDER_QUEUE_MAIN )
    {
        Ogre::Root::getSingleton().getRenderSystem()->clearFrameBuffer(Ogre::FBT_DEPTH);
    }
    
}

bool ODFrameListener::quit(const CEGUI::EventArgs &)
{
    requestExit();
    return true;
}

bool ODFrameListener::findWorldPositionFromMouse(const OIS::MouseEvent &arg, Ogre::Vector3& keeperHand3DPos, Ogre::Real height)
{
    // Setup the ray scene query, use CEGUI's mouse position
    CEGUI::Vector2<float> mousePos = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();// * mMouseScale;
    Ogre::Ray mouseRay = mCameraManager.getActiveCamera()->getCameraToViewportRay(mousePos.d_x / float(
            arg.state.width), mousePos.d_y / float(arg.state.height));


    Ogre::Plane groundPlane(Ogre::Vector3::UNIT_Z, height);


    std::pair<bool, Ogre::Real> p = mouseRay.intersects(groundPlane);
    if(p.first)
    {
        keeperHand3DPos = mouseRay.getPoint(p.second);
        return true;
    }

    return false;

}


//! \brief Picks the rendered wall height, including neutral earth on never-seen tiles.
bool ODFrameListener::findTilePositionFromMouse(const OIS::MouseEvent& arg, Ogre::Vector3& position)
{
    const CEGUI::Vector2f mouse = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    const Ogre::Ray ray = mCameraManager.getActiveCamera()->getCameraToViewportRay(
        mouse.d_x / arg.state.width, mouse.d_y / arg.state.height);
    const Ogre::RayTestResult ground = ray.intersects(Ogre::Plane(Ogre::Vector3::UNIT_Z, 0));
    if(!ground.first || ray.getDirection().z >= 0)
        return false;

    const int width = mGameMap->getMapSizeX();
    const int height = mGameMap->getMapSizeY();
    const Ogre::AxisAlignedBox mapBounds(-TILE_HALF_SIZE, -TILE_HALF_SIZE, 0,
        width - TILE_HALF_SIZE, height - TILE_HALF_SIZE, ray.getOrigin().z);
    const Ogre::RayTestResult entry = ray.intersects(mapBounds);
    if(!entry.first)
        return false;

    // Visit only tile columns crossed by the ray, using the rendered wall height.
    const Ogre::Vector3 start = ray.getPoint(entry.second + RAY_ENTRY_EPSILON);
    int x = std::max(0, std::min(width - 1, static_cast<int>(std::floor(start.x + TILE_HALF_SIZE))));
    int y = std::max(0, std::min(height - 1, static_cast<int>(std::floor(start.y + TILE_HALF_SIZE))));
    const int stepX = ray.getDirection().x > 0 ? 1 : -1;
    const int stepY = ray.getDirection().y > 0 ? 1 : -1;
    const float infinity = std::numeric_limits<float>::infinity();
    const float deltaX = ray.getDirection().x == 0 ? infinity : std::abs(1.0f / ray.getDirection().x);
    const float deltaY = ray.getDirection().y == 0 ? infinity : std::abs(1.0f / ray.getDirection().y);
    float nextX = ray.getDirection().x == 0 ? infinity :
        (x + stepX * TILE_HALF_SIZE - ray.getOrigin().x) / ray.getDirection().x;
    float nextY = ray.getDirection().y == 0 ? infinity :
        (y + stepY * TILE_HALF_SIZE - ray.getOrigin().y) / ray.getDirection().y;
    Ogre::SceneManager* scene = mRenderManager->getSceneManager();
    for(int visited = 0; visited < width + height + 1; ++visited)
    {
        Tile* tile = mGameMap->getTile(x, y);
        if(tile == nullptr)
            break;
        if(!tile->getEverVisible() || tile->isFullTile())
        {
            Ogre::MovableObject* wall = findTileWall(tile, scene);
            if(wall != nullptr)
            {
                const float top = wall->getWorldBoundingBox(true).getMaximum().z;
                const Ogre::RayTestResult hit = ray.intersects(Ogre::AxisAlignedBox(
                    x - TILE_HALF_SIZE, y - TILE_HALF_SIZE, 0, x + TILE_HALF_SIZE, y + TILE_HALF_SIZE, top));
                if(hit.first && hit.second <= ground.second)
                {
                    position = Ogre::Vector3(static_cast<float>(x), static_cast<float>(y), ray.getPoint(hit.second).z);
                    return true;
                }
            }
        }
        const float next = std::min(nextX, nextY);
        if(next > ground.second)
            break;
        if(nextX == next) { x += stepX; nextX += deltaX; }
        if(nextY == next) { y += stepY; nextY += deltaY; }
    }
    const Ogre::Vector3 floor = ray.getPoint(ground.second);
    if(mGameMap->getTile(Helper::round(floor.x), Helper::round(floor.y)) == nullptr)
        return false;
    position = floor;
    return true;
}

bool ODFrameListener::rayIntersectionGameMap(const OIS::MouseEvent &arg, Ogre::Vector3& keeperHand3DPos, DraggableTileContainer* draggableTileContainer)
{
    CEGUI::Vector2<float> mousePos = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();// * mMouseScale;
    Ogre::Ray mouseRay = mCameraManager.getActiveCamera()->getCameraToViewportRay(mousePos.d_x / float(
            arg.state.width), mousePos.d_y / float(arg.state.height));
    Ogre::AxisAlignedBox aab = draggableTileContainer->getAABB();
    
    std::pair<bool, Ogre::Real> p = mouseRay.intersects(aab);
    if(p.first)
    {
        keeperHand3DPos = mouseRay.getPoint(p.second);
        return true;
    }
    return false;
}

void ODFrameListener::printDebugInfo()
{
    std::stringstream infoSS;
    if (getModeManager()->getCurrentModeType() == ModeManager::GAME && mGameMap->getTurnNumber() == -1)
    {
        infoSS << Translation::tr("ui.waitingforplayers") << "\n";
    }
    if (mShowDebugInfo)
    {
        infoSS << "last FPS: " << mWindow->getStatistics().lastFPS;
        infoSS << "\naverage FPS: " <<  mWindow->getStatistics().avgFPS;
        infoSS << "\nbest FPS: " << mWindow->getStatistics().bestFPS;
        infoSS << "\nworse FPS: " << mWindow->getStatistics().worstFPS;       
        infoSS << "\ntriangleCount: " << mWindow->getStatistics().triangleCount;
        infoSS << "\nBatches: " << mWindow->getStatistics().batchCount;
        infoSS << "\nTurn number:  " << mGameMap->getTurnNumber();
        infoSS << "\nCursor:  " << mModeManager->getInputManager().mXPos << ", " << mModeManager->getInputManager().mYPos;
        if(ODClient::getSingleton().isConnected())
        {
            int32_t gameTime = ODClient::getSingleton().getGameTimeMillis() / 1000;
            int32_t seconds = gameTime % 60;
            gameTime /= 60;
            int32_t minutes = gameTime % 60;
            gameTime /= 60;
            infoSS << "\nElapsed time:  " << gameTime << ":" << minutes << ":" << seconds;
        }
    }

    TextRenderer::getSingleton().setText("DebugMessages", infoSS.str());
}

void ODFrameListener::initGameRenderer()
{
    mRenderManager->initGameRenderer(mGameMap.get());
}

void ODFrameListener::stopGameRenderer()
{
    mCreatureReactions->stopAll();
    mRoomAmbience->stopAll();
    mRenderManager->stopGameRenderer(mGameMap.get());
}

//! \brief Creates the native menu scene before dismissing the startup loading picture.
void ODFrameListener::createMainMenuScene()
{
    if(mIsMainMenuCreated)
        return;

    mIsMainMenuCreated = true;
    mCameraManager.setMainMenuProjection(true);
    mMainScene->resetMenu(mCameraManager, *mRenderManager);
    OD_LOG_INF("startup menu ready");
    LoadingScreen::presentStartup(1.0f);
    LoadingScreen::finishStartup();
}

void ODFrameListener::freeMainMenuScene()
{
    if(!mIsMainMenuCreated)
        return;

    mIsMainMenuCreated = false;
    mMainScene->freeMenu(mCameraManager, *mRenderManager);
    mCameraManager.setMainMenuProjection(false);
}

//! \brief Starts the configured outside-to-overview arrival using the active scene camera.
void ODFrameListener::startMainMenuFlight()
{
    if(!mIsMainMenuCreated)
        return;

    if(mMainScene->startFlight(mCameraManager))
        mMainScene->updateMenu(mCameraManager, *mRenderManager, 0.0f);
}

//! \brief Starts a named destination or return flight only while the native menu scene exists.
bool ODFrameListener::flyMainMenuTo(const std::string& place)
{
    return mIsMainMenuCreated && mMainScene->flyTo(mCameraManager, place);
}

//! \brief Returns the settled place without exposing scene ownership to application modes.
std::string ODFrameListener::getMainMenuPlace() const
{
    return mIsMainMenuCreated ? mMainScene->getCurrentPlace() : std::string();
}

//! \brief Reports whether the native menu camera is still following a configured path.
bool ODFrameListener::isMainMenuFlightActive() const
{
    return mIsMainMenuCreated && mMainScene->isFlightActive();
}

void ODFrameListener::updateMenuScene(Ogre::Real timeSinceLastFrame)
{
    if(!mIsMainMenuCreated)
        return;

    mMainScene->updateMenu(mCameraManager, *mRenderManager, timeSinceLastFrame);
}

void ODFrameListener::resetCamera(const Ogre::Vector3& position)
{
    mCameraManager.resetCamera(position);
}

void ODFrameListener::moveCamera(CameraManager::Direction direction, double aux)
{
    mCameraManager.move(direction, aux);
}

void ODFrameListener::setActiveCameraNearClipDistance(Ogre::Real value)
{
    mCameraManager.getActiveCamera()->setNearClipDistance(value);
}

Ogre::Real ODFrameListener::getActiveCameraNearClipDistance()
{
    return mCameraManager.getActiveCamera()->getNearClipDistance();
}

void ODFrameListener::setActiveCameraFarClipDistance(Ogre::Real value)
{
    mCameraManager.getActiveCamera()->setFarClipDistance(value);
}

Ogre::Real ODFrameListener::getActiveCameraFarClipDistance()
{
    return mCameraManager.getActiveCamera()->getFarClipDistance();
}

Ogre::Vector3 ODFrameListener::getCameraViewTarget()
{
    return mCameraManager.getCameraViewTarget();
}

void ODFrameListener::cameraFlyTo(const Ogre::Vector3& destination)
{
    mCameraManager.flyTo(destination);
}

void ODFrameListener::readMainScene(const std::string& fileName)
{
    OD_LOG_INF("Load main scene file: " + fileName);
    mMainScene->readSceneMenu(fileName);
}
