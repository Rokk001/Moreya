/*!
 * \file   Gui.cpp
 * \date   05 April 2011
 * \author StefanP.MUC
 * \brief  Header for class Gui containing all the stuff for the GUI,
 *         including translation.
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

#ifndef GUI_H_
#define GUI_H_

#include <CEGUI/Event.h>
#include <CEGUI/InputEvent.h>
#include <CEGUI/Window.h>

#include <OISMouse.h>

#include <string>
#include <map>
#include <initializer_list>

class Creature;
class GameMap;
class ItemInstance;
class SoundEffectsManager;
class Weapon;

namespace CEGUI
{
    class Window;
    class EventArgs;
}

namespace Ogre
{
    class RenderTarget;
}

//! \brief This class handles the CEGUI system
class Gui
{
public:
    enum guiSheet
    {
        hideGui,
        mainMenu,
        skirmishMenu,
        campaignMenu,
        multiplayerClientMenu,
        multiplayerServerMenu,
        multiMasterServerJoinMenu,
        editorNewMenu,
        editorLoadMenu,
        editorModeGui,
        optionsMenu,
        inGameMenu,
        replayMenu,
        loadSavedGameMenu,
        configureSeats,
        console
    };

    /*! \brief Constructor that initializes the whole CEGUI system
     *  including renderer, system, resource provider, setting defaults,
     *  loading all sheets, assigning all event handler
     */
    Gui(SoundEffectsManager* soundEffectsManager, const std::string& ceguiLogFileName, Ogre::RenderTarget& renderTarget);
    Gui(const Gui&) = delete;

    ~Gui();

    //! \brief loads the specified gui sheet
    void loadGuiSheet(guiSheet newSheet);

    //! \brief A required function to pass input to the OIS system.
    static CEGUI::MouseButton convertButton (OIS::MouseButtonID buttonID);

    //! \brief Brings the default tooltip in front of the dialogs again when one of them rose above it since the last
    //! frame. Called once per frame before the time pulse of CEGUI, outside of every CEGUI event and window update.
    static void keepTooltipInFront();

    //! \brief Gives the window the tooltip of an item in the look of the merchant mockup (owner decision 1026, finding 5):
    //! dark box with a thick frame in the colour of the item's quality (plan INGAME-QS-11 K6), the name large and the
    //! quality in colour, the price after a gold coin and the values as a short left-aligned list. The default tooltip
    //! takes that look while it shows this window and goes right of and below the hand, never over the window (K11).
    //! The weapon advantages of the item are listed active or greyed out for the wearer (nullptr: no wearer, all greyed).
    static void setItemTooltip(CEGUI::Window* window, const ItemInstance& item, const GameMap* map, const Weapon* heldWeapon,
        const Creature* wearer = nullptr);

    //! \brief Shows the item card of setItemTooltip for an item in the 3D world, which has no window to hover: the same
    //! content, look and place (right of and below the hand cursor) as the tooltip of an item in the Dungeonbook, at once.
    //! Call it again while the pointer stays or moves on the item; hideItemTooltipAtCursor takes the card away.
    void showItemTooltipAtCursor(const ItemInstance& item, const GameMap* map);

    //! \brief Hides the card of showItemTooltipAtCursor; does nothing when it is not shown.
    void hideItemTooltipAtCursor();

    //! \brief The text of the item card of setItemTooltip, with the gold coin as high as a line of its values.
    //! The weapon advantages are listed active or greyed out for the wearer (nullptr: no wearer, all greyed).
    static std::string describeItemTooltip(const ItemInstance& item, const GameMap* map, const Weapon* heldWeapon,
        const Creature* wearer = nullptr);
    //! \brief The ItemImages entry of an item: its own picture (ItemInstance::getImageName) when the atlas has it, else
    //! the fallback picture (ItemInstance::getFallbackImageName), both with the "ItemImages/" prefix.
    static std::string itemImage(const ItemInstance& item, const Weapon* heldWeapon);

    //! \brief Marks the window as showing an item card: the look OD/ItemTooltip with its frame in the quality colour
    //! (ARGB hex, ItemInstance::getQualityColour). itemArea is the box of the item on the screen as "left top right
    //! bottom" in pixels (a cell of a list); empty means the whole window is the item. The tooltip never covers it.
    //! The card has no hover delay and stays while the pointer stays on the window (plan INGAME-QS-12 K6).
    static void markItemTooltip(CEGUI::Window* window, const std::string& qualityColour, const std::string& itemArea);

    //! \brief Gives the window a plain text tooltip in the normal look, or none when the text is empty.
    static void setPlainTooltip(CEGUI::Window* window, const std::string& text);

    //! \brief Gives the window the tooltip text and the look of another window.
    static void copyTooltip(const CEGUI::Window* from, CEGUI::Window* to);

    CEGUI::Window* getGuiSheet(guiSheet sheet);

    //! \brief Move CEGUI rendering to another Ogre render target.
    void setRenderTarget(Ogre::RenderTarget& renderTarget);

    //! \brief Limits, default and step (in percent) of the user-selectable UI scale.
    enum
    {
        MIN_UI_SCALE_PERCENT = 80,
        MAX_UI_SCALE_PERCENT = 120,
        DEFAULT_UI_SCALE_PERCENT = 100,
        UI_SCALE_STEP_PERCENT = 10
    };

    //! \brief Returns the UI scale in percent from the user config, limited to the allowed range.
    static float getConfiguredUiScalePercent();

    //! \brief Registers a window tree for resolution-independent scaling and shows its texts in the chosen language.
    void registerWindowHierarchy(CEGUI::Window* window);

    //! \brief Prefix of a layout text or tooltip that names the key of a text of the language files instead of the
    //! text itself, for example "@settings.language".
    static const std::string TEXT_KEY_PREFIX;

    //! \brief The CEGUI text of a UTF-8 text (CEGUI reads a plain std::string byte by byte, which breaks umlauts).
    static CEGUI::String toCeguiText(const std::string& text);

    //! \brief The text of the key in the chosen language as a CEGUI text (Translation::tr and toCeguiText).
    static CEGUI::String trCegui(const std::string& key);

    //! \brief Shows the texts of every gui sheet and of the windows on them in the chosen language again, with the
    //! fonts of that language (applyLanguageFonts); called when the language changes.
    void translateAll();

    //! \brief Creates a fixed size information window with a text area named "TextDisplay" from
    //! WindowStats.layout, registered for scaling. The caller adds it to the root window.
    CEGUI::Window* createInfoWindow(const std::string& name);

    //! \brief Sets the area of a registered window given in design pixels (the scale is applied here).
    void setScaledArea(CEGUI::Window* window, const CEGUI::URect& designArea);
    //! \brief Factor from design pixels to screen pixels (display size and user scale).
    float getLayoutScale() const;

    //! \brief Sets the user-selected UI scale and applies it immediately.
    void setUserScalePercent(float scalePercent);

    //! \brief Redraws the heart badge of the top-left corner: its ring shows the given health
    //! fraction (0 to 1) of the dungeon heart and its painted background glows while under attack.
    void updateHeartBadge(float healthFraction, bool underAttack);

    //! \brief Fits editor construction buttons into their available tab pages.
    void arrangeEditorActionButtons(CEGUI::Window* editorSheet);

    //! \brief Arranges the room, trap and spell buttons of the in game sheet.
    void arrangeActionButtonPanels(CEGUI::Window* gameSheet);
    //! \brief Arranges visible gameplay actions and retains their scaled layout.
    void arrangeRoomButtons(CEGUI::Window* rooms);
    void arrangeTrapButtons(CEGUI::Window* traps);
    void arrangeSpellButtons(CEGUI::Window* spells);

    // Access names of the GUI elements
    //! Name of the text area inside the window created by createInfoWindow().
    static const std::string INFO_WINDOW_TEXT;
    //! User string that, set to "true" on a frame window of the root, lets the camera keys, the mouse wheel and the
    //! screen edge move the view while the window is open (GameEditorModeBase::cameraInputBlocked).
    static const std::string ALLOW_CAMERA_INPUT;
    static const std::string ROOT;
    static const std::string DISPLAY_GOLD;
    static const std::string DISPLAY_MANA;
    static const std::string MINIMAP;
    static const std::string OBJECTIVE_TEXT;
    static const std::string MAIN_TABCONTROL;
    static const std::string TAB_ROOMS;
    static const std::string BUTTON_TEMPLE;
    static const std::string BUTTON_PORTAL;
    static const std::string BUTTON_PORTAL_WAVE;
    static const std::string BUTTON_DESTROY_ROOM;
    static const std::string TAB_TRAPS;
    static const std::string BUTTON_DESTROY_TRAP;
    static const std::string TAB_SPELLS;
    static const std::string TAB_CREATURES;
    static const std::string BUTTON_CREATURE_WORKER;
    static const std::string BUTTON_CREATURE_FIGHTER;
    //! User string holding the long help text of a window. The tooltip itself only shows a short label.
    static const std::string USER_STRING_CONTEXT_HELP;
    static const std::string TAB_COMBAT;
    static const std::string MM_BACKGROUND;
    static const std::string MM_WELCOME_MESSAGE;
    static const std::string EDITOR;
    static const std::string EDITOR_LAVA_BUTTON;
    static const std::string EDITOR_GOLD_BUTTON;
    static const std::string EDITOR_ROCK_BUTTON;
    static const std::string EDITOR_WATER_BUTTON;
    static const std::string EDITOR_DIRT_BUTTON;
    static const std::string EDITOR_CLAIMED_BUTTON;
    static const std::string EDITOR_GEM_BUTTON;
    static const std::string EDITOR_MANAWELL_BUTTON;
    static const std::string EDITOR_FULLNESS;
    static const std::string EDITOR_GOLD_DENSITY;
    static const std::string EDITOR_CURSOR_POS;
    static const std::string EDITOR_SEAT_ID;
    static const std::string EDITOR_CREATURE_SPAWN;
    static const std::string EDITOR_LEVEL_NAME;
    static const std::string EDITOR_MAPLIGHT_BUTTON;
    static const std::string EDITOR_BOX_MANA_BUTTON;
    static const std::string EDITOR_BOX_GOLD_BUTTON;
    static const std::string EDITOR_BOX_REVEAL_MAP_BUTTON;
    static const std::string EDITOR_BOX_LEVEL_UP_BUTTON;
    static const std::string EDITOR_BOX_HEAL_ALL_BUTTON;
    static const std::string EDITOR_BOX_MAKE_SAFE_BUTTON;
    static const std::string EDITOR_BOX_WEAKEN_WALLS_BUTTON;
    static const std::string EDITOR_BOX_STUN_WORKERS_BUTTON;
    static const std::string EDITOR_BOX_RECEIVE_WORKERS_BUTTON;
    static const std::string EDITOR_BOX_MAKE_HAPPY_BUTTON;
    static const std::string EDITOR_BOX_MAKE_UNHAPPY_BUTTON;
    static const std::string EDITOR_BOX_KILL_CREATURES_BUTTON;
    static const std::string EXIT_CONFIRMATION_POPUP;
    static const std::string EXIT_CONFIRMATION_POPUP_YES_BUTTON;
    static const std::string EXIT_CONFIRMATION_POPUP_NO_BUTTON;
    static const std::string SKM_TEXT_LOADING;
    static const std::string SKM_BUTTON_LAUNCH;
    static const std::string SKM_BUTTON_BACK;
    static const std::string SKM_LIST_LEVEL_TYPES;
    static const std::string SKM_LIST_LEVELS;
    static const std::string SKM_CHECK_RELATIONSHIPS;
    //! \brief The picture of the map of the selected level in the skirmish level selection
    static const std::string SKM_MAP_PREVIEW;
    static const std::string MPM_TEXT_LOADING;
    static const std::string MPM_BUTTON_SERVER;
    static const std::string MPM_BUTTON_CLIENT;
    static const std::string MPM_BUTTON_BACK;
    static const std::string MPM_LIST_LEVELS;
    static const std::string MPM_CHECK_RELATIONSHIPS;
    static const std::string MPM_EDIT_IP;
    static const std::string MPM_EDIT_NICK;
    //! \brief The optional server port of the join menu
    static const std::string MPM_EDIT_PORT;
    static const std::string EDM_TEXT_LOADING;
    static const std::string EDM_BUTTON_LAUNCH;
    static const std::string EDM_BUTTON_BACK;
    static const std::string EDM_LIST_LEVELS;
    static const std::string EDM_LIST_LEVEL_TYPES;
    static const std::string REM_TEXT_LOADING;
    static const std::string REM_BUTTON_LAUNCH;
    static const std::string REM_BUTTON_DELETE;
    static const std::string REM_BUTTON_BACK;
    static const std::string REM_LIST_REPLAYS;

    //! \brief Callback function that plays a button click sound (the selection buttons of the build tabs play the sound
    //! of their kind).
    bool playButtonClickSound(const CEGUI::EventArgs& e = {});

