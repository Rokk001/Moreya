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

#include "gamemap/GameMap.h"

#include "ai/KeeperAIType.h"
#include "entities/CreatureDefinition.h"
#include "game/Campaign.h"
#include "game/Seat.h"
#include "game/SkillType.h"
#include "modes/MenuModeConfigureSeats.h"
#include "modes/ModeManager.h"
#include "network/ChatEventMessage.h"
#include "network/MultiplayerClientRules.h"
#include "network/ODServer.h"
#include "network/ODClient.h"
#include "render/Gui.h"
#include "render/LoadingScreen.h"
#include "render/ODFrameListener.h"
#include "sound/MusicPlayer.h"
#include "utils/ConfigManager.h"
#include "utils/LogManager.h"
#include "utils/Helper.h"
#include "utils/Translation.h"
#include "utils/LevelText.h"
#include "utils/RunLevelTest.h"

#include <algorithm>
#include <CEGUI/CEGUI.h>

#include <boost/filesystem.hpp>

const std::string TEXT_SEAT_ID_PREFIX = "TextSeat";
const std::string COMBOBOX_TEAM_ID_PREFIX = "ComboTeam";
const std::string COMBOBOX_PLAYER_FACTION_PREFIX = "ComboPlayerFactionSeat";
const std::string COMBOBOX_PLAYER_PREFIX = "ComboPlayerSeat";
const std::string COMBOBOX_GOLD_DENSITY = "ComboGoldDensity";
const std::string COMBOBOX_MANA_REGENERATION = "ComboManaRegeneration";
const std::string COMBOBOX_HEART_DESTROYED = "ComboHeartDestroyed";
const std::string COMBOBOX_FOG_OF_WAR = "ComboFogOfWar";
const std::string SPINNER_MAX_CREATURES = "SpinMaxCreatures";
const std::string SPINNER_GAME_SPEED = "SpinGameSpeed";
const std::string SPINNER_GAME_DURATION = "SpinGameDuration";

namespace
{
//! \brief The name of the Game settings window
const std::string SETTINGS_WINDOW = "GameSettingsWindow";
//! \brief The name of the tab control of the Game settings window
const std::string SETTINGS_TABS = "SettingsTabs";

//! \brief Height of one line on the creature, room, spell, trap and door pages, in layout pixels
const float SETTING_LINE_HEIGHT = 34.0f;
//! \brief Distance of the first line from the top of its page, in layout pixels
const float SETTING_LINE_START = 10.0f;
//! \brief Height of the label, spinner and button of one line, in layout pixels
const float SETTING_CONTROL_HEIGHT = 28.0f;
//! \brief Left edge of the label of one line, in layout pixels
const float SETTING_LABEL_LEFT = 16.0f;
//! \brief Right edge of the label of one line, in layout pixels
const float SETTING_LABEL_RIGHT = 330.0f;
//! \brief Left edge of the spinner or button of one line, in layout pixels
const float SETTING_CONTROL_LEFT = 350.0f;
//! \brief Right edge of the spinner of one line, in layout pixels
const float SETTING_SPINNER_RIGHT = 470.0f;
//! \brief Right edge of the button of one line, in layout pixels
const float SETTING_BUTTON_RIGHT = 540.0f;
//! \brief Smallest limit of the number of creatures of one class. 0 stops the keeper from getting that class
const double SETTING_CREATURE_LIMIT_MIN = 0.0;
//! \brief Smallest maximum number of creatures of a seat
const double SETTING_MAX_CREATURES_MIN = 1.0;
//! \brief The value of the maximum number of creatures that stands for the default of the configuration
const uint32_t SETTING_MAX_CREATURES_DEFAULT = 0;
//! \brief Step size of the spinners of the Game settings window
const double SETTING_SPINNER_STEP = 1.0;
//! \brief Step size of the game speed spinner, in percent
const double SETTING_GAME_SPEED_STEP = 25.0;
//! \brief The values of the fog of war combo
const uint32_t SETTING_FOG_OFF = 0;
const uint32_t SETTING_FOG_ON = 1;

//! \brief The text on the button of a room, spell, trap or door
//! \param state The availability, a GameMap::SkirmishItemState
std::string itemStateText(uint32_t state)
{
    switch(static_cast<GameMap::SkirmishItemState>(state))
    {
        case GameMap::SkirmishItemState::notAvailable:
            return Translation::tr("mode.menu.seats.state_not_available");
        case GameMap::SkirmishItemState::availableAtStart:
            return Translation::tr("mode.menu.seats.state_available");
        default:
            return Translation::tr("mode.menu.seats.state_research");
    }
}

//! \brief The name of the page where the skill is shown or an empty string if it has none
//! \param type The skill
//! \return The page name, or an empty string if the skill is not shown on any page
std::string itemPageName(SkillType type)
{
    const std::string name = Skills::toString(type);
    if(name.compare(0, 4, "room") == 0)
        return "Rooms";
    if(name.compare(0, 5, "spell") == 0)
        return "Spells";
    if(name.compare(0, 8, "trapDoor") == 0)
        return "Doors";
    if(name.compare(0, 4, "trap") == 0)
        return "Traps";
    // The keeper skills stand in the tab of the research tree that holds them
    if(type == SkillType::keeperDominion)
        return "Rooms";
    // Beer is researched in the Rooms tab next to the tavern it belongs to
    if(type == SkillType::tavernBeer)
        return "Rooms";
    if((type == SkillType::keeperHeartFortitude) || (type == SkillType::keeperHeartMending))
        return "Traps";
    if(type == SkillType::keeperManaFlow)
        return "Spells";

    return "";
}

//! \brief The value of a spinner of a page of the Game settings window
//! \param page The page that holds the spinner
//! \param spinnerName The name of the spinner
uint32_t getSpinnerValue(CEGUI::Window* page, const std::string& spinnerName)
{
    return static_cast<uint32_t>(static_cast<CEGUI::Spinner*>(page->getChild(spinnerName))->getCurrentValue());
}

//! \brief The Game settings window
//! \param sheet The gui sheet of the seat configuration
CEGUI::Window* getSettingsWindow(CEGUI::Window* sheet)
{
    return sheet->getChild(SETTINGS_WINDOW);
}

//! \brief The page "General" of the Game settings window
//! \param sheet The gui sheet of the seat configuration
CEGUI::Window* getGeneralPage(CEGUI::Window* sheet)
{
    return getSettingsWindow(sheet)->getChild(SETTINGS_TABS + "/General");
}

//! \brief The name of a faction of config/factions.cfg as shown in the seat list: the text "faction.<name>.name" of
//! the language files, else the name itself. The list item keeps the index of the faction as its id, so the stored
//! faction value stays unchanged.
CEGUI::String factionDisplayText(const std::string& faction)
{
    const std::string key = "faction." + Translation::toKeyPart(faction) + ".name";
    return Gui::toCeguiText(Translation::hasText(key) ? Translation::tr(key) : faction);
}

//! \brief Adds a choice to a skirmish setting combo
//! \param combo The combo to add to
//! \param text The text shown for the choice
//! \param value The value the choice stands for, kept as the id of the list item
void addSettingItem(CEGUI::Combobox* combo, const std::string& text, uint32_t value)
{
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(text, value);
    item->setSelectionBrushImage(selImg);
    combo->addItem(item);
}

//! \brief Writes the texts of the choices of the heart reward and fog of war combos in the chosen language. The
//! choices are found by their value (the id of the list item), so that the selection stays.
//! \param generalPage The page "General" of the Game settings window
void translateSettingItems(CEGUI::Window* generalPage)
{
    std::map<std::string, std::map<uint32_t, std::string> > keys;
    keys[COMBOBOX_HEART_DESTROYED][GameMap::SKIRMISH_HEART_REWARD_MANA] = "mode.menu.seats.reward_mana";
    keys[COMBOBOX_HEART_DESTROYED][GameMap::SKIRMISH_HEART_REWARD_SPECIALS] = "mode.menu.seats.reward_specials";
    keys[COMBOBOX_HEART_DESTROYED][GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND] = "mode.menu.seats.reward_rooms";
    keys[COMBOBOX_FOG_OF_WAR][SETTING_FOG_ON] = "mode.menu.seats.fog_on";
    keys[COMBOBOX_FOG_OF_WAR][SETTING_FOG_OFF] = "mode.menu.seats.fog_off";
    for(std::map<std::string, std::map<uint32_t, std::string> >::const_iterator comboIt = keys.begin();
        comboIt != keys.end(); ++comboIt)
    {
        CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(generalPage->getChild(comboIt->first));
        for(size_t i = 0; i < combo->getItemCount(); ++i)
        {
            CEGUI::ListboxItem* item = combo->getListboxItemFromIndex(i);
            std::map<uint32_t, std::string>::const_iterator keyIt = comboIt->second.find(item->getID());
            if(keyIt == comboIt->second.end())
                continue;
            item->setText(Gui::trCegui(keyIt->second));
            if(item->isSelected())
                combo->setText(item->getText());
        }
        combo->invalidate();
    }
}

//! \brief Returns the id of the selected item or defaultValue if nothing is selected
//! \param page The page of the Game settings window that holds the combo
//! \param comboName The name of the combo
//! \param defaultValue The value to return if nothing is selected
uint32_t getSettingValue(CEGUI::Window* page, const std::string& comboName, uint32_t defaultValue)
{
    CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(page->getChild(comboName));
    CEGUI::ListboxItem* selItem = combo->getSelectedItem();
    if(selItem == nullptr)
        return defaultValue;

    return selItem->getID();
}

//! \brief Selects the choice of a skirmish setting combo that stands for the value, and shows its text
//! \param page The page of the Game settings window that holds the combo
//! \param comboName The name of the combo
//! \param value The value to select; nothing changes in the text if the combo has no such choice
void selectSettingValue(CEGUI::Window* page, const std::string& comboName, uint32_t value)
{
    CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(page->getChild(comboName));
    CEGUI::ListboxItem* selItem = nullptr;
    for(uint32_t i = 0; i < combo->getItemCount(); ++i)
    {
        CEGUI::ListboxItem* item = combo->getListboxItemFromIndex(i);
        if(item->getID() == value)
            selItem = item;

        combo->setItemSelectState(item, false);
    }
    if(selItem != nullptr)
    {
        combo->setText(selItem->getText());
        combo->setItemSelectState(selItem, true);
    }
}
}

