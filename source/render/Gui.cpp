/*
 * \file   Gui.cpp
 * \date   05 April 2011
 * \author StefanP.MUC
 * \brief  Class Gui containing all the stuff for the GUI, including translation.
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

#include "render/Gui.h"
#include "game/HeartHealthRing.h"
#include "render/GuiSounds.h"
#include "render/ItemTooltipPlacement.h"
#include "render/RenderManager.h"

#include "ODApplication.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/ItemAdvantages.h"
#include "entities/ItemInstance.h"
#include "gamemap/GameMap.h"
#include "sound/SoundEffectsManager.h"
#include "utils/ConfigManager.h"
#include "utils/ContentPackages.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/Translation.h"

#include <CEGUI/CEGUI.h>
#include <CEGUI/BasicImage.h>
#include <CEGUI/BasicRenderedStringParser.h>
#include <CEGUI/FontManager.h>
#include <CEGUI/RendererModules/Ogre/Renderer.h>
#include <CEGUI/RendererModules/Ogre/ResourceProvider.h>
#include <CEGUI/RendererModules/Ogre/ImageCodec.h>
#include <CEGUI/SchemeManager.h>
#include <CEGUI/System.h>
#include <CEGUI/WindowManager.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/TabControl.h>
#include <CEGUI/widgets/TabButton.h>
#include <CEGUI/widgets/Combobox.h>
#include <CEGUI/widgets/Scrollbar.h>
#include <CEGUI/widgets/ScrollablePane.h>
#include <CEGUI/widgets/ScrolledContainer.h>
#include <CEGUI/widgets/Tooltip.h>
#include <CEGUI/Event.h>
#include <OgreImage.h>
#include <OgreColourValue.h>
#include <OgreResourceGroupManager.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <functional>
#include <string>
#include <vector>

namespace
{
//! Resolution the layout files and images are designed for. The GUI scales relative to it.
const float LAYOUT_DESIGN_WIDTH = 1024.0f;
const float LAYOUT_DESIGN_HEIGHT = 768.0f;

//! Source-pixel density of the repainted atlases relative to their existing design sizes.
static const float SKIN_IMAGE_PIXEL_DENSITY = 4.0f;
static const float HUD_SURFACE_IMAGE_PIXEL_DENSITY = 2.0f;
static const float ICON_IMAGE_PIXEL_DENSITY = 2.0f;
static const float DEFAULT_IMAGE_PIXEL_DENSITY = 1.0f;
//! The menu template and window frame are cut from the chosen 1920x1200 menu sheet: 1920 / 1024 design pixels would
//! stretch them on wide screens, so the sheet's layout scale min(1920 / 1024, 1200 / 768) = 1.5625 is their density.
static const float MENU_SHEET_IMAGE_PIXEL_DENSITY = 1.5625f;

//! Painted navigation atlas coordinates, in doubled source pixels; existing layout sizes stay unchanged.
static const char* const PAINTED_NAVIGATION_ATLAS = "ODNavigation.png";
static const int PAINTED_BADGE_SIZE = 256;
static const int PAINTED_CORNER_SIZE = 192;
static const int PAINTED_CORNER_X = 1024;
static const int PAINTED_RIM_SIZE = 768;
static const int PAINTED_SYMBOL_SIZE = 128;
static const int PAINTED_BADGE_X = 768;
static const int PAINTED_NORTH_Y = 512;
static const int PAINTED_HELP_Y = 640;
static const int PAINTED_SELL_X = 896;
static const int PAINTED_ZOOM_Y = 768;
//! Existing badge-space annulus, measured in the original 64-unit artwork coordinates.
static const float HEART_RING_INNER_RADIUS = 20.8f;
static const float HEART_RING_OUTER_RADIUS = 25.4f;
static const float BADGE_ARTWORK_SIZE = 64.0f;
static const float BADGE_ARTWORK_CENTRE = 32.0f;
static const float BYTE_COLOUR_MAX = 255.0f;
//! Decoded source retained for the changing heart badge without reloading PNG data every update.
static Ogre::Image paintedNavigationAtlas;

// Layout of the room, trap and spell buttons in unscaled pixels.
const float ACTION_BUTTON_MARGIN_X = 20.0f;
const float ACTION_BUTTON_MARGIN_Y = 6.0f;
const float ACTION_BUTTON_SPACING = 4.0f;
const float LARGE_ACTION_BUTTON_SIDE = 102.0f;
const float SMALL_ACTION_BUTTON_SIDE = 52.0f;
//! Vertical distance between the two rows of small buttons.
const float SMALL_ACTION_BUTTON_ROW_PITCH = 56.0f;
//! Most buttons that are still shown large, in a single row.
const size_t MAX_LARGE_ACTION_BUTTONS = 6;

// Properties and user strings the layouts use to mark the navigation frame.
const std::string NAVIGATION_FRAME_NAME = "NavigationFrame";
const std::string NAVIGATION_COLOUR_NAME = "NavigationColour";
const std::string NAVIGATION_IMAGE_NAME = "NavigationImage";

//! User string of a scrollable pane that limits its scrolling to the visible controls.
const char* const VISIBLE_CONTROL_EXTENT_STRING = "VisibleControlExtent";
//! User string of a window whose MaxSize is given in screen pixels and is not scaled with the layout (the passport
//! frames of the Dungeonbook: the 320x360 profile picture is never enlarged beyond its own pixel size).
const char* const SCREEN_PIXEL_MAX_SIZE_STRING = "ScreenPixelMaxSize";
//! Name of the edit box that every combobox creates automatically.
const char* const COMBOBOX_EDITBOX_NAME = "__auto_editbox__";

//! \brief Sets the scrollable area of the pane to the area covered by its visible controls.
//! Only the closed part of a combobox counts, not its drop down list. A pane with the
//! "TrimLeadingSpace" user string also starts at its first visible control.
void limitScrollingToVisibleControls(CEGUI::ScrollablePane* pane)
{
    const CEGUI::ScrolledContainer* content = pane->getContentPane();
    const CEGUI::Vector2f origin = content->getUnclippedOuterRect().get().getPosition();
    CEGUI::Rectf extent(0, 0, 0, 0);
    bool firstVisibleControl = true;
    for(size_t i = 0; i < content->getChildCount(); ++i)
    {
        CEGUI::Window* child = content->getChildAtIdx(i);
        if(!child->isVisible())
            continue;
        CEGUI::Rectf area = child->getUnclippedOuterRect().get();
        if(dynamic_cast<CEGUI::Combobox*>(child) != nullptr)
            area.d_max.d_y = child->getChild(COMBOBOX_EDITBOX_NAME)->getUnclippedOuterRect().get().bottom();
        if(pane->isUserStringDefined("TrimLeadingSpace"))
            extent.d_min.d_y = firstVisibleControl ? area.top() - origin.d_y :
                std::min(extent.top(), area.top() - origin.d_y);
        firstVisibleControl = false;
        extent.d_max.d_x = std::max(extent.right(), area.right() - origin.d_x);
        extent.d_max.d_y = std::max(extent.bottom(), area.bottom() - origin.d_y);
    }
    pane->setContentPaneArea(extent);
}

//! Resolution the fonts are designed for.
const float FONT_DESIGN_WIDTH = 800.0f;
const float FONT_DESIGN_HEIGHT = 600.0f;
//! Name of the child window the tab control creates to hold its tab buttons
const char* const TAB_BUTTONS_WINDOW_NAME = "__auto_TabPane__Buttons";
//! Larger font used by the tooltips of the main tab buttons
const char* const CATEGORY_TOOLTIP_FONT = "MedievalSharp-13";
//! Space between the hand cursor and its tooltip, as a share of the tooltip font height
const float TOOLTIP_HAND_GAP_FACTOR = 0.25f;
//! \brief User string of a window whose tooltip is an item card; the value 1 selects the look OD/ItemTooltip
const char* const ITEM_TOOLTIP_USER_STRING = "ItemTooltip";
const char* const ITEM_TOOLTIP_LOOK = "OD/ItemTooltip";
const char* const PLAIN_TOOLTIP_LOOK = "OD/Tooltip";
//! \brief Font of the values of an item card, whose height sets the size of the gold coin
const char* const ITEM_TOOLTIP_VALUE_FONT = "MedievalSharp-10";
//! \brief User strings of a window with an item card: the colour of the item's quality (ARGB hex) for the frame of the
//! tooltip, and the item's box on the screen ("left top right bottom" in pixels, empty: the whole window)
const char* const ITEM_TOOLTIP_COLOUR_USER_STRING = "ItemTooltipColour";
const char* const ITEM_TOOLTIP_AREA_USER_STRING = "ItemTooltipArea";
//! \brief The plain white square the frame of the item card is drawn with (OD.looknfeel OD/ItemTooltip), tinted in the
//! colour of the quality. Its pixel size at the density of the OpenDungeonsIcons images (ICON_IMAGE_PIXEL_DENSITY)
//! makes the frame ITEM_TOOLTIP_FRAME_PIXELS / 2 = 8 design pixels thick at every resolution and UI scale (plan
//! INGAME-QS-11 K6: thicker than the inner border of the window frame, 9 pixels of ODMenuTemplate/FrameLeft, 5.8 design
//! pixels).
const char* const ITEM_TOOLTIP_FRAME_IMAGE = "OpenDungeonsIcons/ItemTooltipFrame";
const int ITEM_TOOLTIP_FRAME_PIXELS = 16;
//! \brief Seconds the pointer rests on an item before its card is shown, and seconds the card is shown at most (0: as
//! long as the pointer stays on the item); plan INGAME-QS-12 K6: the card appears at once and stays
const float ITEM_TOOLTIP_HOVER_TIME = 0.0f;
const float ITEM_TOOLTIP_DISPLAY_TIME = 0.0f;
//! The hover time and display time of every other tooltip: the values the default tooltip has when CEGUI creates it,
//! read in the constructor of Gui
float sPlainTooltipHoverTime = 0.4f;
float sPlainTooltipDisplayTime = 7.5f;
//! Set when a sibling of the default tooltip changed its place in the drawing order (owner decision 920). The tooltip
//! and every shown dialog share the always-on-top layer of the root window (GameMode::raiseShownDialog), and CEGUI
//! leaves the tooltip where it is while it stays attached between two targets: a dialog that rose later (opened, or
//! clicked, which raises it) covered the tooltip, so the item values of the Dungeonbook slots were drawn behind the book.
bool sTooltipOrderChanged = false;
//! True while Gui::keepTooltipInFront re-attaches the tooltip, so its own change of order is not counted
bool sRaisingTooltip = false;

// Prohibition image, in pixels of its generated texture.
const int PROHIBITION_IMAGE_SIZE = 64;
const float PROHIBITION_RING_OUTER_RADIUS = 28.0f;
const float PROHIBITION_RING_INNER_RADIUS = 21.0f;
const float PROHIBITION_SLASH_LENGTH_RADIUS = 24.0f;
const float PROHIBITION_SLASH_HALF_WIDTH = 3.5f;
//! Scales the distance to the diagonal x == y (|dx - dy| / sqrt(2)).
const float INVERSE_SQRT_TWO = 0.70710678f;
const unsigned char PROHIBITION_RED = 210;
const unsigned char PROHIBITION_GREEN = 32;
const unsigned char PROHIBITION_BLUE = 48;

void createHandFeedbackImage()
{
    // Project artwork: a prohibition shape, without copied assets.
    const int size = PROHIBITION_IMAGE_SIZE;
    std::vector<unsigned char> pixels(size * size * 4, 0);
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            const float dx = x + 0.5f - size * 0.5f;
            const float dy = y + 0.5f - size * 0.5f;
            const float radius = std::sqrt(dx * dx + dy * dy);
            const float ring = std::min(PROHIBITION_RING_OUTER_RADIUS - radius, radius - PROHIBITION_RING_INNER_RADIUS);
            const float slash = std::min(PROHIBITION_SLASH_LENGTH_RADIUS - radius,
                PROHIBITION_SLASH_HALF_WIDTH - std::abs(dx - dy) * INVERSE_SQRT_TWO);
            const float coverage = std::max(0.0f, std::min(1.0f, std::max(ring, slash) + 0.5f));
            const int i = (y * size + x) * 4;
            pixels[i] = PROHIBITION_RED;
            pixels[i + 1] = PROHIBITION_GREEN;
            pixels[i + 2] = PROHIBITION_BLUE;
            pixels[i + 3] = static_cast<unsigned char>(coverage * 255.0f);
        }
    }
    CEGUI::Texture& texture = CEGUI::System::getSingleton().getRenderer()->createTexture("HandProhibition");
    texture.loadFromMemory(pixels.data(), CEGUI::Sizef(size, size), CEGUI::Texture::PF_RGBA);
    CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(CEGUI::ImageManager::getSingleton().create(
        "BasicImage", "OpenDungeonsIcons/Prohibition"));
    image.setTexture(&texture);
    image.setArea(CEGUI::Rectf(0, 0, size, size));
}

//! \brief Creates the plain white square of the frame of the item card (ITEM_TOOLTIP_FRAME_IMAGE). Project artwork made
//! in code, no file. It has to exist before the scheme loads OD.looknfeel, whose frame refers to it by name.
void createItemTooltipFrameImage()
{
    const int size = ITEM_TOOLTIP_FRAME_PIXELS;
    std::vector<unsigned char> pixels(size * size * 4, 255);
    CEGUI::Texture& texture = CEGUI::System::getSingleton().getRenderer()->createTexture("ItemTooltipFrame");
    texture.loadFromMemory(pixels.data(), CEGUI::Sizef(size, size), CEGUI::Texture::PF_RGBA);
    CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(CEGUI::ImageManager::getSingleton().create(
        "BasicImage", ITEM_TOOLTIP_FRAME_IMAGE));
    image.setTexture(&texture);
    image.setArea(CEGUI::Rectf(0, 0, size, size));
}

//! \brief The box of the item a tooltip describes: the box stored in the user string ITEM_TOOLTIP_AREA_USER_STRING of
//! the window (a cell of a list), else the whole window (a slot). A picture inside a slot box that shows the same item
//! card (Gui::copyTooltip, the Dungeonbook inventory) stands for the whole box, so the card leaves the box free.
ItemTooltipPlacement::Box getItemTooltipItemBox(const CEGUI::Window* target)
{
    const CEGUI::Window* parent = target->getParent();
    if(parent != nullptr && parent->isUserStringDefined(ITEM_TOOLTIP_USER_STRING) &&
       parent->getUserString(ITEM_TOOLTIP_USER_STRING) == "1" && parent->getTooltipText() == target->getTooltipText())
        target = parent;
    if(target->isUserStringDefined(ITEM_TOOLTIP_AREA_USER_STRING))
    {
        std::istringstream parser(target->getUserString(ITEM_TOOLTIP_AREA_USER_STRING).c_str());
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;
        if(parser >> left >> top >> right >> bottom)
            return ItemTooltipPlacement::Box(left, top, right, bottom);
    }
    const CEGUI::Rectf area = target->getUnclippedOuterRect().get();
    return ItemTooltipPlacement::Box(area.left(), area.top(), area.right(), area.bottom());
}

//! \brief The picture of the hand cursor on the screen in pixels, a box of no size at the cursor without a hand picture.
CEGUI::Rectf getHandBoxOnScreen(const CEGUI::Vector2f& cursor, const CEGUI::Sizef& screen)
{
    CEGUI::Rectf hand(cursor, CEGUI::Sizef(0, 0));
    if(RenderManager::getSingletonPtr() != nullptr)
    {
        const Ogre::FloatRect area = RenderManager::getSingleton().getHandCursorBounds(
            cursor.d_x / screen.d_width, cursor.d_y / screen.d_height);
        hand = CEGUI::Rectf(area.left * screen.d_width, area.top * screen.d_height,
            area.right * screen.d_width, area.bottom * screen.d_height);
    }
    return hand;
}

//! \brief Gives the item card the frame in the given quality colour (ARGB hex) and puts it right of and below the hand
//! cursor, never left of the cursor and never over the item box (ItemTooltipPlacement, plan INGAME-QS-11 K6 and K11).
void placeItemTooltipBox(CEGUI::Tooltip* tooltip, const std::string& colour, const ItemTooltipPlacement::Box& item,
    const CEGUI::Rectf& hand, const CEGUI::Vector2f& cursor, const CEGUI::Sizef& screen, float gap)
{
    const std::string frame = "tl:" + colour + " tr:" + colour + " bl:" + colour + " br:" + colour;
    if(tooltip->getProperty("QualityFrameColour") != frame)
        tooltip->setProperty("QualityFrameColour", frame);

    const CEGUI::Rectf bounds = tooltip->getUnclippedOuterRect().get();
    const ItemTooltipPlacement::Box box = ItemTooltipPlacement::place(cursor.d_x, cursor.d_y,
        ItemTooltipPlacement::Box(hand.left(), hand.top(), hand.right(), hand.bottom()), item,
        bounds.getWidth(), bounds.getHeight(), screen.d_width, screen.d_height, gap);
    if(box.mLeft != bounds.left() || box.mTop != bounds.top())
        tooltip->setPosition(CEGUI::UVector2(CEGUI::UDim(0, box.mLeft), CEGUI::UDim(0, box.mTop)));
}

//! \brief Gives the item card of a hovered window the frame in the colour of its quality and puts it right of and below
//! the hand cursor, never left of the cursor and never over the item (ItemTooltipPlacement, plan INGAME-QS-11 K6 and K11).
void placeItemTooltip(CEGUI::Tooltip* tooltip, const CEGUI::Window* target, const CEGUI::Rectf& hand,
    const CEGUI::Vector2f& cursor, const CEGUI::Sizef& screen, float gap)
{
    const std::string colour = target->isUserStringDefined(ITEM_TOOLTIP_COLOUR_USER_STRING) ?
        std::string(target->getUserString(ITEM_TOOLTIP_COLOUR_USER_STRING).c_str()) : std::string("FF8A8A8A");
    placeItemTooltipBox(tooltip, colour, getItemTooltipItemBox(target), hand, cursor, screen, gap);
}

//! \brief Name of the item card that is shown for an item in the 3D world (Gui::showItemTooltipAtCursor).
const char* const WORLD_ITEM_TOOLTIP_NAME = "WorldItemTooltip";

//! \brief The item card window of items in the 3D world created by getWorldItemTooltip; it is only used after
//! CEGUI::WindowManager::isAlive confirms that it was not destroyed together with its sheet.
CEGUI::Tooltip* worldItemTooltipWindow = nullptr;

//! \brief Returns the item card window of items in the 3D world, which has no window of its own to hover. It is a
//! tooltip of the same type and look as the default tooltip, so the card is the same as everywhere else. It is created
//! on first use when create is true and hangs in the root window of the shown sheet; null without root window or card.
//! CEGUI 0.8 has no lookup of a window by name in the WindowManager, so the card is remembered and checked with isAlive.
CEGUI::Tooltip* getWorldItemTooltip(bool create)
{
    CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
    CEGUI::Window* root = context.getRootWindow();
    CEGUI::WindowManager& manager = CEGUI::WindowManager::getSingleton();
    if(root == nullptr)
        return nullptr;
    CEGUI::Tooltip* tooltip = nullptr;
    if(worldItemTooltipWindow != nullptr && manager.isAlive(worldItemTooltipWindow)
        && worldItemTooltipWindow->getName() == WORLD_ITEM_TOOLTIP_NAME)
    {
        tooltip = worldItemTooltipWindow;
    }
    else
    {
        // The card was destroyed together with the sheet it hung in, or was never created
        worldItemTooltipWindow = nullptr;
    }
    if(tooltip == nullptr && create)
    {
        tooltip = static_cast<CEGUI::Tooltip*>(manager.createWindow("OD/Tooltip", WORLD_ITEM_TOOLTIP_NAME));
        worldItemTooltipWindow = tooltip;
        tooltip->setLookNFeel(ITEM_TOOLTIP_LOOK);
        tooltip->setAlwaysOnTop(true);
        // The pointer stays on the world below the card: it never takes a click or a hover
        tooltip->setMousePassThroughEnabled(true);
        tooltip->hide();
    }
    if(tooltip != nullptr && tooltip->getParent() != root)
    {
        // A sheet that was destroyed or replaced leaves the card without parent or in the old sheet
        if(tooltip->getParent() != nullptr)
            tooltip->getParent()->removeChild(tooltip);
        root->addChild(tooltip);
    }
    return tooltip;
}

//! \brief True when the window shows the item card as its tooltip (Gui::setItemTooltip, Gui::markItemTooltip).
bool isItemTooltipWindow(const CEGUI::Window* window)
{
    return window != nullptr && window->isUserStringDefined(ITEM_TOOLTIP_USER_STRING) &&
        window->getUserString(ITEM_TOOLTIP_USER_STRING) == "1";
}

//! \brief Item tooltips appear at once and stay while the pointer stays on the item (plan INGAME-QS-12 K6). CEGUI
//! shows a tooltip only after the pointer rested on its window for the hover time, restarts that time at every move
//! of the pointer and hides the tooltip after the display time. While the default tooltip points at an item card it has
//! no hover time and no display time, and it is switched on right away (a time pulse of zero seconds) instead of at
//! the next time pulse, so it is drawn in the frame the pointer entered the item. Every other tooltip keeps the CEGUI
//! timing it had (sPlainTooltipHoverTime, sPlainTooltipDisplayTime).
void applyItemTooltipTiming(CEGUI::Tooltip* tooltip)
{
    if(tooltip == nullptr)
        return;

    const bool itemCard = isItemTooltipWindow(tooltip->getTargetWindow());
    const float hoverTime = itemCard ? ITEM_TOOLTIP_HOVER_TIME : sPlainTooltipHoverTime;
    const float displayTime = itemCard ? ITEM_TOOLTIP_DISPLAY_TIME : sPlainTooltipDisplayTime;
    if(tooltip->getHoverTime() != hoverTime)
        tooltip->setHoverTime(hoverTime);
    if(tooltip->getDisplayTime() != displayTime)
        tooltip->setDisplayTime(displayTime);
    if(itemCard)
        tooltip->update(0.0f);
}

//! \brief Applies the tooltip timing of applyItemTooltipTiming when the default tooltip points at the given window.
void applyTooltipTimingOf(CEGUI::Window* window)
{
    if(window == nullptr || CEGUI::System::getSingletonPtr() == nullptr)
        return;

    CEGUI::Tooltip* tooltip = window->getGUIContext().getDefaultTooltipObject();
    if(tooltip != nullptr && tooltip->getTargetWindow() == window)
        applyItemTooltipTiming(tooltip);
}

//! \brief The pointer entered a window (global CEGUI event of every window): CEGUI has just pointed the default tooltip
//! at it, so an item card is shown at once and every other tooltip gets the plain timing (applyItemTooltipTiming).
bool onWindowEnteredForTooltip(const CEGUI::EventArgs& e)
{
    applyTooltipTimingOf(static_cast<const CEGUI::WindowEventArgs&>(e).window);
    return false;
}

//! \brief Hits the round integrated plate without intercepting the surrounding minimap.
class MiniMapCornerButton : public CEGUI::PushButton
{
public:
    static const CEGUI::String WidgetTypeName;
    //! \brief Constructs an integrated minimap plate with the existing button events.
    MiniMapCornerButton(const CEGUI::String& type, const CEGUI::String& name) : CEGUI::PushButton(type, name) {}

    //! \brief Accepts clicks on the circular plate, including its part inside the map circle.
    bool isHit(const CEGUI::Vector2f& position, bool allowDisabled = false) const override
    {
        if(!CEGUI::PushButton::isHit(position, allowDisabled))
            return false;
        // Use the actual plate bounds so rounding follows the displayed image.
        const CEGUI::Rectf& plate = getUnclippedOuterRect().get();
        const float x = (position.d_x - plate.left() - plate.getWidth() * 0.5f) / (plate.getWidth() * 0.4375f);
        const float y = (position.d_y - plate.top() - plate.getHeight() * 0.5f) / (plate.getHeight() * 0.4375f);
        return x * x + y * y <= 1.0f;
    }
};
const CEGUI::String MiniMapCornerButton::WidgetTypeName("OD/MiniMapCornerBase");

//! \brief Compacts the navigation icons in their fixed order whenever a room or sandbox icon is hidden.
void layoutNavigationButtons(CEGUI::Window* root)
{
    if(!root->isChild("RoomManagerButton"))
        return;
    const CEGUI::URect first = root->getChild("GoalsButton")->getArea();
    const CEGUI::UDim side = first.d_max.d_x - first.d_min.d_x;
    CEGUI::UDim x = first.d_min.d_x;
    const char* names[] = {"GoalsButton", "ResearchButton", "RoomManagerButton", "SocialButton", "WorkersButton", "SandboxButton"};
    for(const char* name : names)
    {
        CEGUI::Window* button = root->getChild(name);
        if(!button->isVisible())
            continue;
        button->setArea(CEGUI::URect(x, first.d_min.d_y, x + side, first.d_max.d_y));
        x += side * 1.2f;
    }
}

//! \brief Reflows navigation immediately after one of its optional icons changes visibility.
bool navigationVisibilityChanged(const CEGUI::EventArgs& event)
{
    const CEGUI::WindowEventArgs& windowEvent = static_cast<const CEGUI::WindowEventArgs&>(event);
    CEGUI::Window* root = windowEvent.window->getParent();
    if(root != nullptr)
        layoutNavigationButtons(root);
    return true;
}

//! \brief Positions the integrated plates and compacts the icons above the current minimap.
void layoutMiniMapButtons(CEGUI::Window* root)
{
    layoutNavigationButtons(root);
    if(!root->isChild("MiniMap"))
        return;
    const CEGUI::URect map = root->getChild("MiniMap")->getArea();
    const CEGUI::UDim width = map.d_max.d_x - map.d_min.d_x;
    const CEGUI::UDim height = map.d_max.d_y - map.d_min.d_y;
    const char* names[] = {"QueryButton", "SellButton", "OptionsButton", "MiniMapZoomButton"};
    for(const char* name : names)
    {
        CEGUI::Window* button = root->getChild(name);
        const CEGUI::URect area = CEGUI::PropertyHelper<CEGUI::URect>::fromString(button->getUserString("MiniMapArea"));
        button->setArea(CEGUI::URect(map.d_min.d_x + width * area.d_min.d_x.d_scale,
            map.d_min.d_y + height * area.d_min.d_y.d_scale,
            map.d_min.d_x + width * area.d_max.d_x.d_scale,
            map.d_min.d_y + height * area.d_max.d_y.d_scale));
    }
}

const int BADGE_SIZE = 128;

float badgeClamp(float value, float low, float high)
{
    return std::max(low, std::min(high, value));
}

//! \brief Pulls the colour (0-255 per channel) towards the given colour by the given amount (0-1).
void badgeMix(float* colour, float red, float green, float blue, float amount)
{
    const float weight = badgeClamp(amount, 0.0f, 1.0f);
    colour[0] += (red - colour[0]) * weight;
    colour[1] += (green - colour[1]) * weight;
    colour[2] += (blue - colour[2]) * weight;
}

void badgeSet(float* colour, float red, float green, float blue, float scale)
{
    colour[0] = red * scale;
    colour[1] = green * scale;
    colour[2] = blue * scale;
}

//! \brief Fine grain in [-1, 1] that only depends on the pixel.
float badgeNoise(int x, int y)
{
    const unsigned int hash = (static_cast<unsigned int>(x) * 73856093u) ^ (static_cast<unsigned int>(y) * 19349663u);
    return static_cast<float>(hash % 7u) / 3.0f - 1.0f;
}

float badgeSmoothstep(float low, float high, float value)
{
    const float t = badgeClamp((value - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

//! \brief Smooth union of two distance fields; k is the width of the blend.
float badgeSmoothMin(float first, float second, float k)
{
    const float h = badgeClamp(0.5f + 0.5f * (second - first) / k, 0.0f, 1.0f);
    return second + (first - second) * h - k * h * (1.0f - h);
}

float badgeHash(int x, int y)
{
    unsigned int hash = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;
    return static_cast<float>(hash & 0xFFFFu) / 65536.0f;
}

//! \brief Smooth noise in [0, 1] that varies over about one unit.
float badgeValueNoise(float x, float y)
{
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    const float u = badgeSmoothstep(0.0f, 1.0f, x - fx);
    const float v = badgeSmoothstep(0.0f, 1.0f, y - fy);
    const int ix = static_cast<int>(fx);
    const int iy = static_cast<int>(fy);
    const float top = badgeHash(ix, iy) + (badgeHash(ix + 1, iy) - badgeHash(ix, iy)) * u;
    const float bottom = badgeHash(ix, iy + 1) + (badgeHash(ix + 1, iy + 1) - badgeHash(ix, iy + 1)) * u;
    return top + (bottom - top) * v;
}

//! \brief Three octaves of smooth noise in [0, 1].
float badgeFbm(float x, float y)
{
    return 0.58f * badgeValueNoise(x, y) + 0.30f * badgeValueNoise(2.1f * x + 5.2f, 2.1f * y + 1.3f)
        + 0.12f * badgeValueNoise(4.3f * x + 9.7f, 4.3f * y + 3.1f);
}

float badgeCircle(float x, float y, float centreX, float centreY, float radius)
{
    return std::sqrt((x - centreX) * (x - centreX) + (y - centreY) * (y - centreY)) - radius;
}

//! \brief Distance to a tapered capsule from (ax, ay) with radius ra to (bx, by) with radius rb.
float badgeTaper(float x, float y, float ax, float ay, float bx, float by, float ra, float rb)
{
    const float lx = bx - ax;
    const float ly = by - ay;
    const float along = badgeClamp(((x - ax) * lx + (y - ay) * ly) / (lx * lx + ly * ly), 0.0f, 1.0f);
    return badgeCircle(x, y, ax + lx * along, ay + ly * along, ra + (rb - ra) * along);
}

float badgeBox(float x, float y, float centreX, float centreY, float halfX, float halfY, float corner)
{
    const float qx = std::abs(x - centreX) - halfX + corner;
    const float qy = std::abs(y - centreY) - halfY + corner;
    return std::sqrt(std::max(qx, 0.0f) * std::max(qx, 0.0f) + std::max(qy, 0.0f) * std::max(qy, 0.0f))
        + std::min(std::max(qx, qy), 0.0f) - corner;
}

//! \brief Height of a rounded ridge whose inner depth is given: 0 at the edge, 1 at the full
//! depth and beyond.
float badgeRound(float depth, float width)
{
    const float t = badgeClamp(depth / width, 0.0f, 1.0f);
    return std::sqrt(1.0f - (1.0f - t) * (1.0f - t));
}

//! \brief Outline of the dungeon heart: a heavy, slightly lopsided heart muscle with two lobes, a
//! blunt tip and two vessels rising at the top. Negative inside.
float badgeHeartDistance(float x, float y)
{
    float d = badgeCircle(x, y, -5.3f, -3.6f, 7.3f);
    d = badgeSmoothMin(d, badgeCircle(x, y, 5.9f, -4.2f, 6.7f), 1.8f);
    d = badgeSmoothMin(d, badgeTaper(x, y, 0.2f, -1.5f, 1.0f, 10.6f, 10.2f, 2.4f), 3.4f);
    d = badgeSmoothMin(d, badgeTaper(x, y, 1.6f, -8.0f, 3.2f, -13.6f, 2.5f, 1.9f), 1.6f);
    d = badgeSmoothMin(d, badgeTaper(x, y, -2.8f, -9.6f, -5.4f, -14.0f, 1.8f, 1.4f), 1.4f);
    return d;
}

//! \brief Raised veins on the heart, 1 on the vein and 0 beside it.
float badgeHeartVeins(float x, float y)
{
    float d = badgeTaper(x, y, 1.6f, -7.0f, -0.8f, -1.0f, 0.35f, 0.35f);
    d = std::min(d, badgeTaper(x, y, -0.8f, -1.0f, -4.4f, 5.0f, 0.35f, 0.3f));
    d = std::min(d, badgeTaper(x, y, -4.4f, 5.0f, -2.2f, 10.0f, 0.3f, 0.2f));
    d = std::min(d, badgeTaper(x, y, -0.8f, -1.0f, 3.8f, 1.2f, 0.3f, 0.25f));
    d = std::min(d, badgeTaper(x, y, 4.6f, -9.6f, 6.4f, -3.4f, 0.35f, 0.35f));
    d = std::min(d, badgeTaper(x, y, 6.4f, -3.4f, 4.4f, 3.6f, 0.35f, 0.3f));
    d = std::min(d, badgeTaper(x, y, -8.2f, -7.4f, -7.4f, -1.4f, 0.3f, 0.3f));
    d = std::min(d, badgeTaper(x, y, -7.4f, -1.4f, -5.2f, 3.6f, 0.3f, 0.25f));
    return 1.0f - badgeSmoothstep(0.1f, 0.95f, d);
}

//! \brief Relief of the heart: a plump dome with a rounded rim, veins and a fleshy grain.
float badgeHeartHeight(float x, float y)
{
    const float depth = -badgeHeartDistance(x, y);
    if(depth <= 0.0f)
        return 0.0f;
    const float veins = badgeHeartVeins(x, y) * badgeSmoothstep(0.3f, 1.5f, depth);
    return 5.0f * badgeRound(depth, 5.5f) + 2.2f * badgeSmoothstep(0.0f, 12.0f, depth) + 0.8f * veins
        + 0.5f * badgeFbm(x * 0.55f, y * 0.55f);
}

//! \brief Outline of the skull on the coin. Negative on the bone, positive in the eye sockets,
//! the nose and the gaps between the teeth.
float badgeSkullDistance(float x, float y)
{
    float d = badgeCircle(x, y, 0.0f, -2.8f, 8.0f);
    d = badgeSmoothMin(d, badgeBox(x, y, 0.0f, 5.6f, 4.6f, 3.4f, 1.8f), 3.0f);
    d = std::max(d, -badgeCircle(x, y, -3.5f, -1.6f, 2.6f));
    d = std::max(d, -badgeCircle(x, y, 3.5f, -1.6f, 2.6f));
    d = std::max(d, -badgeTaper(x, y, 0.0f, 2.6f, 0.0f, 4.0f, 0.5f, 1.3f));
    const float teeth = std::max(std::abs(std::abs(x) - 2.2f) - 0.3f, std::abs(y - 7.6f) - 1.5f);
    d = std::max(d, -std::min(teeth, std::max(std::abs(x) - 0.3f, std::abs(y - 7.6f) - 1.5f)));
    return d;
}

//! \brief Relief of the coin: a raised reeded rim, a ring of pearls and the skull on a hammered field.
float badgeCoinHeight(float x, float y)
{
    const float radius = std::sqrt(x * x + y * y);
    if(radius > 19.3f)
        return -2.0f;
    const float angle = std::atan2(x, -y);
    const float ridge = badgeClamp((radius - 14.9f) / 4.4f, 0.0f, 1.0f);
    float height = 0.7f + 0.5f * badgeFbm(x * 0.9f, y * 0.9f) - 0.25f * badgeSmoothstep(0.0f, 14.0f, radius);
    height += 2.6f * std::pow(std::sin(HeartHealthRing::PI * ridge), 0.75f) * (1.0f + 0.10f * std::cos(angle * 64.0f));
    const float pearl = (radius - 13.4f) / 0.75f;
    height += 0.9f * std::exp(-pearl * pearl) * (0.5f + 0.5f * std::cos(angle * 44.0f));
    const float skull = badgeSkullDistance(x, y);
    if(skull < 0.0f)
        height += 2.6f * badgeRound(-skull, 1.5f) + 0.35f * badgeFbm(x * 1.4f + 3.0f, y * 1.4f);
    return height;
}

//! \brief Unit normal of a relief given as a height function, pointing out of the picture.
void badgeNormal(float (*height)(float, float), float x, float y, float* normal)
{
    const float step = 0.3f;
    const float gradientX = (height(x + step, y) - height(x - step, y)) / (2.0f * step);
    const float gradientY = (height(x, y + step) - height(x, y - step)) / (2.0f * step);
    const float length = std::sqrt(gradientX * gradientX + gradientY * gradientY + 1.0f);
    normal[0] = -gradientX / length;
    normal[1] = -gradientY / length;
    normal[2] = 1.0f / length;
}

//! \brief Diffuse light on a surface with the given unit normal, from a light at the top left.
float badgeDiffuse(const float* normal)
{
    return std::max(0.0f, normal[0] * -0.50f + normal[1] * -0.60f + normal[2] * 0.62f);
}

//! \brief Strength of the highlight on a surface with the given unit normal (the same light, seen
//! from the picture): high where the surface faces halfway between the light and the viewer.
float badgeHalfway(const float* normal)
{
    return std::max(0.0f, normal[0] * -0.26f + normal[1] * -0.31f + normal[2] * 0.91f);
}

//! \brief How much lower than its surroundings the relief lies at a point (0 to 1): dirt and shadow collect there.
float badgeCavity(float (*height)(float, float), float x, float y, float reach)
{
    const float around = 0.25f * (height(x + reach, y) + height(x - reach, y) + height(x, y + reach) + height(x, y - reach));
    return badgeClamp((around - height(x, y)) * 0.45f, 0.0f, 1.0f);
}

//! \brief The outer frame (radius above 25.4): blackened iron with a bronze edge line, a bright
//! bronze lip towards the ring, twelve domed bronze rivets and a dark contour.
void badgeFrame(float* colour, float dx, float dy, float radius, float light, float grain)
{
    const float slope = badgeClamp((radius - 28.2f) / 2.8f, -1.0f, 1.0f);
    const float face = std::sqrt(std::max(0.0f, 1 - slope * slope));
    const float value = badgeClamp(0.11f + 0.12f * face + 0.20f * light * slope + 0.022f * grain, 0.05f, 1.0f);
    badgeSet(colour, 255, 214, 172, value);
    if(radius > 29.5f && radius < 30.2f)
        badgeSet(colour, 196, 136, 66, 0.62f + 0.38f * light);
    if(radius < 26.2f)
        badgeSet(colour, 224, 166, 88, 0.72f + 0.38f * light);
    const float degrees = std::atan2(dx, -dy) * HeartHealthRing::RADIANS_TO_DEGREES;
    const float step = std::fmod(degrees + 375.0f, 30.0f);
    const float tangent = (step > 15 ? step - 30 : step) * HeartHealthRing::DEGREES_TO_RADIANS * radius;
    const float rivet = std::sqrt(tangent * tangent + (radius - 28.2f) * (radius - 28.2f));
    if(rivet < 1.35f)
        badgeSet(colour, 190, 132, 70, 0.55f + 0.75f * (1 - rivet / 1.35f) * (0.5f + 0.5f * light) + 0.3f * light);
    else if(rivet < 2.0f)
        badgeMix(colour, 6, 3, 2, 0.6f);
    if(radius > 30.3f)
    {
        colour[0] *= 0.35f;
        colour[1] *= 0.33f;
        colour[2] *= 0.32f;
    }
}

//! \brief The ring channel of the heart badge: six emerald gems, lit or dark obsidian, set
//! between bronze spokes.
void badgeGemRing(float* colour, float dx, float dy, float radius, float light, bool lit)
{
    const float across = (radius - 20.8f) / 4.6f;
    const float dome = std::sin(HeartHealthRing::PI * badgeClamp(across, 0.0f, 1.0f));
    const float inSegment = std::fmod(HeartHealthRing::ringDegrees(dx, dy), HeartHealthRing::SEGMENT_DEGREES);
    if(HeartHealthRing::isSpoke(dx, dy))
    {
        const float offset = std::abs(inSegment < HeartHealthRing::SEGMENT_DEGREES / 2.0f ? inSegment : inSegment - HeartHealthRing::SEGMENT_DEGREES)
            / HeartHealthRing::SPOKE_HALF_DEGREES;
        badgeSet(colour, 226, 168, 92, (0.76f + 0.30f * light) * (0.68f + 0.32f * dome) * (1.08f - 0.30f * offset));
        if(offset > 0.82f)
            badgeMix(colour, 12, 6, 3, 0.55f);
        return;
    }
    const float edge = std::min(inSegment - HeartHealthRing::SPOKE_HALF_DEGREES,
        HeartHealthRing::SEGMENT_DEGREES - HeartHealthRing::SPOKE_HALF_DEGREES - inSegment);
    const float bevel = badgeClamp(edge * HeartHealthRing::DEGREES_TO_RADIANS * radius / 1.3f, 0.0f, 1.0f);
    const float relief = dome * (0.45f + 0.55f * bevel);
    const float shine = std::pow(std::max(0.0f, light), 5.0f) * dome * dome * bevel;
    if(lit)
    {
        const float depth = std::pow(relief, 1.3f);
        colour[0] = 4 + 30 * depth;
        colour[1] = 66 + 142 * depth;
        colour[2] = 40 + 92 * depth;
        badgeMix(colour, 232, 255, 240, 0.75f * shine);
    }
    else
    {
        colour[0] = 22 + 26 * relief;
        colour[1] = 15 + 15 * relief;
        colour[2] = 18 + 17 * relief;
        badgeMix(colour, 120, 100, 96, 0.5f * shine);
    }
}

//! \brief The ring channel of the gold badge: a band of gold beads.
void badgeBeadRing(float* colour, float dx, float dy, float radius, float light)
{
    const float phase = std::fmod(HeartHealthRing::ringDegrees(dx, dy), 15.0f) - 7.5f;
    const float along = phase * HeartHealthRing::DEGREES_TO_RADIANS * radius;
    const float across = radius - 23.1f;
    const float distance = std::sqrt(along * along + across * across) / 2.15f;
    if(distance >= 1.0f)
    {
        badgeSet(colour, 60, 36, 12, 0.6f);
        return;
    }
    const float height = std::sqrt(1 - distance * distance);
    badgeSet(colour, 246, 190, 74, 0.35f + 0.42f * height + 0.34f * light * (1 - height));
    badgeMix(colour, 255, 244, 190, 0.7f * std::pow(std::max(0.0f, light * height), 6.0f));
}

//! \brief The well of the heart badge: dark stone with glowing embers at its foot and the dungeon
//! heart, a lit muscle with raised veins, an inner glow and a wet shine, on top of it. While the
//! heart is under attack a magenta glow lies behind it.
void badgeHeartWell(float* colour, float dx, float dy, float radius, float light, bool underAttack)
{
    const float low = std::max(0.0f, dy / 20.0f);
    colour[0] = 38 - 12 * radius / 20.8f + 74 * low * low;
    colour[1] = 22 - 8 * radius / 20.8f + 26 * low * low;
    colour[2] = 20 - 7 * radius / 20.8f + 6 * low * low;
    if(underAttack)
    {
        const float glow = 0.4f + 0.6f * (radius / 22) * (radius / 22);
        colour[0] += (225 - colour[0]) * glow;
        colour[1] += (35 - colour[1]) * glow;
        colour[2] += (190 - colour[2]) * glow;
    }
    if(radius > 19.4f)
        badgeMix(colour, 4, 2, 2, 0.30f + 0.32f * light);
    const float halo = std::exp(-((dx * dx + (dy + 1) * (dy + 1)) / 150.0f)) * 0.42f;
    badgeMix(colour, 190, 32, 28, halo * (underAttack ? 0.5f : 1.0f));
    if(radius > 19.4f)
        return;
    const float outline = badgeHeartDistance(dx, dy);
    const float shadow = badgeHeartDistance(dx - 1.3f, dy - 2.0f);
    badgeMix(colour, 3, 1, 2, 0.78f * (1.0f - badgeSmoothstep(-1.0f, 3.2f, shadow)));
    const float cover = badgeClamp(0.5f - outline * 2.0f, 0.0f, 1.0f);
    if(cover <= 0.0f)
        return;
    float normal[3];
    badgeNormal(badgeHeartHeight, dx, dy, normal);
    const float depth = std::max(0.0f, -outline);
    const float veins = badgeHeartVeins(dx, dy) * badgeSmoothstep(0.3f, 1.5f, depth);
    const float diffuse = badgeDiffuse(normal);
    const float halfway = badgeHalfway(normal);
    const float grain = badgeFbm(dx * 0.8f + 11.0f, dy * 0.8f);
    const float cavity = badgeCavity(badgeHeartHeight, dx, dy, 1.6f);
    const float occlusion = (0.52f + 0.48f * badgeSmoothstep(0.0f, 3.4f, depth)) * (1.0f - 0.55f * cavity);
    const float pulse = std::exp(-((dx - 0.6f) * (dx - 0.6f) + (dy - 3.0f) * (dy - 3.0f)) / 70.0f);
    float red = 184 - 70 * veins;
    float green = 14 - 6 * veins;
    float blue = 24 - 4 * veins;
    const float mottle = 0.80f + 0.40f * grain;
    const float lit = (0.13f + 1.05f * diffuse) * occlusion * mottle;
    float heart[3] = {red * lit, green * lit, blue * lit};
    heart[0] += 255 * 0.55f * pulse * (1.0f - 0.55f * diffuse) * occlusion;
    heart[1] += 84 * 0.55f * pulse * (1.0f - 0.55f * diffuse) * occlusion;
    heart[2] += 22 * 0.55f * pulse * (1.0f - 0.55f * diffuse) * occlusion;
    const float rim = std::pow(1.0f - normal[2], 2.0f) * badgeClamp(normal[0] * 0.75f + normal[1] * 0.65f + 0.15f, 0.0f, 1.0f);
    heart[0] += 255 * 0.85f * rim;
    heart[1] += 112 * 0.85f * rim;
    heart[2] += 58 * 0.85f * rim;
    const float sharp = std::pow(halfway, 44.0f) * (1.0f - 0.7f * cavity);
    const float broad = std::pow(halfway, 9.0f);
    heart[0] += 255 * (0.95f * sharp + 0.10f * broad);
    heart[1] += 236 * (0.95f * sharp + 0.05f * broad);
    heart[2] += 226 * (0.95f * sharp + 0.05f * broad);
    if(underAttack)
    {
        heart[0] += 40;
        heart[1] += 14;
        heart[2] += 16;
    }
    badgeMix(colour, heart[0], heart[1], heart[2], cover);
}

//! \brief The well of the gold badge: a worn gold coin with a reeded rim, a ring of pearls and a
//! skull struck into a hammered field, lit from the top left.
void badgeCoinWell(float* colour, float dx, float dy, float radius, float light)
{
    badgeSet(colour, 60, 40, 22, 0.45f);
    if(radius > 19.4f)
    {
        badgeMix(colour, 4, 2, 2, 0.30f + 0.32f * light);
        return;
    }
    if(radius > 19.0f)
    {
        badgeSet(colour, 24, 14, 6, 1.0f);
        return;
    }
    float normal[3];
    badgeNormal(badgeCoinHeight, dx, dy, normal);
    const float diffuse = badgeDiffuse(normal);
    const float halfway = badgeHalfway(normal);
    const float cavity = badgeCavity(badgeCoinHeight, dx, dy, 1.4f);
    const float socket = std::min(badgeCircle(dx, dy, -3.5f, -1.6f, 2.6f), badgeCircle(dx, dy, 3.5f, -1.6f, 2.6f));
    const float hollow = 1.0f - badgeSmoothstep(-0.3f, 0.5f, socket);
    const float dirt = badgeFbm(dx * 1.7f + 20.0f, dy * 1.7f);
    const float tone = std::pow(diffuse, 0.85f);
    float gold[3] = {64 + 172 * tone, 36 + 128 * tone, 8 + 40 * tone};
    const float reflection = 0.80f + 0.36f * badgeClamp(0.5f - 0.5f * normal[1] + 0.25f * normal[0], 0.0f, 1.0f);
    gold[0] *= reflection;
    gold[1] *= reflection;
    gold[2] *= reflection;
    const float wear = badgeSmoothstep(0.55f, 0.85f, dirt);
    gold[0] += (80 - gold[0]) * (0.55f * cavity + 0.25f * wear);
    gold[1] += (58 - gold[1]) * (0.55f * cavity + 0.25f * wear);
    gold[2] += (18 - gold[2]) * (0.55f * cavity + 0.25f * wear);
    const float patina = badgeSmoothstep(0.25f, 0.8f, cavity) * badgeSmoothstep(0.45f, 0.8f, dirt);
    gold[0] += (52 - gold[0]) * 0.5f * patina;
    gold[1] += (58 - gold[1]) * 0.5f * patina;
    gold[2] += (22 - gold[2]) * 0.5f * patina;
    const float sharp = std::pow(halfway, 40.0f) * (1.0f - cavity);
    const float broad = std::pow(halfway, 10.0f);
    gold[0] += 255 * (0.85f * sharp + 0.12f * broad);
    gold[1] += 236 * (0.85f * sharp + 0.10f * broad);
    gold[2] += 170 * (0.85f * sharp + 0.06f * broad);
    const float scratchA = 1.0f - badgeSmoothstep(0.0f, 0.22f, std::abs(0.62f * dx + 0.78f * dy - 3.1f));
    const float scratchB = 1.0f - badgeSmoothstep(0.0f, 0.18f, std::abs(0.94f * dx - 0.34f * dy + 6.5f));
    const float scratch = (scratchA * badgeSmoothstep(-6.0f, -3.0f, dx) * (1.0f - badgeSmoothstep(4.0f, 7.0f, dx))
        + scratchB * badgeSmoothstep(-3.0f, 0.0f, dy) * (1.0f - badgeSmoothstep(8.0f, 10.0f, dy))) * 0.32f;
    gold[0] += 200 * scratch;
    gold[1] += 170 * scratch;
    gold[2] += 110 * scratch;
    const float outerShade = 1.0f - 0.45f * badgeSmoothstep(18.3f, 19.0f, radius);
    const float darkness = (1.0f - 0.78f * hollow) * outerShade;
    colour[0] = gold[0] * darkness;
    colour[1] = gold[1] * darkness;
    colour[2] = gold[2] * darkness;
}

//! \brief Draws a 128x128 HUD badge in the look of a forged dungeon medallion: a blackened iron
//! frame with bronze rivets around a ring and a well. The ring of the heart badge (badge 0)
//! shows the health of the dungeon heart as six emerald gems separated by bronze spokes, its
//! well holds a ruby heart and glows magenta while the heart is under attack. The gold badge
//! (badge 1) is a beaded ring around an embossed coin.
void drawBadgePixels(std::vector<unsigned char>& pixels, int badge, float healthFraction, bool underAttack)
{
    const int badgeSize = BADGE_SIZE;
    pixels.resize(badgeSize * badgeSize * 4);
    for(int y = 0; y < badgeSize; ++y)
    {
        for(int x = 0; x < badgeSize; ++x)
        {
            const float dx = (x + 0.5f) * 64 / badgeSize - 32;
            const float dy = (y + 0.5f) * 64 / badgeSize - 32;
            const float radius = std::sqrt(dx * dx + dy * dy);
            const float light = -(dx + dy) / std::max(1.0f, radius * 1.414214f);
            float colour[3] = {0.0f, 0.0f, 0.0f};
            if(radius > 25.4f)
                badgeFrame(colour, dx, dy, radius, light, badgeNoise(x, y));
            else if(radius > 20.8f)
            {
                if(badge == 0)
                    badgeGemRing(colour, dx, dy, radius, light, HeartHealthRing::isRingLit(dx, dy, healthFraction));
                else
                    badgeBeadRing(colour, dx, dy, radius, light);
            }
            else
            {
                // The well is drawn with 3x3 samples per pixel for soft edges
                float sum[3] = {0.0f, 0.0f, 0.0f};
                for(int sampleY = 0; sampleY < 3; ++sampleY)
                {
                    for(int sampleX = 0; sampleX < 3; ++sampleX)
                    {
                        const float sx = dx + (sampleX - 1) * 64.0f / (3 * badgeSize);
                        const float sy = dy + (sampleY - 1) * 64.0f / (3 * badgeSize);
                        const float sampleRadius = std::sqrt(sx * sx + sy * sy);
                        const float sampleLight = -(sx + sy) / std::max(1.0f, sampleRadius * 1.414214f);
                        float sample[3] = {0.0f, 0.0f, 0.0f};
                        if(badge == 0)
                            badgeHeartWell(sample, sx, sy, sampleRadius, sampleLight, underAttack);
                        else
                            badgeCoinWell(sample, sx, sy, sampleRadius, sampleLight);
                        for(int channel = 0; channel < 3; ++channel)
                            sum[channel] += badgeClamp(sample[channel], 0.0f, 255.0f);
                    }
                }
                for(int channel = 0; channel < 3; ++channel)
                    colour[channel] = sum[channel] / 9.0f;
            }
            const int i = (y * badgeSize + x) * 4;
            for(int channel = 0; channel < 3; ++channel)
                pixels[i + channel] = static_cast<unsigned char>(badgeClamp(colour[channel], 0.0f, 255.0f));
            pixels[i + 3] = static_cast<unsigned char>(badgeClamp(31 - radius, 0.0f, 1.0f) * 255);
        }
    }
}

//! \brief Puts a layer (colour 0-255, opacity 0-1) over a colour that already has an opacity.
void navOver(float* colour, float& alpha, float red, float green, float blue, float layerAlpha)
{
    const float total = layerAlpha + alpha * (1.0f - layerAlpha);
    if(total <= 0.0f)
        return;
    colour[0] = (red * layerAlpha + colour[0] * alpha * (1.0f - layerAlpha)) / total;
    colour[1] = (green * layerAlpha + colour[1] * alpha * (1.0f - layerAlpha)) / total;
    colour[2] = (blue * layerAlpha + colour[2] * alpha * (1.0f - layerAlpha)) / total;
    alpha = total;
}

//! \brief Averages the samples of one pixel (colour weighted by opacity) into 8 bit RGBA.
void navStore(unsigned char* pixel, const float* sum, float alphaSum, int samples)
{
    if(alphaSum <= 0.0f)
    {
        pixel[0] = pixel[1] = pixel[2] = pixel[3] = 0;
        return;
    }
    for(int channel = 0; channel < 3; ++channel)
        pixel[channel] = static_cast<unsigned char>(badgeClamp(sum[channel] / alphaSum, 0.0f, 255.0f));
    pixel[3] = static_cast<unsigned char>(badgeClamp(alphaSum / samples, 0.0f, 1.0f) * 255.0f);
}

const float NAV_DEGREES_TO_RADIANS = 0.0174533f;
const float NAV_RADIANS_TO_DEGREES = 57.29578f;
const float NAV_SQRT_TWO = 1.414214f;

//! \brief Direction of the light (from the top left) and of the half vector for the highlight.
const float NAV_LIGHT_DIRECTION[3] = {-0.50f, -0.60f, 0.62f};
const float NAV_HALFWAY_DIRECTION[3] = {-0.26f, -0.31f, 0.91f};

//! \brief Diffuse lighting of a unit normal from the top left.
float navDiffuse(const float* normal)
{
    return std::max(0.0f, normal[0] * NAV_LIGHT_DIRECTION[0] + normal[1] * NAV_LIGHT_DIRECTION[1]
        + normal[2] * NAV_LIGHT_DIRECTION[2]);
}

//! \brief Specular term of a unit normal (cosine of the angle to the half vector).
float navHalfway(const float* normal)
{
    return std::max(0.0f, normal[0] * NAV_HALFWAY_DIRECTION[0] + normal[1] * NAV_HALFWAY_DIRECTION[1]
        + normal[2] * NAV_HALFWAY_DIRECTION[2]);
}

//! \brief Draws a domed bronze rivet at an offset from its centre: the dome inside the radius and
//! a dark ring around it up to the outer radius.
void navRivet(float* colour, float rivetX, float rivetY, float domeRadius, float outerRadius)
{
    const float rivet = std::sqrt(rivetX * rivetX + rivetY * rivetY);
    if(rivet < domeRadius)
    {
        const float height = std::sqrt(std::max(0.0f, 1.0f - (rivet / domeRadius) * (rivet / domeRadius)));
        const float normal[3] = {rivetX / domeRadius, rivetY / domeRadius, height};
        badgeSet(colour, 200.0f, 140.0f, 72.0f, 0.34f + 0.92f * navDiffuse(normal));
        badgeMix(colour, 255.0f, 236.0f, 190.0f, 0.85f * std::pow(navHalfway(normal), 18.0f));
    }
    else if(rivet < outerRadius)
        badgeMix(colour, 6.0f, 3.0f, 2.0f, 0.65f);
}

//! \brief Forged metal lit from the top left: the colour runs from dark to bright with the light
//! on the normal, with a hard glint. The occlusion darkens crevices.
void navMetal(float* colour, const float* dark, const float* bright, const float* normal, float occlusion)
{
    const float diffuse = navDiffuse(normal);
    const float halfway = navHalfway(normal);
    const float tone = std::pow(std::min(1.0f, diffuse * 1.15f), 0.85f);
    const float reflection = 0.80f + 0.36f * badgeClamp(0.5f - 0.5f * normal[1] + 0.25f * normal[0], 0.0f, 1.0f);
    const float sharp = std::pow(halfway, 40.0f);
    const float broad = std::pow(halfway, 10.0f);
    for(int channel = 0; channel < 3; ++channel)
        colour[channel] = (dark[channel] + (bright[channel] - dark[channel]) * tone) * reflection * occlusion;
    colour[0] += 255.0f * (0.85f * sharp + 0.12f * broad);
    colour[1] += 236.0f * (0.85f * sharp + 0.10f * broad);
    colour[2] += 170.0f * (0.85f * sharp + 0.06f * broad);
}

const float NAV_GOLD_DARK[3] = {70.0f, 38.0f, 10.0f};
const float NAV_GOLD_BRIGHT[3] = {255.0f, 208.0f, 96.0f};
const float NAV_BRONZE_DARK[3] = {50.0f, 26.0f, 8.0f};
const float NAV_BRONZE_BRIGHT[3] = {226.0f, 150.0f, 66.0f};
const float NAV_STEEL_DARK[3] = {14.0f, 14.0f, 22.0f};
const float NAV_STEEL_BRIGHT[3] = {150.0f, 138.0f, 142.0f};

const int MINIMAP_RIM_SIZE = 384;
const float MINIMAP_RIM_RADIUS = 88.0f;
const int MINIMAP_NORTH_SIZE = 64;
const float MINIMAP_NORTH_RADIUS = 8.5f;

//! \brief One point of the minimap frame in map units from the centre of the map (88 is the outer
//! edge): a forged iron ring with a bronze edge line, sixteen bronze rivets and a bright bronze
//! lip. Inside the ring lies a translucent warm stone haze that darkens towards the ring and
//! below the ring's upper left edge, so the black of unexplored ground reads as dark stone.
void navRimPoint(float* colour, float& alpha, float dx, float dy, int x, int y)
{
    const float radius = std::sqrt(dx * dx + dy * dy);
    const float light = -(dx + dy) / std::max(1.0f, radius * NAV_SQRT_TWO);
    colour[0] = colour[1] = colour[2] = 0.0f;
    alpha = 0.0f;
    if(radius > MINIMAP_RIM_RADIUS)
        return;
    if(radius > 79.6f)
    {
        alpha = 1.0f;
        const float slope = badgeClamp((radius - 83.7f) / 2.1f, -1.0f, 1.0f);
        const float face = std::sqrt(std::max(0.0f, 1.0f - slope * slope));
        const float mottle = badgeFbm(dx * 0.45f + 30.0f, dy * 0.45f);
        const float value = badgeClamp((0.075f + 0.10f * face + 0.20f * light * slope + 0.022f * badgeNoise(x, y))
            * (0.82f + 0.36f * mottle), 0.04f, 1.0f);
        badgeSet(colour, 255.0f, 214.0f, 172.0f, value);
        if(radius > 85.8f)
            badgeSet(colour, 196.0f, 136.0f, 66.0f, 0.62f + 0.38f * light);
        if(radius > 87.2f)
            badgeSet(colour, 12.0f, 8.0f, 6.0f, 1.0f);
        if(radius < 81.6f)
            badgeSet(colour, 224.0f, 166.0f, 88.0f, 0.72f + 0.38f * light);
        if(radius < 80.2f)
            badgeSet(colour, 10.0f, 6.0f, 4.0f, 1.0f);
        // Sixteen domed rivets
        const float degrees = std::atan2(dx, -dy) * NAV_RADIANS_TO_DEGREES;
        const float index = std::floor((degrees - 11.25f) / 22.5f + 0.5f);
        const float angle = (index * 22.5f + 11.25f) * NAV_DEGREES_TO_RADIANS;
        navRivet(colour, dx - 83.7f * std::sin(angle), dy + 83.7f * std::cos(angle), 1.7f, 2.4f);
        return;
    }
    const float stone = badgeFbm(dx * 0.30f + 40.0f, dy * 0.30f);
    navOver(colour, alpha, 132.0f, 104.0f, 72.0f, 0.13f + 0.09f * stone);
    const float vignette = badgeSmoothstep(46.0f, 79.6f, radius);
    navOver(colour, alpha, 10.0f, 6.0f, 4.0f, 0.66f * vignette * std::sqrt(vignette));
    const float reach = 3.5f + 5.5f * std::max(0.0f, light + 0.15f);
    navOver(colour, alpha, 2.0f, 1.0f, 1.0f, 0.55f * std::exp(-(79.6f - radius) / reach));
}

//! \brief Draws the frame of the minimap into a square texture: the circle touches its edges.
void drawMiniMapRimPixels(std::vector<unsigned char>& pixels)
{
    const int size = MINIMAP_RIM_SIZE;
    pixels.resize(size * size * 4);
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            float sum[3] = {0.0f, 0.0f, 0.0f};
            float alphaSum = 0.0f;
            for(int sampleY = 0; sampleY < 2; ++sampleY)
            {
                for(int sampleX = 0; sampleX < 2; ++sampleX)
                {
                    const float dx = (x + (sampleX + 0.5f) * 0.5f) * 2.0f * MINIMAP_RIM_RADIUS / size - MINIMAP_RIM_RADIUS;
                    const float dy = (y + (sampleY + 0.5f) * 0.5f) * 2.0f * MINIMAP_RIM_RADIUS / size - MINIMAP_RIM_RADIUS;
                    float colour[3];
                    float alpha;
                    navRimPoint(colour, alpha, dx, dy, x, y);
                    for(int channel = 0; channel < 3; ++channel)
                        sum[channel] += colour[channel] * alpha;
                    alphaSum += alpha;
                }
            }
            navStore(&pixels[(y * size + x) * 4], sum, alphaSum, 4);
        }
    }
}

//! \brief Outline of the letter N of the compass marker. Negative on the letter.
float navLetterDistance(float x, float y)
{
    float d = badgeTaper(x, y, -2.4f, -3.6f, -2.4f, 3.6f, 0.75f, 0.75f);
    d = std::min(d, badgeTaper(x, y, 2.4f, -3.6f, 2.4f, 3.6f, 0.75f, 0.75f));
    return std::min(d, badgeTaper(x, y, -2.4f, -3.6f, 2.4f, 3.6f, 0.75f, 0.75f));
}

float navLetterHeight(float x, float y)
{
    const float distance = navLetterDistance(x, y);
    return distance < 0.0f ? 1.5f * badgeRound(-distance, 0.75f) : 0.0f;
}

//! \brief One point of the compass marker in units from its centre: a round bronze boss with a
//! dark stone well and a raised gold N. The rim is 8.5 units wide.
void navNorthPoint(float* colour, float& alpha, float x, float y)
{
    const float radius = std::sqrt(x * x + y * y);
    const float light = -(x + y) / std::max(1.0f, radius * NAV_SQRT_TWO);
    colour[0] = colour[1] = colour[2] = 0.0f;
    alpha = 0.0f;
    if(radius > MINIMAP_NORTH_RADIUS)
    {
        const float shadow = badgeCircle(x, y, 0.7f, 1.0f, MINIMAP_NORTH_RADIUS);
        navOver(colour, alpha, 3.0f, 2.0f, 2.0f, 0.55f * (1.0f - badgeSmoothstep(-0.3f, 1.6f, shadow)));
        return;
    }
    alpha = 1.0f;
    if(radius > 5.9f)
    {
        const float across = badgeClamp((radius - 7.0f) / 1.0f, -1.0f, 1.0f);
        const float height = std::sqrt(std::max(0.0f, 1.0f - across * across));
        const float tilt = 0.9f * across;
        const float normal[3] = {tilt * x / radius, tilt * y / radius, std::sqrt(1.0f - tilt * tilt)};
        navMetal(colour, NAV_BRONZE_DARK, NAV_BRONZE_BRIGHT, normal, 0.72f + 0.28f * height);
        if(radius > 8.0f)
            badgeMix(colour, 8.0f, 4.0f, 2.0f, 0.68f);
        if(radius < 6.3f)
            badgeMix(colour, 8.0f, 4.0f, 2.0f, 0.68f);
        return;
    }
    const float low = std::max(0.0f, y / 6.0f);
    badgeSet(colour, 255.0f, 230.0f, 214.0f, (0.13f - 0.045f * radius / 5.9f) + 0.16f * low * low);
    badgeMix(colour, 3.0f, 2.0f, 2.0f, 0.55f * badgeSmoothstep(3.6f, 5.9f, radius) * (0.5f + 0.5f * light));
    const float shadow = navLetterDistance(x - 0.5f, y - 0.8f);
    badgeMix(colour, 2.0f, 1.0f, 1.0f, 0.75f * (1.0f - badgeSmoothstep(-0.2f, 0.9f, shadow)));
    const float letter = navLetterDistance(x, y);
    if(letter > 0.0f)
        return;
    float normal[3];
    badgeNormal(navLetterHeight, x, y, normal);
    float gold[3];
    navMetal(gold, NAV_GOLD_DARK, NAV_GOLD_BRIGHT, normal, 0.85f + 0.15f * badgeSmoothstep(0.0f, 0.7f, -letter));
    badgeMix(colour, gold[0], gold[1], gold[2], 1.0f);
}

void drawMiniMapNorthPixels(std::vector<unsigned char>& pixels)
{
    const int size = MINIMAP_NORTH_SIZE;
    pixels.resize(size * size * 4);
    const int samples = 3;
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            float sum[3] = {0.0f, 0.0f, 0.0f};
            float alphaSum = 0.0f;
            for(int sampleY = 0; sampleY < samples; ++sampleY)
            {
                for(int sampleX = 0; sampleX < samples; ++sampleX)
                {
                    const float px = ((x + (sampleX + 0.5f) / samples) / size - 0.5f) * 2.0f * 10.0f;
                    const float py = ((y + (sampleY + 0.5f) / samples) / size - 0.5f) * 2.0f * 10.0f;
                    float colour[3];
                    float alpha;
                    navNorthPoint(colour, alpha, px, py);
                    for(int channel = 0; channel < 3; ++channel)
                        sum[channel] += colour[channel] * alpha;
                    alphaSum += alpha;
                }
            }
            navStore(&pixels[(y * size + x) * 4], sum, alphaSum, samples * samples);
        }
    }
}

const int CORNER_PLATE_SIZE = 128;
const float CORNER_PLATE_UNITS = 44.0f;
const float CORNER_MEDALLION = 13.4f;

//! \brief Depth inside a corner plate in corner units (44 square, the corner of the screen at the
//! origin). The plate is a square with a rounded corner whose far side is cut out by the map circle.
float navPlateDepth(float u, float v)
{
    const float curve = std::sqrt((88.0f - u) * (88.0f - u) + (88.0f - v) * (88.0f - v)) - 88.0f;
    return std::min(-badgeBox(u, v, 22.0f, 22.0f, 22.0f, 22.0f, 2.6f), curve);
}

//! \brief One point of a corner plate. State 0 is the resting plate, 1 the hovered plate with
//! glowing embers in the well and a brighter edge, 2 the pressed plate whose medallion is sunk in.
//! The plate is blackened iron with a bronze edge line and bevel, two bronze rivets and a bronze
//! medallion around a dark stone well. flipX and flipY turn corner coordinates into screen ones.
void navPlatePoint(float* colour, float& alpha, float u, float v, float flipX, float flipY, int state, int x, int y)
{
    colour[0] = colour[1] = colour[2] = 0.0f;
    alpha = 0.0f;
    const float depth = navPlateDepth(u, v);
    if(depth <= 0.0f)
        return;
    alpha = 1.0f;
    const float step = 0.3f;
    float gradientX = flipX * (navPlateDepth(u + step, v) - navPlateDepth(u - step, v));
    float gradientY = flipY * (navPlateDepth(u, v + step) - navPlateDepth(u, v - step));
    const float length = std::max(0.001f, std::sqrt(gradientX * gradientX + gradientY * gradientY));
    gradientX /= length;
    gradientY /= length;
    const float facing = 0.5f * gradientX + 0.6f * gradientY;
    const float bevel = badgeClamp((3.9f - depth) / 2.2f, 0.0f, 1.0f);
    const float tilt = 0.9f * bevel;
    const float lit = facing * tilt + 0.62f * std::sqrt(1.0f - tilt * tilt);
    const float mottle = badgeFbm(u * 0.8f + 3.0f, v * 0.8f);
    const float value = badgeClamp(0.02f + 0.30f * lit + 0.022f * badgeNoise(x, y) + 0.05f * (mottle - 0.5f), 0.04f, 1.0f);
    badgeSet(colour, 255.0f, 214.0f, 172.0f, value);
    if(depth < 1.75f)
        badgeSet(colour, 196.0f, 136.0f, 66.0f, badgeClamp((0.62f + 0.64f * facing) * (state == 1 ? 1.3f : 1.0f), 0.2f, 1.3f));
    if(depth < 0.55f)
        badgeMix(colour, 8.0f, 5.0f, 4.0f, 0.68f);
    // Two domed rivets on the outer arms of the plate
    for(int rivetIndex = 0; rivetIndex < 2; ++rivetIndex)
    {
        const float rivetU = rivetIndex == 0 ? 39.0f : 5.2f;
        const float rivetV = rivetIndex == 0 ? 5.2f : 39.0f;
        navRivet(colour, flipX * (u - rivetU), flipY * (v - rivetV), 1.6f, 2.3f);
    }
    // The medallion: a bronze bezel around a dark well
    const float medallionX = flipX * (u - CORNER_MEDALLION);
    const float medallionY = flipY * (v - CORNER_MEDALLION);
    const float radius = std::sqrt(medallionX * medallionX + medallionY * medallionY);
    const float direction = state == 2 ? -1.0f : 1.0f;
    const float mediumLight = -(medallionX + medallionY) / std::max(1.0f, radius * NAV_SQRT_TWO) * direction;
    if(state == 1 && radius > 11.8f)
        badgeMix(colour, 255.0f, 150.0f, 50.0f, 0.45f * std::exp(-(radius - 11.8f) / 1.5f));
    if(radius > 11.8f)
        return;
    if(radius > 9.5f)
    {
        const float across = badgeClamp((radius - 10.35f) / 0.85f, -1.0f, 1.0f);
        const float height = std::sqrt(std::max(0.0f, 1.0f - across * across));
        const float bezelTilt = 0.9f * across * direction;
        const float normal[3] = {bezelTilt * medallionX / radius, bezelTilt * medallionY / radius,
            std::sqrt(1.0f - bezelTilt * bezelTilt)};
        navMetal(colour, state == 1 ? NAV_GOLD_DARK : NAV_BRONZE_DARK, state == 1 ? NAV_GOLD_BRIGHT : NAV_BRONZE_BRIGHT,
            normal, (0.7f + 0.3f * height) * (state == 2 ? 0.75f : 1.0f));
        if(radius > 11.3f)
            badgeMix(colour, 8.0f, 4.0f, 3.0f, 0.7f);
        if(radius < 9.9f)
            badgeMix(colour, 8.0f, 4.0f, 3.0f, 0.7f);
        return;
    }
    const float low = std::max(0.0f, medallionY / 9.5f);
    badgeSet(colour, 255.0f, 230.0f, 214.0f, 0.15f - 0.05f * radius / 9.5f + 0.20f * low * low);
    if(state == 1)
    {
        const float ember = 0.35f + 0.65f * std::pow(1.0f - radius / 9.5f, 1.2f);
        colour[0] += 250.0f * ember * (0.5f + 0.5f * low);
        colour[1] += 96.0f * ember * (0.5f + 0.5f * low);
        colour[2] += 16.0f * ember * (0.5f + 0.5f * low);
    }
    const float wall = badgeSmoothstep(6.8f, 9.5f, radius);
    badgeMix(colour, 3.0f, 2.0f, 2.0f, (state == 2 ? 0.8f : 0.55f) * wall * (0.5f + 0.5f * mediumLight));
    if(state == 2)
        badgeMix(colour, 3.0f, 2.0f, 2.0f, 0.25f);
}

//! \brief Draws a 128x128 plate for the given screen corner (0 top left, 1 top right, 2 bottom
//! left, 3 bottom right) with 3x3 samples per pixel.
void drawCornerPlatePixels(std::vector<unsigned char>& pixels, int corner, int state)
{
    const int size = CORNER_PLATE_SIZE;
    const int samples = 3;
    pixels.resize(size * size * 4);
    const float flipX = (corner & 1) ? -1.0f : 1.0f;
    const float flipY = (corner & 2) ? -1.0f : 1.0f;
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            float sum[3] = {0.0f, 0.0f, 0.0f};
            float alphaSum = 0.0f;
            for(int sampleY = 0; sampleY < samples; ++sampleY)
            {
                for(int sampleX = 0; sampleX < samples; ++sampleX)
                {
                    const float screenX = (x + (sampleX + 0.5f) / samples) * CORNER_PLATE_UNITS / size;
                    const float screenY = (y + (sampleY + 0.5f) / samples) * CORNER_PLATE_UNITS / size;
                    const float u = (corner & 1) ? CORNER_PLATE_UNITS - screenX : screenX;
                    const float v = (corner & 2) ? CORNER_PLATE_UNITS - screenY : screenY;
                    float colour[3];
                    float alpha;
                    navPlatePoint(colour, alpha, u, v, flipX, flipY, state, x, y);
                    for(int channel = 0; channel < 3; ++channel)
                        sum[channel] += badgeClamp(colour[channel], 0.0f, 255.0f) * alpha;
                    alphaSum += alpha;
                }
            }
            navStore(&pixels[(y * size + x) * 4], sum, alphaSum, samples * samples);
        }
    }
}

const int NAV_ICON_SIZE = 64;
const int NAV_ICON_HELP = 0;
const int NAV_ICON_SELL = 1;
const int NAV_ICON_OPTIONS = 2;
const int NAV_ICON_ZOOM = 3;

//! \brief Relief of an embossed symbol: a rounded ridge inside the outline of the symbol.
float navRelief(float distance)
{
    return distance < 0.0f ? 4.0f * badgeRound(-distance, 3.2f) : 0.0f;
}

//! \brief Unit normal of the relief of a symbol given by its outline.
void navIconNormal(float (*distance)(float, float), float x, float y, float* normal)
{
    const float step = 0.35f;
    const float gradientX = (navRelief(distance(x + step, y)) - navRelief(distance(x - step, y))) / (2.0f * step);
    const float gradientY = (navRelief(distance(x, y + step)) - navRelief(distance(x, y - step))) / (2.0f * step);
    const float length = std::sqrt(gradientX * gradientX + gradientY * gradientY + 1.0f);
    normal[0] = -gradientX / length;
    normal[1] = -gradientY / length;
    normal[2] = 1.0f / length;
}

//! \brief Outline of the question mark. Negative on the symbol.
float navHelpDistance(float x, float y)
{
    float d = badgeCircle(x, y, 0.2f, 19.5f, 3.7f);
    float previousX = 0.0f;
    float previousY = 0.0f;
    const int steps = 14;
    for(int step = 0; step <= steps; ++step)
    {
        const float angle = (-200.0f + 280.0f * step / steps) * NAV_DEGREES_TO_RADIANS;
        const float pointX = 12.0f * std::cos(angle);
        const float pointY = -8.0f + 12.0f * std::sin(angle);
        if(step > 0)
            d = std::min(d, badgeTaper(x, y, previousX, previousY, pointX, pointY, 3.3f, 3.3f));
        previousX = pointX;
        previousY = pointY;
    }
    return std::min(d, badgeTaper(x, y, previousX, previousY, 0.2f, 8.6f, 3.3f, 3.3f));
}

//! \brief Outline of the fuse of the bomb. Negative on the rope.
float navFuseDistance(float x, float y)
{
    float d = badgeTaper(x, y, 6.5f, -13.5f, 9.0f, -18.0f, 1.5f, 1.5f);
    d = std::min(d, badgeTaper(x, y, 9.0f, -18.0f, 14.0f, -21.0f, 1.5f, 1.5f));
    d = std::min(d, badgeTaper(x, y, 14.0f, -21.0f, 19.0f, -19.0f, 1.5f, 1.5f));
    return std::min(d, badgeTaper(x, y, 19.0f, -19.0f, 20.5f, -14.0f, 1.5f, 1.5f));
}

//! \brief Outline of the spark at the end of the fuse: a bright core with four rays.
float navSparkDistance(float x, float y)
{
    float d = badgeCircle(x, y, 20.5f, -14.0f, 2.0f);
    d = std::min(d, badgeTaper(x, y, 16.5f, -14.0f, 24.5f, -14.0f, 0.5f, 0.5f));
    d = std::min(d, badgeTaper(x, y, 20.5f, -19.0f, 20.5f, -9.0f, 0.5f, 0.5f));
    d = std::min(d, badgeTaper(x, y, 17.0f, -17.5f, 24.0f, -10.5f, 0.4f, 0.4f));
    return std::min(d, badgeTaper(x, y, 24.0f, -17.5f, 17.0f, -10.5f, 0.4f, 0.4f));
}

float navBombBodyDistance(float x, float y)
{
    return badgeCircle(x, y, -5.0f, 4.5f, 17.0f);
}

float navBombNeckDistance(float x, float y)
{
    return badgeTaper(x, y, 1.0f, -8.0f, 6.5f, -13.5f, 6.5f, 5.0f);
}

float navBombDistance(float x, float y)
{
    return std::min(badgeSmoothMin(navBombBodyDistance(x, y), navBombNeckDistance(x, y), 2.0f),
        std::min(navFuseDistance(x, y), navSparkDistance(x, y)));
}

//! \brief Outline of the gear: eight teeth, a hub hole and six recessed dots.
float navGearDistance(float x, float y)
{
    const float radius = std::sqrt(x * x + y * y);
    const float tooth = badgeSmoothstep(0.1f, 0.5f, std::cos(8.0f * std::atan2(y, x)));
    float d = radius - (16.5f + 5.5f * tooth);
    d = std::max(d, 6.6f - radius);
    for(int dot = 0; dot < 6; ++dot)
    {
        const float angle = (dot * 60.0f + 30.0f) * NAV_DEGREES_TO_RADIANS;
        d = std::max(d, 1.7f - badgeCircle(x, y, 12.4f * std::cos(angle), 12.4f * std::sin(angle), 0.0f));
    }
    return d;
}

float navLensDistance(float x, float y)
{
    return badgeCircle(x, y, -7.0f, -7.0f, 16.2f);
}

float navHandleDistance(float x, float y)
{
    return std::min(badgeTaper(x, y, 4.5f, 4.5f, 20.0f, 20.0f, 4.2f, 3.6f), badgeTaper(x, y, 3.6f, 3.6f, 8.0f, 8.0f, 5.6f, 5.6f));
}

//! \brief Outline of the magnifier (frame and handle). Negative on the symbol.
float navMagnifierDistance(float x, float y)
{
    return std::min(navLensDistance(x, y), navHandleDistance(x, y));
}

//! \brief Colour and opacity of one point of a symbol: the metal of the given palette, embossed
//! from the outline, over a soft drop shadow.
void navMetalSymbol(float* colour, float& alpha, float (*distance)(float, float),
        const float* dark, const float* bright, float x, float y)
{
    const float outline = distance(x, y);
    colour[0] = colour[1] = colour[2] = 0.0f;
    alpha = 0.0f;
    if(outline >= 0.0f)
    {
        const float shadow = distance(x - 1.4f, y - 1.8f);
        navOver(colour, alpha, 4.0f, 2.0f, 2.0f, 0.62f * (1.0f - badgeSmoothstep(-0.5f, 2.2f, shadow)));
        return;
    }
    float normal[3];
    navIconNormal(distance, x, y, normal);
    navMetal(colour, dark, bright, normal, 0.62f + 0.38f * badgeSmoothstep(0.0f, 1.4f, -outline));
    alpha = 1.0f;
}

//! \brief One point of the bomb: a steel sphere with a bronze cap, a rope fuse and a glowing spark.
void navBombPoint(float* colour, float& alpha, float x, float y)
{
    const float body = navBombBodyDistance(x, y);
    const float neck = navBombNeckDistance(x, y);
    const float fuse = navFuseDistance(x, y);
    const float spark = navSparkDistance(x, y);
    colour[0] = colour[1] = colour[2] = 0.0f;
    alpha = 0.0f;
    const float outline = navBombDistance(x, y);
    if(outline >= 0.0f)
    {
        const float shadow = navBombDistance(x - 1.4f, y - 1.8f);
        navOver(colour, alpha, 4.0f, 2.0f, 2.0f, 0.62f * (1.0f - badgeSmoothstep(-0.5f, 2.2f, shadow)));
        navOver(colour, alpha, 255.0f, 140.0f, 30.0f, 0.55f * (1.0f - badgeSmoothstep(0.0f, 4.5f, spark)));
        return;
    }
    alpha = 1.0f;
    if(spark < 0.0f)
    {
        const float core = badgeSmoothstep(-2.0f, 0.0f, spark);
        colour[0] = 255.0f;
        colour[1] = 244.0f - 110.0f * core;
        colour[2] = 190.0f - 160.0f * core;
        return;
    }
    float normal[3];
    if(body < neck - 1.0f && body < fuse)
    {
        const float sphereX = (x + 5.0f) / 17.0f;
        const float sphereY = (y - 4.5f) / 17.0f;
        normal[0] = sphereX;
        normal[1] = sphereY;
        normal[2] = std::sqrt(std::max(0.0f, 1.0f - sphereX * sphereX - sphereY * sphereY));
        navMetal(colour, NAV_STEEL_DARK, NAV_STEEL_BRIGHT, normal, 0.85f + 0.15f * badgeSmoothstep(0.0f, 1.0f, -body));
        badgeMix(colour, 3.0f, 2.0f, 3.0f, 0.75f * badgeSmoothstep(0.55f, 1.0f, std::sqrt(sphereX * sphereX + sphereY * sphereY)));
        return;
    }
    navIconNormal(navBombDistance, x, y, normal);
    if(fuse < neck)
    {
        const float rope = 0.5f + 0.5f * std::sin((x + y) * 2.4f);
        navMetal(colour, NAV_BRONZE_DARK, NAV_BRONZE_BRIGHT, normal, 0.55f + 0.30f * rope);
        badgeMix(colour, 120.0f, 100.0f, 70.0f, 0.35f);
    }
    else
        navMetal(colour, NAV_BRONZE_DARK, NAV_BRONZE_BRIGHT, normal, 0.62f + 0.38f * badgeSmoothstep(0.0f, 1.4f, -neck));
}

//! \brief One point of the magnifier: a gold frame and a bronze grip around a dark glass with a glint.
void navMagnifierPoint(float* colour, float& alpha, float x, float y)
{
    const float lens = navLensDistance(x, y);
    const float glassX = x + 7.0f;
    const float glassY = y + 7.0f;
    const float glassRadius = std::sqrt(glassX * glassX + glassY * glassY);
    if(lens < 0.0f && glassRadius < 11.4f)
    {
        alpha = 1.0f;
        const float depth = glassRadius / 11.4f;
        colour[0] = 14.0f + 26.0f * (1.0f - depth);
        colour[1] = 44.0f + 52.0f * (1.0f - depth);
        colour[2] = 52.0f + 48.0f * (1.0f - depth);
        const float towards = -(glassX + glassY) / std::max(1.0f, glassRadius * NAV_SQRT_TWO);
        const float shade = badgeSmoothstep(0.7f, 1.0f, depth) * (0.5f + 0.5f * towards);
        badgeMix(colour, 2.0f, 6.0f, 8.0f, 0.75f * shade);
        const float streak = std::exp(-((glassRadius - 7.6f) / 1.1f) * ((glassRadius - 7.6f) / 1.1f)) * badgeSmoothstep(0.6f, 0.95f, towards);
        badgeMix(colour, 214.0f, 244.0f, 250.0f, 0.78f * streak);
        const float glint = std::exp(-((x + 4.0f) * (x + 4.0f) + (y + 2.0f) * (y + 2.0f)) / 3.0f);
        badgeMix(colour, 230.0f, 252.0f, 255.0f, 0.55f * glint);
        return;
    }
    const float handle = navHandleDistance(x, y);
    if(handle >= 0.0f || lens < 0.0f)
    {
        navMetalSymbol(colour, alpha, navMagnifierDistance, NAV_GOLD_DARK, NAV_GOLD_BRIGHT, x, y);
        return;
    }
    float normal[3];
    navIconNormal(navMagnifierDistance, x, y, normal);
    const float along = (x + y) * 0.7071f;
    const bool band = std::abs(std::fmod(along, 3.6f) - 1.8f) > 1.3f && handle < -0.2f && along > 8.2f;
    const bool collar = badgeTaper(x, y, 3.6f, 3.6f, 8.0f, 8.0f, 5.6f, 5.6f) < 0.0f;
    if(collar)
        navMetal(colour, NAV_GOLD_DARK, NAV_GOLD_BRIGHT, normal, 0.7f + 0.3f * badgeSmoothstep(0.0f, 1.4f, -handle));
    else
        navMetal(colour, NAV_BRONZE_DARK, NAV_BRONZE_BRIGHT, normal, (band ? 0.55f : 0.85f) * (0.62f + 0.38f * badgeSmoothstep(0.0f, 1.4f, -handle)));
    alpha = 1.0f;
}

//! \brief Draws a 64x64 embossed symbol of the corner plates with 3x3 samples per pixel.
void drawNavigationSymbolPixels(std::vector<unsigned char>& pixels, int symbol)
{
    const int size = NAV_ICON_SIZE;
    const int samples = 3;
    pixels.resize(size * size * 4);
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            float sum[3] = {0.0f, 0.0f, 0.0f};
            float alphaSum = 0.0f;
            for(int sampleY = 0; sampleY < samples; ++sampleY)
            {
                for(int sampleX = 0; sampleX < samples; ++sampleX)
                {
                    // The symbols are drawn in a 64 unit square around their centre and enlarged a little
                    const float zoom = 1.18f;
                    const float shift = symbol == NAV_ICON_SELL ? 3.0f : 0.0f;
                    const float px = ((x + (sampleX + 0.5f) / samples) - size * 0.5f) / zoom + shift;
                    const float py = ((y + (sampleY + 0.5f) / samples) - size * 0.5f) / zoom;
                    float colour[3];
                    float alpha;
                    if(symbol == NAV_ICON_HELP)
                        navMetalSymbol(colour, alpha, navHelpDistance, NAV_GOLD_DARK, NAV_GOLD_BRIGHT, px, py);
                    else if(symbol == NAV_ICON_SELL)
                        navBombPoint(colour, alpha, px, py);
                    else if(symbol == NAV_ICON_OPTIONS)
                        navMetalSymbol(colour, alpha, navGearDistance, NAV_GOLD_DARK, NAV_GOLD_BRIGHT, px, py);
                    else
                        navMagnifierPoint(colour, alpha, px, py);
                    for(int channel = 0; channel < 3; ++channel)
                        sum[channel] += badgeClamp(colour[channel], 0.0f, 255.0f) * alpha;
                    alphaSum += alpha;
                }
            }
            navStore(&pixels[(y * size + x) * 4], sum, alphaSum, samples * samples);
        }
    }
}

//! \brief Creates a texture and an image of the same content under OpenDungeonsIcons/.
void createNavigationImage(const std::string& name, const std::vector<unsigned char>& pixels, int size)
{
    CEGUI::Texture& texture = CEGUI::System::getSingleton().getRenderer()->createTexture(name);
    texture.loadFromMemory(pixels.data(), CEGUI::Sizef(size, size), CEGUI::Texture::PF_RGBA);
    CEGUI::BasicImage& image = static_cast<CEGUI::BasicImage&>(CEGUI::ImageManager::getSingleton().create(
        "BasicImage", "OpenDungeonsIcons/" + name));
    image.setTexture(&texture);
    image.setArea(CEGUI::Rectf(0, 0, size, size));
}

//! \brief Copies one square of the painted runtime atlas into RGBA bytes for an existing GUI image.
//! \param pixels Receives the square's RGBA bytes.
//! \param sourceX Left source pixel in the atlas.
//! \param sourceY Top source pixel in the atlas.
//! \param size Side length in source pixels.
void copyPaintedNavigationPixels(std::vector<unsigned char>& pixels, int sourceX, int sourceY, int size)
{
    pixels.resize(size * size * 4);
    for(int y = 0; y < size; ++y)
    {
        for(int x = 0; x < size; ++x)
        {
            const Ogre::ColourValue colour = paintedNavigationAtlas.getColourAt(sourceX + x, sourceY + y, 0);
            const int offset = (y * size + x) * 4;
            pixels[offset] = static_cast<unsigned char>(badgeClamp(colour.r * BYTE_COLOUR_MAX, 0.0f, BYTE_COLOUR_MAX));
            pixels[offset + 1] = static_cast<unsigned char>(badgeClamp(colour.g * BYTE_COLOUR_MAX, 0.0f, BYTE_COLOUR_MAX));
            pixels[offset + 2] = static_cast<unsigned char>(badgeClamp(colour.b * BYTE_COLOUR_MAX, 0.0f, BYTE_COLOUR_MAX));
            pixels[offset + 3] = static_cast<unsigned char>(badgeClamp(colour.a * BYTE_COLOUR_MAX, 0.0f, BYTE_COLOUR_MAX));
        }
    }
}

//! \brief Places the painted badge around the existing health-ring pixels and attack-colour difference.
//! \param pixels Existing 128-pixel procedural badge; replaced with its painted 256-pixel composition.
//! \param badge Zero selects the changing heart badge; one selects the static gold badge.
//! \param underAttack Retains the existing attack-colour change over the painted heart.
void applyPaintedBadgePixels(std::vector<unsigned char>& pixels, int badge, bool underAttack)
{
    std::vector<unsigned char> paintedPixels;
    copyPaintedNavigationPixels(paintedPixels, PAINTED_BADGE_X, badge * PAINTED_BADGE_SIZE, PAINTED_BADGE_SIZE);
    std::vector<unsigned char> quietPixels;
    if(badge == 0 && underAttack)
        drawBadgePixels(quietPixels, badge, 1.0f, false);
    for(int y = 0; y < PAINTED_BADGE_SIZE; ++y)
    {
        for(int x = 0; x < PAINTED_BADGE_SIZE; ++x)
        {
            const float dx = (x + 0.5f) * BADGE_ARTWORK_SIZE / PAINTED_BADGE_SIZE - BADGE_ARTWORK_CENTRE;
            const float dy = (y + 0.5f) * BADGE_ARTWORK_SIZE / PAINTED_BADGE_SIZE - BADGE_ARTWORK_CENTRE;
            const float radius = std::sqrt(dx * dx + dy * dy);
            const int source = ((y * BADGE_SIZE / PAINTED_BADGE_SIZE) * BADGE_SIZE
                + x * BADGE_SIZE / PAINTED_BADGE_SIZE) * 4;
            const int target = (y * PAINTED_BADGE_SIZE + x) * 4;
            // Keep the existing opaque well so the attack glow remains visible between heart pixels.
            if(badge == 0 && radius <= HEART_RING_INNER_RADIUS)
                paintedPixels[target + 3] = pixels[source + 3];
            if(badge == 0 && radius > HEART_RING_INNER_RADIUS && radius <= HEART_RING_OUTER_RADIUS)
            {
                for(int channel = 0; channel < 4; ++channel)
                    paintedPixels[target + channel] = pixels[source + channel];
            }
            else if(badge == 0 && underAttack && radius <= HEART_RING_INNER_RADIUS)
            {
                // Preserve the existing attack blink as a colour difference over the painted heart.
                for(int channel = 0; channel < 3; ++channel)
                {
                    const float difference = static_cast<float>(pixels[source + channel]) - quietPixels[source + channel];
                    paintedPixels[target + channel] = static_cast<unsigned char>(badgeClamp(
                        paintedPixels[target + channel] + difference, 0.0f, BYTE_COLOUR_MAX));
                }
            }
        }
    }
    pixels.swap(paintedPixels);
}

//! \brief Registers the existing minimap hit-target factory and fills its image names from painted artwork.
void createMiniMapCornerImages()
{
    CEGUI::WindowFactoryManager::addFactory<CEGUI::TplWindowFactory<MiniMapCornerButton>>();
    const char* suffixes[] = {"", "Hover", "Pressed"};
    std::vector<unsigned char> pixels;
    for(int corner = 0; corner < 4; ++corner)
    {
        for(int state = 0; state < 3; ++state)
        {
            copyPaintedNavigationPixels(pixels, PAINTED_CORNER_X + corner * PAINTED_CORNER_SIZE,
                state * PAINTED_CORNER_SIZE, PAINTED_CORNER_SIZE);
            createNavigationImage("MiniMapCorner" + std::to_string(corner) + suffixes[state], pixels, PAINTED_CORNER_SIZE);
        }
    }
    copyPaintedNavigationPixels(pixels, 0, 0, PAINTED_RIM_SIZE);
    createNavigationImage("MiniMapRim", pixels, PAINTED_RIM_SIZE);
    copyPaintedNavigationPixels(pixels, PAINTED_BADGE_X, PAINTED_NORTH_Y, PAINTED_SYMBOL_SIZE);
    createNavigationImage("MiniMapNorth", pixels, PAINTED_SYMBOL_SIZE);
    const char* symbols[] = {"NavHelp", "NavSell", "NavOptions", "MapZoom"};
    for(int symbol = 0; symbol < 4; ++symbol)
    {
        if(symbol == NAV_ICON_HELP)
            copyPaintedNavigationPixels(pixels, PAINTED_BADGE_X, PAINTED_HELP_Y, PAINTED_SYMBOL_SIZE);
        else if(symbol == NAV_ICON_SELL)
            copyPaintedNavigationPixels(pixels, PAINTED_SELL_X, PAINTED_NORTH_Y, PAINTED_SYMBOL_SIZE);
        else if(symbol == NAV_ICON_OPTIONS)
            copyPaintedNavigationPixels(pixels, PAINTED_SELL_X, PAINTED_HELP_Y, PAINTED_SYMBOL_SIZE);
        else
            copyPaintedNavigationPixels(pixels, 0, PAINTED_ZOOM_Y, PAINTED_SYMBOL_SIZE);
        createNavigationImage(symbols[symbol], pixels, PAINTED_SYMBOL_SIZE);
    }
}

//! \brief Loads the painted navigation atlas while retaining the existing changing heart-health texture.
void createNavigationImages()
{
    // The category, message and menu emblems live in the painted gui/ODIcons.png atlas.
    paintedNavigationAtlas.load(PAINTED_NAVIGATION_ATLAS, Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME);
    createMiniMapCornerImages();
    std::vector<unsigned char> pixels;
    const int badgeSize = PAINTED_BADGE_SIZE;
    for(int badge = 0; badge < 2; ++badge)
    {
        drawBadgePixels(pixels, badge, 1.0f, false);
        applyPaintedBadgePixels(pixels, badge, false);
        const std::string name = badge == 0 ? "ManaBadge" : "GoldBadge";
        CEGUI::Texture& badgeTexture = CEGUI::System::getSingleton().getRenderer()->createTexture(name);
        badgeTexture.loadFromMemory(pixels.data(), CEGUI::Sizef(badgeSize, badgeSize), CEGUI::Texture::PF_RGBA);
        CEGUI::BasicImage& badgeImage = static_cast<CEGUI::BasicImage&>(CEGUI::ImageManager::getSingleton().create(
            "BasicImage", "OpenDungeonsIcons/" + name));
        badgeImage.setTexture(&badgeTexture);
        badgeImage.setArea(CEGUI::Rectf(0, 0, badgeSize, badgeSize));
    }
}

//! Scales only the absolute part (offset) of a dimension; the relative part follows the parent window.
void scaleDimension(CEGUI::UDim& dimension, float scale)
{
    dimension.d_offset *= scale;
}

CEGUI::URect scaleRect(const CEGUI::URect& rect, float scale)
{
    CEGUI::URect scaled(rect);
    scaleDimension(scaled.d_min.d_x, scale);
    scaleDimension(scaled.d_min.d_y, scale);
    scaleDimension(scaled.d_max.d_x, scale);
    scaleDimension(scaled.d_max.d_y, scale);
    return scaled;
}

CEGUI::USize scaleSize(const CEGUI::USize& size, float scale)
{
    CEGUI::USize scaled(size);
    scaleDimension(scaled.d_width, scale);
    scaleDimension(scaled.d_height, scale);
    return scaled;
}

//! \brief Checks whether the text begins with the given prefix.
bool startsWith(const std::string& text, const std::string& prefix)
{
    return text.compare(0, prefix.size(), prefix) == 0;
}

//! \brief Returns the atlas pixel density without changing its images' logical layout sizes.
//! \param ceguiName Registered image name, including its imageset prefix.
//! \return Source pixels per original design pixel for this image family.
float imagePixelDensity(const CEGUI::String& ceguiName)
{
    const std::string name(ceguiName.c_str());
    if(startsWith(name, "OpenDungeonsSkin/"))
        return SKIN_IMAGE_PIXEL_DENSITY;
    if(startsWith(name, "ODHudSurface/"))
        return HUD_SURFACE_IMAGE_PIXEL_DENSITY;
    if(startsWith(name, "ODMenuTemplate/"))
        return MENU_SHEET_IMAGE_PIXEL_DENSITY;
    if(name == "OpenDungeonsIcons/Prohibition")
        return DEFAULT_IMAGE_PIXEL_DENSITY;
    if(startsWith(name, "OpenDungeonsIcons/") || startsWith(name, "RoomCentreIcon") || startsWith(name, "OpenDungeonsNavigation/") || startsWith(name, "RaidHud/"))
        return ICON_IMAGE_PIXEL_DENSITY;
    return DEFAULT_IMAGE_PIXEL_DENSITY;
}

//! \brief Applies display and user scaling to the registered GUI image families.
bool shouldScaleImage(const CEGUI::String& ceguiName)
{
    const std::string name(ceguiName.c_str());
    return startsWith(name, "OpenDungeonsSkin/")
        || startsWith(name, "ODMenuTemplate/")
        || startsWith(name, "OpenDungeonsIcons/")
        || startsWith(name, "RoomCentreIcon")
        || startsWith(name, "OpenDungeonsNavigation/")
        || startsWith(name, "GoalStatus/")
        || startsWith(name, "RaidHud/")
        || startsWith(name, "ODMainMenuButton/")
        || startsWith(name, "ODHudSurface/")
        || startsWith(name, "ODLogo/");
}

//! \brief Scales the w: and h: values of every [image-size='...'] tag in a CEGUI formatted text by the given factor.
//! The numbers are read with a std::istringstream (rather than atof) so that an empty or malformed value is detected and
//! the tag is left untouched instead of silently becoming 0. Scaled values are rounded and at least 1.
std::string scaleFormattedImageSizes(const CEGUI::String& ceguiText, float scale)
{
    std::string text(ceguiText.c_str());
    size_t tagStart = 0;
    while((tagStart = text.find("[image-size='", tagStart)) != std::string::npos)
    {
        size_t tagEnd = text.find("']", tagStart);
        if(tagEnd == std::string::npos)
            break;

        const char* dimensions[] = {"w:", "h:"};
        for(const char* dimension : dimensions)
        {
            const size_t marker = text.find(dimension, tagStart);
            if(marker == std::string::npos || marker >= tagEnd)
                continue;

            const size_t valueStart = marker + 2;
            size_t valueEnd = valueStart;
            while(valueEnd < tagEnd && ((text[valueEnd] >= '0' && text[valueEnd] <= '9') || text[valueEnd] == '.'))
                ++valueEnd;

            float value = 0.0f;
            std::istringstream valueParser(text.substr(valueStart, valueEnd - valueStart));
            if(!(valueParser >> value))
                continue;

            std::ostringstream scaledValue;
            scaledValue << std::max(1, static_cast<int>(value * scale + 0.5f));
            text.replace(valueStart, valueEnd - valueStart, scaledValue.str());
            tagEnd = text.find("']", tagStart);
        }

        tagStart = tagEnd + 2;
    }
    return text;
}
}

//! \brief The text parser of every window that parses its text (the CEGUI markup of colours, fonts and images): CEGUI's
//! basic parser, which gives every line of Chinese or Japanese text to CEGUI in the pieces of
//! Translation::splitLineBreakPieces, one text component each. CEGUI's word wrap breaks a line only at a space or
//! between two components, so such a line, which has no spaces, can then break between its characters. A line without
//! Chinese or Japanese characters stays one component, as before.
class LineBreakStringParser : public CEGUI::BasicRenderedStringParser
{
protected:
    //! \brief Appends the text as the basic parser does, a line with Chinese or Japanese characters in its pieces.
    void appendRenderedText(CEGUI::RenderedString& rs, const CEGUI::String& text) const override
    {
        bool breakAnywhere = false;
        for(size_t i = 0; (i < text.length()) && !breakAnywhere; ++i)
            breakAnywhere = Translation::isBreakAnywhere(text[i]);
        if(!breakAnywhere)
        {
            CEGUI::BasicRenderedStringParser::appendRenderedText(rs, text);
            return;
        }

        const std::string utf8(text.c_str());
        std::string::size_type start = 0;
        while(true)
        {
            const std::string::size_type end = utf8.find('\n', start);
            const std::string line = utf8.substr(start, end == std::string::npos ? std::string::npos : end - start);
            const std::vector<std::string> pieces = Translation::splitLineBreakPieces(line);
            for(std::vector<std::string>::size_type i = 0; i < pieces.size(); ++i)
            {
                // The line break goes with the last piece of its line, as the basic parser ends a line
                std::string piece = pieces[i];
                if((i + 1 == pieces.size()) && (end != std::string::npos))
                    piece += '\n';
                if(!piece.empty())
                    CEGUI::BasicRenderedStringParser::appendRenderedText(rs, Gui::toCeguiText(piece));
            }
            if(end == std::string::npos)
                break;
            start = end + 1;
        }
    }
};

//! \brief The one text parser of the game, set as the default parser of CEGUI by the Gui.
static LineBreakStringParser& getLineBreakStringParser()
{
    static LineBreakStringParser parser;
    return parser;
}

//! Ending of the name of the own copy of an interface font (Gui::getOwnFontCopy)
static const char* const OWN_FONT_COPY_SUFFIX = "-own";

//! \brief True for the name of an own copy of an interface font.
static bool isOwnFontCopy(const CEGUI::String& name)
{
    const CEGUI::String suffix(OWN_FONT_COPY_SUFFIX);
    return (name.length() > suffix.length()) && (name.substr(name.length() - suffix.length()) == suffix);
}

//! \brief Changes the font file and the size of an existing CEGUI font, which CEGUI only sets when it creates the
//! font: the class reaches the protected file name, the rebuild of the font and the event that makes every window
//! that uses the font format its text again. It is never created.
class FontFileAccess : public CEGUI::Font
{
public:
    //! \brief Gives the font the file and the point size and rebuilds it; throws the CEGUI exception of a file that
    //! cannot be loaded.
    static void changeFile(CEGUI::Font& font, const CEGUI::String& fileName, float pointSize)
    {
        font.*(&FontFileAccess::d_filename) = fileName;
        if(CEGUI::PropertyHelper<float>::fromString(font.getProperty("PointSize")) != pointSize)
        {
            // The point size of a FreeType font rebuilds it and tells its windows
            font.setProperty("PointSize", CEGUI::PropertyHelper<float>::toString(pointSize));
            return;
        }
        (font.*(&FontFileAccess::updateFont))();
        CEGUI::FontEventArgs args(&font);
        (font.*(&FontFileAccess::onRenderSizeChanged))(args);
    }
};

//! \brief The resource provider of the interface: the Ogre resource provider of CEGUI that also puts the own rows of
//! a mixed interface file in place of its marker lines "<!--#@own <n>-->" (ContentPackages::joinOwnRows). The own rows
//! file (ContentPackages::getOwnRowsPath, for example ModeGame.own.layout) lies in a content package and is found in
//! the same resource group; without it the markers stay XML comments.
//! A font file (.ttf, .otf, .ttc) is read once and shared by every font that uses it: every interface font reads its
//! file again whenever it is rebuilt (scaling, language) and the wide font file of the Chinese and Japanese texts is
//! large; the shared data stays until the provider is destroyed with the CEGUI system.
class OwnRowsResourceProvider : public CEGUI::OgreResourceProvider
{
public:
    //! \brief Loads the file like the Ogre resource provider and joins the own rows of a mixed interface file; a font
    //! file gets its shared data.
    void loadRawDataContainer(const CEGUI::String& filename, CEGUI::RawDataContainer& output,
        const CEGUI::String& resourceGroup) override
    {
        if(isFontFile(filename))
        {
            std::map<CEGUI::String, std::vector<unsigned char> >::iterator shared = mFontFiles.find(filename);
            if(shared == mFontFiles.end())
            {
                CEGUI::RawDataContainer data;
                CEGUI::OgreResourceProvider::loadRawDataContainer(filename, data, resourceGroup);
                shared = mFontFiles.insert(std::make_pair(filename, std::vector<unsigned char>(data.getDataPtr(),
                    data.getDataPtr() + data.getSize()))).first;
                CEGUI::OgreResourceProvider::unloadRawDataContainer(data);
            }
            output.setData(shared->second.data());
            output.setSize(shared->second.size());
            return;
        }
        CEGUI::OgreResourceProvider::loadRawDataContainer(filename, output, resourceGroup);
        const std::string text(reinterpret_cast<const char*>(output.getDataPtr()), output.getSize());
        if(text.find(ContentPackages::OWN_ROWS_MARKER) == std::string::npos)
            return;

        std::vector<std::string> lines;
        std::istringstream textStream(text);
        std::string line;
        while(std::getline(textStream, line))
        {
            if(!line.empty() && (line[line.size() - 1] == '\r'))
                line.erase(line.size() - 1);
            lines.push_back(line);
        }
        if(!ContentPackages::hasOwnRowsMarker(lines))
            return;

        const std::string fileName(filename.c_str());
        const CEGUI::String ownFileName(ContentPackages::getOwnRowsPath(fileName).c_str());
        const CEGUI::String group = resourceGroup.empty() ? getDefaultResourceGroup() : resourceGroup;
        const Ogre::String ogreGroup = group.empty() ? Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME
            : Ogre::String(group.c_str());
        // The Ogre resource provider also opens a file of another resource group (the interface files lie in the
        // group GUI while the default group of CEGUI is the Ogre default group), so the own rows file is looked up the
        // same way: in the group first, then in every group.
        Ogre::ResourceGroupManager& groups = Ogre::ResourceGroupManager::getSingleton();
        if(!groups.resourceExists(ogreGroup, ownFileName.c_str())
            && !groups.resourceExistsInAnyGroup(ownFileName.c_str()))
        {
            OD_LOG_WRN("No own rows file for the interface file " + fileName);
            return;
        }

        CEGUI::RawDataContainer ownData;
        CEGUI::OgreResourceProvider::loadRawDataContainer(ownFileName, ownData, resourceGroup);
        std::istringstream ownStream(std::string(reinterpret_cast<const char*>(ownData.getDataPtr()),
            ownData.getSize()));
        CEGUI::OgreResourceProvider::unloadRawDataContainer(ownData);
        std::map<int, std::vector<std::string> > blocks;
        ContentPackages::parseOwnRows(ownStream, blocks);

        std::vector<int> missing;
        std::vector<int> unused;
        ContentPackages::joinOwnRows(lines, blocks, missing, unused);
        for(std::vector<int>::const_iterator it = missing.begin(); it != missing.end(); ++it)
            OD_LOG_ERR("Own rows block #@own " + Helper::toString(*it) + " is missing for " + fileName);
        for(std::vector<int>::const_iterator it = unused.begin(); it != unused.end(); ++it)
            OD_LOG_ERR("Own rows block #@own " + Helper::toString(*it) + " has no marker in " + fileName);

        std::string merged;
        for(std::vector<std::string>::const_iterator it = lines.begin(); it != lines.end(); ++it)
            merged += *it + "\n";
        unsigned char* data = new unsigned char[merged.size()];
        std::copy(merged.begin(), merged.end(), data);
        CEGUI::OgreResourceProvider::unloadRawDataContainer(output);
        output.setData(data);
        output.setSize(merged.size());
    }

    //! \brief Releases the data like the Ogre resource provider; the shared data of a font file is only let go.
    void unloadRawDataContainer(CEGUI::RawDataContainer& data) override
    {
        for(std::map<CEGUI::String, std::vector<unsigned char> >::const_iterator it = mFontFiles.begin();
            it != mFontFiles.end(); ++it)
        {
            if(!it->second.empty() && (data.getDataPtr() == it->second.data()))
            {
                data.setData(nullptr);
                data.setSize(0);
                return;
            }
        }
        CEGUI::OgreResourceProvider::unloadRawDataContainer(data);
    }

private:
    //! \brief The data of every font file read so far, by file name.
    std::map<CEGUI::String, std::vector<unsigned char> > mFontFiles;

    //! \brief True for a file name with the ending of a font file.
    static bool isFontFile(const CEGUI::String& filename)
    {
        std::string name(filename.c_str());
        for(std::string::size_type i = 0; i < name.size(); ++i)
            name[i] = static_cast<char>(((name[i] >= 'A') && (name[i] <= 'Z')) ? (name[i] - 'A' + 'a') : name[i]);
        const char* const endings[] = {".ttf", ".otf", ".ttc"};
        for(const char* ending : endings)
        {
            const std::string text(ending);
            if((name.size() >= text.size()) && (name.compare(name.size() - text.size(), text.size(), text) == 0))
                return true;
        }
        return false;
    }
};

//! \brief Loads and registers the GUI sheets, including immediate navigation visibility reflow.
Gui::Gui(SoundEffectsManager* soundEffectsManager, const std::string& ceguiLogFileName, Ogre::RenderTarget &renderTarget)
  : mUserScale(1.0f),
    mFontScaledDisplaySize(0.0f, 0.0f),
    mFontsScaled(false),
    mLanguageListener(0),
    mWideFontsActive(false),
    mSoundEffectsManager(soundEffectsManager)
{
    OD_LOG_INF("*** Initializing CEGUI ***");
    CEGUI::OgreRenderer& renderer = CEGUI::OgreRenderer::create(renderTarget);
    OD_LOG_INF("OgreRenderer created");
    // The provider joins the own rows of the mixed interface files; CEGUI::OgreRenderer::destroySystem deletes it
    CEGUI::OgreResourceProvider& rp = *(new OwnRowsResourceProvider());
    OD_LOG_INF("OgreResourceProvider created");
    CEGUI::OgreImageCodec& ic = CEGUI::OgreRenderer::createOgreImageCodec();
    OD_LOG_INF("OgreImageCodec created");
    CEGUI::System::create(renderer, &rp, static_cast<CEGUI::XMLParser*>(nullptr), &ic, nullptr, "",
                          reinterpret_cast<const CEGUI::utf8*>(ceguiLogFileName.c_str()));
    OD_LOG_INF("CEGUI::System created");
    // Chinese and Japanese text wraps between its characters (LineBreakStringParser)
    CEGUI::System::getSingleton().setDefaultCustomRenderedStringParser(&getLineBreakStringParser());

    // The frame of the item card in OD.looknfeel refers to this image, so it is made before the scheme is loaded
    createItemTooltipFrameImage();
    CEGUI::SchemeManager::getSingleton().createFromFile("ODSkin.scheme");
    OD_LOG_INF("CEGUI::SchemeManager created");
    createHandFeedbackImage();
    createNavigationImages();

    mUserScale = getConfiguredUiScalePercent() / static_cast<float>(DEFAULT_UI_SCALE_PERCENT);
    updateResourceScaling(renderer.getDisplaySize());
    // The language was chosen before the interface existed; its characters may need the wide font file
    applyLanguageFonts();

    // We want Ogre overlays to be displayed in front of CEGUI. According to
    // http://cegui.org.uk/forum/viewtopic.php?f=10&t=5694
    // the best way is to disable CEGUI auto rendering by calling setFrameControlExecutionEnabled
    // and render CEGUI in an Ogre::RenderQueueListener (done in ODFrameListener) by calling
    // CEGUI::System::getSingleton().renderAllGUIContexts();
    renderer.setFrameControlExecutionEnabled(false);

    // Needed to get the correct offset when using up to CEGUI 0.8.4
    // We're thus using an empty mouse cursor.
    CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
    context.getMouseCursor().setDefaultImage("OpenDungeonsSkin/MouseArrow");
    context.getMouseCursor().setVisible(true);
    context.setDefaultTooltipType("OD/Tooltip");
    CEGUI::Tooltip* defaultTooltip = context.getDefaultTooltipObject();
    // The timing of the plain tooltips stays as CEGUI sets it; item cards are shown at once (plan INGAME-QS-12 K6)
    if(defaultTooltip != nullptr)
    {
        sPlainTooltipHoverTime = defaultTooltip->getHoverTime();
        sPlainTooltipDisplayTime = defaultTooltip->getDisplayTime();
    }
    if(defaultTooltip != nullptr)
        defaultTooltip->subscribeEvent(CEGUI::Window::EventMoved,
        CEGUI::Event::Subscriber([](const CEGUI::EventArgs& e)
        {
            CEGUI::Tooltip* tooltip = static_cast<CEGUI::Tooltip*>(
                static_cast<const CEGUI::ElementEventArgs&>(e).element);
            const CEGUI::Window* target = tooltip->getTargetWindow();
            const CEGUI::Window* buttons = target == nullptr ? nullptr : target->getParent();
            const bool category = buttons != nullptr && buttons->getName() == TAB_BUTTONS_WINDOW_NAME &&
                buttons->getParent() != nullptr && buttons->getParent()->getName() == MAIN_TABCONTROL.c_str();
            const bool itemCard = target != nullptr && target->isUserStringDefined(ITEM_TOOLTIP_USER_STRING) &&
                target->getUserString(ITEM_TOOLTIP_USER_STRING) == "1";
            const char* const look = itemCard ? ITEM_TOOLTIP_LOOK : PLAIN_TOOLTIP_LOOK;
            if(tooltip->getLookNFeel() != look)
            {
                tooltip->setLookNFeel(look);
                tooltip->sizeSelf();
            }
            const CEGUI::Font* font = category ? &CEGUI::FontManager::getSingleton().get(CATEGORY_TOOLTIP_FONT) : nullptr;
            if(tooltip->getFont(false) != font)
            {
                tooltip->setFont(font);
                tooltip->sizeSelf();
            }
            const CEGUI::Rectf bounds = tooltip->getUnclippedOuterRect().get();
            const CEGUI::Sizef screen = tooltip->getRootContainerSize();
            const CEGUI::Vector2f cursor = tooltip->getGUIContext().getMouseCursor().getPosition();
            const CEGUI::Rectf hand = getHandBoxOnScreen(cursor, screen);
            const float gap = tooltip->getFont()->getFontHeight() * TOOLTIP_HAND_GAP_FACTOR;
            // An item card goes right of and below the hand and never over its item (plan INGAME-QS-11 K11)
            if(itemCard)
            {
                placeItemTooltip(tooltip, target, hand, cursor, screen, gap);
                return true;
            }
            float x = hand.right() + gap;
            float y = cursor.d_y - bounds.getHeight() * 0.5f;
            if(x + bounds.getWidth() > screen.d_width)
            {
                x = hand.left() - bounds.getWidth() - gap;
                if(x < 0.0f)
                {
                    x = cursor.d_x;
                    y = hand.top() - bounds.getHeight() - gap;
                    if(y < 0.0f)
                        y = hand.bottom() + gap;
                }
            }
            x = std::max(0.0f, std::min(x, screen.d_width - bounds.getWidth()));
            y = std::max(0.0f, std::min(y, screen.d_height - bounds.getHeight()));
            if(x != bounds.left() || y != bounds.top())
                tooltip->setPosition(CEGUI::UVector2(CEGUI::UDim(0, x), CEGUI::UDim(0, y)));
            return true;
        }));
    // CEGUI tells every child of a window when one of them moved in the drawing order; the tooltip is brought back in
    // front by Gui::keepTooltipInFront, outside of the event and of the update of the windows (owner decision 920)
    if(defaultTooltip != nullptr)
        defaultTooltip->subscribeEvent(CEGUI::Window::EventZOrderChanged,
        CEGUI::Event::Subscriber([](const CEGUI::EventArgs&)
        {
            if(!sRaisingTooltip)
                sTooltipOrderChanged = true;
            return false;
        }));
    CEGUI::WindowManager* wmgr = CEGUI::WindowManager::getSingletonPtr();
    mSheets[hideGui] = wmgr->createWindow("DefaultWindow", "DummyWindow");
    mSheets[inGameMenu] = wmgr->loadLayoutFromFile("ModeGame.layout");
    mSheets[mainMenu] = wmgr->loadLayoutFromFile("MenuMain.layout");
    mSheets[skirmishMenu] = wmgr->loadLayoutFromFile("MenuSkirmish.layout");
    mSheets[campaignMenu] = wmgr->loadLayoutFromFile("MenuCampaign.layout");
    mSheets[multiplayerClientMenu] = wmgr->loadLayoutFromFile("MenuMultiplayerClient.layout");
    mSheets[multiplayerServerMenu] = wmgr->loadLayoutFromFile("MenuMultiplayerServer.layout");
    mSheets[multiMasterServerJoinMenu] = wmgr->loadLayoutFromFile("MenuMasterServerJoin.layout");
    mSheets[editorModeGui] =  wmgr->loadLayoutFromFile("ModeEditor.layout");
    mSheets[editorNewMenu] =  wmgr->loadLayoutFromFile("MenuEditorNew.layout");
    mSheets[editorLoadMenu] =  wmgr->loadLayoutFromFile("MenuEditorLoad.layout");
    mSheets[configureSeats] =  wmgr->loadLayoutFromFile("MenuConfigureSeats.layout");
    mSheets[replayMenu] =  wmgr->loadLayoutFromFile("MenuReplay.layout");
    mSheets[loadSavedGameMenu] =  wmgr->loadLayoutFromFile("MenuLoad.layout");
    mSheets[console] = wmgr->loadLayoutFromFile("WindowConsole.layout");

    mDisplaySizeChangedConnection = CEGUI::System::getSingleton().subscribeEvent(
        CEGUI::System::EventDisplaySizeChanged,
        CEGUI::Event::Subscriber(&Gui::onDisplaySizeChanged, this));
    mWindowDestroyedConnection = wmgr->subscribeEvent(
        CEGUI::WindowManager::EventWindowDestroyed,
        CEGUI::Event::Subscriber(&Gui::onWindowDestroyed, this));

    for(const std::pair<const guiSheet, CEGUI::Window*>& sheet : mSheets)
        registerWindow(sheet.second);
    // A language chosen in the settings applies at once to every sheet (localization plan R2.4)
    const std::function<void()> languageChanged = std::bind(&Gui::translateAll, this);
    mLanguageListener = Translation::addListener(languageChanged);
    for(const char* name : {"RoomManagerButton", "WorkersButton", "SandboxButton"})
    {
        CEGUI::Window* button = mSheets[inGameMenu]->getChild(name);
        button->subscribeEvent(CEGUI::Window::EventShown, CEGUI::Event::Subscriber(&navigationVisibilityChanged));
        button->subscribeEvent(CEGUI::Window::EventHidden, CEGUI::Event::Subscriber(&navigationVisibilityChanged));
    }
    applyScale(renderer.getDisplaySize());

    // Set the game version
    mSheets[mainMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[skirmishMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[campaignMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[multiplayerServerMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[multiplayerClientMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[editorNewMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[editorLoadMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[replayMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[loadSavedGameMenu]->getChild("VersionText")->setText(ODApplication::VERSION);
    mSheets[multiMasterServerJoinMenu]->getChild("VersionText")->setText(ODApplication::VERSION);

    // Add sound to button clicks
    CEGUI::GlobalEventSet& ges = CEGUI::GlobalEventSet::getSingleton();
    ges.subscribeEvent(
        CEGUI::PushButton::EventNamespace + "/" + CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&Gui::playButtonClickSound, this));
    // An item card is shown in the frame the pointer enters its window (plan INGAME-QS-12 K6)
    ges.subscribeEvent(
        CEGUI::Window::EventNamespace + "/" + CEGUI::Window::EventMouseEntersSurface,
        CEGUI::Event::Subscriber(&onWindowEnteredForTooltip));
    // The other widgets and the game windows have interface sounds of their own
    GuiSounds::subscribe();
}

Gui::~Gui()
{
    Translation::removeListener(mLanguageListener);
    mDisplaySizeChangedConnection.disconnect();
    mWindowDestroyedConnection.disconnect();
    //This also calls CEGUI::System::destroy();
    CEGUI::OgreRenderer::destroySystem();
}

CEGUI::MouseButton Gui::convertButton(OIS::MouseButtonID buttonID)
{
    //OIS has 2 more button ids than CEGUI.
    if(static_cast<int>(buttonID) < static_cast<int>(CEGUI::MouseButton::MouseButtonCount))
        return static_cast<CEGUI::MouseButton>(buttonID);
    return CEGUI::MouseButton::NoButton;
}

//! \brief Draws the default tooltip in front of every dialog again after one of them rose above it (owner decision 920).
//! Removing and adding the tooltip puts it at the front of the always-on-top layer of its parent; moveToFront is not
//! used, since it would activate the tooltip and take the keyboard from the dialog under the mouse.
void Gui::keepTooltipInFront()
{
    if(!sTooltipOrderChanged || CEGUI::System::getSingletonPtr() == nullptr)
        return;

    sTooltipOrderChanged = false;
    CEGUI::Tooltip* tooltip = CEGUI::System::getSingleton().getDefaultGUIContext().getDefaultTooltipObject();
    CEGUI::Window* parent = tooltip == nullptr ? nullptr : tooltip->getParent();
    if(parent == nullptr)
        return;

    sRaisingTooltip = true;
    parent->removeChild(tooltip);
    parent->addChild(tooltip);
    sRaisingTooltip = false;
}

//! \brief Sets the item card as the tooltip of the window; the item name is in the chosen language (UTF-8).
void Gui::setItemTooltip(CEGUI::Window* window, const ItemInstance& item, const GameMap* map, const Weapon* heldWeapon,
    const Creature* wearer)
{
    window->setTooltipText(toCeguiText(describeItemTooltip(item, map, heldWeapon, wearer)));
    markItemTooltip(window, ItemInstance::getQualityColour(item.mQuality), std::string());
}

//! \brief Shows the item card of an item in the 3D world at the cursor; the item name is in the chosen language (UTF-8).
void Gui::showItemTooltipAtCursor(const ItemInstance& item, const GameMap* map)
{
    CEGUI::Tooltip* tooltip = getWorldItemTooltip(true);
    if(tooltip == nullptr)
        return;
    const CEGUI::String text = toCeguiText(describeItemTooltip(item, map, nullptr));
    if(tooltip->getText() != text)
        tooltip->setText(text);
    // Size first, since the place of the card depends on it; the card appears in this frame, with no hover time
    tooltip->sizeSelf();
    const CEGUI::Sizef screen = tooltip->getRootContainerSize();
    const CEGUI::Vector2f cursor = tooltip->getGUIContext().getMouseCursor().getPosition();
    const CEGUI::Rectf hand = getHandBoxOnScreen(cursor, screen);
    const float gap = tooltip->getFont()->getFontHeight() * TOOLTIP_HAND_GAP_FACTOR;
    // The item is under the hand, so its box is the box of the hand
    placeItemTooltipBox(tooltip, ItemInstance::getQualityColour(item.mQuality),
        ItemTooltipPlacement::Box(hand.left(), hand.top(), hand.right(), hand.bottom()), hand, cursor, screen, gap);
    if(!tooltip->isVisible())
        tooltip->show();
}

void Gui::hideItemTooltipAtCursor()
{
    if(CEGUI::System::getSingletonPtr() == nullptr)
        return;
    CEGUI::Tooltip* tooltip = getWorldItemTooltip(false);
    if(tooltip != nullptr && tooltip->isVisible())
        tooltip->hide();
}

std::string Gui::describeItemTooltip(const ItemInstance& item, const GameMap* map, const Weapon* heldWeapon,
    const Creature* wearer)
{
    // The coin is as high as the lines of values, at every resolution and UI scale, since the font is auto scaled
    const int32_t coinSize = static_cast<int32_t>(std::ceil(
        CEGUI::FontManager::getSingleton().get(ITEM_TOOLTIP_VALUE_FONT).getFontHeight()));
    std::vector<std::string> advantages;
    if(map != nullptr && item.mPotionId.empty() && !item.isGhostGood())
    {
        const ItemDefinition* definition = map->getItemDefinition(item.mDefinitionId);
        // The own weapon held in the hand stands for the creature's own weapon item as Poor
        if(definition == nullptr && heldWeapon != nullptr && wearer != nullptr && wearer->getDefinition() != nullptr)
            definition = map->getCreatureWeaponItem(wearer->getDefinition()->getClassName());
        if(definition != nullptr)
            advantages = ItemAdvantages::describeLines(ConfigManager::getSingleton().getCreatureSkillTree(), *definition,
                item.mQuality, wearer == nullptr ? ItemAdvantages::Wearer() : wearer->getItemWearer(),
                ODApplication::turnsPerSecond);
    }
    return item.describeTooltip(map, heldWeapon, coinSize, advantages);
}

std::string Gui::itemImage(const ItemInstance& item, const Weapon* heldWeapon)
{
    const std::string own = "ItemImages/" + item.getImageName(heldWeapon);
    if(CEGUI::ImageManager::getSingletonPtr() != nullptr && CEGUI::ImageManager::getSingleton().isDefined(own))
        return own;
    return "ItemImages/" + item.getFallbackImageName(heldWeapon);
}

//! \brief Marks the window as showing an item card. When the pointer already rests on the window (an item that came
//! into the slot under it, or a refresh of the page), the card is shown at once and stays (plan INGAME-QS-12 K6).
void Gui::markItemTooltip(CEGUI::Window* window, const std::string& qualityColour, const std::string& itemArea)
{
    window->setUserString(ITEM_TOOLTIP_USER_STRING, "1");
    window->setUserString(ITEM_TOOLTIP_COLOUR_USER_STRING, qualityColour);
    window->setUserString(ITEM_TOOLTIP_AREA_USER_STRING, itemArea);
    applyTooltipTimingOf(window);
}

//! \brief Gives the window a plain tooltip; when the pointer rests on it, the tooltip takes the plain timing again.
void Gui::setPlainTooltip(CEGUI::Window* window, const std::string& text)
{
    window->setTooltipText(toCeguiText(text));
    window->setUserString(ITEM_TOOLTIP_USER_STRING, "0");
    applyTooltipTimingOf(window);
}

//! \brief Gives the window the tooltip text, the look and the quality colour of another window.
void Gui::copyTooltip(const CEGUI::Window* from, CEGUI::Window* to)
{
    to->setTooltipText(from->getTooltipText());
    to->setUserString(ITEM_TOOLTIP_USER_STRING, from->isUserStringDefined(ITEM_TOOLTIP_USER_STRING) ?
        from->getUserString(ITEM_TOOLTIP_USER_STRING) : CEGUI::String("0"));
    // The frame colour goes along; the box of the item is the window that shows the tooltip
    to->setUserString(ITEM_TOOLTIP_COLOUR_USER_STRING, from->isUserStringDefined(ITEM_TOOLTIP_COLOUR_USER_STRING) ?
        from->getUserString(ITEM_TOOLTIP_COLOUR_USER_STRING) : CEGUI::String());
    to->setUserString(ITEM_TOOLTIP_AREA_USER_STRING, CEGUI::String());
    // A card copied to the window under the resting pointer is shown at once as well (plan INGAME-QS-12 K6)
    applyTooltipTimingOf(to);
}

void Gui::loadGuiSheet(guiSheet newSheet)
{
    registerWindowHierarchy(mSheets[newSheet]);
    CEGUI::System::getSingletonPtr()->getDefaultGUIContext().setRootWindow(mSheets[newSheet]);
    // This shouldn't be needed, but the gui seems to not allways change when using hideGui without it.
    CEGUI::System::getSingletonPtr()->getDefaultGUIContext().markAsDirty();
}

void Gui::registerWindowHierarchy(CEGUI::Window* window)
{
    if(window == nullptr)
        return;

    registerWindow(window);
    applyScale(CEGUI::System::getSingleton().getRenderer()->getDisplaySize());
}

void Gui::registerWindow(CEGUI::Window* window)
{
    // The texts are set before the scaling keeps the original text of the window
    translateWindow(window);
    if(window->isPropertyPresent(NAVIGATION_FRAME_NAME))
    {
        for(CEGUI::Window* parent = window->getParent(); parent != nullptr; parent = parent->getParent())
        {
            if(parent->isUserStringDefined(NAVIGATION_FRAME_NAME) &&
               parent->getUserString(NAVIGATION_FRAME_NAME) == "true")
            {
                window->setProperty(NAVIGATION_FRAME_NAME, "True");
                break;
            }
        }
    }
    CEGUI::TabButton* tabButton = dynamic_cast<CEGUI::TabButton*>(window);
    if(window->isPropertyPresent(NAVIGATION_COLOUR_NAME))
    {
        CEGUI::Window* colourSource = tabButton == nullptr ? nullptr : tabButton->getTargetWindow();
        if(colourSource == nullptr || !colourSource->isUserStringDefined(NAVIGATION_COLOUR_NAME))
        {
            for(colourSource = window->getParent(); colourSource != nullptr; colourSource = colourSource->getParent())
            {
                if(colourSource->isUserStringDefined(NAVIGATION_COLOUR_NAME))
                    break;
            }
        }
        if(colourSource != nullptr && colourSource->isUserStringDefined(NAVIGATION_COLOUR_NAME))
            window->setProperty(NAVIGATION_COLOUR_NAME, colourSource->getUserString(NAVIGATION_COLOUR_NAME));
        if(tabButton != nullptr && colourSource != nullptr && colourSource->isUserStringDefined(NAVIGATION_IMAGE_NAME) &&
           window->isPropertyPresent(NAVIGATION_IMAGE_NAME))
            window->setProperty(NAVIGATION_IMAGE_NAME, colourSource->getUserString(NAVIGATION_IMAGE_NAME));
    }
    if(!window->isAutoWindow() && mScaledWindows.find(window) == mScaledWindows.end())
    {
        WindowScaleData data;
        data.area = window->getArea();
        data.minSize = window->getMinSize();
        data.maxSize = window->getMaxSize();
        data.text = window->getText();
        data.hasFormattedImageSize = std::string(data.text.c_str()).find("[image-size='") != std::string::npos;
        data.hasTabHeight = false;

        CEGUI::TabControl* tabControl = dynamic_cast<CEGUI::TabControl*>(window);
        if(tabControl != nullptr)
        {
            data.tabHeight = tabControl->getTabHeight();
            data.tabTextPadding = tabControl->getTabTextPadding();
            data.hasTabHeight = true;
        }

        mScaledWindows.insert(std::make_pair(window, data));
    }

    for(size_t i = 0; i < window->getChildCount(); ++i)
        registerWindow(window->getChildAtIdx(i));
}

//! \brief A CEGUI string read as UTF-8.
CEGUI::String Gui::toCeguiText(const std::string& text)
{
    return CEGUI::String(reinterpret_cast<const CEGUI::utf8*>(text.c_str()));
}

//! \brief The translated text of the key as a CEGUI string.
CEGUI::String Gui::trCegui(const std::string& key)
{
    return toCeguiText(Translation::tr(key));
}

//! \brief Replaces a text or tooltip given as "@<key>" by its text and keeps the key for later language changes.
void Gui::translateWindow(CEGUI::Window* window)
{
    static const CEGUI::String TEXT_KEY = "LocalizationTextKey";
    static const CEGUI::String TOOLTIP_KEY = "LocalizationTooltipKey";
    const CEGUI::String prefix = toCeguiText(TEXT_KEY_PREFIX);
    bool textChanged = false;

    if(!window->isUserStringDefined(TEXT_KEY))
    {
        const CEGUI::String& text = window->getText();
        if(text.compare(0, prefix.length(), prefix) == 0)
            window->setUserString(TEXT_KEY, text.substr(prefix.length()));
    }
    if(window->isUserStringDefined(TEXT_KEY))
    {
        window->setText(trCegui(window->getUserString(TEXT_KEY).c_str()));
        textChanged = true;
    }
    else if(mSymbolWindows.count(window) == 0)
    {
        // A layout text without letters is a symbol, no language text: it keeps the own font file (applySymbolFont)
        const CEGUI::String& text = window->getText();
        bool letter = false;
        for(size_t i = 0; (i < text.length()) && !letter; ++i)
        {
            const CEGUI::utf32 c = text[i];
            letter = ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')) || ((c >= 0xC0) && (c < 0x2000))
                || Translation::isWideFontCodePoint(c);
        }
        if(!text.empty() && !letter)
        {
            mSymbolWindows[window] = window->getFont(false);
            applySymbolFont(window);
        }
    }

    if(!window->isUserStringDefined(TOOLTIP_KEY))
    {
        const CEGUI::String& tooltip = window->getTooltipText();
        if(tooltip.compare(0, prefix.length(), prefix) == 0)
            window->setUserString(TOOLTIP_KEY, tooltip.substr(prefix.length()));
    }
    if(window->isUserStringDefined(TOOLTIP_KEY))
        window->setTooltipText(trCegui(window->getUserString(TOOLTIP_KEY).c_str()));

    // A registered window keeps its text for the UI scale; it must hold the text of the new language
    std::map<CEGUI::Window*, WindowScaleData>::iterator scaled = mScaledWindows.find(window);
    if(textChanged && scaled != mScaledWindows.end())
    {
        scaled->second.text = window->getText();
        scaled->second.hasFormattedImageSize =
            std::string(scaled->second.text.c_str()).find("[image-size='") != std::string::npos;
    }
}

//! \brief Translates the window and all windows below it.
void Gui::translateWindowTree(CEGUI::Window* window)
{
    translateWindow(window);
    for(size_t i = 0; i < window->getChildCount(); ++i)
        translateWindowTree(window->getChildAtIdx(i));
}

//! \brief Translates every sheet (the open windows and dialogs lie on them) and applies the scale to the new texts.
void Gui::translateAll()
{
    applyLanguageFonts();
    for(const std::pair<const guiSheet, CEGUI::Window*>& sheet : mSheets)
        translateWindowTree(sheet.second);
    if(CEGUI::System::getSingletonPtr() == nullptr)
        return;
    CEGUI::Window* root = CEGUI::System::getSingleton().getDefaultGUIContext().getRootWindow();
    bool rootIsSheet = false;
    for(const std::pair<const guiSheet, CEGUI::Window*>& sheet : mSheets)
        rootIsSheet = rootIsSheet || (sheet.second == root);
    if(root != nullptr && !rootIsSheet)
        translateWindowTree(root);
    applyScale(CEGUI::System::getSingleton().getRenderer()->getDisplaySize());
}

CEGUI::Window* Gui::createInfoWindow(const std::string& name)
{
    CEGUI::WindowManager& wmgr = CEGUI::WindowManager::getSingleton();
    CEGUI::Window* window = wmgr.loadLayoutFromFile("WindowStats.layout");
    window->setName(name);
    registerWindowHierarchy(window);
    return window;
}

void Gui::setScaledArea(CEGUI::Window* window, const CEGUI::URect& designArea)
{
    std::map<CEGUI::Window*, WindowScaleData>::iterator it = mScaledWindows.find(window);
    if(it != mScaledWindows.end())
        it->second.area = designArea;

    window->setArea(scaleRect(designArea, getLayoutScale()));
}

float Gui::getLayoutScale() const
{
    const CEGUI::Sizef displaySize = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    return std::min(displaySize.d_width / LAYOUT_DESIGN_WIDTH, displaySize.d_height / LAYOUT_DESIGN_HEIGHT) * mUserScale;
}

float Gui::getConfiguredUiScalePercent()
{
    float scalePercent = static_cast<float>(DEFAULT_UI_SCALE_PERCENT);
    std::istringstream scaleParser(ConfigManager::getSingleton().getGameValue(Config::UI_SCALE, "100", false));
    if(!(scaleParser >> scalePercent))
        scalePercent = static_cast<float>(DEFAULT_UI_SCALE_PERCENT);
    return std::max(static_cast<float>(MIN_UI_SCALE_PERCENT),
        std::min(static_cast<float>(MAX_UI_SCALE_PERCENT), scalePercent));
}

void Gui::setUserScalePercent(float scalePercent)
{
    if(std::isnan(scalePercent))
        scalePercent = static_cast<float>(DEFAULT_UI_SCALE_PERCENT);

    scalePercent = std::max(static_cast<float>(MIN_UI_SCALE_PERCENT),
        std::min(static_cast<float>(MAX_UI_SCALE_PERCENT), scalePercent));
    mUserScale = scalePercent / static_cast<float>(DEFAULT_UI_SCALE_PERCENT);
    applyScale(CEGUI::System::getSingleton().getRenderer()->getDisplaySize());
}

//! \brief Fits every editor construction button into two rows on its tab page (rooms and traps; the editor has no
//! spells tab).
void Gui::arrangeEditorActionButtons(CEGUI::Window* editorSheet)
{
    const char* pages[] = {"MainTabControl/Rooms", "MainTabControl/Traps"};
    const float scale = getLayoutScale();
    if(scale <= 0.0f)
        return;
    for(const char* path : pages)
    {
        CEGUI::Window* panel = editorSheet->getChild(path);
        std::vector<CEGUI::Window*> buttons;
        for(size_t i = 0; i < panel->getChildCount(); ++i)
        {
            CEGUI::Window* child = panel->getChildAtIdx(i);
            if(child->getType() == "OD/GameTabButton")
                buttons.push_back(child);
        }
        if(buttons.empty())
            continue;
        const size_t columns = (buttons.size() + 1) / 2;
        const float width = panel->getPixelSize().d_width / scale;
        const float height = panel->getPixelSize().d_height / scale;
        const float side = std::max(0.0f, std::min(52.0f, std::min(
            (width - 8.0f) / static_cast<float>(columns) - 4.0f, (height - 12.0f) / 2.0f)));
        for(size_t i = 0; i < buttons.size(); ++i)
        {
            const float x = 4.0f + static_cast<float>(i / 2) * (side + 4.0f);
            const float y = 4.0f + static_cast<float>(i % 2) * (side + 4.0f);
            setScaledArea(buttons[i], CEGUI::URect(CEGUI::UDim(0, x), CEGUI::UDim(0, y),
                CEGUI::UDim(0, x + side), CEGUI::UDim(0, y + side)));
        }
    }
}

void Gui::arrangeActionButtonPanels(CEGUI::Window* gameSheet)
{
    arrangeRoomButtons(gameSheet->getChild(TAB_ROOMS));
    arrangeTrapButtons(gameSheet->getChild(TAB_TRAPS));
    arrangeSpellButtons(gameSheet->getChild(TAB_SPELLS));
}

//! \brief Arranges the available room construction buttons in their existing order.
//! \brief Fits the available room buttons, including the merchant, garden and laboratory.
void Gui::arrangeRoomButtons(CEGUI::Window* rooms)
{
    rooms->getChild("DestroyRoomButton")->hide();
    arrangeActionButtons(rooms, {"DormitoryButton", "ToiletButton", "HatcheryButton", "TavernButton", "SpaButton", "LibraryButton", "TrainingHallButton",
        "TreasuryButton", "WorkshopButton", "CasinoButton", "PrisonButton", "WoodenBridgeButton",
        "TortureButton", "StoneBridgeButton", "CryptButton", "GhostRoomButton", "ArenaButton", "GuardRoomButton", "InfirmaryButton", "PrayerTempleButton",
        "MerchantButton", "HerbGardenButton", "AlchemyLabButton"});
}

void Gui::arrangeTrapButtons(CEGUI::Window* traps)
{
    traps->getChild("DestroyTrapButton")->hide();
    arrangeActionButtons(traps, {"WoodenDoorTrapButton", "IronboundDoorTrapButton", "SteelDoorTrapButton",
        "BarricadeTrapButton", "SecretDoorTrapButton", "RunedDoorTrapButton", "CannonButton", "SpikeTrapButton",
        "BoulderTrapButton", "AlarmTrapButton", "FearTrapButton", "GasTrapButton", "LightningTrapButton",
        "FireburstTrapButton", "FreezeTrapButton", "WatchBannerTrapButton", "TriggerTrapButton"});
}

//! \brief Fits the available spell buttons, the six spells of the spells review included, in two rows like the rooms.
void Gui::arrangeSpellButtons(CEGUI::Window* spells)
{
    arrangeActionButtons(spells, {"SummonWorkerButton", "CallToWarButton", "CreatureHealButton",
        "CreatureExplosionButton", "CreatureHasteButton", "CreatureDefenseButton", "CreatureSlowButton",
        "CreatureStrengthButton", "CreatureWeakButton", "SpellEyeEvilButton", "CreateGoldButton",
        "LightningButton", "TremorButton", "DefectorButton", "HexenHenButton", "InfernoButton", "PossessButton",
        "CurseButton", "BlessingButton", "InvisibilityButton", "PlagueButton", "BreakWallButton", "RevealEnemyButton",
        "SummonChampionButton"});
}

void Gui::arrangeActionButtons(CEGUI::Window* panel, std::initializer_list<const char*> names)
{
    const CEGUI::Sizef displaySize = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    const float scale = std::min(displaySize.d_width / LAYOUT_DESIGN_WIDTH,
        displaySize.d_height / LAYOUT_DESIGN_HEIGHT) * mUserScale;
    std::vector<CEGUI::Window*> buttons;
    for(const char* name : names)
    {
        CEGUI::Window* button = panel->getChild(name);
        if(button->isVisible())
            buttons.push_back(button);
    }

    const bool large = buttons.size() <= MAX_LARGE_ACTION_BUTTONS &&
        (ACTION_BUTTON_MARGIN_X + (LARGE_ACTION_BUTTON_SIDE + ACTION_BUTTON_SPACING) * buttons.size() -
        ACTION_BUTTON_SPACING) * scale <= panel->getPixelSize().d_width;
    const float side = large ? LARGE_ACTION_BUTTON_SIDE : SMALL_ACTION_BUTTON_SIDE;
    for(size_t index = 0; index < buttons.size(); ++index)
    {
        CEGUI::Window* button = buttons[index];
        const size_t column = large ? index : index / 2;
        const float x = ACTION_BUTTON_MARGIN_X + (side + ACTION_BUTTON_SPACING) * static_cast<float>(column);
        const float y = ACTION_BUTTON_MARGIN_Y +
            (large ? 0.0f : SMALL_ACTION_BUTTON_ROW_PITCH * static_cast<float>(index % 2));
        std::map<CEGUI::Window*, WindowScaleData>::iterator scaled = mScaledWindows.find(button);
        if(scaled == mScaledWindows.end())
            continue;
        WindowScaleData& data = scaled->second;
        data.area = CEGUI::URect(CEGUI::UDim(0, x), CEGUI::UDim(0, y),
            CEGUI::UDim(0, x + side), CEGUI::UDim(0, y + side));
        applyScaleToWindow(button, data, scale);
    }
}

bool Gui::onDisplaySizeChanged(const CEGUI::EventArgs& e)
{
    const CEGUI::DisplayEventArgs& displayEvent = static_cast<const CEGUI::DisplayEventArgs&>(e);
    applyScale(displayEvent.size);
    return true;
}

bool Gui::onWindowDestroyed(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs& windowEvent = static_cast<const CEGUI::WindowEventArgs&>(e);
    mScaledWindows.erase(windowEvent.window);
    mSymbolWindows.erase(windowEvent.window);
    return true;
}

//! \brief Rescales registered widgets and aligns the minimap plates.
void Gui::applyScale(const CEGUI::Sizef& displaySize)
{
    const float resolutionScale = std::min(displaySize.d_width / LAYOUT_DESIGN_WIDTH,
        displaySize.d_height / LAYOUT_DESIGN_HEIGHT);
    const float scale = resolutionScale * mUserScale;

    updateResourceScaling(displaySize);

    for(const std::pair<CEGUI::Window* const, WindowScaleData>& scaledWindow : mScaledWindows)
        applyScaleToWindow(scaledWindow.first, scaledWindow.second, scale);

    const std::map<guiSheet, CEGUI::Window*>::iterator gameSheet = mSheets.find(inGameMenu);
    if(gameSheet != mSheets.end())
    {
        arrangeActionButtonPanels(gameSheet->second);
        layoutMiniMapButtons(gameSheet->second);
    }

    const std::map<guiSheet, CEGUI::Window*>::iterator editorSheet = mSheets.find(editorModeGui);
    if(editorSheet != mSheets.end())
        arrangeEditorActionButtons(editorSheet->second);

    for(const std::pair<CEGUI::Window* const, WindowScaleData>& scaledWindow : mScaledWindows)
    {
        CEGUI::ScrollablePane* pane = dynamic_cast<CEGUI::ScrollablePane*>(scaledWindow.first);
        if(pane == nullptr)
            continue;
        // The values page of the Dungeonbook is no scroll document any more: it lays out its columns on its own
        // visible area like the other pages of the book (plan INGAME-QS-11 K2)
        if(pane->isUserStringDefined(VISIBLE_CONTROL_EXTENT_STRING))
            limitScrollingToVisibleControls(pane);
    }

    CEGUI::System::getSingleton().getDefaultGUIContext().markAsDirty();
}

bool Gui::isScreenSizedContainer(const CEGUI::Window* window) const
{
    // No window above means the screen itself
    if(window == nullptr)
        return true;

    std::map<CEGUI::Window*, WindowScaleData>::const_iterator it = mScaledWindows.find(const_cast<CEGUI::Window*>(window));
    if(it == mScaledWindows.end())
        return false;

    const CEGUI::URect& area = it->second.area;
    const bool fillsParent = (area.d_min.d_x == CEGUI::UDim(0, 0)) && (area.d_min.d_y == CEGUI::UDim(0, 0)) &&
        (area.d_max.d_x == CEGUI::UDim(1, 0)) && (area.d_max.d_y == CEGUI::UDim(1, 0));
    return fillsParent && isScreenSizedContainer(window->getParent());
}

float Gui::getWindowFitFactor(const CEGUI::Window* window) const
{
    // Find the window that sits directly in a container as large as the screen: that is the one that has to fit
    const CEGUI::Window* top = window;
    while(top != nullptr && !isScreenSizedContainer(top->getParent()))
        top = top->getParent();
    if(top == nullptr || isScreenSizedContainer(top))
        return 1.0f;

    std::map<CEGUI::Window*, WindowScaleData>::const_iterator it = mScaledWindows.find(const_cast<CEGUI::Window*>(top));
    if(it == mScaledWindows.end())
        return 1.0f;

    const CEGUI::Sizef displaySize = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    const float scale = getLayoutScale();
    const CEGUI::URect& area = it->second.area;
    const float relativeWidth = area.d_max.d_x.d_scale - area.d_min.d_x.d_scale;
    const float relativeHeight = area.d_max.d_y.d_scale - area.d_min.d_y.d_scale;
    const float offsetWidth = (area.d_max.d_x.d_offset - area.d_min.d_x.d_offset) * scale;
    const float offsetHeight = (area.d_max.d_y.d_offset - area.d_min.d_y.d_offset) * scale;

    float factor = 1.0f;
    // A window as wide as its parent plus a few pixels is a deliberate bleed and cannot be shrunk by scaling
    if(offsetWidth > 0.0f && relativeWidth < 1.0f)
    {
        const float available = std::max(0.0f, (1.0f - relativeWidth) * displaySize.d_width);
        factor = std::min(factor, available / offsetWidth);
    }
    if(offsetHeight > 0.0f && relativeHeight < 1.0f)
    {
        const float available = std::max(0.0f, (1.0f - relativeHeight) * displaySize.d_height);
        factor = std::min(factor, available / offsetHeight);
    }
    return factor;
}

void Gui::applyScaleToWindow(CEGUI::Window* window, const WindowScaleData& data, float layoutScale)
{
    // A window never gets larger than the screen: its absolute sizes and those of its children shrink together
    const float scale = layoutScale * getWindowFitFactor(window);
    window->setMinSize(scaleSize(data.minSize, scale));
    // A window marked with ScreenPixelMaxSize keeps its maximum size in screen pixels at every resolution and UI scale
    if(window->isUserStringDefined(SCREEN_PIXEL_MAX_SIZE_STRING))
        window->setMaxSize(data.maxSize);
    else
        window->setMaxSize(scaleSize(data.maxSize, scale));
    window->setArea(scaleRect(data.area, scale));

    if(data.hasFormattedImageSize)
        window->setText(scaleFormattedImageSizes(data.text, scale));

    if(data.hasTabHeight)
    {
        CEGUI::UDim tabHeight(data.tabHeight);
        scaleDimension(tabHeight, scale);
        static_cast<CEGUI::TabControl*>(window)->setTabHeight(tabHeight);
        CEGUI::UDim tabTextPadding(data.tabTextPadding);
        scaleDimension(tabTextPadding, scale);
        static_cast<CEGUI::TabControl*>(window)->setTabTextPadding(tabTextPadding);
    }
}

//! \brief Scales fonts and images for the display while preserving high-resolution atlas design sizes.
//! Every window registration (each menu screen, each in-game window) calls this. Rescaling a font throws away all its
//! rendered glyphs and makes every window that uses it reformat its text, which took several hundred ms per call, so
//! a font is only changed when its scaling differs from the wanted one, and the fonts are only notified when the
//! display size changed or a font was changed. The result for the fonts is the same as rescaling them every time.
void Gui::updateResourceScaling(const CEGUI::Sizef& displaySize)
{
    const CEGUI::Sizef fontNativeResolution(FONT_DESIGN_WIDTH / mUserScale,
        FONT_DESIGN_HEIGHT / mUserScale);
    bool fontsChanged = !mFontsScaled || mFontScaledDisplaySize != displaySize;
    CEGUI::FontManager::FontIterator font = CEGUI::FontManager::getSingleton().getIterator();
    while(!font.isAtEnd())
    {
        CEGUI::Font* currentFont = font.getCurrentValue();
        if(currentFont->getNativeResolution() != fontNativeResolution ||
           currentFont->getAutoScaled() != CEGUI::ASM_Min)
        {
            currentFont->setNativeResolution(fontNativeResolution);
            currentFont->setAutoScaled(CEGUI::ASM_Min);
            fontsChanged = true;
        }
        ++font;
    }

    const CEGUI::Sizef imageNativeResolution(LAYOUT_DESIGN_WIDTH / mUserScale,
        LAYOUT_DESIGN_HEIGHT / mUserScale);
    CEGUI::ImageManager::ImageIterator image = CEGUI::ImageManager::getSingleton().getIterator();
    while(!image.isAtEnd())
    {
        if(shouldScaleImage(image.getCurrentKey()))
        {
            CEGUI::BasicImage* basicImage = dynamic_cast<CEGUI::BasicImage*>(image.getCurrentValue().first);
            if(basicImage != nullptr)
            {
                const float pixelDensity = imagePixelDensity(image.getCurrentKey());
                basicImage->setNativeResolution(CEGUI::Sizef(imageNativeResolution.d_width * pixelDensity,
                    imageNativeResolution.d_height * pixelDensity));
                basicImage->setAutoScaled(CEGUI::ASM_Min);
            }
        }
        ++image;
    }

    if(fontsChanged)
        CEGUI::FontManager::getSingleton().notifyDisplaySizeChanged(displaySize);
    mFontsScaled = true;
    mFontScaledDisplaySize = displaySize;
    CEGUI::ImageManager::getSingleton().notifyDisplaySizeChanged(displaySize);
}

//! \brief Switches the file of every FreeType font between its own file and the wide font file of the language.
void Gui::applyLanguageFonts()
{
    const std::string& language = Translation::getLanguage();
    bool wide = Translation::needsWideFont(language);
    if(wide && !Ogre::ResourceGroupManager::getSingleton().resourceExistsInAnyGroup(Translation::WIDE_FONT_FILE))
    {
        OD_LOG_ERR("The font file " + Translation::WIDE_FONT_FILE + " is missing; the language " + language
            + " is shown with the own fonts");
        wide = false;
    }
    // The fonts are collected first: the own copies of the symbol windows are new fonts of the manager
    std::vector<CEGUI::Font*> fonts;
    CEGUI::FontManager::FontIterator font = CEGUI::FontManager::getSingleton().getIterator();
    while(!font.isAtEnd())
    {
        CEGUI::Font* current = font.getCurrentValue();
        ++font;
        // Only a FreeType font has a font file (Font_xmlHandler::FontTypeFreeType); a pixmap font keeps its image.
        // An own copy (getOwnFontCopy) always keeps the own file.
        if(current->getTypeName() != "FreeType")
            continue;
        fonts.push_back(current);
    }
    for(CEGUI::Font* current : fonts)
    {
        if(isOwnFontCopy(current->getName()))
            continue;
        std::map<CEGUI::String, CEGUI::String>::iterator own = mOwnFontFiles.find(current->getName());
        if(own == mOwnFontFiles.end())
        {
            own = mOwnFontFiles.insert(std::make_pair(current->getName(), current->getFileName())).first;
            mOwnFontSizes[current->getName()] =
                CEGUI::PropertyHelper<float>::fromString(current->getProperty("PointSize"));
        }
        const float ownSize = mOwnFontSizes[current->getName()];
        const CEGUI::String wanted = wide ? CEGUI::String(Translation::WIDE_FONT_FILE.c_str()) : own->second;
        if(current->getFileName() == wanted)
            continue;
        try
        {
            FontFileAccess::changeFile(*current, wanted, wide ? ownSize * Translation::WIDE_FONT_SIZE_FACTOR : ownSize);
        }
        catch(const CEGUI::Exception& e)
        {
            OD_LOG_ERR("Font " + std::string(current->getName().c_str()) + " cannot use " + std::string(wanted.c_str())
                + ": " + std::string(e.getMessage().c_str()));
            FontFileAccess::changeFile(*current, own->second, ownSize);
        }
    }
    mWideFontsActive = wide;
    for(std::map<CEGUI::Window*, const CEGUI::Font*>::const_iterator it = mSymbolWindows.begin();
        it != mSymbolWindows.end(); ++it)
        applySymbolFont(it->first);
}

//! \brief The own copy of the window's font while the wide font file is used, else the window's own font.
void Gui::applySymbolFont(CEGUI::Window* window)
{
    std::map<CEGUI::Window*, const CEGUI::Font*>::const_iterator symbol = mSymbolWindows.find(window);
    if(symbol == mSymbolWindows.end())
        return;
    if(!mWideFontsActive)
    {
        if(window->getFont(false) != symbol->second)
            window->setFont(symbol->second);
        return;
    }
    const CEGUI::Font* font = (symbol->second != nullptr) ? symbol->second : window->getFont();
    if((font == nullptr) || (font->getTypeName() != "FreeType") || isOwnFontCopy(font->getName()))
        return;
    CEGUI::Font* copy = getOwnFontCopy(*font);
    if(window->getFont(false) != copy)
        window->setFont(copy);
}

//! \brief Creates the own copy of a font once, with the own file, the own size and the scaling of the font.
CEGUI::Font* Gui::getOwnFontCopy(const CEGUI::Font& font)
{
    const CEGUI::String name = font.getName() + CEGUI::String(OWN_FONT_COPY_SUFFIX);
    CEGUI::FontManager& fonts = CEGUI::FontManager::getSingleton();
    if(fonts.isDefined(name))
        return &fonts.get(name);
    std::map<CEGUI::String, CEGUI::String>::const_iterator file = mOwnFontFiles.find(font.getName());
    std::map<CEGUI::String, float>::const_iterator size = mOwnFontSizes.find(font.getName());
    const CEGUI::String ownFile = (file != mOwnFontFiles.end()) ? file->second : font.getFileName();
    const float ownSize = (size != mOwnFontSizes.end()) ? size->second
        : CEGUI::PropertyHelper<float>::fromString(font.getProperty("PointSize"));
    CEGUI::Font& copy = fonts.createFreeTypeFont(name, ownSize, font.getProperty("Antialiased") == "true", ownFile, "",
        font.getAutoScaled(), font.getNativeResolution());
    const CEGUI::Sizef displaySize = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    copy.notifyDisplaySizeChanged(displaySize);
    return &copy;
}

//! \brief Updates the existing heart-health ring and attack blink within its painted badge texture.
void Gui::updateHeartBadge(float healthFraction, bool underAttack)
{
    std::vector<unsigned char> pixels;
    drawBadgePixels(pixels, 0, healthFraction, underAttack);
    applyPaintedBadgePixels(pixels, 0, underAttack);
    CEGUI::Texture& texture = CEGUI::System::getSingleton().getRenderer()->getTexture("ManaBadge");
    // Write into the existing texture: loadFromMemory of the Ogre renderer makes a new Ogre texture,
    // while the badge window keeps drawing the old one from its cached geometry, so the ring never changed
    texture.blitFromMemory(pixels.data(), CEGUI::Rectf(0.0f, 0.0f, static_cast<float>(PAINTED_BADGE_SIZE),
        static_cast<float>(PAINTED_BADGE_SIZE)));
    CEGUI::System::getSingleton().getDefaultGUIContext().markAsDirty();
}

CEGUI::Window* Gui::getGuiSheet(guiSheet sheet)
{
    std::map<Gui::guiSheet, CEGUI::Window*>::iterator it = mSheets.find(sheet);
    if(it != mSheets.end())
    {
        return it->second;
    }

    return nullptr;
}

void Gui::setRenderTarget(Ogre::RenderTarget& renderTarget)
{
    static_cast<CEGUI::OgreRenderer*>(CEGUI::System::getSingleton().getRenderer())
        ->setDefaultRootRenderTarget(renderTarget);
}

//! \brief Plays the click of a push button; a selection button of the rooms, traps or spells tab plays the sound of its
//! kind instead (GuiSounds::clickFamilyOf).
bool Gui::playButtonClickSound(const CEGUI::EventArgs& e)
{
    const CEGUI::WindowEventArgs* windowArgs = dynamic_cast<const CEGUI::WindowEventArgs*>(&e);
    mSoundEffectsManager->playRelativeSound(GuiSounds::clickFamilyOf((windowArgs != nullptr) ? windowArgs->window : nullptr));
    return true;
}

/* These constants are used to access the GUI element
 * NOTE: when add/remove/rename a GUI element, don't forget to change it here
 */