private:
    //! \brief Shows the text and the tooltip of one window in the chosen language when the layout gave them as keys
    //! (TEXT_KEY_PREFIX). The keys are kept as user strings of the window, so a later language change finds them.
    void translateWindow(CEGUI::Window* window);
    //! \brief translateWindow for the window and every window below it.
    void translateWindowTree(CEGUI::Window* window);
    //! \brief Places the visible buttons with the given names in the panel, in one row of large buttons if
    //! they fit and otherwise in two rows of small ones, and applies the UI scale to them.
    void arrangeActionButtons(CEGUI::Window* panel, std::initializer_list<const char*> names);
    //! \brief Layout values of a window as loaded, used to re-apply the UI scale from the original values.
    struct WindowScaleData
    {
        CEGUI::URect area;
        CEGUI::USize minSize;
        CEGUI::USize maxSize;
        CEGUI::String text;
        CEGUI::UDim tabHeight;
        //! \brief Tab text padding of a tab control, scaled like tabHeight (valid if hasTabHeight is true).
        CEGUI::UDim tabTextPadding;
        //! \brief True if the text contains [image-size='...'] tags that have to be scaled as well.
        bool hasFormattedImageSize;
        //! \brief True if the window is a tab control, so tabHeight and tabTextPadding are valid.
        bool hasTabHeight;
    };

    //! \brief The loaded gui sheets, by sheet type.
    std::map<guiSheet, CEGUI::Window*> mSheets;
    //! \brief The windows that take part in UI scaling, with their original layout values.
    std::map<CEGUI::Window*, WindowScaleData> mScaledWindows;

    //! \brief UI scale chosen by the user (1.0 = 100%), on top of the scale derived from the display size.
    float mUserScale;

    //! \brief Display size the fonts were last rescaled for; a font rescale rebuilds every glyph and reformats
    //! every text, so it only runs when this size or a font's own scaling changes (see updateResourceScaling).
    CEGUI::Sizef mFontScaledDisplaySize;
    //! \brief True once the fonts have been rescaled for mFontScaledDisplaySize.
    bool mFontsScaled;

    //! \brief Keeps the display size change subscription alive; disconnected in the destructor.
    CEGUI::Event::ScopedConnection mDisplaySizeChangedConnection;
    //! \brief Keeps the window destroyed subscription alive; disconnected in the destructor.
    CEGUI::Event::ScopedConnection mWindowDestroyedConnection;

    //! \brief Id of the listener that calls translateAll when the language changes (Translation::addListener).
    unsigned int mLanguageListener;

    //! \brief Used to play the button click sound.
    SoundEffectsManager* mSoundEffectsManager;

    //! \brief Rescales all registered windows when the display size changes.
    bool onDisplaySizeChanged(const CEGUI::EventArgs& e);

    //! \brief Forgets a window that was destroyed.
    bool onWindowDestroyed(const CEGUI::EventArgs& e);

    //! \brief Stores the unscaled layout of the window and its children.
    void registerWindow(CEGUI::Window* window);

    //! \brief Scales all registered windows and the fonts and images for the given display size.
    void applyScale(const CEGUI::Sizef& displaySize);

    //! \brief True if the window and all windows above it fill their parent completely, so it is as large as the
    //! screen (a missing window counts as the screen itself).
    bool isScreenSizedContainer(const CEGUI::Window* window) const;

    //! \brief Factor (at most 1) that keeps the window, or the window it belongs to that sits in a screen-sized
    //! container, inside the screen at the current UI scale; 1 if it fits already.
    float getWindowFitFactor(const CEGUI::Window* window) const;

    //! \brief Scales one window from its stored unscaled layout and keeps it inside the screen. The maximum size of a
    //! window with the user string ScreenPixelMaxSize stays in screen pixels and is not scaled.
    //! \param layoutScale Scale from display size and user scale, before the fit to the screen.
    void applyScaleToWindow(CEGUI::Window* window, const WindowScaleData& data, float layoutScale);

    //! \brief Sets resource native resolutions from user scale while preserving atlas design sizes. Fonts are
    //! only rescaled when the display size or a font's scaling settings changed since the last call.
    void updateResourceScaling(const CEGUI::Sizef& displaySize);

    //! \brief The own font file of every interface font (by font name), as its font definition names it; recorded the
    //! first time applyLanguageFonts sees the font.
    std::map<CEGUI::String, CEGUI::String> mOwnFontFiles;
    //! \brief The own point size of every interface font (by font name), recorded with its own font file.
    std::map<CEGUI::String, float> mOwnFontSizes;
    //! \brief True while the interface fonts use Translation::WIDE_FONT_FILE.
    bool mWideFontsActive;
    //! \brief The windows whose layout text is a symbol and no language text (no letters, for example the dot of the
    //! room manager button), with the font they set themselves (nullptr: inherited). They keep the own font file while
    //! the wide font file is used (applySymbolFont).
    std::map<CEGUI::Window*, const CEGUI::Font*> mSymbolWindows;

    //! \brief Gives every interface font the font file that shows every character of the chosen language: its own
    //! font file at its own size, or Translation::WIDE_FONT_FILE at the size of Translation::WIDE_FONT_SIZE_FACTOR (the
    //! same line height) while a language with characters that the own file lacks is chosen
    //! (Translation::needsWideFont). A changed font is rebuilt and every window that uses it formats its text again.
    //! The symbol windows (mSymbolWindows) keep the own font file. Without the wide font file the own files stay and
    //! an error is logged.
    void applyLanguageFonts();

    //! \brief Gives a symbol window of mSymbolWindows the copy of its font with the own font file while the wide font
    //! file is used (getOwnFontCopy), else its own font again.
    void applySymbolFont(CEGUI::Window* window);

    //! \brief The copy of an interface font that always uses its own font file and own size ("<name>-own"); it is
    //! created the first time it is asked for.
    CEGUI::Font* getOwnFontCopy(const CEGUI::Font& font);
};

#endif // GUI_H_
