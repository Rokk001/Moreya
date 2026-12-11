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

#ifndef GAMEMODE_H
#define GAMEMODE_H

#include "GameEditorModeBase.h"

#include "modes/DebriefingTable.h"
#include "modes/DefeatHeartBurst.h"
#include "modes/DefeatSequence.h"
#include "modes/InputCommand.h"
#include "modes/InputBridge.h"
#include "modes/PossessionBarRules.h"
#include "modes/SettingsWindow.h"
#include "game/CreaturePanelData.h"
#include "game/TrapProductionData.h"
#include "entities/ItemInstance.h"
#include "rooms/RoomAlchemyLab.h"
#include "rooms/RoomManagerNavigation.h"

#include "utils/ConfigManager.h"
#include <CEGUI/EventArgs.h>
#include <CEGUI/String.h>
#include <map>
#include <chrono>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

namespace CEGUI
{
class Window;
}

class Creature;
class CreaturePanel;
class GameEntity;
class ItemBagEntity;
class MiniMapDrawnFull;
class MenuModeLoad;
class SocialWindow;
class WorkersWindow;
class GroupsWindow;
class TutorialWindow;
struct LevelScriptTutorialState;
class ODPacket;

enum class SpellType;
enum class SkillType;

//! \brief utility class to store and display the current skill completion. To make clearer
//! if it fills up or down, we fill it smoothly each time the player opens the skill tree
class SkillCurrentCompletion
{
public:
    SkillCurrentCompletion()
    {
        resetValue();
    }

    void resetValue()
    {
        mProgressBar = nullptr;
        mCompleteness = 0;
        mCompletenessDisplayed = 0;
    }

    void setValue(CEGUI::ProgressBar* progressBar, float completeness)
    {
        mProgressBar = progressBar;
        mCompleteness = completeness;
        mCompletenessDisplayed = 0;
    }

    //! \brief The progressbar to update at each frame update
    CEGUI::ProgressBar* mProgressBar;
    //! \brief The completeness
    float mCompleteness;
    //! \brief Value currently displayed [0-completeness]
    float mCompletenessDisplayed;
};



//! \brief Handles keeper input, game windows and synchronized room controls.
//! \brief Handles dungeon play controls, the keeper's room and creature windows, and contextual item information.
class GameMode final : public GameEditorModeBase, public InputCommand
{
 public:
    //! \brief Connects the in-game controls and existing objectives window to the mode manager.
    GameMode(ModeManager*);

    virtual ~GameMode();

    //! \brief Leaves the game exactly as the Yes button of the quit dialog does (used by the return-to-menu test run).
    void quitToMenu();

    /*! \brief Process the mouse movement event.
     *
     * The function uses ground targeting for room construction and surface targeting
     * for other actions to handle dragging selections and selecting creatures.
     */
    virtual bool mouseMoved     (const OIS::MouseEvent &arg) override;

    /*! \brief Handle mouse clicks.
     *
     * This function uses the current action target to determine whether a creature
     * or a selection of eligible tiles is being dragged.
     */
    //! \brief Handles game clicks and opens the owner's laboratory from its floor tile.
    virtual bool mousePressed   (const OIS::MouseEvent &arg, OIS::MouseButtonID id) override;

    /*! \brief Handle mouse button releases.
     *
     * Finalize the selection of tiles or drop a creature when the user releases the mouse button.
     */
    virtual bool mouseReleased  (const OIS::MouseEvent &arg, OIS::MouseButtonID id) override;
    //! \brief Cancels world selection, pending hand drops and mouse camera rotation.
    void cancelMouseInput() override;

    //! \brief Handle the keyboard input.
    virtual bool keyPressed     (const OIS::KeyEvent &arg) override;

    /*! \brief Process the key up event.
     *
     * When a key is released during normal gamplay the camera movement may need to be stopped.
     */
    virtual bool keyReleased    (const OIS::KeyEvent &arg) override;

    /*! \brief defines what the hotkeys do
     *
     * currently the only thing the hotkeys do is moving the camera around.
     * If the shift key is pressed we store this hotkey location
     * otherwise we fly the camera to a stored position.
     */
    virtual void handleHotkeys  (OIS::KeyCode keycode) override;

    //! \brief Updates game HUD state and keeper control availability each frame.
    //! \brief Refreshes the interface and the laboratory button's room availability.
    void onFrameStarted(const Ogre::FrameEvent& evt) override;
    void onFrameEnded(const Ogre::FrameEvent& evt) override;
    void receiveEventShortNotice(EventMessage* event) override;

    //! \brief Called when the game mode is activated
    //! Used to call the corresponding Gui Sheet.
    void activate() override;
    void deactivate() override;

    //! \brief Called when exit button is pressed; pausing and resuming the game have their sounds
    void popupExit(bool pause);

    virtual void notifyGuiAction(GuiAction guiAction) override;

    //! \brief Shows/hides/toggles the help window
    bool showHelpWindow(const CEGUI::EventArgs& = {});
    bool hideHelpWindow(const CEGUI::EventArgs& = {});
    bool toggleHelpWindow(const CEGUI::EventArgs& = {});

    //! \brief Shows/hides/toggles the objectives window
    bool showObjectivesWindow(const CEGUI::EventArgs& = {});
    bool hideObjectivesWindow(const CEGUI::EventArgs& = {});
    bool toggleObjectivesWindow(const CEGUI::EventArgs& = {});

    //! \brief Shows/toggles the Dungeonbook (creature list and post feed) and closes it again
    bool toggleSocialWindow(const CEGUI::EventArgs& = {});
    //! \brief Connects the single management frame and its room row buttons.
    void initializeRoomManager();
    //! \brief Synchronizes owned rows, selection, page subscriptions and status dots.
    void refreshRoomManager();
    //! \brief Toggles the frame on its first owned room and closes other game windows.
    bool toggleRoomManager(const CEGUI::EventArgs& = {});
    //! \brief Selects a shortcut target, optionally closing other windows and toggling it.
    bool selectRoomManagerType(RoomType type, bool closeOthers = false, bool toggle = true);
    //! \brief Selects a clicked room row without closing other windows.
    bool selectRoomManagerRow(const CEGUI::EventArgs&);
    //! \brief Closes the frame and releases all page subscriptions.
    bool closeRoomManager(const CEGUI::EventArgs& = {});
    //! \brief Starts the merchant subscription when its embedded page is selected.
    void showMerchantPage();
    //! \brief Navigation state shared by shortcuts, ownership updates and the frame.
    RoomManagerNavigation mRoomManagerNavigation;
    //! \brief Page whose controls currently hold active subscriptions.
    RoomType mRoomManagerPageType = RoomType::nullRoomType;

