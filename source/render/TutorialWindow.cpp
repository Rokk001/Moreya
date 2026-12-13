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

#include "render/TutorialWindow.h"

#include "entities/Tile.h"
#include "gamemap/GameMap.h"
#include "render/Gui.h"
#include "render/RenderManager.h"
#include "sound/CampaignVoice.h"
#include "sound/KeeperLines.h"
#include "sound/SoundEffectsManager.h"
#include "utils/ContentPackages.h"
#include "utils/Helper.h"
#include "utils/LevelText.h"
#include "utils/LogManager.h"
#include "utils/ResourceManager.h"
#include "utils/Translation.h"

#include <CEGUI/CEGUI.h>
#include <CEGUI/BasicImage.h>
#include <CEGUI/ImageManager.h>

#include <Ogre.h>
#include <OgreManualObject.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iterator>
#include <sstream>

const float TutorialWindow::TICK_SECONDS = 1.2f;
const std::string TutorialWindow::WINDOW_NAME = "TutorialWindow";

namespace
{
//! Size of the window in pixels of the 1024 x 768 layout and its distance from the top of the screen; the height is
//! the first height only, fitToText sets the height the text needs
const float WINDOW_WIDTH = 620.0f;
const float WINDOW_HEIGHT = 190.0f;
const float WINDOW_TOP = 8.0f;
//! Free space in pixels of the 1024 x 768 layout below the last line of the text, so that the low strokes of the last
//! line are never cut
const float TEXT_BOTTOM_PADDING = 4.0f;
//! Height of the buttons at the bottom of the window and the free space around them
const float BUTTON_HEIGHT = 34.0f;
const float BUTTON_WIDTH = 200.0f;
const float MARGIN = 14.0f;
//! Size of the green tick at the top right of the window
const float TICK_SIZE = 32.0f;
//! The picture of the green tick (the reached goal mark of the goal list)
const std::string TICK_IMAGE = "GoalStatus/Reached";
//! Font of the text
const std::string TEXT_FONT = "MedievalSharp-10";
//! The glowing frame: the warm gold of the selected room button, its opacity swells and fades once per period, and
//! the frame stands this many pixels around the button. Its four bars are a plain white picture tinted with that gold
//! (the frame pictures of the skin are dark brown, so tinting them left the frame nearly black), each this many
//! pixels thick
const std::string GLOW_RGB = "FFD060";
const std::string GLOW_IMAGE = "TutorialGlowWhite";
const float GLOW_THICKNESS = 4.0f;
const uint32_t GLOW_IMAGE_SIZE = 4;
const float GLOW_PERIOD = 1.4f;
const float GLOW_MIN_ALPHA = 0.35f;
const float GLOW_MAX_ALPHA = 1.0f;
const float GLOW_PADDING = 6.0f;
//! The arrow over a map tile: the arrow of the current level of the campaign map, its size in pixels, the height of
//! its tip above the tile and how far it bobs, once per period
const std::string ARROW_FILE = "gui/campaign/moreya/current_pointer.png";
const std::string ARROW_IMAGE = "TutorialArrow";
const float ARROW_WIDTH = 48.0f;
const float ARROW_HEIGHT = 60.0f;
const float ARROW_TILE_HEIGHT = 1.2f;
const float ARROW_BOB = 10.0f;
const float ARROW_PERIOD = 1.2f;
const float TWO_PI = 6.2831853f;
//! The area to mark: two flat shapes over the tops of its tiles, a dark shadow drawn first and the bright marking on
//! it, so that it reads on dark ground as well as on the light gold of a vein. Names of the scene node and the shapes
const std::string AREA_NODE = "TutorialAreaNode";
const std::string AREA_SHADOW = "TutorialAreaShadow";
const std::string AREA_MARKING = "TutorialAreaMarking";
//! The vertex colour material of the tile selection frames (lighting off, alpha blended, depth tested)
const std::string AREA_MATERIAL = "debug_draw";
const std::string AREA_MATERIAL_GROUP = "Graphics";
//! The render queues after the main queue: the shadow first, then the marking over it
const Ogre::uint8 AREA_SHADOW_QUEUE = Ogre::RENDER_QUEUE_MAIN + 1;
const Ogre::uint8 AREA_MARKING_QUEUE = Ogre::RENDER_QUEUE_MAIN + 2;
//! The gold of the glowing frame for the marking and a dark brown for its shadow
const Ogre::ColourValue AREA_COLOUR(1.0f, 0.816f, 0.376f, 1.0f);
const Ogre::ColourValue AREA_HATCH_COLOUR(1.0f, 0.816f, 0.376f, 0.85f);
const Ogre::ColourValue AREA_SHADOW_COLOUR(0.06f, 0.04f, 0.02f, 0.7f);
//! Widths in tiles of the outline and of a hatch line, how much wider their shadow is, and the distance of two hatch
//! lines along a tile edge
const float AREA_OUTLINE_WIDTH = 0.10f;
const float AREA_HATCH_WIDTH = 0.05f;
const float AREA_SHADOW_EXTRA = 0.05f;
const float AREA_HATCH_SPACING = 0.40f;
//! Half the side of a tile, the height of a tile without a wall and how far the shapes float above the tops of the
//! tiles (the marking a little higher than its shadow)
const float AREA_TILE_HALF = 0.5f;
const float AREA_FLOOR_HEIGHT = 0.04f;
const float AREA_LIFT = 0.03f;
const float AREA_MARKING_LIFT = 0.005f;

//! \brief The glow colour (CEGUI ARGB hex) at a time of the pulse.
std::string glowColour(float time)
{
    const float wave = 0.5f - 0.5f * std::cos(time / GLOW_PERIOD * TWO_PI);
    const float alpha = GLOW_MIN_ALPHA + (GLOW_MAX_ALPHA - GLOW_MIN_ALPHA) * wave;
    const int alphaByte = std::max(0, std::min(255, static_cast<int>(alpha * 255.0f + 0.5f)));
    std::stringstream colour;
    colour << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << alphaByte << GLOW_RGB;
    return colour.str();
}

//! \brief Projects a world position onto the screen; false when it lies behind the camera.
bool projectToScreen(const Ogre::Camera* camera, const Ogre::Vector3& position, float screenWidth, float screenHeight,
    float& x, float& y)
{
    if(camera == nullptr)
        return false;
    const Ogre::Vector3 viewPosition = camera->getViewMatrix() * position;
    const Ogre::Vector4 projected = camera->getProjectionMatrix() *
        Ogre::Vector4(viewPosition.x, viewPosition.y, viewPosition.z, 1.0f);
    if(projected.w <= 0.0f)
        return false;
    x = (0.5f + projected.x / projected.w * 0.5f) * screenWidth;
    y = (0.5f - projected.y / projected.w * 0.5f) * screenHeight;
    return true;
}

//! \brief Adds a flat band of the width from one point to another at the height z to the triangle list in progress,
//! seen from above and from below (both windings); each end reaches half the width past its point, so that the bands
//! of an outline close its corners.
void addAreaBand(Ogre::ManualObject& object, const Ogre::Vector2& from, const Ogre::Vector2& to, float width, float z,
    const Ogre::ColourValue& colour)
{
    Ogre::Vector2 along = to - from;
    if(along.squaredLength() < 1e-8f)
        return;
    along.normalise();
    const Ogre::Vector2 half = along * (width / 2.0f);
    const Ogre::Vector2 side(-half.y, half.x);
    const Ogre::Vector2 start = from - half;
    const Ogre::Vector2 end = to + half;
    const Ogre::Vector3 corners[] = {
        Ogre::Vector3(start.x + side.x, start.y + side.y, z),
        Ogre::Vector3(end.x + side.x, end.y + side.y, z),
        Ogre::Vector3(end.x - side.x, end.y - side.y, z),
        Ogre::Vector3(start.x - side.x, start.y - side.y, z)
    };
    const int order[] = {0, 2, 1, 0, 3, 2, 0, 1, 2, 0, 2, 3};
    for(int index : order)
    {
        object.position(corners[index]);
        object.colour(colour);
    }
}

//! \brief Adds the outline of the rectangle minX to maxX, minY to maxY (world units) and its diagonal hatching to the
//! triangle list in progress; the outline lies inside the rectangle along its edge, the hatch lines run at 45 degrees
//! between the inner edges of the outline. extra widens every band (for the shadow).
void addAreaShape(Ogre::ManualObject& object, float minX, float minY, float maxX, float maxY, float z, float extra,
    const Ogre::ColourValue& outlineColour, const Ogre::ColourValue& hatchColour)
{
    const float inset = AREA_OUTLINE_WIDTH / 2.0f;
    const Ogre::Vector2 corners[] = {
        Ogre::Vector2(minX + inset, minY + inset),
        Ogre::Vector2(maxX - inset, minY + inset),
        Ogre::Vector2(maxX - inset, maxY - inset),
        Ogre::Vector2(minX + inset, maxY - inset)
    };
    for(int i = 0; i < 4; ++i)
        addAreaBand(object, corners[i], corners[(i + 1) % 4], AREA_OUTLINE_WIDTH + extra, z, outlineColour);

    // The hatch lines x - y = c, c from the lower right to the upper left corner of the inner rectangle
    const float innerMinX = minX + AREA_OUTLINE_WIDTH;
    const float innerMinY = minY + AREA_OUTLINE_WIDTH;
    const float innerMaxX = maxX - AREA_OUTLINE_WIDTH;
    const float innerMaxY = maxY - AREA_OUTLINE_WIDTH;
    if((innerMaxX <= innerMinX) || (innerMaxY <= innerMinY))
        return;
    const float first = innerMinX - innerMaxY + AREA_HATCH_SPACING / 2.0f;
    const float last = innerMaxX - innerMinY;
    for(int k = 0; ; ++k)
    {
        const float c = first + static_cast<float>(k) * AREA_HATCH_SPACING;
        if(c >= last)
            break;
        const float startX = std::max(innerMinX, innerMinY + c);
        const float endX = std::min(innerMaxX, innerMaxY + c);
        if(endX - startX < AREA_HATCH_WIDTH)
            continue;
        addAreaBand(object, Ogre::Vector2(startX, startX - c), Ogre::Vector2(endX, endX - c), AREA_HATCH_WIDTH + extra,
            z, hatchColour);
    }
}

//! \brief The height of the top of the rendered tile: its wall (or the representation of a tile never seen) for a
//! full or never seen tile, the floor otherwise.
float tileTopHeight(Ogre::SceneManager& sceneManager, Tile& tile)
{
    if(tile.getEverVisible() && !tile.isFullTile())
        return AREA_FLOOR_HEIGHT;
    Ogre::MovableObject* wall = tile.getFogOfWarMesh();
    const std::string meshName = tile.getOgreNamePrefix() + tile.getName() + "_tileMesh";
    if(sceneManager.hasEntity(meshName))
        wall = sceneManager.getEntity(meshName);
    if(wall == nullptr)
        return AREA_FLOOR_HEIGHT;
    return std::max(AREA_FLOOR_HEIGHT, wall->getWorldBoundingBox(true).getMaximum().z);
}

//! \brief Creates a child window of the type with the area in pixels and the properties of a plain picture or text.
CEGUI::Window* createChild(CEGUI::Window* parent, const std::string& type, const std::string& name)
{
    CEGUI::Window* window = CEGUI::WindowManager::getSingleton().createWindow(type, name);
    parent->addChild(window);
    return window;
}

//! \brief The width in screen pixels of a UTF-8 text in the font.
float measureText(const CEGUI::Font* font, const std::string& text)
{
    return font->getTextExtent(Gui::toCeguiText(text));
}
}