const std::string Gui::TEXT_KEY_PREFIX = "@";
const std::string Gui::INFO_WINDOW_TEXT = "TextDisplay";
const std::string Gui::ALLOW_CAMERA_INPUT = "AllowCameraInput";
const std::string Gui::DISPLAY_GOLD = "HorizontalPipe/GoldDisplay";
const std::string Gui::DISPLAY_MANA = "HorizontalPipe/ManaDisplay";
const std::string Gui::MINIMAP = "MiniMap";
const std::string Gui::OBJECTIVE_TEXT = "ObjectivesWindow/ObjectivesText";
const std::string Gui::MAIN_TABCONTROL = "MainTabControl";
const std::string Gui::TAB_ROOMS = "MainTabControl/Rooms";
const std::string Gui::BUTTON_TEMPLE = "MainTabControl/Rooms/TempleButton";
const std::string Gui::BUTTON_PORTAL = "MainTabControl/Rooms/PortalButton";
const std::string Gui::BUTTON_PORTAL_WAVE = "MainTabControl/Rooms/WavePortalButton";
const std::string Gui::BUTTON_DESTROY_ROOM = "MainTabControl/Rooms/DestroyRoomButton";
const std::string Gui::TAB_TRAPS = "MainTabControl/Traps";
const std::string Gui::BUTTON_DESTROY_TRAP = "MainTabControl/Traps/DestroyTrapButton";
const std::string Gui::TAB_SPELLS = "MainTabControl/Spells";
const std::string Gui::TAB_CREATURES = "MainTabControl/Creatures";
const std::string Gui::BUTTON_CREATURE_WORKER = "MainTabControl/Creatures/WorkerButton";
const std::string Gui::BUTTON_CREATURE_FIGHTER = "MainTabControl/Creatures/FighterButton";
const std::string Gui::USER_STRING_CONTEXT_HELP = "ContextHelp";
const std::string Gui::TAB_COMBAT = "MainTabControl/Combat";