    //! \brief Connects the approved merchant controls to owner-only requests.
    void initializeMerchantWindow();
    //! \brief Opens or closes the merchant stock window and its live subscription.
    bool toggleMerchantWindow(const CEGUI::EventArgs& = {});
    //! \brief Closes the window and ends live stock updates.
    bool hideMerchantWindow(const CEGUI::EventArgs& = {});
    //! \brief Sends the selected five-point margin step to the server.
    bool changeMerchantMargin(const CEGUI::EventArgs& = {});
    //! \brief Switches the merchant reservation mode between fair and profit.
    bool cycleMerchantMode(const CEGUI::EventArgs& = {});
    //! \brief Buys the selected stable goods index for the keeper.
    bool buyMerchantItem(const CEGUI::EventArgs& = {});
    //! \brief Refreshes selected-row tooltip, price and treasury affordability.
    bool refreshMerchantSelection(const CEGUI::EventArgs& = {});
    //! \brief Opens the clicked stock item confirmation even when it is unaffordable.
    bool confirmMerchantItem(const CEGUI::EventArgs&);
    //! \brief Updates the hovered stock tooltip and keeps it beside the pointer.
    bool hoverMerchantItem(const CEGUI::EventArgs&);
    //! \brief Closes the pending purchase without changing stock.
    bool cancelMerchantItem(const CEGUI::EventArgs& = {});
    //! \brief Reads a complete merchant stock snapshot without adopting a truncated response.
    void receiveMerchantWindow(ODPacket& packet);
    //! \brief Applies the validated margin and mode snapshot from the server.
    void setMerchantSettingsShown(int32_t margin, const std::string& mode);
    //! \brief Shows the Dungeonbook above the other windows with the creature selected, on its first creature
    //! page. Every way that shows a creature's information ends here (see openDungeonbookOnCreature).
    void showSocialWindow(const std::string& selectedCreature);
    //! \brief Sandbox panel: shows or hides the window
    bool toggleSandboxWindow(const CEGUI::EventArgs& = {});
    //! \brief Sandbox panel: hides the window
    bool hideSandboxWindow(const CEGUI::EventArgs& = {});
    //! \brief Sandbox panel: changes the level of the heroes (left click up, right click down)
    bool onSandboxHeroLevelClicked(const CEGUI::EventArgs& e);
    //! \brief Sandbox panel: asks the server for the selected hero at the chosen level in the hand
    bool takeSandboxHero(const CEGUI::EventArgs& = {});
    //! \brief Sandbox panel: asks the server for a single hero wave
    bool startSandboxSingleInvasion(const CEGUI::EventArgs& = {});
    //! \brief Sandbox panel: asks the server for all hero waves one after the other
    bool startSandboxContinualInvasion(const CEGUI::EventArgs& = {});
    //! \brief Raid panel: shows the countdown until the raid (with the button that opens the Moreya gate early while
    //! the gate is closed) or until its next group, hidden when no raid group waits
    void updateRaidPanel();
    //! \brief Raid panel: asks the server to open the Moreya gate now, so that the raid comes at once
    bool openRaidGate(const CEGUI::EventArgs& = {});
    //! \brief Shows the score and the room timer the server sent (on the HUD and in the sandbox window) and
    //! opens the prompt when the server tells that the realm is complete
    void updateSandboxStatus();
    //! \brief The prompt after a completed realm: leave for the next realm, or stay in this one
    bool onSandboxNextRealm(const CEGUI::EventArgs& = {});
    //! \brief Stays in the current realm: closes the realm prompt window and keeps playing.
    bool onSandboxStay(const CEGUI::EventArgs& = {});

    //! \brief Shows/hides/toggles the player settings window
    //! \brief Casino payout control, opened by clicking on one of the player's casinos
    void showCasinoPayoutWindow(Tile* tile);
    //! \brief Opens this keeper's shared ghost controls for one of his ghost room tiles.
    void showGhostRoomWindow(Tile* tile);
    //! \brief Opens or closes the ghost room window from its button above the minimap (decision 800).
    bool toggleGhostRoomWindow(const CEGUI::EventArgs& = {});
    //! \brief Returns a tile of one of the local keeper's ghost rooms, the remembered one first, or null without one.
    Tile* findOwnGhostRoomTile() const;
    //! \brief Hides the ghost room controls.
    bool hideGhostRoomWindow(const CEGUI::EventArgs& = {});
    //! \brief Cycles the product and requests the server to apply it.
    bool cycleGhostProduct(const CEGUI::EventArgs& = {});
    //! \brief Toggles own-ghost revival and sends the current settings.
    bool toggleGhostRevive(const CEGUI::EventArgs& = {});
    //! \brief Shows authoritative settings for the currently selected room tile.
    void setGhostRoomSettingsShown(int32_t x, int32_t y, uint32_t product, bool revive);
    //! \brief Refreshes the exact one-decimal bar and keeper-wide switch captions.
    void refreshGhostRoomWindow();

    //! \brief Shows the portal overview of the room manager (the places of every own portal, used and free, and
    //! their sum).
    void refreshPortalPage();
    //! \brief Opens the keeper-wide patient list from an owned infirmary tile or navigation control.
    void showInfirmaryWindow(Tile* tile = nullptr);
    //! \brief Toggles the keeper-wide infirmary controls.
    bool toggleInfirmaryWindow(const CEGUI::EventArgs& = {});
    //! \brief Hides the patient list and stops its server subscription.
    bool hideInfirmaryWindow(const CEGUI::EventArgs& = {});
    //! \brief Switches the payer and sends the current settings.
    bool cycleInfirmaryPayer(const CEGUI::EventArgs& = {});
    //! \brief Switches healing and sends the current settings.
    bool toggleInfirmaryHealing(const CEGUI::EventArgs& = {});
    //! \brief Snaps the discharge slider to ten-percent steps and sends its setting.
    bool changeInfirmaryThreshold(const CEGUI::EventArgs& = {});
    //! \brief Opens the Dungeonbook on the selected patient, as a middle click on the patient does.
    bool selectInfirmaryPatient(const CEGUI::EventArgs& = {});
    //! \brief Applies authoritative settings and optionally patient rows from the server.
    void receiveInfirmaryWindow(ODPacket& packet, bool patients);
    //! \brief Sends the three current keeper settings to the server.
    void sendInfirmarySettings();
    bool hideCasinoPayoutWindow(const CEGUI::EventArgs& = {});
    bool cycleCasinoPayout(const CEGUI::EventArgs& = {});
    //! \brief Called when the server tells the payout level of a casino. It is only shown if
    //! it is the casino the window is open for.
    void setCasinoPayoutShown(int tileX, int tileY, uint32_t level);
    //! \brief Opens or closes this keeper's laboratory overview.
    bool toggleAlchemyLabWindow(const CEGUI::EventArgs& e);
    //! \brief Opens the owner's laboratory overview after a tile click.
    void showAlchemyLabWindow();
    //! \brief Stops laboratory updates when its close control is used.
    bool hideAlchemyLabWindow(const CEGUI::EventArgs& e);
    //! \brief Requests the next approved brewing mode from the server.
    bool cycleLabMode(const CEGUI::EventArgs& e);
    //! \brief Displays a validated owner-seat laboratory snapshot.
    void setLabWindowData(const LabWindowData& data);
    //! \brief Sets the item and potion names of the merchant stock and laboratory tooltips again after the language
    //! changed (checked every frame, R2.4).
    void refreshItemNameTexts();
    //! \brief Updates the mode label and client seat from an authoritative setting.
    void setLabModeShown(int32_t mode);

