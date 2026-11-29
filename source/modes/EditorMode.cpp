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

#include "modes/EditorMode.h"

#include "camera/CameraManager.h"
#include "camera/CullingManager.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/GameEntity.h"
#include "entities/GameEntityType.h"
#include "entities/MapLight.h"
#include "entities/GiftBoxEntity.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/Tile.h"
#include "game/SkillManager.h"
#include "game/Player.h"
#include "game/Seat.h"
#include "gamemap/GameMap.h"
#include "gamemap/DraggableTileContainer.h"
#include "gamemap/MapHandler.h"
#include "gamemap/MiniMap.h"
#include "gamemap/Pathfinding.h"
#include "gamemap/TileMarker.h"
#include "modes/GameEditorModeConsole.h"
#include "network/ChatEventMessage.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/ServerMode.h"
#include "render/DebugDrawer.h"
#include "render/Gui.h"
#include "render/LoadingScreen.h"
#include "render/ODFrameListener.h"
#include "render/RenderManager.h"
#include "render/TextRenderer.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomType.h"
#include "sound/MusicPlayer.h"
#include "traps/TrapManager.h"
#include "utils/ConfigManager.h"
#include "entities/ItemDefinition.h"
#include "utils/LogManager.h"
#include "utils/ResourceManager.h"
#include "utils/Helper.h"
#include "utils/LevelFileNameInput.h"
#include "utils/LevelText.h"
#include "utils/MapSizeInput.h"
#include "utils/Translation.h"

#include <functional>
#include <map>
#include "ODApplication.h"
#include "sound/SoundEvents.h"


#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
// MinGW's libstdc++ predefines NOMINMAX, and the game builds with -Werror:
// an unconditional redefinition is fatal there.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <OgreEntity.h>
#include <OgreSceneNode.h>
#include <OgreMaterialManager.h>
#include <OgreRoot.h>
#include <OgreRenderWindow.h>
#include <OgreAxisAlignedBox.h>

#include <CEGUI/widgets/FrameWindow.h>
#include <CEGUI/widgets/ToggleButton.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/Editbox.h>
#include <CEGUI/widgets/ListboxTextItem.h>
#include <CEGUI/widgets/Listbox.h>
#include <CEGUI/widgets/Combobox.h>
#include <CEGUI/widgets/ComboDropList.h>
#include <CEGUI/widgets/MultiLineEditbox.h>
#include <CEGUI/Window.h>
#include <CEGUI/WindowManager.h>
#include <CEGUI/ImageManager.h>


#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>
#include <thread>


using namespace boost::filesystem;

namespace
{
    //! \brief Functor to select tile type from gui
    class TileSelector
    {
    public:
        bool operator()(const CEGUI::EventArgs& e)
        {
            playerSelection.setCurrentAction(SelectedAction::changeTile);
            editorMode.setTileVisualIfArgNotNull(tileVisual);
            return true;
        }
        TileVisual tileVisual;
        PlayerSelection& playerSelection;
        EditorMode& editorMode;
    };
}

//! \brief Creates the editor widgets and connects the existing tools and shared item choices. The Back button of
//! the New dialog closes it like the X button does.
EditorMode::EditorMode(ModeManager* modeManager):
    GameEditorModeBase(modeManager, ModeManager::EDITOR, modeManager->getGui().getGuiSheet(Gui::guiSheet::editorModeGui)),
    draggableTileContainer(nullptr),
    mCurrentTileVisual(TileVisual::nullTileVisual),
    mCurrentFullness(100.0),
    mCurrentGoldDensity(Tile::GOLD_DENSITY_DEFAULT),
    mCurrentCreatureIndex(0),
    mCurrentCreatureLevel(1),
    mPortalWaveTileX(-1),
    mPortalWaveTileY(-1),
    mPortalWaveSelectedWave(-1),
    mPortalWaveRefreshing(false),
    mRegionsRequested(false),
    mMouseX(0),
    mMouseY(0),
    mSettings(mRootWindow, modeManager->getGui()),
    mModifiedMapBit(false)
{
    mLanguageListener = Translation::addListener(std::bind(&EditorMode::onLanguageChanged, this));

    // Set per default the input on the map
    mModeManager->getInputManager().mMouseDownOnCEGUIWindow = false;

    ODFrameListener::getSingleton().getCameraManager()->setDefaultView();
   
    // The Quit menu handlers
    addEventConnection(
        mRootWindow->getChild("ConfirmExit")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideQuitMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("ConfirmExit/NoOption")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::hideQuitMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("ConfirmExit/YesOption")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onClickYesQuitMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("ConfirmLoad/NoOption")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::hideConfirmMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("ConfirmLoad/YesOption")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onYesConfirmMenu, this)
    ));

    addEventConnection(
        mRootWindow->getChild("LevelWindowFrame/LaunchNewLevel")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::launchNewLevelPressed, this)
        )
    );
    
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")
        ->getChild("New")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::showNewLevelDialog, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")
        ->getChild("Quit")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onClickYesQuitMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")
        ->getChild("Load")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::showEditorLoadMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")
        ->getChild("Save")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::quickSavePopUpMenu, this)
    ));      
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")
        ->getChild("SaveAs")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::showEditorSaveMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("Edit")->getChild("PopupMenu3")
        ->getChild("Copy")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onEditCopy, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("Edit")->getChild("PopupMenu3")
        ->getChild("Paste")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onEditPaste, this)
    ));    
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("Edit")->getChild("PopupMenu3")
        ->getChild("Delete")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onEditDelete, this)
    ));
    addEventConnection(
        mRootWindow->getChild("Menubar")->getChild("Help")->getChild("PopupMenu6")
        ->getChild("Controls")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::showControlsWindow, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorHelpWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideControlsWindow, this)
    ));

    
    addEventConnection(
        mRootWindow->getChild("LevelWindowFrame")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideNewLevelDialog, this)
    ));
    // The Back button closes the New dialog like the X button and Escape do
    addEventConnection(
        mRootWindow->getChild("LevelWindowFrame/BackButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideNewLevelDialog, this)
    ));
   
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("BackButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::hideEditorLoadMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideEditorLoadMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("FilePath")->subscribeEvent(
            CEGUI::Editbox::EventTextAccepted,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuFilePathTextChanged, this)
    ));    
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("LevelSelect")->subscribeEvent(
            CEGUI::Editbox::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuLevelSelectSelected, this)
            ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("LevelSelect")->subscribeEvent(
            CEGUI::Editbox::EventMouseDoubleClick,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuLevelDoubleClicked, this)
            ));    
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("BackButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::hideEditorSaveMenu, this)
    ));

    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("SaveButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuSaveButtonClicked, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("LoadButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuLevelDoubleClicked, this)
    ));
    
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hideEditorSaveMenu, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("FilePath")->subscribeEvent(
            CEGUI::Editbox::EventTextAccepted,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuFilePathTextChanged, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("FileName")->subscribeEvent(
            CEGUI::Editbox::EventTextAccepted,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuFileNameTextChanged, this)
    ));     
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("LevelSelect")->subscribeEvent(
            CEGUI::Editbox::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuLevelSelectSelected, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("LevelSelect")->subscribeEvent(
            CEGUI::Editbox::EventMouseDoubleClick,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuSaveButtonClicked, this)
    ));
    
    // The menus filled from the game's own data are emptied before being filled. This mode
    // is built anew every time the editor is entered, while the window it fills belongs to
    // the Gui and lives as long as the game does, so on the second visit every one of these
    // menu items is already there. CEGUI refuses a second child of the same name by
    // throwing, and nothing catches it before it reaches main().
    uninstallCreaturesMenuButtons();
    installCreaturesMenuButtons();
    uninstallRecentlyUsedFilesButtons();
    installRecentlyUsedFilesButtons();
    uninstallSeatsMenuButtons();
    installSeatsMenuButtons();

    addEventConnection(
        mRootWindow->getChild("OptionsButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::toggleOptionsWindow, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorOptionsWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::toggleOptionsWindow, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorOptionsWindow/SaveLevelButton")
        ->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::onSaveButtonClickFromOptions, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorOptionsWindow/SettingsButton")
        ->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::showSettingsFromOptions, this)
        )
    );
    addEventConnection(
        mRootWindow->getChild("EditorOptionsWindow/QuitEditorButton")
        ->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::showQuitMenuFromOptions, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("OnlyLevel")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuFilePathTextChanged, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("OnlyLevel")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuFilePathTextChanged, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("HiddenFiles")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::saveMenuFilePathTextChanged, this)
    ));
    addEventConnection(
        mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
        ->getChild("HiddenFiles")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&EditorMode::loadMenuFilePathTextChanged, this)
    ));

    
    // Connect editor specific buttons (Rooms, traps, tiles, lights, ...)

    //Map light
    connectGuiAction(Gui::EDITOR_MAPLIGHT_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedMapLight);

    //Special boxes
    connectGuiAction(Gui::EDITOR_BOX_MANA_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxMana);
    connectGuiAction(Gui::EDITOR_BOX_GOLD_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxGold);
    connectGuiAction(Gui::EDITOR_BOX_REVEAL_MAP_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxRevealMap);
    connectGuiAction(Gui::EDITOR_BOX_LEVEL_UP_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxLevelUp);
    connectGuiAction(Gui::EDITOR_BOX_HEAL_ALL_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxHealAll);
    connectGuiAction(Gui::EDITOR_BOX_MAKE_SAFE_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxMakeSafe);
    connectGuiAction(Gui::EDITOR_BOX_WEAKEN_WALLS_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxWeakenWalls);
    connectGuiAction(Gui::EDITOR_BOX_STUN_WORKERS_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxStunWorkers);
    connectGuiAction(Gui::EDITOR_BOX_RECEIVE_WORKERS_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxReceiveWorkers);
    connectGuiAction(Gui::EDITOR_BOX_MAKE_HAPPY_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxMakeHappy);
    connectGuiAction(Gui::EDITOR_BOX_MAKE_UNHAPPY_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxMakeUnhappy);
    connectGuiAction(Gui::EDITOR_BOX_KILL_CREATURES_BUTTON,
                     AbstractApplicationMode::GuiAction::ButtonPressedBoxKillCreatures);

    //Tile selection
    initialiseItemBoxControls();
    connectTileSelect(Gui::EDITOR_CLAIMED_BUTTON,TileVisual::claimedGround);
    connectTileSelect(Gui::EDITOR_GEM_BUTTON,TileVisual::gemGround);
    connectTileSelect(Gui::EDITOR_MANAWELL_BUTTON,TileVisual::manaWellGround);
    connectTileSelect(Gui::EDITOR_DIRT_BUTTON,TileVisual::dirtGround);
    connectTileSelect(Gui::EDITOR_GOLD_BUTTON,TileVisual::goldGround);
    connectTileSelect(Gui::EDITOR_LAVA_BUTTON,TileVisual::lavaGround);
    connectTileSelect(Gui::EDITOR_ROCK_BUTTON,TileVisual::rockGround);
    connectTileSelect(Gui::EDITOR_WATER_BUTTON,TileVisual::waterGround);

    addEventConnection(
        mRootWindow->getChild(Gui::BUTTON_TEMPLE)->subscribeEvent(
          CEGUI::PushButton::EventClicked,
          CEGUI::Event::Subscriber(RoomSelector(RoomType::dungeonTemple, mPlayerSelection))
        )
    );

    addEventConnection(
        mRootWindow->getChild(Gui::BUTTON_PORTAL)->subscribeEvent(
          CEGUI::PushButton::EventClicked,
          CEGUI::Event::Subscriber(RoomSelector(RoomType::portal, mPlayerSelection))
        )
    );

    addEventConnection(
        mRootWindow->getChild(Gui::BUTTON_PORTAL_WAVE)->subscribeEvent(
          CEGUI::PushButton::EventClicked,
          CEGUI::Event::Subscriber(RoomSelector(RoomType::portalWave, mPlayerSelection))
        )
    );

    // Wave portal window
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&EditorMode::hidePortalWaveWindow, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/CloseButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::hidePortalWaveWindow, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/ApplyButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveApply, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/AddWave")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveAddWave, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/RemoveWave")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveRemoveWave, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/AddCreature")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveAddCreature, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/RemoveCreature")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveRemoveCreature, this)
    ));
    addEventConnection(
        mRootWindow->getChild("EditorPortalWavesWindow/WaveList")->subscribeEvent(
            CEGUI::Listbox::EventSelectionChanged,
            CEGUI::Event::Subscriber(&EditorMode::onPortalWaveSelectionChanged, this)
    ));

    // Fills the Level type combo box with the available level types.
    const CEGUI::Image* selImg = &CEGUI::ImageManager
    ::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>
    (mRootWindow->getChild("LevelWindowFrame/LevelTypeSelect"));
    levelTypeCb->resetList();

    CEGUI::ListboxTextItem* item =
    new CEGUI::ListboxTextItem(Gui::trCegui("editor.leveltype.skirmish"), 0);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    item = new CEGUI::ListboxTextItem(Gui::trCegui("editor.leveltype.multiplayer"), 1);
    item->setSelectionBrushImage(selImg);
    levelTypeCb->addItem(item);

    
    // configureMenu(mRootWindow);

    updateFlagColor();

    syncTabButtonTooltips(Gui::EDITOR);
}

//! \brief Opens the editor interface; the menu track goes on (or starts) in the editor.
void EditorMode::activate()
{
    // Loads the corresponding Gui sheet.
    getModeManager().getGui().loadGuiSheet(Gui::editorModeGui);

    // We free the menu scene as it is not required anymore
    ODFrameListener::getSingleton().freeMainMenuScene();

    CEGUI::EventArgs args;
    
    CEGUI::Window* guiSheet = mRootWindow;
    guiSheet->getChild("LevelWindowFrame")->hide();
    guiSheet->getChild("EditorOptionsWindow")->hide();
    guiSheet->getChild("EditorHelpWindow")->hide();
    guiSheet->getChild("EditorPortalWavesWindow")->hide();
    mRegionsRequested = false;
    fillControlsWindow();
    updateLevelNameText();
    guiSheet->getChild("ConfirmExit")->hide();
    guiSheet->getChild("ConfirmLoad")->hide();
    // Hide also the Replay check-box as it doesn't make sense for the editor
    guiSheet->getChild("ConfirmExit/SaveReplayCheckbox")->hide();
    guiSheet->getChild("GameChatWindow/GameChatEditBox")->hide();
    // Start the file dialogs in the folder the player's own levels are saved to.
    // $HOME is not set on Windows, where the dialogs would open on nothing.
    const std::string userLevelPath = ResourceManager::getSingleton().getUserLevelPathSkirmish();
    guiSheet->getChild("MenuEditorLoad")->hide();
    guiSheet->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->setText(userLevelPath);
    guiSheet->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->fireEvent(CEGUI::Editbox::EventTextAccepted,args); 
    guiSheet->getChild("MenuEditorSave")->hide();
    guiSheet->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->setText(userLevelPath);
    guiSheet->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->fireEvent(CEGUI::Editbox::EventTextAccepted,args);     
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>
    (mRootWindow->getChild("LevelWindowFrame/LevelTypeSelect"));
    levelTypeCb->setItemSelectState(static_cast<size_t>(0), true);
    
    giveFocus();

    // Stop the game music: the editor plays the menu track, which goes on from the editor menus without restarting.
    MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());

    // By default, we set the current seat id to the connected player
    Player* player = mGameMap->getLocalPlayer();
    getModeManager().getInputManager().mSeatIdSelected = player->getSeat()->getId();

    refreshGuiSkill();

}

