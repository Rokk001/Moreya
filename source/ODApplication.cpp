/*! \file   ODApplication.cpp
 *  \author Ogre team, andrewbuck, oln, StefanP.MUC
 *  \date   07 April 2011
 *  \brief  Class ODApplication containing everything to start the game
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

#include "ODApplication.h"

#include "entities/CreatureDefinition.h"

#include "network/ODServer.h"
#include "network/ODClient.h"
#include "network/ServerMode.h"
#ifdef OD_NET_HELPER_RELAY
#include "network/HelperRelayProcess.h"
#endif
#include "sound/MusicPlayer.h"
#include "sound/SoundEffectsManager.h"
#include "render/Gui.h"
#include "render/LoadingScreen.h"
#include "render/ODFrameListener.h"
#include "render/TextRenderer.h"
#include "render/RenderManager.h"
#include "utils/ConfigManager.h"
#include "utils/DisplayText.h"
#include "utils/LogManager.h"
#include "utils/LogSinkConsole.h"
#include "utils/LogSinkFile.h"
#include "utils/LogSinkOgre.h"
#include "utils/Random.h"
#include "utils/RaidSimulation.h"
#include "utils/ResourceManager.h"
#include "rooms/RoomPackages.h"
#include "utils/ContentPackages.h"
#include "utils/RunLevelTest.h"
#include "utils/Translation.h"

#include <OgreLogManager.h>
#include <OgreRenderWindow.h>
#include <OgreRoot.h>
#include <Overlay/OgreOverlaySystem.h>
#include <RTShaderSystem/OgreShaderExHardwareSkinning.h>
#include <RTShaderSystem/OgreShaderGenerator.h>
#if OGRE_VERSION > 0x10A00
#include <OgreMaterialManager.h>
#include <OgreSGTechniqueResolverListener.h>
#endif

#ifdef OD_USE_SFML_WINDOW
#include "modes/ModeManager.h"

#include <SFML/Window.hpp>
#include <SFML/OpenGL.hpp>
#include <SFML/Graphics.hpp>

#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
#include <wingdi.h>
#endif /* OGRE_PLATFORM == OGRE_PLATFORM_WIN32 */
#endif /* OD_USE_SFML_WINDOW */

#include <boost/filesystem.hpp>
#include <boost/program_options.hpp>

#include <chrono>
#include <iostream>
#include <optional>
#include <string>
#include <sstream>
#include <fstream>
#include <exception>
#include <pybind11/embed.h>

//! \brief True if the model file is in one of the resource groups (the check of CreatureDefinition::getMeshName).
static bool isModelInResources(const std::string& meshName)
{
    return Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(meshName);
}

//! \brief The existing folders of the loading pictures and of the fonts (materials/textures/loading and gui/fonts) in
//! the game data and in the content packages, the picture folders first.
static std::vector<std::string> getStartupLoadingFolders(const std::string& gameDataPath)
{
    std::vector<std::string> folders;
    static const char* const relativeFolders[] = {"materials/textures/loading", "gui/fonts"};
    for(const char* relative : relativeFolders)
    {
        for(const std::string& folder : ContentPackages::getDataFolders(gameDataPath + relative))
        {
            boost::system::error_code error;
            if(boost::filesystem::is_directory(folder, error))
                folders.push_back(folder);
        }
    }
    return folders;
}

//! \brief Catches the X button of the primary window while the game is still loading, before the frame listener exists.
//! The window is only hidden and kept: Ogre would otherwise destroy it together with the rendering context that the
//! rest of the loading and the shutdown need. The main loop then ends the game on the path of the quit button.
class StartupWindowCloseListener : public Ogre::WindowEventListener
{
public:
    StartupWindowCloseListener() :
        mCloseRequested(false)
    {
    }

    //! \brief Hides the window, remembers the request and returns false so that Ogre keeps the window.
    virtual bool windowClosing(Ogre::RenderWindow* renderWindow) override
    {
        mCloseRequested = true;
        renderWindow->setHidden(true);
        return false;
    }

    //! \brief True once the X button of the window has been pressed.
    bool isCloseRequested() const
    {
        return mCloseRequested;
    }

private:
    bool mCloseRequested;
};

//! \brief Reads the display name of a data table entry (item, equipment, potion, herb, creature skill) from the
//! language files; installed as the lookup function of DisplayText.
static bool lookupDisplayText(const std::string& key, std::string& text)
{
    if(!Translation::hasText(key))
        return false;

    text = Translation::tr(key);
    return true;
}

