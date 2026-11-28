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

#include "modes/MenuModeMultiplayerServer.h"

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

#include <CEGUI/CEGUI.h>
#include <boost/filesystem.hpp>
#include <boost/locale.hpp>

const std::string MPM_LIST_LEVEL_TYPES = "LevelWindowFrame/LevelTypeSelect";

//! \brief Writes the texts of the items of the Level type combo box in the chosen language. The items are found by
//! their id, so that the selection stays when the language changes.
static void translateLevelTypeItems(CEGUI::Combobox* levelTypeCb)
{
    for(size_t i = 0; i < levelTypeCb->getItemCount(); ++i)
    {
        CEGUI::ListboxItem* item = levelTypeCb->getListboxItemFromIndex(i);
        item->setText(Gui::trCegui(item->getID() == 0 ? "mode.menu.type.official_multiplayer" :
            "mode.menu.type.custom_multiplayer"));
        if(item->isSelected())
            levelTypeCb->setText(item->getText());
    }
    levelTypeCb->invalidate();
}

MenuModeMultiplayerServer::MenuModeMultiplayerServer(ModeManager *modeManager, bool useMasterServer):
    AbstractApplicationMode(modeManager, useMasterServer ? ModeManager::MENU_MASTERSERVER_HOST : ModeManager::MENU_MULTIPLAYER_SERVER)
{
    CEGUI::Window* window = getModeManager().getGui().getGuiSheet(Gui::guiSheet::multiplayerServerMenu);

    // Fills the Level type combo box with the available level types.
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(window->getChild(MPM_LIST_LEVEL_TYPES));
    levelTypeCb->resetList();

    CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.official_multiplayer"), 0);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("mode.menu.type.custom_multiplayer"), 1);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    translateLevelTypeItems(levelTypeCb);

    addEventConnection(
        window->getChild(Gui::MPM_BUTTON_SERVER)->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeMultiplayerServer::serverButtonPressed,
                                     this)
        )
    );
    addEventConnection(
        window->getChild(Gui::MPM_LIST_LEVELS)->subscribeEvent(
            CEGUI::Listbox::EventMouseClick,
            CEGUI::Event::Subscriber(&MenuModeMultiplayerServer::updateDescription,
                                     this)
        )
    );
    addEventConnection(
        window->getChild(Gui::MPM_LIST_LEVELS)->subscribeEvent(
            CEGUI::Listbox::EventMouseDoubleClick,
            CEGUI::Event::Subscriber(&MenuModeMultiplayerServer::serverButtonPressed,
                                     this)
        )
    );

    addEventConnection(
        window->getChild(Gui::MPM_BUTTON_BACK)->subscribeEvent(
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
        window->getChild(MPM_LIST_LEVEL_TYPES)->subscribeEvent(
            CEGUI::Combobox::EventListSelectionAccepted,
            CEGUI::Event::Subscriber(&MenuModeMultiplayerServer::updateFilesList, this)
        )
    );
}

void MenuModeMultiplayerServer::activate()
{
    // Loads the corresponding Gui sheet.
    Gui& gui = getModeManager().getGui();
    gui.loadGuiSheet(Gui::multiplayerServerMenu);
    translateLevelTypeItems(static_cast<CEGUI::Combobox*>(
        gui.getGuiSheet(Gui::multiplayerServerMenu)->getChild(MPM_LIST_LEVEL_TYPES)));

    giveFocus();

    // Play the main menu music
    MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());

    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    gameMap->clearAll();
    gameMap->setGamePaused(true);

    ConfigManager& config = ConfigManager::getSingleton();

    CEGUI::Window* mainWin = gui.getGuiSheet(Gui::guiSheet::multiplayerServerMenu);

    CEGUI::Editbox* editNick = static_cast<CEGUI::Editbox*>(mainWin->getChild(Gui::MPM_EDIT_NICK));
    std::string nickname = config.getGameValue(Config::NICKNAME, std::string(), false);
    if (!nickname.empty())
        editNick->setText(reinterpret_cast<const CEGUI::utf8*>(nickname.c_str()));

    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(mainWin->getChild(MPM_LIST_LEVEL_TYPES));
    levelTypeCb->setItemSelectState(static_cast<size_t>(0), true);

    updateFilesList();
}