bool EditorMode::mouseMoved(const OIS::MouseEvent &arg)
{
    AbstractApplicationMode::mouseMoved(arg);

    if (!isConnected())
        return true;

    if (mCurrentInputMode == InputModeChat || mCurrentInputMode == InputModeSave
        || mCurrentInputMode == InputModeLoad || mCurrentInputMode == InputModeNew)
        return true;
    
    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mCommandState = (inputManager.mLMouseDown ? InputCommandState::building
                                  : InputCommandState::infoOnly);


    if(inputManager.mMouseDownOnDraggableTileContainer)
    {
        Ogre::Vector3 mKeeperHandPosOverBlock2;
        if(ODFrameListener::getSingleton().findWorldPositionFromMouse(
               arg,mKeeperHandPosOverBlock2,inputManager.mKeeperHandPosOverBlock.z))
        {
            ClientNotification* clientNotification = new ClientNotification(ClientNotificationType::editorAskSetRoundedPositionDraggableTileContainer);
            clientNotification->mPacket << mKeeperHandPosOverBlock2.x;
            clientNotification->mPacket << mKeeperHandPosOverBlock2.y;
            clientNotification->mPacket << inputManager.offsetDraggableTileContainer.x;
            clientNotification->mPacket << inputManager.offsetDraggableTileContainer.y;
            ODClient::getSingleton().queueClientNotification(clientNotification);
        }
    }
    // If we have a room/trap selected, show it
    // TODO: This should be changed, or combined with an icon or something later.
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    textRenderer.moveText(ODApplication::POINTER_INFO_STRING,
        static_cast<Ogre::Real>(arg.state.X.abs + 30), static_cast<Ogre::Real>(arg.state.Y.abs));

    // We notify current selection input
    checkInputCommand();

    handleMouseWheel(arg);

    // Since this is a tile selection query we loop over the result set
    // and look for the first object which is actually a tile.
    Ogre::Vector3 keeperHandPos;
    if(!ODFrameListener::getSingleton().findWorldPositionFromMouse(
           arg, keeperHandPos,RenderManager::KEEPER_HAND_WORLD_Z))
        return true;

    RenderManager::getSingleton().moveWorldCoords(keeperHandPos.x, keeperHandPos.y);

    int tileX = Helper::round(keeperHandPos.x);
    int tileY = Helper::round(keeperHandPos.y);
    Tile* tileClicked = mGameMap->getTile(tileX, tileY);
    if(tileClicked == nullptr)
        return true;

    std::vector<GameEntity*> entities;
    tileClicked->fillWithEntities(entities, SelectionEntityWanted::creatureAlive,
                                  mGameMap->getLocalPlayer());
    // We search the closest creature alive
    Creature* closestCreature = nullptr;
    double closestDist = 0;
    for(GameEntity* entity : entities)
    {
        if(entity->getObjectType() != GameEntityType::creature)
        {
            OD_LOG_ERR("entityName=" + entity->getName() + ", entityType=" + Helper::toString(static_cast<uint32_t>(entity->getObjectType())));
            continue;
        }

        const Ogre::Vector3& entityPos = entity->getPosition();
        double dist = Pathfinding::squaredDistance(entityPos.x, keeperHandPos.x, entityPos.y, keeperHandPos.y);
        if(closestCreature == nullptr)
        {
            closestDist = dist;
            closestCreature = static_cast<Creature*>(entity);
            continue;
        }

        if(dist >= closestDist)
            continue;

        closestDist = dist;
        closestCreature = static_cast<Creature*>(entity);
    }

    if(closestCreature != nullptr)
    {
        RenderManager::getSingleton().rrTemporaryDisplayCreaturesTextOverlay(closestCreature, 0.5f);
    }

    inputManager.mXPos = tileClicked->getX();
    inputManager.mYPos = tileClicked->getY();
    if (mMouseX != inputManager.mXPos || mMouseY != inputManager.mYPos)
    {
        mMouseX = inputManager.mXPos;
        mMouseY = inputManager.mYPos;
        updateCursorText();
    }
    if(mTileMarker.isExtensible)
    {
        mTileMarker.setPoint( Ogre::Vector2( inputManager.mXPos, inputManager.mYPos  ));
    }

    
    return true;
}

void EditorMode::handleMouseWheel(const OIS::MouseEvent& arg)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    if (arg.state.Z.rel > 0)
    {
        if (getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            mGameMap->getLocalPlayer()->rotateHand(Player::Direction::left);
        }
        else
        {
            frameListener.moveCamera(CameraManager::moveDown);
        }
    }
    else if (arg.state.Z.rel < 0)
    {
        if (getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            mGameMap->getLocalPlayer()->rotateHand(Player::Direction::right);
        }
        else
        {
            frameListener.moveCamera(CameraManager::moveUp);
        }
    }
}

//! \brief Starts the editor's tile and entity actions; the middle button only hides the tile marker.
bool EditorMode::mousePressed(const OIS::MouseEvent &arg, OIS::MouseButtonID id)
{
    CEGUI::System::getSingleton().getDefaultGUIContext().injectMouseButtonDown(
        Gui::convertButton(id));

    if (!isConnected())
        return true;

    CEGUI::Window *tempWindow = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();

    InputManager& inputManager = mModeManager->getInputManager();

    // If the mouse press is on a CEGUI window ignore it
    if (tempWindow != nullptr && tempWindow->getName().compare("EDITORGUI") != 0)
    {
        inputManager.mMouseDownOnCEGUIWindow = true;
        return true;
    }

    inputManager.mMouseDownOnCEGUIWindow = false;

    if(mGameMap->getLocalPlayer() == nullptr)
    {
        static bool log = true;
        if(log)
        {
            log = false;
            OD_LOG_ERR("LOCAL PLAYER DOES NOT EXIST!!");
        }
        return true;
    }

    // There is a bug in OIS. When playing in windowed mode, if we clic outside the window
    // and then we restore the window, we will receive a clic event on the last place where
    // the mouse was.
    Ogre::RenderWindow* mainWindows = static_cast<Ogre::RenderWindow*>(
        Ogre::Root::getSingleton().getRenderTarget("Moreya " + ODApplication::VERSION));
    if((!mainWindows->isFullScreen()) &&
       ((arg.state.X.abs == 0) || (arg.state.Y.abs == 0) ||
        (static_cast<Ogre::uint32>(arg.state.X.abs) == mainWindows->getWidth()) ||
        (static_cast<Ogre::uint32>(arg.state.Y.abs) == mainWindows->getHeight())))
    {
        return true;
    }

    Ogre::Vector3 keeperHandPos;
    if(!ODFrameListener::getSingleton().findWorldPositionFromMouse(
           arg, keeperHandPos,RenderManager::KEEPER_HAND_WORLD_Z))
        return true;
    // The clicked tile is taken on the same plane as the hovered tile of mouseMoved; the copy block is hit with
    // its own ray test below


    RenderManager::getSingleton().moveWorldCoords(keeperHandPos.x, keeperHandPos.y);

    int tileX = Helper::round(keeperHandPos.x);
    int tileY = Helper::round(keeperHandPos.y);
    Tile* tileClicked = mGameMap->getTile(tileX, tileY);
    if(tileClicked == nullptr)
        return true;

    if (id == OIS::MB_Middle)
    {
        // The editor has no Dungeonbook and the old creature window is gone, so the middle button opens nothing
        mTileMarker.isVisible = false;
        return true;
    }

    // Right mouse button down
    if (id == OIS::MB_Right)
    {
        mTileMarker.isVisible = false;
        inputManager.mRMouseDown = true;
        inputManager.mRStartDragX = inputManager.mXPos;
        inputManager.mRStartDragY = inputManager.mYPos;

        // Stop creating rooms, traps, etc.
        unselectAllTiles();
        mCurrentTileVisual = TileVisual::nullTileVisual;
        TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
        // If we have a currently selected action, we cancel it and don't try to slap or
        // drop what we have in hand
        if(mPlayerSelection.getCurrentAction() != SelectedAction::none)
        {
            mPlayerSelection.setCurrentAction(SelectedAction::none);
            return true;
        }

        // If we right clicked with the mouse over a valid map tile, try to drop a creature onto the map.
        Tile* curTile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);

        if (curTile == nullptr)
            return true;


        if(mGameMap->getLocalPlayer()->numObjectsInHand() > 0)
        {
            // If we right clicked with the mouse over a valid map tile, try to drop what we have in hand on the map.
            Tile* curTile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);

            if (curTile == nullptr)
                return true;

            if (mGameMap->getLocalPlayer()->isDropHandPossible(curTile, 0))
            {
                if(ODClient::getSingleton().isConnected())
                {
                    // Send a message to the server telling it we want to drop the creature
                    ClientNotification *clientNotification = new ClientNotification(
                        ClientNotificationType::askHandDrop);
                    mGameMap->tileToPacket(clientNotification->mPacket, curTile);
                    GameEntity* entity = mGameMap->getLocalPlayer()->getObjectsInHand().front();
                    clientNotification->mPacket << entity->getObjectType() << entity->getName();
                    ODClient::getSingleton().queueClientNotification(clientNotification);
                    mModifiedMapBit = true;
                }

                return true;
            }
        }
        else
        {
            // No creature in hand. We check if we want to slap something
            std::vector<GameEntity*> entities;
            tileClicked->fillWithEntities(entities, SelectionEntityWanted::any, mGameMap->getLocalPlayer());
            // We search the closest creature alive
            GameEntity* closestEntity = nullptr;
            double closestDist = 0;
            for(GameEntity* entity : entities)
            {
                if(!entity->canSlap(mGameMap->getLocalPlayer()->getSeat()))
                    continue;

                const Ogre::Vector3& entityPos = entity->getPosition();
                double dist = Pathfinding::squaredDistance(entityPos.x, keeperHandPos.x, entityPos.y, keeperHandPos.y);
                if(closestEntity == nullptr)
                {
                    closestDist = dist;
                    closestEntity = entity;
                    continue;
                }

                if(dist >= closestDist)
                    continue;

                closestDist = dist;
                closestEntity = entity;
            }

            if(closestEntity != nullptr)
            {
                ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSlapEntity,
                     closestEntity->getObjectType(),
                     closestEntity->getName(),
                     keeperHandPos.x,
                     keeperHandPos.y);
                return true;
            }
        }
    }

    if (id != OIS::MB_Left)
        return true;


    if(draggableTileContainer)
        if(ODFrameListener::getSingleton().rayIntersectionGameMap(
               arg, inputManager.mKeeperHandPosOverBlock, draggableTileContainer))
        {
            inputManager.mMouseDownOnDraggableTileContainer = true;
            inputManager.offsetDraggableTileContainer =
            draggableTileContainer->getPosition() - Ogre::Vector2(
                inputManager.mKeeperHandPosOverBlock.x,inputManager.mKeeperHandPosOverBlock.y) ;
            return true;
        }


    
    // Left mouse button down
    inputManager.mLMouseDown = true;
    inputManager.mLStartDragX = inputManager.mXPos;
    inputManager.mLStartDragY = inputManager.mYPos;

    mTileMarker.isVisible = true;
    mTileMarker.isExtensible = true;
    mTileMarker.setMark(Ogre::Vector2(inputManager.mLStartDragX,inputManager.mLStartDragY));
    mTileMarker.setPoint(Ogre::Vector2(inputManager.mLStartDragX,inputManager.mLStartDragY));

    
    // Check whether the player is already placing rooms or traps.
    if (mPlayerSelection.getCurrentAction() != SelectedAction::none)
    {
        // Skip picking up creatures when placing rooms or traps
        // as creatures often get in the way.
        return true;
    }

    // See if the mouse is over any pickup-able entity
    std::vector<GameEntity*> entities;
    tileClicked->fillWithEntities(entities, SelectionEntityWanted::any, mGameMap->getLocalPlayer());
    // We search the closest creature alive
    GameEntity* closestEntity = nullptr;
    double closestDist = 0;
    for(GameEntity* entity : entities)
    {
        if(!entity->canSlap(mGameMap->getLocalPlayer()->getSeat()))
            continue;

        const Ogre::Vector3& entityPos = entity->getPosition();
        double dist = Pathfinding::squaredDistance(entityPos.x, keeperHandPos.x, entityPos.y, keeperHandPos.y);
        if(closestEntity == nullptr)
        {
            closestDist = dist;
            closestEntity = entity;
            continue;
        }

        if(dist >= closestDist)
            continue;

        closestDist = dist;
        closestEntity = entity;
    }

    if(closestEntity != nullptr)
    {
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askEntityPickUp,
            closestEntity->getObjectType(),
            closestEntity->getName());
        return true;
    }

    // If we are doing nothing and we click on a tile, it is a tile selection
    if(mPlayerSelection.getCurrentAction() == SelectedAction::none)
        mPlayerSelection.setCurrentAction(SelectedAction::selectTile);


    return true;
}

//! \brief Abandons an editor drag without applying its command.
void EditorMode::cancelMouseInput()
{
    AbstractApplicationMode::cancelMouseInput();
    mTileMarker.isExtensible = false;
    if(mPlayerSelection.getCurrentAction() == SelectedAction::selectTile)
        mPlayerSelection.setCurrentAction(SelectedAction::none);
    unselectAllTiles();
}