//! \brief Builds the window from the widgets of the in-game windows and connects its buttons; nothing is shown yet. The
//! window lets the camera keys, the mouse wheel and the screen edge move the view while it is open.
TutorialWindow::TutorialWindow(CEGUI::Window* rootWindow, Gui& gui,
    const std::function<void(const std::string&)>& onContinue, const std::function<void()>& onSkip) :
    mRootWindow(rootWindow),
    mGui(gui),
    mWindow(nullptr),
    mText(nullptr),
    mTick(nullptr),
    mContinueButton(nullptr),
    mSkipButton(nullptr),
    mGlow(nullptr),
    mArrow(nullptr),
    mOnContinue(onContinue),
    mOnSkip(onSkip),
    mHasPending(false),
    mTickTime(0.0f),
    mAnimationTime(0.0f),
    mArrowImageTried(false),
    mArrowImageLoaded(false),
    mGlowImageLoaded(false),
    mAreaBuilt(false),
    mAreaBuiltX1(0),
    mAreaBuiltY1(0),
    mAreaBuiltX2(0),
    mAreaBuiltY2(0),
    mAreaBuiltHeight(0.0f)
{
    mWindow = createChild(mRootWindow, "OD/SheetWindow", WINDOW_NAME);
    mWindow->setArea(CEGUI::UDim(0.5f, -WINDOW_WIDTH / 2.0f), CEGUI::UDim(0.0f, WINDOW_TOP),
        CEGUI::UDim(0.0f, WINDOW_WIDTH), CEGUI::UDim(0.0f, WINDOW_HEIGHT));
    mWindow->setProperty("CloseButtonEnabled", "False");
    mWindow->setProperty("SizingEnabled", "False");
    mWindow->setProperty("DragMovingEnabled", "False");
    mWindow->setAlwaysOnTop(true);
    // The tutorial tells the player to move, zoom and turn the view while the window is open: it must not stop the
    // camera like the other in-game windows do (GameEditorModeBase::cameraInputBlocked), and the mouse at the top
    // edge of the screen scrolls over it as well
    mWindow->setUserString(Gui::ALLOW_CAMERA_INPUT, "true");
    mWindow->setUserString("AllowEdgeScrolling", "true");

    mText = createChild(mWindow, "OD/StaticText", "Text");
    mText->setArea(CEGUI::UDim(0.0f, MARGIN), CEGUI::UDim(0.0f, MARGIN),
        CEGUI::UDim(1.0f, -2.0f * MARGIN - TICK_SIZE), CEGUI::UDim(1.0f, -3.0f * MARGIN - BUTTON_HEIGHT));
    mText->setProperty("FrameEnabled", "False");
    mText->setProperty("BackgroundEnabled", "False");
    mText->setProperty("HorzFormatting", "WordWrapLeftAligned");
    mText->setProperty("VertFormatting", "TopAligned");
    mText->setProperty("Font", TEXT_FONT);

    mTick = createChild(mWindow, "OD/StaticImage", "Tick");
    mTick->setArea(CEGUI::UDim(1.0f, -MARGIN - TICK_SIZE), CEGUI::UDim(0.0f, MARGIN),
        CEGUI::UDim(0.0f, TICK_SIZE), CEGUI::UDim(0.0f, TICK_SIZE));
    mTick->setProperty("FrameEnabled", "False");
    mTick->setProperty("BackgroundEnabled", "False");
    mTick->setProperty("Image", TICK_IMAGE);
    mTick->setVisible(false);

    mContinueButton = createChild(mWindow, "OD/MenuTextButton", "Continue");
    mContinueButton->setArea(CEGUI::UDim(1.0f, -MARGIN - BUTTON_WIDTH), CEGUI::UDim(1.0f, -MARGIN - BUTTON_HEIGHT),
        CEGUI::UDim(0.0f, BUTTON_WIDTH), CEGUI::UDim(0.0f, BUTTON_HEIGHT));
    mContinueButton->setText(Gui::trCegui("mode.game.tutorial.continue"));
    mConnections.push_back(mContinueButton->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&TutorialWindow::onContinueClicked, this)));

    mSkipButton = createChild(mWindow, "OD/MenuTextButton", "Skip");
    mSkipButton->setArea(CEGUI::UDim(0.0f, MARGIN), CEGUI::UDim(1.0f, -MARGIN - BUTTON_HEIGHT),
        CEGUI::UDim(0.0f, BUTTON_WIDTH), CEGUI::UDim(0.0f, BUTTON_HEIGHT));
    mSkipButton->setText(Gui::trCegui("mode.game.tutorial.skip"));
    mConnections.push_back(mSkipButton->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&TutorialWindow::onSkipClicked, this)));

    mWindow->setVisible(false);

    // The glowing frame lies over the HUD and lets every click through to the button below it: four bars of the gold
    // tinted white picture along the edges of its area
    mGlow = createChild(mRootWindow, "DefaultWindow", WINDOW_NAME + "Glow");
    mGlow->setMousePassThroughEnabled(true);
    mGlow->setAlwaysOnTop(true);
    mGlow->setProperty("ClippedByParent", "False");
    const CEGUI::URect bars[] = {
        CEGUI::URect(CEGUI::UDim(0.0f, 0.0f), CEGUI::UDim(0.0f, 0.0f), CEGUI::UDim(1.0f, 0.0f),
            CEGUI::UDim(0.0f, GLOW_THICKNESS)),
        CEGUI::URect(CEGUI::UDim(0.0f, 0.0f), CEGUI::UDim(1.0f, -GLOW_THICKNESS), CEGUI::UDim(1.0f, 0.0f),
            CEGUI::UDim(1.0f, 0.0f)),
        CEGUI::URect(CEGUI::UDim(0.0f, 0.0f), CEGUI::UDim(0.0f, GLOW_THICKNESS), CEGUI::UDim(0.0f, GLOW_THICKNESS),
            CEGUI::UDim(1.0f, -GLOW_THICKNESS)),
        CEGUI::URect(CEGUI::UDim(1.0f, -GLOW_THICKNESS), CEGUI::UDim(0.0f, GLOW_THICKNESS), CEGUI::UDim(1.0f, 0.0f),
            CEGUI::UDim(1.0f, -GLOW_THICKNESS))
    };
    const char* const barNames[] = {"Top", "Bottom", "Left", "Right"};
    for(int i = 0; i < 4; ++i)
    {
        CEGUI::Window* bar = createChild(mGlow, "OD/StaticImage", barNames[i]);
        bar->setArea(bars[i]);
        bar->setProperty("FrameEnabled", "False");
        bar->setProperty("BackgroundEnabled", "False");
        bar->setMousePassThroughEnabled(true);
        mGlowBars.push_back(bar);
    }
    mGlow->setVisible(false);

    mArrow = createChild(mRootWindow, "OD/StaticImage", WINDOW_NAME + "Arrow");
    mArrow->setProperty("FrameEnabled", "False");
    mArrow->setProperty("BackgroundEnabled", "False");
    mArrow->setMousePassThroughEnabled(true);
    mArrow->setAlwaysOnTop(true);
    mArrow->setProperty("ClippedByParent", "False");
    mArrow->setVisible(false);
}