MenuModeConfigureSeats::MenuModeConfigureSeats(ModeManager* modeManager):
    AbstractApplicationMode(modeManager, ModeManager::MENU_CONFIGURE_SEATS),
    mIsActivePlayerConfig(false),
    mSettingsReceived(false),
    mIsRefreshing(false)
{
    CEGUI::Window* window = modeManager->getGui().getGuiSheet(Gui::guiSheet::configureSeats);
    addEventConnection(
        window->getChild("ListPlayers/LaunchGameButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::launchSelectedButtonPressed, this)
        )
    );
    addEventConnection(
        window->getChild("ListPlayers/BackButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::goBack, this)
        )
    );

    addEventConnection(
        window->getChild("ListPlayers")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::goBack, this)
        )
    );

    addEventConnection(
        window->getChild("ListPlayers/GameSettingsButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::openGameSettings, this)
        )
    );
    addEventConnection(
        getSettingsWindow(window)->getChild("CloseSettingsButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::closeGameSettings, this)
        )
    );
    addEventConnection(
        getSettingsWindow(window)->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::closeGameSettings, this)
        )
    );

    initSettingCombos();
    initSettingPages();

    addEventConnection(
        window->getChild("ListPlayers/GameChatEditBox")->subscribeEvent(
            CEGUI::Editbox::EventTextAccepted,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::chatText, this)
        )
    );
}

MenuModeConfigureSeats::~MenuModeConfigureSeats()
{
    destroySettingPages();

    CEGUI::Window* tmpWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    for(int seatId : mSeatIds)
    {
        std::string name;
        name = TEXT_SEAT_ID_PREFIX + Helper::toString(seatId);
        tmpWin->destroyChild(name);
        name = COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seatId);
        tmpWin->destroyChild(name);
        name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
        tmpWin->destroyChild(name);
        name = COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seatId);
        tmpWin->destroyChild(name);
    }
}