bool EditorMode::mouseReleased(const OIS::MouseEvent& arg, OIS::MouseButtonID id)
{
    CEGUI::System::getSingleton().getDefaultGUIContext().injectMouseButtonUp(Gui::convertButton(id));

    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mCommandState = InputCommandState::validated;
    // If the mouse press was on a CEGUI window ignore it
    if (inputManager.mMouseDownOnCEGUIWindow)
        return true;

    // Right mouse button up
    if (id == OIS::MB_Right)
    {
        inputManager.mRMouseDown = false;
        return true;
    }

    if (id != OIS::MB_Left)
        return true;

    // Left mouse button up
    inputManager.mLMouseDown = false;

    inputManager.mMouseDownOnDraggableTileContainer = false;
    
    // We notify current selection input
    checkInputCommand();

    // mTileMarker.isVisible = false;
    mTileMarker.isExtensible = false;
    return true;
}

void EditorMode::updateCursorText()
{
    // Gets the current action from the drag type
    std::stringstream textSS;

    // Update the fullness info
    CEGUI::Window *posWin = mRootWindow->getChild(Gui::EDITOR_FULLNESS);
    textSS.str("");
    textSS << mCurrentFullness;
    posWin->setText(Gui::toCeguiText(Translation::tr("editor.status.fullness", {{"value", textSS.str()}})));

    // Update the gold density info
    posWin = mRootWindow->getChild(Gui::EDITOR_GOLD_DENSITY);
    textSS.str("");
    textSS << mCurrentGoldDensity;
    posWin->setText(Gui::toCeguiText(Translation::tr("editor.status.gold_density", {{"value", textSS.str()}})));

    // Update the cursor position
    posWin = mRootWindow->getChild(Gui::EDITOR_CURSOR_POS);
    textSS.str("");
    textSS << mMouseX;
    std::string mouseX = textSS.str();
    textSS.str("");
    textSS << mMouseY;
    std::string cursorText = Translation::tr("editor.status.cursor", {{"x", mouseX}, {"y", textSS.str()}});
    std::string regionName = mGameMap->getLevelScript().getRegionNameAt(mMouseX, mMouseY);
    if(!regionName.empty())
        cursorText += " (" + regionName + ")";
    posWin->setText(Gui::toCeguiText(cursorText));

    // Update the seat id
    posWin = mRootWindow->getChild(Gui::EDITOR_SEAT_ID);
    textSS.str("");
    textSS << getModeManager().getInputManager().mSeatIdSelected;
    posWin->setText(Gui::toCeguiText(Translation::tr("editor.status.seat", {{"id", textSS.str()}})));

    // Update the seat id
    posWin = mRootWindow->getChild(Gui::EDITOR_CREATURE_SPAWN);
    textSS.str("");
    textSS << mCurrentCreatureLevel;
    const CreatureDefinition* def = mGameMap->getClassDescription(mCurrentCreatureIndex);
    if(def == nullptr)
        posWin->setText(Gui::toCeguiText(Translation::tr("editor.status.creature_unknown",
            {{"level", textSS.str()}})));
    else
        posWin->setText(Gui::toCeguiText(Translation::tr("editor.status.creature",
            {{"name", def->getDisplayName()}, {"level", textSS.str()}})));
}

//! \brief Shows the name of the edited level (in the chosen language when the file holds a text reference).
void EditorMode::updateLevelNameText()
{
    // The name of a level file may be a reference to a language text
    std::string levelName = LevelText::display(mGameMap->getLevelName());
    if(levelName.empty())
        levelName = Translation::tr("editor.level.unnamed");

    // The displayed text (not only the name) is kept, so that it is also written again when the language changed
    std::string levelText = Translation::tr("editor.level.label", {{"name", levelName}});
    if(levelText == mDisplayedLevelName)
        return;

    mDisplayedLevelName = levelText;
    mRootWindow->getChild(Gui::EDITOR_LEVEL_NAME)->setText(Gui::toCeguiText(levelText));
}

void EditorMode::fillControlsWindow()
{
    // The editor has no other place saying what its keys do, and half of them are only
    // reachable from the keyboard, so they are listed here rather than left to be found.
    // The sections are separated by an empty line; the last line ends with a line break
    std::string txt;
    const char* const sections[] = {"editor.help.camera", "editor.help.tiles", "editor.help.creatures",
        "editor.help.rooms", "editor.help.regions", "editor.help.editing", "editor.help.level"};
    for(size_t i = 0; i < sizeof(sections) / sizeof(sections[0]); ++i)
    {
        if(i > 0)
            txt += "\n\n";
        txt += Translation::tr(sections[i]);
    }
    txt += "\n";

    mRootWindow->getChild("EditorHelpWindow")->getChild("HelpText")->setText(Gui::toCeguiText(txt));
}

//! \brief Writes the texts of the items of the Level type combo box in the chosen language.
void EditorMode::translateLevelTypeItems()
{
    static const char* const KEYS[2] = {"editor.leveltype.skirmish", "editor.leveltype.multiplayer"};
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>(
        mRootWindow->getChild("LevelWindowFrame/LevelTypeSelect"));
    for(size_t i = 0; i < levelTypeCb->getItemCount(); ++i)
    {
        CEGUI::ListboxItem* item = levelTypeCb->getListboxItemFromIndex(i);
        if(item->getID() >= 2)
            continue;
        item->setText(Gui::trCegui(KEYS[item->getID()]));
        if(item->isSelected())
            levelTypeCb->setText(item->getText());
    }
    levelTypeCb->invalidate();
}

bool EditorMode::showControlsWindow(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("EditorHelpWindow")->show();
    return true;
}

bool EditorMode::hideControlsWindow(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("EditorHelpWindow")->hide();
    return true;
}

void EditorMode::setLevelOfCreaturesInHand()
{
    if(!ODClient::getSingleton().isConnected())
        return;

    // Only the server knows what the hand holds for sure, so it decides what the level
    // applies to. Nothing happens if the hand is empty or holds something else.
    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorSetCreatureLevel);
    clientNotification->mPacket << mCurrentCreatureLevel;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

namespace
{
    //! \brief The strategies a wave portal can follow, in the order they are written to the
    //! level file, with the language file key of the name the editor shows for each of them.
    const std::vector<std::pair<RoomPortalWaveStrategy, std::string>>& getWaveStrategies()
    {
        static const std::vector<std::pair<RoomPortalWaveStrategy, std::string>> strategies =
        {
            { RoomPortalWaveStrategy::closestDungeon, "editor.wave.strategy.closest_dungeon" },
            { RoomPortalWaveStrategy::randomPlayer, "editor.wave.strategy.random_player" },
            { RoomPortalWaveStrategy::fixedTeamIds, "editor.wave.strategy.fixed_teams" }
        };
        return strategies;
    }

    //! \brief What a wave looks like in the list of waves. Kept short: the list is only as
    //! wide as half the window.
    std::string describeWave(uint32_t index, const RoomPortalWaveData& wave)
    {
        std::map<std::string, std::string> values;
        values["index"] = Helper::toString(index + 1);
        values["min"] = Helper::toString(wave.mSpawnTurnMin);
        values["max"] = Helper::toString(wave.mSpawnTurnMax);
        values["count"] = Helper::toString(wave.mSpawnCreatureClassName.size());
        if(wave.mSpawnTurnMax < 0)
            return Translation::tr("editor.wave.describe_open", values);

        return Translation::tr("editor.wave.describe_range", values);
    }
}

//! \brief Writes the texts set from code again after the language changed (the layout texts are handled by Gui).
void EditorMode::onLanguageChanged()
{
    translateLevelTypeItems();
    fillControlsWindow();
    mDisplayedLevelName.clear();
    if(mGameMap != nullptr)
    {
        updateLevelNameText();
        updateCursorText();
    }

    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");
    if(!mPortalWaveRoomName.empty())
    {
        window->setText(Gui::toCeguiText(Translation::tr("editor.wave.title", {{"room", mPortalWaveRoomName}})));
        // The strategy items are found by their id (the strategy), so that the selection stays
        CEGUI::Combobox* strategyCb = static_cast<CEGUI::Combobox*>(window->getChild("Strategy"));
        for(size_t i = 0; i < strategyCb->getItemCount(); ++i)
        {
            CEGUI::ListboxItem* item = strategyCb->getListboxItemFromIndex(i);
            for(const std::pair<RoomPortalWaveStrategy, std::string>& strategy : getWaveStrategies())
            {
                if(item->getID() != static_cast<CEGUI::uint>(strategy.first))
                    continue;

                item->setText(Gui::trCegui(strategy.second));
                if(item->isSelected())
                    strategyCb->setText(item->getText());
            }
        }
        strategyCb->invalidate();
        if(window->isVisible())
        {
            // What was typed but not yet read is kept
            readPortalWaveWindow();
            refreshPortalWaveWindow();
        }
    }
}

void EditorMode::askPortalWaveData(Tile* tile)
{
    if(!ODClient::getSingleton().isConnected())
        return;

    if(tile == nullptr)
        return;

    // A client is only told what its tiles look like, never which room covers them, so it
    // cannot tell a wave portal from any other tile on its own. The server can, and it is
    // the only side that knows the waves anyway: it is asked for every tile, and answers
    // with the waves, or with an empty room name when there is no wave portal there. The
    // window is opened when the answer comes back.
    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorAskPortalWaveData);
    mGameMap->tileToPacket(clientNotification->mPacket, tile);
    ODClient::getSingleton().queueClientNotification(clientNotification);

    mPortalWaveTileX = tile->getX();
    mPortalWaveTileY = tile->getY();
}

void EditorMode::showPortalWaveWindow(const std::string& roomName, const RoomPortalWaveConfig& config)
{
    if(roomName.empty())
    {
        displayText(Ogre::ColourValue::White, Translation::tr("editor.wave.point_at_portal"));
        return;
    }

    mPortalWaveRoomName = roomName;
    mPortalWaveConfig = config;
    mPortalWaveSelectedWave = mPortalWaveConfig.mWaves.empty() ? -1 : 0;

    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");
    window->setText(Gui::toCeguiText(Translation::tr("editor.wave.title", {{"room", roomName}})));

    // The class list only depends on the level, but it is only known once the level has been
    // loaded, which is why it is filled here rather than when the window is created.
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Combobox* classCb = static_cast<CEGUI::Combobox*>(window->getChild("CreatureClass"));
    classCb->resetList();
    for(uint32_t i = 0; i < mGameMap->numClassDescriptions(); ++i)
    {
        const CreatureDefinition* def = mGameMap->getClassDescription(i);
        if(def == nullptr)
            continue;

        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::toCeguiText(def->getDisplayName()), i);
        item->setSelectionBrushImage(selImg);
        classCb->addItem(item);
    }
    if(classCb->getItemCount() > 0)
    {
        CEGUI::ListboxItem* item = classCb->getListboxItemFromIndex(0);
        classCb->setItemSelectState(item, true);
        classCb->setText(item->getText());
    }

    CEGUI::Combobox* strategyCb = static_cast<CEGUI::Combobox*>(window->getChild("Strategy"));
    strategyCb->resetList();
    for(const std::pair<RoomPortalWaveStrategy, std::string>& strategy : getWaveStrategies())
    {
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::trCegui(strategy.second),
            static_cast<CEGUI::uint>(strategy.first));
        item->setSelectionBrushImage(selImg);
        strategyCb->addItem(item);
    }

    refreshPortalWaveWindow();
    window->show();
    window->activate();
}

void EditorMode::refreshPortalWaveWindow()
{
    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");

    // Writing into the widgets fires the same events the player firing them would, so tell
    // the handlers to keep their hands off while this runs.
    mPortalWaveRefreshing = true;

    window->getChild("TurnsBetweenWaves")->setText(
        Helper::toString(mPortalWaveConfig.mTurnsBetween2Waves));
    window->getChild("RangeTilesAttack")->setText(
        Helper::toString(mPortalWaveConfig.mRangeTilesAttack));

    std::string teams;
    for(int32_t team : mPortalWaveConfig.mTargetTeams)
    {
        if(!teams.empty())
            teams += "/";

        teams += Helper::toString(team);
    }
    window->getChild("TargetTeams")->setText(teams);

    CEGUI::Combobox* strategyCb = static_cast<CEGUI::Combobox*>(window->getChild("Strategy"));
    for(size_t i = 0; i < strategyCb->getItemCount(); ++i)
    {
        CEGUI::ListboxItem* item = strategyCb->getListboxItemFromIndex(i);
        if(item->getID() != static_cast<CEGUI::uint>(mPortalWaveConfig.mStrategy))
            continue;

        strategyCb->setItemSelectState(item, true);
        strategyCb->setText(item->getText());
        break;
    }

    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Listbox* waveList = static_cast<CEGUI::Listbox*>(window->getChild("WaveList"));
    waveList->resetList();
    for(uint32_t i = 0; i < mPortalWaveConfig.mWaves.size(); ++i)
    {
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(
            Gui::toCeguiText(describeWave(i, mPortalWaveConfig.mWaves[i])), i);
        item->setSelectionBrushImage(selImg);
        waveList->addItem(item);
    }

    if((mPortalWaveSelectedWave >= 0) &&
       (static_cast<size_t>(mPortalWaveSelectedWave) < waveList->getItemCount()))
    {
        CEGUI::ListboxItem* item = waveList->getListboxItemFromIndex(mPortalWaveSelectedWave);
        waveList->setItemSelectState(item, true);
        waveList->ensureItemIsVisible(item);
    }

    mPortalWaveRefreshing = false;

    refreshPortalWaveSelectedWave();
}

void EditorMode::refreshPortalWaveSelectedWave()
{
    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");
    CEGUI::Listbox* creatureList = static_cast<CEGUI::Listbox*>(window->getChild("CreatureList"));

    mPortalWaveRefreshing = true;

    creatureList->resetList();
    if((mPortalWaveSelectedWave < 0) ||
       (static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size()))
    {
        window->getChild("SpawnTurnMin")->setText("");
        window->getChild("SpawnTurnMax")->setText("");
        mPortalWaveRefreshing = false;
        return;
    }

    const RoomPortalWaveData& wave = mPortalWaveConfig.mWaves[mPortalWaveSelectedWave];
    window->getChild("SpawnTurnMin")->setText(Helper::toString(wave.mSpawnTurnMin));
    window->getChild("SpawnTurnMax")->setText(Helper::toString(wave.mSpawnTurnMax));

    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    for(uint32_t i = 0; i < wave.mSpawnCreatureClassName.size(); ++i)
    {
        const std::pair<std::string, uint32_t>& p = wave.mSpawnCreatureClassName[i];
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(
            Gui::toCeguiText(Translation::tr("editor.wave.creature_entry",
                {{"class", CreatureDefinition::getDisplayNameOf(p.first)}, {"level", Helper::toString(p.second)}})), i);
        item->setSelectionBrushImage(selImg);
        creatureList->addItem(item);
    }

    mPortalWaveRefreshing = false;
}