    //! \brief Tavern window, opened by clicking on a tile of one of the player's taverns. It shows who pays for
    //! the beer and whether beer is researched.
    //! \param tile The clicked tavern tile.
    void showTavernWindow(Tile* tile);
    //! \brief Closes the tavern window.
    bool hideTavernWindow(const CEGUI::EventArgs& = {});
    //! \brief Asks the server to switch who pays for the beer of the tavern the window is open for.
    bool cycleTavernPayer(const CEGUI::EventArgs& = {});
    //! \brief Called when the server tells the state of a tavern. It is only shown if it is the tavern the window
    //! is open for.
    //! \param tileX The x coordinate of a tile of the tavern.
    //! \param tileY The y coordinate of a tile of the tavern.
    //! \param payer The payer (TavernPayer as a number).
    //! \param beerResearched True when the tavern serves beer.
    //! \param beerPrice The gold one beer costs.
    //! \param hasMinimumBlock Whether the room has a full three by three block.
    void setTavernWindowShown(int tileX, int tileY, uint32_t payer, bool beerResearched, double beerPrice, bool hasMinimumBlock);
    //! \brief Called when the server tells who pays for the beer of a tavern. It is only shown if it is the tavern
    //! the window is open for.
    //! \param tileX The x coordinate of a tile of the tavern.
    //! \param tileY The y coordinate of a tile of the tavern.
    //! \param payer The payer (TavernPayer as a number).
    void setTavernPayerShown(int tileX, int tileY, uint32_t payer);

    //! \brief Lava spa window, opened by clicking on a tile of one of the player's lava spas. It shows the price of
    //! a bath and who pays for it.
    //! \param tile The clicked spa tile.
    void showSpaWindow(Tile* tile);
    //! \brief Closes the lava spa window.
    bool hideSpaWindow(const CEGUI::EventArgs& = {});
    //! \brief Asks the server to switch who pays for a bath of the lava spa the window is open for.
    bool cycleSpaPayer(const CEGUI::EventArgs& = {});
    //! \brief Called when the server tells the state of a lava spa. It is only shown if it is the spa the window
    //! is open for.
    //! \param tileX The x coordinate of a tile of the spa.
    //! \param tileY The y coordinate of a tile of the spa.
    //! \param payer The payer (SpaPayer as a number).
    //! \param bathPrice The gold one bath costs.
    void setSpaWindowShown(int tileX, int tileY, uint32_t payer, double bathPrice);

    //! \brief Whether the local keeper's seat knocks out defeated enemy creatures instead of killing them.
    bool isLocalKoCreaturesEnabled() const;
    //! \brief Asks the server to set the KO setting of the local keeper's seat (settings window, Apply).
    //! \param enabled True to knock out defeated enemy creatures instead of killing them.
    void requestKoCreaturesSetting(bool enabled);
    //! \brief Synchronize settings displayed in the menu with settings in the seat (the KO setting of the
    //! settings window)
    void syncPlayerSettings();

    //! \brief Shows/hides/toggles the Skill window
    bool showSkillWindow(const CEGUI::EventArgs& = {});
    bool hideSkillWindow(const CEGUI::EventArgs& = {});
    bool toggleSkillWindow(const CEGUI::EventArgs& = {});
    bool applySkillWindow(const CEGUI::EventArgs& = {});
    bool unselectAllSkillWindow(const CEGUI::EventArgs& = {});
    bool autoFillSkillWindow(const CEGUI::EventArgs& = {});
    void closeSkillWindow(bool saveSkill);
    //! \brief Shows the data received from the server in the production window and keeps
    //! the selected order selected.
    void refreshTrapProductionQueue(const TrapProductionData& data);

    //! \brief Entry point of the defeat sequence, called once when the server reports that the local
    //! player lost. conquerorSeatId is the seat that destroyed the heart (-1 if unknown); the heart tile
    //! is the centre tile of the destroyed heart (-1/-1 if unknown).
    void startDefeatSequence(int32_t conquerorSeatId, int32_t heartTileX, int32_t heartTileY);

    //! \brief Called once when the defeat sequence has run to its end (the screen is black).
    //! Opens the debriefing window on the black screen.
    void onDefeatSequenceFinished();

    //! \brief Shows the victory result after the server saved campaign progress.
    void showCampaignVictory(const std::string& goalsDisplay);

    //! \brief Returns to the campaign map after the player acknowledges victory.
    bool onClickCampaignVictoryConfirm(const CEGUI::EventArgs&);

    //! \brief Shows/hides/toggles the options window
    bool showOptionsWindow(const CEGUI::EventArgs& = {});
    bool hideOptionsWindow(const CEGUI::EventArgs& = {});
    bool toggleOptionsWindow(const CEGUI::EventArgs& = {});
    //! \brief Closing the options window goes back from the end game page, otherwise hides it.
    bool closeOptionsWindow(const CEGUI::EventArgs& = {});
    //! \brief Switches the options window to the end game page.
    bool showEndGameFromOptions(const CEGUI::EventArgs& = {});
    //! \brief Shows the buttons of the end game page (true) or of the options page (false).
    //! \param endGame True to show the end game page, false to show the normal options page.
    void setOptionsPage(bool endGame);
    bool toggleControlPanel(const CEGUI::EventArgs& = {});

    void toggleAllowTileDebugWindow(){ showTileDebugWindow = !showTileDebugWindow ;};
    //! \brief Refreshes the player current goals. The text holds one text or text reference per line (Translation::
    //! resolveLines); it is kept and shown again when the language changes. A change of the goals is heard.
    void refreshPlayerGoals(const std::string& goalsDisplayString);

    //! \brief Refreshed the main ui data, such as mana, gold, ...
    void refreshMainUI();
    //! \brief Writes the text next to the mouse pointer again, so that the price it shows
    //! follows the gold and mana the server just sent without needing a mouse move.
    void refreshPointerInfoText();
    //! \brief Passes the latest creature counts received from the server to the creature panel
    void refreshCreaturePanel(const CreaturePanelData& data);

    void selectSquaredTiles(int tileX1, int tileY1, int tileX2, int tileY2) override;
    void selectTiles(const std::vector<Tile*> tiles) override;
    void unselectAllTiles() override;