void MenuModeConfigureSeats::initSettingCombos()
{
    CEGUI::Window* generalPage = getGeneralPage(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));
    uint32_t percents[] = {50, 100, 400};
    const std::string percentCombos[] = {COMBOBOX_GOLD_DENSITY, COMBOBOX_MANA_REGENERATION};
    for(const std::string& comboName : percentCombos)
    {
        CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(generalPage->getChild(comboName));
        combo->resetList();
        combo->setReadOnly(true);
        combo->setEnabled(false);
        mHostSettingWindows.push_back(combo);
        for(uint32_t percent : percents)
            addSettingItem(combo, Helper::toString(percent) + "%", percent);

        selectSettingValue(generalPage, comboName, 100);
        addEventConnection(
            combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
                CEGUI::Event::Subscriber(&MenuModeConfigureSeats::comboChanged, this))
        );
    }

    // What the keeper that destroys a dungeon heart receives
    CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(generalPage->getChild(COMBOBOX_HEART_DESTROYED));
    combo->resetList();
    combo->setReadOnly(true);
    combo->setEnabled(false);
    mHostSettingWindows.push_back(combo);
    addSettingItem(combo, Translation::tr("mode.menu.seats.reward_mana"), GameMap::SKIRMISH_HEART_REWARD_MANA);
    addSettingItem(combo, Translation::tr("mode.menu.seats.reward_specials"), GameMap::SKIRMISH_HEART_REWARD_SPECIALS);
    addSettingItem(combo, Translation::tr("mode.menu.seats.reward_rooms"), GameMap::SKIRMISH_HEART_REWARD_ROOMS_AND_LAND);
    selectSettingValue(generalPage, COMBOBOX_HEART_DESTROYED, GameMap::SKIRMISH_HEART_REWARD_MANA);
    addEventConnection(
        combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::comboChanged, this))
    );

    combo = static_cast<CEGUI::Combobox*>(generalPage->getChild(COMBOBOX_FOG_OF_WAR));
    combo->resetList();
    combo->setReadOnly(true);
    combo->setEnabled(false);
    mHostSettingWindows.push_back(combo);
    addSettingItem(combo, Translation::tr("mode.menu.seats.fog_on"), SETTING_FOG_ON);
    addSettingItem(combo, Translation::tr("mode.menu.seats.fog_off"), SETTING_FOG_OFF);
    selectSettingValue(generalPage, COMBOBOX_FOG_OF_WAR, SETTING_FOG_ON);
    addEventConnection(
        combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
            CEGUI::Event::Subscriber(&MenuModeConfigureSeats::comboChanged, this))
    );

    // The spinners: maximum number of creatures of a seat (from one to the absolute maximum of the
    // configuration), game speed and game duration
    struct SpinnerSetting
    {
        const std::string* name;
        double minimum;
        double maximum;
        double step;
        double initial;
    };
    const double maxCreaturesAbsolute = ConfigManager::getSingleton().getMaxCreaturesPerSeatAbsolute();
    const double maxCreaturesDefault = ConfigManager::getSingleton().getMaxCreaturesPerSeatDefault();
    const SpinnerSetting spinners[] = {
        {&SPINNER_MAX_CREATURES, SETTING_MAX_CREATURES_MIN, maxCreaturesAbsolute, SETTING_SPINNER_STEP, maxCreaturesDefault},
        {&SPINNER_GAME_SPEED, static_cast<double>(GameMap::SKIRMISH_SPEED_MIN), static_cast<double>(GameMap::SKIRMISH_SPEED_MAX),
            SETTING_GAME_SPEED_STEP, static_cast<double>(GameMap::SKIRMISH_SPEED_DEFAULT)},
        {&SPINNER_GAME_DURATION, 0.0, static_cast<double>(GameMap::SKIRMISH_DURATION_MAX), SETTING_SPINNER_STEP, 0.0}
    };
    for(const SpinnerSetting& setting : spinners)
    {
        CEGUI::Spinner* spinner = static_cast<CEGUI::Spinner*>(generalPage->getChild(*setting.name));
        spinner->setTextInputMode(CEGUI::Spinner::Integer);
        spinner->setMinimumValue(setting.minimum);
        spinner->setMaximumValue(setting.maximum);
        spinner->setStepSize(setting.step);
        spinner->setCurrentValue(setting.initial);
        spinner->setEnabled(false);
        mHostSettingWindows.push_back(spinner);
        addEventConnection(
            spinner->subscribeEvent(CEGUI::Spinner::EventValueChanged,
                CEGUI::Event::Subscriber(&MenuModeConfigureSeats::settingChanged, this))
        );
    }
}

namespace
{
//! \brief Collects the windows below parent whose name starts with one of the prefixes created by initSettingPages
void collectSettingPageWindows(CEGUI::Window* parent, std::vector<CEGUI::Window*>& found)
{
    for(size_t i = 0; i < parent->getChildCount(); ++i)
    {
        CEGUI::Window* child = parent->getChildAtIdx(i);
        const std::string name = child->getName().c_str();
        if(name.compare(0, 5, "Label") == 0 || name.compare(0, 5, "Limit") == 0 ||
           name.compare(0, 9, "ItemLabel") == 0 || name.compare(0, 10, "ItemButton") == 0)
        {
            found.push_back(child);
            continue;
        }
        collectSettingPageWindows(child, found);
    }
}
}

//! \brief Destroys the windows initSettingPages created. The windows belong to the gui sheet, which outlives this mode,
//! so they must be removed when the mode goes away and before they are created again (second skirmish in one session).
void MenuModeConfigureSeats::destroySettingPages()
{
    CEGUI::WindowManager& winMgr = CEGUI::WindowManager::getSingleton();
    CEGUI::Window* settingsWin = getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));
    if(settingsWin != nullptr)
    {
        std::vector<CEGUI::Window*> found;
        collectSettingPageWindows(settingsWin, found);
        for(CEGUI::Window* win : found)
        {
            if(win->getParent() != nullptr)
                win->getParent()->removeChild(win);
            winMgr.destroyWindow(win);
        }
    }
    // No dangling pointers to the destroyed windows
    for(const std::pair<const std::string, CEGUI::Spinner*>& entry : mLimitSpinners)
        mHostSettingWindows.erase(std::remove(mHostSettingWindows.begin(), mHostSettingWindows.end(), entry.second), mHostSettingWindows.end());
    for(const std::pair<const uint32_t, CEGUI::Window*>& entry : mItemButtons)
        mHostSettingWindows.erase(std::remove(mHostSettingWindows.begin(), mHostSettingWindows.end(), entry.second), mHostSettingWindows.end());
    mLimitSpinners.clear();
    mItemButtons.clear();
}