//! \brief Disconnects the buttons and destroys the windows and the drawn area of the tutorial.
TutorialWindow::~TutorialWindow()
{
    for(CEGUI::Event::Connection& connection : mConnections)
        connection->disconnect();
    mConnections.clear();
    destroyArea();
    CEGUI::WindowManager& windowManager = CEGUI::WindowManager::getSingleton();
    windowManager.destroyWindow(mArrow);
    windowManager.destroyWindow(mGlow);
    windowManager.destroyWindow(mWindow);
}

//! \brief The symbolic glow names of the level scripts and their HUD windows.
std::string TutorialWindow::getGlowWindowName(const std::string& glow)
{
    if(glow == "buildmenu")
        return "PanelToggleButton";
    if(glow == "research")
        return "ResearchButton";
    if(glow == "spells")
        return Gui::MAIN_TABCONTROL + "/__auto_TabPane__Buttons/__auto_btnSpells";
    return glow;
}

//! \brief Maps the codes of the existing keeper lines of the hints to their families.
std::string TutorialWindow::getVoiceFamily(const std::string& voice)
{
    if(voice == "K08")
        return SoundRelativeKeeperStatements::RaidLeaderFlees;
    if(voice == "K41")
        return SoundRelativeKeeperStatements::NewSpell;
    if(KeeperLines::isKeeperLine(voice))
        return voice;
    return std::string();
}