    //! \brief Displays ordinary context text and clears any preceding item image.
    void displayText(const Ogre::ColourValue& txtColour, const std::string& txt) override;
    //! \brief Displays the text next to the pointer (for example a price) rather than in the context line.
    void displayPointerText(const Ogre::ColourValue& txtColour, const std::string& txt) override;

    //! \brief Called when the skill window is displayed. This function will call the Seat to get
    //! the current skill tree and update it as the player clicks on the skill buttons by calling
    //! skillButtonTreeClicked
    void resetSkillTree();
    //! \brief Called when the player clicks a skill in the skill tree. Note that resetSkillTree
    //! should be called before calling skillButtonTreeClicked
    //! Returns true if the pending list have been changed and false otherwise
    bool skillButtonTreeClicked(SkillType type);
    //! \brief Removes from the pending list the entries that can no longer be researched (a parent or a
    //! tab gate they needed was removed), checking them in order with the rules of the server
    void dropInvalidPendingSkills();
    //! \brief Called when the player closes the skill tree. If apply is true, the changes
    //! should be sent to the server (with the sound of the queued research). If false, the changes should be canceled.
    void endSkillTree(bool apply);

    //! \brief Called at each frame. It checks if the Gui should be refreshed (for example,
    //! if a skill is done) and, if yes, refreshes accordingly. A change of the research progress alone refreshes
    //! only while the skill tree is open; while it is closed, the refresh is kept for when the tree opens.
    //! Starting a campaign level and building or losing the Workshop also refresh, since the build navigation of a
    //! campaign level depends on them.
    //! \param forceRefresh Refresh the gui even if no changes was declared by the local player Seat.
    void refreshGuiSkill(bool forceRefresh = false);

    //! \brief Lays out the research nodes in the rows of their tier on the page of their tab and draws the paths
    //! from each parent to the skills that need it (parents in the same tab only), coloured by whether they are done.
    //! Called when the research is refreshed and when the size of the window changes.
    void refreshSkillConnections();

    //! \brief Called at each frame. Updates spell cooldowns.
    void refreshSpellButtonCoolDowns();

    //! \brief Refresh the selected action, target preview and resource/cooldown feedback without executing it.
    void refreshActionFeedback(float elapsed);

    Creature* getClosestCreature(Tile*);

    //! \brief Called on client side when the local player takes control of a creature (possession)
    void notifyPossessionStarted();

    //! \brief Called on client side when the local player is no longer in control of a creature
    void notifyPossessionEnded();

    //! \brief Called on client side with the skill bar the server sent for the possessed creature (possessionSkillBar):
    //! one slot per skill key in key order. The bar shows it while the possession view is open.
    void setPossessionSkillBar(const std::vector<PossessionBarRules::Slot>& slots);

    //! \brief Called on client side with the tutorial window the server sent (tutorialWindow): a step or hint of a
    //! campaign level, its glowing HUD button and its arrow.
    void setTutorialWindow(const LevelScriptTutorialState& state);

protected:
    //! \brief Leaves the game: starts the level again when that was asked, to the desktop, to the campaign menu while a campaign level is played, otherwise to the main menu
    bool onClickYesQuitMenu(const CEGUI::EventArgs& /*arg*/);

    //! \brief The different Game Options Menu handlers.
    //! showQuitMenuFromOptions asks for confirmation before leaving the game to the main menu.
    bool showQuitMenuFromOptions(const CEGUI::EventArgs& e = {});
    //! \brief Options menu handler that marks the exit as a level restart (not a quit) and opens the exit confirmation popup
    //! \param e CEGUI event arguments, not used
    //! \return true, the event was handled
    bool showRestartLevelFromOptions(const CEGUI::EventArgs& e = {});
    //! \brief Asks for confirmation before the application is closed.
    bool showExitApplicationFromOptions(const CEGUI::EventArgs& e = {});
    bool saveGame(const CEGUI::EventArgs& e = {});
    //! \brief Opens the in-game saved-game browser.
    bool loadGame(const CEGUI::EventArgs& e = {});
    //! \brief Opens the settings window from the options page.
    bool showSettingsFromOptions(const CEGUI::EventArgs& e = {});
    //! \brief Connects the buttons of the settings navigation window.
    void initializeSettingsNavigation();
    //! \brief Closes the modal settings navigation window.
    bool closeSettingsNavigation(const CEGUI::EventArgs& e = {});
    //! \brief Opens the settings page named like the clicked navigation button.
    bool openSettingsNavigationPage(const CEGUI::EventArgs& e);
    //! \brief Opens the camera list from the settings navigation window.
    bool openSettingsNavigationCameras(const CEGUI::EventArgs& e);
    //! \brief Closes the settings navigation window and returns to the options window.
    bool backFromSettingsNavigation(const CEGUI::EventArgs& e);
    //! \brief Shows the settings navigation window again when a page opened from it was closed.
    bool returnToSettingsNavigation(const CEGUI::EventArgs& e);
    //! \brief Brings a dialog that was just shown above the HUD and older dialogs.
    bool raiseShownDialog(const CEGUI::EventArgs& e);

    //! \brief Handle the keyboard input in normal mode
    //! \brief Handles normal shortcuts, including K for trading and L for the laboratory overview.
    virtual bool keyPressedNormal   (const OIS::KeyEvent &arg);

    //! \brief Handle the keyboard input when chat is activated; a sent message has its sound
    virtual bool keyPressedChat     (const OIS::KeyEvent &arg);

    //! \brief Handle the keyboard input in normal mode
    virtual bool keyReleasedNormal  (const OIS::KeyEvent &arg);

private:
    //! \brief Browser retained while it owns input over the running game.
    std::unique_ptr<MenuModeLoad> mLoadBrowser;
    //! \brief The population panel in the creatures tab
    std::unique_ptr<CreaturePanel> mCreaturePanel;
    std::unique_ptr<SocialWindow> mSocialWindow;
    //! The Workers window of the keeper (key J and the HUD button)
    std::unique_ptr<WorkersWindow> mWorkersWindow;
    //! The group window of the keeper (key U and the HUD button)
    std::unique_ptr<GroupsWindow> mGroupsWindow;
    //! \brief The tutorial window of a campaign level (steps of the tutorial, hints of the later levels)
    std::unique_ptr<TutorialWindow> mTutorialWindow;
    //! \brief The inputs of the keeper already reported for the tutorial (camera:moved, menu:build, ...): each kind is
    //! sent to the server once per game
    std::set<std::string> mTutorialInputsSent;