void MenuModeConfigureSeats::initSettingPages()
{
    // Buildable any number of times: remove what an earlier call (or an earlier mode object) left on the sheet
    destroySettingPages();

    CEGUI::WindowManager& winMgr = CEGUI::WindowManager::getSingleton();
    CEGUI::Window* settingsWin = getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));

    // One line per fighter creature class, with the maximum number a keeper may have
    float lineY = SETTING_LINE_START;
    for(const std::pair<const std::string, CreatureDefinition*>& def : ConfigManager::getSingleton().getCreatureDefinitions())
    {
        if(def.second->isWorker())
            continue;

        CEGUI::Window* pane = settingsWin->getChild(SETTINGS_TABS + "/Creatures/CreaturesSP");
        CEGUI::Window* label = winMgr.createWindow("OD/StaticText", "Label" + def.first);
        label->setArea(CEGUI::UDim(0, SETTING_LABEL_LEFT), CEGUI::UDim(0, lineY),
            CEGUI::UDim(0, SETTING_LABEL_RIGHT), CEGUI::UDim(0, lineY + SETTING_CONTROL_HEIGHT));
        label->setText(def.first);
        label->setProperty("FrameEnabled", "False");
        label->setProperty("BackgroundEnabled", "False");
        pane->addChild(label);

        CEGUI::Spinner* spinner = static_cast<CEGUI::Spinner*>(winMgr.createWindow("OD/Spinner", "Limit" + def.first));
        spinner->setArea(CEGUI::UDim(0, SETTING_CONTROL_LEFT), CEGUI::UDim(0, lineY),
            CEGUI::UDim(0, SETTING_SPINNER_RIGHT), CEGUI::UDim(0, lineY + SETTING_CONTROL_HEIGHT));
        spinner->setTooltipText(Gui::trCegui("mode.menu.seats.limit_tooltip"));
        pane->addChild(spinner);
        spinner->setTextInputMode(CEGUI::Spinner::Integer);
        spinner->setMinimumValue(SETTING_CREATURE_LIMIT_MIN);
        spinner->setMaximumValue(static_cast<double>(GameMap::SKIRMISH_CREATURE_LIMIT_NONE));
        spinner->setStepSize(SETTING_SPINNER_STEP);
        spinner->setCurrentValue(static_cast<double>(GameMap::SKIRMISH_CREATURE_LIMIT_NONE));
        spinner->setEnabled(false);
        mHostSettingWindows.push_back(spinner);
        mLimitSpinners[def.first] = spinner;
        addEventConnection(
            spinner->subscribeEvent(CEGUI::Spinner::EventValueChanged,
                CEGUI::Event::Subscriber(&MenuModeConfigureSeats::settingChanged, this))
        );
        lineY += SETTING_LINE_HEIGHT;
    }

    // One line per room, spell, trap and door, with a button that cycles its availability
    mItemStates.assign(static_cast<uint32_t>(SkillType::countSkill),
        static_cast<uint32_t>(GameMap::SkirmishItemState::needsResearch));
    std::map<std::string, float> pageLineY;
    // Index 0 is nullSkillType, it is no skill
    for(uint32_t i = 1; i < static_cast<uint32_t>(SkillType::countSkill); ++i)
    {
        SkillType skillType = static_cast<SkillType>(i);
        const std::string pageName = itemPageName(skillType);
        if(pageName.empty())
            continue;

        CEGUI::Window* pane = settingsWin->getChild(SETTINGS_TABS + "/" + pageName + "/" + pageName + "SP");
        std::map<std::string, float>::iterator itY = pageLineY.find(pageName);
        if(itY == pageLineY.end())
            itY = pageLineY.insert(std::pair<std::string, float>(pageName, SETTING_LINE_START)).first;

        const float y = itY->second;
        CEGUI::Window* label = winMgr.createWindow("OD/StaticText", "ItemLabel" + Helper::toString(i));
        label->setArea(CEGUI::UDim(0, SETTING_LABEL_LEFT), CEGUI::UDim(0, y),
            CEGUI::UDim(0, SETTING_LABEL_RIGHT), CEGUI::UDim(0, y + SETTING_CONTROL_HEIGHT));
        label->setText(Skills::skillTypeToPlayerVisibleString(skillType));
        label->setProperty("FrameEnabled", "False");
        label->setProperty("BackgroundEnabled", "False");
        pane->addChild(label);

        CEGUI::Window* button = winMgr.createWindow("OD/Button", "ItemButton" + Helper::toString(i));
        button->setArea(CEGUI::UDim(0, SETTING_CONTROL_LEFT), CEGUI::UDim(0, y),
            CEGUI::UDim(0, SETTING_BUTTON_RIGHT), CEGUI::UDim(0, y + SETTING_CONTROL_HEIGHT));
        button->setText(Gui::toCeguiText(itemStateText(mItemStates[i])));
        button->setID(i);
        button->setEnabled(false);
        pane->addChild(button);
        mHostSettingWindows.push_back(button);
        mItemButtons[i] = button;
        addEventConnection(
            button->subscribeEvent(CEGUI::PushButton::EventClicked,
                CEGUI::Event::Subscriber(&MenuModeConfigureSeats::itemStateClicked, this))
        );
        itY->second += SETTING_LINE_HEIGHT;
    }
}

bool MenuModeConfigureSeats::openGameSettings(const CEGUI::EventArgs&)
{
    CEGUI::Window* settingsWin = getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));
    settingsWin->setVisible(true);
    settingsWin->moveToFront();
    return true;
}

bool MenuModeConfigureSeats::closeGameSettings(const CEGUI::EventArgs&)
{
    getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats))->setVisible(false);
    return true;
}

bool MenuModeConfigureSeats::settingChanged(const CEGUI::EventArgs&)
{
    if(!mIsRefreshing)
        fireSeatConfigurationToServer();

    return true;
}

bool MenuModeConfigureSeats::itemStateClicked(const CEGUI::EventArgs& ea)
{
    CEGUI::Window* button = static_cast<const CEGUI::WindowEventArgs&>(ea).window;
    const uint32_t skill = button->getID();
    if(skill >= mItemStates.size())
        return true;

    // Not available, available at start, needs research, then it starts again
    mItemStates[skill] = (mItemStates[skill] + 1) % (static_cast<uint32_t>(GameMap::SkirmishItemState::needsResearch) + 1);
    button->setText(Gui::toCeguiText(itemStateText(mItemStates[skill])));
    fireSeatConfigurationToServer();
    return true;
}

//! \brief Writes the texts that are set once when the pages of the Game settings window are made (the choices of the
//! combos, the buttons of the items and the tooltips of the creature limits) again in the chosen language.
void MenuModeConfigureSeats::translateTexts()
{
    translateSettingItems(getGeneralPage(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)));
    for(std::map<uint32_t, CEGUI::Window*>::iterator it = mItemButtons.begin(); it != mItemButtons.end(); ++it)
    {
        if(it->first < mItemStates.size())
            it->second->setText(Gui::toCeguiText(itemStateText(mItemStates[it->first])));
    }
    for(std::map<std::string, CEGUI::Spinner*>::iterator it = mLimitSpinners.begin(); it != mLimitSpinners.end(); ++it)
        it->second->setTooltipText(Gui::trCegui("mode.menu.seats.limit_tooltip"));
}