void EditorMode::readPortalWaveWindow()
{
    if(mPortalWaveRoomName.empty())
        return;

    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");

    mPortalWaveConfig.mTurnsBetween2Waves = Helper::toUInt32(
        window->getChild("TurnsBetweenWaves")->getText().c_str());
    mPortalWaveConfig.mRangeTilesAttack = Helper::toInt(
        window->getChild("RangeTilesAttack")->getText().c_str());

    CEGUI::Combobox* strategyCb = static_cast<CEGUI::Combobox*>(window->getChild("Strategy"));
    CEGUI::ListboxItem* strategyItem = strategyCb->getSelectedItem();
    if(strategyItem != nullptr)
        mPortalWaveConfig.mStrategy = static_cast<RoomPortalWaveStrategy>(strategyItem->getID());

    mPortalWaveConfig.mTargetTeams.clear();
    std::string teams = window->getChild("TargetTeams")->getText().c_str();
    for(const std::string& team : Helper::split(teams, '/', true))
    {
        // Team 0 is what a seat playing on its own gets, no portal can target it
        int32_t teamId = Helper::toInt(team);
        if(teamId == 0)
            continue;

        mPortalWaveConfig.mTargetTeams.push_back(teamId);
    }

    if((mPortalWaveSelectedWave < 0) ||
       (static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size()))
        return;

    RoomPortalWaveData& wave = mPortalWaveConfig.mWaves[mPortalWaveSelectedWave];
    wave.mSpawnTurnMin = Helper::toInt(window->getChild("SpawnTurnMin")->getText().c_str());
    wave.mSpawnTurnMax = Helper::toInt(window->getChild("SpawnTurnMax")->getText().c_str());
}

bool EditorMode::onPortalWaveSelectionChanged(const CEGUI::EventArgs& /*arg*/)
{
    if(mPortalWaveRefreshing)
        return true;

    // What was typed for the wave that is being left belongs to that wave, so it has to be
    // taken before the selection is allowed to move
    readPortalWaveWindow();

    CEGUI::Listbox* waveList = static_cast<CEGUI::Listbox*>(
        mRootWindow->getChild("EditorPortalWavesWindow/WaveList"));
    CEGUI::ListboxItem* item = waveList->getFirstSelectedItem();
    mPortalWaveSelectedWave = (item == nullptr) ? -1 : static_cast<int32_t>(item->getID());

    // The list itself is left alone: rewriting it here would clear the selection we just read
    refreshPortalWaveSelectedWave();
    return true;
}

bool EditorMode::onPortalWaveAddWave(const CEGUI::EventArgs& /*arg*/)
{
    if(mPortalWaveRoomName.empty())
        return true;

    readPortalWaveWindow();

    // A new wave starts where the last one does, which is a better guess than turn 0 and
    // easier to correct than an empty field
    RoomPortalWaveData wave;
    if(!mPortalWaveConfig.mWaves.empty())
    {
        const RoomPortalWaveData& last = mPortalWaveConfig.mWaves.back();
        wave.mSpawnTurnMin = last.mSpawnTurnMin;
        wave.mSpawnTurnMax = last.mSpawnTurnMax;
    }

    mPortalWaveConfig.mWaves.push_back(wave);
    mPortalWaveSelectedWave = static_cast<int32_t>(mPortalWaveConfig.mWaves.size()) - 1;
    refreshPortalWaveWindow();
    return true;
}

//! \brief Removes the selected wave. The values typed into the window are taken over first, so that the
//! other waves keep what was typed into them.
bool EditorMode::onPortalWaveRemoveWave(const CEGUI::EventArgs& /*arg*/)
{
    if((mPortalWaveSelectedWave < 0) ||
       (static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size()))
        return true;

    readPortalWaveWindow();
    mPortalWaveConfig.mWaves.erase(mPortalWaveConfig.mWaves.begin() + mPortalWaveSelectedWave);
    if(mPortalWaveConfig.mWaves.empty())
        mPortalWaveSelectedWave = -1;
    else if(static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size())
        mPortalWaveSelectedWave = static_cast<int32_t>(mPortalWaveConfig.mWaves.size()) - 1;

    refreshPortalWaveWindow();
    return true;
}

bool EditorMode::onPortalWaveAddCreature(const CEGUI::EventArgs& /*arg*/)
{
    if((mPortalWaveSelectedWave < 0) ||
       (static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size()))
    {
        displayText(Ogre::ColourValue::White, Translation::tr("editor.wave.select_before_add"));
        return true;
    }

    CEGUI::Window* window = mRootWindow->getChild("EditorPortalWavesWindow");
    CEGUI::Combobox* classCb = static_cast<CEGUI::Combobox*>(window->getChild("CreatureClass"));
    CEGUI::ListboxItem* classItem = classCb->getSelectedItem();
    if(classItem == nullptr)
        return true;

    uint32_t level = Helper::toUInt32(window->getChild("CreatureLevel")->getText().c_str());
    if(level < 1)
        level = 1;
    else if(level > MAX_LEVEL)
        level = MAX_LEVEL;

    readPortalWaveWindow();
    // The item text is the name the player sees; the id of the item is the index of the creature class
    const CreatureDefinition* selectedClass = mGameMap->getClassDescription(static_cast<int>(classItem->getID()));
    if(selectedClass == nullptr)
        return true;
    mPortalWaveConfig.mWaves[mPortalWaveSelectedWave].mSpawnCreatureClassName.push_back(
        std::pair<std::string, uint32_t>(selectedClass->getClassName(), level));

    // The wave list shows how many creatures a wave holds, so it changed too
    refreshPortalWaveWindow();
    return true;
}

bool EditorMode::onPortalWaveRemoveCreature(const CEGUI::EventArgs& /*arg*/)
{
    if((mPortalWaveSelectedWave < 0) ||
       (static_cast<size_t>(mPortalWaveSelectedWave) >= mPortalWaveConfig.mWaves.size()))
        return true;

    CEGUI::Listbox* creatureList = static_cast<CEGUI::Listbox*>(
        mRootWindow->getChild("EditorPortalWavesWindow/CreatureList"));
    CEGUI::ListboxItem* item = creatureList->getFirstSelectedItem();
    if(item == nullptr)
    {
        displayText(Ogre::ColourValue::White, Translation::tr("editor.wave.select_creature"));
        return true;
    }

    std::vector<std::pair<std::string, uint32_t>>& creatures =
        mPortalWaveConfig.mWaves[mPortalWaveSelectedWave].mSpawnCreatureClassName;
    uint32_t index = item->getID();
    if(index >= creatures.size())
        return true;

    readPortalWaveWindow();
    creatures.erase(creatures.begin() + index);
    refreshPortalWaveWindow();
    return true;
}

bool EditorMode::onPortalWaveApply(const CEGUI::EventArgs& /*arg*/)
{
    if(mPortalWaveRoomName.empty())
        return true;

    if(!ODClient::getSingleton().isConnected())
        return true;

    readPortalWaveWindow();

    Tile* tile = mGameMap->getTile(mPortalWaveTileX, mPortalWaveTileY);
    if(tile == nullptr)
        return true;

    // The waves belong to the server side room: that is the one the level is saved from, and
    // the tile the window was opened from is how it is named between the two
    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorSetPortalWaveData);
    mGameMap->tileToPacket(clientNotification->mPacket, tile);
    clientNotification->mPacket << mPortalWaveConfig;
    ODClient::getSingleton().queueClientNotification(clientNotification);

    mModifiedMapBit = true;
    displayText(Ogre::ColourValue::White, Translation::tr("editor.wave.changed", {{"room", mPortalWaveRoomName}}));
    return true;
}

bool EditorMode::hidePortalWaveWindow(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("EditorPortalWavesWindow")->hide();
    mPortalWaveRoomName.clear();
    mPortalWaveSelectedWave = -1;
    return true;
}