const std::string Gui::MM_BACKGROUND = "Background";
const std::string Gui::MM_WELCOME_MESSAGE = "WelcomeBanner";
const std::string Gui::EXIT_CONFIRMATION_POPUP = "ConfirmExit";
const std::string Gui::EXIT_CONFIRMATION_POPUP_YES_BUTTON = "ConfirmExit/YesOption";
const std::string Gui::EXIT_CONFIRMATION_POPUP_NO_BUTTON = "ConfirmExit/NoOption";

const std::string Gui::SKM_TEXT_LOADING = "LoadingText";
const std::string Gui::SKM_BUTTON_LAUNCH = "LevelWindowFrame/LaunchGameButton";
const std::string Gui::SKM_BUTTON_BACK = "LevelWindowFrame/BackButton";
const std::string Gui::SKM_LIST_LEVEL_TYPES = "LevelWindowFrame/LevelTypeSelect";
const std::string Gui::SKM_LIST_LEVELS = "LevelWindowFrame/LevelSelect";
const std::string Gui::SKM_CHECK_RELATIONSHIPS = "LevelWindowFrame/RelationshipsCheckbox";
const std::string Gui::SKM_MAP_PREVIEW = "LevelWindowFrame/MapPreview";

const std::string Gui::MPM_TEXT_LOADING = "LoadingText";
const std::string Gui::MPM_BUTTON_SERVER = "LevelWindowFrame/ServerButton";
const std::string Gui::MPM_BUTTON_CLIENT = "LevelWindowFrame/ClientButton";
const std::string Gui::MPM_BUTTON_BACK = "LevelWindowFrame/BackButton";
const std::string Gui::MPM_LIST_LEVELS = "LevelWindowFrame/LevelSelect";
const std::string Gui::MPM_CHECK_RELATIONSHIPS = "LevelWindowFrame/RelationshipsCheckbox";
const std::string Gui::MPM_EDIT_IP = "LevelWindowFrame/IpEdit";
const std::string Gui::MPM_EDIT_NICK = "LevelWindowFrame/NickEdit";
const std::string Gui::MPM_EDIT_PORT = "LevelWindowFrame/PortEdit";