//! \brief Opens seat configuration and restores the menu when player input is required.
void MenuModeConfigureSeats::activate()
{
    // Loads the corresponding Gui sheet.
    getModeManager().getGui().loadGuiSheet(Gui::guiSheet::configureSeats);
    translateTexts();

    giveFocus();

    // Play the main menu music
    MusicPlayer::getSingleton().play(ConfigManager::getSingleton().getMainMenuMusic());

    // We use the client game map to allow everybody to see how the server is configuring seats
    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    gameMap->setGamePaused(true);

    // The Game settings window is closed and only the host may change it. It shows the values from the server
    mSettingsReceived = false;
    getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats))->setVisible(false);
    for(CEGUI::Window* settingWindow : mHostSettingWindows)
        settingWindow->setEnabled(false);

    CEGUI::WindowManager& winMgr = CEGUI::WindowManager::getSingleton();
    CEGUI::Window* tmpWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    CEGUI::Window* msgWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("LoadingText");
    msgWin->setText(Gui::trCegui("mode.menu.loading"));
    msgWin->setVisible(false);

    tmpWin->setText(Gui::toCeguiText(Translation::tr("mode.menu.seats.configure", {{"name", LevelText::display(gameMap->getLevelName())}})));

    // A campaign level is fully predefined: the page is not shown, the game starts
    // as soon as the server is ready (see activatePlayerConfig)
    if(Campaign::getSingleton().isActive() || RunLevelTest::isActive())
    {
        tmpWin->setVisible(false);
        msgWin->setVisible(true);
    }

    // Reset the chat
    CEGUI::Window* chatWin = tmpWin->getChild("GameChatText");
    chatWin->setText("");
    CEGUI::Window* chatEdit = tmpWin->getChild("GameChatEditBox");
    chatEdit->setText("");

    const std::vector<std::string>& factions = ConfigManager::getSingleton().getFactions();
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    const std::vector<Seat*>& seats = gameMap->getSeats();

    int offset = 0;
    bool enabled = false;

    for(Seat* seat : seats)
    {
        // We do not add the rogue creatures seat
        if(seat->isRogueSeat())
            continue;

        mSeatIds.push_back(seat->getId());
        std::string name;
        CEGUI::Combobox* combo;

        name = TEXT_SEAT_ID_PREFIX + Helper::toString(seat->getId());
        CEGUI::DefaultWindow* textSeatId = static_cast<CEGUI::DefaultWindow*>(winMgr.createWindow("OD/StaticText", name));
        tmpWin->addChild(textSeatId);
        Ogre::ColourValue seatColor = seat->getColorValue();
        seatColor.a = 1.0f; // Restore the color opacity
        textSeatId->setArea(CEGUI::UDim(0.3,10), CEGUI::UDim(0,65 + offset), CEGUI::UDim(0,60), CEGUI::UDim(0,30));
        textSeatId->setText(Gui::toCeguiText("[colour='" + Helper::getCEGUIColorFromOgreColourValue(seatColor) + "']"
            + Translation::tr("mode.menu.seats.seat", {{"id", Helper::toString(seat->getId())}})));
        textSeatId->setProperty("FrameEnabled", "False");
        textSeatId->setProperty("BackgroundEnabled", "False");

        name = COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seat->getId());
        combo = static_cast<CEGUI::Combobox*>(winMgr.createWindow("OD/Combobox", name));
        tmpWin->addChild(combo);
        combo->setArea(CEGUI::UDim(0.3,80), CEGUI::UDim(0,70 + offset), CEGUI::UDim(0.2,0), CEGUI::UDim(0,150));
        combo->setReadOnly(true);
        combo->setEnabled(enabled);
        combo->setSortingEnabled(true);
        if(seat->getFaction().compare(Seat::PLAYER_FACTION_CHOICE) == 0)
        {
            uint32_t cptFaction = 0;
            for(const std::string& faction : factions)
            {
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(factionDisplayText(faction), cptFaction);
                item->setSelectionBrushImage(selImg);
                combo->addItem(item);
                // We set nothing in the combos. They will be refreshed by the server
                ++cptFaction;
            }
        }
        else
        {
            uint32_t cptFaction = 0;
            for(const std::string& faction : factions)
            {
                if(seat->getFaction().compare(faction) == 0)
                    break;

                ++cptFaction;
            }
            // If the faction is not found, we set it to the first defined
            if(cptFaction >= factions.size())
                cptFaction = 0;

            CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(factionDisplayText(factions[cptFaction]), cptFaction);
            item->setSelectionBrushImage(selImg);
            combo->addItem(item);
            combo->setText(item->getText());
            combo->setEnabled(false);
        }
        combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted, CEGUI::SubscriberSlot(&MenuModeConfigureSeats::comboChanged, this));

        name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seat->getId());
        combo = static_cast<CEGUI::Combobox*>(winMgr.createWindow("OD/Combobox", name));
        tmpWin->addChild(combo);
        combo->setArea(CEGUI::UDim(0.7,-90), CEGUI::UDim(0,70 + offset), CEGUI::UDim(0.3,0), CEGUI::UDim(0,150));
        combo->setReadOnly(true);
        combo->setEnabled(enabled);
        combo->setSortingEnabled(false);
        if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_INACTIVE) == 0)
        {
            CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::trCegui("ui.player.type.inactive"), Seat::PLAYER_TYPE_INACTIVE_ID);
            item->setSelectionBrushImage(selImg);
            combo->addItem(item);
            combo->setText(item->getText());
            combo->setEnabled(false);
        }
        else if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_AI) == 0)
        {
            for(uint32_t i = 0; i < static_cast<uint32_t>(KeeperAIType::nbAI); ++i)
            {
                KeeperAIType type = KeeperAITypes::displayOrder[i];
                int32_t id = Seat::aITypeToPlayerId(type);
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::toCeguiText(KeeperAITypes::toDisplayableString(type)), id);
                item->setSelectionBrushImage(selImg);
                combo->addItem(item);
            }
        }
        else if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_CHOICE) == 0)
        {
            for(uint32_t i = 0; i < static_cast<uint32_t>(KeeperAIType::nbAI); ++i)
            {
                KeeperAIType type = KeeperAITypes::displayOrder[i];
                int32_t id = Seat::aITypeToPlayerId(type);
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Gui::toCeguiText(KeeperAITypes::toDisplayableString(type)), id);
                item->setSelectionBrushImage(selImg);
                combo->addItem(item);
            }
        }
        combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted, CEGUI::SubscriberSlot(&MenuModeConfigureSeats::comboChanged, this));

        name = COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seat->getId());
        combo = static_cast<CEGUI::Combobox*>(winMgr.createWindow("OD/Combobox", name));
        tmpWin->addChild(combo);
        combo->setArea(CEGUI::UDim(1,-80), CEGUI::UDim(0,70 + offset), CEGUI::UDim(0,60), CEGUI::UDim(0,150));
        combo->setReadOnly(true);
        combo->setEnabled(enabled);
        combo->setSortingEnabled(true);
        const std::vector<int>& availableTeamIds = seat->getAvailableTeamIds();
        OD_ASSERT_TRUE_MSG(!availableTeamIds.empty(), "Empty availableTeamIds for seat id="
            + Helper::toString(seat->getId()));
        if(availableTeamIds.size() > 1)
        {
            for(int teamId : availableTeamIds)
            {
                CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Helper::toString(teamId), teamId);
                item->setSelectionBrushImage(selImg);
                combo->addItem(item);
                // We do not select anything by default. The server will refresh what needs to be
            }
        }
        else if(!availableTeamIds.empty())
        {
            int teamId = availableTeamIds[0];
            CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(Helper::toString(teamId), teamId);
            item->setSelectionBrushImage(selImg);
            combo->addItem(item);
            combo->setText(item->getText());
            combo->setEnabled(false);
        }
        combo->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted, CEGUI::SubscriberSlot(&MenuModeConfigureSeats::comboChanged, this));

        offset += 30;
    }

    getModeManager().getGui().registerWindowHierarchy(tmpWin);
    getModeManager().getGui().registerWindowHierarchy(
        getSettingsWindow(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)));

    tmpWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers/LaunchGameButton");
    tmpWin->setEnabled(enabled);

    // We notify the server we are ready to receive players and configure them
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::readyForSeatConfiguration);
    if(!Campaign::getSingleton().isActive() && !RunLevelTest::isActive())
        LoadingScreen::finish();
}