bool EditorMode::keyPressed(const OIS::KeyEvent &arg)
{
    if(handleScreenshotKey(arg))
        return true;

    if(handleDesktopKey(arg))
        return true;
    // Inject key to the gui currently displayed
    const bool guiHandledKey = CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyDown(
        static_cast<CEGUI::Key::Scan>(arg.key));
    CEGUI::System::getSingleton().getDefaultGUIContext().injectChar(arg.text);

    if(arg.key == OIS::KC_ESCAPE && mCurrentInputMode != InputModeConsole &&
       mCurrentInputMode != InputModeChat && (guiHandledKey || closeTopWindow()))
        return true;

    if (mCurrentInputMode == InputModeChat || mCurrentInputMode == InputModeSave || mCurrentInputMode == InputModeLoad || mCurrentInputMode == InputModeNew)
        return true;

    if (mCurrentInputMode == InputModeConsole)
        return getConsole()->keyPressed(arg);

    // The wave window is made of text fields: while it is up the keyboard belongs to it,
    // otherwise typing a turn number would move the camera around instead. Escape still
    // closes it, as it does for every other window of the editor.
    if(mRootWindow->getChild("EditorPortalWavesWindow")->isVisible())
    {
        if(arg.key == OIS::KC_ESCAPE)
            hidePortalWaveWindow();

        return true;
    }

    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    switch (arg.key)
    {
    case OIS::KC_F5:
        onSaveButtonClickFromOptions();
        break;

    case OIS::KC_F10:
        toggleOptionsWindow();
        break;

    case OIS::KC_F11:
        frameListener.toggleDebugInfo();
        break;

    case OIS::KC_GRAVE:
    case OIS::KC_F12:
        enterConsole();
        break;

    case OIS::KC_LEFT:
    case OIS::KC_A:
        frameListener.moveCamera(CameraManager::Direction::moveLeft);
        break;

    case OIS::KC_RIGHT:
    case OIS::KC_D:
        frameListener.moveCamera(CameraManager::Direction::moveRight);
        break;

    case OIS::KC_UP:
    case OIS::KC_W:
        frameListener.moveCamera(CameraManager::Direction::moveForward);
        break;

    case OIS::KC_DOWN:
    case OIS::KC_S:
        frameListener.moveCamera(CameraManager::Direction::moveBackward);
        break;

    case OIS::KC_Q:
        frameListener.moveCamera(CameraManager::Direction::rotateLeft);
        break;

    case OIS::KC_E:
        frameListener.moveCamera(CameraManager::Direction::rotateRight);
        break;

    case OIS::KC_PGUP:
        frameListener.moveCamera(CameraManager::Direction::rotateUp);
        break;

    case OIS::KC_PGDOWN:
        frameListener.moveCamera(CameraManager::Direction::rotateDown);
        break;

    case OIS::KC_HOME:
        frameListener.moveCamera(CameraManager::Direction::moveUp);
        break;

    case OIS::KC_END:
        frameListener.moveCamera(CameraManager::Direction::moveDown);
        break;

    //Toggle mCurrentFullness
    case OIS::KC_T:
        mCurrentFullness = Tile::nextTileFullness(static_cast<int>(mCurrentFullness));
        updateCursorText();
        break;

    //Cycle the density of the gold tiles to be placed
    case OIS::KC_G:
        mCurrentGoldDensity = Tile::nextGoldDensity(mCurrentGoldDensity);
        updateCursorText();
        break;

    //Toggle selected seat ID
    case OIS::KC_Y:
    {
        int& seatIdSelected = getModeManager().getInputManager().mSeatIdSelected;
        if(getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
            seatIdSelected = mGameMap->previousSeatId(seatIdSelected);
        else
            seatIdSelected = mGameMap->nextSeatId(seatIdSelected);

        updateCursorText();
        updateFlagColor();
        break;
    }

    //Toggle the level given to spawned creatures
    case OIS::KC_L:
        if(getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
        {
            if(--mCurrentCreatureLevel < 1)
                mCurrentCreatureLevel = MAX_LEVEL;
        }
        else if(++mCurrentCreatureLevel > MAX_LEVEL)
        {
            mCurrentCreatureLevel = 1;
        }
        updateCursorText();
        setLevelOfCreaturesInHand();
        break;

    //Toggle mCurrentCreatureIndex
    case OIS::KC_C:
        if( getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            onEditCopy();
        }
        else if(getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
        {
            // Backwards, for when the wanted class is just behind the current one rather
            // than a whole list away
            if(mCurrentCreatureIndex == 0)
                mCurrentCreatureIndex = mGameMap->numClassDescriptions();

            if(mCurrentCreatureIndex > 0)
                --mCurrentCreatureIndex;
        }
        else if(++mCurrentCreatureIndex >= mGameMap->numClassDescriptions())
        {
            mCurrentCreatureIndex = 0;
        }
        updateCursorText();
        break;

    case OIS::KC_V:
        if( getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            onEditPaste();
        }
        break;

    // Edit the waves of the wave portal under the mouse
    case OIS::KC_P:
    {
        InputManager& inputManager = getModeManager().getInputManager();
        askPortalWaveData(mGameMap->getTile(inputManager.mXPos, inputManager.mYPos));
        break;
    }

    // Mark the selected tiles as a region of the level script, Shift + R removes the
    // region under the mouse
    case OIS::KC_R:
        if(getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
            unmarkRegion();
        else
            markRegion();
        break;

    case OIS::KC_DELETE:
        onEditDelete();
        break;
    // Quit the Editor Mode
    case OIS::KC_ESCAPE:
        showQuitMenu();
        break;

    case OIS::KC_1:
    case OIS::KC_2:
    case OIS::KC_3:
    case OIS::KC_4:
    case OIS::KC_5:
    case OIS::KC_6:
    case OIS::KC_7:
    case OIS::KC_8:
    case OIS::KC_9:
    case OIS::KC_0:
        handleHotkeys(arg.key);
        break;

    default:
        break;
    }

    return true;
}

bool EditorMode::keyReleased(const OIS::KeyEvent& arg)
{
    CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyUp(static_cast<CEGUI::Key::Scan>(arg.key));

    if (mCurrentInputMode == InputModeChat || mCurrentInputMode == InputModeConsole)
        return true;

    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    switch (arg.key)
    {
    case OIS::KC_LEFT:
    case OIS::KC_A:
        frameListener.moveCamera(CameraManager::Direction::stopLeft);
        break;

    case OIS::KC_RIGHT:
    case OIS::KC_D:
        frameListener.moveCamera(CameraManager::Direction::stopRight);
        break;

    case OIS::KC_UP:
    case OIS::KC_W:
        frameListener.moveCamera(CameraManager::Direction::stopForward);
        break;

    case OIS::KC_DOWN:
    case OIS::KC_S:
        frameListener.moveCamera(CameraManager::Direction::stopBackward);
        break;

    case OIS::KC_Q:
        frameListener.moveCamera(CameraManager::Direction::stopRotLeft);
        break;

    case OIS::KC_E:
        frameListener.moveCamera(CameraManager::Direction::stopRotRight);
        break;

    case OIS::KC_PGUP:
        frameListener.moveCamera(CameraManager::Direction::stopRotUp);
        break;

    case OIS::KC_PGDOWN:
        frameListener.moveCamera(CameraManager::Direction::stopRotDown);
        break;

    case OIS::KC_HOME:
        frameListener.moveCamera(CameraManager::Direction::stopDown);
        break;

    case OIS::KC_END:
        frameListener.moveCamera(CameraManager::Direction::stopUp);
        break;

    default:
        break;
    }

    return true;
}

void EditorMode::handleHotkeys(OIS::KeyCode keycode)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();
    InputManager& inputManager = mModeManager->getInputManager();

    // keycode minus two because the codes are shifted by two against the actual number
    unsigned int keynumber = keycode - 2;

    if (getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
    {
        inputManager.mHotkeyLocationIsValid[keynumber] = true;
        inputManager.mHotkeyLocation[keynumber].vv  = frameListener.getCameraManager()
        ->getActiveCameraNode()->getPosition();
        inputManager.mHotkeyLocation[keynumber].qq  = frameListener.getCameraManager()
        ->getActiveCameraNode()->getOrientation();
        inputManager.mHotkeyLocation[keynumber].qq2  = frameListener.getCameraManager()
        ->getActiveCameraNode()->getChild(0)->getOrientation();        
    }
    else if (inputManager.mHotkeyLocationIsValid[keynumber])
    {
        frameListener.getCameraManager()->getActiveCameraNode()
        ->setPosition(inputManager.mHotkeyLocation[keynumber].vv);
        frameListener.getCameraManager()->getActiveCameraNode()
        ->setOrientation(  inputManager.mHotkeyLocation[keynumber].qq);
        frameListener.getCameraManager()->getActiveCameraNode()
        ->getChild(0)->setOrientation(  inputManager.mHotkeyLocation[keynumber].qq2);                
    }
}

void EditorMode::onEditCopy()
{

    ClientNotification* notif1 = new ClientNotification(ClientNotificationType::editorAskCreateDraggableTileContainer);
         
    notif1->mPacket << static_cast<int>(mTileMarker.getMaxX() - mTileMarker.getMinX() + 1);
    notif1->mPacket << static_cast<int>(mTileMarker.getMaxY() - mTileMarker.getMinY() + 1);
    notif1->mPacket << static_cast<int>(std::min(mTileMarker.mark.x,mTileMarker.point.x));
    notif1->mPacket << static_cast<int>(std::min(mTileMarker.mark.y,mTileMarker.point.y));
    notif1->mPacket << static_cast<int>(mTileMarker.getMinX());
    notif1->mPacket << static_cast<int>(mTileMarker.getMinY());
    notif1->mPacket << static_cast<int>(mTileMarker.getMaxX());
    notif1->mPacket << static_cast<int>(mTileMarker.getMaxY());
         
        
    ODClient::getSingleton().queueClientNotification(notif1);
        

        

    // demand from server recreating of all gameEntities ( since we created the traps and tiles ...)             

}


void EditorMode::onEditPaste()
{
    if(draggableTileContainer!=nullptr)
    {
        mGameMap->askServerCopyTilesWithOffsetFrom(*draggableTileContainer,0,0,
                                                   draggableTileContainer->getMapSizeX(),draggableTileContainer->getMapSizeY(),
                                                   draggableTileContainer->getPosition().x, draggableTileContainer->getPosition().y );

        mGameMap->askServerCopyRoomsWithOffsetFrom(*draggableTileContainer,0,0,
                                                   draggableTileContainer->getMapSizeX(),draggableTileContainer->getMapSizeY(),
                                                   draggableTileContainer->getPosition().x, draggableTileContainer->getPosition().y );        

        mGameMap->askServerCopyTrapsWithOffsetFrom(*draggableTileContainer,0,0,
                                                   draggableTileContainer->getMapSizeX(),draggableTileContainer->getMapSizeY(),
                                                   draggableTileContainer->getPosition().x, draggableTileContainer->getPosition().y );


        
        mModifiedMapBit = true;
    }
}

//! \brief Deletes the pasted block; a drag of it can no longer be in progress.
void EditorMode::onEditDelete()
{
    // The block is gone once the server answers, so the next mouse move must not try to round its position
    mModeManager->getInputManager().mMouseDownOnDraggableTileContainer = false;

    ClientNotification* notif1 = new ClientNotification(ClientNotificationType::editorAskDeleteDraggableTileContainer);
    ODClient::getSingleton().queueClientNotification(notif1);
}

namespace
{
    //! \brief The colour of the frame drawn around a region marker of the level script (RGBA)
    const uint32_t REGION_FRAME_COLOUR_RGBA = 0x00FF99FF;

    //! \brief How far the frame of a region reaches beyond the centres of its border tiles, in tiles
    const Ogre::Real REGION_FRAME_MARGIN = 0.5;

    //! \brief The height of the frame of a region marker above the floor
    const Ogre::Real REGION_FRAME_HEIGHT = 1.0;
}

void EditorMode::askRegionEdit(EditorRegionOperation operation, const std::string& name,
    int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorRegionEdit);
    clientNotification->mPacket << static_cast<int32_t>(operation) << name << x1 << y1 << x2 << y2;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

void EditorMode::setRegions(const std::vector<LevelScriptRegion>& regions)
{
    mGameMap->getLevelScript().setRegions(regions);
}

void EditorMode::markRegion()
{
    if(!mTileMarker.isVisible)
    {
        displayText(Ogre::ColourValue::White, Translation::tr("editor.region.mark_first"));
        return;
    }

    int32_t x1 = static_cast<int32_t>(mTileMarker.getMinX());
    int32_t y1 = static_cast<int32_t>(mTileMarker.getMinY());
    int32_t x2 = static_cast<int32_t>(mTileMarker.getMaxX());
    int32_t y2 = static_cast<int32_t>(mTileMarker.getMaxY());
    std::string name = mGameMap->getLevelScript().getFreeRegionName();
    askRegionEdit(EditorRegionOperation::set, name, x1, y1, x2, y2);

    mModifiedMapBit = true;
    std::map<std::string, std::string> values;
    values["name"] = name;
    values["x1"] = Helper::toString(x1);
    values["y1"] = Helper::toString(y1);
    values["x2"] = Helper::toString(x2);
    values["y2"] = Helper::toString(y2);
    displayText(Ogre::ColourValue::White, Translation::tr("editor.region.set", values));
}

void EditorMode::unmarkRegion()
{
    InputManager& inputManager = getModeManager().getInputManager();
    std::string name = mGameMap->getLevelScript().getRegionNameAt(inputManager.mXPos, inputManager.mYPos);
    if(name.empty())
    {
        displayText(Ogre::ColourValue::White, Translation::tr("editor.region.point_at"));
        return;
    }

    askRegionEdit(EditorRegionOperation::remove, name, 0, 0, 0, 0);
    mModifiedMapBit = true;
    displayText(Ogre::ColourValue::White, Translation::tr("editor.region.removed", {{"name", name}}));
}


//! Rendering methods
void EditorMode::onFrameStarted(const Ogre::FrameEvent& evt)
{
    // The markers live on the server with the level script, so the editor asks for them once
    // the level has arrived.
    if(!mRegionsRequested && ODClient::getSingleton().isConnected() && (mGameMap->getMapSizeX() > 0))
    {
        mRegionsRequested = true;
        askRegionEdit(EditorRegionOperation::list, std::string(), 0, 0, 0, 0);
    }

    for(const LevelScriptRegion& region : mGameMap->getLevelScript().getRegions())
    {
        Ogre::AxisAlignedBox box(
            Ogre::Vector3(static_cast<Ogre::Real>(std::min(region.mX1, region.mX2)) - REGION_FRAME_MARGIN,
                          static_cast<Ogre::Real>(std::min(region.mY1, region.mY2)) - REGION_FRAME_MARGIN, 0.0),
            Ogre::Vector3(static_cast<Ogre::Real>(std::max(region.mX1, region.mX2)) + REGION_FRAME_MARGIN,
                          static_cast<Ogre::Real>(std::max(region.mY1, region.mY2)) + REGION_FRAME_MARGIN,
                          REGION_FRAME_HEIGHT));
        Ogre::ColourValue regionColour;
        regionColour.setAsRGBA(REGION_FRAME_COLOUR_RGBA);
        DebugDrawer::getSingleton().drawCuboid(box.getAllCorners().data(), regionColour, false);
    }
    if( mTileMarker.isVisible )
    {
        Ogre::ColourValue cv;
        cv.setAsRGBA(0x77333300);
        DebugDrawer::getSingleton().drawCuboid(mTileMarker.getAABB()
                                               .getAllCorners().data(), cv, true);

    }
    DebugDrawer::getSingleton().build();
    updateLevelNameText();
    GameEditorModeBase::onFrameStarted(evt);
}

void EditorMode::onFrameEnded(const Ogre::FrameEvent& evt)
{
    DebugDrawer::getSingleton().clear();
}

//! \brief Answers the buttons of the editor; a placed worker, fighter or map light plays the place sound.
void EditorMode::notifyGuiAction(GuiAction guiAction)
{
    switch(guiAction)
    {
            case GuiAction::ButtonPressedCreatureWorker:
            {
                if(ODClient::getSingleton().isConnected())
                {
                    ClientNotification *clientNotification = new ClientNotification(
                        ClientNotificationType::editorCreateWorker);
                    clientNotification->mPacket << getModeManager().getInputManager().mSeatIdSelected;
                    clientNotification->mPacket << mCurrentCreatureLevel;
                    ODClient::getSingleton().queueClientNotification(clientNotification);
                    SoundEvents::playInterface(SoundInterface::EditorPlace);
                }
                break;
            }
            case GuiAction::ButtonPressedCreatureFighter:
            {
                if(ODClient::getSingleton().isConnected())
                {
                    const CreatureDefinition* def = mGameMap->getClassDescription(mCurrentCreatureIndex);
                    if(def == nullptr)
                    {
                        OD_LOG_ERR("unexpected null CreatureDefinition mCurrentCreatureIndex=" + Helper::toString(mCurrentCreatureIndex));
                        break;
                    }
                    ClientNotification *clientNotification = new ClientNotification(
                        ClientNotificationType::editorCreateFighter);
                    clientNotification->mPacket << getModeManager().getInputManager().mSeatIdSelected;
                    clientNotification->mPacket << def->getClassName();
                    clientNotification->mPacket << mCurrentCreatureLevel;
                    ODClient::getSingleton().queueClientNotification(clientNotification);
                    SoundEvents::playInterface(SoundInterface::EditorPlace);
                }
                break;
            }
            case GuiAction::ButtonPressedMapLight:
            {
                if(ODClient::getSingleton().isConnected())
                {
                    ClientNotification *clientNotification = new ClientNotification(
                        ClientNotificationType::editorAskCreateMapLight);
                    ODClient::getSingleton().queueClientNotification(clientNotification);
                    SoundEvents::playInterface(SoundInterface::EditorPlace);
                }
                break;
            }
            case GuiAction::ButtonPressedBoxMana:
            {
                askCreateGiftBox(GiftBoxType::mana);
                break;
            }
            case GuiAction::ButtonPressedBoxGold:
            {
                askCreateGiftBox(GiftBoxType::gold);
                break;
            }
            case GuiAction::ButtonPressedBoxRevealMap:
            {
                askCreateGiftBox(GiftBoxType::revealMap);
                break;
            }
            case GuiAction::ButtonPressedBoxLevelUp:
            {
                askCreateGiftBox(GiftBoxType::levelUp);
                break;
            }
            case GuiAction::ButtonPressedBoxHealAll:
            {
                askCreateGiftBox(GiftBoxType::healAll);
                break;
            }
            case GuiAction::ButtonPressedBoxMakeSafe:
            {
                askCreateGiftBox(GiftBoxType::makeSafe);
                break;
            }
            case GuiAction::ButtonPressedBoxWeakenWalls:
            {
                askCreateGiftBox(GiftBoxType::weakenWalls);
                break;
            }
            case GuiAction::ButtonPressedBoxStunWorkers:
            {
                askCreateGiftBox(GiftBoxType::stunWorkers);
                break;
            }
            case GuiAction::ButtonPressedBoxReceiveWorkers:
            {
                askCreateGiftBox(GiftBoxType::receiveWorkers);
                break;
            }
            case GuiAction::ButtonPressedBoxMakeHappy:
            {
                askCreateGiftBox(GiftBoxType::makeHappy);
                break;
            }
            case GuiAction::ButtonPressedBoxMakeUnhappy:
            {
                askCreateGiftBox(GiftBoxType::makeUnhappy);
                break;
            }
            case GuiAction::ButtonPressedBoxKillCreatures:
            {
                askCreateGiftBox(GiftBoxType::killCreatures);
                break;
            }
            default:
                break;
    }
}

//! \brief Populates server-resolved item choices in the same order as the shared catalogue, the item names in the
//! chosen language.
void EditorMode::initialiseItemBoxControls()
{
    CEGUI::Combobox* choices = static_cast<CEGUI::Combobox*>(mRootWindow->getChild("MainTabControl/Boxes/ItemBoxContent"));
    choices->resetList();
    mItemBoxContents = {"RandomEpic", "RandomRare", "RandomCommon"};
    std::vector<std::string> labels = mItemBoxContents;
    for(const ItemDefinition* definition : ConfigManager::getSingleton().getItems())
        for(uint32_t index = 0; index < 4; ++index)
        {
            const Quality quality = static_cast<Quality>(index);
            const ItemQuality& values = definition->getQuality(quality);
            if(!values.mAvailable) continue;
            mItemBoxContents.push_back(definition->getId() + " " + qualityName(quality));
            labels.push_back(definition->getDisplayText(quality) + " (" + qualityName(quality) + ")");
        }
    for(size_t index = 0; index < labels.size(); ++index)
    {
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::toCeguiText(labels[index]),
            static_cast<uint32_t>(index));
        item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
        choices->addItem(item);
    }
    choices->setItemSelectState(choices->getListboxItemFromIndex(0), true);
    choices->setText(labels.front());
    addEventConnection(choices->subscribeEvent(CEGUI::Combobox::EventDropListDisplayed,
        CEGUI::Event::Subscriber(&EditorMode::positionItemBoxChoices, this)));
    addEventConnection(mRootWindow->getChild("MainTabControl/Boxes/ItemBoxButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&EditorMode::createSelectedItem, this)));
    addEventConnection(mRootWindow->getChild("MainTabControl/Boxes/ItemBagButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&EditorMode::createSelectedItem, this)));
}

//! \brief Fits the open list above the bottom toolbar; the skin retains its normal closed editbox height.
bool EditorMode::positionItemBoxChoices(const CEGUI::EventArgs& event)
{
    CEGUI::Combobox* choices = static_cast<CEGUI::Combobox*>(
        static_cast<const CEGUI::WindowEventArgs&>(event).window);
    CEGUI::ComboDropList* list = choices->getDropList();
    const float height = std::min(200.0f * getModeManager().getGui().getLayoutScale(),
        choices->getPixelPosition().d_y);
    list->setClippedByParent(false);
    list->setAlwaysOnTop(true);
    list->setArea(CEGUI::UVector2(CEGUI::UDim(0, 0), CEGUI::UDim(0, -height)),
        CEGUI::USize(CEGUI::UDim(1, 0), CEGUI::UDim(0, height)));
    return true;
}

//! \brief Uses the selected entry for either a box or bag, leaving the complete roll to the server.
bool EditorMode::createSelectedItem(const CEGUI::EventArgs& event)
{
    CEGUI::Combobox* choices = static_cast<CEGUI::Combobox*>(mRootWindow->getChild("MainTabControl/Boxes/ItemBoxContent"));
    const CEGUI::ListboxItem* selected = choices->getSelectedItem();
    if(selected == nullptr || selected->getID() >= mItemBoxContents.size()) return true;
    const CEGUI::WindowEventArgs& args = static_cast<const CEGUI::WindowEventArgs&>(event);
    askCreateGiftBox(GiftBoxType::item, mItemBoxContents[selected->getID()], args.window->getName() == "ItemBagButton");
    return true;
}

//! \brief Keeps the existing gift-box request payload unchanged for existing box types.
void EditorMode::askCreateGiftBox(GiftBoxType type)
{
    askCreateGiftBox(type, std::string(), false);
}

//! \brief Adds the content selection and placement flag only for the new item-box type.
void EditorMode::askCreateGiftBox(GiftBoxType type, const std::string& content, bool placeBag)
{
    if(!ODClient::getSingleton().isConnected())
        return;
    if(type == GiftBoxType::item && content.empty())
        return;

    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorCreateGiftBox);
    clientNotification->mPacket << static_cast<int32_t>(type);
    if(type == GiftBoxType::item)
        clientNotification->mPacket << content << placeBag;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Opens the New dialog with an empty message line and switches the input to the dialog.
bool EditorMode::showNewLevelDialog(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText("");
    mRootWindow->getChild("LevelWindowFrame")->show();
    mCurrentInputMode = InputModeNew;
    return true;
}

bool EditorMode::hideNewLevelDialog(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("LevelWindowFrame")->hide();
    mCurrentInputMode = InputModeNormal;
    return true;
}


bool EditorMode::toggleOptionsWindow(const CEGUI::EventArgs& /*arg*/)
{
    CEGUI::Window* options = mRootWindow->getChild("EditorOptionsWindow");
    if (options == nullptr)
        return true;

    if (options->isVisible())
        options->hide();
    else
        options->show();
    return true;
}

bool EditorMode::showSettingsFromOptions(const CEGUI::EventArgs& /*e*/)
{
    mRootWindow->getChild("EditorOptionsWindow")->hide();
    mSettings.show();
    return true;
}

bool EditorMode::showQuitMenuFromOptions(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("ConfirmExit")->show();
    mRootWindow->getChild("EditorOptionsWindow")->hide();
    return true;
}

//! \brief Asks the server to save the map from the options window. The map counts as saved only when the request
//! was sent.
bool EditorMode::onSaveButtonClickFromOptions(const CEGUI::EventArgs& /*arg*/)
{
    if(ODClient::getSingleton().isConnected())
    {
        // Send a message to the server telling it we want to drop the creature
        ClientNotification *clientNotification = new ClientNotification(
            ClientNotificationType::askSaveMap);
        clientNotification->mPacket << std::string() << std::string();
        ODClient::getSingleton().queueClientNotification(clientNotification);
        mModifiedMapBit = false;
    }
    return true;
}

bool EditorMode::showQuitMenu(const CEGUI::EventArgs& /*arg*/)
{
    //TODO: Test whether the level was modified and ask accordingly.
    mRootWindow->getChild("ConfirmExit")->show();
    return true;
}

bool EditorMode::hideQuitMenu(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("ConfirmExit")->hide();
    return true;
}

bool EditorMode::hideConfirmMenu(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("ConfirmLoad")->hide();
    return true;
}
bool EditorMode::onYesConfirmMenu(const CEGUI::EventArgs& /*arg*/)
{
    uninstallRecentlyUsedFilesButtons();
    installRecentlyUsedFilesButtons();
    return loadLevelFromFile(dialogFullPath);
}

//! \brief Drops what belongs to the level that was open before a load or a new level: the copy block of the client,
//! the tile marker and selection, the selected seat (back to the seat of the local player) and the wave window.
void EditorMode::resetStateAfterLevelChange()
{
    if(draggableTileContainer != nullptr)
    {
        delete draggableTileContainer;
        draggableTileContainer = nullptr;
    }
    mModeManager->getInputManager().mMouseDownOnDraggableTileContainer = false;
    mTileMarker.isVisible = false;
    unselectAllTiles();
    hidePortalWaveWindow();

    // The seats of the old level are gone: the selection goes back to the seat of the local player
    // and, when there is none yet, to a seat that exists in the new level
    Player* player = mGameMap->getLocalPlayer();
    int& seatIdSelected = getModeManager().getInputManager().mSeatIdSelected;
    if((player != nullptr) && (player->getSeat() != nullptr))
        seatIdSelected = player->getSeat()->getId();
    else if(mGameMap->getSeatById(seatIdSelected) == nullptr && !mGameMap->getSeats().empty())
        seatIdSelected = mGameMap->getSeats().front()->getId();
    updateFlagColor();
    updateCursorText();
}

//! \brief Brings the editor view back after the console was left. Only the sheet, the focus and the displays are
//! restored: the selected seat and the paths of the file dialogs stay as they are.
void EditorMode::restoreAfterConsole()
{
    getModeManager().getGui().loadGuiSheet(Gui::editorModeGui);
    giveFocus();
    updateFlagColor();
    updateCursorText();
}

//! \brief Replaces the editor map while using its existing status text for the loading screen. A shipped level
//! without the hidden option, or a changed one, is refused with a message and the open level stays.
bool EditorMode::loadLevelFromFile(const std::string& fileName)
{
    // A shipped level opens only with the hidden option, and a changed one never: refused before the open level is
    // torn down (the server start checks it again)
    std::string refusal;
    if(!MapHandler::checkEditorMayOpen(fileName, refusal))
    {
        displayText(Ogre::ColourValue::White, Translation::resolve(refusal));
        mRootWindow->getChild("ConfirmLoad")->hide();
        return true;
    }

    // Ogre::MaterialManager::getSingletonPtr()->unload("LiftedGold");    
    RenderManager::removeLiftedGoldMaterials();
    // The frame loop keeps drawing the depth pre-pass target until it is taken out: removing only its camera
    // left a viewport on a destroyed camera (initGameRenderer makes a new target for the loaded level)
    RenderManager::getSingleton().destroySmokeRenderTarget();

    // A failed earlier load or new level can have left the culling manager null
    if(mMainCullingManager != nullptr)
        mMainCullingManager->stopTileCulling(mCameraTilesIntersections);
    // eliminating the race condition
    MiniMap* mm;
    mm = mMiniMap;
    mMiniMap = nullptr;
    delete mm;

    CullingManager* cc;
    cc = mMainCullingManager;
    mMainCullingManager = nullptr;
    delete cc;
    
    // Delete the potential pending event messages
    for (EventMessage* message : mEventMessages)
        delete message;
    
    mEventMessages.clear();
    
    if(ODClient::getSingleton().isConnected())
        ODClient::getSingleton().disconnect(mKeepReplayAtDisconnect);
    if(ODServer::getSingleton().isConnected())
        ODServer::getSingleton().stopServer();

    LoadingScreen loading(mRootWindow->getChild("MenuEditorLoad/LevelWindowFrame/MapDescriptionText"));

    // Now that the server is stopped, we can clear the client game map
    mGameMap->clearAll();
    ConfigManager& config = ConfigManager::getSingleton();    
    std::string nickname = config.getGameValue(Config::NICKNAME, std::string(), false);
    if(!ODServer::getSingleton().startServer(nickname, fileName, ServerMode::ModeEditor, false))
    {
        OD_LOG_ERR("Could not start server for editor !!!");
        return true;
    }

    int port = ODServer::getSingleton().getNetworkPort();
    uint32_t timeout = ConfigManager::getSingleton().getClientConnectionTimeout();
    std::string replayFilename = ResourceManager::getSingleton().getReplayDataPath()
        + ResourceManager::getSingleton().buildReplayFilename();
    // We connect ourself
    if(!ODClient::getSingleton().connect("localhost", port, timeout, replayFilename))
    {
        OD_LOG_ERR("Could not connect to server for editor !!!");
        return true;
    }
    ODClient::getSingleton().processClientSocketMessages(75);
    ODClient::getSingleton().processClientNotifications();
    uninstallSeatsMenuButtons();
    installSeatsMenuButtons();
    mGameMap = ODFrameListener::getSingletonPtr()->getClientGameMap();
    mMiniMap = MiniMap::createMiniMap(mRootWindow->getChild(Gui::MINIMAP));
    mMainCullingManager = new CullingManager(mGameMap, CullingType::SHOW_MAIN_WINDOW);
    mMainCullingManager->startTileCulling(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera(), mCameraTilesIntersections);
    resetStateAfterLevelChange();
    mRootWindow->getChild("ConfirmLoad")->hide();
    mModifiedMapBit = false;
    addToRecentlyUsed(fileName);
    uninstallRecentlyUsedFilesButtons();
    installRecentlyUsedFilesButtons();
    loading.continueLoading();
    return true;
}


//! \brief Asks the server to save the map where it was loaded from. The map counts as saved only when the request
//! was sent.
bool EditorMode::quickSavePopUpMenu(const CEGUI::EventArgs& /*arg*/)
{
    if(ODClient::getSingleton().isConnected())
    {
        // Send a message to the server telling it we want to drop the creature
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSaveMap,
            std::string(), std::string());
        mModifiedMapBit = false;
    }
    return true;
}

bool EditorMode::showEditorLoadMenu(const CEGUI::EventArgs& /*arg*/)
{
    //TODO: Test whether the level was modified and ask accordingly.
    mRootWindow->getChild("MenuEditorLoad")->show();
    mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->activate();
    mCurrentInputMode = InputModeLoad;
    return true;
}

bool EditorMode::showEditorSaveMenu(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("MenuEditorSave")->show();
    mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
    ->getChild("FilePath")->activate();
    mCurrentInputMode = InputModeSave;
    return true;
}


bool EditorMode::hideEditorLoadMenu(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("MenuEditorLoad")->hide();
    mCurrentInputMode = InputModeNormal;
    return true;
}


bool EditorMode::hideEditorSaveMenu(const CEGUI::EventArgs& /*arg*/)
{
    mRootWindow->getChild("MenuEditorSave")->hide();
    mCurrentInputMode = InputModeNormal;
    return true;
}


bool EditorMode::onClickYesQuitMenu(const CEGUI::EventArgs& /*arg*/)
{
    mModeManager->requestMode(AbstractModeManager::MENU_MAIN);
    return true;
}

//! \brief Lists the folder of the load browser; levels of both extensions are marked, shipped levels are left out
//! without the hidden option.
bool EditorMode::loadMenuFilePathTextChanged( const CEGUI::EventArgs& /*arg*/)
{

    CEGUI::String ss = mRootWindow->getChild("MenuEditorLoad")
    ->getChild("LevelWindowFrame")->getChild("FilePath")->getText();
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>
    (mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("LevelSelect"));


    path pp (ss.c_str());

    try
    {
        if (exists(pp))
        {
            if (is_directory(pp))
            {
                levelSelectList->resetList();
                
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem("../");
                item->setID(00);
                item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
                levelSelectList->addItem(item);
                int nn = 1;
                for (directory_entry& xx : directory_iterator(pp))
                {
                    if(!(isFileHidden(xx.path())
                         && !isCheckboxSelected("MenuEditorLoad/LevelWindowFrame/HiddenFiles")))
                    {
                        if(xx.path().has_extension() && MapHandler::isLevelFileExtension(xx.path().extension().string()))
                        {
                            // Shipped levels are not offered without the hidden option EditOfficialLevels
                            if(!MapHandler::isEditOfficialLevelsEnabled()
                                && MapHandler::isOfficialLevelPath(xx.path().string()))
                            {
                                continue;
                            }
                            // The fixtures of the checks are never offered
                            if(MapHandler::isHiddenFixtureLevelPath(xx.path().string()))
                                continue;
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(1,0.64,0), nn);
                        }
                    
                        else if(is_regular_file(xx.path())
                                && !isCheckboxSelected("MenuEditorLoad/LevelWindowFrame/OnlyLevel") )
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(0,1,0), nn);
                        }
                        else if(is_directory(xx.path()))
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(0,0,1), nn);
                        }                    
                        else if(!isCheckboxSelected("MenuEditorLoad/LevelWindowFrame/OnlyLevel"))
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(1,0,0), nn);
                        }
                    }
                }
            }
        }
    }

    catch (const filesystem_error& ex)
    {
        std::cerr << ex.what() << '\n';
    }    
    return true;
}