    //! \brief Reports an input of the keeper that the tutorial and the hints wait for, once per kind and game.
    void reportTutorialInput(const std::string& inputEvent);
    //! \brief The "Continue" button of the tutorial window: reports the step number or the hint id to the server.
    void onTutorialContinue(const std::string& stepOrHint);
    //! \brief The skip button of the tutorial window: the tutorial counts as done and the campaign table opens.
    void onTutorialSkip();
    std::vector<CEGUI::Window*> mHeldCreatureIcons;
    //! \brief The crossed-out hand over the hovered creature while the hand cooldown runs (K5), created on first use.
    CEGUI::Window* mHandCooldownIcon = nullptr;
    //! \brief Name of the creature under the pointer that the keeper could otherwise pick up, set every frame by
    //! handlePlayerActionNone; empty when the pointer is not over such a creature.
    std::string mHandCooldownCreatureName;
    //! \brief Creates, updates and places the held creature portraits.
    void refreshHeldCreatureIcons();
    //! \brief Label next to the hand showing the width x height of the area being dragged
    CEGUI::Window* mSelectionSizeLabel = nullptr;
    void refreshSelectionSizeLabel();
    //! \brief Event messages stay until the player dismisses them.
    bool shouldExpireEventMessages() const override { return false; }
    //! \brief Opens the message window without a selected message.
    void showEventMessages();
    //! \brief Shows the text of the message and marks it as read.
    //! \param raiseWindow Whether the message window is brought in front of the other windows.
    void showEventMessage(EventMessage* message, bool raiseWindow);
    //! \brief Removes the message and its tab and deletes the message.
    void dismissEventMessage(EventMessage* message);
    //! \brief Right-clicking a message tab dismisses its message.
    bool onEventMessagesClicked(const CEGUI::EventArgs& arg);
    //! \brief Left-clicking a message tab shows its message. The message is the user data of the tab.
    bool onEventMessageTabClicked(const CEGUI::EventArgs& arg);
    bool onEventCloseClicked(const CEGUI::EventArgs& arg);
    bool onEventDismissClicked(const CEGUI::EventArgs& arg);
    //! \brief Slides the message tabs into place, hides those that do not fit and lets the unread ones
    //! glow calmly while every tab keeps the same picture.
    //! \param elapsed Time since the last call in seconds.
    void updateEventMessageIndicator(float elapsed);
    //! \brief A pending event message and the tab that presents it in the message queue.
    struct MessageTab
    {
        EventMessage* message;
        CEGUI::Window* window;
        //! \brief Whether the player has opened the message.
        bool read;
        //! \brief Left edge of the tab in queue heights, or -1 while it is not placed yet.
        float position;
    };
    //! \brief The pending messages in the order received.
    std::vector<MessageTab> mMessageTabs;
    //! \brief The message shown in the message window, or nullptr.
    EventMessage* mSelectedEventMessage = nullptr;
    //! \brief Time within the glow period of the unread message tabs, in seconds.
    float mEventMessageFlashTime = 0.0f;

    //! \brief The saved game browser shown on top of the game, created on first use.
    //! \brief Whether the pending exit confirmation should leave to the desktop
    //! rather than back to the main menu. Set by the button that opened the
    //! confirmation popup.
    bool mExitToDesktop = false;

    //! \brief Whether the pending confirmation popup restarts the level rather than
    //! leaving the game. Set by the button that opened the confirmation popup.
    bool mRestartLevel = false;
    //! \brief Seconds of the time limit countdown that is shown on the HUD, -1 while it is hidden
    int32_t mTimeLimitShown = -1;
    //! \brief Seconds of the wave countdown that is shown on the HUD, -1 while it is hidden
    int32_t mWaveCountdownShown = -1;
    //! \brief Seconds of the raid countdown that is shown on the HUD, -1 while the raid panel is hidden, -2 while it
    //! shows that a raid group waits for the player
    int32_t mRaidCountdownShown = -1;
    //! \brief True when the raid panel shows the countdown to the raid with the open gate button
    bool mRaidGateClosedShown = false;

    //! \brief Sets whether a tile must marked or unmarked for digging.
    //! this value is based on the first marked flag tile selected.
    bool mDigSetBool;

    //! \brief Explanation of the current target shown in the context line.
    std::string mActionTargetText;
    //! \brief Whether the current action can be executed on the current target.
    bool mActionTargetValid = false;
    //! \brief Tiles the current action would affect, collected while checking the input.
    std::vector<Tile*> mPreviewTiles;
    //! \brief Tiles currently outlined in the world.
    std::vector<Tile*> mSelectedTiles;
    //! \brief Places beyond the map edge (no tile) that the dig selection would mark or unmark; they are outlined and
    //! marked like undiscovered tiles, so the player is never told where the map ends.
    std::vector<std::pair<int, int> > mPreviewEdgePlaces;

    //! \brief Index of the event in the game event queue (for zooming automatically)
    uint32_t mIndexEvent;

    //! \brief The settings window.
    SettingsWindow mSettings;
    //! \brief True while a settings page or the camera list was opened from the settings
    //! navigation window, so that closing it shows the navigation window again.
    bool mReturningToSettingsNavigation = false;

    //! \brief The level of the heroes taken from the sandbox hero toolbox
    uint32_t mSandboxHeroLevel;
    //! \brief The level file of the next realm offered by the open prompt
    std::string mSandboxNextLevel;
    //! \brief What the sandbox score and room timer of the HUD show, to set the text only on a change
    std::string mSandboxScoreShown;
    std::string mSandboxRoomShown;

    //! \brief The goals text as received from the server (with text references) and the language it is shown in
    std::string mPlayerGoalsRaw;
    std::string mPlayerGoalsLanguage;

    //! \brief Skills pending (Client side). This is copied from the seat for temporary changes while the
    //! player clicks on the skill tree window
    std::vector<SkillType> mSkillPending;
    std::map<SkillType, uint32_t> mSkillEditLevels;

    SkillCurrentCompletion mSkillCurrentCompletion;

    bool mIsSkillWindowOpen;

    //! \brief Whether the spell buttons were last shown locked because the library was lost
    bool mIsLibraryLostShown;

    //! \brief Whether the research tree and the build navigation were last shown with the rules of a campaign level
    //! (padlock on allowed but unresearched entries, question mark on forbidden ones, traps and doors only with a built
    //! Workshop)
    bool mIsCampaignLevelShown = false;

    //! \brief Whether the build navigation was last shown with a built Workshop of the local keeper
    bool mHasWorkshopShown = false;

    //! \brief Whether the research progress changed while the skill tree was closed, so the tree is refreshed
    //! when it opens
    bool mIsSkillTreeOutdated = false;

    SkillType mCurrentSkillType;
    float mCurrentSkillProgress;

    MouseMoveEvent mPreviousMousePosition;

    //! \brief Pointer movement in pixels since the middle button was pressed. A middle click that moved
    //! is a camera rotation and must not open the Dungeonbook.
    float mMiddleDragDistance;
    //! \brief Pointer position in pixels where the middle button went down
    float mMiddlePressX;
    float mMiddlePressY;