//! \brief Lists the levels of the selected level type, with both level extensions.
bool MenuModeMultiplayerServer::updateFilesList(const CEGUI::EventArgs&)
{
    CEGUI::Window* window = getModeManager().getGui().getGuiSheet(Gui::guiSheet::multiplayerServerMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(window->getChild(Gui::MPM_LIST_LEVELS));

    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(window->getChild(MPM_LIST_LEVEL_TYPES));

    CEGUI::Window* loadText = window->getChild(Gui::MPM_TEXT_LOADING);
    loadText->setText("");
    mFilesList.clear();
    mDescriptionList.clear();
    levelSelectList->resetList();

    std::string levelPath;
    size_t selection = levelTypeCb->getItemIndex(levelTypeCb->getSelectedItem());
    switch (selection)
    {
        default:
        case 0:
            levelPath = ResourceManager::getSingleton().getGameLevelPathMultiplayer();
            break;
        case 1:
            levelPath = ResourceManager::getSingleton().getUserLevelPathMultiplayer();
            break;
    }

    // Both extensions: the shipped .level files and the .mmap maps of the editor (older own maps are .level files)
    if(MapHandler::fillLevelFilesList(levelPath, mFilesList))
    {
        for (uint32_t n = 0; n < mFilesList.size(); ++n)
        {
            std::string filename = mFilesList[n];

            LevelInfo levelInfo;
            std::string mapName;
            std::string mapDescription;
            if(MapHandler::getMapInfo(filename, levelInfo))
            {
                mapName = levelInfo.mLevelName;
                mapDescription = levelInfo.mLevelDescription;
            }
            else
            {
                mapName = Translation::tr("mode.menu.invalid_map");
                mapDescription = Translation::tr("mode.menu.invalid_map");
            }

            mDescriptionList.push_back(mapDescription);
            CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(mapName);
            item->setID(n);
            item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
            levelSelectList->addItem(item);
        }
    }

    updateDescription();
    return true;
}

//! \brief Hosts the selected level; a changed shipped level is never hosted, the host gets a message instead.
bool MenuModeMultiplayerServer::serverButtonPressed(const CEGUI::EventArgs&)
{
    CEGUI::Window* mainWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::multiplayerServerMenu);
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mainWin->getChild(Gui::MPM_LIST_LEVELS));

    if(levelSelectList->getSelectedCount() == 0)
    {
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.select_level_first"));
        return true;
    }

    CEGUI::Editbox* editNick = static_cast<CEGUI::Editbox*>(mainWin->getChild(Gui::MPM_EDIT_NICK));
    std::string nick = editNick->getText().c_str();
    CEGUI::String nickCeguiStr = reinterpret_cast<const CEGUI::utf8*>(nick.c_str());
    if (nickCeguiStr.empty())
    {
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.enter_nickname"));
        return true;
    }
    else if (nickCeguiStr.length() > 20)
    {
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.nickname_too_long"));
        return true;
    }

    ODFrameListener::getSingleton().getClientGameMap()->setLocalPlayerNick(nick);

    mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.loading"));

    CEGUI::ListboxItem* selItem = levelSelectList->getFirstSelectedItem();
    uint32_t id = selItem->getID();

    if(id >= mFilesList.size())
    {
        OD_LOG_ERR("index too high=" + Helper::toString(id) + ", size=" + Helper::toString(mFilesList.size()));
        return true;
    }
    const std::string& level = mFilesList[id];

    // A changed shipped level is rejected in multiplayer, also in a developer build (the server start checks it again)
    std::string rejection;
    if(!MapHandler::checkOfficialLevel(level, true, rejection))
    {
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::toCeguiText(Translation::resolve(rejection)));
        return true;
    }

    bool useMasterServer = (getModeType() == ModeManager::MENU_MASTERSERVER_HOST);

    // We are a server
    CEGUI::ToggleButton* relationshipsCheckbox = static_cast<CEGUI::ToggleButton*>(
        mainWin->getChild(Gui::MPM_CHECK_RELATIONSHIPS));
    if(!ODServer::getSingleton().startServer(nick, level, ServerMode::ModeGameMultiPlayer, useMasterServer,
        relationshipsCheckbox->isSelected()))
    {
        OD_LOG_ERR("Could not start server for multi player game !!!");
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.multiplayer.server_failed"));
        return true;
    }

    // Connexion parameters
    int port = ODServer::getSingleton().getNetworkPort();
    uint32_t timeout = ConfigManager::getSingleton().getClientConnectionTimeout();
    std::string replayFilename = ResourceManager::getSingleton().getReplayDataPath()
        + ResourceManager::getSingleton().buildReplayFilename();

    // We connect ourself
    if(!ODClient::getSingleton().connect("localhost", port, timeout, replayFilename))
    {
        OD_LOG_ERR("Could not connect to server for multi player game !!!");
        mainWin->getChild(Gui::MPM_TEXT_LOADING)->setText(Gui::trCegui("mode.menu.connect_failed"));
        return true;
    }
    return true;
}

bool MenuModeMultiplayerServer::updateDescription(const CEGUI::EventArgs&)
{
    // Get the level corresponding id
    CEGUI::Window* mainWin = getModeManager().getGui().getGuiSheet(Gui::multiplayerServerMenu);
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