//! \brief Opens a folder of the load browser or shows the description of a level of either extension.
bool EditorMode::loadMenuLevelSelectSelected(const CEGUI::EventArgs& /*arg*/)
{
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("LevelSelect"));
    CEGUI::Editbox* levelEditBox = static_cast<CEGUI::Editbox*>(mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("FilePath"));
    CEGUI::EventArgs args;
    CEGUI::String ss = mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("FilePath")->getText();

    path ll (levelEditBox->getText().c_str());

    levelSelectList->getFirstSelectedItem();
    if(levelSelectList->getFirstSelectedItem())
    {
        path pp (levelSelectList->getFirstSelectedItem()->getText().c_str());
        if(levelSelectList->getFirstSelectedItem()->getID() ==0)
        {
            levelEditBox->setText((ll.parent_path().generic_string()));
            levelEditBox->fireEvent(CEGUI::Editbox::EventTextAccepted,args);               
        }

        else if(pp.has_extension() && MapHandler::isLevelFileExtension(pp.extension().string()))
        {
            CEGUI::Window* descTxt =  mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame/MapDescriptionText");
            LevelInfo levelInfo;
            std::string fullPath = (levelEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText()).c_str();
            if(MapHandler::getMapInfo( fullPath , levelInfo))
                descTxt->setText(levelInfo.mLevelDescription);
            else
                descTxt->setText(Gui::trCegui("editor.invalid_map"));        
        }
    
        else if(is_directory(path((levelEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText()).c_str())))
        {
            levelEditBox->setText(levelEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText());
            levelEditBox->fireEvent(CEGUI::Editbox::EventTextAccepted,args);
        }
        return true;        
    }
    else
        return false;
}


