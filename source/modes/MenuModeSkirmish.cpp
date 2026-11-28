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

#include "modes/MenuModeSkirmish.h"

#include "utils/Helper.h"
#include "utils/Translation.h"
#include "render/Gui.h"
#include "modes/ModeManager.h"
#include "sound/MusicPlayer.h"
#include "gamemap/GameMap.h"
#include "render/ODFrameListener.h"
#include "network/ODServer.h"
#include "network/ODClient.h"
#include "network/ServerMode.h"
#include "utils/LogManager.h"
#include "gamemap/MapHandler.h"
#include "utils/ConfigManager.h"
#include "utils/ResourceManager.h"
#include "game/SandboxProgress.h"
#include "gamemap/LevelPreview.h"

#include <CEGUI/CEGUI.h>
#include "boost/filesystem.hpp"

#include <algorithm>
#include <map>
#include <set>

bool MenuModeSkirmish::sStartWithSandboxLevels = false;

//! \brief The index of the level type listing the sandbox levels
static const size_t LEVEL_TYPE_SANDBOX = 4;

//! \brief The CEGUI texture and image that hold the map preview of the selected level
static const std::string MAP_PREVIEW_TEXTURE = "SkirmishMapPreviewTexture";
static const std::string MAP_PREVIEW_IMAGE = "SkirmishMapPreviewImage";

//! \brief Orders two level files by their file name, whatever the folder
static bool compareLevelFileNames(const std::string& first, const std::string& second)
{
    return boost::filesystem::path(first).filename().string() < boost::filesystem::path(second).filename().string();
}

//! \brief The colour of a seat colour id as the game draws the seats (config/global.cfg, [SeatColors])
static Ogre::ColourValue seatColourFromConfig(const std::string& colourId)
{
    return ConfigManager::getSingleton().getColorFromId(colourId);
}

//! \brief Writes the texts of the items of the Level type combo box in the chosen language. The items are found by
//! their id, so that the selection stays when the language changes.
static void translateLevelTypeItems(CEGUI::Combobox* levelTypeCb)
{
    for(size_t i = 0; i < levelTypeCb->getItemCount(); ++i)
    {
        CEGUI::ListboxItem* item = levelTypeCb->getListboxItemFromIndex(i);
        std::string key;
        switch(item->getID())
        {
            case 0: key = "mode.menu.type.official_skirmish"; break;
            case 1: key = "mode.menu.type.official_multiplayer"; break;
            case 2: key = "mode.menu.type.custom_skirmish"; break;
            case 3: key = "mode.menu.type.custom_multiplayer"; break;
            default: key = "mode.menu.type.sandbox"; break;
        }
        item->setText(Gui::trCegui(key));
        if(item->isSelected())
            levelTypeCb->setText(item->getText());
    }
    levelTypeCb->invalidate();
}

MenuModeSkirmish::MenuModeSkirmish(ModeManager* modeManager):
    AbstractApplicationMode(modeManager, ModeManager::MENU_SKIRMISH)
{
    CEGUI::Window* window = modeManager->getGui().getGuiSheet(Gui::guiSheet::skirmishMenu);

    // Fills the Level type combo box with the available level types.
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(window->getChild(Gui::SKM_LIST_LEVEL_TYPES));
    levelTypeCb->resetList();

    CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.official_skirmish"), 0);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.official_multiplayer"), 1);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.custom_skirmish"), 2);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.custom_multiplayer"), 3);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.sandbox"), static_cast<uint32_t>(LEVEL_TYPE_SANDBOX));
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    translateLevelTypeItems(levelTypeCb);

    addEventConnection(
        window->getChild(Gui::SKM_BUTTON_LAUNCH)->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeSkirmish::launchSelectedButtonPressed, this)
        )
    );
    addEventConnection(
        window->getChild(Gui::SKM_LIST_LEVELS)->subscribeEvent(
            CEGUI::Listbox::EventMouseDoubleClick,
            CEGUI::Event::Subscriber(&MenuModeSkirmish::launchSelectedButtonPressed, this)
        )
    );
    addEventConnection(
        window->getChild(Gui::SKM_LIST_LEVELS)->subscribeEvent(
            CEGUI::Listbox::EventMouseClick,
            CEGUI::Event::Subscriber(&MenuModeSkirmish::updateDescription, this)
        )
    );
    // Every change of the selected level, by mouse or keyboard, shows the map of the newly selected level
    addEventConnection(
        window->getChild(Gui::SKM_LIST_LEVELS)->subscribeEvent(
            CEGUI::Listbox::EventSelectionChanged,
            CEGUI::Event::Subscriber(&MenuModeSkirmish::updateMapPreview, this)
        )
    );
    addEventConnection(
        window->getChild(Gui::SKM_BUTTON_BACK)->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&AbstractApplicationMode::goBack,
                                     static_cast<AbstractApplicationMode*>(this))
        )
    );
    addEventConnection(
        window->getChild("LevelWindowFrame")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&AbstractApplicationMode::goBack,
                                     static_cast<AbstractApplicationMode*>(this))
        )
    );

    addEventConnection(
        window->getChild(Gui::SKM_LIST_LEVEL_TYPES)->subscribeEvent(
            CEGUI::Combobox::EventListSelectionAccepted,
            CEGUI::Event::Subscriber(&MenuModeSkirmish::updateFilesList, this)
        )
    );
}