//! \brief A done or closed state of the shown step or hint keeps the old text with its tick for a moment.
void TutorialWindow::setState(const LevelScriptTutorialState& state)
{
    const bool replaced = mShown.mShown && !mShown.mDone &&
        ((state.mStep != mShown.mStep) || (state.mHintId != mShown.mHintId) || !state.mShown);
    if(replaced)
    {
        // The old step or hint gets its green tick first, then the new state follows
        LevelScriptTutorialState done = mShown;
        done.mDone = true;
        done.mContinue = false;
        applyState(done);
        mPending = state;
        mHasPending = true;
        mTickTime = TICK_SECONDS;
        return;
    }
    if(mShown.mShown && mShown.mDone && mTickTime > 0.0f)
    {
        mPending = state;
        mHasPending = true;
        return;
    }
    if(state.mDone && state.mShown && !mShown.mDone)
        mTickTime = TICK_SECONDS;
    if(state.mDone && !state.mShown && mShown.mShown)
    {
        // A closed hint keeps its tick for a moment before the window disappears
        LevelScriptTutorialState done = mShown;
        done.mDone = true;
        done.mContinue = false;
        applyState(done);
        mPending = state;
        mHasPending = true;
        mTickTime = TICK_SECONDS;
        return;
    }
    applyState(state);
}