//! \brief Starts the game: resources, renderer, GUI, the text boxes (debug messages, pointer text, hand cooldown) and
//! the main loop, or one of the headless tools selected by the options.
void ODApplication::startGame(boost::program_options::variables_map& options)
{
    LogManager logMgr;
    Ogre::LogManager ogreLogManager;
    ogreLogManager.createLog("Ogre.log", true, false, false);
    logMgr.setLevel(LogMessageLevel::WARNING);

    logMgr.addSink(std::unique_ptr<LogSink>(new LogSinkConsole()));
    ResourceManager resMgr(options);   
    logMgr.addSink(std::unique_ptr<LogSink>(new LogSinkFile(resMgr.getLogFile())));

    logMgr.setLevel(resMgr.getLogLevel());
    // The room packages decide which packaged rooms are available; every mode (game, server, tools) needs them
    RoomPackages::discover(resMgr.getGameDataPath());
    // Without its content packages the game only tells that the content is missing (main shows the message) and quits
    ContentPackages::discover(resMgr.getGameDataPath());
    if(!ContentPackages::getMissingPackages().empty())
    {
        // The message of the missing content is shown in the language of the system when its package is there
        Translation::discover();
        Translation::setLanguage(Translation::chooseLanguage(std::string(), Translation::getSystemLanguage(),
            Translation::getLanguageCodes()));
        ContentPackages::setStartRefused(true);
        return;
    }
    // The language packages are content packages; every mode may show or send texts
    Translation::discover();
    // The names of the data tables (items, equipment, potions, herbs, creature skills) come from the language files
    DisplayText::setLookup(lookupDisplayText);

    try
    {
        if(!resMgr.getRaidSimLevel().empty())
        {
            boost::filesystem::path levelPath = boost::filesystem::absolute(boost::filesystem::path(resMgr.getRaidSimLevel()));
            RaidSimulation::setKeeperForce(resMgr.getRaidSimForce(), resMgr.getRaidSimForceLevel());
            RaidSimulation::setHandLimit(resMgr.getRaidSimHandLimit());
            RaidSimulation::setHandPlayer(resMgr.getRaidSimHandPlayer());
            RaidSimulation::setDifficulty(resMgr.getRaidSimDifficulty());
            RaidSimulation::setGoalPlayer(resMgr.getRaidSimGoalPlayer());
            RaidSimulation::run(levelPath.generic_string(), resMgr.getRunLevelSeconds(), resMgr.getRunLevelSeed(),
                resMgr.getRaidSimOut(), resMgr.getRaidSimKeeperAi());
        }
        else if(!resMgr.getRunLevel().empty())
        {
            boost::filesystem::path levelPath = boost::filesystem::absolute(boost::filesystem::path(resMgr.getRunLevel()));
            RunLevelTest::configure(levelPath.generic_string(), resMgr.getRunLevelSeconds(), resMgr.getRunLevelSeed(),
                resMgr.getRunLevelScenario());
            if(resMgr.getRunLevelSeconds() <= 0)
                RunLevelTest::fail(RunLevelTest::codeUsage, "usage error: --seconds must be greater than 0");
            else if(!boost::filesystem::exists(levelPath))
                RunLevelTest::fail(RunLevelTest::codeLoadError, "load error: level file not found");
            else
            {
                startClient();
                if(!RunLevelTest::isFinished())
                    RunLevelTest::fail(RunLevelTest::codeRunError, "run error: the game ended without a result");
            }
        }
        else if(resMgr.isServerMode())
            startServer();
        else
            startClient();
    }
    catch(const std::exception& error)
    {
        // Preserve the exception before the log manager is destroyed and main
        // displays its Windows error dialog.
        OD_LOG_ERR("Unhandled exception: " + std::string(error.what()));
        throw;
    }
}

void ODApplication::startServer()
{
    ResourceManager& resMgr = ResourceManager::getSingleton();

    OD_LOG_INF("Initializing");

    Random::initialize();
    ConfigManager configManager(resMgr.getConfigPath(), "", resMgr.getSoundPath());
    OD_LOG_INF("Launching server");

    const std::string& creator = resMgr.getServerModeCreator();

    ODServer server;
    if(!server.startServer(creator, resMgr.getServerModeLevel(), ServerMode::ModeGameMultiPlayer, !creator.empty()))
    {
        OD_LOG_ERR("Could not start server !!!");
        return;
    }

    if(!server.waitEndGame())
    {
        OD_LOG_ERR("Could not wait for end of game !!!");
        return;
    }

    OD_LOG_INF("Stopping server...");
    server.stopServer();
}