void MenuModeSkirmish::activate()
{
    // Loads the corresponding Gui sheet.
    getModeManager().getGui().loadGuiSheet(Gui::guiSheet::skirmishMenu);

    giveFocus();

    // Play the main menu music
    MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());

    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    gameMap->clearAll();
    gameMap->setGamePaused(true);

    // Select skirmish
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(getModeManager().getGui().
                                       getGuiSheet(Gui::skirmishMenu)->getChild(Gui::SKM_LIST_LEVEL_TYPES));
    translateLevelTypeItems(levelTypeCb);
    if(sStartWithSandboxLevels)
        levelTypeCb->setItemSelectState(LEVEL_TYPE_SANDBOX, true);
    else
        levelTypeCb->setItemSelectState(static_cast<size_t>(0), true);

    sStartWithSandboxLevels = false;
    updateFilesList();

    // Set the player name if valid. (Will use the defaut one if not.)
    ConfigManager& config = ConfigManager::getSingleton();
    std::string nickname = config.getGameValue(Config::NICKNAME, std::string(), false);
    if (!nickname.empty())
        ODFrameListener::getSingleton().getClientGameMap()->setLocalPlayerNick(nickname);
}

//! \brief Lists the levels of the selected level type, with both level extensions.
bool MenuModeSkirmish::updateFilesList(const CEGUI::EventArgs&)
{
    CEGUI::Window* window = getModeManager().getGui().getGuiSheet(Gui::guiSheet::skirmishMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(window->getChild(Gui::SKM_LIST_LEVELS));

    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(window->getChild(Gui::SKM_LIST_LEVEL_TYPES));

    CEGUI::Window* loadText = window->getChild(Gui::SKM_TEXT_LOADING);
    loadText->setText("");
    mFilesList.clear();
    mDescriptionList.clear();
    levelSelectList->resetList();

    std::string levelPath;
    std::vector<std::string> levelFiles;
    size_t selection = levelTypeCb->getItemIndex(levelTypeCb->getSelectedItem());
    switch (selection)
    {
        default:
        case 0:
            levelPath = ResourceManager::getSingleton().getGameLevelPathSkirmish();
            break;
        case 1:
            levelPath = ResourceManager::getSingleton().getGameLevelPathMultiplayer();
            break;
        case 2:
            levelPath = ResourceManager::getSingleton().getUserLevelPathSkirmish();
            break;
        case 3:
            levelPath = ResourceManager::getSingleton().getUserLevelPathMultiplayer();
            break;
        case LEVEL_TYPE_SANDBOX:
            levelPath = ResourceManager::getSingleton().getGameLevelPathSkirmish();
            MapHandler::fillLevelFilesList(ResourceManager::getSingleton().getUserLevelPathSkirmish(), levelFiles);
            break;
    }

    // Both extensions: the shipped .level files and the .mmap maps of the editor (older own maps are .level files)
    MapHandler::fillLevelFilesList(levelPath, levelFiles);

    // The realms of the sandbox are listed in the order of their file names
    // A realm is open once the realm before it (the one that names it as its next realm) is complete
    std::map<std::string, std::string> realmPredecessors;
    std::set<std::string> completedRealms;
    if(selection == LEVEL_TYPE_SANDBOX)
    {
        std::sort(levelFiles.begin(), levelFiles.end(), compareLevelFileNames);
        completedRealms = SandboxProgress::loadCompleted();
        for (uint32_t n = 0; n < levelFiles.size(); ++n)
        {
            LevelInfo realmInfo;
            if(MapHandler::getMapInfo(levelFiles[n], realmInfo) && !realmInfo.mSandboxRealm.empty() &&
               !realmInfo.mSandboxNext.empty())
            {
                realmPredecessors[SandboxProgress::getLevelStem(realmInfo.mSandboxNext)] = realmInfo.mSandboxRealm;
            }
        }
    }

    for (uint32_t n = 0; n < levelFiles.size(); ++n)
    {
        std::string filename = levelFiles[n];

        LevelInfo levelInfo;
        std::string mapName;
        std::string mapDescription;
        bool isLocked = false;
        if(MapHandler::getMapInfo(filename, levelInfo))
        {
            mapName = levelInfo.mLevelName;
            mapDescription = levelInfo.mLevelDescription;

            // Sandbox levels are only listed with the sandbox levels
            if(levelInfo.mIsSandbox != (selection == LEVEL_TYPE_SANDBOX))
                continue;

            std::map<std::string, std::string>::const_iterator predecessor = realmPredecessors.find(levelInfo.mSandboxRealm);
            if(!levelInfo.mSandboxRealm.empty() && (predecessor != realmPredecessors.end()) &&
               (completedRealms.find(predecessor->second) == completedRealms.end()))
            {
                isLocked = true;
                mapName = Translation::tr("mode.menu.skirmish.locked", {{"name", mapName}});
                mapDescription = Translation::tr("mode.menu.skirmish.locked_description");
            }
        }
        else
        {
            if(selection == LEVEL_TYPE_SANDBOX)
                continue;

            mapName = Translation::tr("mode.menu.invalid_map");
            mapDescription = Translation::tr("mode.menu.invalid_map");
        }

        uint32_t id = static_cast<uint32_t>(mFilesList.size());
        mFilesList.push_back(filename);
        mDescriptionList.push_back(mapDescription);
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(mapName);
        item->setID(id);
        item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
        item->setDisabled(isLocked);
        levelSelectList->addItem(item);
    }

    updateDescription();
    // The new list has no selection yet, so the preview of the previous list is hidden
    updateMapPreview();
    return true;
}

//! \brief Starts the selected level as a single player game; a changed shipped level is rejected with a message.
bool MenuModeSkirmish::launchSelectedButtonPressed(const CEGUI::EventArgs&)
{
    CEGUI::Window* mainWin = getModeManager().getGui().getGuiSheet(Gui::skirmishMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mainWin->getChild(Gui::SKM_LIST_LEVELS));

    if(levelSelectList->getSelectedCount() == 0)
    {
        mainWin->getChild(Gui::SKM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.select_level_first"));
        return true;
    }

    mainWin->getChild(Gui::SKM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.loading"));

    CEGUI::ListboxItem* selItem = levelSelectList->getFirstSelectedItem();
    int id = selItem->getID();

    const std::string& level = mFilesList[id];
    // A changed shipped level is rejected with its reason (the server start checks it again)
    std::string rejection;
    if(!MapHandler::checkOfficialLevel(level, false, rejection))
    {
        mainWin->getChild(Gui::SKM_TEXT_LOADING)->setText(Gui::toCeguiText(Translation::resolve(rejection)));
        return true;
    }
    // In single player mode, we act as a server
    const std::string& nickname = ODFrameListener::getSingleton().getClientGameMap()->getLocalPlayerNick();
    CEGUI::ToggleButton* relationshipsCheckbox = static_cast<CEGUI::ToggleButton*>(
        mainWin->getChild(Gui::SKM_CHECK_RELATIONSHIPS));
    if(!ODServer::getSingleton().startServer(nickname, level, ServerMode::ModeGameSinglePlayer, false,
        relationshipsCheckbox->isSelected()))
    {
        OD_LOG_ERR("Could not start server for single player game !!!");
        mainWin->getChild(Gui::SKM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.skirmish.server_failed"));
        return true;
    }

    int port = ODServer::getSingleton().getNetworkPort();
    uint32_t timeout = ConfigManager::getSingleton().getClientConnectionTimeout();
    std::string replayFilename = ResourceManager::getSingleton().getReplayDataPath()
        + ResourceManager::getSingleton().buildReplayFilename();
    if(!ODClient::getSingleton().connect("localhost", port, timeout, replayFilename))
    {
        OD_LOG_ERR("Could not connect to server for single player game !!!");
        mainWin->getChild(Gui::SKM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.connect_failed"));
        return true;
    }
    return true;
}

bool MenuModeSkirmish::updateDescription(const CEGUI::EventArgs&)
{
    // Get the level corresponding id
    CEGUI::Window* mainWin = getModeManager().getGui().getGuiSheet(Gui::skirmishMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mainWin->getChild(Gui::SKM_LIST_LEVELS));

    CEGUI::Window* descTxt = mainWin->getChild("LevelWindowFrame/MapDescriptionText");

    if(levelSelectList->getSelectedCount() == 0)
    {
        descTxt->setText("");
        return true;
    }

    getModeManager().getGui().playButtonClickSound();

    CEGUI::ListboxItem* selItem = levelSelectList->getFirstSelectedItem();
    int id = selItem->getID();

    std::string description = mDescriptionList[id];
    descTxt->setText(reinterpret_cast<const CEGUI::utf8*>(description.c_str()));

    return true;
}

//! \brief Draws the map of the selected level file in the minimap colours into the preview window, or hides the
//! window when no level is selected or its tiles cannot be read.
bool MenuModeSkirmish::updateMapPreview(const CEGUI::EventArgs&)
{
    CEGUI::Window* mainWin = getModeManager().getGui().getGuiSheet(Gui::skirmishMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mainWin->getChild(Gui::SKM_LIST_LEVELS));
    CEGUI::Window* previewWindow = mainWin->getChild(Gui::SKM_MAP_PREVIEW);

    std::string fileName;
    CEGUI::ListboxItem* selItem = levelSelectList->getFirstSelectedItem();
    if((selItem != nullptr) && (selItem->getID() < mFilesList.size()))
        fileName = mFilesList[selItem->getID()];

    // The same level stays shown as it is
    if((fileName == mPreviewFile) && (previewWindow->isVisible() == !fileName.empty()))
        return true;

    mPreviewFile.clear();
    LevelPreview preview;
    if(fileName.empty() || !preview.loadFromFile(fileName))
    {
        if(!fileName.empty())
            OD_LOG_WRN("No map preview, the tiles of the level could not be read: " + fileName);
        previewWindow->hide();
        return true;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    preview.getPictureSize(width, height);
    std::vector<uint8_t> pixels;
    LevelPreview::SeatColourFunction seatColour = seatColourFromConfig;
    preview.drawPicture(width, height, seatColour, pixels);

    // One texture and one image are reused for every level; loading new pixels also sets the new size
    CEGUI::Renderer* renderer = CEGUI::System::getSingleton().getRenderer();
    CEGUI::Texture& texture = renderer->isTextureDefined(MAP_PREVIEW_TEXTURE) ?
        renderer->getTexture(MAP_PREVIEW_TEXTURE) : renderer->createTexture(MAP_PREVIEW_TEXTURE);
    texture.loadFromMemory(pixels.data(), CEGUI::Sizef(static_cast<float>(width), static_cast<float>(height)),
        CEGUI::Texture::PF_RGBA);

    CEGUI::ImageManager& images = CEGUI::ImageManager::getSingleton();
    CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(images.isDefined(MAP_PREVIEW_IMAGE) ?
        images.get(MAP_PREVIEW_IMAGE) : images.create("BasicImage", MAP_PREVIEW_IMAGE));
    image.setTexture(&texture);
    image.setArea(CEGUI::Rectf(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)));

    // The window keeps the shape of the map inside the free area
    previewWindow->setAspectRatio(static_cast<float>(width) / static_cast<float>(height));
    previewWindow->setProperty("Image", MAP_PREVIEW_IMAGE);
    previewWindow->show();
    previewWindow->invalidate();
    mPreviewFile = fileName;
    return true;
}