//! \brief Fills the window; a new text starts its keeper voice recording (silent without one).
void TutorialWindow::applyState(const LevelScriptTutorialState& state)
{
    const bool newText = state.mShown && ((state.mText != mShown.mText) || !mShown.mShown ||
        (state.mStep != mShown.mStep) || (state.mHintId != mShown.mHintId));
    mShown = state;
    if(!state.mShown)
    {
        mWindow->setVisible(false);
        mGlow->setVisible(false);
        mArrow->setVisible(false);
        hideArea();
        return;
    }

    // A step shows no title: no step number and no step count, the tutorial is no slide show and the player just
    // plays; a hint keeps its title
    if(state.mStep > 0)
    {
        mWindow->setProperty("TitlebarEnabled", "False");
        mWindow->setText(CEGUI::String());
    }
    else
    {
        mWindow->setProperty("TitlebarEnabled", "True");
        mWindow->setText(Gui::trCegui("mode.game.tutorial.hint"));
    }
    const std::string text = LevelText::display(state.mText);
    mText->setText(Gui::toCeguiText(text));
    mTick->setVisible(state.mDone);
    mContinueButton->setVisible(state.mContinue && !state.mDone);
    // Only the tutorial itself (a level with steps) can be skipped, not the hints of the later levels
    mSkipButton->setVisible(state.mStep > 0);
    fitToText(text, mContinueButton->isVisible() || mSkipButton->isVisible());
    mWindow->setVisible(true);
    mWindow->moveToFront();

    if(newText && !state.mDone && (SoundEffectsManager::getSingletonPtr() != nullptr))
    {
        const std::string family = state.mVoice.empty() ? CampaignVoice::getKeeperFamily(state.mText) :
            getVoiceFamily(state.mVoice);
        if(!family.empty())
            SoundEffectsManager::getSingleton().playKeeperVoiceLine(family);
    }
}

//! \brief Counts the lines of the word wrapped text in the font and width of the text window (Translation::
//! countWrappedLines wraps like CEGUI, Chinese and Japanese between their characters) and measures the frame and the
//! title bar of the window; the window then gets the height of frame, margins, text lines and button row, all in
//! design pixels of the 1024 x 768 layout (Gui::setScaledArea), so a longer text or a larger font makes the window
//! taller instead of cutting the text.
void TutorialWindow::fitToText(const std::string& text, bool withButtons)
{
    const CEGUI::Font* font = mText->getFont();
    const float scale = mGui.getLayoutScale();
    const float textWidth = mText->getPixelSize().d_width;
    if((font == nullptr) || (scale <= 0.0f) || (textWidth <= 0.0f))
        return;

    const std::function<float(const std::string&)> measure = std::bind(&measureText, font, std::placeholders::_1);
    const size_t lines = Translation::countWrappedLines(text, textWidth, measure);
    const float textHeight = static_cast<float>(lines) * font->getLineSpacing() / scale + TEXT_BOTTOM_PADDING;

    // The frame and the title bar (hidden for a step) take what the window is higher than its client area; the
    // cached client area is renewed first, as switching the title bar does not renew it
    mWindow->notifyScreenAreaChanged(true);
    const float frameHeight = std::max(0.0f, (mWindow->getUnclippedOuterRect().get().getHeight() -
        mWindow->getUnclippedInnerRect().get().getHeight()) / scale);

    const float buttonTop = MARGIN + textHeight + MARGIN;
    float contentHeight = withButtons ? buttonTop + BUTTON_HEIGHT + MARGIN : MARGIN + textHeight + MARGIN;
    // The green tick at the top right fits as well
    contentHeight = std::max(contentHeight, MARGIN + TICK_SIZE + MARGIN);

    mGui.setScaledArea(mText, CEGUI::URect(CEGUI::UDim(0.0f, MARGIN), CEGUI::UDim(0.0f, MARGIN),
        CEGUI::UDim(1.0f, -MARGIN - TICK_SIZE), CEGUI::UDim(0.0f, MARGIN + textHeight)));
    mGui.setScaledArea(mContinueButton, CEGUI::URect(CEGUI::UDim(1.0f, -MARGIN - BUTTON_WIDTH),
        CEGUI::UDim(0.0f, buttonTop), CEGUI::UDim(1.0f, -MARGIN), CEGUI::UDim(0.0f, buttonTop + BUTTON_HEIGHT)));
    mGui.setScaledArea(mSkipButton, CEGUI::URect(CEGUI::UDim(0.0f, MARGIN), CEGUI::UDim(0.0f, buttonTop),
        CEGUI::UDim(0.0f, MARGIN + BUTTON_WIDTH), CEGUI::UDim(0.0f, buttonTop + BUTTON_HEIGHT)));
    mGui.setScaledArea(mWindow, CEGUI::URect(CEGUI::UDim(0.5f, -WINDOW_WIDTH / 2.0f), CEGUI::UDim(0.0f, WINDOW_TOP),
        CEGUI::UDim(0.5f, WINDOW_WIDTH / 2.0f), CEGUI::UDim(0.0f, WINDOW_TOP + frameHeight + contentHeight)));
}