    //! \brief Opens the Dungeonbook on the creature under the pointer (or the tile debug window if enabled).
    //! Only creatures the Dungeonbook lists are picked (see getDungeonbookCreature).
    void openDungeonbookUnderPointer(const OIS::MouseEvent& arg);

    //! \brief The entity as a creature the Dungeonbook can show: a living creature of the local keeper or of an
    //! allied keeper (the roster of the book, ODServer notifyDungeonbookRoster). Null for any other entity.
    Creature* getDungeonbookCreature(GameEntity* entity) const;

    //! \brief Opens the Dungeonbook on the page of the creature. The middle click, the query action and the
    //! patient list of the infirmary all open a creature's information through this function.
    void openDungeonbookOnCreature(Creature* creature);

    //! \brief Set the help window (quite long) text.
    //! \brief Lists the game controls and their keyboard shortcuts.
    //! \brief Describes the current game controls, including the merchant shortcut.
    void setHelpWindowText();

    //! \brief Sets the tooltips of the buttons of the worker and the fighter creature group.
    void setCreatureGroupTooltips();

    //! \brief Shows the hero level of the sandbox window on its button.
    void setSandboxHeroLevelText();

    //! \brief The title of the window that defines the user cameras, with the number of the chosen slot.
    CEGUI::String getUserCameraTitle() const;

    //! \brief Sets the texts again that this mode set once, after the language changed.
    void onLanguageChanged();

    //! \brief Id of the registered language listener of Translation (0 as long as none is registered)
    unsigned int mLanguageListener = 0;

    //! \brief True when the options window shows the end of the game page, false for the options page
    bool mOptionsEndGame = false;

    //! \brief Picks room floors through walls and uses normal surface picking for other actions.
    //! While dragging, any tile (also a wall) may end the drag so the valid floors inside are built.
    bool findActionTilePositionFromMouse(const OIS::MouseEvent& arg, Ogre::Vector3& position, bool dragging);

    //! \brief Finds the place beyond the map edge under the pointer, if the digging marks apply there.
    //! A place beyond the edge can be marked for digging like an undiscovered tile: only while no creature is
    //! held and no other action is selected. Every ground point beyond the edge is a place: one farther out than
    //! the reach of EdgePlaces.h is moved to the outermost markable ring, so the marking never refuses. A drag also
    //! keeps its selection while the pointer is above the horizon.
    //! \param arg The mouse event, for the screen size
    //! \param x Receives the place coordinate
    //! \param y Receives the place coordinate
    //! \param position Receives the point under the pointer
    //! \return true if the pointer is over such a place
    bool findDigEdgePlaceFromMouse(const OIS::MouseEvent& arg, int& x, int& y, Ogre::Vector3& position);

    //! \brief Tells whether the coordinates are a place beyond the map edge that can be marked for digging now.
    bool isDigEdgePlace(int x, int y) const;

    //! \brief A sub-function called by mouseMoved()
    //! It will handle the potential mouse wheel logic
    void handleMouseWheel(const MouseWheelEvent& arg);

    //! \brief Set the state of the given skill button accordingly to the skill type given.
    //! The cast button is shown only once the skill has been researched at least to level 1.
    //! In a campaign level the build buttons of rooms, spells, traps and doors and the research fields follow the
    //! research state instead: an allowed entry not researched yet shows its darkened icon under the padlock (it can be
    //! queued but not built), a forbidden one shows the question mark in place of its icon (it can neither be queued
    //! nor built), traps and doors are hidden while no Workshop is built.
    //! \note: Called by refreshGuiSkill() for each skillType.
    void refreshSkillButtonState(const std::string& skillButton, const std::string& castButton,
        const std::string& skillProgressBar, SkillType resType);

    //! \brief Tells whether the latest mouse click was made on a relevant CEGUI widget,
    //! and thus, the game should ignore it.
    bool isMouseDownOnCEGUIWindow();
    bool isMouseWheelOnCEGUIWindow();

    //! \brief Reads the held camera keys and the mouse position (edge scrolling) once per frame
    //! and hands them to the camera. Adjusts the user view while the user camera window is open.
    void updateCameraControls(float elapsed) override;

    //! \brief Opens the window to define a user camera.
    bool showUserCameras(const CEGUI::EventArgs& = {});

    //! \brief Closes the window to define a user camera.
    bool closeUserCameras(const CEGUI::EventArgs& = {});

    //! \brief Selects the user camera whose button was clicked and shows its stored view (with the recall sound).
    bool selectUserCamera(const CEGUI::EventArgs&);

    //! \brief Stores the current view in the selected user camera (with the sound of a set bookmark).
    bool storeUserCamera(const CEGUI::EventArgs&);
    //! \brief The player pressed the button of a stored special: asks the server to use it
    bool useSpecial(const CEGUI::EventArgs& args);
    //! \brief Shows the buttons of the specials the local player has stored
    //! \brief Updates only existing stored-special buttons; item gift boxes are never stored specials.
    void refreshSpecialButtons();
    //! \brief The number of stored specials the buttons show, indexed by gift box type
    std::vector<uint32_t> mSpecialCountsShown;
    //! \brief The user camera (0 to 2) the window to define user cameras edits.
    unsigned int mUserCameraSlot = 0;

    //! Restarts the inactivity timer and stops a running idle hand effect; called on every input event.
    void resetIdleHand();
    //! Counts inactivity while the hand may idle (when eligible is true) and starts an idle hand effect once
    //! the delay has passed; held keys and ineligible frames reset the timer.
    void updateIdleHand(float elapsed, bool eligible);
    //! Seconds since the last input while the hand was eligible to idle.
    float mIdleHandElapsed = 0.0f;
    //! Keys currently held down, so that a held key counts as input even without repeat events.
    std::set<OIS::KeyCode> mIdleHandKeys;

    //! \brief Closes every open GUI layer, topmost first.
    void closeAllTopWindows();
    bool closeTrapProductionQueue(const CEGUI::EventArgs& = {});
    //! \brief Enables the move buttons according to the selected order.
    bool updateTrapProductionButtons(const CEGUI::EventArgs& = {});
    //! \brief Asks the server to move the selected order one place earlier or later.
    bool moveTrapProductionOrder(bool earlier);
    //! \brief Button handlers: ask the server to move the selected order before or after its neighbour.
    bool moveTrapProductionOrderEarlier(const CEGUI::EventArgs&);
    bool moveTrapProductionOrderLater(const CEGUI::EventArgs&);
    //! \brief Asks the server for the production data, unless a request is still open.
    void requestTrapProductionQueue();
    //! The last data received from the server. The ids of the list items in the window
    //! are indices into mTrapProductionData.orders.
    TrapProductionData mTrapProductionData;
    //! Seconds since the last request while the production window is open.
    float mProductionRefreshElapsed = 0.0f;
    //! True from sending a request until the server answer is shown.
    bool mProductionRequestPending = false;