//! \brief Asks the server to start the configured map. A single player game presents the loading image at once. In
//! multiplayer the start of the game shows the image itself, so the lobby only asks: with a seat that is not filled it
//! tells the host instead, and if the server refuses the start it answers with startGameRefused (see showStartRefused).
bool MenuModeConfigureSeats::launchSelectedButtonPressed(const CEGUI::EventArgs&)
{
    // We send to the server the associations faction/seat/player
    // It will be responsible to disconnect the unselected players
    if(!mIsActivePlayerConfig)
        return true;

    if(ODClient::getSingleton().isMultiplayerSession())
    {
        // The server refuses to start while a seat lacks a player, a team or a faction; the lobby says so at once
        if(!MultiplayerClientRules::areSeatsFilled(collectSeatChoices()))
        {
            OD_LOG_INF("The game is not started: not every seat has a player, a team and a faction");
            showLobbyMessage(Translation::tr(MultiplayerClientRules::SEATS_NOT_FILLED_MESSAGE));
            return true;
        }
        showLobbyMessage("");
        ClientNotification* notif = new ClientNotification(ClientNotificationType::seatConfigurationSet);
        ODClient::getSingleton().queueClientNotification(notif);
        return true;
    }

    LoadingScreen loading;
    ClientNotification* notif = new ClientNotification(ClientNotificationType::seatConfigurationSet);
    ODClient::getSingleton().queueClientNotification(notif);
    loading.continueLoading();
    return true;
}

//! \brief Shows in the lobby why the server refused to start the game. The server answers every start request it
//! does not carry out with startGameRefused, so the lobby needs no timeout: a server with another protocol is already
//! refused at the hello (wire suffix), so no server that stays silent can be reached. The loading image of a single
//! player start is closed so that the message can be read.
void MenuModeConfigureSeats::showStartRefused(int32_t reasonValue)
{
    LoadingScreen::finish();
    showLobbyMessage(Translation::tr(MultiplayerClientRules::startRefusedMessage(reasonValue)));
}

//! \brief Reads for every seat of the lobby whether its player, team and faction are chosen (their combo shows a value).
std::vector<MultiplayerClientRules::LobbySeatChoice> MenuModeConfigureSeats::collectSeatChoices()
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    std::vector<MultiplayerClientRules::LobbySeatChoice> choices;
    for(int seatId : mSeatIds)
    {
        MultiplayerClientRules::LobbySeatChoice choice;
        choice.mPlayerChosen = !playersWin->getChild(COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId))->getText().empty();
        choice.mTeamChosen = !playersWin->getChild(COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seatId))->getText().empty();
        choice.mFactionChosen = !playersWin->getChild(COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seatId))->getText().empty();
        choices.push_back(choice);
    }
    return choices;
}

//! \brief Shows a message below the seat list of the lobby; an empty message hides it.
void MenuModeConfigureSeats::showLobbyMessage(const std::string& message)
{
    CEGUI::Window* msgWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("LoadingText");
    msgWin->setText(reinterpret_cast<const CEGUI::utf8*>(message.c_str()));
    msgWin->setVisible(!message.empty());
}

bool MenuModeConfigureSeats::goBack(const CEGUI::EventArgs&)
{
    // We disconnect client and, if we are server, the server
    ODClient::getSingleton().disconnect();
    if(ODServer::getSingleton().isConnected())
    {
        ODServer::getSingleton().stopServer();
    }

    getModeManager().requestPreviousMode();
    return true;
}

bool MenuModeConfigureSeats::comboChanged(const CEGUI::EventArgs& ea)
{
    // If the combo changed is a player and he was already in another combo, we remove him from the combo
    CEGUI::Combobox* comboSel = static_cast<CEGUI::Combobox*>(static_cast<const CEGUI::WindowEventArgs&>(ea).window);
    CEGUI::ListboxItem* selItem = comboSel->getSelectedItem();
    if((selItem != nullptr) &&
       (comboSel->getName().compare(0, COMBOBOX_PLAYER_PREFIX.length(), COMBOBOX_PLAYER_PREFIX) == 0) &&
       (static_cast<int32_t>(selItem->getID()) >= Seat::PLAYER_ID_HUMAN_MIN) && // Can be several AI players
       (static_cast<int32_t>(selItem->getID()) != Seat::PLAYER_TYPE_INACTIVE_ID)) // Can be several inactive players
    {
        GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
        CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
        for(int seatId : mSeatIds)
        {
            Seat* seat = gameMap->getSeatById(seatId);
            if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_INACTIVE) == 0)
                continue;

            std::string name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
            CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
            if(combo == comboSel)
                continue;

            CEGUI::ListboxItem* item = combo->getSelectedItem();
            if(item == nullptr)
                continue;

            if(item->getID() != selItem->getID())
                continue;

            combo->setText("");
            combo->setItemSelectState(item, false);
        }
    }

    fireSeatConfigurationToServer();
    return true;
}

void MenuModeConfigureSeats::addPlayer(const std::string& nick, int32_t id)
{
    const CEGUI::Image* selImg = &CEGUI::ImageManager::getSingleton().get("OpenDungeonsSkin/SelectionBrush");
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");

    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    mPlayers.push_back(std::pair<std::string, int32_t>(nick, id));
    for(int seatId : mSeatIds)
    {
        Seat* seat = gameMap->getSeatById(seatId);
        if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_INACTIVE) == 0)
            continue;

        if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_AI) == 0)
            continue;

        std::string name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
        CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(reinterpret_cast<const CEGUI::utf8*>(nick.c_str()), id);
        item->setSelectionBrushImage(selImg);
        combo->addItem(item);
    }
}