//! \brief Advances the tick, then moves the glowing frame onto its HUD button and the arrow over its tile and draws the
//! area to mark over its tiles.
void TutorialWindow::update(float elapsed, const Ogre::Camera* camera, float screenWidth, float screenHeight,
    GameMap* gameMap)
{
    mAnimationTime = std::fmod(mAnimationTime + std::max(0.0f, elapsed), GLOW_PERIOD * ARROW_PERIOD * 10.0f);
    if(mTickTime > 0.0f)
    {
        mTickTime -= std::max(0.0f, elapsed);
        if((mTickTime <= 0.0f) && mHasPending)
        {
            mHasPending = false;
            mTickTime = 0.0f;
            applyState(mPending);
        }
    }

    // The glowing frame around the HUD button of the step or hint
    CEGUI::Window* target = nullptr;
    if(mShown.mShown && !mShown.mDone && !mShown.mGlow.empty())
    {
        std::string name = getGlowWindowName(mShown.mGlow);
        if(!mRootWindow->isChild(name) && (mShown.mGlow == "spells"))
            name = Gui::TAB_SPELLS;
        if(mRootWindow->isChild(name))
            target = mRootWindow->getChild(name);
    }
    if((target != nullptr) && target->isEffectiveVisible())
    {
        const CEGUI::Rectf area = target->getUnclippedOuterRect().get();
        mGlow->setArea(CEGUI::UDim(0.0f, area.left() - GLOW_PADDING), CEGUI::UDim(0.0f, area.top() - GLOW_PADDING),
            CEGUI::UDim(0.0f, area.getWidth() + 2.0f * GLOW_PADDING),
            CEGUI::UDim(0.0f, area.getHeight() + 2.0f * GLOW_PADDING));
        const std::string colour = glowColour(mAnimationTime);
        for(CEGUI::Window* bar : mGlowBars)
            bar->setProperty("ImageColours", colour);
        mGlow->setVisible(loadGlowImage());
        mGlow->moveToFront();
    }
    else
        mGlow->setVisible(false);

    // The arrow above the map tile of the step or hint, bobbing gently
    float x = 0.0f;
    float y = 0.0f;
    if(mShown.mShown && !mShown.mDone && mShown.mArrow && loadArrowImage() &&
       projectToScreen(camera, Ogre::Vector3(static_cast<Ogre::Real>(mShown.mArrowX),
           static_cast<Ogre::Real>(mShown.mArrowY), ARROW_TILE_HEIGHT), screenWidth, screenHeight, x, y))
    {
        const float bob = ARROW_BOB * (0.5f - 0.5f * std::cos(mAnimationTime / ARROW_PERIOD * TWO_PI));
        mArrow->setArea(CEGUI::UDim(0.0f, x - ARROW_WIDTH / 2.0f), CEGUI::UDim(0.0f, y - ARROW_HEIGHT - bob),
            CEGUI::UDim(0.0f, ARROW_WIDTH), CEGUI::UDim(0.0f, ARROW_HEIGHT));
        mArrow->setVisible(true);
    }
    else
        mArrow->setVisible(false);

    // The area to mark over the tops of its tiles
    updateArea(gameMap);
}

//! \brief Hides everything and forgets the state.
void TutorialWindow::close()
{
    mShown = LevelScriptTutorialState();
    mPending = LevelScriptTutorialState();
    mHasPending = false;
    mTickTime = 0.0f;
    mWindow->setVisible(false);
    mGlow->setVisible(false);
    mArrow->setVisible(false);
    hideArea();
}