    //! \brief Opens the full map window, or closes it when it is already open.
    bool toggleMap(const CEGUI::EventArgs& = {});
    //! \brief Closes the full map window and restores the regular minimap.
    bool closeMap(const CEGUI::EventArgs& = {});
    //! \brief Left click on the full map moves the camera there, right click closes the map.
    bool clickMap(const CEGUI::EventArgs&);
    //! \brief Left click on the minimap zoom button zooms in, right click zooms out.
    bool zoomMiniMap(const CEGUI::EventArgs&);
    bool clickHeartBadge(const CEGUI::EventArgs&);
    //! \brief Sets the tooltip of the time limit display: a script countdown or a time limit
    void updateTimeLimitTooltip(bool isCountdown);
    //! \brief Shows a detail view of the map area under the mouse cursor while the full map is open.
    void updateMapDetail();
    //! \brief Moves the camera to a room of the given type owned by the local player.
    void focusRoom(RoomType type);
    //! \brief Right-clicking the build button of a room focuses the next room of that type.
    //! The type is stored as the window id of the button.
    void connectRoomButton(RoomType type, const std::string& buttonName);
    bool onRoomButtonClicked(const CEGUI::EventArgs& args);
    //! \brief The full map shown while the map window is open, nullptr otherwise.
    std::unique_ptr<MiniMapDrawnFull> mFullMap;
    //! \brief Zoom level of the minimap before the map window was opened.
    int mSavedMiniMapZoom = 0;
    //! \brief Per room type, the index of the room the camera jumped to last.
    std::map<RoomType, size_t> mRoomFocusIndices;
    //! \brief True while the map key is held, so that key repeat does not toggle the map again.
    bool mMapKeyDown = false;


    //! \brief Tile of the casino whose payout window is open and the payout level shown
    //! \brief Own room tile used to validate keeper-wide ghost control requests.
    bool mUpdatingGhost = false;
    int32_t mGhostRoomX = -1;
    int32_t mGhostRoomY = -1;
    int mCasinoX;
    int mCasinoY;
    uint32_t mCasinoPayout;
    int32_t mInfirmaryPayer = 0;
    int32_t mInfirmaryThreshold;
    bool mInfirmaryHealOn = true;
    bool mUpdatingInfirmary = false;
    std::vector<std::string> mInfirmaryPatientNames;
    //! \brief Latest stock entries and stable indices received from the server.
    std::vector<std::pair<uint32_t, ItemInstance>> mMerchantItems;
    //! \brief The latest laboratory snapshot, shown again when the language changes.
    LabWindowData mLabWindowData;
    //! \brief True once a laboratory snapshot was received.
    bool mLabWindowDataReceived = false;
    //! \brief The language the item and potion names of the merchant and laboratory windows were last set for.
    std::string mItemNameLanguage;
    //! \brief Tracks the pending purchase across live stock snapshots.
    //! \brief Stable pending stock identity; snapshots never substitute another item.
    uint32_t mMerchantPendingId = 0;
    bool mMerchantConfirmationOpen = false;
    int32_t mMerchantMarginShown = 10;
    std::string mMerchantModeShown = "fair";
    //! \brief Prevents applying a received slider value from sending a new setting request.
    bool mMerchantUpdating = false;

    //! \brief Tile of the tavern whose window is open (-1: none) and who pays for its beer (TavernPayer as a number)
    int mTavernX;
    int mTavernY;
    uint32_t mTavernPayer;

    //! \brief Tile of the lava spa whose window is open (-1: none) and who pays for its baths (SpaPayer as a number)
    int mSpaX;
    int mSpaY;
    uint32_t mSpaPayer;

    //! \brief whether to allow showing the window with debug Tile info under middlemouse button click
    bool showTileDebugWindow;
    
    const ConfigManager &config;
    
    //! \brief Whether the local player controls a creature (possession)
    bool isLocalPlayerPossessing();

    //! \brief Handles a key press or release while the player controls a creature. Returns
    //! true if the key was used and should not be handled as a normal game key.
    bool handlePossessionKey(OIS::KeyCode key, bool pressed);

    //! \brief Called at each frame while possessing. Sends the walk direction to the server
    //! when it changed.
    void updatePossessionInput(float timeSinceLastFrame);

    //! \brief The direction the possessed creature looks at (unit vector on the ground plane)
    Ogre::Vector2 getPossessionAim();

    //! \brief Sends the possession attack request (left mouse button) to the server
    void sendPossessionAttack();

    //! \brief Sends the request to use the creature skill of the given slot (keys 1 to 9 and 0 for the slots 0 to 9,
    //! Shift and the same keys for the slots 10 to 19)
    void sendPossessionSkill(uint32_t slot);

    //! \brief Sends the possession exit request to the server (key Esc only)
    void sendPossessionExit();

    //! \brief Starts the own view of the possession: hides the keeper interface (all root windows with the chat, keeper
    //! hand, pointer, creature indicators), locks the mouse in the window and shows the crosshair
    void enterPossessionView();

    //! \brief Called each frame of the possession view: keeps the interface, the pointer and the own model of the
    //! possessed creature hidden and the crosshair in the middle of the window
    void refreshPossessionView();

    //! \brief Ends the own view of the possession: everything hidden by it comes back as it was
    void leavePossessionView();

    //! \brief Whether the possession view is shown
    bool mPossessionViewActive = false;

    //! \brief The creature whose own model the possession view hides
    std::string mPossessionViewCreatureName;

    //! \brief The root windows the possession view hid, shown again when it ends
    std::vector<CEGUI::Window*> mPossessionHiddenWindows;

    //! \brief Creates the skill bar of the possession view (possession view A): the iron bar at the bottom centre with
    //! one slot per skill key and the plate that names Esc as the way out
    void createPossessionBar();

    //! \brief Places the skill bar for the window size and shows the slots, their keys and their recovery
    void refreshPossessionBar();

    //! \brief Removes the skill bar of the possession view
    void destroyPossessionBar();

    //! \brief The skill bar of the possession view while it is shown (a child of the root window), else nullptr
    CEGUI::Window* mPossessionBar = nullptr;

    //! \brief The slots of the skill bar as the server sent them last, in the order of the skill keys
    std::vector<PossessionBarRules::Slot> mPossessionBarSlots;

    //! \brief Whether the left mouse button is held while possessing, and when its request is sent again
    bool mPossessAttackHeld = false;
    std::chrono::steady_clock::time_point mPossessAttackNextSend;

    //! \brief The movement keys held down while possessing
    bool mPossessKeyForward = false;
    bool mPossessKeyBackward = false;
    bool mPossessKeyLeft = false;
    bool mPossessKeyRight = false;