void MenuModeConfigureSeats::removePlayer(int32_t id)
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    for(std::vector<std::pair<std::string, int32_t> >::iterator it = mPlayers.begin(); it != mPlayers.end();)
    {
        std::pair<std::string, int32_t>& player = *it;
        if(player.second != id)
        {
            ++it;
            continue;
        }

        mPlayers.erase(it);
        for(int seatId : mSeatIds)
        {
            std::string name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
            CEGUI::Combobox* combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
            for(uint32_t i = 0; i < combo->getItemCount();)
            {
                CEGUI::ListboxItem* selItem = combo->getListboxItemFromIndex(i);
                if(selItem->getID() == static_cast<CEGUI::uint>(id))
                {
                    if(selItem->isSelected())
                        combo->setText("");

                    combo->removeItem(selItem);
                }
                else
                    ++i;
            }
        }
        break;
    }
}

void MenuModeConfigureSeats::fireSeatConfigurationToServer()
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");

    ClientNotification* notif = new ClientNotification(ClientNotificationType::seatConfigurationRefresh);

    for(int seatId : mSeatIds)
    {
        CEGUI::Combobox* combo;
        CEGUI::ListboxItem* selItem;
        std::string name;
        notif->mPacket << seatId;
        name = COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        selItem = combo->getSelectedItem();
        if(selItem != nullptr)
        {
            int32_t factionIndex = static_cast<int32_t>(selItem->getID());
            notif->mPacket << true << factionIndex;
        }
        else
        {
            notif->mPacket << false;
        }

        name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        selItem = combo->getSelectedItem();
        if(selItem != nullptr)
        {
            int32_t playerId = selItem->getID();
            notif->mPacket << true << playerId;
        }
        else
        {
            notif->mPacket << false;
        }

        name = COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        selItem = combo->getSelectedItem();
        if(selItem != nullptr)
        {
            int32_t teamId = selItem->getID();
            notif->mPacket << true << teamId;
        }
        else
        {
            notif->mPacket << false;
        }
    }

    // Until the server has sent its values, the window shows the defaults and none of its values is chosen
    CEGUI::Window* generalPage = getGeneralPage(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));
    const uint32_t notChosen = GameMap::SKIRMISH_SETTING_UNCHOSEN;
    notif->mPacket << getSettingValue(generalPage, COMBOBOX_GOLD_DENSITY, notChosen);
    notif->mPacket << getSettingValue(generalPage, COMBOBOX_MANA_REGENERATION, notChosen);
    notif->mPacket << (mSettingsReceived ? getSpinnerValue(generalPage, SPINNER_MAX_CREATURES) : notChosen);
    notif->mPacket << (mSettingsReceived ? getSpinnerValue(generalPage, SPINNER_GAME_SPEED) : notChosen);
    notif->mPacket << (mSettingsReceived ? getSpinnerValue(generalPage, SPINNER_GAME_DURATION) : notChosen);
    notif->mPacket << getSettingValue(generalPage, COMBOBOX_FOG_OF_WAR, notChosen);
    notif->mPacket << getSettingValue(generalPage, COMBOBOX_HEART_DESTROYED, notChosen);

    uint32_t nbCreatureLimits = mSettingsReceived ? static_cast<uint32_t>(mLimitSpinners.size()) : 0;
    notif->mPacket << nbCreatureLimits;
    if(mSettingsReceived)
    {
        for(const std::pair<const std::string, CEGUI::Spinner*>& limit : mLimitSpinners)
            notif->mPacket << limit.first << static_cast<uint32_t>(limit.second->getCurrentValue());
    }

    uint32_t nbSkillStates = mSettingsReceived ? static_cast<uint32_t>(mItemButtons.size()) : 0;
    notif->mPacket << nbSkillStates;
    if(mSettingsReceived)
    {
        for(const std::pair<const uint32_t, CEGUI::Window*>& item : mItemButtons)
            notif->mPacket << item.first << mItemStates[item.first];
    }
    ODClient::getSingleton().queueClientNotification(notif);
}

void MenuModeConfigureSeats::activatePlayerConfig()
{
    mIsActivePlayerConfig = true;
    GameMap* gameMap = ODFrameListener::getSingleton().getClientGameMap();
    CEGUI::Window* listPlayersWindow = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    listPlayersWindow->setText(Gui::toCeguiText(Translation::tr("mode.menu.seats.please_configure",
        {{"name", LevelText::display(gameMap->getLevelName())}})));
    bool enabled = true;

    for(int seatId : mSeatIds)
    {
        Seat* seat = gameMap->getSeatById(seatId);

        std::string name;
        CEGUI::Combobox* combo;

        name = COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(listPlayersWindow->getChild(name));
        if(combo->getItemCount() > 1)
            combo->setEnabled(enabled);

        name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(listPlayersWindow->getChild(name));
        if(enabled)
        {
            if(seat->getPlayerType().compare(Seat::PLAYER_TYPE_INACTIVE) != 0)
                combo->setEnabled(enabled);
        }
        else
            combo->setEnabled(enabled);

        name = COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(listPlayersWindow->getChild(name));
        if(combo->getItemCount() > 1)
            combo->setEnabled(enabled);
    }

    for(CEGUI::Window* settingWindow : mHostSettingWindows)
        settingWindow->setEnabled(enabled);

    CEGUI::Window* startButton = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers/LaunchGameButton");
    startButton->setEnabled(enabled);

    // The seats of a campaign level (and of a --run-level test) are predefined, so the game is started without asking
    if(Campaign::getSingleton().isActive() || RunLevelTest::isActive())
    {
        CEGUI::EventArgs args;
        launchSelectedButtonPressed(args);
    }
}