//! \brief True while the window is open.
bool TutorialWindow::isVisible() const
{
    return mWindow->isVisible();
}

//! \brief Reports the step number or the hint id; the server decides what follows.
bool TutorialWindow::onContinueClicked(const CEGUI::EventArgs&)
{
    if(!mShown.mShown || !mShown.mContinue || mShown.mDone)
        return true;
    mContinueButton->setVisible(false);
    if(mOnContinue)
        mOnContinue(mShown.mStep > 0 ? Helper::toString(static_cast<int32_t>(mShown.mStep)) : mShown.mHintId);
    return true;
}

//! \brief Hands the skip over to the game mode.
bool TutorialWindow::onSkipClicked(const CEGUI::EventArgs&)
{
    if(mOnSkip)
        mOnSkip();
    return true;
}

//! \brief Reads the arrow of the campaign map (game data or content package) into a CEGUI image once.
bool TutorialWindow::loadArrowImage()
{
    if(mArrowImageTried)
        return mArrowImageLoaded;
    mArrowImageTried = true;

    CEGUI::ImageManager& images = CEGUI::ImageManager::getSingleton();
    if(!images.isDefined(ARROW_IMAGE))
    {
        const std::string path = ContentPackages::resolveFile(ResourceManager::getSingleton().getGameDataPath() +
            ARROW_FILE);
        std::ifstream file(path.c_str(), std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if(data.empty())
        {
            OD_LOG_WRN("Could not read the tutorial arrow " + path);
            return false;
        }
        std::vector<uint8_t> rgba;
        int width = 0;
        int height = 0;
        try
        {
            Ogre::DataStreamPtr stream(new Ogre::MemoryDataStream(&data[0], data.size(), false, true));
            Ogre::Image image;
            image.load(stream, "png");
            width = static_cast<int>(image.getWidth());
            height = static_cast<int>(image.getHeight());
            rgba.assign(static_cast<size_t>(width) * height * 4, 0);
            Ogre::PixelBox target(width, height, 1, Ogre::PF_BYTE_RGBA, &rgba[0]);
            Ogre::PixelUtil::bulkPixelConversion(image.getPixelBox(), target);
        }
        catch(const Ogre::Exception&)
        {
            OD_LOG_WRN("Could not decode the tutorial arrow " + path);
            return false;
        }
        CEGUI::Texture& texture = CEGUI::System::getSingleton().getRenderer()->createTexture(ARROW_IMAGE);
        texture.loadFromMemory(&rgba[0], CEGUI::Sizef(static_cast<float>(width), static_cast<float>(height)),
            CEGUI::Texture::PF_RGBA);
        CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(images.create("BasicImage", ARROW_IMAGE));
        image.setTexture(&texture);
        image.setArea(CEGUI::Rectf(0, 0, static_cast<float>(width), static_cast<float>(height)));
    }
    mArrow->setProperty("Image", ARROW_IMAGE);
    mArrowImageLoaded = true;
    return true;
}

//! \brief Finds the highest top of the tiles of the area, makes the shapes in the scene when they are missing (a new
//! level clears the scene), builds them again when the area or that height changed and shows them; hides them when the
//! shown step or hint has no area, is done or the window is closed.
void TutorialWindow::updateArea(GameMap* gameMap)
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    Ogre::SceneManager* sceneManager = (renderManager != nullptr) ? renderManager->getSceneManager() : nullptr;
    if(!mShown.mShown || mShown.mDone || !mShown.mArea || (gameMap == nullptr) || (sceneManager == nullptr))
    {
        hideArea();
        return;
    }

    // The shapes float over the highest top of the tiles of the area
    float top = AREA_FLOOR_HEIGHT;
    for(int32_t x = mShown.mAreaX1; x <= mShown.mAreaX2; ++x)
    {
        for(int32_t y = mShown.mAreaY1; y <= mShown.mAreaY2; ++y)
        {
            Tile* tile = gameMap->getTile(x, y);
            if(tile != nullptr)
                top = std::max(top, tileTopHeight(*sceneManager, *tile));
        }
    }
    const float z = top + AREA_LIFT;

    if(!sceneManager->hasSceneNode(AREA_NODE) || !sceneManager->hasManualObject(AREA_SHADOW) ||
       !sceneManager->hasManualObject(AREA_MARKING))
    {
        destroyArea();
        Ogre::SceneNode* node = sceneManager->getRootSceneNode()->createChildSceneNode(AREA_NODE);
        Ogre::ManualObject* created = sceneManager->createManualObject(AREA_SHADOW);
        created->setRenderQueueGroup(AREA_SHADOW_QUEUE);
        node->attachObject(created);
        created = sceneManager->createManualObject(AREA_MARKING);
        created->setRenderQueueGroup(AREA_MARKING_QUEUE);
        node->attachObject(created);
        for(const std::string& name : {AREA_SHADOW, AREA_MARKING})
        {
            // Only drawn: no shadow, and no scene query (mouse picking) ever finds it
            Ogre::ManualObject* shape = sceneManager->getManualObject(name);
            shape->setDynamic(true);
            shape->setCastShadows(false);
            shape->setQueryFlags(0);
        }
    }

    if(!mAreaBuilt || (mAreaBuiltX1 != mShown.mAreaX1) || (mAreaBuiltY1 != mShown.mAreaY1) ||
       (mAreaBuiltX2 != mShown.mAreaX2) || (mAreaBuiltY2 != mShown.mAreaY2) || (std::fabs(mAreaBuiltHeight - z) > 0.001f))
    {
        const float minX = static_cast<float>(mShown.mAreaX1) - AREA_TILE_HALF;
        const float minY = static_cast<float>(mShown.mAreaY1) - AREA_TILE_HALF;
        const float maxX = static_cast<float>(mShown.mAreaX2) + AREA_TILE_HALF;
        const float maxY = static_cast<float>(mShown.mAreaY2) + AREA_TILE_HALF;
        Ogre::ManualObject* shadow = sceneManager->getManualObject(AREA_SHADOW);
        shadow->clear();
        shadow->begin(AREA_MATERIAL, Ogre::RenderOperation::OT_TRIANGLE_LIST, AREA_MATERIAL_GROUP);
        addAreaShape(*shadow, minX, minY, maxX, maxY, z, AREA_SHADOW_EXTRA, AREA_SHADOW_COLOUR, AREA_SHADOW_COLOUR);
        shadow->end();
        Ogre::ManualObject* marking = sceneManager->getManualObject(AREA_MARKING);
        marking->clear();
        marking->begin(AREA_MATERIAL, Ogre::RenderOperation::OT_TRIANGLE_LIST, AREA_MATERIAL_GROUP);
        addAreaShape(*marking, minX, minY, maxX, maxY, z + AREA_MARKING_LIFT, 0.0f, AREA_COLOUR, AREA_HATCH_COLOUR);
        marking->end();
        mAreaBuilt = true;
        mAreaBuiltX1 = mShown.mAreaX1;
        mAreaBuiltY1 = mShown.mAreaY1;
        mAreaBuiltX2 = mShown.mAreaX2;
        mAreaBuiltY2 = mShown.mAreaY2;
        mAreaBuiltHeight = z;
    }
    sceneManager->getSceneNode(AREA_NODE)->setVisible(true);
}