//! \brief Loads a level of either extension that was double clicked in the load browser.
bool EditorMode::loadMenuLevelDoubleClicked(const CEGUI::EventArgs& /*arg*/)
{
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("LevelSelect"));
    CEGUI::Editbox* levelEditBox = static_cast<CEGUI::Editbox*>(mRootWindow->getChild("MenuEditorLoad")->getChild("LevelWindowFrame")->getChild("FilePath"));
    CEGUI::EventArgs args;
    if(levelSelectList->getFirstSelectedItem())
    {
        path pp (levelSelectList->getFirstSelectedItem()->getText().c_str());
        if(pp.has_extension() && MapHandler::isLevelFileExtension(pp.extension().string()))
        {
            loadMenuAskForConfirmation((levelEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText()).c_str());
        }
        return true;        
    }
    else
        return false;
}

void EditorMode::addToRecentlyUsed(const std::string& fileName)
{
    boost::filesystem::path pp (fileName.c_str());
    if(std::find(ConfigManager::getSingleton().getRecentlyUsedFiles().begin(), ConfigManager::getSingleton().getRecentlyUsedFiles().end(),pp)==ConfigManager::getSingleton().getRecentlyUsedFiles().end())    
    {
        ConfigManager::getSingleton().getRecentlyUsedFiles().push_back(pp);
    }

}

void EditorMode::loadMenuAskForConfirmation(const std::string& fileName)
{
    dialogFullPath = fileName;
    if(mModifiedMapBit)
        mRootWindow->getChild("ConfirmLoad")->show();
    else
    {
        loadLevelFromFile(dialogFullPath);
    }
}

//! \brief Asks the server to save the map under the name of the save menu. The map counts as saved only when the
//! request was sent (connected, and the folder exists) with a name that names a file; the server refuses any other
//! name with a message.
bool EditorMode::saveMenuSaveButtonClicked(const CEGUI::EventArgs& /*arg*/)
{

    std::string filePath  = mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("FilePath")->getText().c_str();
    std::string fileName = mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("FileName")->getText().c_str();
    path pp (filePath.c_str());
    if(ODClient::getSingleton().isConnected() && exists(pp))
    {
        // Send a message to the server telling it we want to drop the creature
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSaveMap,filePath, fileName);
        if(LevelFileNameInput::namesFile(fileName))
            mModifiedMapBit = false;
    }
    return true;
}

//! \brief Lists the folder of the save browser; levels of both extensions are marked.
bool EditorMode::saveMenuFilePathTextChanged(const CEGUI::EventArgs& /*arg*/)
{

    CEGUI::String ss = mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("FilePath")->getText();
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>(mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("LevelSelect"));


    path pp (ss.c_str());

    try
    {
        if (exists(pp))
        {
            if (is_directory(pp))
            {
                levelSelectList->resetList();
                
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem("../");
                item->setID(00);
                item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
                levelSelectList->addItem(item);
                int nn = 1;
                for (directory_entry& xx : directory_iterator(pp))
                {
                    if(!(isFileHidden(xx.path()) && !isCheckboxSelected("MenuEditorSave/LevelWindowFrame/HiddenFiles")))
                    {
                        if(xx.path().has_extension() && MapHandler::isLevelFileExtension(xx.path().extension().string()))
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(1,0.64,0), nn);
                        }
                    
                        else if(is_regular_file(xx.path()) &&  !isCheckboxSelected("MenuEditorSave/LevelWindowFrame/OnlyLevel") )
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(0,1,0), nn);
                        }
                        else if(is_directory(xx.path()))
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(0,0,1), nn);
                        }                    
                        else if(!isCheckboxSelected("MenuEditorSave/LevelWindowFrame/OnlyLevel"))
                        {
                            addPathNameToList(xx, levelSelectList, CEGUI::Colour(1,0,0), nn);
                        }
                    }
                }
            }
        }
    }

    catch (const filesystem_error& ex)
    {
        std::cerr << ex.what() << '\n';
    }    
    return true;
}

bool EditorMode::saveMenuFileNameTextChanged(const CEGUI::EventArgs& /*arg*/)
{

    return true;
}

//! \brief Opens a folder of the save browser or takes the name of a level of either extension.
bool EditorMode::saveMenuLevelSelectSelected(const CEGUI::EventArgs& /*arg*/)
{
    CEGUI::Listbox* levelSelectList = static_cast<CEGUI::Listbox*>
        (mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("LevelSelect"));
    CEGUI::Editbox* levelPathEditBox = static_cast<CEGUI::Editbox*>
        (mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("FilePath"));
    CEGUI::Editbox* levelNameEditBox = static_cast<CEGUI::Editbox*>
        (mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")->getChild("FileName"));    
    CEGUI::EventArgs args;
    CEGUI::String ss = mRootWindow->getChild("MenuEditorSave")->getChild("LevelWindowFrame")
        ->getChild("FilePath")->getText();

    path ll (levelPathEditBox->getText().c_str());

    if(levelSelectList->getFirstSelectedItem())
    {
        path pp (levelSelectList->getFirstSelectedItem()->getText().c_str());
        if(levelSelectList->getFirstSelectedItem()->getID() ==0)
        {
            levelPathEditBox->setText(ll.parent_path().generic_string());
            levelPathEditBox->fireEvent(CEGUI::Editbox::EventTextAccepted,args);               
        }

        else if(pp.has_extension() && MapHandler::isLevelFileExtension(pp.extension().string()))
        {
            levelNameEditBox->setText(pp.generic_string());
            levelNameEditBox->fireEvent(CEGUI::Editbox::EventTextAccepted,args);                  
        }
    
        else if(is_directory(path((levelPathEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText()).c_str())))
        {
            levelPathEditBox->setText(levelPathEditBox->getText() + "/" + levelSelectList->getFirstSelectedItem()->getText());
            levelPathEditBox->fireEvent(CEGUI::Editbox::EventTextAccepted,args);
        }
        return true;        
    }
    else
        return false;
}



void EditorMode::selectCreature( unsigned ii, CEGUI::EventArgs args)
{
    mCurrentCreatureIndex = ii;
    updateCursorText();
}

void EditorMode::refreshGuiSkill()
{
    // We show/hide the icons depending on available skills
    CEGUI::Window* guiSheet = mRootWindow;

    SkillManager::listAllSkills([&](const std::string& skillButtonName, const std::string& castButtonName,
        const std::string& skillProgressBarName, SkillType resType)
    {
        // A keeper skill has no cast button (its name is empty), and the editor has no spells tab, so the spells'
        // cast buttons are not in its sheet
        if(!castButtonName.empty() && guiSheet->isChild(castButtonName))
            guiSheet->getChild(castButtonName)->show();
    });


    // We also display the editor only buttons
    guiSheet->getChild(Gui::BUTTON_TEMPLE)->show();
    guiSheet->getChild(Gui::BUTTON_PORTAL)->show();
    guiSheet->getChild(Gui::BUTTON_PORTAL_WAVE)->show();
}

void EditorMode::connectTileSelect(const std::string& buttonName, TileVisual tileVisual)
{
    addEventConnection(
        mRootWindow->getChild(buttonName)->subscribeEvent(
          CEGUI::PushButton::EventClicked,
          CEGUI::Event::Subscriber(TileSelector{tileVisual, mPlayerSelection, *this})
        )
    );
}

void EditorMode::updateFlagColor()
{
    Seat* seat = mGameMap->getSeatById(getModeManager().getInputManager().mSeatIdSelected);
    if(seat == nullptr)
        return;
    std::string colorStr = Helper::getImageColoursStringFromColourValue(seat->getColorValue());
    mRootWindow->getChild("HorizontalPipe/SeatIdDisplay/Icon")->setProperty("ImageColours", colorStr);
}

void EditorMode::selectSquaredTiles(int tileX1, int tileY1, int tileX2, int tileY2)
{
    // Loop over the tiles in the rectangular selection region and set their setSelected flag accordingly.
    std::vector<Tile*> affectedTiles = mGameMap->rectangularRegion(tileX1,
        tileY1, tileX2, tileY2);

    selectTiles(affectedTiles);
}

void EditorMode::selectTiles(const std::vector<Tile*> tiles)
{
    unselectAllTiles();

    Player* player = mGameMap->getLocalPlayer();
    for(Tile* tile : tiles)
    {
        tile->setSelected(true, player);
    }
}

void EditorMode::unselectAllTiles()
{
    Player* player = mGameMap->getLocalPlayer();
    // Compute selected tiles
    for (int jj = 0; jj < mGameMap->getMapSizeY(); ++jj)
    {
        for (int ii = 0; ii < mGameMap->getMapSizeX(); ++ii)
        {
            mGameMap->getTile(ii, jj)->setSelected(false, player);
        }
    }
}

void EditorMode::displayText(const Ogre::ColourValue& txtColour, const std::string& txt)
{
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    textRenderer.setColor(ODApplication::POINTER_INFO_STRING, txtColour);
    textRenderer.setText(ODApplication::POINTER_INFO_STRING, txt);
}

void EditorMode::checkInputCommand()
{
    // In the editor mode, by default, we do nothing if mouse dragged while no action selected
    const InputManager& inputManager = mModeManager->getInputManager();

    switch(mPlayerSelection.getCurrentAction())
    {
        case SelectedAction::none:
            handlePlayerActionNone();
            return;
        case SelectedAction::selectTile:
            handlePlayerActionSelectTile();
            return;            
        case SelectedAction::changeTile:
            handlePlayerActionChangeTile();
            mModifiedMapBit = true;
            return;
        case SelectedAction::buildRoom:
            RoomManager::checkBuildRoomEditor(mGameMap, mPlayerSelection.getNewRoomType(), inputManager, *this);
            mModifiedMapBit = true;
            return;
        case SelectedAction::destroyRoom:
            RoomManager::checkSellRoomTilesEditor(mGameMap, inputManager, *this);
            mModifiedMapBit = true;
            return;
        case SelectedAction::buildTrap:
            TrapManager::checkBuildTrapEditor(mGameMap, mPlayerSelection.getNewTrapType(), inputManager, *this);
            mModifiedMapBit = true;
            return;
        case SelectedAction::destroyTrap:
            TrapManager::checkSellTrapTilesEditor(mGameMap, inputManager, *this);
            mModifiedMapBit = true;
            return;
        default:
            return;
    }
}

//! \brief Sends the painted tiles of the drag to the server, with the paint sound of the editor.
void EditorMode::handlePlayerActionChangeTile()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    if(inputManager.mCommandState == InputCommandState::infoOnly)
    {
        selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos,
            inputManager.mYPos);
        displayText(Ogre::ColourValue::White, Tile::tileVisualToString(mCurrentTileVisual));
        return;
    }

    if(inputManager.mCommandState == InputCommandState::building)
    {
        selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mLStartDragX,
            inputManager.mLStartDragY);
        displayText(Ogre::ColourValue::White, Tile::tileVisualToString(mCurrentTileVisual));
        return;
    }

    unselectAllTiles();
    displayText(Ogre::ColourValue::White, "");

    TileType tileType = TileType::nullTileType;
    double fullness = mCurrentFullness;
    int seatId = -1;
    switch(mCurrentTileVisual)
    {
        case TileVisual::dirtGround:
            tileType = TileType::dirt;
            break;
        case TileVisual::goldGround:
            tileType = TileType::gold;
            break;
        case TileVisual::rockGround:
            tileType = TileType::rock;
            break;
        case TileVisual::claimedGround:
        case TileVisual::claimedFull:
            tileType = TileType::dirt;
            seatId = inputManager.mSeatIdSelected;
            break;
        case TileVisual::waterGround:
            tileType = TileType::water;
            fullness = 0.0;
            break;
        case TileVisual::lavaGround:
            tileType = TileType::lava;
            fullness = 0.0;
            break;
        case TileVisual::gemGround:
            tileType = TileType::gem;
            break;
        case TileVisual::manaWellGround:
            tileType = TileType::manaWell;
            fullness = 0.0;
            break;
        default:
            return;
    }

    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::editorAskChangeTiles);
    clientNotification->mPacket << inputManager.mXPos << inputManager.mYPos;
    clientNotification->mPacket << inputManager.mLStartDragX << inputManager.mLStartDragY;
    clientNotification->mPacket << tileType;
    clientNotification->mPacket << fullness;
    clientNotification->mPacket << seatId;
    clientNotification->mPacket << mCurrentGoldDensity;
    ODClient::getSingleton().queueClientNotification(clientNotification);
    SoundEvents::playInterface(SoundInterface::EditorPaint);
}

void EditorMode::handlePlayerActionSelectTile()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    if(inputManager.mCommandState == InputCommandState::infoOnly)
    {
        selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos,
                           inputManager.mYPos);
        return;
    }

    if(inputManager.mCommandState == InputCommandState::building)
    {
        selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mLStartDragX,
                           inputManager.mLStartDragY);
        return;
    }

    unselectAllTiles();
}

void EditorMode::handlePlayerActionNone()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    // We only display the selection cursor on the hovered tile
    if(inputManager.mCommandState == InputCommandState::validated)
    {
        unselectAllTiles();
        return;
    }

    selectSquaredTiles(inputManager.mXPos, inputManager.mYPos, inputManager.mXPos,
        inputManager.mYPos);
}

bool EditorMode::updateDescription(const CEGUI::EventArgs&)
{

    return true;
}


//! \brief Removes and destroys every entry of the Creatures menu, so that no entry of the closed level is left.
void EditorMode::uninstallCreaturesMenuButtons()
{
    CEGUI::Window* pm = mRootWindow->getChild("Menubar")->getChild("Creatures")->getChild("PopupMenu4");
    while(pm->getChildCount() > 0)
    {
        CEGUI::Window* child = pm->getChildAtIdx(0);
        pm->removeChild(child);
        CEGUI::WindowManager::getSingleton().destroyWindow(child);
    }
}