const std::string Gui::EDM_TEXT_LOADING = "LoadingText";
const std::string Gui::EDM_BUTTON_LAUNCH = "LevelWindowFrame/LaunchEditorButton";
const std::string Gui::EDM_BUTTON_BACK = "LevelWindowFrame/BackButton";
const std::string Gui::EDM_LIST_LEVELS = "LevelWindowFrame/LevelSelect";
const std::string Gui::EDM_LIST_LEVEL_TYPES = "LevelWindowFrame/LevelTypeSelect";

const std::string Gui::EDITOR = "MainTabControl";
const std::string Gui::EDITOR_LAVA_BUTTON = "MainTabControl/Tiles/LavaButton";
const std::string Gui::EDITOR_GOLD_BUTTON = "MainTabControl/Tiles/GoldButton";
const std::string Gui::EDITOR_DIRT_BUTTON = "MainTabControl/Tiles/DirtButton";
const std::string Gui::EDITOR_WATER_BUTTON = "MainTabControl/Tiles/WaterButton";
const std::string Gui::EDITOR_ROCK_BUTTON = "MainTabControl/Tiles/RockButton";
const std::string Gui::EDITOR_CLAIMED_BUTTON = "MainTabControl/Tiles/ClaimedButton";
const std::string Gui::EDITOR_GEM_BUTTON = "MainTabControl/Tiles/GemButton";
const std::string Gui::EDITOR_MANAWELL_BUTTON = "MainTabControl/Tiles/ManaWellButton";
const std::string Gui::EDITOR_FULLNESS = "HorizontalPipe/FullnessDisplay";
const std::string Gui::EDITOR_GOLD_DENSITY = "HorizontalPipe/GoldDensityDisplay";
const std::string Gui::EDITOR_CURSOR_POS ="HorizontalPipe/PositionDisplay";
const std::string Gui::EDITOR_SEAT_ID = "HorizontalPipe/SeatIdDisplay";
const std::string Gui::EDITOR_CREATURE_SPAWN = "HorizontalPipe/CreatureSpawnDisplay";
const std::string Gui::EDITOR_LEVEL_NAME = "LevelNameDisplay";
const std::string Gui::EDITOR_MAPLIGHT_BUTTON = "MainTabControl/Lights/MapLightButton";
const std::string Gui::EDITOR_BOX_MANA_BUTTON = "MainTabControl/Boxes/ManaBoxButton";
const std::string Gui::EDITOR_BOX_GOLD_BUTTON = "MainTabControl/Boxes/GoldBoxButton";
const std::string Gui::EDITOR_BOX_REVEAL_MAP_BUTTON = "MainTabControl/Boxes/RevealMapBoxButton";
const std::string Gui::EDITOR_BOX_LEVEL_UP_BUTTON = "MainTabControl/Boxes/LevelUpBoxButton";
const std::string Gui::EDITOR_BOX_HEAL_ALL_BUTTON = "MainTabControl/Boxes/HealAllBoxButton";
const std::string Gui::EDITOR_BOX_MAKE_SAFE_BUTTON = "MainTabControl/Boxes/MakeSafeBoxButton";
const std::string Gui::EDITOR_BOX_WEAKEN_WALLS_BUTTON = "MainTabControl/Boxes/WeakenWallsBoxButton";
const std::string Gui::EDITOR_BOX_STUN_WORKERS_BUTTON = "MainTabControl/Boxes/StunWorkersBoxButton";
const std::string Gui::EDITOR_BOX_RECEIVE_WORKERS_BUTTON = "MainTabControl/Boxes/ReceiveWorkersBoxButton";
const std::string Gui::EDITOR_BOX_MAKE_HAPPY_BUTTON = "MainTabControl/Boxes/MakeHappyBoxButton";
const std::string Gui::EDITOR_BOX_MAKE_UNHAPPY_BUTTON = "MainTabControl/Boxes/MakeUnhappyBoxButton";
const std::string Gui::EDITOR_BOX_KILL_CREATURES_BUTTON = "MainTabControl/Boxes/KillCreaturesBoxButton";

const std::string Gui::REM_TEXT_LOADING = "LoadingText";
const std::string Gui::REM_BUTTON_LAUNCH = "LevelWindowFrame/LaunchReplayButton";
const std::string Gui::REM_BUTTON_DELETE = "LevelWindowFrame/DeleteReplayButton";
const std::string Gui::REM_BUTTON_BACK = "LevelWindowFrame/BackButton";
const std::string Gui::REM_LIST_REPLAYS = "LevelWindowFrame/ReplaySelect";