//! \brief Hides the scene node of the area if the scene holds it.
void TutorialWindow::hideArea()
{
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    Ogre::SceneManager* sceneManager = (renderManager != nullptr) ? renderManager->getSceneManager() : nullptr;
    if((sceneManager != nullptr) && sceneManager->hasSceneNode(AREA_NODE))
        sceneManager->getSceneNode(AREA_NODE)->setVisible(false);
}

//! \brief Destroys the shapes and the scene node of the area that the scene still holds.
void TutorialWindow::destroyArea()
{
    mAreaBuilt = false;
    RenderManager* renderManager = RenderManager::getSingletonPtr();
    Ogre::SceneManager* sceneManager = (renderManager != nullptr) ? renderManager->getSceneManager() : nullptr;
    if(sceneManager == nullptr)
        return;
    if(sceneManager->hasManualObject(AREA_SHADOW))
        sceneManager->destroyManualObject(AREA_SHADOW);
    if(sceneManager->hasManualObject(AREA_MARKING))
        sceneManager->destroyManualObject(AREA_MARKING);
    if(sceneManager->hasSceneNode(AREA_NODE))
        sceneManager->destroySceneNode(AREA_NODE);
}

//! \brief Makes the plain white picture of the glowing frame once (a small white texture) and gives it to the four
//! bars of the frame; their gold comes from their image colours.
bool TutorialWindow::loadGlowImage()
{
    if(mGlowImageLoaded)
        return true;
    CEGUI::ImageManager& images = CEGUI::ImageManager::getSingleton();
    if(!images.isDefined(GLOW_IMAGE))
    {
        CEGUI::Renderer* renderer = CEGUI::System::getSingleton().getRenderer();
        CEGUI::Texture& texture = renderer->isTextureDefined(GLOW_IMAGE) ? renderer->getTexture(GLOW_IMAGE) :
            renderer->createTexture(GLOW_IMAGE);
        const std::vector<uint8_t> white(GLOW_IMAGE_SIZE * GLOW_IMAGE_SIZE * 4, 255);
        texture.loadFromMemory(&white[0], CEGUI::Sizef(static_cast<float>(GLOW_IMAGE_SIZE),
            static_cast<float>(GLOW_IMAGE_SIZE)), CEGUI::Texture::PF_RGBA);
        CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(images.create("BasicImage", GLOW_IMAGE));
        image.setTexture(&texture);
        // The inner texels only, so that the filtering never blends in the border of the texture
        image.setArea(CEGUI::Rectf(1.0f, 1.0f, static_cast<float>(GLOW_IMAGE_SIZE - 1),
            static_cast<float>(GLOW_IMAGE_SIZE - 1)));
    }
    for(CEGUI::Window* bar : mGlowBars)
        bar->setProperty("Image", GLOW_IMAGE);
    mGlowImageLoaded = true;
    return true;
}