void EditorMode::installCreaturesMenuButtons()
{
    for(unsigned int ii = 0 ;  ii < mGameMap->numClassDescriptions()   ; ++ii )
    {
        CEGUI::Window* ww = CEGUI::WindowManager::getSingletonPtr()->createWindow("OD/MenuItem");
        ww->setText(Gui::toCeguiText(mGameMap->getClassDescription(ii)->getDisplayName()));
        ww->setName(mGameMap->getClassDescription(ii)->getClassName());
        mRootWindow->getChild("Menubar")->getChild("Creatures")
        ->getChild("PopupMenu4")->addChild(ww);
        addEventConnection(
            ww->subscribeEvent(
                CEGUI::Window::EventMouseClick,
                CEGUI::Event::Subscriber([&, ii ] (const CEGUI::EventArgs& ea) {
                        this->selectCreature(ii,ea);
                        const CreatureDefinition* def = mGameMap->getClassDescription(mCurrentCreatureIndex);
                        if(def == nullptr)
                        {
                            OD_LOG_ERR("unexpected null CreatureDefinition mCurrentCreatureIndex=" + Helper::toString(mCurrentCreatureIndex));
                            return;
                        }
                        ClientNotification *clientNotification = new ClientNotification(
                            ClientNotificationType::editorCreateFighter);
                        clientNotification->mPacket << getModeManager().getInputManager().mSeatIdSelected;
                        clientNotification->mPacket << def->getClassName();
                        clientNotification->mPacket << mCurrentCreatureLevel;
                        ODClient::getSingleton().queueClientNotification(clientNotification);
                    })
                ));
    }
}

//! \brief Removes and destroys every entry of the Recently used menu before it is filled again.
void EditorMode::uninstallRecentlyUsedFilesButtons()
{
    CEGUI::Window *pm = mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")->getChild("RecentlyUsed")->getChild("PopupMenu2");
    while(pm->getChildCount() > 0)
    {
        CEGUI::Window* child = pm->getChildAtIdx(0);
        pm->removeChild(child);
        CEGUI::WindowManager::getSingleton().destroyWindow(child);
    }

}

void EditorMode::installRecentlyUsedFilesButtons()
{
    for(boost::filesystem::path &ii :  ConfigManager::getSingleton().getRecentlyUsedFiles())
    {
        CEGUI::Window* ww = CEGUI::WindowManager::getSingletonPtr()->createWindow("OD/MenuItem");
        ww->setText(ii.generic_string());
        ww->setName(ii.generic_string());
        mRootWindow->getChild("Menubar")->getChild("File")->getChild("PopupMenu1")->getChild("RecentlyUsed")->getChild("PopupMenu2")->addChild(ww);
        ww->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber([&, ii ] (const CEGUI::EventArgs& ea) {
                    ConfigManager::getSingleton().getRecentlyUsedFiles().erase(
                        find(ConfigManager::getSingleton().getRecentlyUsedFiles().begin(),
                             ConfigManager::getSingleton().getRecentlyUsedFiles().end(), ii));
                    ConfigManager::getSingleton().getRecentlyUsedFiles().linearize();
                    ConfigManager::getSingleton().getRecentlyUsedFiles().push_back(ii);
                    this->loadMenuAskForConfirmation(ii.generic_string());
                    this->uninstallRecentlyUsedFilesButtons();
                    this->installRecentlyUsedFilesButtons();
                })
            );
    }
}


//! \brief Removes and destroys every entry of the Seats menu, so that no seat of the closed level is left.
void EditorMode::uninstallSeatsMenuButtons()
{
    CEGUI::Window *pm = mRootWindow->getChild("Menubar")->getChild("Seats")->getChild("PopupMenu5");
    while(pm->getChildCount() > 0)
    {
        CEGUI::Window* child = pm->getChildAtIdx(0);
        pm->removeChild(child);
        CEGUI::WindowManager::getSingleton().destroyWindow(child);
    }
}

void EditorMode::installSeatsMenuButtons()
{
    for(Seat* seat : mGameMap->getSeats()){
        CEGUI::Window* ww = CEGUI::WindowManager::getSingletonPtr()->createWindow("OD/MenuItem");
        std::stringstream ss;
        ss <<  "[colour='" ;
        ss <<  std::hex << seat->getColorValue().getAsARGB();
        ss << "']" ;
        std::string seatText = ss.str();
        ss << "Seat";
        ss << seat->getId();
        seatText += Translation::tr("editor.seat.menu_item", {{"id", Helper::toString(seat->getId())}});
        ww->setText(Gui::toCeguiText(seatText));
        ww->setName(ss.str());
        mRootWindow->getChild("Menubar")->getChild("Seats")->getChild("PopupMenu5")->addChild(ww);
        addEventConnection(
            ww->subscribeEvent(
                CEGUI::Window::EventMouseClick,
                CEGUI::Event::Subscriber([&, seat] (const CEGUI::EventArgs& ea) {
                        getModeManager().getInputManager().mSeatIdSelected = seat->getId();
                        updateCursorText();
                        updateFlagColor();   
                    })
                ));

    }

}

bool EditorMode::isCheckboxSelected(const CEGUI::String& checkbox)
{
    // Check
    if (mRootWindow->isChild(checkbox))
    {
        CEGUI::ToggleButton* button = static_cast<CEGUI::ToggleButton*>(mRootWindow->getChild(checkbox));
        return button->isSelected();
    }
    return false;
}


//! \brief Tells whether a file is hidden: the hidden or system attribute on Windows, a leading dot elsewhere.
//! \param path The whole path of the file, because Windows keeps the flag as a file attribute.
bool EditorMode::isFileHidden(const boost::filesystem::path& path)
{
#if OGRE_PLATFORM == OGRE_PLATFORM_WIN32
    const DWORD attributes = GetFileAttributesA(path.string().c_str());
    if(attributes == INVALID_FILE_ATTRIBUTES)
        return false;

    return (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0;
#else
    const std::string filename = path.filename().string();
    return !filename.empty() && (filename[0] == '.');
#endif
}


void EditorMode::addPathNameToList(directory_entry& xx, CEGUI::Listbox* levelSelectList, CEGUI::Colour cc, int& nn )
{
    CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(xx.path().generic_string());
    item->setTextColours(cc);
    item->setText(xx.path().filename().generic_string());
    item->setID(nn);
    item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
    levelSelectList->addItem(item);
    nn++;
}


EditorMode::~EditorMode()
{
    Translation::removeListener(mLanguageListener);
    ConfigManager::getSingleton().saveEditorSettings();
    if(draggableTileContainer!=nullptr)
    {
        delete draggableTileContainer;
    }
    // The debug drawer belongs to the RenderManager, which makes it along with the scene
    // and destroys it with itself, once for the whole run of the game. Deleting it here
    // left its singleton pointer null for the next editor session, whose very first frame
    // drew through it: that is a null this in DebugDrawer::build(), reading its manual
    // object from address 0x10. Only the leftover geometry is ours to clear.
    DebugDrawer* debugDrawer = DebugDrawer::getSingletonPtr();
    if(debugDrawer != nullptr)
        debugDrawer->clear();
}

//! \brief Creates and opens a new map with the existing editor status above the loading picture. The file name
//! must be a plain name in the user level folder.
bool EditorMode::launchNewLevelPressed(const CEGUI::EventArgs&)
{
    // Creating the filename
    
    CEGUI::Combobox* levelTypeCb = static_cast<CEGUI::Combobox*>
        (mRootWindow->getChild("LevelWindowFrame/LevelTypeSelect"));
    std::string levelPath;
    size_t selection = levelTypeCb->getItemIndex(levelTypeCb->getSelectedItem());
    switch (selection)
    {
        default:
        case 0:
            levelPath = ResourceManager::getSingleton().getUserLevelPathSkirmish();
            break;
        case 1:
            levelPath = ResourceManager::getSingleton().getUserLevelPathMultiplayer();
            break;
    }
    CEGUI::Editbox* editWin = static_cast<CEGUI::Editbox*>
        (mRootWindow->getChild("LevelWindowFrame/LevelFilenameEdit"));
    std::string level = editWin->getText().c_str();
    Helper::trim(level);
    if (level.empty()) {
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.new.filename_missing"));
        return true;
    }
    // The map is made in the user level folder: a name with a folder or ".." could put it anywhere else
    if(!LevelFileNameInput::isPlainFileName(level))
    {
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.new.filename_plain_dialog"));
        return true;
    }

    level = levelPath + "/" + level;
    // Maps made in the editor carry the .mmap extension (a typed .level becomes .mmap, so that the map never
    // looks like a shipped level). It is added before the test, so that the file that would be written is tested.
    boost::filesystem::path pp(level);
    if (pp.extension() == MapHandler::LEVEL_EXTENSION) {
        level = pp.replace_extension(MapHandler::USER_MAP_EXTENSION).string();
    }
    else if (pp.extension() != MapHandler::USER_MAP_EXTENSION) {
        level.append(MapHandler::USER_MAP_EXTENSION);
    }
    if (boost::filesystem::exists(level)) {
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.new.filename_exists"));
        return true;
    }

    // Get the map size.
    editWin = static_cast<CEGUI::Editbox*>(mRootWindow->getChild("LevelWindowFrame/LevelWidthEdit"));
    std::string widthStr = editWin->getText().c_str();
    editWin = static_cast<CEGUI::Editbox*>(mRootWindow->getChild("LevelWindowFrame/LevelHeightEdit"));
    std::string heightStr = editWin->getText().c_str();
    int32_t width = 0;
    int32_t height = 0;
    if (!MapSizeInput::parse(widthStr, width) || !MapSizeInput::parse(heightStr, height)) {
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText(Gui::toCeguiText(Translation::tr("editor.new.size_invalid_dialog",
            {{"max", Helper::toString(MapSizeInput::MAX_SIZE)}})));
        return true;
    }

    // The title is checked here, before anything of the open level is torn down
    editWin = static_cast<CEGUI::Editbox*>(mRootWindow->getChild("LevelWindowFrame/LevelTitleEdit"));
    std::string levelTitle = editWin->getText().c_str();
    if (levelTitle.empty()) {
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText(Gui::trCegui("editor.new.title_missing"));
        return true;
    }
    // A failed earlier load or new level can have left the culling manager null
    if(mMainCullingManager != nullptr)
        mMainCullingManager->stopTileCulling(mCameraTilesIntersections);
    // eliminating the race condition
    MiniMap* mm;
    mm = mMiniMap;
    mMiniMap = nullptr;
    delete mm;

    CullingManager* cc;
    cc = mMainCullingManager;
    mMainCullingManager = nullptr;
    delete cc;
    
    // Delete the potential pending event messages
    for (EventMessage* message : mEventMessages)
        delete message;

    mEventMessages.clear();
    
    if(ODClient::getSingleton().isConnected())
        ODClient::getSingleton().disconnect(mKeepReplayAtDisconnect);
    if(ODServer::getSingleton().isConnected())
        ODServer::getSingleton().stopServer();


    // The text LoadingScreen looks for in LevelMessageText (findLoadingText compares with ui.loading)
    mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText(Gui::trCegui("ui.loading"));
    LoadingScreen loading;

    // Create the level before opening it.
    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    gameMap->clearAll();
    gameMap->setGamePaused(true);
    if(!gameMap->createNewMap(width, height))
    {
        OD_LOG_WRN("Couldn't create a new map of size " + Helper::toString(width) + "x" + Helper::toString(height));
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText(Gui::trCegui("editor.new.create_failed"));
        return true;
    }
    gameMap->setLevelFileName(level);
    gameMap->setLevelName(levelTitle);
    CEGUI::MultiLineEditbox* meditWin = static_cast<CEGUI::MultiLineEditbox*>(
        mRootWindow->getChild("LevelWindowFrame/LevelDescriptionEdit"));
    gameMap->setLevelDescription(meditWin->getText().c_str());

    // We create some basic map at first. The map maker will be able to add/edit map properties
    // once the map editor has run.
    gameMap->setTileSetName(std::string()); // default one.
    gameMap->setLevelMusicFile(MusicRules::CALM_POOL);
    gameMap->setLevelFightMusicFile(MusicRules::BATTLE_POOL);
    Seat* seat = new Seat(gameMap);
    seat->setId(1);
    seat->setTeamId(1);
    seat->setPlayerType("Human");
    seat->setFaction("Keeper");
    seat->setColorId("1");
    if(!gameMap->addSeat(seat))
    {
        OD_LOG_WRN("Couldn't add seat id=" + Helper::toString(seat->getId()));
        delete seat;
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")->setText(Gui::trCegui("editor.new.seat_invalid"));
        return true;
    }

    if (!MapHandler::writeGameMapToFile(level, *gameMap)) {
        OD_LOG_WRN("Couldn't write new map before loading: " + level);
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.new.write_failed"));
        return true;
    }

    // In editor mode, we act as a server
    ConfigManager& config = ConfigManager::getSingleton();
    std::string nickname = config.getGameValue(Config::NICKNAME, std::string(), false);
    if(!ODServer::getSingleton().startServer(nickname, level, ServerMode::ModeEditor, false))
    {
        OD_LOG_ERR("Could not start server for editor!");
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.new.server_failed"));
        return true;
    }

    int port = ODServer::getSingleton().getNetworkPort();
    uint32_t timeout = ConfigManager::getSingleton().getClientConnectionTimeout();
    std::string replayFilename = ResourceManager::getSingleton().getReplayDataPath()
        + ResourceManager::getSingleton().buildReplayFilename();
    if(!ODClient::getSingleton().connect("localhost", port, timeout, replayFilename))
    {
        OD_LOG_ERR("Could not connect to server for editor!");
        mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
            ->setText(Gui::trCegui("editor.connect_failed"));
        return true;
    }
    mRootWindow->getChild("LevelWindowFrame/LevelMessageText")
        ->setText(Gui::trCegui("editor.new.created"));

    ODClient::getSingleton().processClientSocketMessages(75);
    ODClient::getSingleton().processClientNotifications();
    uninstallSeatsMenuButtons();
    installSeatsMenuButtons();
    mGameMap = ODFrameListener::getSingletonPtr()->getClientGameMap();
    mMiniMap = MiniMap::createMiniMap(mRootWindow->getChild(Gui::MINIMAP));
    mMainCullingManager = new CullingManager(mGameMap, CullingType::SHOW_MAIN_WINDOW);
    mMainCullingManager->startTileCulling(ODFrameListener::getSingleton().getCameraManager()->getActiveCamera(), mCameraTilesIntersections);
    resetStateAfterLevelChange();
    
    loading.continueLoading();
    return true;
}