    //! \brief The last walk direction sent to the server while possessing and the time since it was sent
    Ogre::Vector2 mPossessLastDirection = Ogre::Vector2::ZERO;
    float mPossessTimeSinceSent = 0.0f;

    //! \brief Called when there is a mouse input change
    void checkInputCommand();
    //! \brief Takes the item card of a hovered loot bag away.
    void clearItemContextImage();
    //! \brief Shows the standard item tooltip of one loot bag at the pointer.
    void showItemContext(const ItemBagEntity& bag);
    //! \brief Handles the hover when no action is selected: unexplored tiles get a dig hint, otherwise
    //! the closest pickable entity, visible item bag, wall or ground under the pointer is described.
    void handlePlayerActionNone();
    //! \brief Handles the dig-mark selection drag: previews the diggable tiles and, once validated,
    //! asks the server to mark or unmark them for digging.
    void handlePlayerActionSelectTile();
    //! \brief Selects the given action, or deselects it when it is already the current one.
    void toggleSelectedAction(SelectedAction action);
    //! \brief Button handler: switches the query mode (SelectedAction::queryEntity) on or off.
    //! While it is on, the next click shows information about the pointed entity instead of
    //! selecting tiles. Does nothing when not connected or while the game is paused.
    bool toggleQuery(const CEGUI::EventArgs& e);
    //! \brief Returns the creature on the given tile that the Dungeonbook can show (getDungeonbookCreature) and
    //! that is nearest to the keeper hand position, or nullptr if there is none (or the tile is null).
    //! Used by the query mode.
    Creature* getQueryTarget(Tile* tile) const;
    //! \brief Handles the query mode in checkInputCommand(): shows the name of the creature under the
    //! pointer and, once the click is validated, opens the Dungeonbook on it.
    void handlePlayerActionQuery();
    bool toggleSell(const CEGUI::EventArgs& e);
    //! \brief Shows what selling the room or trap on the hovered tile gives, and sells it on validation.
    void handlePlayerActionSell();
    //! \brief Draws eligible selection borders without including invalid room tiles.
    void updateSelectedTiles();
    //! \brief Scale of the hand feedback (action icon, pointer text, held portraits) relative to its design size.
    float getHandFeedbackScale() const;
    //! \brief Hides the prohibition picture and the number of the hand cooldown.
    void hideHandCooldownIcon();
    //! \brief Shows the crossed-out hand with the whole seconds left of the hand cooldown (HL2, K5) over the
    //! creature under the pointer that the keeper could otherwise pick up; nothing while no cooldown runs or the pointer
    //! is not over such a creature.
    //! \param scale Scale of the hand feedback (getHandFeedbackScale).
    void refreshHandCooldownIcon(float scale);
    //! \brief Highlights the given creature and restores the previously highlighted one.
    void setHighlightedCreature(Creature* creature);

    //! \brief Asks the server to drop the pending hand entity on the pending tile or, if
    //! dropAllCreatures is set and every held creature can be dropped there, all held
    //! creatures at once. Falls back to the plain action when no request can be sent.
    void sendPendingHandDropRequest(bool dropAllCreatures);
    //! True while the right mouse button is held after a drop was started. The drop is
    //! sent on release, or for all creatures once the button is held long enough.
    bool mPendingHandDrop = false;
    //! Seconds the right mouse button has been held for the pending drop.
    float mPendingHandDropTime = 0.0f;
    //! Tile coordinates of the pending drop.
    int mPendingHandDropX = -1;
    int mPendingHandDropY = -1;
    //! Type (as GameEntityType) and name of the first held entity when the drop started.
    int32_t mPendingHandDropEntityType = 0;
    std::string mPendingHandDropEntityName;

    //! \brief Tracks the Alt keys and toggles the creature indicators on each new Alt press.
    //! Key repeats and overlapping left/right Alt presses count as one held interval.
    void updateCreatureIndicatorAlt(OIS::KeyCode key, bool pressed);
    //! \brief Whether the health and need indicators above the creatures are shown
    bool mCreatureIndicatorsVisible = true;
    //! \brief Whether the left Alt key is currently held, as far as the indicator toggle knows
    bool mIndicatorLeftAltDown = false;
    //! \brief Whether the right Alt key is currently held, as far as the indicator toggle knows
    bool mIndicatorRightAltDown = false;

    //! \brief Brings the defeat sequence to the wall-clock time now (does nothing before it starts)
    void updateDefeatSequence(std::chrono::steady_clock::time_point now);
    //! \brief Puts the camera on a low oblique view of the given floor position without a flight
    void cutCameraToHeart(const Ogre::Vector3& heartPosition);
    void createDefeatWindows();
    void destroyDefeatWindows();
    //! \brief Loads the defeat or campaign victory result (summary lines and confirm button) and shows the pointer.
    void showDefeatDebriefing();
    //! Fills the hidden statistics area of the debriefing with the rows and shows it (nothing for no rows)
    void fillDefeatStatistics(const std::vector<DebriefingTableRow>& rows);
    //! The confirm button of the debriefing: leaves to the campaign menu while a campaign level is played, otherwise to the
    //! main menu with the skirmish sub-menu open
    bool onClickDefeatDebriefingConfirm(const CEGUI::EventArgs& arg);
    //! \brief Hides every window of the game interface except the ones of the defeat sequence
    void hideInterfaceForDefeat();
    void startDefeatSwirl();
    //! The copy of the heart bursts: it is removed, the burst effects start (unless time is already past the
    //! explosion phase), the explosion of the heart is heard and the rubble is created
    void startDefeatBurst(float time);
    //! Removes every scene object of the sequence (effects, copy of the heart, rubble); safe to call again
    void stopDefeatEffects();

    DefeatSequence mDefeatSequence;
    //! Position of the destroyed heart in the scene
    Ogre::Vector3 mDefeatHeartPosition = Ogre::Vector3::ZERO;
    //! Direction (horizontal, unit length) in which the swirl travels
    Ogre::Vector3 mDefeatSwirlDirection = Ogre::Vector3::ZERO;
    bool mDefeatExplosionEffectActive = false;
    bool mDefeatSwirlEffectActive = false;
    bool mDefeatSwirlDone = false;
    //! The client-only copy of the heart exists (from the start until the burst)
    bool mDefeatHeartShown = false;
    bool mDefeatBurstDone = false;
    //! The rubble exists (from the burst until the end of the sequence)
    bool mDefeatRubbleShown = false;
    std::vector<DefeatRubblePiece> mDefeatRubble;
    CEGUI::Window* mDefeatTint = nullptr;
    CEGUI::Window* mDefeatFade = nullptr;
    CEGUI::Window* mDefeatSubtitle = nullptr;
    CEGUI::Window* mDefeatCameraMarker = nullptr;
    CEGUI::Window* mDefeatDebriefing = nullptr;

};

#endif // GAMEMODE_H
