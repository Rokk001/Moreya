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

#ifndef TUTORIALWINDOW_H
#define TUTORIALWINDOW_H

#include "gamemap/LevelScript.h"

#include <CEGUI/Event.h>
#include <CEGUI/EventArgs.h>

#include <functional>
#include <string>
#include <vector>

class GameMap;
class Gui;

namespace CEGUI
{
class Window;
}

namespace Ogre
{
class Camera;
}

//! \brief The tutorial window of a campaign level (level script actions tutorialstep, tutorialtick, tutorialhint,
//! tutorialhintclose): a window at the top centre of the HUD in the look of the in-game windows (OD/SheetWindow, the
//! window of the in-game UI sheet) with the text (a step has no title and shows no step number or step count, the
//! player just plays; a hint has the hint title), a "Continue" button when the step or hint waits for it, a button to
//! skip the tutorial (steps only), a green tick when the step or hint is done, a glowing frame around a HUD button, an
//! arrow over a map tile and the tile area the player has to mark, drawn in the world over its tiles as an outlined
//! and hatched rectangle (it lets every click through to the tiles). The window grows in height so that its word wrapped text fits above the buttons in every
//! language, and it does not stop the camera: the keys, the mouse wheel and the screen edge move the view while it is
//! open (Gui::ALLOW_CAMERA_INPUT). The keeper voice reads the text when a recording of its text key exists
//! (CampaignVoice.h). The window is created by the game mode in its HUD sheet; the server sends what it shows
//! (ServerNotificationType::tutorialWindow).
class TutorialWindow
{
public:
    //! \brief Seconds a done step or hint keeps its green tick before the next one (or nothing) is shown.
    static const float TICK_SECONDS;
    //! \brief Name of the tutorial window in the HUD sheet.
    static const std::string WINDOW_NAME;

    //! \brief Creates the window (hidden) in the root window of the HUD; gui sets its areas in design pixels for the
    //! UI scale. onContinue gets the step number or hint id whose "Continue" button was pressed, onSkip is called by the
    //! skip button.
    TutorialWindow(CEGUI::Window* rootWindow, Gui& gui, const std::function<void(const std::string&)>& onContinue,
        const std::function<void()>& onSkip);
    //! \brief Disconnects the buttons and destroys the windows.
    ~TutorialWindow();

    //! \brief Takes what the server sends. A shown step or hint that is replaced or closed first shows its green tick
    //! for TICK_SECONDS.
    void setState(const LevelScriptTutorialState& state);

    //! \brief Called every frame: lets the tick time pass, pulses the glowing frame around its HUD button, moves the
    //! arrow over its tile (projected with the camera onto the screen of that size) and draws the area to mark over the
    //! tops of the tiles of gameMap (hidden without a game map).
    void update(float elapsed, const Ogre::Camera* camera, float screenWidth, float screenHeight, GameMap* gameMap);

    //! \brief Closes the window, its glow, its arrow and its area (leaving the game).
    void close();

    //! \brief The HUD window a glow name of the level script means: buildmenu the button that opens the build panel,
    //! research the research tree button, spells the spell page of the build panel; any other name is the name of a
    //! window of the HUD sheet.
    static std::string getGlowWindowName(const std::string& glow);

    //! \brief The keeper line family a voice code of a hint means: K08 the fleeing raid leader, K41 a new spell; a
    //! family "Keeper/..." stays as it is; anything else has none.
    static std::string getVoiceFamily(const std::string& voice);

    //! \brief True if the window is shown.
    bool isVisible() const;

private:
    //! \brief Shows the state: texts, buttons, glow and arrow, and starts the keeper voice for a new text.
    void applyState(const LevelScriptTutorialState& state);
    //! \brief Sets the height of the window and the places of the text and the buttons so that the word wrapped text
    //! (plain UTF-8, as shown) fits above the buttons; withButtons is false when no button is shown.
    void fitToText(const std::string& text, bool withButtons);
    //! \brief The "Continue" button.
    bool onContinueClicked(const CEGUI::EventArgs& e);
    //! \brief The skip button.
    bool onSkipClicked(const CEGUI::EventArgs& e);
    //! \brief Loads the arrow picture once; false if it cannot be read.
    bool loadArrowImage();
    //! \brief Makes the plain white picture of the glowing frame once and sets it on its bars; true when it is there.
    bool loadGlowImage();
    //! \brief Shows the area to mark of the shown step or hint over the tops of its tiles, or hides it when there is
    //! none, the step or hint is done or the window is closed; the shapes are built again only when the area or the
    //! height of its tiles changes.
    void updateArea(GameMap* gameMap);
    //! \brief Hides the drawn area (it stays in the scene for the next step).
    void hideArea();
    //! \brief Removes the drawn area from the scene, if the scene still holds it.
    void destroyArea();

    CEGUI::Window* mRootWindow;
    //! The gui that scales the design areas of the window
    Gui& mGui;
    CEGUI::Window* mWindow;
    CEGUI::Window* mText;
    CEGUI::Window* mTick;
    CEGUI::Window* mContinueButton;
    CEGUI::Window* mSkipButton;
    //! The glowing frame: a frameless window whose four bars (mGlowBars) lie along its edges
    CEGUI::Window* mGlow;
    std::vector<CEGUI::Window*> mGlowBars;
    CEGUI::Window* mArrow;
    std::function<void(const std::string&)> mOnContinue;
    std::function<void()> mOnSkip;
    std::vector<CEGUI::Event::Connection> mConnections;
    //! What the window shows now
    LevelScriptTutorialState mShown;
    //! What follows once the tick time has passed
    LevelScriptTutorialState mPending;
    //! True while mPending waits for the tick time
    bool mHasPending;
    //! Seconds left of the green tick of a replaced step or hint
    float mTickTime;
    //! Time for the pulse of the glow and the bob of the arrow, in seconds
    float mAnimationTime;
    //! True once the arrow picture was read (or could not be read)
    bool mArrowImageTried;
    bool mArrowImageLoaded;
    //! True once the white picture of the glowing frame was made
    bool mGlowImageLoaded;
    //! True while the shapes of the area in the scene are those of mAreaBuiltX1 to mAreaBuiltY2 at mAreaBuiltHeight
    bool mAreaBuilt;
    int32_t mAreaBuiltX1;
    int32_t mAreaBuiltY1;
    int32_t mAreaBuiltX2;
    int32_t mAreaBuiltY2;
    float mAreaBuiltHeight;
};

#endif // TUTORIALWINDOW_H