namespace
{
//! \brief Debug option --menu-test: true once the main menu has been shown for the requested time.
//! \param start the time the main loop started
//! \param seconds the requested display time; 0 means the option is not used
//! \return true if seconds is greater than 0 and that many seconds passed since start
bool menuTestElapsed(const std::chrono::steady_clock::time_point& start, int32_t seconds)
{
    return (seconds > 0) && (std::chrono::steady_clock::now() - start >= std::chrono::seconds(seconds));
}
}

//! \brief Releases visual owners before RTSS and leaves the primary window alive for Ogre resource teardown.
//! Cleans up RTSS in the same order when loading or rendering throws.
//! With OD_NET_HELPER_RELAY and --net-helper it runs the relay helper process for the whole session.
void ODApplication::startClient()
{
    ResourceManager& resMgr = ResourceManager::getSingleton();
    {
        //NOTE: This prevents a segmentation fault from OpenGL on exit.
        //Creating the object sets up an OpenAL context using a static object
        //contained in a function. If this is done after initialising Ogre::Root
        //the application segfaults on exit for some reason.
        sf::Music m;
    }
    Random::initialize();
    //NOTE: The order of initialisation of the different "manager" classes is important,
    //as many of them depend on each other.
    OD_LOG_INF("Creating OGRE::Root instance; Plugins path: " + resMgr.getPluginsPath());

    // N.B: We don't use any ogre.cfg file, hence setting the file path value to "".
    Ogre::Root ogreRoot(resMgr.getPluginsPath(), "");

    ConfigManager configManager(resMgr.getConfigPath(), resMgr.getUserCfgFile(),
        resMgr.getSoundPath());
    // The saved language, else the system language on the first start, else English (localization plan R2.2, R2.3)
    Translation::setLanguage(Translation::chooseLanguage(configManager.getGameValue(Config::LANGUAGE, std::string(),
        false), Translation::getSystemLanguage(), Translation::getLanguageCodes()));

    if (!configManager.initVideoConfig(ogreRoot))
        return;

    // Needed for the TextRenderer and the Render Manager
    Ogre::OverlaySystem overlaySystem;

    const std::string windowTitle = "Moreya " + VERSION;

    OD_LOG_INF("Creating window...");

    const unsigned int MIN_WIDTH = 800;
    // MenuMain.layout stacks its seven buttons around the vertical centre, from
    // {0.5,-240} down to {0.5,320}, inside a root window inset by 10px top and bottom.
    // The last one ("Quit") therefore only fits when 0.5*(h-20)+320 <= h-20, i.e. from
    // 660px up. Anything shorter silently clips the bottom of the menu.
    const unsigned int MIN_HEIGHT = 660;

    // Get width/height values from config
    unsigned int w = MIN_WIDTH;
    unsigned int h = MIN_HEIGHT;
    {
        std::string videoMode = configManager.getVideoValue(Config::VIDEO_MODE, "800 x 600", false);
        std::stringstream ss(videoMode);
        // Ignore the x in the middle
        char ignore;
        ss >> w >> ignore >> h;

        w = std::max(w, MIN_WIDTH);
        h = std::max(h, MIN_HEIGHT);
    }



    
    // Ogre owns the hidden native window in both event paths, including fullscreen.
    ogreRoot.initialise(false);
    Ogre::NameValuePairList misc = ogreRoot.getRenderSystem()->getRenderWindowDescription().miscParams;
    misc["hidden"] = "true";
#ifdef OD_USE_SFML_WINDOW
    // Keep the SFML path's existing multisampling and invalid-fullscreen fallback.
    misc["FSAA"] = "2";
    const bool fullscreen = configManager.getVideoValue(Config::FULL_SCREEN, "No", false) == "Yes" && sf::VideoMode({w, h}).isValid();
#else
    const bool fullscreen = configManager.getVideoValue(Config::FULL_SCREEN, "No", false) == "Yes";
    // The X button must reach ODFrameListener::windowClosed(), otherwise the game runs on without a window
    ODFrameListener::addWindowEventProcedure(misc);
#endif
    OD_LOG_INF("Creating window: with resolution " + Helper::toString(w) + " " + Helper::toString(h));
    Ogre::RenderWindow* renderWindow = ogreRoot.createRenderWindow(windowTitle, w, h,
        fullscreen, &misc);
    Ogre::WindowEventUtilities::_addRenderWindow(renderWindow);
    // The loading screen pumps the window messages; the X button must not destroy the window while the game loads
    StartupWindowCloseListener startupCloseListener;
    Ogre::WindowEventUtilities::addWindowEventListener(renderWindow, &startupCloseListener);

    // The loading picture and its existing text font precede the first draw.
    // Both folders may lie in the game data or in a content package (the loading pictures and the own fonts)
    const std::vector<std::string> startupFolders = getStartupLoadingFolders(resMgr.getGameDataPath());
    for(const std::string& folder : startupFolders)
        Ogre::ResourceGroupManager::getSingleton().addResourceLocation(folder, "FileSystem", "StartupLoading");
    LoadingScreen startupLoading(*renderWindow, overlaySystem);
    // The startup font is loaded; the location must not stay in the group, because initialiseAllResourceGroups()
    // would otherwise parse ogrefonts.fontdef there and create the game fonts (Fonts/MedievalSharp) in a group that
    // is destroyed after startup, before RTSS has a technique for their materials.
    for(const std::string& folder : startupFolders)
    {
        if(folder.find("gui/fonts") != std::string::npos)
            Ogre::ResourceGroupManager::getSingleton().removeResourceLocation(folder, "StartupLoading");
    }
#ifdef OD_USE_SFML_WINDOW
    // Attach event handling after the picture exists; SFML never creates a visible blank window.
    sf::WindowHandle nativeHandle;
    renderWindow->getCustomAttribute("WINDOW", &nativeHandle);
    sf::WindowBase sfmlWindow(nativeHandle);
    sfmlWindow.setMouseCursorVisible(false);
#endif
    // The window was created with "hidden"; Ogre's setVisible() does not undo that on Win32
    // (it is a no-op there), only setHidden(false) shows the window.
    renderWindow->setHidden(false);
    renderWindow->setVisible(true);
    LoadingScreen::presentStartup(LoadingScreen::startupFraction(1.0f));
    OD_LOG_INF("window shown");

    //NOTE: This is currently done here as it has to be done after initialising mRoot,
    // but before running initialiseAllResourceGroups()
    resMgr.setupOgreResources(ogreRoot.getRenderSystem()->getNativeShadingLanguageVersion());
    LoadingScreen::presentStartup(LoadingScreen::startupFraction(2.0f));

    // Setup Icon (On Windows)
    // NOTE: On linux at least, the icon is usually handled through desktop files.
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
#define IDI_ICON1 1 // See dist/icon.rc to know the resource number.
    HWND hwnd;
    renderWindow->getCustomAttribute("WINDOW", static_cast<void*>(&hwnd));
    HINSTANCE hInst = static_cast<HINSTANCE>(GetModuleHandle(nullptr));
    SetClassLongPtr(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(LoadIcon(hInst, MAKEINTRESOURCE(IDI_ICON1))));
#endif

    //Initialise RTshader system
    // IMPORTANT: This needs to be initialized BEFORE the resource groups.
    // eg: Ogre::ResourceGroupManager::getSingletonPtr()->initialiseAllResourceGroups();
    // but after the render window, eg: mRoot->initialise();
    // This advice was taken from here:
    // http://www.ogre3d.org/forums/viewtopic.php?p=487445#p487445
    if (!Ogre::RTShader::ShaderGenerator::initialize())
    {
        OD_LOG_ERR("FATAL:"
                "Failed to initialize the Real Time Shader System, exiting");
        return;
    }
#if OGRE_VERSION > 0x10A00
    OgreBites::SGTechniqueResolverListener* sgListener = new OgreBites::SGTechniqueResolverListener(Ogre::RTShader::ShaderGenerator::getSingletonPtr());
    Ogre::MaterialManager::getSingleton().addListener(sgListener);
#endif

    std::exception_ptr clientError;
    // Keep the GL context and shader generator alive until every visual owner is released.
    try
    {
        LoadingScreen::beginGroupProgress(LoadingScreen::startupFraction(2.0f), LoadingScreen::startupFraction(3.0f));
        Ogre::ResourceGroupManager::getSingletonPtr()->initialiseAllResourceGroups();
        LoadingScreen::presentStartup(LoadingScreen::startupFraction(3.0f));
        // A creature type with a fallback model (FallbackMeshName) shows it while its own model is not delivered
        CreatureDefinition::setMeshExistsCheck(std::function<bool(const std::string&)>(isModelInResources));

        MusicPlayer musicPlayer(resMgr.getMusicPath(), resMgr.listAllMusicFiles());
        // The menu track already plays on the start-up screen and goes on into the main menu without restarting
        musicPlayer.play(configManager.getMainMenuMusic());
        SoundEffectsManager soundEffectsManager;
        LoadingScreen::presentStartup(LoadingScreen::startupFraction(4.0f));

        // Keep Python alive across game-mode changes; consoles own only their game state.
        pybind11::scoped_interpreter pythonInterpreter;
        pybind11::gil_scoped_release pythonMainThreadRelease;
        LoadingScreen::presentStartup(LoadingScreen::startupFraction(5.0f));

#ifdef OD_NET_HELPER_RELAY
        // Lobby multiplayer through the relay helper (the design document NETWORK-TRANSPORT.md of the content repository). It is set up before the
        // server and the client, whose connections it carries; the handshake finishes in the background.
        HelperRelayProcess helperRelay;
        if(!resMgr.getNetHelperPath().empty() && helperRelay.start(resMgr.getNetHelperPath(), std::vector<std::string>()))
            HelperRelayProcess::setActive(&helperRelay);
#endif
        ODServer server;
        ODClient client;

        RenderManager renderManager(&overlaySystem);

        Ogre::MaterialManager::getSingleton().setActiveScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
        Gui gui(&soundEffectsManager, resMgr.getCeguiLogFile(), *renderWindow);
        LoadingScreen::presentStartup(LoadingScreen::startupFraction(6.0f));
        TextRenderer textRenderer;
        textRenderer.addTextBox("DebugMessages", ODApplication::MOTD.c_str(), 840,
                                    30, 50, 70, Ogre::ColourValue::Green);
        textRenderer.addTextBox(ODApplication::POINTER_INFO_STRING, "",
                                    0, 0, 200, 50, Ogre::ColourValue::White);
        // The hand cooldown of a campaign level, shown next to the hand (HL2)
        textRenderer.addTextBox(ODApplication::HAND_COOLDOWN_STRING, "",
                                    0, 0, 200, 50, Ogre::ColourValue(1.0f, 0.8f, 0.4f));

        ODFrameListener frameListener(ContentPackages::resolveFile(resMgr.getConfigPath() + "mainmenuscene.cfg"),
            renderWindow, &overlaySystem, &gui);

        ogreRoot.addFrameListener(&frameListener);

        // Automated level load test: the main menu starts this level as soon as it opens
        if(RunLevelTest::isActive())
            frameListener.setPendingRestartLevel(RunLevelTest::getLevelFile());

        // Automated main menu test: the menu opens as usual and the game exits after the requested seconds
        const int32_t menuTestSeconds = resMgr.getMenuTestSeconds();
        const std::chrono::steady_clock::time_point menuTestStart = std::chrono::steady_clock::now();
        uint32_t menuTestFrames = 0;

#ifdef OD_USE_SFML_WINDOW
        bool running = true;
        while(running)
        {
            while (const std::optional<sf::Event> event = sfmlWindow.pollEvent()) {
                if (event->is<sf::Event::Closed>())
                {
                    // The X button: stop at once. The render window may already be destroyed by its own close handling
                    // while the events are polled, so no further frame is rendered (decision 841).
                    frameListener.requestExit();
                    running = false;
                    break;
                }
                else
                {
                    const sf::Event::Resized* resized = event->getIf<sf::Event::Resized>();
                    if (resized != nullptr)
                    {
                        renderWindow->resize(resized->size.x, resized->size.y);
                        frameListener.windowResized(renderWindow);
                    }
                    frameListener.getModeManager()->getInputManager().handleSFMLEvent(*event);
                }
            }
            if(RunLevelTest::isFinished())
                frameListener.requestExit();
            // The X button was pressed while the game was still loading
            if(startupCloseListener.isCloseRequested())
                frameListener.requestExit();
            if(menuTestElapsed(menuTestStart, menuTestSeconds))
                frameListener.requestExit();
            // The window close handler of the frame listener also requests the exit and drops the mode manager: a frame
            // rendered after that would use it, so the loop ends here and the shutdown below runs
            if(!running || frameListener.isExitRequested())
                break;
            // If renderOneFrame returns false, it indicates that an exit has been requested
            running = ogreRoot.renderOneFrame();
#ifdef OD_NET_HELPER_RELAY
            // Lobby answers of the helper reach the menus on the render thread; nothing here waits for the pipe
            helperRelay.dispatchLobbyEvents();
#endif
            ++menuTestFrames;
            RunLevelTest::onFrameRendered(*renderWindow);
        }
#else /* OD_USE_SFML_WINDOW */
        // NOTE: Ogre::Root::startRendering() does not pump window events (Ogre::Bites does
        // that for applications built on its context, which we are not). Without a message
        // pump, ConfigureNotify never arrives, so windowResized() would only ever run once
        // at startup and CEGUI's display size and OIS' clipping rectangle would go stale as
        // soon as the window is resized. Drive the loop ourselves and pump every frame.
        while (true)
        {
            Ogre::WindowEventUtilities::messagePump();

            if(RunLevelTest::isFinished())
                frameListener.requestExit();
            // The X button was pressed while the game was still loading
            if(startupCloseListener.isCloseRequested())
                frameListener.requestExit();
            if(menuTestElapsed(menuTestStart, menuTestSeconds))
                frameListener.requestExit();

            // Closing the window destroys the mode manager from within the pump above, so
            // bail out here rather than rendering a frame that would still use it.
            if (frameListener.isExitRequested())
                break;

            // renderOneFrame() returns false once an exit has been requested.
            if (!ogreRoot.renderOneFrame())
                break;
#ifdef OD_NET_HELPER_RELAY
            // Lobby answers of the helper reach the menus on the render thread; nothing here waits for the pipe
            helperRelay.dispatchLobbyEvents();
#endif
            ++menuTestFrames;
            RunLevelTest::onFrameRendered(*renderWindow);
        }
#endif /* OD_USE_SFML_WINDOW */

        if(menuTestSeconds > 0)
            std::cout << "MENUTEST frames=" << menuTestFrames << std::endl;

        LoadingScreen::finishStartup();
        OD_LOG_INF("Disconnecting client...");
        client.disconnect();
        OD_LOG_INF("Stopping server...");
        server.stopServer();
#ifdef OD_NET_HELPER_RELAY
        HelperRelayProcess::setActive(nullptr);
        helperRelay.stop(HelperRelayProcess::DEFAULT_STOP_TIMEOUT_MS);
#endif
        ogreRoot.removeFrameListener(&frameListener);
        frameListener.prepareRenderWindowShutdown();
    }
    catch(...)
    {
        clientError = std::current_exception();
    }
    Ogre::WindowEventUtilities::removeWindowEventListener(renderWindow, &startupCloseListener);
#if OGRE_VERSION > 0x10A00
    Ogre::MaterialManager::getSingleton().removeListener(sgListener);
    delete sgListener;
#endif
    // RenderManager registers CreatureShadowCaster in static arrays of OgreRTShaderSystem.dll. Release
    // those references while Root still owns the material and GPU program managers: left alone, the
    // DLL's exit-time destructors free the material after Root and the process ends with 0xC0000005.
    const Ogre::MaterialPtr noMaterial;
    for(Ogre::RTShader::SkinningType skinningType : {Ogre::RTShader::ST_LINEAR, Ogre::RTShader::ST_DUAL_QUATERNION})
    {
        Ogre::RTShader::HardwareSkinningFactory::setCustomShadowCasterMaterials(skinningType,
            noMaterial, noMaterial, noMaterial, noMaterial);
        Ogre::RTShader::HardwareSkinningFactory::setCustomShadowReceiverMaterials(skinningType,
            noMaterial, noMaterial, noMaterial, noMaterial);
    }
    Ogre::RTShader::ShaderGenerator::destroy();
    // Ogre's primary window owns the context needed to unload meshes, buffers and textures.
    // Root must release those resources before it destroys the primary window during shutdown.
    if(clientError)
        std::rethrow_exception(clientError);
}

//TODO: find some better places for some of these
double ODApplication::turnsPerSecond = 1.4;
#ifdef OD_VERSION
const std::string ODApplication::VERSION = OD_VERSION;
#else
const std::string ODApplication::VERSION = "0.7.4";
#endif
const std::string ODApplication::VERSIONSTRING = "OpenDungeons_Version:" + VERSION;
// The overlay font has no glyph for a tab, which showed as a box; spaces separate the two parts.
std::string ODApplication::MOTD = "Welcome to Moreya   Version:  " + VERSION;
const std::string ODApplication::POINTER_INFO_STRING = "pointerInfo";
const std::string ODApplication::HAND_COOLDOWN_STRING = "handCooldown";