void MenuModeConfigureSeats::refreshSeatConfiguration(ODPacket& packet)
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    for(int seatId : mSeatIds)
    {
        CEGUI::Combobox* combo;
        bool isSelected;
        int seatIdPacket;
        CEGUI::ListboxItem* selItem = nullptr;
        OD_ASSERT_TRUE(packet >> seatIdPacket);
        OD_ASSERT_TRUE_MSG(seatId == seatIdPacket, "seatId=" + Helper::toString(seatId) + ", seatIdPacket=" + Helper::toString(seatIdPacket));
        std::string name;
        name = COMBOBOX_PLAYER_FACTION_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        OD_ASSERT_TRUE(packet >> isSelected);
        if(isSelected)
        {
            int32_t factionIndex = -1;
            OD_ASSERT_TRUE(packet >> factionIndex);
            uint32_t id = static_cast<uint32_t>(factionIndex);
            selItem = nullptr;
            for(uint32_t i = 0; i < combo->getItemCount(); ++i)
            {
                CEGUI::ListboxItem* item = combo->getListboxItemFromIndex(i);
                if(isSelected && item->getID() == id)
                    selItem = item;

                combo->setItemSelectState(item, false);
            }
            if(selItem != nullptr)
            {
                combo->setText(selItem->getText());
                combo->setItemSelectState(selItem, true);
            }
        }

        name = COMBOBOX_PLAYER_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        OD_ASSERT_TRUE(packet >> isSelected);
        int32_t playerId = 0;
        if(isSelected)
        {
            OD_ASSERT_TRUE(packet >> playerId);
        }

        // Because of a bug in CEGUI::Combobox, the text is unset if we call setItemSelectState
        // on an unselected item that has the same text as the currently selected one. For
        // this reason, we start by unselecting everything and we will select after if
        // there is something to select
        selItem = nullptr;
        for(uint32_t i = 0; i < combo->getItemCount(); ++i)
        {
            CEGUI::ListboxItem* item = combo->getListboxItemFromIndex(i);
            if(isSelected && item->getID() == static_cast<uint32_t>(playerId))
                selItem = item;

            combo->setItemSelectState(item, false);
        }
        if(selItem != nullptr)
        {
            combo->setText(selItem->getText());
            combo->setItemSelectState(selItem, true);
        }

        name = COMBOBOX_TEAM_ID_PREFIX + Helper::toString(seatId);
        combo = static_cast<CEGUI::Combobox*>(playersWin->getChild(name));
        OD_ASSERT_TRUE(packet >> isSelected);
        int32_t teamId = 0;
        if(isSelected)
        {
            OD_ASSERT_TRUE(packet >> teamId);
        }
        selItem = nullptr;
        for(uint32_t i = 0; i < combo->getItemCount(); ++i)
        {
            CEGUI::ListboxItem* item = combo->getListboxItemFromIndex(i);
            if(isSelected && item->getID() == static_cast<uint32_t>(teamId))
                selItem = item;

            combo->setItemSelectState(item, false);
        }
        if(selItem != nullptr)
        {
            combo->setText(selItem->getText());
            combo->setItemSelectState(selItem, true);
        }
    }

    uint32_t goldDensityPercent;
    uint32_t manaRegenerationPercent;
    uint32_t maxCreaturesSetting;
    OD_ASSERT_TRUE(packet >> goldDensityPercent);
    OD_ASSERT_TRUE(packet >> manaRegenerationPercent);
    OD_ASSERT_TRUE(packet >> maxCreaturesSetting);
    uint32_t gameSpeedPercent;
    uint32_t gameDurationMinutes;
    uint32_t fogOfWar;
    uint32_t heartDestroyedReward = GameMap::SKIRMISH_HEART_REWARD_MANA;
    OD_ASSERT_TRUE(packet >> gameSpeedPercent);
    OD_ASSERT_TRUE(packet >> gameDurationMinutes);
    OD_ASSERT_TRUE(packet >> fogOfWar);
    OD_ASSERT_TRUE(packet >> heartDestroyedReward);

    // The window is changed to what the server says. This must not be sent back
    mIsRefreshing = true;
    CEGUI::Window* generalPage = getGeneralPage(getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats));
    selectSettingValue(generalPage, COMBOBOX_GOLD_DENSITY, goldDensityPercent);
    selectSettingValue(generalPage, COMBOBOX_MANA_REGENERATION, manaRegenerationPercent);
    selectSettingValue(generalPage, COMBOBOX_FOG_OF_WAR, fogOfWar);
    selectSettingValue(generalPage, COMBOBOX_HEART_DESTROYED, heartDestroyedReward);
    // 0 means that the default number of creatures is used
    if(maxCreaturesSetting == SETTING_MAX_CREATURES_DEFAULT)
        maxCreaturesSetting = ConfigManager::getSingleton().getMaxCreaturesPerSeatDefault();
    static_cast<CEGUI::Spinner*>(generalPage->getChild(SPINNER_MAX_CREATURES))->setCurrentValue(maxCreaturesSetting);
    static_cast<CEGUI::Spinner*>(generalPage->getChild(SPINNER_GAME_SPEED))->setCurrentValue(gameSpeedPercent);
    static_cast<CEGUI::Spinner*>(generalPage->getChild(SPINNER_GAME_DURATION))->setCurrentValue(gameDurationMinutes);

    uint32_t nbCreatureLimits;
    OD_ASSERT_TRUE(packet >> nbCreatureLimits);
    for(uint32_t i = 0; i < nbCreatureLimits; ++i)
    {
        std::string className;
        uint32_t limit;
        OD_ASSERT_TRUE(packet >> className >> limit);
        std::map<std::string, CEGUI::Spinner*>::iterator itLimit = mLimitSpinners.find(className);
        if(itLimit != mLimitSpinners.end())
            itLimit->second->setCurrentValue(limit);
    }

    uint32_t nbSkillStates;
    OD_ASSERT_TRUE(packet >> nbSkillStates);
    for(uint32_t i = 0; i < nbSkillStates; ++i)
    {
        uint32_t skillType;
        uint32_t skillState;
        OD_ASSERT_TRUE(packet >> skillType >> skillState);
        std::map<uint32_t, CEGUI::Window*>::iterator itItem = mItemButtons.find(skillType);
        if(itItem == mItemButtons.end() || skillState > static_cast<uint32_t>(GameMap::SkirmishItemState::needsResearch))
            continue;

        mItemStates[skillType] = skillState;
        itItem->second->setText(Gui::toCeguiText(itemStateText(skillState)));
    }
    mIsRefreshing = false;
    mSettingsReceived = true;

    // The speed of the game is also needed to animate the game when it starts
    ODFrameListener::getSingleton().getClientGameMap()->setGameRules(gameSpeedPercent, gameDurationMinutes,
        fogOfWar != 0, heartDestroyedReward);
}

void MenuModeConfigureSeats::receiveChat(const ChatMessage& chat)
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    // Adds the message right away
    CEGUI::Window* chatWin = playersWin->getChild("GameChatText");
    chatWin->appendText(reinterpret_cast<const CEGUI::utf8*>(chat.getMessageAsString().c_str()));

    // Ensure the latest text is shown
    CEGUI::Scrollbar* scrollBar = reinterpret_cast<CEGUI::Scrollbar*>(chatWin->getChild("__auto_vscrollbar__"));
    scrollBar->setScrollPosition(scrollBar->getDocumentSize());
}

bool MenuModeConfigureSeats::chatText(const CEGUI::EventArgs& e)
{
    CEGUI::Window* playersWin = getModeManager().getGui().getGuiSheet(Gui::guiSheet::configureSeats)->getChild("ListPlayers");
    CEGUI::Editbox* chatEdit = static_cast<CEGUI::Editbox*>(playersWin->getChild("GameChatEditBox"));
    const std::string txt = chatEdit->getText().c_str();

    ODClient::getSingleton().queueClientNotification(ClientNotificationType::chat, txt);

    chatEdit->setText("");

    return true;
}
