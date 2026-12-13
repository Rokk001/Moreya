/*!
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

#include "modes/GameMode.h"
#include "modes/RoomManagerListItem.h"
#include "render/CreaturePortrait.h"
#include "modes/MenuModeLoad.h"

#include "camera/CameraManager.h"
#include "camera/CameraInput.h"
#include "entities/Creature.h"
#include "entities/CreatureDefinition.h"
#include "entities/DirtPileEntity.h"
#include "entities/GameEntityType.h"
#include "entities/GiftBoxEntity.h"
#include "entities/InfirmaryShamanEntity.h"
#include "entities/ItemBagEntity.h"
#include "entities/ItemInstance.h"
#include "entities/RenderedMovableEntity.h"
#include "entities/Tile.h"
#include "giftboxes/GiftBoxBonus.h"
#include "game/Campaign.h"
#include "game/SandboxProgress.h"
#include "game/HandLimitRules.h"
#include "game/HeartHealthRing.h"
#include "game/Player.h"
#include "game/Skill.h"
#include "game/SkillManager.h"
#include "game/Seat.h"
#include "game/SkillType.h"
#include "gamemap/GameMap.h"
#include "gamemap/MiniMapCamera.h"
#include "gamemap/MiniMapDrawnFull.h"
#include "gamemap/Pathfinding.h"
#include "gamemap/RoomObjectBounds.h"
#include "gamemap/TileDirtSync.h"
#include "modes/GameEditorModeConsole.h"
#include "modes/InputBridge.h"
#include "network/ChatEventMessage.h"
#include "network/MultiplayerClientRules.h"
#include "network/ODClient.h"
#include "network/ODServer.h"
#include "network/ServerMode.h"
#include "render/CreatureOverlayStatus.h"
#include "render/CreatureReactions.h"
#include "render/Gui.h"
#include "render/CreaturePanel.h"
#include "render/CreaturePortrait.h"
#include "render/CreatureAppearancePicture.h"
#include "render/ODFrameListener.h"
#include "render/RenderManager.h"
#include "render/RoomAmbience.h"
#include "render/SocialWindow.h"
#include "render/WorkersWindow.h"
#include "render/GroupsWindow.h"
#include "render/TutorialWindow.h"
#include "gamemap/LevelScript.h"
#include "render/TextRenderer.h"
#include "social/PostLog.h"
#include "social/CreatureProfile.h"
#include "social/SocialGenerator.h"
#include "social/SocialProfileCache.h"
#include "rooms/Room.h"
#include "rooms/RoomCasino.h"
#include "rooms/RoomGhostRoom.h"
#include "rooms/RoomTavern.h"
#include "rooms/RoomManager.h"
#include "rooms/RoomSpa.h"
#include "rooms/RoomType.h"
#include "sound/MusicPlayer.h"
#include "sound/SoundEffectsManager.h"
#include "sound/CreatureSteps.h"
#include "sound/SoundEvents.h"
#include "spells/SpellManager.h"
#include "spells/SpellType.h"
#include "traps/Trap.h"
#include "traps/TrapManager.h"
#include "traps/TrapType.h"
#include "utils/ContentPackages.h"
#include "utils/ConfigManager.h"
#include "utils/Helper.h"
#include "utils/LogManager.h"
#include "utils/ResourceManager.h"
#include "utils/Translation.h"
#include "utils/RunLevelTest.h"
#include "utils/SelectionSize.h"
#include "utils/EdgePlaces.h"
#include "utils/Translation.h"
#include "ODApplication.h"

#include <CEGUI/CEGUI.h>
#include <CEGUI/WindowManager.h>
#include <CEGUI/ImageManager.h>
#include <CEGUI/widgets/PushButton.h>
#include <CEGUI/widgets/ToggleButton.h>
#include <CEGUI/widgets/ProgressBar.h>
#include <CEGUI/widgets/Listbox.h>
#include <CEGUI/widgets/ListboxTextItem.h>
#include <CEGUI/widgets/Scrollbar.h>
#include <CEGUI/widgets/Slider.h>
#include <CEGUI/widgets/MultiColumnList.h>
#include <algorithm>
#include <functional>
#include <iomanip>
#include <limits>
#include <sstream>

#include <OgreCamera.h>
#include <OgreRoot.h>
#include <OgreRenderWindow.h>
#include <OgreSceneNode.h>
#include <OgreViewport.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <string>
#include <functional>

//! Width of the screen border that scrolls the camera, as a fraction of the screen size
const double AUTOSCROLL_EDGE_RATIO = 0.02;
//! Value of mRaidCountdownShown while the raid panel shows that a raid group waits for the player (no countdown)
const int32_t RAID_PANEL_WAITS = -2;
//! Seconds between two refreshes of the open trap production window.
const float TRAP_PRODUCTION_REFRESH_INTERVAL = 1.0f;

// Text colours (ARGB) of the mana change next to the mana display.
const std::string MANA_GAIN_TEXT_COLOUR = "FFF0E2C0";
const std::string MANA_LOSS_TEXT_COLOUR = "FFF0E2C0";

//! Text colour of the time limit display (ARGB)
static const char* const TIME_LIMIT_COLOUR = "FFF6CB62";
//! Text colour of the time limit display during its last minute (ARGB)
static const char* const TIME_LIMIT_WARNING_COLOUR = "FFE05A4A";
//! From this many seconds left the time limit is shown in the warning colour
static const int32_t TIME_LIMIT_WARNING_SECONDS = 60;
//! The last seconds of a time limit or countdown that tick
static const int32_t TIME_LIMIT_TICK_SECONDS = 10;
//! Seconds before a hero wave at which the warning horn sounds
static const int32_t WAVE_WARNING_SECONDS = 10;
//! The heartbeat and breathing that are heard in the possessed creature
static const char* const POSSESSION_LOOP_FAMILY = "Spells/PossessLoop";
//! The handle of the running possession loop (0 = none)
static uint32_t sPossessionLoop = 0;

//! \brief Starts, moves or stops the heartbeat loop of the possession: it runs at the possessed creature while the
//! possession view is active and stops when it ends or the creature is gone.
//! \param gameMap The map of the client.
//! \param active True while the possession view is active.
//! \param creatureName The name of the possessed creature.
static void updatePossessionSound(GameMap* gameMap, bool active, const std::string& creatureName)
{
    SoundEffectsManager* sounds = SoundEffectsManager::getSingletonPtr();
    if(sounds == nullptr)
        return;

    Creature* creature = (active && (gameMap != nullptr)) ? gameMap->getCreature(creatureName) : nullptr;
    if(creature == nullptr)
    {
        if(sPossessionLoop != 0)
            sounds->stopSpatialLoop(sPossessionLoop);
        sPossessionLoop = 0;
        return;
    }

    const Ogre::Vector3& position = creature->getPosition();
    if(sPossessionLoop == 0)
        sPossessionLoop = sounds->startSpatialLoop(POSSESSION_LOOP_FAMILY, position.x, position.y, position.z);
    else
        sounds->setSpatialLoopPosition(sPossessionLoop, position.x, position.y, position.z);
}
//! Tooltip of the display while it shows a countdown that ends without a defeat
static const char* const TIME_LIMIT_TOOLTIP_COUNTDOWN = "mode.game.timelimit.countdown";
//! Tooltip of the display while it shows a time limit
static const char* const TIME_LIMIT_TOOLTIP_LIMIT = "mode.game.timelimit.limit";
//! Text key of the hover text of a blood stain on the floor
static const char* const BLOOD_HOVER_TEXT = "mode.game.hover.blood";
//! Text key of the hover text of a pile on the floor; the placeholder {creature} is the name of the creature that left it
static const char* const PILE_HOVER_TEXT = "mode.game.hover.pile";
//! Text key of the hover text of a room with its dirt stage; the placeholders are {room} and {dirt}
static const char* const ROOM_DIRT_HOVER_TEXT = "mode.game.hover.room_dirt";

//! \brief Hover text for a pile or blood stain lying on a tile: "Pile (<creature name>)" or "Blood". A pile wins when
//! both lie on the tile. The creature is named with the readable class name used in the creature windows.
//! \param tile The hovered tile.
//! \return The text, empty if no pile or blood stain lies on the tile.
static std::string getDirtPileHoverText(Tile* tile)
{
    DirtPileEntity* pile = DirtPileEntity::getEntityOnTile(tile, DirtPileKind::pile);
    if(pile == nullptr)
        pile = DirtPileEntity::getEntityOnTile(tile, DirtPileKind::bones);
    if(pile != nullptr)
    {
        std::map<std::string, std::string> values;
        values["creature"] = CreatureDefinition::getDisplayNameOf(pile->getCreatureClass());
        return Translation::tr(PILE_HOVER_TEXT, values);
    }

    if(DirtPileEntity::getEntityOnTile(tile, DirtPileKind::blood) != nullptr)
        return Translation::tr(BLOOD_HOVER_TEXT);

    return std::string();
}

//! \brief Hover text for a tile of a room whose dirt stage the server told: "<room name>. Dirt: clean / dirty / filthy".
//! \param tile The hovered tile.
//! \return The text, empty if the tile is no room tile or the dirt stage of the room is not known (or not shown for its type).
static std::string getRoomDirtHoverText(Tile* tile)
{
    Room* room = tile->getCoveringRoom();
    if((room == nullptr) || (RoomAmbience::getSingletonPtr() == nullptr))
        return std::string();

    const uint32_t stage = RoomAmbience::getSingleton().getRoomDirtStage(room->getName());
    if(stage == 0)
        return std::string();

    std::map<std::string, std::string> values;
    values["room"] = RoomManager::getRoomReadableName(room->getType());
    values["dirt"] = TileDirtSync::stageText(stage);
    return Translation::tr(ROOM_DIRT_HOVER_TEXT, values);
}

// Message tabs are laid out in units of the message queue height; the queue is designed
// for tabs of this height in pixels.
const float MESSAGE_QUEUE_DESIGN_HEIGHT = 52.0f;
const float MESSAGE_TAB_DESIGN_WIDTH = 32.0f;
const float MESSAGE_TAB_DESIGN_SPACING = 36.0f;
//! Speed at which a new message tab slides in, in queue heights per second.
const float MESSAGE_TAB_SLIDE_SPEED = 12.5f;
//! Unread message tabs glow calmly: the warm frame glow swells and fades once per period in seconds, between
//! the lowest and highest opacity. Read tabs show no glow. Every tab keeps one picture, so the "i" never moves.
const float MESSAGE_GLOW_PERIOD = 2.4f;
const float MESSAGE_GLOW_MIN_ALPHA = 0.30f;
const float MESSAGE_GLOW_MAX_ALPHA = 0.75f;
//! RGB part (hex) of the glow colour of unread message tabs, the warm gold of the selected room button.
const std::string MESSAGE_GLOW_RGB = "FFD060";
//! The glow colour of a read message tab: fully transparent.
const std::string MESSAGE_NO_GLOW = "00FFFFFF";
//! The one picture of every message tab, read or unread.
const std::string MESSAGE_TAB_IMAGE = "OpenDungeonsIcons/NavigationMessagesRead";

//! \brief Returns the glow colour (CEGUI ARGB hex) of a message tab.
//! \param read True once the message was read; a read tab has no glow.
//! \param glowTime Time within the glow period in seconds.
//! The opacity of an unread tab follows a smooth cosine wave between MESSAGE_GLOW_MIN_ALPHA and
//! MESSAGE_GLOW_MAX_ALPHA, without jumps.
static std::string messageTabGlowColour(bool read, float glowTime)
{
    if(read)
        return MESSAGE_NO_GLOW;
    const float wave = 0.5f - 0.5f * std::cos(glowTime / MESSAGE_GLOW_PERIOD * 2.0f * 3.14159265f);
    const float alpha = MESSAGE_GLOW_MIN_ALPHA + (MESSAGE_GLOW_MAX_ALPHA - MESSAGE_GLOW_MIN_ALPHA) * wave;
    const int alphaByte = std::max(0, std::min(255, static_cast<int>(alpha * 255.0f + 0.5f)));
    std::stringstream colour;
    colour << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << alphaByte << MESSAGE_GLOW_RGB;
    return colour.str();
}

// The hand feedback is laid out for an action icon of this unscaled width; all offsets
// below are in pixels at that size and scale with the icon.
const float HAND_ACTION_ICON_DESIGN_SIZE = 50.0f;
const float POINTER_TEXT_OFFSET_X = 145.0f;
const float POINTER_TEXT_OFFSET_Y = 24.0f;
const float ACTION_ICON_OFFSET_X = 90.0f;
const float ACTION_ICON_OFFSET_Y = 8.0f;
const float HELD_CREATURE_ICON_OFFSET_Y = 58.0f;
const float HELD_CREATURE_ICON_SIZE = 32.0f;
const size_t HELD_CREATURE_ICONS_PER_ROW = 4;

//! Distance in pixels between the mouse cursor and the detail view shown next to it on the full map.
const float MAP_DETAIL_CURSOR_OFFSET = 12.0f;

//! Elapsed time reported to the minimap when it is redrawn right after a zoom change.
const float MINIMAP_ZOOM_REFRESH_SECONDS = 0.5f;

//! Character height of the pointer info text at unscaled GUI size, as set when its text box is created.
const float POINTER_TEXT_BASE_HEIGHT = 16.0f;

//! Name of the crossed-out hand picture (a text-free placeholder until it is replaced under the same name).
const char* const HAND_COOLDOWN_ICON_IMAGE = "HandCooldown/NoPickup";
//! Side of the hand cooldown prohibition picture (HL2, K5) at unscaled GUI size.
const float HAND_COOLDOWN_ICON_SIZE = 48.0f;
//! Character height of the cooldown number under the picture at unscaled GUI size.
const float HAND_COOLDOWN_NUMBER_HEIGHT = 24.0f;
//! Height above the ground, in tiles, of the point of a hovered creature on which the prohibition picture is centred.
const float HAND_COOLDOWN_CREATURE_HEIGHT = 1.4f;
//! Width of one character of the hand cooldown number as a share of its height (an upper bound for the overlay font),
//! used to centre the number under the picture and keep it inside the screen.
const float HAND_COOLDOWN_CHAR_WIDTH_SHARE = 0.6f;

//! Degrees the camera orbits per pixel of mouse movement while X or the middle mouse button is held.
const float MOUSE_ORBIT_DEGREES_PER_PIXEL = 0.25f;

//! Zoom distance per pixel of vertical mouse movement while Z is held.
const float MOUSE_ZOOM_PER_PIXEL = 0.025f;

//! Wheel units OIS reports per notch.
const float OIS_WHEEL_UNITS_PER_NOTCH = 120.0f;

//! Degrees per second the keys change the view in the user camera window.
const float USER_VIEW_ADJUST_SPEED = 90.0f;

//! Seconds the right mouse button must be held to drop all held creatures instead of one.
const float HAND_DROP_ALL_HOLD_DURATION = 0.35f;
const std::string DEFEAT_EXPLOSION_EFFECT_NAME = "DefeatHeartExplosion";
//! The particle systems of the heart burst (particles/HeartExplosion.particle), all created at the burst
const size_t DEFEAT_BURST_EFFECT_COUNT = 4;
const std::string DEFEAT_BURST_EFFECT_NAMES[DEFEAT_BURST_EFFECT_COUNT] = {DEFEAT_EXPLOSION_EFFECT_NAME, "DefeatHeartExplosionFlash", "DefeatHeartExplosionSparks", "DefeatHeartExplosionSmoke"};
const std::string DEFEAT_BURST_EFFECT_SCRIPTS[DEFEAT_BURST_EFFECT_COUNT] = {"HeartExplosion", "HeartExplosionFlash", "HeartExplosionSparks", "HeartExplosionSmoke"};
const std::string DEFEAT_SWIRL_EFFECT_NAME = "DefeatSwirl";
const std::string DEFEAT_CAMERA_MARKER_IMAGE = "OpenDungeonsIcons/CameraIcon";
const std::string DEFEAT_FIRST_SUBTITLE = "mode.game.defeat.first";
const std::string DEFEAT_SECOND_SUBTITLE = "mode.game.defeat.second";
const std::string DEFEAT_DEBRIEFING_ELAPSED = "mode.game.defeat.elapsed";

//! \brief Number of possession skill keys in one row: 1 to 9 and 0 give the skill slots 0 to 9, the same keys with
//! Shift held the slots 10 to 19 (the skills other than the basic attack, in the skill order of the creature)
const uint32_t POSSESSION_SKILL_KEYS_PER_ROW = 10;
//! \brief The possession skill keys in slot order
const OIS::KeyCode POSSESSION_SKILL_KEYS[POSSESSION_SKILL_KEYS_PER_ROW] = {OIS::KC_1, OIS::KC_2, OIS::KC_3, OIS::KC_4,
    OIS::KC_5, OIS::KC_6, OIS::KC_7, OIS::KC_8, OIS::KC_9, OIS::KC_0};
//! \brief The crosshair in the middle of the screen while possessing: its text box, its symbol and its height as a
//! share of the window height (never smaller than POSSESSION_CROSSHAIR_MIN_HEIGHT pixels)
const std::string POSSESSION_CROSSHAIR_TEXT = "PossessionCrosshair";
const std::string POSSESSION_CROSSHAIR_SYMBOL = "+";
const float POSSESSION_CROSSHAIR_HEIGHT_SHARE = 0.04f;
const float POSSESSION_CROSSHAIR_MIN_HEIGHT = 16.0f;
//! \brief The windows of the skill bar of the possession view (possession view A): the bar, its stone and iron frame,
//! the slots (name + slot index) with their recovery and key, and the plate at the right end that names Esc
const char* const POSSESSION_BAR_WINDOW = "PossessionBar";
const char* const POSSESSION_BAR_FRAME = "Frame";
const char* const POSSESSION_BAR_SLOT = "Slot";
const char* const POSSESSION_BAR_RECOVERY = "Recovery";
const char* const POSSESSION_BAR_KEY = "Key";
const char* const POSSESSION_BAR_EXIT_PLATE = "ExitPlate";
//! \brief Text of the exit plate: Esc is the only way out of the creature
const char* const POSSESSION_BAR_EXIT_TEXT = "mode.game.possession.exit";
//! \brief The bar is made of the stone of the keeper's screen, darkened to the black iron of the game bar
const char* const POSSESSION_BAR_SURFACE = "ODHudSurface/Stone";
const char* const POSSESSION_BAR_SURFACE_COLOUR = "FF5A5652";
//! \brief Colour of the key under a slot
const char* const POSSESSION_BAR_KEY_COLOUR = "tl:FFF9DAB0 tr:FFF9DAB0 bl:FFF9DAB0 br:FFF9DAB0";
//! \brief The recovery of a slot looks like the recovery of a spell button of the game bar
const char* const POSSESSION_BAR_RECOVERY_IMAGE = "OpenDungeonsSkin/SelectionBrush";
const char* const POSSESSION_BAR_RECOVERY_ALPHA = "0.2";
//! \brief Icon of a slot whose image is not defined
const char* const POSSESSION_BAR_GENERAL_ICON = "OpenDungeonsIcons/SkillIcon";
//! \brief Squared length below which the possession movement direction counts as "not moving"
const float POSSESSION_MIN_DIRECTION_SQUARED_LENGTH = 0.0001f;
//! \brief Dot product of the old and the new movement direction below which the direction counts as changed
const float POSSESSION_DIRECTION_CHANGE_DOT = 0.99f;
//! \brief Seconds after which the current movement direction is sent again while the player keeps moving
const float POSSESSION_MOVE_RESEND_SECONDS = 0.5f;
//! \brief Minimum seconds between two sent changes of the movement direction
const float POSSESSION_MOVE_MIN_SEND_SECONDS = 0.1f;

//! \brief Returns the possession skill slot of a key: 1 to 9 and 0 give the slots 0 to 9, with Shift held 10 to 19.
//! Returns -1 for a key that is no skill key.
//! \param key The key pressed or released.
//! \param shift Whether Shift is held.
static int32_t getPossessionSkillSlot(OIS::KeyCode key, bool shift)
{
    for(uint32_t index = 0; index < POSSESSION_SKILL_KEYS_PER_ROW; ++index)
    {
        if(POSSESSION_SKILL_KEYS[index] != key)
            continue;

        return static_cast<int32_t>(shift ? (index + POSSESSION_SKILL_KEYS_PER_ROW) : index);
    }
    return -1;
}

//! \brief Time between two left button requests while the button is held during a possession: one game turn, the
//! server does at most one work step per turn.
static std::chrono::steady_clock::duration getPossessionAttackRepeat()
{
    return std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::duration<double>(1.0 / ODApplication::turnsPerSecond));
}

//! Returns the autoscroll strength for one screen axis: 0 away from the border, growing linearly
//! to 1 on the outermost pixel. minimumEdge selects the left/top border instead of the right/bottom one.
static double getAutoscrollIntensity(int mousePosition, int screenSize, bool minimumEdge)
{
    if(screenSize <= 1)
        return 0.0;

    const double edgeSize = AUTOSCROLL_EDGE_RATIO * screenSize;
    const int distanceFromEdge = minimumEdge ? mousePosition : screenSize - 1 - mousePosition;
    return std::max(0.0, std::min(1.0, (edgeSize - distanceFromEdge) / edgeSize));
}

//! Colours of the research tree (CEGUI ARGB strings). The state icon colours mark finished,
//! impossible and running research, the frame colours the research level and the link colours
//! whether the prerequisites of a path are complete.
static const std::string RESEARCH_ICON_COLOUR_DONE = "FF3CB46E";
static const std::string RESEARCH_ICON_COLOUR_UNAVAILABLE = "FFC4472A";
static const std::string RESEARCH_ICON_COLOUR_WORKING = "FFC8A030";
static const std::string RESEARCH_FRAME_COLOUR_NONE = "00FFFFFF";
static const std::string RESEARCH_FRAME_COLOUR_SILVER = "FFCDD3DC";
static const std::string RESEARCH_FRAME_COLOUR_GOLD = "FFFFC947";
static const std::string RESEARCH_LINK_COLOUR_READY = "FFE8862E";
static const std::string RESEARCH_LINK_COLOUR_WAITING = "FF6E5232";
//! Research level at which a node gets the silver frame and the one with the gold frame; level 1 keeps the plain tile
static const uint32_t RESEARCH_LEVEL_SILVER = 2;
static const uint32_t RESEARCH_LEVEL_GOLD = 3;
//! Layout of the research tree: the widest share of the page width a node may take, the share of the page height
//! left free above the first and below the last row, the least number of rows a page is laid out for, the bar
//! thickness of a path as a share of the page width, the free pixels kept between a bar and a node, and the most
//! bars one path is made of (across and down for every tier it spans, plus the first bar down)
static const float RESEARCH_NODE_MAX_WIDTH = .22f;
static const float RESEARCH_TREE_TOP = .055f;
static const float RESEARCH_TREE_BOTTOM = .02f;
static const uint32_t RESEARCH_TREE_MIN_ROWS = 4;
static const float RESEARCH_LINK_BAR_WIDTH = .012f;
static const float RESEARCH_LINK_CLEARANCE = 3.0f;
static const unsigned RESEARCH_LINK_MAX_BARS = 9;
//! Campaign level marks, in the research tree and in the build navigation: the padlock laid over the darkened real
//! icon of an entry the level allows but the keeper has not researched yet, the question mark that stands in place of
//! the icon of an entry the level forbids, the colour of a darkened real icon, and the properties that draw the
//! padlock (LockImage of OD/ResearchButton, MarkImage and IconColour of OD/GameTabButton)
static const std::string RESEARCH_LOCK_IMAGE = "SkillLockMarks/Padlock";
static const std::string NAVIGATION_PLACEHOLDER_IMAGE = "SkillLockMarks/QuestionPlaceholder";
static const std::string MARK_LOCKED_ICON_COLOUR = "FF666666";
static const std::string RESEARCH_LOCK_PROPERTY = "LockImage";
static const std::string NAVIGATION_MARK_PROPERTY = "MarkImage";
static const std::string NAVIGATION_ICON_COLOUR_PROPERTY = "IconColour";
//! User strings: the real icon of a build navigation button and of a research field, kept while the question mark is
//! shown, and whether a build navigation button carries a mark and so builds nothing ("true" or "false"; read by the
//! selectors in GameEditorModeBase.cpp)
static const std::string NAVIGATION_REAL_IMAGE = "NavigationRealImage";
static const std::string RESEARCH_REAL_IMAGE = "ResearchRealImage";
static const std::string NAVIGATION_LOCKED = "NavigationLocked";
//! Path of the trap and door page of the build navigation: its entries need a built Workshop in a campaign level
static const std::string NAVIGATION_PATH_TRAPS = "MainTabControl/Traps/";

//! \brief Returns the frame colour of a research node: gold from the gold level, silver at the silver level, otherwise none.
//! \param level The research level of the node.
static const std::string& getResearchFrameColour(uint32_t level)
{
    if(level >= RESEARCH_LEVEL_GOLD)
        return RESEARCH_FRAME_COLOUR_GOLD;
    if(level == RESEARCH_LEVEL_SILVER)
        return RESEARCH_FRAME_COLOUR_SILVER;
    return RESEARCH_FRAME_COLOUR_NONE;
}

//! \brief Returns the tile image of a research node for its state: working, queued, learned or locked.
//! \param state The research state of the node ("Researching", "Queued" or another one).
//! \param level The research level of the node, above 0 means learned.
static std::string getResearchTileImage(const std::string& state, uint32_t level)
{
    if(state == "Unavailable")
        return "OpenDungeonsSkin/ResearchTileLocked";
    if(state == "Researching")
        return "OpenDungeonsSkin/ResearchTileWorking";
    if(state == "Queued")
        return "OpenDungeonsSkin/ResearchTileQueued";
    if(level > 0)
        return "OpenDungeonsSkin/ResearchTileLearned";
    return "OpenDungeonsSkin/ResearchTileLocked";
}

//! \brief Whether the window under the mouse stops edge scrolling. Windows opt out of this
//! with the user string AllowEdgeScrolling set to true on themselves or on a parent.
static bool blocksEdgeScrolling(CEGUI::Window* window)
{
    if(window == nullptr || window->getName() == "Root")
        return false;

    for(CEGUI::Window* parent = window; parent != nullptr; parent = parent->getParent())
    {
        if(parent->isUserStringDefined("AllowEdgeScrolling") &&
           parent->getUserString("AllowEdgeScrolling") == "true")
            return false;
    }
    return true;
}

//! \brief Tells whether the tile shows a room of the given type. The client only knows the tile
//! visuals of rooms (rooms are server objects), and bridges are told apart by their mesh.
static bool tileMatchesRoomType(const Tile& tile, RoomType type)
{
    switch(type)
    {
        case RoomType::dungeonTemple:
            return tile.getTileVisual() == TileVisual::dungeonTempleRoom;
        case RoomType::dormitory:
            return tile.getTileVisual() == TileVisual::dormitoryRoom;
        case RoomType::treasury:
            return tile.getTileVisual() == TileVisual::treasuryRoom;
        case RoomType::portal:
            return tile.getTileVisual() == TileVisual::portalRoom;
        case RoomType::workshop:
            return tile.getTileVisual() == TileVisual::workshopRoom;
        case RoomType::trainingHall:
            return tile.getTileVisual() == TileVisual::trainingHallRoom;
        case RoomType::library:
            return tile.getTileVisual() == TileVisual::libraryRoom;
        case RoomType::hatchery:
            return tile.getTileVisual() == TileVisual::hatcheryRoom;
        case RoomType::crypt:
            return tile.getTileVisual() == TileVisual::cryptRoom;
        case RoomType::ghostRoom:
            return tile.getTileVisual() == TileVisual::ghostRoom;
        case RoomType::portalWave:
            return tile.getTileVisual() == TileVisual::portalWaveRoom;
        case RoomType::prison:
            return tile.getTileVisual() == TileVisual::prisonRoom;
        case RoomType::bridgeWooden:
            return tile.getHasBridge() && tile.getMeshName() == "WoodBridge.mesh";
        case RoomType::bridgeStone:
            return tile.getHasBridge() && tile.getMeshName() == "StoneBridge.mesh";
        case RoomType::arena:
            return tile.getTileVisual() == TileVisual::arenaRoom;
        case RoomType::casino:
            return tile.getTileVisual() == TileVisual::casinoRoom;
        case RoomType::merchant:
            return tile.getTileVisual() == TileVisual::merchantRoom;
        case RoomType::torture:
            return tile.getTileVisual() == TileVisual::tortureRoom;
        case RoomType::guardRoom:
            return tile.getTileVisual() == TileVisual::guardRoom;
        case RoomType::temple:
            return tile.getTileVisual() == TileVisual::templeRoom;
        case RoomType::toilet:
            return tile.getTileVisual() == TileVisual::toiletRoom;
        case RoomType::tavern:
            return tile.getTileVisual() == TileVisual::tavernRoom;
        case RoomType::spa:
            return tile.getTileVisual() == TileVisual::spaRoom;
        default:
            return false;
    }
}

//! \brief The pointer movement in pixels up to which a middle button press and release is a click, not a camera rotation
//! (measured from where the button went down, scaled with the display height, so that the hand jitter of a
//! click on a high resolution screen does not count as a drag)
const float MIDDLE_CLICK_MAX_DRAG = 6.0f;
//! \brief A creature is picked by a middle click if the pointer ray passes it within this distance (in tiles)
const float MIDDLE_CLICK_PICK_RADIUS = 0.7f;
//! \brief Height above the floor at which the pointer ray is checked against creatures and other entities
const float MIDDLE_CLICK_BODY_HEIGHT = 0.4f;
//! \brief Display height for which MIDDLE_CLICK_MAX_DRAG is meant, the allowed drag grows above it
const float MIDDLE_CLICK_REFERENCE_DISPLAY_HEIGHT = 1080.0f;
//! \brief Number of points after the first one at which the pointer ray is sampled to find the tiles it crosses
const int MIDDLE_CLICK_RAY_STEPS = 6;
//! \brief Distance in height between two of those points
const float MIDDLE_CLICK_RAY_STEP_HEIGHT = 0.25f;

//! \brief Font of the research level counter under a node of the research tree
const std::string SKILL_BADGE_FONT_NORMAL = "MedievalSharp-10";
//! \brief Smaller font of the research level counter, used where the nodes of a row are close together
const std::string SKILL_BADGE_FONT_SMALL = "MedievalSharp-8";
//! \brief Free space in pixels that the counter text needs on top of its width before it counts as fitting below a node
const float SKILL_BADGE_NODE_GAP = 16.0f;
//! \brief Horizontal padding in pixels added to the counter text width to get the width of the counter window
const float SKILL_BADGE_WIDTH_PADDING = 8.0f;

//! \brief Connects game controls, room windows and both entry points to the existing objectives window.
//! \brief Connects game controls, including the scroll button for the existing objectives window.
//! \brief Connects game controls, objectives scrolling and stored specials excluding item boxes.
//! \brief Connects the button of the raid countdown that opens the Moreya gate early.
//! \brief Creates the tutorial window of a campaign level.
GameMode::GameMode(ModeManager *modeManager):
    GameEditorModeBase(modeManager, ModeManager::GAME, modeManager->getGui().getGuiSheet(Gui::guiSheet::inGameMenu)),
    mDigSetBool(false),
    mIndexEvent(0),
    mSettings(mRootWindow, modeManager->getGui(), false, true),
    mSandboxHeroLevel(static_cast<uint32_t>(ConfigManager::getSingleton().getSandboxHeroLevelMin())),
    mIsSkillWindowOpen(false),
    mIsLibraryLostShown(false),
    mCurrentSkillType(SkillType::nullSkillType),
    mCurrentSkillProgress(0.0),
    mPreviousMousePosition(MouseMoveEvent{0, 0}),
    mMiddleDragDistance(0.0f),
    mMiddlePressX(0.0f),
    mMiddlePressY(0.0f),
    mCasinoX(-1),
    mCasinoY(-1),
    mCasinoPayout(1),
    mInfirmaryThreshold(ConfigManager::getSingleton().getRoomConfigInt32("InfirmaryDischargeDefaultPercent")),
    mTavernX(-1),
    mTavernY(-1),
    mTavernPayer(0),
    mSpaX(-1),
    mSpaY(-1),
    mSpaPayer(0),
    showTileDebugWindow(false),
    config(ConfigManager::getSingleton())
{
    // Raise newly opened game dialogs above the HUD and older dialogs.
    for(size_t index = 0; index < mRootWindow->getChildCount(); ++index)
    {
        CEGUI::Window* window = mRootWindow->getChildAtIdx(index);
        if(dynamic_cast<CEGUI::FrameWindow*>(window) == nullptr)
            continue;
        addEventConnection(window->subscribeEvent(CEGUI::Window::EventShown,
            CEGUI::Event::Subscriber(&GameMode::raiseShownDialog, this)));
    }

    addEventConnection(mRootWindow->getChild("MiniMapZoomButton")->subscribeEvent(
        CEGUI::Window::EventMouseClick, CEGUI::Event::Subscriber(&GameMode::zoomMiniMap, this)));
    addEventConnection(mRootWindow->getChild(Gui::DISPLAY_MANA)->getChild("Icon")->subscribeEvent(
        CEGUI::Window::EventMouseClick, CEGUI::Event::Subscriber(&GameMode::clickHeartBadge, this)));
    addEventConnection(mRootWindow->getChild("ResearchButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::toggleSkillWindow, this)));
    // The workshop production page is opened from the game bar: Room Manager button, workshop row.
    initializeRoomManager();

    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/Orders")->subscribeEvent(
        CEGUI::MultiColumnList::EventSelectionChanged, CEGUI::Event::Subscriber(&GameMode::updateTrapProductionButtons, this)));
    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/MoveUp")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::moveTrapProductionOrderEarlier, this)));
    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/MoveDown")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::moveTrapProductionOrderLater, this)));
    addEventConnection(mRootWindow->getChild("MapWindow")->subscribeEvent(
        CEGUI::FrameWindow::EventCloseClicked, CEGUI::Event::Subscriber(&GameMode::closeMap, this)));
    addEventConnection(mRootWindow->getChild("MapWindow")->subscribeEvent(
        CEGUI::Window::EventHidden, CEGUI::Event::Subscriber(&GameMode::closeMap, this)));
    addEventConnection(mRootWindow->getChild("MapWindow")->subscribeEvent(
        CEGUI::Window::EventMouseClick, CEGUI::Event::Subscriber(&GameMode::clickMap, this)));
    addEventConnection(mRootWindow->getChild("MapWindow/MapImage")->subscribeEvent(
        CEGUI::Window::EventMouseClick, CEGUI::Event::Subscriber(&GameMode::clickMap, this)));
    // The user cameras are defined from the settings navigation window (initializeSettingsNavigation).
    addEventConnection(mRootWindow->getChild("UserCamerasWindow")->subscribeEvent(
        CEGUI::FrameWindow::EventCloseClicked, CEGUI::Event::Subscriber(&GameMode::closeUserCameras, this)));
    for(unsigned int slot = 0; slot < 3; ++slot)
    {
        CEGUI::Window* button = mRootWindow->getChild("UserCamerasWindow/Camera" + Helper::toString(slot + 1));
        button->setID(slot);
        addEventConnection(button->subscribeEvent(CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::selectUserCamera, this)));
    }
    for(uint32_t special = static_cast<uint32_t>(GiftBoxType::skill) + 1;
        special < static_cast<uint32_t>(GiftBoxType::item); ++special)
    {
        CEGUI::Window* button = mRootWindow->getChild("SpecialsPanel/Special" + Helper::toString(special));
        button->setID(special);
        addEventConnection(button->subscribeEvent(CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::useSpecial, this)));
    }
    addEventConnection(mRootWindow->getChild("UserCamerasWindow/Store")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::storeUserCamera, this)));

    // Set per default the input on the map
    initializeSettingsNavigation();
    mModeManager->getInputManager().mMouseDownOnCEGUIWindow = false;

    ODFrameListener::getSingleton().getCameraManager()->setDefaultView();

    CEGUI::Window* guiSheet = mRootWindow;

    addEventConnection(guiSheet->getChild("QueryButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::toggleQuery, this)));

    addEventConnection(guiSheet->getChild("SellButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::toggleSell, this)));
    addEventConnection(guiSheet->getChild("PanelToggleButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::toggleControlPanel, this)));
    addEventConnection(guiSheet->getChild("GameEventText/Close")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::onEventCloseClicked, this)));
    addEventConnection(guiSheet->getChild("GameEventText/Dismiss")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::onEventDismissClicked, this)));
    guiSheet->getChild("GameEventText")->hide();

    SkillManager::listAllRooms(std::bind(&GameMode::connectRoomButton, this,
        std::placeholders::_1, std::placeholders::_2));

    //Help window
    addEventConnection(
        guiSheet->getChild("GameOptionsWindow/HelpButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::toggleHelpWindow, this)
        )
    );

    //Objectives window
    addEventConnection(
        guiSheet->getChild("GoalsButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::toggleObjectivesWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("ObjectivesWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::hideObjectivesWindow, this)
        )
    );

    initializeMerchantWindow();

    // Ghost room keeper controls now live on the selected Room Manager page.

    // The Room Manager owns the shared frame and close action for these controls.

    const char* const ghostProducts[] = {"GhostProductButton", "Product1", "Product2"};
    for(const char* product : ghostProducts)
        addEventConnection(guiSheet->getChild(std::string("RoomManagerWindow/Pages/GhostPage/") + product)->subscribeEvent(
            CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::cycleGhostProduct, this)));
    addEventConnection(guiSheet->getChild("RoomManagerWindow/Pages/CasinoPage/MoneyButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::cycleCasinoPayout, this)));
    addEventConnection(guiSheet->getChild("RoomManagerWindow/Pages/GhostPage/GhostReviveButton")->subscribeEvent(
        CEGUI::ToggleButton::EventSelectStateChanged, CEGUI::Event::Subscriber(&GameMode::toggleGhostRevive, this)));

    //Casino payout window

    addEventConnection(
        guiSheet->getChild("RoomManagerWindow/Pages/CasinoPage/CasinoPayoutButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::cycleCasinoPayout, this)
        )
    );

    //Tavern window

    addEventConnection(
        guiSheet->getChild("RoomManagerWindow/Pages/TavernPage/PayerButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::cycleTavernPayer, this)
        )
    );

    //Spa window

    addEventConnection(
        guiSheet->getChild("RoomManagerWindow/Pages/SpaPage/SpaPayerButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::cycleSpaPayer, this)
        )
    );

    // Sandbox panel
    addEventConnection(
        guiSheet->getChild("SandboxButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::toggleSandboxWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::hideSandboxWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxWindow/HeroLevelButton")->subscribeEvent(
            CEGUI::Window::EventMouseClick,
            CEGUI::Event::Subscriber(&GameMode::onSandboxHeroLevelClicked, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxWindow/TakeHeroButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::takeSandboxHero, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxWindow/SingleInvasionButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::startSandboxSingleInvasion, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxWindow/ContinualInvasionButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::startSandboxContinualInvasion, this)
        )
    );
    // The button of the raid countdown opens the Moreya gate early
    addEventConnection(
        guiSheet->getChild("RaidPanel/OpenGateButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::openRaidGate, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxRealmWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::onSandboxStay, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxRealmWindow/NextRealmButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::onSandboxNextRealm, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SandboxRealmWindow/StayButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::onSandboxStay, this)
        )
    );

    //Player settings: the player information window is gone; its setting "KO enemy creatures instead of killing"
    //is on the Game page of the settings window, which shows the seat value and sends a change on Apply.
    mSettings.setKoCreaturesSetting(std::bind(&GameMode::isLocalKoCreaturesEnabled, this),
        std::bind(&GameMode::requestKoCreaturesSetting, this, std::placeholders::_1));

    // The skill tree window
    addEventConnection(
        guiSheet->getChild("SkillTreeWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::hideSkillWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SkillTreeWindow/AutoFill")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::autoFillSkillWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SkillTreeWindow/UnselectAll")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::unselectAllSkillWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SkillTreeWindow/CancelButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::hideSkillWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("SkillTreeWindow/ApplyButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::applySkillWindow, this)
        )
    );

    // The Game Option menu events
    addEventConnection(
        guiSheet->getChild("OptionsButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::toggleOptionsWindow, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("GameOptionsWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::closeOptionsWindow, this)
        )
    );
    addEventConnection(guiSheet->getChild("GameOptionsWindow/EndGameButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::showEndGameFromOptions, this)));
    addEventConnection(guiSheet->getChild("GameOptionsWindow/BackButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::showOptionsWindow, this)));
    addEventConnection(guiSheet->getChild("GameOptionsWindow/ContinueButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::hideOptionsWindow, this)));
    // Objectives and the skill tree are opened from the game bar (GoalsButton, ResearchButton).
    addEventConnection(guiSheet->getChild("GameOptionsWindow/LoadGameButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::loadGame, this)));

    CEGUI::Window* saveGameButtonWindow = guiSheet->getChild("GameOptionsWindow/SaveGameButton");
    addEventConnection(
        saveGameButtonWindow->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::saveGame, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("GameOptionsWindow/SettingsButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::showSettingsFromOptions, this)
        )
    );
    CEGUI::Window* restartLevelButtonWindow = guiSheet->getChild("GameOptionsWindow/RestartLevelButton");
    addEventConnection(
        restartLevelButtonWindow->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::showRestartLevelFromOptions, this)
        )
    );
    // Only a game started from a level file by this instance can be restarted
    restartLevelButtonWindow->setEnabled(ODServer::getSingleton().isConnected() &&
        ODServer::getSingleton().getServerMode() == ServerMode::ModeGameSinglePlayer);
    addEventConnection(
        guiSheet->getChild("GameOptionsWindow/QuitGameButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::showQuitMenuFromOptions, this)
        )
    );
    addEventConnection(
        guiSheet->getChild("GameOptionsWindow/ExitGameButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::showExitApplicationFromOptions, this)
        )
    );

    //Exit confirmation box
    addEventConnection(
        guiSheet->getChild(Gui::EXIT_CONFIRMATION_POPUP_YES_BUTTON)->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::onClickYesQuitMenu, this)
        )
    );

    //Exit confirmation box
    std::function<bool(const CEGUI::EventArgs&)> cancelExitWindow =
          [this](const CEGUI::EventArgs&)
          {
                  popupExit(false);
                  return true;
          };
    addEventConnection(
        guiSheet->getChild(Gui::EXIT_CONFIRMATION_POPUP_NO_BUTTON)->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(cancelExitWindow)
        )
    );
    addEventConnection(
        guiSheet->getChild("ConfirmExit")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(cancelExitWindow)
        )
    );

    // Help window
    addEventConnection(
        guiSheet->getChild("GameHelpWindow")->subscribeEvent(
            CEGUI::FrameWindow::EventCloseClicked,
            CEGUI::Event::Subscriber(&GameMode::hideHelpWindow, this)
        )
    );

    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/PayerButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::cycleInfirmaryPayer, this)));
    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/HealButton")->subscribeEvent(
        CEGUI::ToggleButton::EventSelectStateChanged, CEGUI::Event::Subscriber(&GameMode::toggleInfirmaryHealing, this)));
    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/Minus")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::changeInfirmaryThreshold, this)));
    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/Plus")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::changeInfirmaryThreshold, this)));
    CEGUI::MultiColumnList* patients = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/PatientList"));
    while(patients->getColumnCount() > 0)
        patients->removeColumn(0);
    patients->addColumn("", 0, CEGUI::UDim(0.95f, 0));
    patients->setUserSortControlEnabled(false);
    patients->setSelectionMode(CEGUI::MultiColumnList::SelectionMode::RowSingle);
    addEventConnection(patients->subscribeEvent(CEGUI::Window::EventMouseClick,
        CEGUI::Event::Subscriber(&GameMode::selectInfirmaryPatient, this)));

    // Set the help window text
    setHelpWindowText();

    SkillManager::connectSkills(this, mRootWindow);

    syncTabButtonTooltips(Gui::MAIN_TABCONTROL);
    setCreatureGroupTooltips();
    std::function<void()> languageListener = std::bind(&GameMode::onLanguageChanged, this);
    mLanguageListener = Translation::addListener(languageListener);
    mCreaturePanel.reset(new CreaturePanel(*mGameMap, modeManager->getGui(),
        mRootWindow->getChild(Gui::TAB_CREATURES)));

    // Dungeonbook: start page with creature list and feed, and the pages of one creature
    mSocialWindow.reset(new SocialWindow(mRootWindow, *mGameMap));
    // Workers window: fixed workers per job, mode, priority and carry order
    mWorkersWindow.reset(new WorkersWindow(mRootWindow, *mGameMap));
    // Group window: groups, members, unassigned fighters, automatic or manual mode and the manual editing
    mGroupsWindow.reset(new GroupsWindow(mRootWindow, *mGameMap));
    // Tutorial window of a campaign level: the server sends its steps and hints, the buttons report back
    std::function<void(const std::string&)> tutorialContinue = std::bind(&GameMode::onTutorialContinue, this,
        std::placeholders::_1);
    std::function<void()> tutorialSkip = std::bind(&GameMode::onTutorialSkip, this);
    mTutorialWindow.reset(new TutorialWindow(mRootWindow, modeManager->getGui(), tutorialContinue, tutorialSkip));

    addEventConnection(mRootWindow->getChild("RoomManagerWindow/Pages/AlchemyPage/ModeButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::cycleLabMode, this)));
    addEventConnection(mRootWindow->getChild("SocialButton")->subscribeEvent(
        CEGUI::PushButton::EventClicked, CEGUI::Event::Subscriber(&GameMode::toggleSocialWindow, this)));
    addEventConnection(mRootWindow->getChild("SocialWindow")->subscribeEvent(
        CEGUI::FrameWindow::EventCloseClicked, CEGUI::Event::Subscriber(&SocialWindow::onCloseClicked, mSocialWindow.get())));
    // The filters, the creature list, the arrows and the navigation bar of the book are connected by the book itself
}

//! \brief Ends the possession view, then releases the windows (the tutorial window included), pictures and states that
//! belong to this game.
GameMode::~GameMode()
{
    Translation::removeListener(mLanguageListener);
    // The interface, the mouse and the crosshair are given back if the game ends while possessing
    leavePossessionView();
    // The feed and the profiles belong to this game only
    social::PostLog::getSingleton().stop();
    social::SocialProfileCache::getSingleton().clear();
    clearCreatureProfilePortraits();
    clearCreatureAppearancePictures();
    resetIdleHand();
    if(mDefeatSequence.isStarted())
    {
        stopDefeatEffects();
        destroyDefeatWindows();
        // The hand and the pointer belong to the game, give them back to the next one
        if(!RenderManager::getSingleton().isKeeperHandVisible())
            RenderManager::getSingleton().rrToggleHandSelectorVisibility();
        CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(true);
    }
    TextRenderer::getSingleton().setCharacterHeight(ODApplication::POINTER_INFO_STRING, POINTER_TEXT_BASE_HEIGHT);
    for(const MessageTab& tab : mMessageTabs)
        CEGUI::WindowManager::getSingleton().destroyWindow(tab.window);
    mReturningToSettingsNavigation = false;
    RenderManager::getSingleton().rrEnableHeldCreatureDisplay(false, mGameMap->getLocalPlayer());
    for(CEGUI::Window* icon : mHeldCreatureIcons)
        CEGUI::WindowManager::getSingleton().destroyWindow(icon);
    if(mHandCooldownIcon != nullptr)
        CEGUI::WindowManager::getSingleton().destroyWindow(mHandCooldownIcon);
    if(mSelectionSizeLabel != nullptr)
        CEGUI::WindowManager::getSingleton().destroyWindow(mSelectionSizeLabel);
    mTutorialWindow.reset();
    // Remove tile listeners before the base destructor clears the game map.
    mFullMap.reset();
    CEGUI::ToggleButton* checkBox =
        dynamic_cast<CEGUI::ToggleButton*>(
            mRootWindow->getChild(
                Gui::EXIT_CONFIRMATION_POPUP)->getChild("SaveReplayCheckbox"));

    mKeepReplayAtDisconnect = checkBox->isSelected();
}

//! \brief Activates the game interface with its room control windows initially hidden.
//! \brief Activates the game interface and refreshes its room-dependent windows. A new level plays its start sting, a
//! loaded saved game the sound of a finished load.
void GameMode::activate()
{
    resetIdleHand();
    mIdleHandKeys.clear();
    for(unsigned key = 1; key < 256; ++key)
        if(getKeyboard()->isKeyDown(static_cast<OIS::KeyCode>(key)))
            mIdleHandKeys.insert(static_cast<OIS::KeyCode>(key));
    // Loads the corresponding Gui sheet.
    Gui& gui = getModeManager().getGui();
    gui.loadGuiSheet(Gui::inGameMenu);
    RenderManager::getSingleton().rrEnableHeldCreatureDisplay(true, mGameMap->getLocalPlayer());
    mIndicatorLeftAltDown = getKeyboard()->isKeyDown(OIS::KC_LMENU);
    mIndicatorRightAltDown = getKeyboard()->isKeyDown(OIS::KC_RMENU);
    RenderManager::getSingleton().rrSetCreaturesTextOverlay(*mGameMap,
        mCreatureIndicatorsVisible);

    // We free the menu scene as it is not required anymore
    ODFrameListener::getSingleton().freeMainMenuScene();

    // Hides the exit pop-up and certain buttons only used by the editor.
    CEGUI::Window* guiSheet = mRootWindow;
    guiSheet->getChild(Gui::EXIT_CONFIRMATION_POPUP)->hide();
    guiSheet->getChild("ObjectivesWindow")->hide();
    closeRoomManager();
    guiSheet->getChild("RoomManagerButton")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/CasinoPage")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/GhostPage")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/InfirmaryPage")->hide();
    mWorkersWindow->hide();
    guiSheet->getChild("WorkersButton")->hide();
    mGroupsWindow->hide();
    guiSheet->getChild("GroupsButton")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/TavernPage")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/SpaPage")->hide();
    hideMerchantWindow();
    guiSheet->getChild("SkillTreeWindow")->hide();
    guiSheet->getChild("RoomManagerWindow/Pages/WorkshopPage")->hide();
    mSocialWindow->hide();
    social::PostLog::getSingleton().start(mGameMap->getTurnNumber(), ODApplication::turnsPerSecond);
    social::PostLog::getSingleton().setTextFunction(&SocialWindow::renderPostTextForLog);
    mTrapProductionData = TrapProductionData{};
    mProductionRequestPending = false;
    mReturningToSettingsNavigation = false;
    guiSheet->getChild("SandboxWindow")->hide();
    guiSheet->getChild("SandboxRealmWindow")->hide();
    mSandboxScoreShown.clear();
    mSandboxRoomShown.clear();
    guiSheet->getChild("HorizontalPipe/SandboxScoreDisplay")->hide();
    guiSheet->getChild("HorizontalPipe/SandboxRoomDisplay")->hide();
    guiSheet->getChild("SettingsWindow")->hide();
    guiSheet->getChild("SettingsNavigationWindow")->setModalState(false);
    guiSheet->getChild("SettingsNavigationWindow")->hide();
    guiSheet->getChild("GameOptionsWindow")->hide();
    guiSheet->getChild("GameChatWindow/GameChatEditBox")->hide();
    guiSheet->getChild("GameHelpWindow")->hide();

    giveFocus();

    // Play the game music: the calm and battle pools of the level entries; a level resumed from another mode (like
    // console) goes on with its fight, its threat and its ended state (reset when the client joins a game).
    MusicPlayer::getSingleton().startLevelMusic(mGameMap->getLevelMusicFile(),
        mGameMap->getLevelFightMusicFile()); // in game music

    if(mGameMap->getTurnNumber() != -1)
    {
        /* The game has been resumed from another mode (like console).
           Let's refresh the exit popup */
        popupExit(mGameMap->getGamePaused());
    }
    else
    {
        mGameMap->setGamePaused(false);
        // A new dungeon: the keeper greets the level start
        SoundEffectsManager::getSingleton().playRelativeSound(SoundRelativeKeeperStatements::LevelStart);
        // A saved game that was loaded sounds like a finished load, a new level awakens with its sting
        const GameMap* serverMap = (ODServer::getSingletonPtr() != nullptr) ? ODServer::getSingleton().getGameMap() : nullptr;
        const std::string& savePath = ResourceManager::getSingleton().getSaveGamePath();
        const bool loadedSave = (serverMap != nullptr) && !savePath.empty() &&
            (serverMap->getLevelFileName().compare(0, savePath.size(), savePath) == 0);
        SoundEvents::playInterface(loadedSave ? SoundInterface::LoadDone : SoundInterface::LevelStart);
    }

    // The sandbox panel is only available in a sandbox level
    guiSheet->getChild("SandboxButton")->setVisible(mGameMap->isSandbox());
    if(mGameMap->isSandbox())
    {
        CEGUI::Listbox* heroList = static_cast<CEGUI::Listbox*>(guiSheet->getChild("SandboxWindow/HeroList"));
        heroList->resetList();
        const std::vector<std::string>& heroes = config.getFactionSpawnPool("Hero");
        for(uint32_t i = 0; i < heroes.size(); ++i)
        {
            CEGUI::ListboxTextItem* item = new CEGUI::ListboxTextItem(heroes[i], i);
            item->setSelectionBrushImage("OpenDungeonsSkin/SelectionBrush");
            heroList->addItem(item);
        }
        if(!heroes.empty())
            heroList->setItemSelectState(static_cast<size_t>(0), true);

        setSandboxHeroLevelText();
    }

    // Update available options
    refreshGuiSkill(true);

    syncPlayerSettings();
}

//! \brief Picks eligible room floors through walls while preserving surface picking for other actions.
//! \param dragging True while a room drag is held or released: then any map tile, also a wall,
//! may be its corner, so the valid floors inside the drag rectangle are still built.
bool GameMode::findActionTilePositionFromMouse(const OIS::MouseEvent& arg, Ogre::Vector3& position, bool dragging)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();
    if(mPlayerSelection.getCurrentAction() != SelectedAction::buildRoom)
        return frameListener.findTilePositionFromMouse(arg, position);

    const Ogre::Real roomFloorHeight = 0.0f;
    if(!frameListener.findWorldPositionFromMouse(arg, position, roomFloorHeight))
        return false;
    Tile* tile = mGameMap->getTile(Helper::round(position.x), Helper::round(position.y));
    if(tile == nullptr)
        return false;
    if(dragging)
        return true;
    if(tile->isFullTile())
        return false;
    const RoomType roomType = mPlayerSelection.getNewRoomType();
    if(roomType == RoomType::bridgeWooden || roomType == RoomType::bridgeStone)
        return true;
    return tile->isBuildableUpon(mGameMap->getLocalPlayer()->getSeat());
}

//! Distance in places at which a drag above the horizon is taken to end, far beyond the reach of EdgePlaces.h.
static const float EDGE_PLACE_FAR_DISTANCE = 100000.0f;

//! \brief Tells whether the coordinates are a place beyond the map edge that can be marked for digging now.
bool GameMode::isDigEdgePlace(int x, int y) const
{
    const SelectedAction action = mPlayerSelection.getCurrentAction();
    return (action == SelectedAction::none || action == SelectedAction::selectTile) &&
        mGameMap->getLocalPlayer()->numObjectsInHand() == 0 &&
        EdgePlaces::isMarkable(x, y, mGameMap->getMapSizeX(), mGameMap->getMapSizeY());
}

//! \brief Finds the place beyond the map edge under the pointer, so that it can be marked for digging like an
//! undiscovered tile.
bool GameMode::findDigEdgePlaceFromMouse(const OIS::MouseEvent& arg, int& x, int& y, Ogre::Vector3& position)
{
    const SelectedAction action = mPlayerSelection.getCurrentAction();
    if((action != SelectedAction::none && action != SelectedAction::selectTile) ||
       mGameMap->getLocalPlayer()->numObjectsInHand() > 0)
        return false;

    // The pointer is picked on the top of the earth block that a marked place shows
    const float height = RenderManager::getSingleton().rrGetEdgeMarkHeight(*mGameMap);
    const bool dragging = action == SelectedAction::selectTile &&
        mModeManager->getInputManager().mLMouseDown;
    Ogre::Vector3 hit;
    if(!ODFrameListener::getSingleton().findWorldPositionFromMouse(arg, hit, height))
    {
        // A drag that goes on above the horizon keeps its selection: the place lies far out in the ray direction
        if(!dragging)
            return false;

        const CEGUI::Vector2f mouse = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
        const Ogre::Ray ray = ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()->getCameraToViewportRay(
            mouse.d_x / static_cast<float>(arg.state.width), mouse.d_y / static_cast<float>(arg.state.height));
        Ogre::Vector2 direction(ray.getDirection().x, ray.getDirection().y);
        if(direction.squaredLength() <= 0.0f)
            return false;

        direction.normalise();
        hit = Ogre::Vector3(ray.getOrigin().x + direction.x * EDGE_PLACE_FAR_DISTANCE,
            ray.getOrigin().y + direction.y * EDGE_PLACE_FAR_DISTANCE, height);
    }

    const int sizeX = mGameMap->getMapSizeX();
    const int sizeY = mGameMap->getMapSizeY();
    x = Helper::round(hit.x);
    y = Helper::round(hit.y);
    if(!EdgePlaces::isBeyondEdge(x, y, sizeX, sizeY))
        return false;

    // Every ground point beyond the edge is a place, however far out the camera can show it: one that lies beyond the
    // reach is moved to the outermost markable ring, so the dig marking never refuses and never shows where the map ends
    EdgePlaces::clampToReach(x, y, sizeX, sizeY);

    position = Ogre::Vector3(static_cast<float>(x), static_cast<float>(y), height);
    return true;
}

//! \brief Updates pointer targeting and selection as the mouse moves; zooming and turning the camera with the mouse
//! is reported to the tutorial.
bool GameMode::mouseMoved(const OIS::MouseEvent &arg)
{
    resetIdleHand();
    if(mDefeatSequence.blocksInput())
    {
        if(mDefeatSequence.allowsGuiInput())
            AbstractApplicationMode::mouseMoved(arg);
        return true;
    }
    AbstractApplicationMode::mouseMoved(arg);

    MouseMoveEvent mouseEvent = toSFMLMouseMove(arg);
    MouseMoveEvent mouseDelta = MouseMoveEvent{mPreviousMousePosition.x - mouseEvent.x, mPreviousMousePosition.y - mouseEvent.y};
    mPreviousMousePosition = mouseEvent;

    if (!isConnected())
        return true;

    // While the player controls a creature, the mouse only turns its view
    if (isLocalPlayerPossessing())
    {
        ODFrameListener::getSingleton().getCameraManager()->possessionLook(
            static_cast<Ogre::Real>(arg.state.X.rel), static_cast<Ogre::Real>(arg.state.Y.rel));
        return true;
    }

    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mCommandState = (inputManager.mLMouseDown ? InputCommandState::building : InputCommandState::infoOnly);

    if(inputManager.mMMouseDown)
    {
        float dragX = static_cast<float>(mouseEvent.x) - mMiddlePressX;
        float dragY = static_cast<float>(mouseEvent.y) - mMiddlePressY;
        mMiddleDragDistance = std::max(mMiddleDragDistance, std::sqrt(dragX * dragX + dragY * dragY));
    }

    if(!cameraInputBlocked() && !blocksEdgeScrolling(
        CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse()))
    {
        CameraManager* camera = ODFrameListener::getSingleton().getCameraManager();
        const bool mouseMoved = (mouseDelta.x != 0) || (mouseDelta.y != 0);
        if(getKeyboard()->isKeyDown(OIS::KC_X))
        {
            camera->orbitBy(mouseDelta.x * MOUSE_ORBIT_DEGREES_PER_PIXEL, 0.0f);
            if(mouseMoved)
                reportTutorialInput("camera:turned");
        }
        else if(getKeyboard()->isKeyDown(OIS::KC_Z))
        {
            camera->zoomBy(-mouseDelta.y * MOUSE_ZOOM_PER_PIXEL);
            if(mouseMoved)
                reportTutorialInput("camera:zoomed");
        }
        else if(inputManager.mMMouseDown)
        {
            camera->orbitBy(mouseDelta.x * MOUSE_ORBIT_DEGREES_PER_PIXEL, mouseDelta.y * MOUSE_ORBIT_DEGREES_PER_PIXEL);
            if(mouseMoved)
                reportTutorialInput("camera:turned");
        }
    }

    // If we have a room/trap/spell selected, show it
    // TODO: This should be changed, or combined with an icon or something later.
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    const float pointerScale = getHandFeedbackScale();
    textRenderer.moveText(ODApplication::POINTER_INFO_STRING,
        static_cast<Ogre::Real>(mouseEvent.x + POINTER_TEXT_OFFSET_X * pointerScale),
        static_cast<Ogre::Real>(mouseEvent.y + POINTER_TEXT_OFFSET_Y * pointerScale));

    handleMouseWheel(toSFMLMouseWheel(arg));

    // Since this is a tile selection query we loop over the result set
    // and look for the first object which is actually a tile.
    if(!findActionTilePositionFromMouse(arg, inputManager.mKeeperHandPos, inputManager.mLMouseDown))
    {
        inputManager.mXPos = -1;
        inputManager.mYPos = -1;
        // Beyond the map edge, digging marks still reach: the place is treated like an undiscovered tile
        int placeX;
        int placeY;
        if(findDigEdgePlaceFromMouse(arg, placeX, placeY, inputManager.mKeeperHandPos))
        {
            inputManager.mXPos = placeX;
            inputManager.mYPos = placeY;
            RenderManager::getSingleton().moveWorldCoords(inputManager.mKeeperHandPos.x, inputManager.mKeeperHandPos.y);
            if(!inputManager.mLMouseDown)
            {
                inputManager.mLStartDragX = placeX;
                inputManager.mLStartDragY = placeY;
            }
            return true;
        }
        if(mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom)
            unselectAllTiles();
        return true;
    }
    RenderManager::getSingleton().moveWorldCoords(inputManager.mKeeperHandPos.x, inputManager.mKeeperHandPos.y);

    int tileX = Helper::round(inputManager.mKeeperHandPos.x);
    int tileY = Helper::round(inputManager.mKeeperHandPos.y);
    inputManager.mXPos = tileX;
    inputManager.mYPos = tileY;
    Tile* tileClicked = mGameMap->getTile(tileX, tileY);
    if(tileClicked == nullptr)
        return true;

    inputManager.mXPos = tileClicked->getX();
    inputManager.mYPos = tileClicked->getY();
    if (!inputManager.mLMouseDown)
    {
        inputManager.mLStartDragX = inputManager.mXPos;
        inputManager.mLStartDragY = inputManager.mYPos;
    }
    return true;
}

//! \brief Zooms the camera (or turns the hand with Ctrl) by the wheel notches; a zoom is reported to the tutorial.
void GameMode::handleMouseWheel(const MouseWheelEvent &arg)
{
    if(isMouseWheelOnCEGUIWindow())
        return;

    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    if(cameraInputBlocked())
        return;

    // Native OIS reports OIS_WHEEL_UNITS_PER_NOTCH units per wheel notch; the SFML bridge reports notches.
    float wheelNotches = static_cast<float>(arg.delta);
#ifndef OD_USE_SFML_WINDOW
    wheelNotches /= OIS_WHEEL_UNITS_PER_NOTCH;
#endif
    // Every wheel notch is one zoom level.
    int wheelStepCount = std::max(1, static_cast<int>(std::floor(std::abs(wheelNotches) + 0.5f)));

    if (arg.delta > 0)
    {
        if (getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            mGameMap->getLocalPlayer()->rotateHand(Player::Direction::left);
        }
        else
        {
            frameListener.getCameraManager()->zoomStep(wheelNotches > 0.0f ? -wheelStepCount : wheelStepCount);
            reportTutorialInput("camera:zoomed");
        }
    }
    else if (arg.delta < 0)
    {
        if (getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            mGameMap->getLocalPlayer()->rotateHand(Player::Direction::right);
        }
        else
        {
            frameListener.getCameraManager()->zoomStep(wheelNotches > 0.0f ? -wheelStepCount : wheelStepCount);
            reportTutorialInput("camera:zoomed");
        }
    }
}

bool GameMode::isMouseDownOnCEGUIWindow()
{
    CEGUI::Window* currentWindow = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();

    if (currentWindow == nullptr)
        return false;

    CEGUI::String winName = currentWindow->getName();

    // Passive chat passes through; the opened event surface owns its input.
    if (winName == "Root" || winName == "GameChatWindow" || winName == "GameChatText")
        return false;

    return true;
}

bool GameMode::isMouseWheelOnCEGUIWindow()
{
    CEGUI::Window* currentWindow = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();

    if (currentWindow == nullptr)
        return false;

    CEGUI::String winName = currentWindow->getName();

    // For the wheel, we do not ignore chat and events windows
    if (winName == "Root")
        return false;

    return true;
}

void GameMode::sendPendingHandDropRequest(bool dropAllCreatures)
{
    Player* player = mGameMap->getLocalPlayer();
    Tile* tile = mGameMap->getTile(mPendingHandDropX, mPendingHandDropY);
    if(player == nullptr || tile == nullptr || !ODClient::getSingleton().isConnected())
        return;

    if(!dropAllCreatures)
    {
        const GameEntityType entityType = static_cast<GameEntityType>(mPendingHandDropEntityType);
        const unsigned int index = player->getHandIndex(entityType, mPendingHandDropEntityName);
        if(index < player->numObjectsInHand() && player->isDropHandPossible(tile, index))
        {
            ClientNotification* clientNotification = new ClientNotification(
                ClientNotificationType::askHandDrop);
            mGameMap->tileToPacket(clientNotification->mPacket, tile);
            clientNotification->mPacket << entityType << mPendingHandDropEntityName;
            ODClient::getSingleton().queueClientNotification(clientNotification);
            return;
        }
    }
    else
    {
        std::vector<GameEntity*> creatures;
        for(GameEntity* entity : player->getObjectsInHand())
        {
            if(entity->getObjectType() != GameEntityType::creature)
                continue;
            if(!player->isDropHandPossible(tile, player->getHandIndex(
                    entity->getObjectType(), entity->getName())))
            {
                creatures.clear();
                break;
            }
            creatures.push_back(entity);
        }

        if(creatures.size() > 1)
        {
            ClientNotification* clientNotification = new ClientNotification(
                ClientNotificationType::askHandDropAll);
            mGameMap->tileToPacket(clientNotification->mPacket, tile);
            clientNotification->mPacket << static_cast<uint32_t>(creatures.size());
            for(GameEntity* entity : creatures)
                clientNotification->mPacket << entity->getObjectType() << entity->getName();
            ODClient::getSingleton().queueClientNotification(clientNotification);
            return;
        }
    }

    const InputCommandState previousState = mModeManager->getInputManager().mCommandState;
    mModeManager->getInputManager().mCommandState = InputCommandState::validated;
    handlePlayerActionNone();
    mModeManager->getInputManager().mCommandState = previousState;
}

//! \brief The entity as a creature of the Dungeonbook roster, else null.
Creature* GameMode::getDungeonbookCreature(GameEntity* entity) const
{
    if((entity == nullptr) || (entity->getObjectType() != GameEntityType::creature))
        return nullptr;

    Player* player = mGameMap->getLocalPlayer();
    if((player == nullptr) || (player->getSeat() == nullptr))
        return nullptr;

    // The same creatures the roster of the book holds: living creatures of the own or an allied keeper
    Creature* creature = static_cast<Creature*>(entity);
    const Seat* owner = creature->getSeat();
    if((owner == nullptr) || (owner->getPlayer() == nullptr) || !player->getSeat()->isAlliedSeat(owner))
        return nullptr;

    if(!creature->isAlive())
        return nullptr;

    return creature;
}

//! \brief Opens the Dungeonbook on the page of the creature; does nothing for null.
void GameMode::openDungeonbookOnCreature(Creature* creature)
{
    if(creature == nullptr)
        return;

    showSocialWindow(creature->getName());
}

//! \brief Opens the Dungeonbook on the book creature nearest to the pointer ray, or the tile debug window.
void GameMode::openDungeonbookUnderPointer(const OIS::MouseEvent& arg)
{
    InputManager& inputManager = mModeManager->getInputManager();

    if(mGameMap->getGamePaused())
        return;

    // The pointer ray is checked against the bodies of the entities. Intersecting it with a plane at a fixed
    // height misses a creature that is clicked on its body, because the ray reaches that plane in front of it.
    if(mGameMap->getLocalPlayer() == nullptr)
        return;

    Ogre::Camera* camera = ODFrameListener::getSingleton().getCameraManager()->getActiveCamera();
    if(camera == nullptr)
        return;

    const CEGUI::Vector2f mouse = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    const Ogre::Ray ray = camera->getCameraToViewportRay(mouse.d_x / arg.state.width, mouse.d_y / arg.state.height);
    if(ray.getDirection().z >= 0)
        return;

    // The tiles the ray crosses between the floor and above the creatures
    std::vector<Tile*> tiles;
    for(int step = 0; step <= MIDDLE_CLICK_RAY_STEPS; ++step)
    {
        const float height = MIDDLE_CLICK_RAY_STEP_HEIGHT * static_cast<float>(step);
        const Ogre::Vector3 point = ray.getPoint((ray.getOrigin().z - height) / -ray.getDirection().z);
        Tile* tile = mGameMap->getTile(Helper::round(point.x), Helper::round(point.y));
        if((tile != nullptr) && (std::find(tiles.begin(), tiles.end(), tile) == tiles.end()))
            tiles.push_back(tile);
    }

    Creature* closestCreature = nullptr;
    float closestDist = MIDDLE_CLICK_PICK_RADIUS;
    for(Tile* tile : tiles)
    {
        std::vector<GameEntity*> entities;
        tile->fillWithEntities(entities, SelectionEntityWanted::any, mGameMap->getLocalPlayer());
        for(GameEntity* entity : entities)
        {
            Creature* creature = getDungeonbookCreature(entity);
            if(creature == nullptr)
                continue;

            Ogre::Vector3 body = creature->getPosition();
            body.z += MIDDLE_CLICK_BODY_HEIGHT;
            const float dist = ray.getDirection().crossProduct(body - ray.getOrigin()).length();
            if(dist >= closestDist)
                continue;

            closestDist = dist;
            closestCreature = creature;
        }
    }

    if(closestCreature != nullptr)
    {
        openDungeonbookOnCreature(closestCreature);
        return;
    }

    if(showTileDebugWindow)
    {
        Tile* tileClicked = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
        if(tileClicked != nullptr)
            tileClicked->createStatsWindow();
    }
}

//! \brief Starts a world action only when its pointer target is valid; while possessing only the left button acts.
bool GameMode::mousePressed(const OIS::MouseEvent& arg, OIS::MouseButtonID id)
{
    resetIdleHand();
    if(mDefeatSequence.blocksInput())
    {
        if(mDefeatSequence.allowsGuiInput())
            AbstractApplicationMode::mousePressed(arg, id);
        return true;
    }
    InputManager& inputManager = mModeManager->getInputManager();

    AbstractApplicationMode::mousePressed(arg, id);

    if (!isConnected())
        return true;

    // While the player controls a creature, the left button attacks (or makes a worker work) for as long as it is
    // held. The right button does not leave the creature: only Esc does
    if (isLocalPlayerPossessing())
    {
        if (id == OIS::MB_Left)
        {
            sendPossessionAttack();
            mPossessAttackHeld = true;
            mPossessAttackNextSend = std::chrono::steady_clock::now() + getPossessionAttackRepeat();
        }

        return true;
    }

    inputManager.mMouseDownOnCEGUIWindow = isMouseDownOnCEGUIWindow();
    if(mFullMap)
    {
        inputManager.mMouseDownOnCEGUIWindow = true;
        return true;
    }
    if (inputManager.mMouseDownOnCEGUIWindow)
        return true;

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

    if(mGameMap->getGamePaused())
        return true;

    // Cancelling an action does not require a valid world target.
    if(id == OIS::MB_Right && mPlayerSelection.getCurrentAction() != SelectedAction::none)
    {
        inputManager.mRMouseDown = true;
        inputManager.mLMouseDown = false;
        mPlayerSelection.setCurrentAction(SelectedAction::none);

        unselectAllTiles();
        TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
        return true;
    }

    if(findActionTilePositionFromMouse(arg, inputManager.mKeeperHandPos, false))
    {
        inputManager.mXPos = Helper::round(inputManager.mKeeperHandPos.x);
        inputManager.mYPos = Helper::round(inputManager.mKeeperHandPos.y);
        RenderManager::getSingleton().moveWorldCoords(inputManager.mKeeperHandPos.x, inputManager.mKeeperHandPos.y);
    }
    else
    {
        inputManager.mXPos = -1;
        inputManager.mYPos = -1;
        // A place beyond the map edge is clicked like an undiscovered tile (see below)
        int placeX;
        int placeY;
        if(findDigEdgePlaceFromMouse(arg, placeX, placeY, inputManager.mKeeperHandPos))
        {
            inputManager.mXPos = placeX;
            inputManager.mYPos = placeY;
            RenderManager::getSingleton().moveWorldCoords(inputManager.mKeeperHandPos.x, inputManager.mKeeperHandPos.y);
        }
    }

    // The player should be able to move the mouse even if not clicking on a tile. Because of that, we set
    // mMMouseDown before checking which tile is clicked
    if (id == OIS::MB_Middle)
    {
        inputManager.mMMouseDown = true;
        mMiddleDragDistance = 0.0f;
        mMiddlePressX = static_cast<float>(arg.state.X.abs);
        mMiddlePressY = static_cast<float>(arg.state.Y.abs);
    }

    Tile* tileClicked = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
    if(tileClicked == nullptr && id == OIS::MB_Left && isDigEdgePlace(inputManager.mXPos, inputManager.mYPos))
    {
        // A place beyond the map edge starts a dig selection like an undiscovered tile: there is no entity to
        // pick up, and the mark is set or removed depending on the place the drag starts on
        inputManager.mLMouseDown = true;
        inputManager.mLStartDragX = inputManager.mXPos;
        inputManager.mLStartDragY = inputManager.mYPos;
        if(mPlayerSelection.getCurrentAction() == SelectedAction::none)
            mPlayerSelection.setCurrentAction(SelectedAction::selectTile);
        mDigSetBool = !mGameMap->getLocalPlayer()->getSeat()->isEdgePlaceMarked(inputManager.mXPos, inputManager.mYPos);
        return true;
    }
    if(tileClicked == nullptr)
    {
        if(id == OIS::MB_Left ||
           (id == OIS::MB_Right && mGameMap->getLocalPlayer()->numObjectsInHand() > 0))
        {
            const InputCommandState previousState = inputManager.mCommandState;
            inputManager.mCommandState = InputCommandState::validated;
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.input.outside_map"));
            inputManager.mCommandState = previousState;
        }
        return true;
    }

    // The Dungeonbook opens when the middle button is released without the pointer having moved,
    // so that rotating the camera over creatures does not open windows (see mouseReleased)
    if (id == OIS::MB_Middle)
        return true;

    // Right mouse button down
    if (id == OIS::MB_Right)
    {
        inputManager.mRMouseDown = true;
        // Stop creating rooms, traps, etc.
        inputManager.mLStartDragX = inputManager.mXPos;
        inputManager.mLStartDragY = inputManager.mYPos;
        unselectAllTiles();
        TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
        if(mGameMap->getLocalPlayer()->numObjectsInHand() > 0)
        {
            // Wait for the release so a held right click can drop every held creature together.
            Tile *curTile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);

            if (curTile == nullptr)
            {
                displayText(Ogre::ColourValue::Red, Translation::tr("mode.input.outside_map"));
                return true;
            }

            if (mGameMap->getLocalPlayer()->isDropHandPossible(curTile))
            {
                GameEntity* entity = mGameMap->getLocalPlayer()->getObjectsInHand().front();
                mPendingHandDrop = true;
                mPendingHandDropTime = 0.0f;
                mPendingHandDropX = inputManager.mXPos;
                mPendingHandDropY = inputManager.mYPos;
                mPendingHandDropEntityType = static_cast<int32_t>(entity->getObjectType());
                mPendingHandDropEntityName = entity->getName();
                return true;
            }
            const InputCommandState previousState = inputManager.mCommandState;
            inputManager.mCommandState = InputCommandState::validated;
            handlePlayerActionNone();
            inputManager.mCommandState = previousState;
            return true;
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
                double dist = Pathfinding::squaredDistance(entityPos.x, inputManager.mKeeperHandPos.x, entityPos.y, inputManager.mKeeperHandPos.y);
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
                // The server only confirms the slap, so the target is remembered to show how it reacts
                if(CreatureReactions::getSingletonPtr() != nullptr)
                    CreatureReactions::getSingleton().noteSlapRequest(closestEntity);

                ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSlapEntity,
                     closestEntity->getObjectType(),
                     closestEntity->getName(),
                     inputManager.mKeeperHandPos.x,
                     inputManager.mKeeperHandPos.y);
                return true;
            }
        }
    }

    if (id != OIS::MB_Left)
        return true;

    // Left mouse button down
    inputManager.mLMouseDown = true;
    inputManager.mLStartDragX = inputManager.mXPos;
    inputManager.mLStartDragY = inputManager.mYPos;

    // Check whether the player is already placing rooms or traps.
    if (mPlayerSelection.getCurrentAction() == SelectedAction::none)
    {
        // See if the mouse is over any pickup-able entity
        std::vector<GameEntity*> entities;
        tileClicked->fillWithEntities(entities, SelectionEntityWanted::any, mGameMap->getLocalPlayer());
        // We search the closest creature alive
        GameEntity* closestEntity = nullptr;
        double closestDist = 0;
        for(GameEntity* entity : entities)
        {
            // Room figures leave management navigation to the Room Manager.
            if(entity->getObjectType() == GameEntityType::infirmaryShamanEntity)
                continue;
            if(!entity->tryPickup(mGameMap->getLocalPlayer()->getSeat()))
                continue;

            const Ogre::Vector3& entityPos = entity->getPosition();
            double dist = Pathfinding::squaredDistance(entityPos.x, inputManager.mKeeperHandPos.x, entityPos.y, inputManager.mKeeperHandPos.y);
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
    }

    // Room tiles do not open management controls; they retain normal tile selection.
    // If we are doing nothing and we click on a tile, it is a tile selection
    if(mPlayerSelection.getCurrentAction() == SelectedAction::none)
        mPlayerSelection.setCurrentAction(SelectedAction::selectTile);

    // If we are in a game we store the opposite of whether this tile is marked for digging or not, this allows us to mark tiles
    // by dragging out a selection starting from an unmarcked tile, or unmark them by starting the drag from a marked one.
    mDigSetBool = !(tileClicked->getMarkedForDigging(mGameMap->getLocalPlayer()));

    return true;
}

//! \brief Abandons held mouse actions without submitting a world command.
void GameMode::cancelMouseInput()
{
    mPendingHandDrop = false;
    mPossessAttackHeld = false;
    mMiddleDragDistance = 0.0f;
    AbstractApplicationMode::cancelMouseInput();
    ODFrameListener::getSingleton().moveCamera(CameraManager::zeroRandomRotateX, 0.0);
    ODFrameListener::getSingleton().moveCamera(CameraManager::zeroRandomRotateY, 0.0);
    if(mPlayerSelection.getCurrentAction() == SelectedAction::selectTile)
        mPlayerSelection.setCurrentAction(SelectedAction::none);
    unselectAllTiles();
}

//! \brief Completes a world action using the current action-specific pointer target; while possessing the release of
//! the left button ends the held attack.
bool GameMode::mouseReleased(const OIS::MouseEvent &arg, OIS::MouseButtonID id)
{
    resetIdleHand();
    if(mDefeatSequence.blocksInput())
    {
        if(mDefeatSequence.allowsGuiInput())
            AbstractApplicationMode::mouseReleased(arg, id);
        return true;
    }
    AbstractApplicationMode::mouseReleased(arg, id);

    InputManager& inputManager = mModeManager->getInputManager();

    // First check for the axis rotation release, as this
    // seems to be the most expected action the user wants to put at end

    if(id == OIS::MB_Middle)
    {
        // A middle click that did not move opens the Dungeonbook on the creature under the pointer. mMMouseDown is
        // only set when the press was on the map, so a press on a GUI window never gets here as a click
        float maxDrag = MIDDLE_CLICK_MAX_DRAG * std::max(1.0f, static_cast<float>(arg.state.height) / MIDDLE_CLICK_REFERENCE_DISPLAY_HEIGHT);
        bool isClick = inputManager.mMMouseDown && (mMiddleDragDistance <= maxDrag);
        inputManager.mMMouseDown = false;
        ODFrameListener::getSingleton().moveCamera(CameraManager::zeroRandomRotateX, 0.0);
        ODFrameListener::getSingleton().moveCamera(CameraManager::zeroRandomRotateY, 0.0);
        if(isClick && isConnected() && (mGameMap->getLocalPlayer() != nullptr))
            openDungeonbookUnderPointer(arg);
    }

    // Right mouse button up
    if (id == OIS::MB_Right)
    {
        inputManager.mRMouseDown = false;
        if(mPendingHandDrop)
        {
            mPendingHandDrop = false;
            sendPendingHandDropRequest(false);
        }
        return true;
    }

    // While the player controls a creature, the left button is used for its attack only; releasing it stops the
    // repeated requests
    if (isLocalPlayerPossessing())
    {
        if (id == OIS::MB_Left)
            mPossessAttackHeld = false;
        return true;
    }

    if (id != OIS::MB_Left)
        return true;

    // Left mouse button up
    const bool wasLeftMouseDown = inputManager.mLMouseDown;
    inputManager.mLMouseDown = false;
    inputManager.mCommandState = InputCommandState::infoOnly;

    // Only finish a world action that began on the map and was not cancelled.
    if(!wasLeftMouseDown || inputManager.mMouseDownOnCEGUIWindow ||
       isMouseDownOnCEGUIWindow() || !isConnected() || mGameMap->getGamePaused())
    {
        if(mPlayerSelection.getCurrentAction() == SelectedAction::selectTile)
            mPlayerSelection.setCurrentAction(SelectedAction::none);
        unselectAllTiles();
        return true;
    }

    if(findActionTilePositionFromMouse(arg, inputManager.mKeeperHandPos, wasLeftMouseDown))
    {
        inputManager.mXPos = Helper::round(inputManager.mKeeperHandPos.x);
        inputManager.mYPos = Helper::round(inputManager.mKeeperHandPos.y);
    }
    else
    {
        inputManager.mXPos = -1;
        inputManager.mYPos = -1;
        // The drag selection may end beyond the map edge
        int placeX;
        int placeY;
        inputManager.mLMouseDown = wasLeftMouseDown;
        if(findDigEdgePlaceFromMouse(arg, placeX, placeY, inputManager.mKeeperHandPos))
        {
            inputManager.mXPos = placeX;
            inputManager.mYPos = placeY;
        }
        inputManager.mLMouseDown = false;
    }

    // We notify current selection input
    inputManager.mCommandState = InputCommandState::validated;
    checkInputCommand();
    if(mPlayerSelection.getCurrentAction() == SelectedAction::selectTile)
        mPlayerSelection.setCurrentAction(SelectedAction::none);
    inputManager.mCommandState = InputCommandState::infoOnly;

    return true;
}

//! \brief Handles game shortcuts, camera keys and room control windows.
bool GameMode::keyPressed(const OIS::KeyEvent& arg)
{
    if(handleScreenshotKey(arg))
        return true;

    resetIdleHand();
    if(handleDesktopKey(arg))
        return true;
    if(mDefeatSequence.blocksInput())
        return true;
    mIdleHandKeys.insert(arg.key);
    updateCreatureIndicatorAlt(arg.key, true);
    // Inject key to Gui
    const bool guiHandledKey = CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyDown(
        static_cast<CEGUI::Key::Scan>(arg.key));
    if (arg.text != 0 && !getConsole()->isFreshlyEnabled())
    {
        CEGUI::System::getSingleton().getDefaultGUIContext().injectChar(arg.text);
    }

    switch (mCurrentInputMode)
    {
        case InputModeChat:
            return keyPressedChat(arg);
        case InputModeConsole:
            return getConsole()->keyPressed(arg);
        case InputModeNormal:
        default:
            // While possessing, Esc always leaves the creature (the keeper windows are hidden)
            if(arg.key == OIS::KC_ESCAPE && guiHandledKey && !isLocalPlayerPossessing())
                return true;
            return keyPressedNormal(arg);
    }
}

//! \brief Handles normal game shortcuts, including the infirmary window, and camera controls.
//! \brief Handles normal gameplay shortcuts while preserving the separate full-map key state. While possessing the
//! possession keys come first (handlePossessionKey).
bool GameMode::keyPressedNormal(const OIS::KeyEvent &arg)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    // While possessing, the keys steer the creature; the map, the keeper windows and saving are not reachable
    if (isLocalPlayerPossessing() && handlePossessionKey(arg.key, true))
        return true;

    if(arg.key == OIS::KC_M)
    {
        if(!mMapKeyDown)
        {
            mMapKeyDown = true;
            toggleMap();
        }
        return true;
    }
    if(mFullMap)
    {
        if(arg.key == OIS::KC_ESCAPE)
            closeMap();
        return true;
    }

    switch (arg.key)
    {
    case OIS::KC_G:
        toggleControlPanel();
        break;

    case OIS::KC_F1:
        if(!cameraInputBlocked())
            frameListener.getCameraManager()->setDefaultIsometricView();
        break;
    case OIS::KC_F2:
        if(!cameraInputBlocked())
            frameListener.getCameraManager()->setDefaultOrthogonalView();
        break;
    case OIS::KC_F3:
        if(!cameraInputBlocked())
            frameListener.getCameraManager()->setDefaultView();
        break;
    case OIS::KC_F4:
    case OIS::KC_F6:
        // F4 loads user camera 1 and F6 user camera 3; F5 saves the game. The key code distance
        // from F4 is the slot.
        if(!cameraInputBlocked())
            frameListener.getCameraManager()->loadUserView(arg.key - OIS::KC_F4);
        break;

    // F5 and F10 never get here while possessing (handlePossessionKey takes them)
    case OIS::KC_F5:
        saveGame();
        break;

    case OIS::KC_F9:
        // The hand is the only visible mouse cursor (the CEGUI arrow is transparent and the system cursor is hidden),
        // so it is never hidden by a key; it is restored here for a stray hide (decision 839).
        if(!RenderManager::getSingleton().isKeeperHandVisible() && !mDefeatSequence.isStarted())
            RenderManager::getSingleton().rrToggleHandSelectorVisibility();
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

    case OIS::KC_I:
        toggleInfirmaryWindow();
        break;
    case OIS::KC_J:
        mWorkersWindow->toggle();
        break;
    case OIS::KC_U:
        mGroupsWindow->toggle();
        break;
    case OIS::KC_B:
        toggleSocialWindow();
        break;
    case OIS::KC_K:
        toggleMerchantWindow(CEGUI::EventArgs());
        break;
    case OIS::KC_L:
        toggleAlchemyLabWindow(CEGUI::EventArgs());
        break;
    case OIS::KC_H:
        if(!cameraInputBlocked())
            focusRoom(RoomType::dungeonTemple);
        break;
    case OIS::KC_P:
        if(!cameraInputBlocked())
            focusRoom(RoomType::portal);
        break;
    case OIS::KC_T:
        if(isConnected() && !cameraInputBlocked()) // If we are in a game.
        {
            Seat* tempSeat = mGameMap->getLocalPlayer()->getSeat();
            frameListener.cameraFlyTo(tempSeat->getStartingPosition());
        }
        break;

    case OIS::KC_V:
        if(!cameraInputBlocked())
            frameListener.getCameraManager()->setNextDefaultView();
        break;

    // Zooms to the next event
    case OIS::KC_F:
    case OIS::KC_SPACE:
    {
        if(cameraInputBlocked())
            break;
        Player* player = mGameMap->getLocalPlayer();
        const PlayerEvent* event = player->getNextEvent(mIndexEvent);
        if(event == nullptr)
            break;

        Ogre::Vector3 pos = player->getSeat()->getStartingPosition();
        pos.x = static_cast<Ogre::Real>(event->getTile()->getX());
        pos.y = static_cast<Ogre::Real>(event->getTile()->getY());
        frameListener.cameraFlyTo(pos);
        break;
    }

    // Close one GUI layer before considering a new exit confirmation.
    case OIS::KC_ESCAPE:
        if(closeTopWindow())
            break;
        if(mRootWindow->getChild("GameEventText")->isVisible())
        {
            mRootWindow->getChild("GameEventText")->hide();
            break;
        }
        mExitToDesktop = false;
        mRestartLevel = false;
        popupExit(!mGameMap->getGamePaused());
        break;

    case OIS::KC_RETURN:
    case OIS::KC_NUMPADENTER: {
        mCurrentInputMode = InputModeChat;
        CEGUI::Window* chatEditBox = mRootWindow->getChild("GameChatWindow/GameChatEditBox");
        chatEditBox->show();
        chatEditBox->activate();
        mChatMessageBoxDisplay |= ChatMessageBoxDisplay::showChatInput;
        refreshChatDisplay();
        break;
    }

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

bool GameMode::keyPressedChat(const OIS::KeyEvent &arg)
{
    // If one presses Escape while in chat mode, let's simply quit it.
    CEGUI::Window* chatEditBox = mRootWindow->getChild("GameChatWindow/GameChatEditBox");
    if (arg.key == OIS::KC_ESCAPE)
    {
        mCurrentInputMode = InputModeNormal;
        chatEditBox->setText("");
        chatEditBox->hide();
        mChatMessageBoxDisplay &= ~ChatMessageBoxDisplay::showChatInput;
        refreshChatDisplay();
        return true;
    }

    if(arg.key != OIS::KC_RETURN && arg.key != OIS::KC_NUMPADENTER)
        return true;

    mCurrentInputMode = InputModeNormal;
    chatEditBox->hide();
    mChatMessageBoxDisplay &= ~ChatMessageBoxDisplay::showChatInput;
    refreshChatDisplay();

    // Check whether something was actually typed.
    if (chatEditBox->getText().empty())
        return true;

    ODClient::getSingleton().queueClientNotification(ClientNotificationType::chat, chatEditBox->getText().c_str());
    SoundEvents::playInterface(SoundInterface::ChatSent);
    chatEditBox->setText("");
    return true;
}

//! \brief Opens or closes the build panel of the HUD; opening it is reported to the tutorial.
bool GameMode::toggleControlPanel(const CEGUI::EventArgs&)
{
    CEGUI::Window* tabs = mRootWindow->getChild(Gui::MAIN_TABCONTROL);
    CEGUI::Window* content = tabs->getChild("__auto_TabPane__");
    content->setVisible(!content->isVisible());
    tabs->setMousePassThroughEnabled(!content->isVisible());
    // The tutorial waits for the keeper to open the build panel
    if(content->isVisible())
        reportTutorialInput("menu:build");
    return true;
}

void GameMode::refreshMainUI()
{
    Seat* mySeat = mGameMap->getLocalPlayer()->getSeat();
    CEGUI::Window* guiSheet = mRootWindow;

    //! \brief Updates common info on screen (the territory and creature counts of the former player information
    //! window are no longer shown).
    CEGUI::Window* widget = guiSheet->getChild(Gui::DISPLAY_GOLD);
    std::stringstream tempSS("");
    tempSS << mySeat->getGold();
    widget->setText(tempSS.str());
    tempSS << "/" << mySeat->getGoldMax();
    std::map<std::string, std::string> goldValues;
    goldValues["gold"] = tempSS.str();
    widget->setUserString(Gui::USER_STRING_CONTEXT_HELP, Gui::toCeguiText(Translation::tr("mode.game.gold.help", goldValues)));
    widget->getChild("Icon")->setUserString(Gui::USER_STRING_CONTEXT_HELP, widget->getUserString(Gui::USER_STRING_CONTEXT_HELP));

    widget = guiSheet->getChild(Gui::DISPLAY_MANA);
    tempSS.str("");
    tempSS << static_cast<long>(mySeat->getMana());
    widget->setText(tempSS.str());
    // Show the mana income and the worker upkeep per second separately, the colour follows
    // the net of both
    tempSS.str("");
    tempSS << "+" << static_cast<long>(mySeat->getManaIncomePerSecond())
        << " / -" << static_cast<long>(mySeat->getManaUpkeepPerSecond() + mySeat->getManaOneOffPerSecond());
    widget->getChild("Change")->setText(tempSS.str());
    widget->getChild("Change")->setProperty("TextColours",
        mySeat->getManaIncomePerSecond() >= mySeat->getManaUpkeepPerSecond() + mySeat->getManaOneOffPerSecond() ?
        MANA_GAIN_TEXT_COLOUR : MANA_LOSS_TEXT_COLOUR);
    unsigned int workers = 0;
    unsigned int fighters = 0;
    for(Creature* creature : mGameMap->getCreaturesBySeat(mySeat))
    {
        if(!creature->tryPickup(mySeat))
            continue;
        if(creature->getDefinition()->isWorker())
            ++workers;
        else
            ++fighters;
    }
    guiSheet->getChild(Gui::BUTTON_CREATURE_WORKER + "/Count")->setText(Helper::toString(workers));
    guiSheet->getChild(Gui::BUTTON_CREATURE_FIGHTER + "/Count")->setText(Helper::toString(fighters));

    // The price next to the mouse pointer is computed from this same seat, so it is stale
    // as well until it is written again.
    refreshPointerInfoText();
}

//! \brief Writes the text next to the mouse pointer again, so that the price it shows
//! follows the gold and mana the server just sent without needing a mouse move.
void GameMode::refreshPointerInfoText()
{
    // checkInputCommand() writes the text next to the pointer, and it only runs when the
    // mouse moves or a button is pressed. The prices it shows come from the seat the server
    // last sent, so write it again whenever new seat data arrives.
    switch(mPlayerSelection.getCurrentAction())
    {
        // Those are the actions that put a price next to the pointer.
        case SelectedAction::buildRoom:
        case SelectedAction::buildTrap:
        case SelectedAction::castSpell:
            break;
        default:
            return;
    }

    // Once the player has clicked, the command state stays at validated until the mouse is
    // moved again, and checkInputCommand() carries the command out in that state instead of
    // describing it: asking it again as it stands would build or cast a second time. What
    // belongs next to a pointer that has finished its click is what the pointed tile would
    // cost, which is the infoOnly state the next mouse move will set anyway.
    InputManager& inputManager = mModeManager->getInputManager();
    InputCommandState commandState = inputManager.mCommandState;
    if(commandState == InputCommandState::validated)
        inputManager.mCommandState = InputCommandState::infoOnly;

    checkInputCommand();

    inputManager.mCommandState = commandState;
}

void GameMode::refreshCreaturePanel(const CreaturePanelData& data)
{
    mCreaturePanel->setData(data);
}

void GameMode::refreshPlayerGoals(const std::string& goalsDisplayString)
{
    // A change of the goals during the game is heard (the first goals of the level are not)
    if(!mPlayerGoalsRaw.empty() && (goalsDisplayString != mPlayerGoalsRaw))
        SoundEvents::playInterface(SoundInterface::ObjectiveUpdated);
    mPlayerGoalsRaw = goalsDisplayString;
    mPlayerGoalsLanguage = Translation::getLanguage();
    const std::string goalsText = Translation::resolveLines(goalsDisplayString);
    CEGUI::Window* widget = mRootWindow->getChild(Gui::OBJECTIVE_TEXT);
    widget->setText(reinterpret_cast<const CEGUI::utf8*>(goalsText.c_str()));
}

bool GameMode::keyReleased(const OIS::KeyEvent &arg)
{
    resetIdleHand();
    if(mDefeatSequence.blocksInput())
        return true;
    mIdleHandKeys.erase(arg.key);
    updateCreatureIndicatorAlt(arg.key, false);
    if(arg.key == OIS::KC_M)
        mMapKeyDown = false;
    CEGUI::System::getSingleton().getDefaultGUIContext().injectKeyUp(static_cast<CEGUI::Key::Scan>(arg.key));

    if (mCurrentInputMode == InputModeChat || mCurrentInputMode == InputModeConsole)
        return true;

    return keyReleasedNormal(arg);
}

bool GameMode::keyReleasedNormal(const OIS::KeyEvent &arg)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();

    if (isLocalPlayerPossessing() && handlePossessionKey(arg.key, false))
        return true;

    switch (arg.key)
    {

    default:
        break;
    }

    return true;
}

void GameMode::handleHotkeys(OIS::KeyCode keycode)
{
    ODFrameListener& frameListener = ODFrameListener::getSingleton();
    InputManager& inputManager = mModeManager->getInputManager();

    //keycode minus two because the codes are shifted by two against the actual number
    unsigned int keynumber = keycode - 2;

    if (getKeyboard()->isModifierDown(OIS::Keyboard::Shift))
    {
        inputManager.mHotkeyLocationIsValid[keynumber] = true;
        inputManager.mHotkeyLocation[keynumber].vv  = frameListener.getCameraManager()->getActiveCameraNode()->getPosition();
        inputManager.mHotkeyLocation[keynumber].qq  = frameListener.getCameraManager()->getActiveCameraNode()->getOrientation();
        inputManager.mHotkeyLocation[keynumber].qq2  = frameListener.getCameraManager()->getActiveCameraNode()->getChild(0)->getOrientation();        
    }
    else if (inputManager.mHotkeyLocationIsValid[keynumber])
    {
        frameListener.getCameraManager()->getActiveCameraNode()->setPosition(inputManager.mHotkeyLocation[keynumber].vv);
        frameListener.getCameraManager()->getActiveCameraNode()->setOrientation(  inputManager.mHotkeyLocation[keynumber].qq);
        frameListener.getCameraManager()->getActiveCameraNode()->getChild(0)->setOrientation(  inputManager.mHotkeyLocation[keynumber].qq2);                
    }
}

//! \brief Updates camera controls while suppressing movement behind the load browser; moving, zooming and turning
//! the camera with the keys or the screen edge is reported to the tutorial.
void GameMode::updateCameraControls(float elapsed)
{
    CameraManager* camera = ODFrameListener::getSingleton().getCameraManager();
    const std::function<bool(OIS::KeyCode)> down = [this](OIS::KeyCode key) { return getKeyboard()->isKeyDown(key); };
    if(!down(OIS::KC_M))
        mMapKeyDown = false;
    if(mDefeatSequence.blocksInput() || (mLoadBrowser && mLoadBrowser->isOpenInGame()))
    {
        camera->move(CameraManager::fullStop);
        return;
    }
    if(cameraInputBlocked())
    {
        camera->move(CameraManager::fullStop);
        if(mCurrentInputMode == InputModeNormal && mRootWindow->getChild("UserCamerasWindow")->isVisible()
            && ODFrameListener::getSingleton().getRenderWindow()->isActive()
            && getKeyboard()->isModifierDown(OIS::Keyboard::Ctrl))
        {
            camera->adjustUserView((float(down(OIS::KC_INSERT)) - float(down(OIS::KC_DELETE))) * USER_VIEW_ADJUST_SPEED * elapsed,
                (float(down(OIS::KC_PGUP)) - float(down(OIS::KC_PGDOWN))) * USER_VIEW_ADJUST_SPEED * elapsed,
                (float(down(OIS::KC_HOME)) - float(down(OIS::KC_END))) * USER_VIEW_ADJUST_SPEED * elapsed);
        }
        return;
    }
    CameraInput input = CameraInput::read(down);
    if(input.x == 0.0f && input.y == 0.0f && input.zoom == 0.0f && input.swivel == 0.0f
        && !down(OIS::KC_X) && !down(OIS::KC_Z)
        && ODFrameListener::getSingleton().getRenderWindow()->isActive()
        && config.getInputValue(Config::AUTOSCROLL, "No", false) == "Yes")
    {
        CEGUI::GUIContext& context = CEGUI::System::getSingleton().getDefaultGUIContext();
        if(!blocksEdgeScrolling(context.getWindowContainingMouse()))
        {
            const CEGUI::Vector2f& mouse = context.getMouseCursor().getPosition();
            Ogre::RenderWindow* window = ODFrameListener::getSingleton().getRenderWindow();
            input.x = static_cast<float>(getAutoscrollIntensity(static_cast<int>(mouse.d_x), window->getWidth(), false)
                - getAutoscrollIntensity(static_cast<int>(mouse.d_x), window->getWidth(), true));
            input.y = static_cast<float>(getAutoscrollIntensity(static_cast<int>(mouse.d_y), window->getHeight(), true)
                - getAutoscrollIntensity(static_cast<int>(mouse.d_y), window->getHeight(), false));
        }
    }
    camera->setControls(Ogre::Vector2(input.x, input.y), input.zoom, input.swivel, input.fast);
    // The tutorial waits for the keeper to move, zoom and turn the camera
    if((input.x != 0.0f) || (input.y != 0.0f))
        reportTutorialInput("camera:moved");
    if(input.zoom != 0.0f)
        reportTutorialInput("camera:zoomed");
    if(input.swivel != 0.0f)
        reportTutorialInput("camera:turned");
}

bool GameMode::toggleMap(const CEGUI::EventArgs&)
{
    if(mFullMap)
        return closeMap();
    if(cameraInputBlocked())
        return true;

    InputManager& input = mModeManager->getInputManager();
    input.mLMouseDown = input.mRMouseDown = input.mMMouseDown = false;
    input.mCommandState = InputCommandState::infoOnly;
    unselectAllTiles();
    ODFrameListener::getSingleton().getCameraManager()->move(CameraManager::fullStop);

    CEGUI::Window* window = mRootWindow->getChild("MapWindow");
    CEGUI::Window* map = window->getChild("MapImage");
    map->setAspectRatio(static_cast<float>(mGameMap->getMapSizeX()) / mGameMap->getMapSizeY());
    window->show();
    window->moveToFront();
    window->setModalState(true);
    mFullMap.reset(new MiniMapDrawnFull(map, "FullMap"));
    mSavedMiniMapZoom = mMiniMap->getZoomLevel();
    delete mMiniMap;
    mMiniMap = nullptr;
    mMiniMap = new MiniMapCamera(map->getChild("Detail"));
    mMiniMap->setZoomLevel(1);
    updateMapDetail();
    return true;
}

bool GameMode::closeMap(const CEGUI::EventArgs&)
{
    if(!mFullMap)
        return true;
    mFullMap.reset();
    delete mMiniMap;
    mMiniMap = nullptr;
    mMiniMap = MiniMap::createMiniMap(mRootWindow->getChild(Gui::MINIMAP));
    mMiniMap->setZoomLevel(mSavedMiniMapZoom);
    CEGUI::Window* window = mRootWindow->getChild("MapWindow");
    window->setModalState(false);
    window->hide();
    return true;
}

bool GameMode::clickMap(const CEGUI::EventArgs& arg)
{
    if(!mFullMap)
        return true;
    const CEGUI::MouseEventArgs& mouse = static_cast<const CEGUI::MouseEventArgs&>(arg);
    if(mouse.button == CEGUI::RightButton)
        return closeMap();
    if(mouse.button != CEGUI::LeftButton ||
        !mRootWindow->getChild("MapWindow/MapImage")->getUnclippedOuterRect().get().isPointInRect(mouse.position))
        return true;
    const Ogre::Vector2 target = mFullMap->camera_2dPositionFromClick(
        static_cast<int>(mouse.position.d_x), static_cast<int>(mouse.position.d_y));
    closeMap();
    ODFrameListener::getSingleton().getCameraManager()->jumpToViewTarget(target);
    return true;
}

bool GameMode::zoomMiniMap(const CEGUI::EventArgs& arg)
{
    if(cameraInputBlocked())
        return true;
    const CEGUI::MouseEventArgs& mouse = static_cast<const CEGUI::MouseEventArgs&>(arg);
    if(mouse.button != CEGUI::LeftButton && mouse.button != CEGUI::RightButton)
        return true;
    int level = mMiniMap->getZoomLevel() + (mouse.button == CEGUI::LeftButton ? 1 : -1);
    if(dynamic_cast<MiniMapDrawnFull*>(mMiniMap) != nullptr)
        level = std::max(0, level);
    mMiniMap->setZoomLevel(level);
    mMiniMap->update(MINIMAP_ZOOM_REFRESH_SECONDS, mCameraTilesIntersections);
    return true;
}

void GameMode::updateTimeLimitTooltip(bool isCountdown)
{
    CEGUI::Window* timeLimitDisplay = mRootWindow->getChild("HorizontalPipe/TimeLimitDisplay");
    timeLimitDisplay->setTooltipText(Gui::trCegui(isCountdown ? TIME_LIMIT_TOOLTIP_COUNTDOWN : TIME_LIMIT_TOOLTIP_LIMIT));
}

bool GameMode::clickHeartBadge(const CEGUI::EventArgs& arg)
{
    const CEGUI::MouseEventArgs& mouse = static_cast<const CEGUI::MouseEventArgs&>(arg);
    if(mouse.button != CEGUI::RightButton)
        return false;
    // focusRoom does nothing when the local player has no living heart
    if(!cameraInputBlocked())
        focusRoom(RoomType::dungeonTemple);
    return true;
}

void GameMode::updateMapDetail()
{
    CEGUI::Window* map = mRootWindow->getChild("MapWindow/MapImage");
    CEGUI::Window* detail = map->getChild("Detail");
    const CEGUI::Vector2f mouse = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    const CEGUI::Rectf area = map->getUnclippedOuterRect().get();
    detail->setVisible(area.isPointInRect(mouse));
    if(!detail->isVisible())
        return;
    const CEGUI::Sizef size = detail->getPixelSize();
    const float x = std::max(0.0f, std::min(area.getWidth() - size.d_width, mouse.d_x - area.left() + MAP_DETAIL_CURSOR_OFFSET));
    const float y = std::max(0.0f, std::min(area.getHeight() - size.d_height, mouse.d_y - area.top() + MAP_DETAIL_CURSOR_OFFSET));
    detail->setPosition(CEGUI::UVector2(CEGUI::UDim(0, x), CEGUI::UDim(0, y)));
    static_cast<MiniMapCamera*>(mMiniMap)->setViewCenter(mFullMap->camera_2dPositionFromClick(
        static_cast<int>(mouse.d_x), static_cast<int>(mouse.d_y)));
}

void GameMode::focusRoom(RoomType type)
{
    // Rooms are server objects; the client receives their owned tile visuals.
    const Seat* owner = mGameMap->getLocalPlayer()->getSeat();
    const int width = mGameMap->getMapSizeX();
    const int height = mGameMap->getMapSizeY();
    std::vector<bool> visited(width * height, false);
    std::vector<Ogre::Vector2> centres;
    for(int y = 0; y < height; ++y)
    {
        for(int x = 0; x < width; ++x)
        {
            Tile* first = mGameMap->getTile(x, y);
            if(visited[y * width + x] || !tileMatchesRoomType(*first, type) || first->getSeat() != owner)
                continue;
            std::vector<Tile*> tiles(1, first);
            visited[y * width + x] = true;
            Ogre::Vector2 centre = Ogre::Vector2::ZERO;
            for(size_t i = 0; i < tiles.size(); ++i)
            {
                Tile* tile = tiles[i];
                centre += Ogre::Vector2(tile->getX(), tile->getY());
                const int dx[] = {-1, 1, 0, 0};
                const int dy[] = {0, 0, -1, 1};
                for(int direction = 0; direction < 4; ++direction)
                {
                    Tile* neighbour = mGameMap->getTile(tile->getX() + dx[direction], tile->getY() + dy[direction]);
                    if(neighbour == nullptr || !tileMatchesRoomType(*neighbour, type) || neighbour->getSeat() != owner)
                        continue;
                    const int index = neighbour->getY() * width + neighbour->getX();
                    if(visited[index])
                        continue;
                    visited[index] = true;
                    tiles.push_back(neighbour);
                }
            }
            centre /= static_cast<Ogre::Real>(tiles.size());
            Tile* centralTile = *std::min_element(tiles.begin(), tiles.end(), [&centre](Tile* a, Tile* b)
            {
                return Ogre::Vector2(a->getX(), a->getY()).squaredDistance(centre) <
                    Ogre::Vector2(b->getX(), b->getY()).squaredDistance(centre);
            });
            centres.emplace_back(centralTile->getX(), centralTile->getY());
        }
    }
    if(centres.empty())
        return;
    const size_t index = mRoomFocusIndices[type] % centres.size();
    ODFrameListener::getSingleton().cameraFlyTo(Ogre::Vector3(centres[index].x, centres[index].y, 0.0f));
    mRoomFocusIndices[type] = index + 1;
}

bool GameMode::showUserCameras(const CEGUI::EventArgs&)
{
    closeAllTopWindows();
    mRootWindow->getChild("GameOptionsWindow")->hide();
    CEGUI::Window* window = mRootWindow->getChild("UserCamerasWindow");
    window->show();
    window->moveToFront();
    window->setText(getUserCameraTitle());
    ODFrameListener::getSingleton().getCameraManager()->move(CameraManager::fullStop);
    return true;
}

bool GameMode::closeUserCameras(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("UserCamerasWindow")->hide();
    ODFrameListener::getSingleton().getCameraManager()->move(CameraManager::fullStop);
    return true;
}

bool GameMode::selectUserCamera(const CEGUI::EventArgs& args)
{
    mUserCameraSlot = static_cast<const CEGUI::WindowEventArgs&>(args).window->getID();
    CameraManager* camera = ODFrameListener::getSingleton().getCameraManager();
    camera->loadUserView(mUserCameraSlot);
    SoundEvents::playInterface(SoundInterface::BookmarkRecall);
    mRootWindow->getChild("UserCamerasWindow")->setText(getUserCameraTitle());
    return true;
}

bool GameMode::useSpecial(const CEGUI::EventArgs& args)
{
    uint32_t special = static_cast<const CEGUI::WindowEventArgs&>(args).window->getID();
    if(!ODClient::getSingleton().isConnected())
        return true;

    ClientNotification* clientNotification = new ClientNotification(ClientNotificationType::askUseSpecial);
    clientNotification->mPacket << static_cast<int32_t>(special);
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}

//! \brief Refreshes stored-special buttons without treating item gift boxes as stored specials.
void GameMode::refreshSpecialButtons()
{
    Seat* localPlayerSeat = mGameMap->getLocalPlayer()->getSeat();
    if(localPlayerSeat == nullptr)
        return;

    mSpecialCountsShown.resize(static_cast<uint32_t>(GiftBoxType::item), 0);
    for(uint32_t special = static_cast<uint32_t>(GiftBoxType::skill) + 1;
        special < static_cast<uint32_t>(GiftBoxType::item); ++special)
    {
        uint32_t count = localPlayerSeat->getNbStoredSpecials(special);
        CEGUI::Window* button = mRootWindow->getChild("SpecialsPanel/Special" + Helper::toString(special));
        // The button is compared too, because the GUI can be rebuilt while the count stays
        if((count == mSpecialCountsShown[special]) && (button->isVisible() == (count > 0)))
            continue;

        mSpecialCountsShown[special] = count;
        button->setVisible(count > 0);
        GiftBoxType type = static_cast<GiftBoxType>(special);
        std::string tooltip = GiftBoxBonus::getDisplayName(type);
        if(count > 1)
            tooltip += " (x" + Helper::toString(count) + ")";

        std::map<std::string, std::string> specialValues;
        specialValues["name"] = tooltip;
        specialValues["description"] = GiftBoxBonus::getDescription(type);
        button->setTooltipText(Gui::toCeguiText(Translation::tr("mode.game.special.tooltip", specialValues)));
    }
}

bool GameMode::storeUserCamera(const CEGUI::EventArgs&)
{
    if(ODFrameListener::getSingleton().getCameraManager()->storeUserView(mUserCameraSlot))
    {
        SoundEvents::playInterface(SoundInterface::BookmarkSet);
        closeUserCameras();
    }
    else
        mRootWindow->getChild("UserCamerasWindow")->setText(Gui::trCegui("mode.game.camera.save_failed"));
    return true;
}

//! \brief Alt toggles the indicators over the creatures. While possessing the toggle is kept and shown when the
//! possession ends.
void GameMode::updateCreatureIndicatorAlt(OIS::KeyCode key, bool pressed)
{
    if(key != OIS::KC_LMENU && key != OIS::KC_RMENU)
        return;
    const bool wasDown = mIndicatorLeftAltDown || mIndicatorRightAltDown;
    (key == OIS::KC_LMENU ? mIndicatorLeftAltDown : mIndicatorRightAltDown) = pressed;
    if(pressed && !wasDown)
    {
        mCreatureIndicatorsVisible = !mCreatureIndicatorsVisible;
        if(!mPossessionViewActive)
            RenderManager::getSingleton().rrSetCreaturesTextOverlay(*mGameMap,
                mCreatureIndicatorsVisible);
    }
}

//! \brief Updates the game HUD and the availability of keeper controls each frame.
//! \brief Refreshes frame controls and the availability of room-specific panels, and the countdown of the raid, and
//! sets the item names of the merchant and laboratory tooltips again after a language change. The last seconds of a
//! time limit tick, and a horn warns shortly before a hero wave; the heartbeat of a possession follows the creature and
//! the creatures near the listener make their footsteps. The tutorial window moves its glow and arrow.
void GameMode::onFrameStarted(const Ogre::FrameEvent& evt)
{
    updatePossessionSound(mGameMap, mPossessionViewActive, mPossessionViewCreatureName);
    CreatureSteps::update(mGameMap, static_cast<double>(evt.timeSinceLastFrame));
    refreshRoomManager();
    if(mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage")->isVisible())
        refreshGhostRoomWindow();
    if(mRootWindow->getChild("RoomManagerWindow/Pages/MerchantPage")->isVisible())
        refreshMerchantSelection();
    refreshItemNameTexts();

    // Recover releases missed while focus was elsewhere without changing the toggle.
    if(!getKeyboard()->isKeyDown(OIS::KC_LMENU))
        updateCreatureIndicatorAlt(OIS::KC_LMENU, false);
    if(!getKeyboard()->isKeyDown(OIS::KC_RMENU))
        updateCreatureIndicatorAlt(OIS::KC_RMENU, false);

    if(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage")->isVisible())
    {
        mProductionRefreshElapsed += evt.timeSinceLastFrame;
        if(mProductionRefreshElapsed >= TRAP_PRODUCTION_REFRESH_INTERVAL)
            requestTrapProductionQueue();
    }
    if(mFullMap)
        updateMapDetail();
    GameEditorModeBase::onFrameStarted(evt);
    updateEventMessageIndicator(evt.timeSinceLastFrame);

    InputManager& inputManager = mModeManager->getInputManager();
    if(mPendingHandDrop)
    {
        if(!inputManager.mRMouseDown || !isConnected() || mGameMap->getGamePaused())
        {
            mPendingHandDrop = false;
        }
        else
        {
            mPendingHandDropTime += evt.timeSinceLastFrame;
            Player* player = mGameMap->getLocalPlayer();
            if(mPendingHandDropTime >= HAND_DROP_ALL_HOLD_DURATION &&
               player != nullptr && player->numCreaturesInHand() > 1)
            {
                mPendingHandDrop = false;
                sendPendingHandDropRequest(true);
            }
        }
    }
    if(mFullMap)
        mFullMap->update(evt.timeSinceLastFrame, mCameraTilesIntersections);

    refreshGuiSkill();
    refreshSpellButtonCoolDowns();
    refreshSpecialButtons();

    Player* player = mGameMap->getLocalPlayer();
    if (player == nullptr)
    {
        OD_LOG_ERR("No local player");
        return;
    }
    player->frameStarted(evt.timeSinceLastFrame);
    mCreaturePanel->update();
    mSocialWindow->update(evt.timeSinceLastFrame);
    mWorkersWindow->update();
    mGroupsWindow->update();
    Ogre::Viewport* tutorialViewport = RenderManager::getSingleton().getViewport();
    const CEGUI::Sizef tutorialScreen = CEGUI::System::getSingleton().getDefaultGUIContext().getSurfaceSize();
    mTutorialWindow->update(evt.timeSinceLastFrame,
        (tutorialViewport != nullptr) ? tutorialViewport->getCamera() : nullptr, tutorialScreen.d_width,
        tutorialScreen.d_height, mGameMap);

    HeartHealthRing::BadgeState& heartBadge = ODClient::getSingleton().getHeartBadge();
    heartBadge.update(evt.timeSinceLastFrame);
    ODClient::getSingleton().updateHeartStageHits(evt.timeSinceLastFrame);
    if(heartBadge.takeDirty())
        mModeManager->getGui().updateHeartBadge(heartBadge.mFraction, heartBadge.mGlow);
    // Every frame, so that the text also survives the GUI being rebuilt
    if(heartBadge.mMaxHP > 0.0)
    {
        std::map<std::string, std::string> heartValues;
        heartValues["percent"] = Helper::toString(HeartHealthRing::healthPercent(heartBadge.mHP, heartBadge.mMaxHP));
        const CEGUI::String heartText = Gui::toCeguiText(Translation::tr("mode.game.heart.help", heartValues));
        CEGUI::Window* heartIcon = mRootWindow->getChild(Gui::DISPLAY_MANA)->getChild("Icon");
        if(!heartIcon->isUserStringDefined("ContextHelp") || heartIcon->getUserString("ContextHelp") != heartText)
            heartIcon->setUserString("ContextHelp", heartText);
    }

    // The countdown of a level with a time limit (the server sends -1 when there is none)
    CEGUI::Window* timeLimitDisplay = mRootWindow->getChild("HorizontalPipe/TimeLimitDisplay");
    // A countdown of the level script carries a flag: it is a wait, not a limit, so it is never red
    const int32_t timeLimitReceived = ODClient::getSingleton().getTimeLimitSeconds();
    const bool isCountdown = (timeLimitReceived >= 0) && ((timeLimitReceived & GameMap::TIME_LIMIT_COUNTDOWN_FLAG) != 0);
    const int32_t timeLimitSeconds = isCountdown ? (timeLimitReceived & ~GameMap::TIME_LIMIT_COUNTDOWN_FLAG) : timeLimitReceived;
    if(timeLimitReceived < 0)
    {
        if(mTimeLimitShown >= 0)
        {
            timeLimitDisplay->hide();
            mTimeLimitShown = -1;
        }
    }
    else if(timeLimitReceived != mTimeLimitShown)
    {
        // The last seconds tick
        if((mTimeLimitShown >= 0) && (timeLimitSeconds > 0) && (timeLimitSeconds <= TIME_LIMIT_TICK_SECONDS))
            SoundEvents::playInterface(SoundInterface::TimeTick);
        mTimeLimitShown = timeLimitReceived;
        timeLimitDisplay->setText(formatDebriefingTime(timeLimitSeconds));
        // The last minute of a time limit is shown in red
        timeLimitDisplay->setProperty("TextColours", (!isCountdown && timeLimitSeconds <= TIME_LIMIT_WARNING_SECONDS) ? TIME_LIMIT_WARNING_COLOUR : TIME_LIMIT_COLOUR);
        updateTimeLimitTooltip(isCountdown);
        timeLimitDisplay->show();
    }

    // The wave countdown of the level script (the server sends -1 when none is shown)
    CEGUI::Window* waveCountdownDisplay = mRootWindow->getChild("HorizontalPipe/WaveCountdownDisplay");
    const int32_t waveCountdownReceived = ODClient::getSingleton().getWaveCountdownSeconds();
    if(waveCountdownReceived < 0)
    {
        if(mWaveCountdownShown >= 0)
        {
            waveCountdownDisplay->hide();
            mWaveCountdownShown = -1;
        }
    }
    else if(waveCountdownReceived != mWaveCountdownShown)
    {
        // A horn warns shortly before the wave comes
        if((mWaveCountdownShown > WAVE_WARNING_SECONDS) && (waveCountdownReceived <= WAVE_WARNING_SECONDS))
            SoundEvents::playInterface(SoundInterface::WaveWarningHorn);
        mWaveCountdownShown = waveCountdownReceived;
        std::map<std::string, std::string> waveValues;
        waveValues["time"] = formatDebriefingTime(waveCountdownReceived);
        waveCountdownDisplay->setText(Gui::toCeguiText(Translation::tr("mode.game.wave.next", waveValues)));
        waveCountdownDisplay->show();
    }

    // The countdown of the raid and the button that opens the Moreya gate early
    updateRaidPanel();

    updateSandboxStatus();

    // A new language shows the goals again in that language
    if(!mPlayerGoalsRaw.empty() && (mPlayerGoalsLanguage != Translation::getLanguage()))
        refreshPlayerGoals(mPlayerGoalsRaw);

    updatePossessionInput(evt.timeSinceLastFrame);

    // After frameStarted, so that the countdown shown is the one just computed.
    refreshActionFeedback(evt.timeSinceLastFrame);

    if((mSkillCurrentCompletion.mProgressBar != nullptr) &&
       (mSkillCurrentCompletion.mCompletenessDisplayed < mSkillCurrentCompletion.mCompleteness))
    {
        const float completeTime = 3.0f;
        // We update current skill completeness. Because the required amount of skill
        // may be pretty high between the lowest and highest skills, we cannot fill it
        // linearly according to this amount (it would be too fast for cheap skills or
        // too slow for expensive ones).
        // We want to fill it so that a 100% skill is filled in 'completeTime' seconds
        float progress = evt.timeSinceLastFrame / completeTime;
        mSkillCurrentCompletion.mCompletenessDisplayed = std::min(mSkillCurrentCompletion.mCompleteness,
            mSkillCurrentCompletion.mCompletenessDisplayed + progress);

        mSkillCurrentCompletion.mProgressBar->setProgress(mSkillCurrentCompletion.mCompletenessDisplayed);
    }

    // onFrameStarted runs more than once per frame (from ODFrameListener::frameStarted and from
    // ModeManager::update), so the sequence follows the clock instead of summing frame times
    updateDefeatSequence(std::chrono::steady_clock::now());
}

void GameMode::onFrameEnded(const Ogre::FrameEvent& evt)
{
}

void GameMode::popupExit(bool pause)
{
    CEGUI::Window* popup = mRootWindow->getChild(Gui::EXIT_CONFIRMATION_POPUP);
    if(pause)
    {
        if(mRestartLevel)
            popup->setText(Gui::trCegui("mode.game.popup.restart"));
        else
            popup->setText(Gui::trCegui("mode.game.popup.leave"));
        popup->show();
        popup->moveToFront();
    }
    else
    {
        mRestartLevel = false;
        popup->hide();
    }
    if(pause != mGameMap->getGamePaused())
        SoundEvents::playInterface(pause ? SoundInterface::Pause : SoundInterface::Resume);
    mGameMap->setGamePaused(pause);
}

void GameMode::notifyGuiAction(GuiAction guiAction)
{
    switch(guiAction)
    {
        case GuiAction::ButtonPressedCreatureWorker:
        {
            if(ODClient::getSingleton().isConnected())
            {
                ClientNotification *clientNotification = new ClientNotification(
                    ClientNotificationType::askPickupWorker);
                ODClient::getSingleton().queueClientNotification(clientNotification);
            }
            break;
        }
        case GuiAction::ButtonPressedCreatureFighter:
        {
            if(ODClient::getSingleton().isConnected())
            {
                ClientNotification *clientNotification = new ClientNotification(
                    ClientNotificationType::askPickupFighter);
                ODClient::getSingleton().queueClientNotification(clientNotification);
            }
            break;
        }
        default:
            break;
    }
}

//! \brief Opens the result window once for the local campaign winner.
void GameMode::showCampaignVictory(const std::string& goalsDisplay)
{
    if(!Campaign::getSingleton().isActive() || mDefeatDebriefing != nullptr)
        return;
    refreshPlayerGoals(goalsDisplay);
    showObjectivesWindow();
    showDefeatDebriefing();

    // The level load test reports the victory message and then leaves the way a click on the confirm button does
    if(RunLevelTest::isActive())
    {
        RunLevelTest::onVictoryShown();
        CEGUI::EventArgs confirmArgs;
        onClickCampaignVictoryConfirm(confirmArgs);
    }
}

//! \brief Uses the ordinary campaign exit after acknowledging the saved victory.
bool GameMode::onClickCampaignVictoryConfirm(const CEGUI::EventArgs&)
{
    if(mDefeatDebriefing == nullptr || !mDefeatDebriefing->isVisible())
        return true;
    mDefeatDebriefing->hide();
    mModeManager->requestMode(AbstractModeManager::MENU_CAMPAIGN);
    return true;
}

//! \brief Leaves the lost game once the debriefing is confirmed: to the campaign menu in a campaign, otherwise to the
//! main menu opened with the multiplayer sub-menu after a multiplayer game or with the skirmish sub-menu.
bool GameMode::onClickDefeatDebriefingConfirm(const CEGUI::EventArgs& /*arg*/)
{
    if(!mDefeatSequence.confirmDebriefing())
        return true;
    // In a campaign the way out of a lost level is the campaign menu, where the level can be
    // played again. Otherwise it is the same way out as the quit menu, but the main menu
    // opens with the skirmish sub-menu, or with the multiplayer sub-menu after a multiplayer game.
    const MultiplayerClientRules::DebriefingExit destination = MultiplayerClientRules::debriefingExit(
        Campaign::getSingleton().isActive(), ODClient::getSingleton().isMultiplayerSession());
    if(destination == MultiplayerClientRules::DebriefingExit::campaignMenu)
        mModeManager->requestMode(AbstractModeManager::MENU_CAMPAIGN);
    else if(destination == MultiplayerClientRules::DebriefingExit::multiplayerSubMenu)
        mModeManager->requestMainMenuWithMultiplayerSubMenu();
    else
        mModeManager->requestMainMenuWithSkirmishSubMenu();
    return true;
}

bool GameMode::onClickYesQuitMenu(const CEGUI::EventArgs& /*arg*/)
{
    if(mRestartLevel)
    {
        // The main menu starts the level again once this mode has been left and the
        // running server and client have been stopped
        ODFrameListener::getSingleton().setPendingRestartLevel(ODServer::getSingleton().getLevelFilename());
        mRestartLevel = false;
        mModeManager->requestMode(AbstractModeManager::MENU_MAIN);
    }
    else if(mExitToDesktop)
        ODFrameListener::getSingleton().requestExit();
    else if(Campaign::getSingleton().isActive())
        mModeManager->requestMode(AbstractModeManager::MENU_CAMPAIGN);
    else
        mModeManager->requestMode(AbstractModeManager::MENU_MAIN);
    return true;
}

//! \brief Hands the tutorial window the state the server sent. A step or hint that asks for the build panel while the
//! panel is already open counts as opened at once: the panel of the HUD starts open, and the keeper would otherwise
//! have to close it and open it again.
void GameMode::setTutorialWindow(const LevelScriptTutorialState& state)
{
    mTutorialWindow->setState(state);
    if(state.mShown && !state.mDone && (state.mGlow == "buildmenu") &&
       mRootWindow->getChild(Gui::MAIN_TABCONTROL)->getChild("__auto_TabPane__")->isVisible())
        reportTutorialInput("menu:build");
}

//! \brief Sends an input kind once per game; the server counts it for the level script of the keeper's seat.
void GameMode::reportTutorialInput(const std::string& inputEvent)
{
    if(!isConnected() || !mTutorialInputsSent.insert(inputEvent).second)
        return;
    ODClient::getSingleton().sendTutorialInput(inputEvent);
}

//! \brief Reports the pressed "Continue" button (every press counts, so it is not limited to once per game).
void GameMode::onTutorialContinue(const std::string& stepOrHint)
{
    if(isConnected())
        ODClient::getSingleton().sendTutorialInput("continue:" + stepOrHint);
}

//! \brief Skipping counts as completing the tutorial (Campaign::skipTutorial); the campaign table opens without a
//! message about the left level, and the first story level can be started at once.
void GameMode::onTutorialSkip()
{
    Campaign& campaign = Campaign::getSingleton();
    if(!campaign.isActive() || (campaign.getPlayedLevel() != campaign.findTutorialLevel()))
        return;
    campaign.skipTutorial();
    campaign.clearPlayedLevel();
    mTutorialWindow->close();
    mModeManager->requestMode(AbstractModeManager::MENU_CAMPAIGN);
}

//! \brief Runs the quit dialog's Yes handler, so the test run takes the player's own way out of the game.
void GameMode::quitToMenu()
{
    onClickYesQuitMenu(CEGUI::EventArgs());
}

bool GameMode::showObjectivesWindow(const CEGUI::EventArgs&)
{
    closeAllTopWindows();
    CEGUI::Window* objectives = mRootWindow->getChild("ObjectivesWindow");
    objectives->show();
    objectives->moveToFront();
    return true;
}

bool GameMode::hideObjectivesWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("ObjectivesWindow")->hide();
    return true;
}

bool GameMode::toggleObjectivesWindow(const CEGUI::EventArgs& e)
{
    CEGUI::Window* objectives = mRootWindow->getChild("ObjectivesWindow");

    if (objectives->isVisible())
        hideObjectivesWindow(e);
    else
        showObjectivesWindow(e);
    return true;
}

bool GameMode::toggleSocialWindow(const CEGUI::EventArgs&)
{
    if(mGameMap->getLocalPlayer() == nullptr)
        return true;

    if(mSocialWindow->isVisible())
    {
        mSocialWindow->hide();
        return true;
    }

    while(closeTopWindow())
    {
    }
    mSocialWindow->show();
    return true;
}

void GameMode::showSocialWindow(const std::string& selectedCreature)
{
    if(mGameMap->getLocalPlayer() == nullptr)
        return;

    mSocialWindow->showCreature(selectedCreature);
}

//! \brief Opens the owned keeper-wide infirmary window and subscribes to its patient updates.
void GameMode::showInfirmaryWindow(Tile* tile)
{
    Player* player = mGameMap->getLocalPlayer();
    if(player == nullptr || player->getSeat() == nullptr)
        return;
    if(tile != nullptr)
    {
        if(!tileMatchesRoomType(*tile, RoomType::infirmary) || tile->getSeat() != player->getSeat())
            return;
    }
    if(player->getSeat()->getNbRooms(RoomType::infirmary) == 0)
        return;
    mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage")->show();
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askInfirmaryWindow, true);
}

//! \brief Toggles the infirmary row from its keyboard shortcut without closing other windows.
bool GameMode::toggleInfirmaryWindow(const CEGUI::EventArgs&)
{
    return selectRoomManagerType(RoomType::infirmary);
}

//! \brief Stops server updates whenever the infirmary window is hidden.
bool GameMode::hideInfirmaryWindow(const CEGUI::EventArgs&)
{
    CEGUI::Window* window = mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage");
    window->hide();
    if(ODClient::getSingleton().isConnected())
        ODClient::getSingleton().queueClientNotification(ClientNotificationType::askInfirmaryWindow, false);
    return true;
}

//! \brief Sends all infirmary settings together to keep the switches and slider consistent.
void GameMode::sendInfirmarySettings()
{
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askInfirmarySettings,
        mInfirmaryPayer, mInfirmaryThreshold, mInfirmaryHealOn);
}

//! \brief Switches which purse pays for automatic admissions.
bool GameMode::cycleInfirmaryPayer(const CEGUI::EventArgs&)
{
    mInfirmaryPayer = 1 - mInfirmaryPayer;
    sendInfirmarySettings();
    return true;
}

//! \brief Enables or pauses all infirmary healing of the keeper.
bool GameMode::toggleInfirmaryHealing(const CEGUI::EventArgs&)
{
    if(mUpdatingInfirmary) return true;
    mInfirmaryHealOn = static_cast<CEGUI::ToggleButton*>(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/HealButton"))->isSelected();
    sendInfirmarySettings();
    return true;
}

//! \brief Applies one configured discharge step without exceeding the existing health limits.
bool GameMode::changeInfirmaryThreshold(const CEGUI::EventArgs& args)
{
    if(mUpdatingInfirmary) return true;
    const CEGUI::WindowEventArgs& event = static_cast<const CEGUI::WindowEventArgs&>(args);
    const int32_t minimum = config.getRoomConfigInt32("InfirmaryDischargeMinPercent");
    const int32_t maximum = config.getRoomConfigInt32("InfirmaryDischargeMaxPercent");
    const int32_t step = config.getRoomConfigInt32("InfirmaryDischargeStepPercent");
    const int32_t threshold = std::max(minimum, std::min(maximum,
        mInfirmaryThreshold + (event.window->getName() == "Plus" ? step : -step)));
    if(threshold != mInfirmaryThreshold)
    {
        mInfirmaryThreshold = threshold;
        sendInfirmarySettings();
    }
    return true;
}

//! \brief Opens the Dungeonbook on the selected patient.
bool GameMode::selectInfirmaryPatient(const CEGUI::EventArgs&)
{
    CEGUI::MultiColumnList* list = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/PatientList"));
    CEGUI::ListboxItem* item = list->getFirstSelectedItem();
    if(item == nullptr || item->getID() >= mInfirmaryPatientNames.size())
        return true;
    Creature* creature = mGameMap->getCreature(mInfirmaryPatientNames[item->getID()]);
    openDungeonbookOnCreature(getDungeonbookCreature(creature));
    return true;
}

//! \brief Applies the server's settings and rebuilds the open patient table with portrait, health bar and remaining time.
void GameMode::receiveInfirmaryWindow(ODPacket& packet, bool patients)
{
    OD_ASSERT_TRUE(packet >> mInfirmaryPayer >> mInfirmaryThreshold >> mInfirmaryHealOn);
    mUpdatingInfirmary = true;
    roomManagerPayer(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage"), mInfirmaryPayer == 0);
    static_cast<CEGUI::ToggleButton*>(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/HealButton"))->setSelected(mInfirmaryHealOn);
    mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/ThresholdValue")->setText(Helper::toString(mInfirmaryThreshold) + " %");
    mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/Minus")->setEnabled(mInfirmaryThreshold > config.getRoomConfigInt32("InfirmaryDischargeMinPercent"));
    mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/Plus")->setEnabled(mInfirmaryThreshold < config.getRoomConfigInt32("InfirmaryDischargeMaxPercent"));
    mUpdatingInfirmary = false;
    if(!patients)
        return;
    CEGUI::MultiColumnList* list = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/InfirmaryPage/PatientList"));
    list->resetList();
    mInfirmaryPatientNames.clear();
    uint32_t count;
    OD_ASSERT_TRUE(packet >> count);
    for(uint32_t row = 0; row < count; ++row)
    {
        std::string name;
        std::string className;
        bool worker;
        double hp;
        double maxHp;
        double remaining;
        OD_ASSERT_TRUE(packet >> name >> className >> worker >> hp >> maxHp >> remaining);
        mInfirmaryPatientNames.push_back(name);
        const social::CreatureProfile& profile = social::SocialProfileCache::getSingleton().getProfile(name, className, worker);
        const CreatureDefinition* definition = ConfigManager::getSingleton().getCreatureDefinition(className);
        std::vector<const CEGUI::Image*> images;
        if(definition != nullptr)
            images.push_back(&getCreatureProfilePortraitImage(name, definition->getMeshName(), profile.mGender));
        const float fraction = maxHp <= 0.0 ? 0.0f : static_cast<float>(hp / maxHp);
        const std::string seconds = remaining < 0.0 ? "-" : Helper::toString(static_cast<uint32_t>(std::ceil(remaining))) + " s";
        list->addRow();
        // As in the chosen mockup: portrait, health bar with the percentage, hourglass and remaining time at the right.
        RoomManagerListItem* item = new RoomManagerListItem(Helper::toString(static_cast<int32_t>(fraction * 100)) + " %",
            row, images, fraction, false, 0xFFB33030);
        item->setSuffix(roomManagerImage("OpenDungeonsIcons/HourglassIcon"), seconds);
        item->setTooltipText(profile.getFullName());
        list->setItem(item, 0, row);
    }
}

//! \brief Opens the casino page and requests the keeper payout setting.
void GameMode::showCasinoPayoutWindow(Tile* tile)
{
    mCasinoX = tile->getX();
    mCasinoY = tile->getY();
    setCasinoPayoutShown(mCasinoX, mCasinoY, static_cast<uint32_t>(CasinoPayout::smiles));
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage")->show();

    // The payout is kept by the server, so we ask it what it currently is
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askCasinoPayout);
    clientNotification->mPacket << mCasinoX << mCasinoY << static_cast<uint32_t>(CasinoPayout::smiles) << false;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Hides the casino page inside the shared management frame.
bool GameMode::hideCasinoPayoutWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage")->hide();
    return true;
}

//! \brief Selects the clicked keeper-wide payout picture.
bool GameMode::cycleCasinoPayout(const CEGUI::EventArgs& args)
{
    const CEGUI::WindowEventArgs& event = static_cast<const CEGUI::WindowEventArgs&>(args);
    const uint32_t nextLevel = event.window->getID();
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askCasinoPayout);
    clientNotification->mPacket << mCasinoX << mCasinoY << nextLevel << true;
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}

//! \brief Displays the validated keeper payout on the casino page: the chosen picture gets the bright gold frame.
void GameMode::setCasinoPayoutShown(int tileX, int tileY, uint32_t level)
{
    if((tileX != mCasinoX) || (tileY != mCasinoY))
        return;

    if(level >= static_cast<uint32_t>(CasinoPayout::nbValues))
        return;

    mCasinoPayout = level;
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage/CasinoPayoutButton")->setProperty("NormalTextColour", level == static_cast<uint32_t>(CasinoPayout::smiles) ? "FFF2C860" : "FF808080");
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage/CasinoPayoutButton/Image")->setProperty("FrameEnabled", level == static_cast<uint32_t>(CasinoPayout::smiles) ? "True" : "False");
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage/MoneyButton/Image")->setProperty("FrameEnabled", level == static_cast<uint32_t>(CasinoPayout::money) ? "True" : "False");
    // The bright gold frame and glow of the chosen mockup mark only the chosen picture.
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage/CasinoPayoutButton/Selected")->setVisible(level == static_cast<uint32_t>(CasinoPayout::smiles));
    mRootWindow->getChild("RoomManagerWindow/Pages/CasinoPage/MoneyButton/Selected")->setVisible(level == static_cast<uint32_t>(CasinoPayout::money));

}

//! \brief Opens the tavern window for the clicked tile and asks the server for the state of the tavern.
void GameMode::showTavernWindow(Tile* tile)
{
    mTavernX = tile->getX();
    mTavernY = tile->getY();
    mRootWindow->getChild("RoomManagerWindow/Pages/TavernPage")->show();

    // The payer and the research are kept by the server, so we ask it what they currently are
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askTavernWindow);
    clientNotification->mPacket << mTavernX << mTavernY;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Closes the tavern window.
bool GameMode::hideTavernWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("RoomManagerWindow/Pages/TavernPage")->hide();
    mTavernX = -1;
    mTavernY = -1;
    return true;
}

//! \brief Asks the server for the other payer; the button shows the answer.
bool GameMode::cycleTavernPayer(const CEGUI::EventArgs&)
{
    uint32_t nextPayer = static_cast<uint32_t>(TavernPayer::keeper);
    if(mTavernPayer == static_cast<uint32_t>(TavernPayer::keeper))
        nextPayer = static_cast<uint32_t>(TavernPayer::creature);
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askTavernPayer);
    clientNotification->mPacket << mTavernX << mTavernY << nextPayer;
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}

//! \brief Shows the answer of the server about the tavern the window is open for: payer and the drink served now. Beer is
//! served once it is researched, water while it is not; the served drink has the tick, a locked beer the lock.
void GameMode::setTavernWindowShown(int tileX, int tileY, uint32_t payer, bool beerResearched, double beerPrice, bool hasMinimumBlock)
{
    if((tileX != mTavernX) || (tileY != mTavernY))
        return;

    CEGUI::Window* page = mRootWindow->getChild("RoomManagerWindow/Pages/TavernPage");
    page->getChild("BeerSlot/BeerLock")->setVisible(!beerResearched);
    page->getChild("BeerSlot/Beer")->setAlpha(beerResearched ? 1.0f : 0.4f);
    page->getChild("BeerSlot/Beer")->setProperty("ImageColours", beerResearched ? "FFFFFFFF" : "FF707070");
    page->getChild("BeerSlot/BeerServed")->setVisible(beerResearched);
    page->getChild("WaterSlot/WaterServed")->setVisible(!beerResearched);
    page->getChild("BeerSlot")->setProperty("FrameColours", beerResearched ? "FFFFE08A" : "FF6E5530");
    page->getChild("WaterSlot")->setProperty("FrameColours", beerResearched ? "FF6E5530" : "FFFFE08A");
    page->getChild("WaterSlot/Water")->setAlpha(beerResearched ? 0.55f : 1.0f);
    std::map<std::string, std::string> beerValues;
    beerValues["price"] = Helper::toString(static_cast<int32_t>(beerPrice + 0.5));
    page->getChild("BeerSlot")->setTooltipText(beerResearched ?
        Gui::toCeguiText(Translation::tr("mode.game.tavern.beer", beerValues)) : Gui::trCegui("mode.game.tavern.beer_locked"));
    page->getChild("WaterSlot")->setTooltipText(Gui::trCegui("mode.game.tavern.water"));
    setTavernPayerShown(tileX, tileY, payer);
}

//! \brief Shows who pays for the beer on the button of the tavern window.
void GameMode::setTavernPayerShown(int tileX, int tileY, uint32_t payer)
{
    if((tileX != mTavernX) || (tileY != mTavernY))
        return;

    if(payer > static_cast<uint32_t>(TavernPayer::creature))
        return;

    mTavernPayer = payer;
    roomManagerPayer(mRootWindow->getChild("RoomManagerWindow/Pages/TavernPage"), payer == static_cast<uint32_t>(TavernPayer::keeper));
}

//! \brief Opens the lava spa window for the clicked tile and asks the server who pays for a bath.
void GameMode::showSpaWindow(Tile* tile)
{
    mSpaX = tile->getX();
    mSpaY = tile->getY();
    mRootWindow->getChild("RoomManagerWindow/Pages/SpaPage")->show();

    // The payer is kept by the server, so we ask it what it currently is (isSet false: nothing is changed)
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askSpaPayer);
    clientNotification->mPacket << mSpaX << mSpaY << static_cast<uint32_t>(SpaPayer::keeper) << false;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Closes the lava spa window.
bool GameMode::hideSpaWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("RoomManagerWindow/Pages/SpaPage")->hide();
    mSpaX = -1;
    mSpaY = -1;
    return true;
}

//! \brief Asks the server for the other payer; the button shows the answer.
bool GameMode::cycleSpaPayer(const CEGUI::EventArgs&)
{
    uint32_t nextPayer = static_cast<uint32_t>(SpaPayer::keeper);
    if(mSpaPayer == static_cast<uint32_t>(SpaPayer::keeper))
        nextPayer = static_cast<uint32_t>(SpaPayer::creature);
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askSpaPayer);
    clientNotification->mPacket << mSpaX << mSpaY << nextPayer << true;
    ODClient::getSingleton().queueClientNotification(clientNotification);
    return true;
}

//! \brief Shows the answer of the server about the lava spa the window is open for: the price and who pays.
void GameMode::setSpaWindowShown(int tileX, int tileY, uint32_t payer, double bathPrice)
{
    if((tileX != mSpaX) || (tileY != mSpaY))
        return;

    if(payer > static_cast<uint32_t>(SpaPayer::creature))
        return;

    mSpaPayer = payer;
    std::string priceText = Helper::toString(static_cast<int32_t>(bathPrice + 0.5));
    mRootWindow->getChild("RoomManagerWindow/Pages/SpaPage/SpaPriceText")->setText(priceText);
    roomManagerPayer(mRootWindow->getChild("RoomManagerWindow/Pages/SpaPage"), payer == static_cast<uint32_t>(SpaPayer::keeper));
}

bool GameMode::toggleSandboxWindow(const CEGUI::EventArgs&)
{
    CEGUI::Window* sandbox = mRootWindow->getChild("SandboxWindow");
    sandbox->setVisible(!sandbox->isVisible());
    return true;
}

bool GameMode::hideSandboxWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("SandboxWindow")->hide();
    return true;
}

//! \brief Cycles the toolbox hero level between the configured sandbox bounds.
bool GameMode::onSandboxHeroLevelClicked(const CEGUI::EventArgs& e)
{
    const CEGUI::MouseEventArgs& mouseArgs = static_cast<const CEGUI::MouseEventArgs&>(e);
    if((mouseArgs.button == CEGUI::LeftButton) && (mSandboxHeroLevel < static_cast<uint32_t>(ConfigManager::getSingleton().getSandboxHeroLevelMax())))
        ++mSandboxHeroLevel;
    else if((mouseArgs.button == CEGUI::RightButton) && (mSandboxHeroLevel > static_cast<uint32_t>(ConfigManager::getSingleton().getSandboxHeroLevelMin())))
        --mSandboxHeroLevel;

    setSandboxHeroLevelText();
    return true;
}

bool GameMode::takeSandboxHero(const CEGUI::EventArgs&)
{
    CEGUI::Listbox* heroList = static_cast<CEGUI::Listbox*>(mRootWindow->getChild("SandboxWindow/HeroList"));
    CEGUI::ListboxItem* item = heroList->getFirstSelectedItem();
    if(item == nullptr)
        return true;

    std::string className = item->getText().c_str();
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSandboxTakeHero,
        className, mSandboxHeroLevel);
    return true;
}

bool GameMode::startSandboxSingleInvasion(const CEGUI::EventArgs&)
{
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSandboxInvasion, false);
    return true;
}

bool GameMode::startSandboxContinualInvasion(const CEGUI::EventArgs&)
{
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askSandboxInvasion, true);
    return true;
}

//! \brief Shows the countdown the server sent: "Raid in mm:ss" with the button that opens the gate while the gate is
//! closed, "Next group in mm:ss" afterwards; on the campaign difficulty Easy and Medium no countdown but "Raid waits at
//! the gate" with the button while a raid group waits for the player; hides the panel when no raid group waits.
void GameMode::updateRaidPanel()
{
    CEGUI::Window* panel = mRootWindow->getChild("RaidPanel");
    const int32_t seconds = ODClient::getSingleton().getRaidCountdownSeconds();
    const bool gateClosed = ODClient::getSingleton().isRaidGateClosed();
    const bool waits = ODClient::getSingleton().isRaidWaitingForKeeper();
    // RAID_PANEL_WAITS stands for the state "a raid group waits for the player" in mRaidCountdownShown
    const int32_t shown = waits ? RAID_PANEL_WAITS : seconds;
    if(shown == -1)
    {
        if(mRaidCountdownShown != -1)
        {
            panel->hide();
            mRaidCountdownShown = -1;
        }
        return;
    }

    if((shown == mRaidCountdownShown) && (gateClosed == mRaidGateClosedShown))
        return;

    mRaidCountdownShown = shown;
    mRaidGateClosedShown = gateClosed;
    CEGUI::Window* countdown = panel->getChild("Countdown");
    CEGUI::Window* icon = panel->getChild("RaidIcon");
    CEGUI::Window* button = panel->getChild("OpenGateButton");
    if(waits)
    {
        countdown->setText(Gui::trCegui("mode.game.raid.waits"));
        const CEGUI::String waitTip = Gui::trCegui("mode.game.raid.wait_tip");
        countdown->setTooltipText(waitTip);
        icon->setTooltipText(waitTip);
        button->show();
    }
    else if(gateClosed)
    {
        countdown->setText(formatDebriefingTime(seconds));
        const CEGUI::String arrivalTip = Gui::trCegui("mode.game.raid.arrival_tip");
        countdown->setTooltipText(arrivalTip);
        icon->setTooltipText(arrivalTip);
        button->show();
    }
    else
    {
        countdown->setText(formatDebriefingTime(seconds));
        const CEGUI::String nextGroupTip = Gui::trCegui("mode.game.raid.next_tip");
        countdown->setTooltipText(nextGroupTip);
        icon->setTooltipText(nextGroupTip);
        button->hide();
    }
    panel->show();
}

//! \brief Asks the server to open the Moreya gate now: the raid comes at once.
bool GameMode::openRaidGate(const CEGUI::EventArgs&)
{
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askOpenRaidGate);
    return true;
}

void GameMode::updateSandboxStatus()
{
    if(!mGameMap->isSandbox())
        return;

    ODClient& client = ODClient::getSingleton();
    const ODClient::SandboxStatus& status = client.getSandboxStatus();
    if(status.mIsReceived)
    {
        // Score and target, on the HUD and in the sandbox window
        std::map<std::string, std::string> scoreValues;
        scoreValues["score"] = Helper::toString(status.mScore);
        std::string scoreText = Translation::tr("mode.game.sandbox.score", scoreValues);
        if(status.mTarget > 0)
            scoreText += " / " + Helper::toString(status.mTarget);

        if(scoreText != mSandboxScoreShown)
        {
            mSandboxScoreShown = scoreText;
            CEGUI::Window* scoreDisplay = mRootWindow->getChild("HorizontalPipe/SandboxScoreDisplay");
            scoreDisplay->setText(Gui::toCeguiText(scoreText));
            scoreDisplay->show();
            mRootWindow->getChild("SandboxWindow/ScoreText")->setText(Gui::toCeguiText(scoreText));
            std::string bonusText;
            for(const ODClient::SandboxBonusStatus& bonus : status.mBonuses)
            {
                if(!bonusText.empty())
                    bonusText += "\n";

                if(bonus.mAwarded)
                {
                    std::map<std::string, std::string> bonusValues;
                    bonusValues["text"] = Translation::resolve(bonus.mText);
                    bonusText += Translation::tr("mode.game.sandbox.bonus_done", bonusValues);
                }
                else
                    bonusText += "+" + Helper::toString(bonus.mPoints) + ": " + Translation::resolve(bonus.mText);
            }
            mRootWindow->getChild("SandboxWindow/BonusText")->setText(Gui::toCeguiText(bonusText));
        }

        // The next room and the time until it becomes available
        std::string roomText;
        if(!status.mNextRoom.empty())
        {
            roomText = Translation::resolve(status.mNextRoom);
            if(status.mSecondsLeft > 0)
            {
                std::map<std::string, std::string> roomTimeValues;
                roomTimeValues["time"] = formatDebriefingTime(status.mSecondsLeft);
                roomText += Translation::tr("mode.game.sandbox.room_in", roomTimeValues);
            }
        }

        if(roomText != mSandboxRoomShown)
        {
            mSandboxRoomShown = roomText;
            CEGUI::Window* roomDisplay = mRootWindow->getChild("HorizontalPipe/SandboxRoomDisplay");
            roomDisplay->setText(Gui::toCeguiText(roomText));
            roomDisplay->setVisible(!roomText.empty());
            std::map<std::string, std::string> nextRoomValues;
            nextRoomValues["room"] = roomText;
            mRootWindow->getChild("SandboxWindow/RoomTimerText")->setText(roomText.empty() ? CEGUI::String() :
                Gui::toCeguiText(Translation::tr("mode.game.sandbox.next_room", nextRoomValues)));
        }
    }

    if(client.hasSandboxRealmComplete())
    {
        mSandboxNextLevel = client.getSandboxNextLevel();
        if(!client.getSandboxRealmId().empty())
            SandboxProgress::markCompleted(client.getSandboxRealmId());

        CEGUI::Window* realmWindow = mRootWindow->getChild("SandboxRealmWindow");
        realmWindow->getChild("RealmText")->setText(Gui::toCeguiText(Translation::resolve(client.getSandboxRealmText())));
        // The last realm has no next one to go to
        realmWindow->getChild("NextRealmButton")->setVisible(!mSandboxNextLevel.empty());
        realmWindow->getChild("StayButton")->setText(Gui::trCegui(mSandboxNextLevel.empty() ?
            "mode.game.sandbox.continue" : "mode.game.sandbox.stay"));
        realmWindow->show();
        realmWindow->moveToFront();
        client.clearSandboxRealmComplete();
    }
}

bool GameMode::onSandboxNextRealm(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("SandboxRealmWindow")->hide();
    if(mSandboxNextLevel.empty())
        return true;

    // The main menu starts the level once this mode has been left and the running server and client have been stopped
    // The next realm may lie in a content package (ContentPackages::resolveFile)
    ODFrameListener::getSingleton().setPendingRestartLevel(ContentPackages::resolveFile(
        ResourceManager::getSingleton().getGameDataPath() + "levels/" + mSandboxNextLevel));
    mModeManager->requestMode(AbstractModeManager::MENU_MAIN);
    return true;
}

bool GameMode::onSandboxStay(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("SandboxRealmWindow")->hide();
    return true;
}

//! \brief Whether the local keeper's seat knocks out defeated enemy creatures instead of killing them.
bool GameMode::isLocalKoCreaturesEnabled() const
{
    Player* localPlayer = (mGameMap == nullptr) ? nullptr : mGameMap->getLocalPlayer();
    if(localPlayer == nullptr || localPlayer->getSeat() == nullptr)
        return true;
    return localPlayer->getSeat()->getKoCreatures();
}

//! \brief Asks the server to set the KO setting of the local keeper's seat when it differs from the seat value
//! (the settings window calls it on Apply).
void GameMode::requestKoCreaturesSetting(bool enabled)
{
    if(!ODClient::getSingleton().isConnected() || enabled == isLocalKoCreaturesEnabled())
        return;
    ClientNotification* clientNotification = new ClientNotification(
        ClientNotificationType::askSetPlayerSettings);
    clientNotification->mPacket << enabled;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

//! \brief Shows the KO setting of the local keeper's seat in the settings window.
void GameMode::syncPlayerSettings()
{
    // We reset to the values in the seat. That's because only the server can change them and the values in the Seat
    // are the ones that should be shown
    mSettings.syncKoCreaturesSetting();
}

//! \brief Opens the research tree on its Rooms tab; opening it is reported to the tutorial.
bool GameMode::showSkillWindow(const CEGUI::EventArgs&)
{
    while(closeTopWindow())
    {
    }
    resetSkillTree();
    // Brings the tree up to date if the research progress changed while it was closed
    refreshGuiSkill();
    // The Rooms tab is shown when the window opens
    static_cast<CEGUI::TabControl*>(mRootWindow->getChild("SkillTreeWindow/Skills/SkillTabs"))->setSelectedTab("Rooms");
    mRootWindow->getChild("SkillTreeWindow")->show();
    mRootWindow->getChild("SkillTreeWindow")->moveToFront();
    // A hint may wait for the keeper to open the research tree
    reportTutorialInput("menu:research");
    return true;
}

//! \brief Updates the close all top windows controls in the Room Manager.
void GameMode::closeAllTopWindows()
{
    while(closeTopWindow())
    {
    }
}

//! \brief Hides the workshop page in the shared management frame.
bool GameMode::closeTrapProductionQueue(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage")->hide();
    return true;
}

void GameMode::requestTrapProductionQueue()
{
    if(mProductionRequestPending || !isConnected())
        return;
    mProductionRequestPending = true;
    mProductionRefreshElapsed = 0.0f;
    updateTrapProductionButtons();
    ODClient::getSingleton().queueClientNotification(
        new ClientNotification(ClientNotificationType::askTrapProductionQueue));
}

//! \brief Enables workshop priority controls for the selected order.
bool GameMode::updateTrapProductionButtons(const CEGUI::EventArgs&)
{
    CEGUI::MultiColumnList* orders = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/Orders"));
    CEGUI::ListboxItem* selected = orders->getFirstSelectedItem();
    const bool valid = selected != nullptr &&
        selected->getID() < mTrapProductionData.orders.size();
    mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/MoveUp")->setEnabled(valid && selected->getID() > 0);
    mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/MoveDown")->setEnabled(valid && selected->getID() + 1 < mTrapProductionData.orders.size());
    return true;
}

//! \brief Sends the selected workshop order priority change.
bool GameMode::moveTrapProductionOrder(bool earlier)
{
    if(!isConnected())
        return true;
    CEGUI::MultiColumnList* orders = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/Orders"));
    CEGUI::ListboxItem* selected = orders->getFirstSelectedItem();
    if(selected == nullptr || selected->getID() >= mTrapProductionData.orders.size())
        return true;
    ClientNotification* request = new ClientNotification(ClientNotificationType::askMoveTrapProductionOrder);
    request->mPacket << mTrapProductionData.orders[selected->getID()].name << earlier;
    mProductionRequestPending = true;
    mProductionRefreshElapsed = 0.0f;
    updateTrapProductionButtons();
    ODClient::getSingleton().queueClientNotification(request);
    return true;
}

//! \brief Updates the refresh trap production queue controls in the Room Manager: framed workshop rows with pictures
//! and bar, priority tiles with the number above the trap.
void GameMode::refreshTrapProductionQueue(const TrapProductionData& data)
{
    CEGUI::MultiColumnList* orders = static_cast<CEGUI::MultiColumnList*>(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/Orders"));
    CEGUI::Listbox* workshops = static_cast<CEGUI::Listbox*>(mRootWindow->getChild("RoomManagerWindow/Pages/WorkshopPage/Workshops"));
    std::string selectedName;
    CEGUI::ListboxItem* selected = orders->getFirstSelectedItem();
    if(selected != nullptr && selected->getID() < mTrapProductionData.orders.size())
        selectedName = mTrapProductionData.orders[selected->getID()].name;
    const float scroll = orders->getVertScrollbar()->getScrollPosition();
    mProductionRequestPending = true;
    if(orders->getColumnCount() == 0)
    {
        for(uint32_t column = 0; column < 4; ++column)
            orders->addColumn("", column, CEGUI::UDim(0.23f, 0));
        orders->setSelectionMode(CEGUI::MultiColumnList::CellSingle);
        orders->setUserSortControlEnabled(false);
    }
    orders->resetList();
    workshops->resetList();
    mTrapProductionData = data;
    for(size_t index = 0; index < data.orders.size(); ++index)
    {
        const TrapProductionOrder& order = data.orders[index];
        if(index % 4 == 0) orders->addRow();
        std::vector<const CEGUI::Image*> pictures(1, roomManagerTrapImage(order.type));
        // The tile shows only its priority number above the trap; the missing count stays in the tooltip.
        RoomManagerListItem* item = new RoomManagerListItem(Helper::toString(index + 1),
            static_cast<uint32_t>(index), pictures, -1.0f, true);
        item->setTooltipText(TrapManager::getTrapReadableName(order.type) + " (" + Helper::toString(order.needed) + ")");
        orders->setItem(item, static_cast<uint32_t>(index % 4), static_cast<uint32_t>(index / 4));
        if(order.name == selectedName) orders->setItemSelectState(item, true);
    }
    orders->getVertScrollbar()->setScrollPosition(scroll);
    for(const TrapProductionWorkshop& workshop : data.workshops)
    {
        std::vector<const CEGUI::Image*> pictures;
        pictures.push_back(roomManagerImage("OpenDungeonsIcons/WorkshopButton"));
        pictures.push_back(roomManagerTrapImage(workshop.type));
        const float progress = workshop.required > 0 ? static_cast<float>(workshop.points) / workshop.required : 0.0f;
        // Workshop and trap pictures with the bar only, as in the chosen mockup; the values stay in the tooltip.
        RoomManagerListItem* item = new RoomManagerListItem("", 0, pictures, progress);
        std::map<std::string, std::string> workshopValues;
        workshopValues["name"] = workshop.name;
        workshopValues["points"] = Helper::toString(workshop.points);
        workshopValues["required"] = Helper::toString(workshop.required);
        item->setTooltipText(Gui::toCeguiText(Translation::tr(workshop.type == TrapType::nullTrapType ?
            "mode.game.workshop.idle" : "mode.game.workshop.progress", workshopValues)));
        workshops->addItem(item);
    }
    mProductionRequestPending = false;
    updateTrapProductionButtons();
}

//! \brief Starts the defeat sequence: the interface, the pointer and the texts that follow it (pointer text, hand
//! cooldown) disappear and the camera cuts to the lost heart.
void GameMode::startDefeatSequence(int32_t conquerorSeatId, int32_t heartTileX, int32_t heartTileY)
{
    OD_LOG_INF("Defeat sequence requested: conquerorSeatId=" + Helper::toString(conquerorSeatId)
        + ", heartTile=" + Helper::toString(heartTileX) + "," + Helper::toString(heartTileY));
    const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
    if(!mDefeatSequence.start(conquerorSeatId, heartTileX, heartTileY, startTime))
    {
        OD_LOG_INF("Defeat sequence already running, request ignored");
        return;
    }

    // Nothing the player was doing may go on: drop the held buttons and the pending hand drop
    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mLMouseDown = false;
    inputManager.mRMouseDown = false;
    inputManager.mMMouseDown = false;
    mPendingHandDrop = false;

    // The pointer, the hand and the texts that follow it disappear with the interface
    CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(false);
    TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
    hideHandCooldownIcon();
    RenderManager& renderManager = RenderManager::getSingleton();
    if(renderManager.isKeeperHandVisible())
        renderManager.rrToggleHandSelectorVisibility();
    renderManager.rrSetCreaturesTextOverlay(*mGameMap, false);

    CameraManager* cameraManager = ODFrameListener::getSingleton().getCameraManager();
    if(mDefeatSequence.isHeartKnown())
    {
        mDefeatHeartPosition = Ogre::Vector3(static_cast<Ogre::Real>(heartTileX),
            static_cast<Ogre::Real>(heartTileY), 0.0f);
    }
    else
    {
        // Unknown heart: stay where the camera looks instead of jumping somewhere
        mDefeatHeartPosition = cameraManager->getCameraViewTarget();
    }
    cutCameraToHeart(mDefeatHeartPosition);

    createDefeatWindows();

    // The server has already removed the heart object, so a client-only copy stands in for it: it shakes
    // and glows until it bursts (the burst effects start in updateDefeatSequence)
    if(mDefeatSequence.isHeartKnown())
    {
        // The server may remove the real heart object only a moment later: hide it, so that it does
        // not stand in the copy. Its node is destroyed with it, nothing keeps a pointer to it.
        const std::vector<RenderedMovableEntity*>& objects = mGameMap->getRenderedMovableEntities();
        for(std::vector<RenderedMovableEntity*>::const_iterator it = objects.begin(); it != objects.end(); ++it)
        {
            RenderedMovableEntity* object = *it;
            if(RoomObjectPath::isDungeonHeartMesh(object->getMeshName()) && object->getEntityNode() != nullptr
                && object->getPositionTile() != nullptr && object->getPositionTile()->getX() == heartTileX
                && object->getPositionTile()->getY() == heartTileY)
                object->getEntityNode()->setVisible(false);
        }
        renderManager.rrCreateDefeatHeart(mDefeatHeartPosition);
        mDefeatHeartShown = true;
    }

    updateDefeatSequence(startTime);
}

void GameMode::cutCameraToHeart(const Ogre::Vector3& heartPosition)
{
    CameraManager* cameraManager = ODFrameListener::getSingleton().getCameraManager();
    cameraManager->resetCamera(Ogre::Vector3(heartPosition.x, heartPosition.y,
        DefeatSequenceSettings::CAMERA_HEIGHT), Ogre::Vector3(DefeatSequenceSettings::CAMERA_PITCH, 0.0f, 0.0f));

    // The camera looks obliquely, so move it back until the heart is what it looks at
    Ogre::Vector3 viewTarget = cameraManager->getCameraViewTarget();
    Ogre::Vector3 position = cameraManager->getActiveCameraNode()->getPosition();
    position.x += heartPosition.x - viewTarget.x;
    position.y += heartPosition.y - viewTarget.y;
    cameraManager->getActiveCameraNode()->setPosition(position);
}

void GameMode::createDefeatWindows()
{
    CEGUI::WindowManager& windowManager = CEGUI::WindowManager::getSingleton();

    mDefeatTint = windowManager.createWindow("OD/StaticText", "DefeatTint");
    mDefeatTint->setProperty("BackgroundColours", "FFFF0000");
    mDefeatFade = windowManager.createWindow("OD/StaticText", "DefeatFade");
    mDefeatFade->setProperty("BackgroundColours", "FF000000");

    CEGUI::Window* covers[2] = {mDefeatTint, mDefeatFade};
    for(size_t i = 0; i < 2; ++i)
    {
        CEGUI::Window* cover = covers[i];
        cover->setProperty("FrameEnabled", "False");
        cover->setProperty("BackgroundEnabled", "True");
        cover->setAlpha(0.0f);
        cover->setArea(CEGUI::UDim(0, 0), CEGUI::UDim(0, 0), CEGUI::UDim(1, 0), CEGUI::UDim(1, 0));
        cover->setMousePassThroughEnabled(true);
        cover->setAlwaysOnTop(true);
        mRootWindow->addChild(cover);
    }

    // A camera symbol in the top right corner, shown while the sequence runs
    mDefeatCameraMarker = windowManager.createWindow("OD/StaticImage", "DefeatCameraMarker");
    mDefeatCameraMarker->setArea(CEGUI::UDim(1, -50), CEGUI::UDim(0, 10), CEGUI::UDim(0, 40), CEGUI::UDim(0, 40));
    mDefeatCameraMarker->setProperty("Image", DEFEAT_CAMERA_MARKER_IMAGE);
    mDefeatCameraMarker->setProperty("ImageColours", "FFFF4848");
    mDefeatCameraMarker->setProperty("FrameEnabled", "False");
    mDefeatCameraMarker->setProperty("BackgroundEnabled", "False");
    mDefeatCameraMarker->setMousePassThroughEnabled(true);
    mDefeatCameraMarker->setAlwaysOnTop(true);
    mRootWindow->addChild(mDefeatCameraMarker);

    mDefeatSubtitle = windowManager.createWindow("OD/StaticText", "DefeatSubtitle");
    mDefeatSubtitle->setFont("MedievalSharp-20");
    mDefeatSubtitle->setArea(CEGUI::UDim(0.1f, 0), CEGUI::UDim(0.8f, 0), CEGUI::UDim(0.8f, 0), CEGUI::UDim(0.1f, 0));
    mDefeatSubtitle->setProperty("TextColours", "FFFFFFFF");
    mDefeatSubtitle->setProperty("HorzFormatting", "CentreAligned");
    mDefeatSubtitle->setProperty("FrameEnabled", "False");
    mDefeatSubtitle->setProperty("BackgroundEnabled", "False");
    mDefeatSubtitle->setProperty("TextParsingEnabled", "False");
    mDefeatSubtitle->setProperty("VertFormatting", "CentreAligned");
    mDefeatSubtitle->setMousePassThroughEnabled(true);
    mDefeatSubtitle->setAlwaysOnTop(true);
    mRootWindow->addChild(mDefeatSubtitle);
}

void GameMode::destroyDefeatWindows()
{
    CEGUI::WindowManager& windowManager = CEGUI::WindowManager::getSingleton();
    CEGUI::Window** windows[5] = {&mDefeatTint, &mDefeatFade, &mDefeatSubtitle, &mDefeatCameraMarker,
        &mDefeatDebriefing};
    for(size_t i = 0; i < 5; ++i)
    {
        if(*windows[i] != nullptr)
            windowManager.destroyWindow(*windows[i]);
        *windows[i] = nullptr;
    }
}

void GameMode::hideInterfaceForDefeat()
{
    for(size_t index = 0; index < mRootWindow->getChildCount(); ++index)
    {
        CEGUI::Window* child = mRootWindow->getChildAtIdx(index);
        if(child == mDefeatTint || child == mDefeatFade || child == mDefeatSubtitle
           || child == mDefeatCameraMarker || child == mDefeatDebriefing)
            continue;
        if(child->isVisible())
            child->hide();
    }
}

void GameMode::startDefeatSwirl()
{
    mDefeatSwirlDone = true;
    Seat* conqueror = mGameMap->getSeatById(mDefeatSequence.getConquerorSeatId());
    if(conqueror == nullptr)
    {
        OD_LOG_INF("Defeat sequence: unknown conqueror seat, no swirl");
        return;
    }
    Ogre::ColourValue seatColour = conqueror->getColorValue();
    seatColour.a = 1.0f;

    // Away from the camera, so that the swirl visibly leaves the heart across the floor
    Ogre::Vector3 direction = ODFrameListener::getSingleton().getCameraManager()->getActiveCamera()
        ->getDerivedDirection();
    direction.z = 0.0f;
    if(direction.squaredLength() < 0.0001f)
        direction = Ogre::Vector3::UNIT_Y;
    direction.normalise();
    mDefeatSwirlDirection = direction;

    Ogre::Vector3 position = mDefeatHeartPosition;
    position.z = 0.15f;
    RenderManager::getSingleton().rrCreateFreeParticleEffect(DEFEAT_SWIRL_EFFECT_NAME, "DefeatSwirl",
        position, &seatColour);
    mDefeatSwirlEffectActive = true;
}

void GameMode::startDefeatBurst(float time)
{
    mDefeatBurstDone = true;
    // The heart explodes and the dungeon rumbles
    SoundEvents::playAt("Rooms/Heart/Destroyed", static_cast<float>(mDefeatHeartPosition.x),
        static_cast<float>(mDefeatHeartPosition.y));
    RenderManager& renderManager = RenderManager::getSingleton();
    if(mDefeatHeartShown)
    {
        renderManager.rrDestroyDefeatHeart();
        mDefeatHeartShown = false;
    }
    // A single frame may have run past the explosion phase; then its particles are skipped
    if(DefeatSequence::isExplosionEffectActiveAt(time))
    {
        Ogre::Vector3 position = mDefeatHeartPosition;
        position.z = DefeatHeartBurstSettings::BURST_HEIGHT;
        for(size_t i = 0; i < DEFEAT_BURST_EFFECT_COUNT; ++i)
            renderManager.rrCreateFreeParticleEffect(DEFEAT_BURST_EFFECT_NAMES[i], DEFEAT_BURST_EFFECT_SCRIPTS[i],
                position, nullptr);
        mDefeatExplosionEffectActive = true;
    }
    if(mDefeatSequence.isHeartKnown())
    {
        mDefeatRubble = DefeatHeartBurst::buildRubbleLayout();
        renderManager.rrCreateDefeatRubble(mDefeatRubble.size());
        mDefeatRubbleShown = true;
    }
}

void GameMode::stopDefeatEffects()
{
    RenderManager& renderManager = RenderManager::getSingleton();
    if(mDefeatExplosionEffectActive)
    {
        for(size_t i = 0; i < DEFEAT_BURST_EFFECT_COUNT; ++i)
            renderManager.rrDestroyFreeParticleEffect(DEFEAT_BURST_EFFECT_NAMES[i]);
    }
    if(mDefeatSwirlEffectActive)
        renderManager.rrDestroyFreeParticleEffect(DEFEAT_SWIRL_EFFECT_NAME);
    if(mDefeatHeartShown)
        renderManager.rrDestroyDefeatHeart();
    if(mDefeatRubbleShown)
        renderManager.rrDestroyDefeatRubble();
    mDefeatExplosionEffectActive = false;
    mDefeatSwirlEffectActive = false;
    mDefeatHeartShown = false;
    mDefeatRubbleShown = false;
}

void GameMode::updateDefeatSequence(std::chrono::steady_clock::time_point now)
{
    if(!mDefeatSequence.isStarted())
        return;

    const bool finished = mDefeatSequence.advanceTo(now);
    const float time = mDefeatSequence.getElapsed();
    RenderManager& renderManager = RenderManager::getSingleton();

    hideInterfaceForDefeat();
    mDefeatTint->setAlpha(DefeatSequence::redTintAlphaAt(time));
    mDefeatFade->setAlpha(DefeatSequence::blackAlphaAt(time));
    if(DefeatSequence::isSecondSubtitleVisibleAt(time))
        mDefeatSubtitle->setText(Gui::trCegui(DEFEAT_SECOND_SUBTITLE));
    else if(DefeatSequence::isFirstSubtitleVisibleAt(time))
        mDefeatSubtitle->setText(Gui::trCegui(DEFEAT_FIRST_SUBTITLE));
    else
        mDefeatSubtitle->setText("");

    if(!mDefeatBurstDone && DefeatHeartBurst::isBurstDueAt(time))
        startDefeatBurst(time);
    if(mDefeatHeartShown)
    {
        const Ogre::Vector3 shake(DefeatHeartBurst::heartShakeXAt(time), DefeatHeartBurst::heartShakeYAt(time), 0.0f);
        renderManager.rrUpdateDefeatHeart(mDefeatHeartPosition + shake, DefeatHeartBurst::heartPulseScaleAt(time),
            DefeatHeartBurst::heartGlowAt(time));
    }
    if(mDefeatRubbleShown)
    {
        const float sinceBurst = time - DefeatHeartBurstSettings::BURST_TIME;
        for(size_t i = 0; i < mDefeatRubble.size(); ++i)
        {
            const DefeatRubblePiece& piece = mDefeatRubble[i];
            const DefeatRubblePose pose = DefeatHeartBurst::rubblePoseAt(piece, sinceBurst);
            renderManager.rrMoveDefeatRubblePiece(i, mDefeatHeartPosition + Ogre::Vector3(pose.x, pose.y, pose.z),
                Ogre::Vector3(pose.tiltX, pose.tiltY, pose.turn), Ogre::Vector3(piece.scaleX, piece.scaleY, piece.scaleZ));
        }
    }

    if(mDefeatExplosionEffectActive && !DefeatSequence::isExplosionEffectActiveAt(time))
    {
        for(size_t i = 0; i < DEFEAT_BURST_EFFECT_COUNT; ++i)
            renderManager.rrDestroyFreeParticleEffect(DEFEAT_BURST_EFFECT_NAMES[i]);
        mDefeatExplosionEffectActive = false;
    }

    if(!mDefeatSwirlDone && mDefeatSequence.isSwirlWanted() && DefeatSequence::isSwirlActiveAt(time))
        startDefeatSwirl();
    if(mDefeatSwirlEffectActive)
    {
        if(DefeatSequence::isSwirlActiveAt(time))
        {
            Ogre::Vector3 position = mDefeatHeartPosition
                + mDefeatSwirlDirection * (DefeatSequenceSettings::SWIRL_DISTANCE
                    * DefeatSequence::swirlProgressAt(time));
            position.z = 0.15f;
            renderManager.rrMoveFreeParticleEffect(DEFEAT_SWIRL_EFFECT_NAME, position);
        }
        else
        {
            renderManager.rrDestroyFreeParticleEffect(DEFEAT_SWIRL_EFFECT_NAME);
            mDefeatSwirlEffectActive = false;
        }
    }

    if(finished)
        onDefeatSequenceFinished();
}

void GameMode::onDefeatSequenceFinished()
{
    OD_LOG_INF("Defeat sequence finished");
    // The screen is black: the rubble and whatever effect is left can go
    stopDefeatEffects();
    if(!mDefeatSequence.openDebriefing())
        return;
    // The screen stays black; the subtitle and the camera marker make room for the debriefing
    mDefeatSubtitle->hide();
    mDefeatCameraMarker->hide();
    showDefeatDebriefing();
}

//! \brief Shows the existing result window for defeat or an acknowledged campaign victory.
//! The window is registered with the Gui so that the "@key" texts of its layout are translated. It opens with the sound
//! of the victory or of the defeat.
void GameMode::showDefeatDebriefing()
{
    mDefeatDebriefing = CEGUI::WindowManager::getSingleton().loadLayoutFromFile("WindowDefeatDebriefing.layout");
    mDefeatDebriefing->setAlwaysOnTop(true);
    mRootWindow->addChild(mDefeatDebriefing);
    getModeManager().getGui().registerWindowHierarchy(mDefeatDebriefing);

    const std::string nick = mGameMap->getLocalPlayer()->getNick();
    mDefeatDebriefing->getChild("Panel/PlayerName")->setText(reinterpret_cast<const CEGUI::utf8*>(nick.c_str()));
    // The statistics snapshot taken by the server at the defeat wins over the client's own values
    const bool hasStatistics = ODClient::getSingleton().hasLevelStatistics();
    const LevelStatistics& statistics = ODClient::getSingleton().getLevelStatistics();
    mDefeatDebriefing->getChild("Panel/Outcome")->setText(Gui::toCeguiText(debriefingOutcomeText(debriefingLevelWon(hasStatistics, statistics, false))));
    SoundEvents::playInterface(debriefingLevelWon(hasStatistics, statistics, false) ? SoundInterface::VictoryWindow :
        SoundInterface::DefeatWindow);
    const int64_t clientSeconds = debriefingElapsedSeconds(mGameMap->getTurnNumber(), ODApplication::turnsPerSecond);
    const int64_t seconds = debriefingSeconds(hasStatistics, statistics, clientSeconds);
    std::map<std::string, std::string> elapsedValues;
    elapsedValues["time"] = formatDebriefingTime(seconds);
    mDefeatDebriefing->getChild("Panel/Elapsed")->setText(Gui::toCeguiText(Translation::tr(DEFEAT_DEBRIEFING_ELAPSED, elapsedValues)));
    if(hasStatistics)
        fillDefeatStatistics(buildDebriefingTable(statistics));

    addEventConnection(
        mDefeatDebriefing->getChild("Panel/ConfirmButton")->subscribeEvent(
            CEGUI::PushButton::EventClicked,
            debriefingLevelWon(hasStatistics, statistics, false) && Campaign::getSingleton().isActive()
                ? CEGUI::Event::Subscriber(&GameMode::onClickCampaignVictoryConfirm, this)
                : CEGUI::Event::Subscriber(&GameMode::onClickDefeatDebriefingConfirm, this)
        )
    );

    // The pointer is back for the button. The CEGUI arrow image of this game is transparent
    // (OpenDungeonsSkin/MouseArrow): the visible pointer is the keeper hand, which the sequence hid.
    CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(true);
    RenderManager& renderManager = RenderManager::getSingleton();
    if(!renderManager.isKeeperHandVisible())
        renderManager.rrToggleHandSelectorVisibility();
}

void GameMode::fillDefeatStatistics(const std::vector<DebriefingTableRow>& rows)
{
    if(rows.empty())
        return;

    CEGUI::WindowManager& windowManager = CEGUI::WindowManager::getSingleton();
    CEGUI::Window* area = mDefeatDebriefing->getChild("Panel/StatisticsArea");
    for(size_t row = 0; row < rows.size(); ++row)
    {
        CEGUI::Window* label = windowManager.createWindow("OD/StaticText", "DefeatStatisticsLabel" + std::to_string(row));
        label->setProperty("Area", debriefingLabelArea(row));
        label->setProperty("Font", "MedievalSharp-12");
        label->setProperty("FrameEnabled", "False");
        label->setProperty("BackgroundEnabled", "False");
        label->setProperty("HorzFormatting", "LeftAligned");
        label->setProperty("VertFormatting", "CentreAligned");
        label->setText(rows[row].mLabel);
        area->addChild(label);

        const std::vector<DebriefingTableCell>& cells = rows[row].mCells;
        for(size_t column = 0; column < cells.size(); ++column)
        {
            // A seat the client does not know is drawn in white
            Seat* seat = mGameMap->getSeatById(cells[column].mSeatId);
            const Ogre::ColourValue colour = (seat == nullptr) ? Ogre::ColourValue::White : seat->getColorValue();
            CEGUI::Window* cell = windowManager.createWindow("OD/StaticText",
                "DefeatStatisticsCell" + std::to_string(row) + "_" + std::to_string(column));
            cell->setProperty("Area", debriefingCellArea(row, column, cells.size()));
            cell->setProperty("Font", "MedievalSharp-12");
            cell->setProperty("FrameEnabled", "False");
            cell->setProperty("BackgroundEnabled", "False");
            cell->setProperty("HorzFormatting", "CentreAligned");
            cell->setProperty("VertFormatting", "CentreAligned");
            cell->setProperty("TextColours", debriefingColourText(colour.getAsARGB()));
            cell->setText(cells[column].mText);
            area->addChild(cell);
        }
    }
    area->show();
}

bool GameMode::moveTrapProductionOrderEarlier(const CEGUI::EventArgs&)
{
    return moveTrapProductionOrder(true);
}

bool GameMode::moveTrapProductionOrderLater(const CEGUI::EventArgs&)
{
    return moveTrapProductionOrder(false);
}

bool GameMode::hideSkillWindow(const CEGUI::EventArgs&)
{
    closeSkillWindow(false);
    return true;
}

bool GameMode::unselectAllSkillWindow(const CEGUI::EventArgs&)
{
    mSkillPending.clear();
    mSkillCurrentCompletion.resetValue();
    refreshGuiSkill(true);
    return true;
}

bool GameMode::applySkillWindow(const CEGUI::EventArgs& e)
{
    closeSkillWindow(true);
    return true;
}

void GameMode::closeSkillWindow(bool saveSkill)
{
    endSkillTree(saveSkill);
    mRootWindow->getChild("SkillTreeWindow")->hide();
}

bool GameMode::toggleSkillWindow(const CEGUI::EventArgs& e)
{
    CEGUI::Window* skill = mRootWindow->getChild("SkillTreeWindow");

    if (skill->isVisible())
    {
        closeSkillWindow(false);
    }
    else
    {
        showSkillWindow(e);
    }
    return true;
}

bool GameMode::showOptionsWindow(const CEGUI::EventArgs&)
{
    setOptionsPage(false);
    closeAllTopWindows();
    CEGUI::Window* options = mRootWindow->getChild("GameOptionsWindow");
    options->show();
    options->moveToFront();
    return true;
}

bool GameMode::hideOptionsWindow(const CEGUI::EventArgs& /*e*/)
{
    mRootWindow->getChild("GameOptionsWindow")->hide();
    return true;
}

//! \brief Opens or closes the options window; it does not open while the player possesses a creature.
bool GameMode::toggleOptionsWindow(const CEGUI::EventArgs& e)
{
    if(CEGUI::System::getSingleton().getDefaultGUIContext().getModalWindow() != nullptr)
        return true;

    // The options menu (with saving) is not reachable while possessing
    if(isLocalPlayerPossessing())
        return true;

    CEGUI::Window* options = mRootWindow->getChild("GameOptionsWindow");

    if (options->isVisible())
        hideOptionsWindow(e);
    else
        showOptionsWindow(e);
    return true;
}

//! \brief Switches the options page and fits its visible entries inside the window.
//! The options page holds only the game options (Save Game, Load Game, Settings, Help, End Game, Continue Game);
//! Objectives, Skill and Production are opened from the game bar (INGAME-QS-11 K7).
void GameMode::setOptionsPage(bool endGame)
{
    CEGUI::Window* options = mRootWindow->getChild("GameOptionsWindow");
    for(const char* name : {"SaveGameButton", "LoadGameButton", "SettingsButton", "HelpButton", "EndGameButton"})
        options->getChild(name)->setVisible(!endGame);
    for(const char* name : {"QuitGameButton", "ExitGameButton", "RestartLevelButton", "BackButton"})
        options->getChild(name)->setVisible(endGame);
    mOptionsEndGame = endGame;
    options->setText(Gui::trCegui(endGame ? "mode.game.options.end_game" : "mode.game.options.title"));

    std::vector<const char*> entries = endGame ?
        std::vector<const char*>{"QuitGameButton", "ExitGameButton", "RestartLevelButton", "BackButton", "ContinueButton"} :
        std::vector<const char*>{"SaveGameButton", "LoadGameButton", "SettingsButton", "HelpButton",
            "EndGameButton", "ContinueButton"};
    const bool canSave = ODServer::getSingleton().isConnected() &&
        ODServer::getSingleton().getServerMode() != ServerMode::ModeGameMultiPlayer;
    options->getChild("SaveGameButton")->setVisible(!endGame && canSave);
    options->getChild("LoadGameButton")->setVisible(!endGame && canSave);
    if(!endGame && !canSave)
    {
        entries.erase(entries.begin(), entries.begin() + 2);
    }
    Gui& gui = mModeManager->getGui();
    const CEGUI::Sizef display = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    // The window frame of the menu sheet takes 134 design pixels of height (title on the top rail, wider bottom
    // rail, margins); every entry gets a row of 66 design pixels, so the menu template buttons have the height and
    // spacing of the main menu buttons and the window height follows the number of entries.
    const float height = std::min(0.95f, (134.0f + 66.0f * entries.size()) * gui.getLayoutScale() / display.d_height);
    gui.setScaledArea(options, CEGUI::URect(CEGUI::UDim(0.5f, -176), CEGUI::UDim(0.5f - height / 2.0f, 0),
        CEGUI::UDim(0.5f, 176), CEGUI::UDim(0.5f + height / 2.0f, 0)));
    const float step = 0.78f / entries.size();
    for(size_t i = 0; i < entries.size(); ++i)
    {
        const float top = 0.12f + step * i;
        gui.setScaledArea(options->getChild(entries[i]), CEGUI::URect(CEGUI::UDim(0, 24), CEGUI::UDim(top, 0),
            CEGUI::UDim(1, -24), CEGUI::UDim(top + step * 58.0f / 66.0f, 0)));
    }
}

bool GameMode::showEndGameFromOptions(const CEGUI::EventArgs&)
{
    setOptionsPage(true);
    mRootWindow->getChild("GameOptionsWindow")->moveToFront();
    return true;
}

bool GameMode::closeOptionsWindow(const CEGUI::EventArgs& e)
{
    if(mRootWindow->getChild("GameOptionsWindow/BackButton")->isVisible())
        return showOptionsWindow(e);
    return hideOptionsWindow(e);
}

bool GameMode::showRestartLevelFromOptions(const CEGUI::EventArgs& /*e*/)
{
    mExitToDesktop = false;
    mRestartLevel = true;
    popupExit(!mGameMap->getGamePaused());
    return true;
}

bool GameMode::showQuitMenuFromOptions(const CEGUI::EventArgs& /*e*/)
{
    mExitToDesktop = false;
    mRestartLevel = false;
    popupExit(!mGameMap->getGamePaused());
    return true;
}

bool GameMode::showExitApplicationFromOptions(const CEGUI::EventArgs& /*e*/)
{
    mExitToDesktop = true;
    mRestartLevel = false;
    popupExit(!mGameMap->getGamePaused());
    return true;
}

//! \brief Opens the saved-game browser over a local single-player game.
bool GameMode::loadGame(const CEGUI::EventArgs&)
{
    if(!ODServer::getSingleton().isConnected() ||
       ODServer::getSingleton().getServerMode() == ServerMode::ModeGameMultiPlayer)
        return true;
    hideOptionsWindow();
    if(!mLoadBrowser)
        mLoadBrowser.reset(new MenuModeLoad(mModeManager, true));
    mLoadBrowser->activate();
    return true;
}

//! \brief Saves only local single-player or loaded games, and never while the player possesses a creature.
bool GameMode::saveGame(const CEGUI::EventArgs& /*e*/)
{
    if(!ODServer::getSingleton().isConnected() ||
       ODServer::getSingleton().getServerMode() == ServerMode::ModeGameMultiPlayer)
        return true;

    // No saving while possessing
    if(isLocalPlayerPossessing())
        return true;

    // Saving is available only when the local server is not a multiplayer server.
    hideOptionsWindow();
    showEventMessages();

    if(ODClient::getSingleton().isConnected())
    {
        // Send a message to the server telling it we want to drop the creature
        ClientNotification *clientNotification = new ClientNotification(
            ClientNotificationType::askSaveMap);
        clientNotification->mPacket << std::string() << std::string();
        ODClient::getSingleton().queueClientNotification(clientNotification);
    }
    return true;
}

void GameMode::receiveEventShortNotice(EventMessage* event)
{
    // The base mode retains ownership; gameplay presents one notice per tab.
    mEventMessages.emplace_back(event);
    CEGUI::Window* tab = CEGUI::WindowManager::getSingleton().createWindow("OD/GameTabButton");
    tab->setProperty("NavigationFrame", "True");
    tab->setProperty("NormalImage", MESSAGE_TAB_IMAGE);
    tab->setTooltipText(Gui::trCegui("mode.game.message.tab"));
    tab->setUserString(Gui::USER_STRING_CONTEXT_HELP, Gui::trCegui("mode.game.message.tab_help"));
    tab->setRiseOnClickEnabled(false);
    tab->setUserData(event);
    tab->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GameMode::onEventMessageTabClicked, this));
    tab->subscribeEvent(CEGUI::Window::EventMouseClick,
        CEGUI::Event::Subscriber(&GameMode::onEventMessagesClicked, this));
    mRootWindow->getChild("MessageQueue")->addChild(tab);
    mMessageTabs.push_back({event, tab, false, -1.0f});
    if(mRootWindow->getChild("GameEventText")->isVisible())
    {
        // In particular, a pending save shows its real response without raising
        // the message window over another dialog opened in the meantime.
        showEventMessage(event, false);
    }
    updateEventMessageIndicator(0.0f);
}

//! \brief Design pixels of the event panel bottom edge above the screen bottom (matches WindowGameEvent.layout).
static const float EVENT_PANEL_BOTTOM_OFFSET = 193.0f;
//! \brief Design pixels of frame inset and scrollbar subtracted from the message width when wrapping.
static const float EVENT_PANEL_TEXT_INSET = 44.0f;

//! \brief The width of a UTF-8 text of an event message in the font of the message window.
static float measureEventText(const CEGUI::Font* font, const std::string& text)
{
    return font->getTextExtent(reinterpret_cast<const CEGUI::utf8*>(text.c_str()));
}

//! \brief Sets the height of the event panel so that it fits the wrapped message text plus the button row.
//! \param gui The gui, used for the layout scale and to store the design area.
//! \param panel The GameEventText window.
//! \param message The text of the message, empty for no message.
//! The text block is limited to a third of the screen height; longer texts scroll.
static void fitEventPanelToText(Gui& gui, CEGUI::Window* panel, const std::string& message)
{
    CEGUI::Window* text = panel->getChild("Message");
    const float scale = gui.getLayoutScale();
    const CEGUI::Sizef display = CEGUI::System::getSingleton().getRenderer()->getDisplaySize();
    const float availableWidth = std::max(1.0f, panel->getPixelSize().d_width * 0.86f - EVENT_PANEL_TEXT_INSET * scale);
    const CEGUI::Font* font = text->getFont();
    const float lineHeight = font->getLineSpacing();

    // Greedy word wrap with the real font extents, one line at least; Chinese and Japanese text breaks between its
    // characters, as CEGUI wraps it with the text parser of the game (Translation::countWrappedLines)
    const std::function<float(const std::string&)> measure = std::bind(&measureEventText, font, std::placeholders::_1);
    const size_t lines = Translation::countWrappedLines(message, availableWidth, measure);

    const float textHeight = std::min(static_cast<float>(lines) * lineHeight, display.d_height / 3.0f);
    const float height = textHeight + 8.0f * lineHeight;
    const float unit = lineHeight / height;
    gui.setScaledArea(panel, CEGUI::URect(CEGUI::UDim(0.6f, 0.0f), CEGUI::UDim(1.0f - height / display.d_height, -EVENT_PANEL_BOTTOM_OFFSET),
        CEGUI::UDim(1.0f, -20.0f), CEGUI::UDim(1.0f, -EVENT_PANEL_BOTTOM_OFFSET)));
    text->setArea(CEGUI::URect(CEGUI::UDim(0.07f, 0), CEGUI::UDim(2.0f * unit, 0),
        CEGUI::UDim(0.93f, 0), CEGUI::UDim(1.0f - 6.0f * unit, 0)));
    const char* names[] = {"Dismiss", "Close", "DismissLabel", "CloseLabel"};
    for(size_t i = 0; i < 4; ++i)
    {
        const float x = (i % 2 == 0) ? 0.2f : 0.6f;
        const bool label = i >= 2;
        panel->getChild(names[i])->setArea(CEGUI::URect(CEGUI::UDim(x - (label ? 0.05f : 0.0f), 0),
            CEGUI::UDim(1.0f - (label ? 3.0f : 5.0f) * unit, 0),
            CEGUI::UDim(x + (label ? 0.1f : 0.05f), 0), CEGUI::UDim(1.0f - (label ? 2.0f : 3.0f) * unit, 0)));
    }
}

void GameMode::showEventMessages()
{
    CEGUI::Window* events = mRootWindow->getChild("GameEventText");
    mSelectedEventMessage = nullptr;
    events->getChild("Message")->setText("");
    fitEventPanelToText(mModeManager->getGui(), events, "");
    events->getChild("Dismiss")->disable();
    events->show();
    events->moveToFront();
}

void GameMode::showEventMessage(EventMessage* message, bool raiseWindow)
{
    std::vector<MessageTab>::iterator found = std::find_if(mMessageTabs.begin(), mMessageTabs.end(),
        [message](const MessageTab& tab) { return tab.message == message; });
    if(found == mMessageTabs.end())
        return;
    found->read = true;
    mSelectedEventMessage = message;
    CEGUI::Window* events = mRootWindow->getChild("GameEventText");
    CEGUI::Window* text = events->getChild("Message");
    text->setText(reinterpret_cast<const CEGUI::utf8*>(message->getMessageAsString().c_str()));
    fitEventPanelToText(mModeManager->getGui(), events, message->getMessageAsString());
    static_cast<CEGUI::Scrollbar*>(text->getChild("__auto_vscrollbar__"))->setScrollPosition(0);
    events->getChild("Dismiss")->enable();
    events->show();
    if(raiseWindow)
        events->moveToFront();
    updateEventMessageIndicator(0.0f);
}

void GameMode::dismissEventMessage(EventMessage* message)
{
    std::vector<MessageTab>::iterator found = std::find_if(mMessageTabs.begin(), mMessageTabs.end(),
        [message](const MessageTab& tab) { return tab.message == message; });
    if(found == mMessageTabs.end())
        return;
    if(mSelectedEventMessage == message)
    {
        mSelectedEventMessage = nullptr;
        mRootWindow->getChild("GameEventText")->hide();
        mRootWindow->getChild("GameEventText/Message")->setText("");
    }
    CEGUI::WindowManager::getSingleton().destroyWindow(found->window);
    mMessageTabs.erase(found);
    mEventMessages.erase(std::remove(mEventMessages.begin(), mEventMessages.end(), message), mEventMessages.end());
    delete message;
    updateEventMessageIndicator(0.0f);
}

bool GameMode::onEventMessagesClicked(const CEGUI::EventArgs& arg)
{
    const CEGUI::MouseEventArgs& mouse = static_cast<const CEGUI::MouseEventArgs&>(arg);
    if(mouse.button == CEGUI::RightButton)
        dismissEventMessage(static_cast<EventMessage*>(mouse.window->getUserData()));
    return true;
}

void GameMode::updateEventMessageIndicator(float elapsed)
{
    CEGUI::Window* queue = mRootWindow->getChild("MessageQueue");
    const float height = queue->getPixelSize().d_height;
    if(height <= 0)
        return;
    const float width = queue->getPixelSize().d_width;
    const float entry = (width - queue->getChild("Receiver")->getPixelSize().d_width) / height;
    const float tabWidth = MESSAGE_TAB_DESIGN_WIDTH / MESSAGE_QUEUE_DESIGN_HEIGHT;
    const float spacing = MESSAGE_TAB_DESIGN_SPACING / MESSAGE_QUEUE_DESIGN_HEIGHT;
    mEventMessageFlashTime = std::fmod(mEventMessageFlashTime + std::max(0.0f, elapsed), MESSAGE_GLOW_PERIOD);
    const std::string unreadGlow = messageTabGlowColour(false, mEventMessageFlashTime);
    float precedingPosition = -spacing;
    for(size_t i = 0; i < mMessageTabs.size(); ++i)
    {
        MessageTab& tab = mMessageTabs[i];
        const float destination = i * spacing;
        if(destination + tabWidth > entry)
        {
            // Keep excess notices pending instead of deleting or overlapping them.
            tab.window->hide();
            tab.position = -1.0f;
            continue;
        }
        if(tab.position < 0)
            tab.position = std::max(entry, precedingPosition + spacing);
        tab.position = std::max(destination, tab.position - std::max(0.0f, elapsed) * MESSAGE_TAB_SLIDE_SPEED);
        precedingPosition = tab.position;
        tab.window->setArea(CEGUI::UDim(0, tab.position * height), CEGUI::UDim(0, 0),
            CEGUI::UDim(0, tabWidth * height), CEGUI::UDim(1, 0));
        // The picture stays the same for read and unread tabs; only the glow over the frame changes.
        if(tab.window->getProperty("NormalImage") != MESSAGE_TAB_IMAGE)
            tab.window->setProperty("NormalImage", MESSAGE_TAB_IMAGE);
        const std::string glow = tab.read ? MESSAGE_NO_GLOW : unreadGlow;
        if(tab.window->getProperty("SelectionColour") != glow)
            tab.window->setProperty("SelectionColour", glow);
        tab.window->show();
    }
}

bool GameMode::onEventMessageTabClicked(const CEGUI::EventArgs& arg)
{
    const CEGUI::WindowEventArgs& windowArgs = static_cast<const CEGUI::WindowEventArgs&>(arg);
    showEventMessage(static_cast<EventMessage*>(windowArgs.window->getUserData()), true);
    return true;
}

bool GameMode::onEventCloseClicked(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("GameEventText")->hide();
    return true;
}

bool GameMode::onEventDismissClicked(const CEGUI::EventArgs&)
{
    dismissEventMessage(mSelectedEventMessage);
    return true;
}

bool GameMode::raiseShownDialog(const CEGUI::EventArgs& e)
{
    CEGUI::Window* window = static_cast<const CEGUI::WindowEventArgs&>(e).window;
    window->setAlwaysOnTop(true);
    window->moveToFront();
    return true;
}

bool GameMode::showSettingsFromOptions(const CEGUI::EventArgs& /*e*/)
{
    closeAllTopWindows();
    mRootWindow->getChild("GameOptionsWindow")->hide();
    CEGUI::Window* navigation = mRootWindow->getChild("SettingsNavigationWindow");
    navigation->setModalState(true);
    navigation->show();
    navigation->moveToFront();
    return true;
}

void GameMode::initializeSettingsNavigation()
{
    CEGUI::Window* navigation = mRootWindow->getChild("SettingsNavigationWindow");
    navigation->hide();
    for(const char* page : {"Video", "Audio", "Input", "Game"})
    {
        addEventConnection(navigation->getChild(page)->subscribeEvent(CEGUI::PushButton::EventClicked,
            CEGUI::Event::Subscriber(&GameMode::openSettingsNavigationPage, this)));
    }
    addEventConnection(navigation->getChild("Cameras")->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GameMode::openSettingsNavigationCameras, this)));
    addEventConnection(navigation->getChild("Continue")->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GameMode::closeSettingsNavigation, this)));
    addEventConnection(navigation->getChild("Back")->subscribeEvent(CEGUI::PushButton::EventClicked,
        CEGUI::Event::Subscriber(&GameMode::backFromSettingsNavigation, this)));
    addEventConnection(navigation->subscribeEvent(CEGUI::FrameWindow::EventCloseClicked,
        CEGUI::Event::Subscriber(&GameMode::backFromSettingsNavigation, this)));
    for(const char* name : {"SettingsWindow", "UserCamerasWindow"})
    {
        addEventConnection(mRootWindow->getChild(name)->subscribeEvent(CEGUI::Window::EventHidden,
            CEGUI::Event::Subscriber(&GameMode::returnToSettingsNavigation, this)));
    }
}

bool GameMode::closeSettingsNavigation(const CEGUI::EventArgs&)
{
    CEGUI::Window* navigation = mRootWindow->getChild("SettingsNavigationWindow");
    navigation->setModalState(false);
    navigation->hide();
    return true;
}

bool GameMode::openSettingsNavigationPage(const CEGUI::EventArgs& e)
{
    // The navigation buttons are named like the settings pages they open.
    const CEGUI::WindowEventArgs& windowArgs = static_cast<const CEGUI::WindowEventArgs&>(e);
    const std::string page = windowArgs.window->getName().c_str();
    closeSettingsNavigation(e);
    mReturningToSettingsNavigation = true;
    mSettings.showPage(page);
    return true;
}

bool GameMode::openSettingsNavigationCameras(const CEGUI::EventArgs& e)
{
    closeSettingsNavigation(e);
    mReturningToSettingsNavigation = true;
    return showUserCameras(e);
}

bool GameMode::backFromSettingsNavigation(const CEGUI::EventArgs& e)
{
    closeSettingsNavigation(e);
    return showOptionsWindow(e);
}

bool GameMode::returnToSettingsNavigation(const CEGUI::EventArgs&)
{
    if(mReturningToSettingsNavigation)
    {
        mReturningToSettingsNavigation = false;
        showSettingsFromOptions();
    }
    return true;
}

bool GameMode::showHelpWindow(const CEGUI::EventArgs&)
{
    closeAllTopWindows();
    mRootWindow->getChild("GameOptionsWindow")->hide();
    mRootWindow->getChild("GameHelpWindow")->show();
    return true;
}

bool GameMode::hideHelpWindow(const CEGUI::EventArgs& /*e*/)
{
    mRootWindow->getChild("GameHelpWindow")->hide();
    return true;
}

bool GameMode::toggleHelpWindow(const CEGUI::EventArgs& e)
{
    CEGUI::Window* helpWindow = mRootWindow->getChild("GameHelpWindow");
    if (!helpWindow->isVisible())
        showHelpWindow(e);
    else
        hideHelpWindow(e);
    return true;
}

//! \brief Sets the tooltips of the buttons of the worker and the fighter creature group; the tooltip of the layout stays
//! as the context help. After a language change Gui::translateAll has written the layout tooltip of the new language
//! (its listener runs first): a tooltip that is no longer the group tooltip set here becomes the context help again.
void GameMode::setCreatureGroupTooltips()
{
    const std::string workerKey = "mode.game.group.workers";
    const std::string fighterKey = "mode.game.group.fighters";
    const CEGUI::String groupTooltipString = "CreatureGroupTooltip";
    const std::pair<std::string, std::string> groups[2] = {std::make_pair(Gui::BUTTON_CREATURE_WORKER, workerKey),
        std::make_pair(Gui::BUTTON_CREATURE_FIGHTER, fighterKey)};
    for(uint32_t index = 0; index < 2; ++index)
    {
        CEGUI::Window* button = mRootWindow->getChild(groups[index].first);
        if(!button->isUserStringDefined(Gui::USER_STRING_CONTEXT_HELP) ||
           !button->isUserStringDefined(groupTooltipString) ||
           (button->getTooltipText() != button->getUserString(groupTooltipString)))
            button->setUserString(Gui::USER_STRING_CONTEXT_HELP, button->getTooltipText());
        const CEGUI::String groupTooltip = Gui::trCegui(groups[index].second);
        button->setTooltipText(groupTooltip);
        button->setUserString(groupTooltipString, groupTooltip);
    }
}

//! \brief Shows the hero level of the sandbox window on its button.
void GameMode::setSandboxHeroLevelText()
{
    std::map<std::string, std::string> values;
    values["level"] = Helper::toString(mSandboxHeroLevel);
    mRootWindow->getChild("SandboxWindow/HeroLevelButton")->setText(
        Gui::toCeguiText(Translation::tr("mode.game.sandbox.hero_level", values)));
}

//! \brief The title of the window that defines the user cameras, with the number of the chosen slot.
CEGUI::String GameMode::getUserCameraTitle() const
{
    std::map<std::string, std::string> values;
    values["slot"] = Helper::toString(mUserCameraSlot + 1);
    return Gui::toCeguiText(Translation::tr("mode.game.camera.define", values));
}

//! \brief Sets the texts again that this mode set once, after the language changed, and makes the texts that are only
//! updated when their value changes (countdowns, sandbox status, specials) be written again.
void GameMode::onLanguageChanged()
{
    if(mRootWindow == nullptr)
        return;

    setHelpWindowText();
    setCreatureGroupTooltips();
    mRootWindow->getChild("GameOptionsWindow")->setText(
        Gui::trCegui(mOptionsEndGame ? "mode.game.options.end_game" : "mode.game.options.title"));
    if(mGameMap->isSandbox())
        setSandboxHeroLevelText();
    if(mPossessionBar != nullptr && mPossessionBar->isChild(POSSESSION_BAR_EXIT_PLATE))
        mPossessionBar->getChild(POSSESSION_BAR_EXIT_PLATE)->setText(Gui::trCegui(POSSESSION_BAR_EXIT_TEXT));
    // The values shown are compared with the received ones, so that they are written again in the next frame
    mTimeLimitShown = -1;
    mWaveCountdownShown = -1;
    mRaidCountdownShown = -1;
    mSandboxScoreShown.clear();
    mSandboxRoomShown.clear();
    std::fill(mSpecialCountsShown.begin(), mSpecialCountsShown.end(), std::numeric_limits<uint32_t>::max());
    if(mGameMap->getLocalPlayer() != nullptr && mGameMap->getLocalPlayer()->getSeat() != nullptr)
        refreshGuiSkill(true);
}

//! \brief Lists the game controls and their keyboard shortcuts.
//! \brief Lists the current camera, keeper and room-window controls in the help page.
//! \brief Lists the game controls, including merchant, laboratory and full-map shortcuts.
void GameMode::setHelpWindowText()
{
    CEGUI::Window* textWindow = mRootWindow->getChild("GameHelpWindow/TextDisplay");
    const std::string formatTitleOn = "[font='MedievalSharp-12'][colour='FFF2C860']";
    const std::string formatTitleOff = "[font='MedievalSharp-10'][colour='FFE8DCC0']";
    std::stringstream txt("");
    txt << Translation::tr("mode.game.help.intro");
    txt << formatTitleOn << Translation::tr("mode.game.help.camera.title") << formatTitleOff << std::endl
        << Translation::tr("mode.game.help.camera.body");
    txt << formatTitleOn << Translation::tr("mode.game.help.hand.title") << formatTitleOff << std::endl
        << Translation::tr("mode.game.help.hand.body");
    txt << formatTitleOn << Translation::tr("mode.game.help.workflow.title") << formatTitleOff << std::endl
        << Translation::tr("mode.game.help.workflow.body");
    txt << formatTitleOn << Translation::tr("mode.game.help.tips.title") << formatTitleOff << std::endl
        << Translation::tr("mode.game.help.tips.body");
    txt << std::endl << std::endl << Translation::tr("mode.game.help.closing") << std::endl;
    textWindow->setText(Gui::toCeguiText(txt.str()));
}

//! \brief Updates research icons, progress and the plain-language hover state without changing research rules.
//! \brief In a campaign level the research field and the build navigation of rooms, spells, traps and doors follow the
//! research state. The research field shows an entry from the start or researched with its real icon, an allowed but
//! unresearched one with its darkened icon under the padlock (queueable) and a forbidden one as the question mark in
//! place of its icon (not clickable). The build navigation shows only researched entries, never a padlock or a
//! question mark; traps and doors stay hidden while the keeper has no built Workshop. Skirmish and multiplayer keep
//! the navigation and tree of before.
//! The skill of a room whose room package is missing is shown not allowed and its build button stays hidden.
//! An entry at the research level cap of the level shows its maximum.
void GameMode::refreshSkillButtonState(const std::string& skillButtonName, const std::string& castButtonName,
        const std::string& skillProgressBarName, SkillType resType)
{
    // Determine the widget name and button accordingly to the SkillType given
    Seat* localPlayerSeat = mGameMap->getLocalPlayer()->getSeat();
    const uint32_t level = localPlayerSeat->getSkillLevel(resType);
    bool isDone = level >= 3;
    // The skill of a room whose room package is missing cannot be researched and its build button stays hidden
    const bool isContentAvailable = SkillManager::isSkillContentAvailable(resType);
    bool isAllowed = !localPlayerSeat->isSkillNotAllowed(resType) && isContentAvailable;
    uint32_t queueNumber = 0;
    if(!isDone)
    {
        const std::vector<SkillType>& skillNotAllowed = localPlayerSeat->getSkillNotAllowed();
        if(std::find(skillNotAllowed.begin(), skillNotAllowed.end(), resType) != skillNotAllowed.end())
        {
            // Skill is not allowed
            isAllowed = false;
        }
        else
        {
            // If we are currently changing the skill window, we display the temporary
            // modified pending list
            if(mIsSkillWindowOpen)
            {
                uint32_t cpt = 1;
                for (SkillType pendingRes : mSkillPending)
                {
                    if (pendingRes == resType)
                    {
                        queueNumber = cpt;
                        break;
                    }
                    ++cpt;
                }
            }
            else
            {
                queueNumber = localPlayerSeat->isSkillPending(resType);
            }
        }
    }

    const std::string okIcon = "OpenDungeonsIcons/CheckIcon";
    const std::string pendingIcon = "OpenDungeonsIcons/HourglassIcon";
    const std::string abortIcon = "OpenDungeonsIcons/AbortIcon";
    const std::string workIcon = "OpenDungeonsIcons/CogIcon";

    float curSkillProgress;
    SkillType curResType;
    if(!localPlayerSeat->getCurrentSkillProgress(curResType, curSkillProgress))
    {
        curResType = SkillType::nullSkillType;
    }

    // We show/hide the icons depending on available skills
    CEGUI::Window* guiSheet = mRootWindow;
    CEGUI::Window* skillsWindow = guiSheet->getChild("SkillTreeWindow/Skills");

    CEGUI::Window* skillButton = skillsWindow->getChild(skillButtonName);
    CEGUI::ProgressBar* skillProgressBar =
        static_cast<CEGUI::ProgressBar*>(skillsWindow->getChild(skillProgressBarName));
    if(!isAllowed)
    {
        if(!castButtonName.empty())
            guiSheet->getChild(castButtonName)->show();
        skillButton->setText("");
        skillButton->setProperty("StateImage", abortIcon);
        skillButton->setProperty("StateImageColour", RESEARCH_ICON_COLOUR_UNAVAILABLE);
        skillButton->setEnabled(false);
        skillProgressBar->hide();
    }
    else if(isDone)
    {
        if(!castButtonName.empty())
            guiSheet->getChild(castButtonName)->show();
        skillButton->setText("");
        skillButton->setProperty("StateImage", okIcon);
        skillButton->setProperty("StateImageColour", RESEARCH_ICON_COLOUR_DONE);
        skillButton->setEnabled(false);
        skillProgressBar->hide();
    }
    else if(resType == curResType)
    {
        // The skill is not available but skill is being done
        if(!castButtonName.empty())
            guiSheet->getChild(castButtonName)->hide();
        if(queueNumber == 0)
            skillButton->setText("");
        else
            skillButton->setText(Helper::toString(queueNumber));

        skillButton->setProperty("StateImage", workIcon);
        skillButton->setProperty("StateImageColour", RESEARCH_ICON_COLOUR_WORKING);
        skillButton->setEnabled(true);
        if (curSkillProgress > 0.0f)
        {
            // We reload the values is the current skill changed or if its value changed
            skillProgressBar->show();
            if((mSkillCurrentCompletion.mProgressBar != skillProgressBar) ||
               (mSkillCurrentCompletion.mCompleteness != curSkillProgress))
            {
                mSkillCurrentCompletion.setValue(skillProgressBar, curSkillProgress);
                skillProgressBar->setProgress(0);
            }
        }
        else
        {
            skillProgressBar->hide();
        }
    }
    else if (queueNumber >= 1)
    {
        // The skill is not available but skill is pending
        if(!castButtonName.empty())
            guiSheet->getChild(castButtonName)->hide();
        skillButton->setText(Helper::toString(queueNumber));
        skillButton->setProperty("StateImage", pendingIcon);
        skillButton->setProperty("StateImageColour", "FFFFFFFF");
        skillButton->setEnabled(true);
        skillProgressBar->hide();
    }
    else
    {
        // The skill is not available and skill is not pending
        if(!castButtonName.empty())
            guiSheet->getChild(castButtonName)->hide();
        skillButton->setText("");
        skillButton->setProperty("StateImage", "");
        skillButton->setEnabled(true);
        skillProgressBar->hide();
    }
    // In a campaign level an entry the level allows but the keeper has not researched yet carries the padlock over its
    // darkened icon and can still be queued; a forbidden one shows the question mark in place of its icon and no cross.
    // Elsewhere no mark is drawn
    const bool isCampaignForbidden = mIsCampaignLevelShown && !isAllowed;
    const bool isCampaignLocked = mIsCampaignLevelShown && isAllowed && (level == 0);
    if(isCampaignForbidden)
        skillButton->setProperty("StateImage", "");
    skillButton->setProperty(RESEARCH_LOCK_PROPERTY, isCampaignLocked ? RESEARCH_LOCK_IMAGE : "");
    // The real icon of the layout is kept so that it comes back in a later skirmish game that reuses the window
    if(!skillButton->isUserStringDefined(RESEARCH_REAL_IMAGE))
        skillButton->setUserString(RESEARCH_REAL_IMAGE, skillButton->getProperty("ButtonImage"));
    skillButton->setProperty("ButtonImage", isCampaignForbidden ? CEGUI::String(NAVIGATION_PLACEHOLDER_IMAGE) :
        skillButton->getUserString(RESEARCH_REAL_IMAGE));
    const bool isLockedByLibrary = SkillManager::isLockedByLostLibrary(resType, localPlayerSeat);
    // A keeper skill has no cast button (its name is empty)
    if(!castButtonName.empty())
    {
        CEGUI::Window* castButton = guiSheet->getChild(castButtonName);
        const bool isTrapEntry = castButtonName.compare(0, NAVIGATION_PATH_TRAPS.size(), NAVIGATION_PATH_TRAPS) == 0;
        bool isVisible = level > 0;
        // The real icon of the layout is kept so that it comes back once the entry is researched, also when a later
        // skirmish game reuses the window
        if(!castButton->isUserStringDefined(NAVIGATION_REAL_IMAGE))
            castButton->setUserString(NAVIGATION_REAL_IMAGE, castButton->getProperty("NormalImage"));
        if(mIsCampaignLevelShown)
        {
            // Rooms, spells, traps and doors show only what the keeper has researched; the padlock and the question
            // mark belong to the research window alone. Traps and doors only with a built Workshop
            isVisible = isAllowed && (level > 0) && !(isTrapEntry && !mHasWorkshopShown);
        }
        // The navigation never carries a mark: every shown entry has its real icon and builds
        castButton->setProperty("NormalImage", castButton->getUserString(NAVIGATION_REAL_IMAGE));
        castButton->setProperty(NAVIGATION_MARK_PROPERTY, "");
        castButton->setProperty(NAVIGATION_ICON_COLOUR_PROPERTY, "FFFFFFFF");
        castButton->setUserString(NAVIGATION_LOCKED, "false");
        // The build button of a skill whose content package is missing stays hidden in every mode
        castButton->setVisible(isVisible && isContentAvailable);
        castButton->setEnabled(!isLockedByLibrary);
    }
    skillButton->setText("");
    skillButton->setProperty("ButtonImageColour", !isAllowed ? (isCampaignForbidden ? "FFFFFFFF" : "FF808080") :
        (level == 0 ? MARK_LOCKED_ICON_COLOUR : "FFFFFFFF"));
    skillButton->setProperty("ResearchLevelColour", getResearchFrameColour(level));
    CEGUI::Window* levelBadge;
    if(skillButton->isChild("ResearchLevel"))
        levelBadge = skillButton->getChild("ResearchLevel");
    else
    {
        levelBadge = CEGUI::WindowManager::getSingleton().createWindow("OD/StaticText", "ResearchLevel");
        levelBadge->setFont("MedievalSharp-10");
        levelBadge->setProperty("HorzFormatting", "CentreAligned");
        levelBadge->setProperty("VertFormatting", "CentreAligned");
        levelBadge->setProperty("FrameEnabled", "False");
        levelBadge->setProperty("BackgroundEnabled", "True");
        levelBadge->setProperty("BackgroundColours", "FF1B140F");
        levelBadge->setProperty("TextColours", "FFF0E2C0");
        levelBadge->setMousePassThroughEnabled(true);
        levelBadge->setClippedByParent(false);
        skillButton->addChild(levelBadge);
    }
    levelBadge->setText(Helper::toString(level) + "/3");
    std::map<std::string, std::string> researchValues;
    researchValues["name"] = Skills::skillTypeToPlayerVisibleString(resType);
    researchValues["level"] = Helper::toString(level);
    std::string description = Translation::tr("mode.game.research.title", researchValues);
    if(level > 0)
        description += "\n" + Translation::tr("mode.game.research.learned", researchValues);
    if(!isAllowed)
        description += "\n" + Translation::tr("mode.game.research.not_allowed");
    else if(isLockedByLibrary)
        description += "\n" + Translation::tr("mode.game.research.library_lost");
    else if(level >= localPlayerSeat->getResearchLevelMax())
    {
        researchValues["description"] = SkillManager::getResearchDescription(resType, level);
        description += "\n" + Translation::tr("mode.game.research.maximum", researchValues);
    }
    else
    {
        researchValues["nextlevel"] = Helper::toString(level + 1);
        researchValues["cost"] = Helper::toString(localPlayerSeat->getSkillCost(resType, level + 1));
        researchValues["description"] = SkillManager::getResearchDescription(resType, level + 1);
        description += "\n" + Translation::tr("mode.game.research.next", researchValues);
        if(queueNumber > 0)
        {
            researchValues["position"] = Helper::toString(queueNumber);
            description += "\n" + Translation::tr("mode.game.research.queue", researchValues);
        }
        if(resType == curResType)
        {
            researchValues["percent"] = Helper::toString(static_cast<int>(curSkillProgress * 100));
            description += " " + Translation::tr("mode.game.research.progress", researchValues);
        }
    }
    const std::vector<const Skill*>& dependencies = SkillManager::getSkill(resType)->getDependencies();
    bool prerequisitesReady = true;
    if(!dependencies.empty())
    {
        description += "\n" + Translation::tr("mode.game.research.requires");
        for(size_t i = 0; i < dependencies.size(); ++i)
        {
            // A parent the level does not allow counts as fulfilled
            const bool ready = localPlayerSeat->getSkillLevel(dependencies[i]->getType()) > 0 ||
                localPlayerSeat->isSkillNotAllowed(dependencies[i]->getType());
            prerequisitesReady = prerequisitesReady && ready;
            const SkillTab parentTab = SkillManager::getSkillTab(dependencies[i]->getType());
            if(parentTab != SkillManager::getSkillTab(resType))
            {
                // A parent in another tab has no path in this tab: it is named with its tab
                std::map<std::string, std::string> needValues;
                needValues["name"] = Skills::skillTypeToPlayerVisibleString(dependencies[i]->getType());
                needValues["tab"] = SkillManager::getTabTitle(parentTab);
                description += "\n" + Translation::tr(ready ? "mode.game.research.needs" : "mode.game.research.needs_missing", needValues);
            }
            else
            {
                std::map<std::string, std::string> parentValues;
                parentValues["name"] = Skills::skillTypeToPlayerVisibleString(dependencies[i]->getType());
                description += "\n" + Translation::tr(ready ? "mode.game.research.ready" : "mode.game.research.missing", parentValues);
            }
        }
    }
    else
        description += "\n" + Translation::tr("mode.game.research.none");
    // Levels 2 and 3 of an entry wait until enough entries of its tab have level 1
    const std::vector<std::pair<SkillType, int> > nothingQueued;
    const bool isTabLocked = (level >= 1) && (level < localPlayerSeat->getResearchLevelMax()) && isAllowed &&
        !localPlayerSeat->canResearchLevel(resType, static_cast<int>(level) + 1, nothingQueued);
    if(isTabLocked)
    {
        std::map<std::string, std::string> lockedValues;
        lockedValues["tab"] = SkillManager::getTabTitle(SkillManager::getSkillTab(resType));
        description += "\n" + Translation::tr("mode.game.research.locked", lockedValues);
    }
    std::string state = "Available";
    if(!isAllowed)
        state = "Unavailable";
    else if(isDone)
        state = "Complete";
    else if(resType == curResType)
        state = "Researching";
    else if(queueNumber > 0)
        state = "Queued";
    else if(!prerequisitesReady || isTabLocked)
        state = "Locked";
    std::map<std::string, std::string> statusValues;
    statusValues["status"] = Translation::tr(isAllowed ? "mode.game.research.state." + state : "mode.game.research.status_not_allowed");
    description = Translation::tr(mIsSkillWindowOpen && queueNumber > 0 && resType != curResType ?
        "mode.game.research.status_apply" : "mode.game.research.status", statusValues) + "\n" + description;
    skillButton->setUserString("ResearchDetails", Gui::toCeguiText(description));
    skillButton->setUserString("ResearchState", state);
    // Keep explanations optional; the main tree communicates through its nodes and paths.
    skillButton->setTooltipText(Gui::toCeguiText(description));
    skillButton->setUserString("ContextHelp", Gui::toCeguiText(Skills::skillTypeToPlayerVisibleString(resType)));
    skillButton->setProperty("ResearchTileImage", getResearchTileImage(state, level));
    skillProgressBar->setArea(CEGUI::UVector2(CEGUI::UDim(.12f, 0), CEGUI::UDim(.82f, 0)),
        CEGUI::USize(CEGUI::UDim(.76f, 0), CEGUI::UDim(.09f, 0)));
    skillProgressBar->setProperty("VerticalProgress", "False");
    skillProgressBar->setProperty("ReversedProgress", "False");
    skillProgressBar->setAlpha(1.0f);
    skillProgressBar->setProgress(state == "Researching" ? curSkillProgress : 0.0f);
    skillProgressBar->setVisible(state == "Researching");
}

//! \brief Refreshes the research tree and the action buttons when the research, the library, the campaign level rules
//! or the Workshop of the local keeper changed.
void GameMode::refreshGuiSkill(bool forceRefresh)
{
    Seat* localPlayerSeat = mGameMap->getLocalPlayer()->getSeat();

    // If the percentage or the pending skill changed, we force refresh
    float curSkillProgress;
    SkillType curResType;
    if(localPlayerSeat->getCurrentSkillProgress(curResType, curSkillProgress) &&
       ((mCurrentSkillType != curResType) ||
        (mCurrentSkillProgress != curSkillProgress)))
    {
        // The progress is shown only inside the skill tree. While the tree is closed, the refresh waits until it
        // opens: the cast buttons and the action bar do not depend on the progress.
        if(mIsSkillWindowOpen)
            forceRefresh = true;
        else
            mIsSkillTreeOutdated = true;
    }
    if(mIsSkillWindowOpen && mIsSkillTreeOutdated)
        forceRefresh = true;

    // Losing or regaining the library locks or unlocks the spells
    if(mIsLibraryLostShown != localPlayerSeat->isLibraryLost())
    {
        mIsLibraryLostShown = localPlayerSeat->isLibraryLost();
        forceRefresh = true;
    }

    // A campaign level shows the build navigation by research state, and its traps and doors only with a built
    // Workshop: starting such a level or building or losing the Workshop refreshes the buttons
    const bool isCampaignLevel = Campaign::getSingleton().isActive() && !ODClient::getSingleton().isMultiplayerSession();
    const bool hasWorkshop = localPlayerSeat->getNbRooms(RoomType::workshop) > 0;
    if((mIsCampaignLevelShown != isCampaignLevel) || (mHasWorkshopShown != hasWorkshop))
    {
        mIsCampaignLevelShown = isCampaignLevel;
        mHasWorkshopShown = hasWorkshop;
        forceRefresh = true;
    }

    if(!forceRefresh && !localPlayerSeat->getGuiSkillNeedsRefresh())
        return;

    // Every refresh below brings the whole tree up to date, the progress included
    mIsSkillTreeOutdated = false;

    if(mIsSkillWindowOpen && localPlayerSeat->getGuiSkillNeedsRefresh())
    {
        // We check if the temporary current pending list changed.
        for(std::vector<SkillType>::iterator it = mSkillPending.begin(); it != mSkillPending.end();)
        {
            SkillType resType = *it;
            if(localPlayerSeat->getSkillLevel(resType) == mSkillEditLevels[resType])
            {
                ++it;
                continue;
            }

            it = mSkillPending.erase(it);
        }
        for(std::pair<const SkillType, uint32_t>& entry : mSkillEditLevels)
            entry.second = localPlayerSeat->getSkillLevel(entry.first);
    }

    localPlayerSeat->guiSkillRefreshed();

    // We show/hide each icon depending on available skills
    SkillManager::listAllSkills([this](const std::string& skillButtonName, const std::string& castButtonName,
        const std::string& skillProgressBarName, SkillType resType)
    {
        refreshSkillButtonState(skillButtonName, castButtonName, skillProgressBarName, resType);
    });
    refreshSkillConnections();
    getModeManager().getGui().arrangeActionButtonPanels(mRootWindow);
}

//! \brief Places the research nodes of every tab and draws the paths between them.
//! The size of the nodes and the row spacing are computed from the size of the tab page so that all rows with
//! their level counters fit on the page. A path that spans more than one tier runs through the gaps between the
//! nodes of the rows it passes, never through a node.
void GameMode::refreshSkillConnections()
{
    std::map<SkillType, CEGUI::Window*> buttons;
    CEGUI::Window* skills = mRootWindow->getChild("SkillTreeWindow/Skills");
    // The reward skills have no entry in any tab, so they have no node in the tree
    Seat* seat = mGameMap->getLocalPlayer()->getSeat();
    // Each tab is a page with one row per tier (tier I at the top). The entries of a row stand from left to
    // right in tree order and share the width of the page equally.
    for(uint32_t tabIndex = 0; tabIndex < static_cast<uint32_t>(SkillTab::nb); ++tabIndex)
    {
        std::vector<SkillType> tabSkills;
        SkillManager::listTabSkills(static_cast<SkillTab>(tabIndex), tabSkills);
        if(tabSkills.empty())
            continue;

        std::map<uint32_t, uint32_t> rowSizes;
        uint32_t widestRow = 0;
        uint32_t deepestRow = 0;
        for(SkillType type : tabSkills)
        {
            const uint32_t row = SkillManager::getSkillTier(type) - 1;
            uint32_t& rowSize = rowSizes[row];
            ++rowSize;
            widestRow = std::max(widestRow, rowSize);
            deepestRow = std::max(deepestRow, row);
        }

        // The size of a node is not fixed: it is the largest square that fits the width of the widest row
        // (with a free gap for a path between two neighbours) and the height of the page (all rows, the
        // level counter under every node and a free channel for the paths between two rows).
        const CEGUI::Sizef pageSize = skills->getChild(SkillManager::getTreeButtonPath(tabSkills.front()))->getParent()->getPixelSize();
        const float pageWidth = pageSize.d_width;
        const float pageHeight = pageSize.d_height;
        if(pageWidth <= 0 || pageHeight <= 0)
            continue;
        const float barPixels = RESEARCH_LINK_BAR_WIDTH * pageWidth;
        const float freeSpace = barPixels + 2.0f * RESEARCH_LINK_CLEARANCE;
        const uint32_t rowCount = std::max(deepestRow + 1, RESEARCH_TREE_MIN_ROWS);
        const float available = pageHeight * (1.0f - RESEARCH_TREE_TOP - RESEARCH_TREE_BOTTOM);
        const float widthLimit = std::min(RESEARCH_NODE_MAX_WIDTH * pageWidth, pageWidth / static_cast<float>(widestRow) - freeSpace);
        CEGUI::Font* badgeFont = &CEGUI::FontManager::getSingleton().get(SKILL_BADGE_FONT_NORMAL);
        float badgeHeight = badgeFont->getLineSpacing() + 2.0f;
        float nodePixels = std::min(widthLimit,
            (available - static_cast<float>(rowCount - 1) * freeSpace) / static_cast<float>(rowCount) - badgeHeight);
        // The nodes of a wide row are close together: use the smaller font when the
        // counter would otherwise touch the counter of the neighbouring node.
        if(badgeFont->getTextExtent("3/3") + SKILL_BADGE_NODE_GAP > nodePixels)
        {
            badgeFont = &CEGUI::FontManager::getSingleton().get(SKILL_BADGE_FONT_SMALL);
            badgeHeight = badgeFont->getLineSpacing() + 2.0f;
            nodePixels = std::min(widthLimit,
                (available - static_cast<float>(rowCount - 1) * freeSpace) / static_cast<float>(rowCount) - badgeHeight);
        }
        nodePixels = std::max(nodePixels, 1.0f);
        const float width = nodePixels / pageWidth;
        const float height = nodePixels / pageHeight;
        const float rowStep = (available - nodePixels - badgeHeight) / static_cast<float>(rowCount - 1) / pageHeight;

        std::map<uint32_t, uint32_t> rowPlaced;
        for(SkillType type : tabSkills)
        {
            CEGUI::Window* button = skills->getChild(SkillManager::getTreeButtonPath(type));
            buttons[type] = button;
            const uint32_t row = SkillManager::getSkillTier(type) - 1;
            // The x-centre of entry i of n entries of a row is (i + 0.5) / n of the page width
            const float centre = (static_cast<float>(rowPlaced[row]) + .5f) / static_cast<float>(rowSizes[row]);
            ++rowPlaced[row];
            button->setUserString("ResearchCentre", Helper::toString(centre));
            button->setArea(CEGUI::UVector2(CEGUI::UDim(centre - width * .5f, 0),
                CEGUI::UDim(RESEARCH_TREE_TOP + row * rowStep, 0)),
                CEGUI::USize(CEGUI::UDim(width, 0), CEGUI::UDim(height, 0)));
            if(button->isChild("ResearchLevel"))
            {
                // The badge is sized for the widest text it can show and sits below the node
                CEGUI::Window* badge = button->getChild("ResearchLevel");
                badge->setFont(badgeFont);
                // The digits differ in width, so the widest of the counters 0/3 to 3/3 decides
                float badgeWidth = 0;
                for(uint32_t shown = 0; shown <= RESEARCH_LEVEL_GOLD; ++shown)
                    badgeWidth = std::max(badgeWidth, badge->getFont()->getTextExtent(Helper::toString(shown) + "/3"));
                badgeWidth += SKILL_BADGE_WIDTH_PADDING;
                badge->setArea(CEGUI::UVector2(CEGUI::UDim(.5f, -badgeWidth * .5f), CEGUI::UDim(1, 0)),
                    CEGUI::USize(CEGUI::UDim(0, badgeWidth), CEGUI::UDim(0, badgeHeight)));
            }
        }
    }

    // Where the nodes and counters of every row of every tab stand, to find the channels between the rows and
    // the gaps between the nodes of a row. The key is the tab and the row (tier - 1).
    struct RowGeometry
    {
        float mTop;
        float mContentBottom;
        std::vector<std::pair<float, float> > mNodes;
    };
    std::map<std::pair<uint32_t, uint32_t>, RowGeometry> rowGeometry;
    for(const std::pair<const SkillType, CEGUI::Window*>& entry : buttons)
    {
        const CEGUI::Rectf rect = entry.second->getUnclippedOuterRect().get();
        float contentBottom = rect.bottom();
        if(entry.second->isChild("ResearchLevel"))
            contentBottom = std::max(contentBottom, entry.second->getChild("ResearchLevel")->getUnclippedOuterRect().get().bottom());
        std::pair<uint32_t, uint32_t> key(static_cast<uint32_t>(SkillManager::getSkillTab(entry.first)),
            SkillManager::getSkillTier(entry.first) - 1);
        std::map<std::pair<uint32_t, uint32_t>, RowGeometry>::iterator found = rowGeometry.find(key);
        if(found == rowGeometry.end())
        {
            RowGeometry created;
            created.mTop = rect.top();
            created.mContentBottom = contentBottom;
            found = rowGeometry.insert(std::make_pair(key, created)).first;
        }
        found->second.mContentBottom = std::max(found->second.mContentBottom, contentBottom);
        found->second.mNodes.push_back(std::make_pair(rect.left(), rect.right()));
    }
    for(std::map<std::pair<uint32_t, uint32_t>, RowGeometry>::iterator it = rowGeometry.begin(); it != rowGeometry.end(); ++it)
        std::sort(it->second.mNodes.begin(), it->second.mNodes.end());

    // A path is drawn from a parent to a child only when both stand in the same tab. A parent in another
    // tab is listed in the tooltip of the child instead.
    for(const std::pair<const SkillType, CEGUI::Window*>& entry : buttons)
    {
        CEGUI::Window* target = entry.second;
        CEGUI::Window* parent = target->getParent();
        const CEGUI::Rectf parentRect = parent->getUnclippedOuterRect().get();
        const CEGUI::Rectf end = target->getUnclippedOuterRect().get();
        if(parentRect.getWidth() <= 0 || parentRect.getHeight() <= 0)
            continue;
        const std::vector<const Skill*>& required = SkillManager::getSkill(entry.first)->getDependencies();
        for(const Skill* dependency : required)
        {
            if(SkillManager::getSkillTab(dependency->getType()) != SkillManager::getSkillTab(entry.first))
                continue;

            const CEGUI::Rectf start = buttons.at(dependency->getType())->getUnclippedOuterRect().get();
            // The bar thickness is a fraction of the graph width.
            const float barPixels = RESEARCH_LINK_BAR_WIDTH * parentRect.getWidth();
            const float x1 = start.left() + start.getWidth() * .5f;
            const float x2 = end.left() + end.getWidth() * .5f;
            const uint32_t tab = static_cast<uint32_t>(SkillManager::getSkillTab(entry.first));
            const uint32_t startRow = SkillManager::getSkillTier(dependency->getType()) - 1;
            const uint32_t endRow = SkillManager::getSkillTier(entry.first) - 1;
            // A parent in the same row (Heart Fortitude and Heart Mending) is joined by one horizontal bar
            // from the right edge of the left node to the left edge of the right node
            const bool sameRow = startRow == endRow;
            // Every bar as (left, top, width, height) in pixels of the window
            std::vector<std::vector<float> > bars;
            if(sameRow)
            {
                const bool parentIsLeft = start.left() < end.left();
                const float xStart = parentIsLeft ? start.right() : end.right();
                const float xEnd = parentIsLeft ? end.left() : start.left();
                const float yRow = (start.top() + start.bottom()) * .5f;
                const float row[4] = {xStart, yRow - barPixels * .5f, xEnd - xStart, barPixels};
                bars.push_back(std::vector<float>(row, row + 4));
            }
            else
            {
                // The path is a chain of points: down from the parent into the channel below its row, then for
                // every row it passes across to a gap between two nodes of that row, down through the gap and
                // into the next channel, and finally across and down into the skill.
                const uint32_t span = endRow > startRow ? endRow - startRow : 1;
                std::vector<float> channelY;
                std::vector<float> gapX;
                for(uint32_t step = 0; step < span; ++step)
                {
                    const uint32_t upper = startRow + step;
                    std::map<std::pair<uint32_t, uint32_t>, RowGeometry>::const_iterator upperRow = rowGeometry.find(std::make_pair(tab, upper));
                    std::map<std::pair<uint32_t, uint32_t>, RowGeometry>::const_iterator lowerRow = rowGeometry.find(std::make_pair(tab, upper + 1));
                    const float upperBottom = upperRow != rowGeometry.end() ? upperRow->second.mContentBottom : start.bottom();
                    const float lowerTop = lowerRow != rowGeometry.end() ? lowerRow->second.mTop : end.top();
                    channelY.push_back((upperBottom + lowerTop) * .5f);
                    if(step + 1 >= span)
                        continue;

                    // The row the path passes: the free interval between two nodes (or beside the outer
                    // nodes) that is closest to the straight line and wide enough for the bar
                    const float wanted = x1 + (x2 - x1) * static_cast<float>(step + 1) / static_cast<float>(span);
                    std::vector<std::pair<float, float> > nodes;
                    if(lowerRow != rowGeometry.end())
                        nodes = lowerRow->second.mNodes;
                    float freeLeft = parentRect.left();
                    float bestX = wanted;
                    float bestDistance = -1.0f;
                    for(size_t i = 0; i <= nodes.size(); ++i)
                    {
                        const float freeRight = i < nodes.size() ? nodes[i].first : parentRect.right();
                        if(freeRight - freeLeft >= barPixels + 2.0f)
                        {
                            const float candidate = (freeLeft + freeRight) * .5f;
                            if(bestDistance < 0 || std::abs(candidate - wanted) < bestDistance)
                            {
                                bestDistance = std::abs(candidate - wanted);
                                bestX = candidate;
                            }
                        }
                        if(i < nodes.size())
                            freeLeft = nodes[i].second;
                    }
                    gapX.push_back(bestX);
                }

                std::vector<std::pair<float, float> > points;
                points.push_back(std::make_pair(x1, start.bottom()));
                points.push_back(std::make_pair(x1, channelY[0]));
                for(size_t i = 0; i < gapX.size(); ++i)
                {
                    points.push_back(std::make_pair(gapX[i], channelY[i]));
                    points.push_back(std::make_pair(gapX[i], channelY[i + 1]));
                }
                points.push_back(std::make_pair(x2, channelY.back()));
                points.push_back(std::make_pair(x2, end.top()));
                for(size_t i = 0; i + 1 < points.size(); ++i)
                {
                    const std::pair<float, float>& from = points[i];
                    const std::pair<float, float>& to = points[i + 1];
                    float bar[4];
                    if(from.first == to.first)
                    {
                        // A vertical bar reaches half a bar thickness into the horizontal bars it joins
                        const float top = from.second - (i == 0 ? 0.0f : barPixels * .5f);
                        const float bottom = to.second + (i + 2 == points.size() ? 0.0f : barPixels * .5f);
                        bar[0] = from.first - barPixels * .5f;
                        bar[1] = top;
                        bar[2] = barPixels;
                        bar[3] = bottom - top;
                    }
                    else
                    {
                        bar[0] = std::min(from.first, to.first) - barPixels * .5f;
                        bar[1] = from.second - barPixels * .5f;
                        bar[2] = std::abs(to.first - from.first) + barPixels;
                        bar[3] = barPixels;
                    }
                    bars.push_back(std::vector<float>(bar, bar + 4));
                }
            }

            // The windows of the bars a path does not need are hidden
            for(unsigned part = 0; part < RESEARCH_LINK_MAX_BARS; ++part)
            {
                const std::string name = "ResearchLink_" + Helper::toString(static_cast<uint32_t>(dependency->getType())) +
                    "_" + Helper::toString(static_cast<uint32_t>(entry.first)) + "_" + Helper::toString(part);
                CEGUI::Window* line;
                if(parent->isChild(name))
                    line = parent->getChild(name);
                else
                {
                    if(part >= bars.size())
                        continue;
                    line = CEGUI::WindowManager::getSingleton().createWindow("OD/StaticImage", name);
                    line->setProperty("FrameEnabled", "False");
                    line->setProperty("BackgroundEnabled", "False");
                    line->setProperty("Image", "OpenDungeonsSkin/LineFill");
                    line->setMousePassThroughEnabled(true);
                    line->setRiseOnClickEnabled(false);
                    parent->addChild(line);
                    line->moveToBack();
                }
                line->setVisible(part < bars.size());
                if(part >= bars.size())
                    continue;
                const std::vector<float>& bar = bars[part];
                line->setArea(CEGUI::UVector2(CEGUI::UDim((bar[0] - parentRect.left()) / parentRect.getWidth(), 0),
                    CEGUI::UDim((bar[1] - parentRect.top()) / parentRect.getHeight(), 0)),
                    CEGUI::USize(CEGUI::UDim(bar[2] / parentRect.getWidth(), 0), CEGUI::UDim(bar[3] / parentRect.getHeight(), 0)));
                const bool linkReady = seat->getSkillLevel(dependency->getType()) > 0;
                line->setProperty("ImageColours",
                    linkReady ? RESEARCH_LINK_COLOUR_READY : RESEARCH_LINK_COLOUR_WAITING);
            }
        }
    }
}

void GameMode::refreshSpellButtonCoolDowns()
{
    Player* player = mGameMap->getLocalPlayer();
    if (player == nullptr)
    {
        OD_LOG_ERR("No local player");
        return;
    }

    // We show/hide each icon depending on available skills
    SkillManager::listAllSpellsProgressBars([this, player](SpellType spellType, const std::string& castProgressBarName)
    {
        CEGUI::ProgressBar* progressBar = static_cast<CEGUI::ProgressBar*>(mRootWindow->getChild(castProgressBarName));
        float progress = player->getSpellCooldownSmooth(spellType);
        if (progress > 0.0)
        {
            progressBar->show();
            progressBar->setProgress(progress);
        }
        else
        {
            progressBar->hide();
        }
    });
}

float GameMode::getHandFeedbackScale() const
{
    return mRootWindow->getChild("HandActionIcon")->getPixelSize().d_width / HAND_ACTION_ICON_DESIGN_SIZE;
}

//! \brief Projects a world position through the camera onto the screen in pixels.
//! \param camera Camera of the game view.
//! \param position World position.
//! \param screenWidth Width of the screen in pixels.
//! \param screenHeight Height of the screen in pixels.
//! \param x Receives the horizontal screen position.
//! \param y Receives the vertical screen position.
//! \return False when the position is behind the camera.
static bool projectToScreen(const Ogre::Camera* camera, const Ogre::Vector3& position, float screenWidth,
    float screenHeight, float& x, float& y)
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

//! \brief Hides the prohibition picture and the number of the hand cooldown.
void GameMode::hideHandCooldownIcon()
{
    TextRenderer::getSingleton().setText(ODApplication::HAND_COOLDOWN_STRING, "");
    if(mHandCooldownIcon != nullptr)
        mHandCooldownIcon->setVisible(false);
}

//! \brief Shows the crossed-out hand with the whole seconds left of the hand cooldown (HL2, K5) over the creature
//! under the pointer that the keeper could otherwise pick up, scaled with the hand feedback and kept inside the
//! screen. Nothing is shown while no cooldown runs or the pointer is not over such a creature, and no text is shown
//! at the pointer.
//! \param scale Scale of the hand feedback (getHandFeedbackScale).
void GameMode::refreshHandCooldownIcon(float scale)
{
    const Player* player = mGameMap->getLocalPlayer();
    Creature* creature = ((player == nullptr) || mDefeatSequence.isStarted() || mHandCooldownCreatureName.empty()) ?
        nullptr : mGameMap->getCreature(mHandCooldownCreatureName);
    const double cooldownLeft = (player == nullptr) ? 0.0 : player->getHandCooldownSeconds();
    const uint32_t seconds = HandLimitRules::cooldownIconSeconds(creature != nullptr, cooldownLeft);
    Ogre::Viewport* viewport = RenderManager::getSingleton().getViewport();
    const CEGUI::Sizef screen = CEGUI::System::getSingleton().getDefaultGUIContext().getSurfaceSize();
    float centreX = 0.0f;
    float centreY = 0.0f;
    if((seconds == 0) || (viewport == nullptr) ||
       !projectToScreen(viewport->getCamera(), creature->getPosition() +
            Ogre::Vector3(0.0f, 0.0f, HAND_COOLDOWN_CREATURE_HEIGHT), screen.d_width, screen.d_height, centreX, centreY))
    {
        hideHandCooldownIcon();
        return;
    }

    if(mHandCooldownIcon == nullptr)
    {
        mHandCooldownIcon = CEGUI::WindowManager::getSingleton().createWindow("OD/StaticImage", "HandCooldownIcon");
        mHandCooldownIcon->setAlwaysOnTop(true);
        mHandCooldownIcon->setMousePassThroughEnabled(true);
        mHandCooldownIcon->setProperty("ClippedByParent", "False");
        mHandCooldownIcon->setProperty("FrameEnabled", "False");
        mHandCooldownIcon->setProperty("BackgroundEnabled", "False");
        mHandCooldownIcon->setProperty("Image", HAND_COOLDOWN_ICON_IMAGE);
        mRootWindow->addChild(mHandCooldownIcon);
    }

    const std::string number = HandLimitRules::cooldownText(cooldownLeft);
    const float iconSize = HAND_COOLDOWN_ICON_SIZE * scale;
    const float numberHeight = HAND_COOLDOWN_NUMBER_HEIGHT * scale;
    const float numberWidth = static_cast<float>(number.size()) * numberHeight * HAND_COOLDOWN_CHAR_WIDTH_SHARE;
    float iconLeft = 0.0f;
    float iconTop = 0.0f;
    float numberLeft = 0.0f;
    float numberTop = 0.0f;
    HandLimitRules::cooldownIconPlace(centreX, centreY, iconSize, numberWidth, numberHeight, screen.d_width,
        screen.d_height, iconLeft, iconTop, numberLeft, numberTop);
    mHandCooldownIcon->setSize(CEGUI::USize(CEGUI::UDim(0, iconSize), CEGUI::UDim(0, iconSize)));
    mHandCooldownIcon->setPosition(CEGUI::UVector2(CEGUI::UDim(0, iconLeft), CEGUI::UDim(0, iconTop)));
    mHandCooldownIcon->setVisible(true);
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    textRenderer.setText(ODApplication::HAND_COOLDOWN_STRING, number);
    textRenderer.setCharacterHeight(ODApplication::HAND_COOLDOWN_STRING, numberHeight);
    textRenderer.moveText(ODApplication::HAND_COOLDOWN_STRING, numberLeft, numberTop);
}

void GameMode::setHighlightedCreature(Creature* creature)
{
    InputManager& inputManager = mModeManager->getInputManager();
    if(inputManager.mHighlightedCreature == creature)
        return;

    if(inputManager.mHighlightedCreature != nullptr)
        inputManager.mHighlightedCreature->normalizeAmbient();
    inputManager.mHighlightedCreature = creature;
    if(creature != nullptr)
        creature->maxAmbient();
}

//! \brief Refreshes action feedback and the eligible pointer target without executing an action; while possessing it
//! keeps the possession view instead.
void GameMode::refreshActionFeedback(float elapsed)
{
    // While possessing there is no keeper hand, pointer or action feedback: the possession view is kept instead
    if(mPossessionViewActive)
    {
        refreshPossessionView();
        return;
    }

    if(mIsSkillWindowOpen)
    {
        CEGUI::Window* tree = mRootWindow->getChild("SkillTreeWindow");
        const CEGUI::String size = CEGUI::PropertyHelper<CEGUI::Sizef>::toString(tree->getPixelSize());
        if(!tree->isUserStringDefined("ResearchSize") || tree->getUserString("ResearchSize") != size)
        {
            tree->setUserString("ResearchSize", size);
            refreshSkillConnections();
        }
    }
    InputManager& inputManager = mModeManager->getInputManager();
    // Set again by handlePlayerActionNone while the pointer stays over a fighter that cannot be picked up yet
    mHandCooldownCreatureName.clear();
    if(isMouseDownOnCEGUIWindow())
    {
        unselectAllTiles();
        mActionTargetText.clear();
        mModeManager->getGui().hideItemTooltipAtCursor();
        CEGUI::Window* hover = CEGUI::System::getSingleton().getDefaultGUIContext().getWindowContainingMouse();
        if(hover != nullptr)
        {
            SkillManager::updateCostTooltip(mGameMap, mRootWindow, hover);
            mActionTargetText = hover->isUserStringDefined(Gui::USER_STRING_CONTEXT_HELP) ?
                hover->getUserString(Gui::USER_STRING_CONTEXT_HELP).c_str() : "";
            std::replace(mActionTargetText.begin(), mActionTargetText.end(), '\n', ' ');
        }
        if(inputManager.mHighlightedCreature != nullptr)
        {
            inputManager.mHighlightedCreature->normalizeAmbient();
            inputManager.mHighlightedCreature = nullptr;
        }
        TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
    }
    else
    {
        // Recompute the tile when the camera moves under a stationary pointer, too.
        const CEGUI::Sizef size = CEGUI::System::getSingleton().getDefaultGUIContext().getSurfaceSize();
        OIS::MouseState mouseState;
        mouseState.width = static_cast<int>(size.d_width);
        mouseState.height = static_cast<int>(size.d_height);
        const OIS::MouseEvent mouseEvent(nullptr, mouseState);
        if(findActionTilePositionFromMouse(mouseEvent, inputManager.mKeeperHandPos, inputManager.mLMouseDown))
        {
            inputManager.mXPos = Helper::round(inputManager.mKeeperHandPos.x);
            inputManager.mYPos = Helper::round(inputManager.mKeeperHandPos.y);
        }
        else
        {
            inputManager.mXPos = -1;
            inputManager.mYPos = -1;
            // Beyond the map edge, the digging marks still reach (see mouseMoved)
            int placeX;
            int placeY;
            if(findDigEdgePlaceFromMouse(mouseEvent, placeX, placeY, inputManager.mKeeperHandPos))
            {
                inputManager.mXPos = placeX;
                inputManager.mYPos = placeY;
            }
        }
        if(!inputManager.mLMouseDown)
        {
            inputManager.mLStartDragX = inputManager.mXPos;
            inputManager.mLStartDragY = inputManager.mYPos;
        }
        // Empty-hand hover uses the pickup target selected by handlePlayerActionNone.
        // Other states must also follow camera movement beneath a stationary pointer.
        if(mPlayerSelection.getCurrentAction() != SelectedAction::none ||
           mGameMap->getLocalPlayer()->numObjectsInHand() > 0 || mGameMap->getGamePaused())
        {
            Tile* hoveredTile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
            Creature* creature = hoveredTile != nullptr ?
                hoveredTile->getClosestCreature(inputManager.mCreatureTypeForOutliner) : nullptr;
            setHighlightedCreature(creature);
        }
        // A release leaves validated in the input manager: a frame must never repeat it.
        const InputCommandState previousState = inputManager.mCommandState;
        inputManager.mCommandState = inputManager.mLMouseDown ? InputCommandState::building : InputCommandState::infoOnly;
        if(mGameMap->getGamePaused())
        {
            unselectAllTiles();
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.paused"));
        }
        else
            checkInputCommand();
        inputManager.mCommandState = previousState;
    }

    mRootWindow->getChild("ContextInfo")->setText(Gui::toCeguiText(mActionTargetText));
    CEGUI::Window* icon = mRootWindow->getChild("HandActionIcon");
    const bool overGui = isMouseDownOnCEGUIWindow();
    Player* player = mGameMap->getLocalPlayer();
    const bool active = mPlayerSelection.getCurrentAction() != SelectedAction::none;
    const bool holding = player->numObjectsInHand() > 0;
    const std::string button = SkillManager::getSelectedButton(mPlayerSelection);
    SkillManager::listAllRooms([&](RoomType, const std::string& path)
    {
        CEGUI::Window* roomButton = mRootWindow->getChild(path);
        const CEGUI::String colour = mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom &&
            path == button ? "C0FFD060" : "00FFFFFF";
        if(roomButton->getProperty("SelectionColour") != colour)
            roomButton->setProperty("SelectionColour", colour);
    });
    const bool prohibited = !mActionTargetValid && (active || holding);
    icon->setVisible(!overGui && (prohibited || !button.empty()));
    const CEGUI::Vector2f pointer = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    if(icon->isVisible())
    {
        icon->setProperty("Image", prohibited ? "OpenDungeonsIcons/Prohibition" :
            mRootWindow->getChild(button)->getProperty("NormalImage"));
        const float scale = getHandFeedbackScale();
        icon->setPosition(CEGUI::UVector2(CEGUI::UDim(0, pointer.d_x + ACTION_ICON_OFFSET_X * scale),
            CEGUI::UDim(0, pointer.d_y + ACTION_ICON_OFFSET_Y * scale)));
    }
    const float pointerScale = getHandFeedbackScale();
    TextRenderer::getSingleton().setCharacterHeight(ODApplication::POINTER_INFO_STRING,
        POINTER_TEXT_BASE_HEIGHT * pointerScale);
    TextRenderer::getSingleton().moveText(ODApplication::POINTER_INFO_STRING,
        pointer.d_x + POINTER_TEXT_OFFSET_X * pointerScale, pointer.d_y + POINTER_TEXT_OFFSET_Y * pointerScale);
    refreshHandCooldownIcon(pointerScale);
    Tile* tile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
    // A place beyond the map edge is dug at like an undiscovered tile: the hand shows the digging pose there too
    const bool edgeDigging = !overGui && !holding && !mGameMap->getGamePaused() && tile == nullptr &&
        isDigEdgePlace(inputManager.mXPos, inputManager.mYPos) &&
        (mPlayerSelection.getCurrentAction() == SelectedAction::selectTile ||
         (!active && !mPreviewEdgePlaces.empty()));
    const bool digging = edgeDigging || (!overGui && !holding && !mGameMap->getGamePaused() && tile != nullptr &&
        (mPlayerSelection.getCurrentAction() == SelectedAction::selectTile ||
         (!active && !mPreviewTiles.empty() && tile->isDiggable(player->getSeat()))));
    const bool building = !overGui && !holding && !mGameMap->getGamePaused() && tile != nullptr &&
        (mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom ||
         mPlayerSelection.getCurrentAction() == SelectedAction::buildTrap);
    // While a tablet or carry entry of the Workers window is dragged, the hand grabs instead of pointing
    RenderManager::getSingleton().rrSetHandGrabbing(mWorkersWindow != nullptr && mWorkersWindow->isDragging());
    RenderManager::getSingleton().rrSetHandPose(overGui || (!holding && (active || mActionTargetValid)), digging, building);
    // The hand is the mouse cursor: whatever hid it (key, window, pick-up), it comes back at once. Only the defeat
    // sequence and the possession view hide it on purpose, and they give the hand back themselves (this frame
    // update does not get here while the possession view is shown).
    if(!mDefeatSequence.isStarted() && !RenderManager::getSingleton().isKeeperHandVisible())
        RenderManager::getSingleton().rrToggleHandSelectorVisibility();
    CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(!mDefeatSequence.isStarted());
    updateIdleHand(elapsed, !holding &&
        !mGameMap->getGamePaused() && !cameraInputBlocked() &&
        !inputManager.mLMouseDown && !inputManager.mRMouseDown && !inputManager.mMMouseDown &&
        isConnected() && RenderManager::getSingleton().isKeeperHandVisible());
    refreshHeldCreatureIcons();
    refreshSelectionSizeLabel();
}

void GameMode::resetIdleHand()
{
    mIdleHandElapsed = 0.0f;
    RenderManager::getSingleton().rrCancelIdleHandAnimation();
}

//! \brief Closes the browser before game teardown and releases active input state; the footstep loops stop.
void GameMode::deactivate()
{
    CreatureSteps::clear();
    if(mLoadBrowser && mLoadBrowser->isOpenInGame())
        mLoadBrowser->closeBrowser();
    resetIdleHand();
    mIdleHandKeys.clear();
    GameEditorModeBase::deactivate();
}

void GameMode::updateIdleHand(float elapsed, bool eligible)
{
    for(std::set<OIS::KeyCode>::iterator key = mIdleHandKeys.begin(); key != mIdleHandKeys.end();)
    {
        if(!getKeyboard()->isKeyDown(*key))
            key = mIdleHandKeys.erase(key);
        else
            ++key;
    }
    if(!eligible || !mIdleHandKeys.empty())
    {
        resetIdleHand();
        return;
    }
    RenderManager& renderer = RenderManager::getSingleton();
    if(renderer.rrIsIdleHandAnimationPlaying())
        return;
    mIdleHandElapsed += elapsed;
    // Seconds without any input after which an idle hand effect may start.
    const float idleDelay = 30.0f;
    if(mIdleHandElapsed >= idleDelay && renderer.rrPlayIdleHandAnimation())
        mIdleHandElapsed = 0.0f;
}

void GameMode::refreshHeldCreatureIcons()
{
    size_t count = 0;
    for(GameEntity* entity : mGameMap->getLocalPlayer()->getObjectsInHand())
    {
        if(entity->getObjectType() != GameEntityType::creature)
            continue;
        if(count == mHeldCreatureIcons.size())
        {
            CEGUI::Window* icon = CEGUI::WindowManager::getSingleton().createWindow("OD/StaticImage",
                "HeldCreatureIcon" + std::to_string(count));
            icon->setArea(CEGUI::URect(CEGUI::UDim(0, 0), CEGUI::UDim(0, 0),
                CEGUI::UDim(0, HELD_CREATURE_ICON_SIZE), CEGUI::UDim(0, HELD_CREATURE_ICON_SIZE)));
            icon->setAlwaysOnTop(true);
            icon->setMousePassThroughEnabled(true);
            icon->setProperty("ClippedByParent", "False");
            icon->setProperty("FrameEnabled", "True");
            icon->setProperty("BackgroundEnabled", "True");
            mRootWindow->addChild(icon);
            mHeldCreatureIcons.push_back(icon);
        }
        Creature* creature = static_cast<Creature*>(entity);
        mHeldCreatureIcons[count]->setProperty("Image", getCreatureHandIconImage(
            creature->getDefinition()->getMeshName()).getName());
        ++count;
    }

    const CEGUI::Vector2f pointer = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    const float scale = getHandFeedbackScale();
    const float side = HELD_CREATURE_ICON_SIZE * scale;
    for(size_t i = 0; i < mHeldCreatureIcons.size(); ++i)
    {
        CEGUI::Window* icon = mHeldCreatureIcons[i];
        icon->setVisible(i < count && RenderManager::getSingleton().isKeeperHandVisible());
        icon->setSize(CEGUI::USize(CEGUI::UDim(0, side), CEGUI::UDim(0, side)));
        // Keep the existing action/prohibition area clear even when it is hidden.
        icon->setPosition(CEGUI::UVector2(
            CEGUI::UDim(0, pointer.d_x + ACTION_ICON_OFFSET_X * scale + (i % HELD_CREATURE_ICONS_PER_ROW) * side),
            CEGUI::UDim(0, pointer.d_y + HELD_CREATURE_ICON_OFFSET_Y * scale + (i / HELD_CREATURE_ICONS_PER_ROW) * side)));
    }
}

void GameMode::refreshSelectionSizeLabel()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    const SelectedAction action = mPlayerSelection.getCurrentAction();
    const bool areaAction = action == SelectedAction::none || action == SelectedAction::selectTile ||
        action == SelectedAction::buildRoom || action == SelectedAction::buildTrap ||
        action == SelectedAction::destroyRoom || action == SelectedAction::destroyTrap ||
        action == SelectedAction::sellBuilding;
    // Size of the tiles actually marked, which can be smaller than the dragged rectangle
    int width = 0;
    int height = 0;
    getSelectionSize(mPreviewTiles, width, height);
    if(!mPreviewEdgePlaces.empty())
    {
        // Places beyond the map edge count like the tiles: the size is that of everything the drag marks
        int minX = mPreviewEdgePlaces.front().first;
        int maxX = minX;
        int minY = mPreviewEdgePlaces.front().second;
        int maxY = minY;
        for(const std::pair<int, int>& place : mPreviewEdgePlaces)
        {
            minX = std::min(minX, place.first);
            maxX = std::max(maxX, place.first);
            minY = std::min(minY, place.second);
            maxY = std::max(maxY, place.second);
        }
        for(const Tile* tile : mPreviewTiles)
        {
            minX = std::min(minX, tile->getX());
            maxX = std::max(maxX, tile->getX());
            minY = std::min(minY, tile->getY());
            maxY = std::max(maxY, tile->getY());
        }
        width = maxX - minX + 1;
        height = maxY - minY + 1;
    }
    // Only while a drag marks more than one tile; a single tile click shows nothing
    const bool show = areaAction && inputManager.mLMouseDown && !isMouseDownOnCEGUIWindow() &&
        !mGameMap->getGamePaused() && mGameMap->getLocalPlayer()->numObjectsInHand() == 0 &&
        (!mPreviewTiles.empty() || !mPreviewEdgePlaces.empty()) && width * height > 1 &&
        (mGameMap->getTile(inputManager.mXPos, inputManager.mYPos) != nullptr ||
         isDigEdgePlace(inputManager.mXPos, inputManager.mYPos));
    if(!show)
    {
        if(mSelectionSizeLabel != nullptr)
            mSelectionSizeLabel->setVisible(false);
        return;
    }

    if(mSelectionSizeLabel == nullptr)
    {
        mSelectionSizeLabel = CEGUI::WindowManager::getSingleton().createWindow("OD/StaticText", "SelectionSizeLabel");
        mSelectionSizeLabel->setAlwaysOnTop(true);
        mSelectionSizeLabel->setMousePassThroughEnabled(true);
        mSelectionSizeLabel->setProperty("ClippedByParent", "False");
        mSelectionSizeLabel->setProperty("FrameEnabled", "True");
        mSelectionSizeLabel->setProperty("BackgroundEnabled", "True");
        mRootWindow->addChild(mSelectionSizeLabel);
    }
    const CEGUI::Vector2f pointer = CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().getPosition();
    const float scale = mRootWindow->getChild("HandActionIcon")->getPixelSize().d_width / 50.0f;
    mSelectionSizeLabel->setText(std::to_string(width) + "x" + std::to_string(height));
    mSelectionSizeLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 64.0f * scale), CEGUI::UDim(0, 28.0f * scale)));
    // Below the hand, clear of the action icon and the pointer text
    mSelectionSizeLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, pointer.d_x + 90.0f * scale),
        CEGUI::UDim(0, pointer.d_y + 110.0f * scale)));
    mSelectionSizeLabel->setVisible(true);
}

void GameMode::selectSquaredTiles(int tileX1, int tileY1, int tileX2, int tileY2)
{
    // Collect the eligible region for the outlined world preview.
    std::vector<Tile*> affectedTiles = mGameMap->rectangularRegion(tileX1,
        tileY1, tileX2, tileY2);

    selectTiles(affectedTiles);
}

void GameMode::selectTiles(const std::vector<Tile*> tiles)
{
    mPreviewTiles = tiles;
}

//! \brief Draws the current eligible selection without extending room previews over invalid tiles.
void GameMode::updateSelectedTiles()
{
    const bool building = mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom ||
        mPlayerSelection.getCurrentAction() == SelectedAction::buildTrap;
    // Selling is a room demolition as soon as the preview contains a room tile.
    bool previewHasRoom = false;
    for(Tile* tile : mPreviewTiles)
    {
        if(tile->getIsRoom())
        {
            previewHasRoom = true;
            break;
        }
    }
    const bool roomDemolition = mPlayerSelection.getCurrentAction() == SelectedAction::destroyRoom ||
        (mPlayerSelection.getCurrentAction() == SelectedAction::sellBuilding && previewHasRoom);
    const bool digging = mPlayerSelection.getCurrentAction() == SelectedAction::none ||
        mPlayerSelection.getCurrentAction() == SelectedAction::selectTile;
    bool rectangle = mPlayerSelection.getCurrentAction() == SelectedAction::selectTile ||
        mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom ||
        mPlayerSelection.getCurrentAction() == SelectedAction::destroyRoom ||
        mPlayerSelection.getCurrentAction() == SelectedAction::destroyTrap ||
        mPlayerSelection.getCurrentAction() == SelectedAction::sellBuilding;
    if(!mActionTargetValid && !building)
    {
        mPreviewTiles.clear();
        mPreviewEdgePlaces.clear();
    }
    const Ogre::ColourValue colour = mActionTargetValid ? Ogre::ColourValue(0.35f, 0.3f, 1.0f) :
        Ogre::ColourValue(1.0f, 0.15f, 0.1f);
    const InputManager& inputManager = mModeManager->getInputManager();
    std::vector<Tile*> outlineTiles = rectangle && inputManager.mLMouseDown ?
        mGameMap->rectangularRegion(inputManager.mXPos, inputManager.mYPos,
            inputManager.mLStartDragX, inputManager.mLStartDragY) : mPreviewTiles;
    if(mPlayerSelection.getCurrentAction() == SelectedAction::buildRoom)
    {
        // A complete floor keeps its single border; holes retain only eligible tile borders.
        rectangle = outlineTiles.size() == mPreviewTiles.size();
        outlineTiles = mPreviewTiles;
    }
    // Rectangle demolition retains its existing line; filled construction borders apply to room building.
    // A dig selection also frames the places beyond the map edge it reaches, like undiscovered tiles
    std::vector<std::pair<int, int> > outlineEdgePlaces = mPreviewEdgePlaces;
    if(mPlayerSelection.getCurrentAction() == SelectedAction::selectTile && inputManager.mLMouseDown)
        outlineEdgePlaces = EdgePlaces::inRectangle(inputManager.mXPos, inputManager.mYPos,
            inputManager.mLStartDragX, inputManager.mLStartDragY, mGameMap->getMapSizeX(), mGameMap->getMapSizeY());
    const float edgeHeight = outlineEdgePlaces.empty() ? 0.0f : RenderManager::getSingleton().rrGetEdgeMarkHeight(*mGameMap);
    if(mPreviewTiles == mSelectedTiles)
    {
        RenderManager::getSingleton().rrDrawTilePreview(outlineTiles, colour, building || (roomDemolition && !rectangle), digging, rectangle,
            outlineEdgePlaces, edgeHeight);
        return;
    }
    Player* player = mGameMap->getLocalPlayer();
    for(Tile* tile : mSelectedTiles)
        tile->setSelected(false, player);
    mSelectedTiles = mPreviewTiles;
    RenderManager::getSingleton().rrDrawTilePreview(outlineTiles, colour, building || (roomDemolition && !rectangle), digging, rectangle,
        outlineEdgePlaces, edgeHeight);
}

void GameMode::unselectAllTiles()
{
    Player* player = mGameMap->getLocalPlayer();
    for(Tile* tile : mSelectedTiles)
        tile->setSelected(false, player);
    mSelectedTiles.clear();
    mPreviewTiles.clear();
    mPreviewEdgePlaces.clear();
    RenderManager::getSingleton().rrDrawTilePreview(mSelectedTiles, Ogre::ColourValue::White);
}

//! \brief Displays ordinary context text and clears any preceding item image.
void GameMode::displayText(const Ogre::ColourValue& txtColour, const std::string& txt)
{
    clearItemContextImage();
    // Callers supply both eligibility and context; do not discard the former with the old label.
    mActionTargetValid = txtColour != Ogre::ColourValue::Red;
    mActionTargetText = txt;
    mRootWindow->getChild("ContextInfo")->setText(Gui::toCeguiText(txt));
    TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
}

void GameMode::displayPointerText(const Ogre::ColourValue& txtColour, const std::string& txt)
{
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    textRenderer.setColor(ODApplication::POINTER_INFO_STRING, txtColour);
    textRenderer.setText(ODApplication::POINTER_INFO_STRING, txt);
}

bool GameMode::isLocalPlayerPossessing()
{
    Player* player = mGameMap->getLocalPlayer();
    if (player == nullptr)
        return false;

    return player->isPossessing();
}

//! \brief Keys while possessing: WASD and the arrows walk, Esc is the only way out, 1-9 and 0 (with Shift the next
//! ten) use the skills, the console and debug information work as usual and every other key does nothing (the chat is
//! hidden with the rest of the keeper's screen, so Enter does not open it).
bool GameMode::handlePossessionKey(OIS::KeyCode key, bool pressed)
{
    switch (key)
    {
    case OIS::KC_W:
    case OIS::KC_UP:
        mPossessKeyForward = pressed;
        return true;

    case OIS::KC_S:
    case OIS::KC_DOWN:
        mPossessKeyBackward = pressed;
        return true;

    case OIS::KC_A:
    case OIS::KC_LEFT:
        mPossessKeyLeft = pressed;
        return true;

    case OIS::KC_D:
    case OIS::KC_RIGHT:
        mPossessKeyRight = pressed;
        return true;

    // The exit key, the only way out of the creature (the right mouse button does not leave it). The keeper
    // windows are hidden while possessing, so there is no window to close first
    case OIS::KC_ESCAPE:
        if (pressed)
            sendPossessionExit();
        return true;

    // The console and the debug information work as usual
    case OIS::KC_F11:
    case OIS::KC_F12:
    case OIS::KC_GRAVE:
        return false;

    default:
        break;
    }

    // The creature skills (other than its attack, which is on the left mouse button): 1 to 9 and 0 for the first ten,
    // Shift and the same keys for the next ten
    const int32_t slot = getPossessionSkillSlot(key, getKeyboard()->isModifierDown(OIS::Keyboard::Shift));
    if (slot >= 0)
    {
        if (pressed)
            sendPossessionSkill(static_cast<uint32_t>(slot));
        return true;
    }

    // Every other key does nothing while possessing: F5 (quick save) and F10 (options menu with saving), the keys
    // that open keeper windows or the map and the keys of the RTS camera
    return true;
}

//! \brief Each frame while possessing: repeats the left button request while it is held and sends the walk
//! direction when it changed.
void GameMode::updatePossessionInput(float timeSinceLastFrame)
{
    if (!isLocalPlayerPossessing())
        return;

    // A held left button keeps attacking or working, one request per turn
    if (mPossessAttackHeld)
    {
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        if (now >= mPossessAttackNextSend)
        {
            sendPossessionAttack();
            mPossessAttackNextSend = now + getPossessionAttackRepeat();
        }
    }

    // The movement keys are relative to where the player looks
    Ogre::Real yaw = ODFrameListener::getSingleton().getCameraManager()->getPossessionYaw();
    Ogre::Vector2 forward = getPossessionAim();
    Ogre::Vector2 right(Ogre::Math::Cos(yaw), Ogre::Math::Sin(yaw));
    Ogre::Vector2 direction = Ogre::Vector2::ZERO;
    if (mPossessKeyForward)
        direction += forward;
    if (mPossessKeyBackward)
        direction -= forward;
    if (mPossessKeyRight)
        direction += right;
    if (mPossessKeyLeft)
        direction -= right;

    bool isMoving = (direction.squaredLength() > POSSESSION_MIN_DIRECTION_SQUARED_LENGTH);
    if (isMoving)
        direction.normalise();
    else
        direction = Ogre::Vector2::ZERO;

    mPossessTimeSinceSent += timeSinceLastFrame;

    // The server walks the creature toward a point a few tiles away, so we have to keep sending
    // the direction while the player moves. A stop is sent at once, a change of direction at most
    // ten times per second.
    bool wasMoving = (mPossessLastDirection.squaredLength() > POSSESSION_MIN_DIRECTION_SQUARED_LENGTH);
    bool hasChanged = (isMoving != wasMoving) ||
        (isMoving && (direction.dotProduct(mPossessLastDirection) < POSSESSION_DIRECTION_CHANGE_DOT));
    if (!hasChanged && !(isMoving && (mPossessTimeSinceSent > POSSESSION_MOVE_RESEND_SECONDS)))
        return;

    if (hasChanged && isMoving && (mPossessTimeSinceSent < POSSESSION_MOVE_MIN_SEND_SECONDS))
        return;

    mPossessLastDirection = direction;
    mPossessTimeSinceSent = 0.0f;
    ClientNotification* clientNotification = new ClientNotification(ClientNotificationType::askPossessMove);
    clientNotification->mPacket << direction;
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

Ogre::Vector2 GameMode::getPossessionAim()
{
    Ogre::Real yaw = ODFrameListener::getSingleton().getCameraManager()->getPossessionYaw();
    return Ogre::Vector2(-Ogre::Math::Sin(yaw), Ogre::Math::Cos(yaw));
}

void GameMode::sendPossessionAttack()
{
    ClientNotification* clientNotification = new ClientNotification(ClientNotificationType::askPossessAttack);
    clientNotification->mPacket << getPossessionAim();
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

void GameMode::sendPossessionSkill(uint32_t slot)
{
    ClientNotification* clientNotification = new ClientNotification(ClientNotificationType::askPossessSkill);
    clientNotification->mPacket << slot << getPossessionAim();
    ODClient::getSingleton().queueClientNotification(clientNotification);
}

void GameMode::sendPossessionExit()
{
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askPossessExit);
}

//! \brief The local player now possesses a creature: the selection is dropped and the possession view starts.
void GameMode::notifyPossessionStarted()
{
    notifyPossessionEnded();

    // The spell has been cast, we do not want to cast it again
    mPlayerSelection.setCurrentAction(SelectedAction::none);
    unselectAllTiles();
    TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
    hideHandCooldownIcon();

    // The own view of the creature: no keeper interface, a crosshair, the mouse kept in the window
    enterPossessionView();
}

//! \brief The local player no longer possesses a creature: the possession input is reset and the keeper interface
//! comes back as it was.
void GameMode::notifyPossessionEnded()
{
    mPossessKeyForward = false;
    mPossessKeyBackward = false;
    mPossessKeyLeft = false;
    mPossessKeyRight = false;
    mPossessLastDirection = Ogre::Vector2::ZERO;
    mPossessTimeSinceSent = 0.0f;
    mPossessAttackHeld = false;
    leavePossessionView();
}

//! \brief Hides the keeper interface for the possession: every root window (the chat included), the keeper hand, the
//! pointer and the indicators over the creatures; locks the mouse in the window and shows the crosshair. The own
//! model of the creature is hidden by refreshPossessionView.
void GameMode::enterPossessionView()
{
    if (mPossessionViewActive)
        return;

    Player* player = mGameMap->getLocalPlayer();
    if ((player == nullptr) || !player->isPossessing())
        return;

    mPossessionViewActive = true;
    mPossessionViewCreatureName = player->getPossessedCreatureName();
    mPossessionHiddenWindows.clear();
    if (mFullMap)
        closeMap();

    // Nothing the keeper was doing with the mouse goes on
    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mLMouseDown = false;
    inputManager.mRMouseDown = false;
    inputManager.mMMouseDown = false;
    mPendingHandDrop = false;
    if (inputManager.mHighlightedCreature != nullptr)
    {
        inputManager.mHighlightedCreature->normalizeAmbient();
        inputManager.mHighlightedCreature = nullptr;
    }

    // The keeper hand and the pointer
    CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(false);
    RenderManager& renderManager = RenderManager::getSingleton();
    if (renderManager.isKeeperHandVisible())
        renderManager.rrToggleHandSelectorVisibility();

    // The indicators over the creatures, also those a hit or a hover would show for a moment
    CreatureOverlayStatus::setAllSuppressed(true);
    renderManager.rrSetCreaturesTextOverlay(*mGameMap, false);

    // The mouse only turns the view and stays in the window
    inputManager.setPossessionMouseLock(true);

    TextRenderer::getSingleton().addTextBox(POSSESSION_CROSSHAIR_TEXT, POSSESSION_CROSSHAIR_SYMBOL, 0.0f, 0.0f,
        POSSESSION_CROSSHAIR_MIN_HEIGHT, POSSESSION_CROSSHAIR_MIN_HEIGHT, Ogre::ColourValue::White);
    createPossessionBar();
    refreshPossessionView();
}

//! \brief Each frame of the possession view: keeps every root window hidden, the chat included (also the ones a message
//! opens), the pointer and the own model of the creature hidden and the crosshair in the middle of the window.
void GameMode::refreshPossessionView()
{
    if (!mPossessionViewActive)
        return;

    for (size_t index = 0; index < mRootWindow->getChildCount(); ++index)
    {
        CEGUI::Window* child = mRootWindow->getChildAtIdx(index);
        // Nothing of the keeper's screen stays, the chat included: the player is only the creature
        if (!child->isVisible())
            continue;

        // The defeat sequence has its own windows, they are never hidden
        if ((child == mDefeatTint) || (child == mDefeatFade) || (child == mDefeatSubtitle) ||
            (child == mDefeatCameraMarker) || (child == mDefeatDebriefing))
            continue;

        // The skill bar belongs to the possession view
        if (child == mPossessionBar)
            continue;

        child->hide();
        if (std::find(mPossessionHiddenWindows.begin(), mPossessionHiddenWindows.end(), child) ==
            mPossessionHiddenWindows.end())
            mPossessionHiddenWindows.push_back(child);
    }

    CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(false);
    TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
    hideHandCooldownIcon();

    // The view is in the eyes of the creature, its own model is not shown
    Creature* creature = mGameMap->getCreature(mPossessionViewCreatureName);
    if (creature != nullptr)
        RenderManager::getSingleton().rrSetCreatureModelVisible(*creature, false);

    // The crosshair follows the size of the window, from 640x480 to 8K
    Ogre::RenderWindow* window = ODFrameListener::getSingleton().getRenderWindow();
    const float width = static_cast<float>(window->getWidth());
    const float height = static_cast<float>(window->getHeight());
    const float crosshairHeight = std::max(POSSESSION_CROSSHAIR_MIN_HEIGHT, height * POSSESSION_CROSSHAIR_HEIGHT_SHARE);
    TextRenderer& textRenderer = TextRenderer::getSingleton();
    textRenderer.setCharacterHeight(POSSESSION_CROSSHAIR_TEXT, crosshairHeight);
    // A character of the font is about half as wide as it is high
    textRenderer.moveText(POSSESSION_CROSSHAIR_TEXT, (width - crosshairHeight * 0.5f) * 0.5f,
        (height - crosshairHeight) * 0.5f);

    refreshPossessionBar();
}

//! \brief Ends the possession view: the hidden root windows, the keeper hand, the pointer, the indicators over the
//! creatures and the own model of the creature come back as they were, the mouse is freed, the crosshair removed.
//! The heartbeat of the possession stops.
void GameMode::leavePossessionView()
{
    if (!mPossessionViewActive)
        return;

    mPossessionViewActive = false;
    updatePossessionSound(mGameMap, false, std::string());
    // A window destroyed meanwhile is no child any more and is skipped
    for (CEGUI::Window* window : mPossessionHiddenWindows)
    {
        if (mRootWindow->isChild(window))
            window->show();
    }
    mPossessionHiddenWindows.clear();

    Creature* creature = mGameMap->getCreature(mPossessionViewCreatureName);
    if (creature != nullptr)
        RenderManager::getSingleton().rrSetCreatureModelVisible(*creature, true);
    mPossessionViewCreatureName.clear();

    TextRenderer::getSingleton().removeTextBox(POSSESSION_CROSSHAIR_TEXT);
    destroyPossessionBar();
    mPossessionBarSlots.clear();
    mModeManager->getInputManager().setPossessionMouseLock(false);

    CreatureOverlayStatus::setAllSuppressed(false);
    RenderManager& renderManager = RenderManager::getSingleton();
    renderManager.rrSetCreaturesTextOverlay(*mGameMap, mCreatureIndicatorsVisible);
    // The defeat sequence hides the hand and the pointer itself
    if (!mDefeatSequence.isStarted())
    {
        if (!renderManager.isKeeperHandVisible())
            renderManager.rrToggleHandSelectorVisibility();
        CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setVisible(true);
    }
}

void GameMode::setPossessionSkillBar(const std::vector<PossessionBarRules::Slot>& slots)
{
    mPossessionBarSlots = slots;
    if (mPossessionBarSlots.size() > PossessionBarRules::MAX_SLOTS)
        mPossessionBarSlots.resize(PossessionBarRules::MAX_SLOTS);
}

void GameMode::createPossessionBar()
{
    destroyPossessionBar();

    CEGUI::WindowManager& windowManager = CEGUI::WindowManager::getSingleton();
    const CEGUI::URect fullArea(CEGUI::UDim(0, 0), CEGUI::UDim(0, 0), CEGUI::UDim(1, 0), CEGUI::UDim(1, 0));
    mPossessionBar = windowManager.createWindow("DefaultWindow", POSSESSION_BAR_WINDOW);
    mPossessionBar->setArea(fullArea);
    mPossessionBar->setMousePassThroughEnabled(true);
    mPossessionBar->setRiseOnClickEnabled(false);
    mRootWindow->addChild(mPossessionBar);

    // The iron bar behind the slots
    CEGUI::Window* frame = windowManager.createWindow("OD/StaticImage", POSSESSION_BAR_FRAME);
    frame->setProperty("Image", POSSESSION_BAR_SURFACE);
    frame->setProperty("ImageColours", POSSESSION_BAR_SURFACE_COLOUR);
    frame->setProperty("HorzFormatting", "Tiled");
    frame->setProperty("VertFormatting", "Tiled");
    frame->setProperty("FrameEnabled", "True");
    frame->setProperty("BackgroundEnabled", "False");
    frame->setMousePassThroughEnabled(true);
    mPossessionBar->addChild(frame);

    // One slot per skill key: the button of the game bar with the skill's icon, its recovery like a spell button and
    // its key in the lower right corner. The mouse only turns the view, so the slots are not clicked
    for (uint32_t index = 0; index < PossessionBarRules::MAX_SLOTS; ++index)
    {
        CEGUI::Window* slot = windowManager.createWindow("OD/GameTabButton",
            POSSESSION_BAR_SLOT + Helper::toString(index));
        slot->setProperty("NormalImage", POSSESSION_BAR_GENERAL_ICON);
        slot->setMousePassThroughEnabled(true);
        slot->setVisible(false);

        CEGUI::Window* recovery = windowManager.createWindow("OD/ProgressBar", POSSESSION_BAR_RECOVERY);
        recovery->setArea(fullArea);
        recovery->setProperty("VerticalProgress", "True");
        recovery->setProperty("Alpha", POSSESSION_BAR_RECOVERY_ALPHA);
        recovery->setProperty("ProgressImage", POSSESSION_BAR_RECOVERY_IMAGE);
        recovery->setMousePassThroughEnabled(true);
        recovery->setVisible(false);
        slot->addChild(recovery);

        CEGUI::Window* key = windowManager.createWindow("OD/StaticText", POSSESSION_BAR_KEY);
        key->setArea(fullArea);
        key->setProperty("FrameEnabled", "False");
        key->setProperty("BackgroundEnabled", "False");
        key->setProperty("HorzFormatting", "RightAligned");
        key->setProperty("VertFormatting", "BottomAligned");
        key->setProperty("TextColours", POSSESSION_BAR_KEY_COLOUR);
        key->setText(PossessionBarRules::keyLabel(index));
        key->setMousePassThroughEnabled(true);
        slot->addChild(key);

        mPossessionBar->addChild(slot);
    }

    // The plate at the right end tells that Esc leaves the creature
    CEGUI::Window* plate = windowManager.createWindow("OD/MenuPlate", POSSESSION_BAR_EXIT_PLATE);
    plate->setText(Gui::trCegui(POSSESSION_BAR_EXIT_TEXT));
    plate->setMousePassThroughEnabled(true);
    mPossessionBar->addChild(plate);
}

void GameMode::refreshPossessionBar()
{
    if (mPossessionBar == nullptr)
        return;

    Ogre::RenderWindow* window = ODFrameListener::getSingleton().getRenderWindow();
    const float width = static_cast<float>(window->getWidth());
    const float height = static_cast<float>(window->getHeight());
    const uint32_t count = static_cast<uint32_t>(mPossessionBarSlots.size());
    const PossessionBarRules::Layout layout = PossessionBarRules::computeLayout(count, width, height,
        mModeManager->getGui().getLayoutScale());

    CEGUI::Window* frame = mPossessionBar->getChild(POSSESSION_BAR_FRAME);
    frame->setArea(CEGUI::URect(CEGUI::UDim(0, layout.mLeft), CEGUI::UDim(0, layout.mTop),
        CEGUI::UDim(0, layout.mLeft + layout.mSlotsWidth), CEGUI::UDim(0, layout.mTop + layout.mHeight)));
    frame->setVisible(count > 0);

    CEGUI::ImageManager& imageManager = CEGUI::ImageManager::getSingleton();
    for (uint32_t index = 0; index < PossessionBarRules::MAX_SLOTS; ++index)
    {
        CEGUI::Window* slot = mPossessionBar->getChild(POSSESSION_BAR_SLOT + Helper::toString(index));
        if (index >= count)
        {
            slot->setVisible(false);
            continue;
        }

        const PossessionBarRules::Slot& data = mPossessionBarSlots[index];
        const float left = PossessionBarRules::slotLeft(layout, index);
        const float top = layout.mTop + layout.mGap;
        slot->setArea(CEGUI::URect(CEGUI::UDim(0, left), CEGUI::UDim(0, top),
            CEGUI::UDim(0, left + layout.mSlotSize), CEGUI::UDim(0, top + layout.mSlotSize)));
        slot->setVisible(true);

        const std::string icon = imageManager.isDefined(data.mIcon) ? data.mIcon :
            std::string(POSSESSION_BAR_GENERAL_ICON);
        if (slot->getProperty("NormalImage") != icon)
            slot->setProperty("NormalImage", icon);
        // A skill the creature has no mana for is shown like a disabled button of the game bar
        slot->setEnabled(data.mUsable);

        CEGUI::ProgressBar* recovery = static_cast<CEGUI::ProgressBar*>(slot->getChild(POSSESSION_BAR_RECOVERY));
        const float share = PossessionBarRules::recoveryShare(data);
        recovery->setVisible(share > 0.0f);
        recovery->setProgress(share);
    }

    CEGUI::Window* plate = mPossessionBar->getChild(POSSESSION_BAR_EXIT_PLATE);
    const float plateLeft = layout.mLeft + layout.mSlotsWidth + layout.mGap;
    plate->setArea(CEGUI::URect(CEGUI::UDim(0, plateLeft), CEGUI::UDim(0, layout.mTop),
        CEGUI::UDim(0, plateLeft + layout.mPlateWidth), CEGUI::UDim(0, layout.mTop + layout.mHeight)));
}

void GameMode::destroyPossessionBar()
{
    if (mPossessionBar == nullptr)
        return;

    CEGUI::WindowManager::getSingleton().destroyWindow(mPossessionBar);
    mPossessionBar = nullptr;
}

//! \brief Re-evaluates the selected action and its contextual item or terrain information.
void GameMode::checkInputCommand()
{
    clearItemContextImage();
    // In the gamemode, by default, we select tiles
    const InputManager& inputManager = mModeManager->getInputManager();

    mPreviewTiles.clear();
    mPreviewEdgePlaces.clear();
    mActionTargetValid = false;
    mActionTargetText.clear();
    if(mPlayerSelection.getCurrentAction() != SelectedAction::none &&
       mGameMap->getTile(inputManager.mXPos, inputManager.mYPos) == nullptr &&
       !isDigEdgePlace(inputManager.mXPos, inputManager.mYPos))
    {
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.input.outside_map"));
        unselectAllTiles();
        return;
    }

    switch(mPlayerSelection.getCurrentAction())
    {
        case SelectedAction::none:
            handlePlayerActionNone();
            break;
        case SelectedAction::selectTile:
            handlePlayerActionSelectTile();
            break;
        case SelectedAction::buildRoom:
            RoomManager::checkBuildRoom(mGameMap, mPlayerSelection.getNewRoomType(), inputManager, *this);
            if(inputManager.mCommandState == InputCommandState::validated && mActionTargetValid)
                RenderManager::getSingleton().rrPlayBuildAnimation();
            break;
        case SelectedAction::destroyRoom:
            RoomManager::checkSellRoomTiles(mGameMap, inputManager, *this);
            break;
        case SelectedAction::castSpell:
            SpellManager::checkSpellCast(mGameMap, mPlayerSelection.getNewSpellType(), inputManager, *this);
            break;
        case SelectedAction::buildTrap:
            TrapManager::checkBuildTrap(mGameMap, mPlayerSelection.getNewTrapType(), inputManager, *this);
            if(inputManager.mCommandState == InputCommandState::validated && mActionTargetValid)
                RenderManager::getSingleton().rrPlayBuildAnimation();
            break;
        case SelectedAction::queryEntity:
            handlePlayerActionQuery();
            break;
        case SelectedAction::destroyTrap:
            TrapManager::checkSellTrapTiles(mGameMap, inputManager, *this);
            break;
        case SelectedAction::sellBuilding:
            handlePlayerActionSell();
            break;
        default:
            break;
    }
    if(inputManager.mCommandState != InputCommandState::validated)
        updateSelectedTiles();
    else
        unselectAllTiles();
}

void GameMode::toggleSelectedAction(SelectedAction action)
{
    if(!isConnected() || mGameMap->getGamePaused())
        return;

    InputManager& inputManager = mModeManager->getInputManager();
    inputManager.mLMouseDown = false;
    inputManager.mCommandState = InputCommandState::infoOnly;
    if(mPlayerSelection.getCurrentAction() == action)
        mPlayerSelection.setCurrentAction(SelectedAction::none);
    else
        mPlayerSelection.setCurrentAction(action);
    unselectAllTiles();
}

bool GameMode::toggleQuery(const CEGUI::EventArgs& e)
{
    toggleSelectedAction(SelectedAction::queryEntity);
    return true;
}

//! \brief Switches the sell mode of the hand on or off, with the sound of the sell mode.
bool GameMode::toggleSell(const CEGUI::EventArgs& e)
{
    SoundEvents::playInterface(SoundInterface::SellMode);
    toggleSelectedAction(SelectedAction::sellBuilding);
    return true;
}

void GameMode::connectRoomButton(RoomType type, const std::string& buttonName)
{
    CEGUI::Window* button = mRootWindow->getChild(buttonName);
    button->setID(static_cast<CEGUI::uint>(type));
    addEventConnection(button->subscribeEvent(CEGUI::Window::EventMouseClick,
        CEGUI::Event::Subscriber(&GameMode::onRoomButtonClicked, this)));
}

bool GameMode::onRoomButtonClicked(const CEGUI::EventArgs& args)
{
    const CEGUI::MouseEventArgs& mouseArgs = static_cast<const CEGUI::MouseEventArgs&>(args);
    if(mouseArgs.button != CEGUI::RightButton)
        return false;
    if(!cameraInputBlocked())
        focusRoom(static_cast<RoomType>(mouseArgs.window->getID()));
    return true;
}

void GameMode::handlePlayerActionSell()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    if(inputManager.mCommandState != InputCommandState::infoOnly &&
       (inputManager.mXPos != inputManager.mLStartDragX || inputManager.mYPos != inputManager.mLStartDragY))
    {
        Tile* start = mGameMap->getTile(inputManager.mLStartDragX, inputManager.mLStartDragY);
        if(start != nullptr && !start->getIsTrap())
        {
            RoomManager::checkSellRoomTiles(mGameMap, inputManager, *this);
            return;
        }
    }
    Tile* tile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
    if(tile != nullptr && tile->getIsTrap())
        TrapManager::checkSellTrapTiles(mGameMap, inputManager, *this, {tile});
    else if(tile != nullptr && tile->getIsRoom())
        RoomManager::checkSellRoomTiles(mGameMap, inputManager, *this, {tile});
    else
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.sell"));
}

//! \brief The creature of the Dungeonbook roster on the tile nearest to the keeper hand, else null.
Creature* GameMode::getQueryTarget(Tile* tile) const
{
    if(tile == nullptr)
        return nullptr;

    const InputManager& inputManager = mModeManager->getInputManager();
    Player* player = mGameMap->getLocalPlayer();
    std::vector<GameEntity*> entities;
    tile->fillWithEntities(entities, SelectionEntityWanted::any, player);
    Creature* closest = nullptr;
    double distance = 0.0;
    for(GameEntity* entity : entities)
    {
        Creature* creature = getDungeonbookCreature(entity);
        if(creature == nullptr)
            continue;
        const Ogre::Vector3& position = creature->getPosition();
        const double candidate = Pathfinding::squaredDistance(position.x, inputManager.mKeeperHandPos.x,
            position.y, inputManager.mKeeperHandPos.y);
        if(closest == nullptr || candidate < distance)
        {
            closest = creature;
            distance = candidate;
        }
    }
    return closest;
}

//! \brief Shows the name of the pointed book creature and opens the Dungeonbook on it when the click is validated.
void GameMode::handlePlayerActionQuery()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    Creature* creature = getQueryTarget(mGameMap->getTile(inputManager.mXPos, inputManager.mYPos));
    if(creature == nullptr)
    {
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.creature_info"));
        return;
    }

    displayText(Ogre::ColourValue::White, creature->getName());
    if(inputManager.mCommandState == InputCommandState::validated)
        openDungeonbookOnCreature(creature);
}

//! \brief Takes the item card of a hovered loot bag away; the top info bar never shows an item (plan INGAME-QS-12 K11).
void GameMode::clearItemContextImage()
{
    mModeManager->getGui().hideItemTooltipAtCursor();
}

//! \brief Shows the standard item tooltip of the hovered loot bag (same content, look and place as in the Dungeonbook,
//! at once). Neither the top info bar nor the pointer text names the item (plan INGAME-QS-12 K11).
void GameMode::showItemContext(const ItemBagEntity& bag)
{
    const ItemInstance* item = bag.getItem();
    if(item == nullptr)
        return;
    mModeManager->getGui().showItemTooltipAtCursor(*item, mGameMap);
}

//! \brief Describes visible bags as well as the existing pickable creatures, objects and terrain.
void GameMode::handlePlayerActionNone()
{
    // The card of a bag shows again at the end of this call when the pointer is still on one
    mModeManager->getGui().hideItemTooltipAtCursor();
    const InputManager& inputManager = mModeManager->getInputManager();
    Player* player = mGameMap->getLocalPlayer();
    if(player->numObjectsInHand() == 0)
    {
        Tile* tile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
        if(tile == nullptr && isDigEdgePlace(inputManager.mXPos, inputManager.mYPos))
        {
            // A place beyond the map edge reads exactly like an undiscovered tile
            displayText(Ogre::ColourValue::White, Translation::tr("mode.game.cursor.unexplored"));
            mPreviewEdgePlaces.push_back(std::pair<int, int>(inputManager.mXPos, inputManager.mYPos));
            InputManager& edgeInput = mModeManager->getInputManager();
            if(edgeInput.mHighlightedCreature != nullptr)
            {
                edgeInput.mHighlightedCreature->normalizeAmbient();
                edgeInput.mHighlightedCreature = nullptr;
            }
            return;
        }
        if(tile != nullptr && (!tile->getEverVisible() || tile->getHasFogOfWar()))
        {
            displayText(Ogre::ColourValue::White, Translation::tr("mode.game.cursor.unexplored"));
            selectSquaredTiles(tile->getX(), tile->getY(), tile->getX(), tile->getY());
            InputManager& mutableInput = mModeManager->getInputManager();
            if(mutableInput.mHighlightedCreature != nullptr)
            {
                mutableInput.mHighlightedCreature->normalizeAmbient();
                mutableInput.mHighlightedCreature = nullptr;
            }
            return;
        }
        GameEntity* closest = nullptr;
        double distance = 0.0;
        if(tile != nullptr)
        {
            std::vector<GameEntity*> entities;
            tile->fillWithEntities(entities, SelectionEntityWanted::any, player);
            for(GameEntity* entity : entities)
            {
                if(!entity->tryPickup(player->getSeat()) && entity->getObjectType() != GameEntityType::itemBagEntity)
                    continue;
                const Ogre::Vector3& pos = entity->getPosition();
                const double candidate = Pathfinding::squaredDistance(pos.x, inputManager.mKeeperHandPos.x,
                    pos.y, inputManager.mKeeperHandPos.y);
                if(closest == nullptr || candidate < distance)
                {
                    closest = entity;
                    distance = candidate;
                }
            }
            if(closest != nullptr)
            {
                Creature* creature = dynamic_cast<Creature*>(closest);
                if(closest->getObjectType() == GameEntityType::chickenEntity)
                    displayText(Ogre::ColourValue::White, Translation::tr("mode.game.cursor.chicken"));
                else if(closest->getObjectType() == GameEntityType::treasuryObject)
                    displayText(Ogre::ColourValue::White, Translation::tr("mode.game.cursor.gold"));
                else if(closest->getObjectType() == GameEntityType::itemBagEntity)
                {
                    // The item is described by its tooltip (showItemContext), not by text in the info bar
                    mActionTargetValid = closest->tryPickup(player->getSeat());
                }
                else
                {
                    if(creature != nullptr && HandLimitRules::isFightingCreature(true,
                           creature->getDefinition()->isWorker(), creature->getSeatPrison() != nullptr))
                        mHandCooldownCreatureName = creature->getName();
                    std::string text = creature != nullptr ? creature->getDefinition()->getDisplayName() : closest->getName();
                    // Strongest friend and worst enemy of an own creature, one line (relationship option)
                    std::string relations = creature != nullptr ? creature->getRelationshipTooltip() : std::string();
                    if(!relations.empty())
                        text += ". " + relations;
                    displayText(Ogre::ColourValue::White, text);
                }
            }
            else if(!getDirtPileHoverText(tile).empty())
            {
                displayText(Ogre::ColourValue::White, getDirtPileHoverText(tile));
            }
            else if(tile->isDiggable(player->getSeat()))
            {
                displayText(Ogre::ColourValue::White, tile->getMarkedForDigging(player) ?
                    Translation::tr("mode.game.cursor.wall_marked") : Translation::tr("mode.game.cursor.wall"));
                selectSquaredTiles(tile->getX(), tile->getY(), tile->getX(), tile->getY());
            }
            else if(tile->getLocalPlayerHasVision() && tile->getIsRoom() && !getRoomDirtHoverText(tile).empty())
            {
                mActionTargetText = getRoomDirtHoverText(tile);
            }
            else if(tile->getLocalPlayerHasVision() && !tile->getIsBuilding())
            {
                // Terrain context must not turn idle ground into an actionable hand target.
                mActionTargetText = Tile::tileTypeToString(tile->getType());
                if(tile->isClaimed())
                {
                    if(tile->getSeat() == player->getSeat())
                        mActionTargetText += Translation::tr("mode.game.cursor.territory_own");
                    else if(tile->isClaimedForSeat(player->getSeat()))
                        mActionTargetText += Translation::tr("mode.game.cursor.territory_allied");
                    else
                        mActionTargetText += Translation::tr("mode.game.cursor.territory_enemy");
                }
                if(tile->isBuildableUpon(player->getSeat()))
                    mActionTargetText += Translation::tr("mode.game.cursor.can_build");
                else if(tile->getType() == TileType::dirt && !tile->isFullTile() && !tile->isClaimed())
                    mActionTargetText += Translation::tr("mode.game.cursor.claim_first");
            }
        }
        setHighlightedCreature(dynamic_cast<Creature*>(closest));
        TextRenderer::getSingleton().setText(ODApplication::POINTER_INFO_STRING, "");
        if(closest != nullptr && closest->getObjectType() == GameEntityType::itemBagEntity)
            showItemContext(*static_cast<const ItemBagEntity*>(closest));
        return;
    }

    Tile* tile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
    if(tile == nullptr)
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.input.outside_map"));
    else if(player->isDropHandPossible(tile))
    {
        displayText(Ogre::ColourValue::White, Translation::tr("mode.game.cursor.drop_first"));
        selectTiles({tile});
    }
    else if(tile->isFullTile())
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.drop_dig"));
    else if(!player->getSeat()->hasVisionOnTile(tile))
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.drop_vision"));
    else if(tile->getCoveringRoom() != nullptr && tile->getCoveringRoom()->getType() == RoomType::arena &&
            player->getObjectsInHand().front()->getObjectType() == GameEntityType::creature)
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.drop_arena"));
    else
        displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.drop_claimed"));
}

void GameMode::handlePlayerActionSelectTile()
{
    const InputManager& inputManager = mModeManager->getInputManager();
    Player* player = mGameMap->getLocalPlayer();
    std::vector<Tile*> tiles = mGameMap->rectangularRegion(inputManager.mXPos, inputManager.mYPos,
        inputManager.mLStartDragX, inputManager.mLStartDragY);
    std::vector<Tile*> diggableTiles;
    for(Tile* tile : tiles)
    {
        if(mDigSetBool ? (!tile->getEverVisible() || tile->getHasFogOfWar() || tile->isDiggable(player->getSeat())) : tile->getMarkedForDigging(player))
            diggableTiles.push_back(tile);
    }
    // The places beyond the map edge inside the rectangle are marked like undiscovered tiles; unmarking
    // concerns only the ones that are marked
    std::vector<std::pair<int, int> > edgePlaces;
    const std::vector<std::pair<int, int> > edgeRectangle = EdgePlaces::inRectangle(inputManager.mXPos, inputManager.mYPos,
        inputManager.mLStartDragX, inputManager.mLStartDragY, mGameMap->getMapSizeX(), mGameMap->getMapSizeY());
    for(const std::pair<int, int>& place : edgeRectangle)
    {
        if(mDigSetBool || player->getSeat()->isEdgePlaceMarked(place.first, place.second))
            edgePlaces.push_back(place);
    }
    if(diggableTiles.empty() && edgePlaces.empty())
    {
        Tile* tile = mGameMap->getTile(inputManager.mXPos, inputManager.mYPos);
        if(!mDigSetBool)
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.no_marked_walls"));
        else if(tile != nullptr && !tile->isFullTile())
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.already_dug"));
        else if(tile != nullptr && tile->isClaimed() && !tile->isClaimedForSeat(player->getSeat()))
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.enemy_wall"));
        else
            displayText(Ogre::ColourValue::Red, Translation::tr("mode.game.cursor.cannot_dig"));
        if(inputManager.mCommandState == InputCommandState::validated)
            mPlayerSelection.setCurrentAction(SelectedAction::none);
        return;
    }
    displayText(Ogre::ColourValue::White, mDigSetBool ? Translation::tr("mode.game.cursor.release_mark") :
        Translation::tr("mode.game.cursor.release_unmark"));
    if(inputManager.mCommandState != InputCommandState::validated)
    {
        selectTiles(diggableTiles);
        mPreviewEdgePlaces = edgePlaces;
        return;
    }

    unselectAllTiles();

    ClientNotification *clientNotification = new ClientNotification(
        ClientNotificationType::askMarkTiles);
    clientNotification->mPacket << inputManager.mXPos << inputManager.mYPos;
    clientNotification->mPacket << inputManager.mLStartDragX << inputManager.mLStartDragY;
    clientNotification->mPacket << mDigSetBool;
    ODClient::getSingleton().queueClientNotification(clientNotification);
    RenderManager::getSingleton().rrPlayDigAnimation();
    mPlayerSelection.setCurrentAction(SelectedAction::none);
}

void GameMode::resetSkillTree()
{
    mSkillPending = mGameMap->getLocalPlayer()->getSeat()->getSkillPending();
    mSkillEditLevels.clear();
    for(uint32_t index = 1; index < static_cast<uint32_t>(SkillType::countSkill); ++index)
    {
        const SkillType type = static_cast<SkillType>(index);
        mSkillEditLevels[type] = mGameMap->getLocalPlayer()->getSeat()->getSkillLevel(type);
    }
    mSkillCurrentCompletion.resetValue();
    mIsSkillWindowOpen = true;
}

void GameMode::dropInvalidPendingSkills()
{
    Seat* seat = mGameMap->getLocalPlayer()->getSeat();
    std::vector<SkillType> validSkills;
    std::vector<std::pair<SkillType, int> > queuedBefore;
    for(SkillType pendingType : mSkillPending)
    {
        // Same rules as the server: each entry is checked after the valid entries before it
        const int level = static_cast<int>(seat->getSkillLevel(pendingType)) + 1;
        if(!seat->canResearchLevel(pendingType, level, queuedBefore))
            continue;

        validSkills.push_back(pendingType);
        queuedBefore.push_back(std::make_pair(pendingType, level));
    }
    mSkillPending = validSkills;
}

//! \brief Queues or unqueues a research entry; an entry at the research level cap of the level cannot be queued.
bool GameMode::skillButtonTreeClicked(SkillType type)
{
    // Fully upgraded or map-disabled skills cannot be queued.
    Seat* seat = mGameMap->getLocalPlayer()->getSeat();
    const std::vector<SkillType>& skillDone = seat->getSkillDone();
    if(seat->getSkillLevel(type) >= seat->getResearchLevelMax())
        return false;
    const std::vector<SkillType>& skillNotAllowed = seat->getSkillNotAllowed();
    if(std::find(skillNotAllowed.begin(), skillNotAllowed.end(), type) != skillNotAllowed.end())
        return false;

    std::vector<SkillType>::iterator it = std::find(mSkillPending.begin(), mSkillPending.end(), type);
    if(it != mSkillPending.end())
    {
        // The skill is pending. We remove it as well as everything that needs it: the skills that
        // have it as a parent and the levels whose tab gate it was part of
        mSkillPending.erase(it);
        dropInvalidPendingSkills();
        return true;
    }

    std::vector<SkillType> skillToAdd;

    // The skill is not pending. We need to check availability to all its dependencies and
    // add them at the end of the list if all are available/done
    const Skill* skill = SkillManager::getSkill(type);
    std::vector<SkillType> dependencies;
    if(std::find(skillDone.begin(), skillDone.end(), type) != skillDone.end())
        dependencies.push_back(type);
    else
        skill->buildDependencies(skillDone, skillNotAllowed, dependencies);

    // We check each entry in order, after the entries pending before it. If one cannot be researched
    // (for example the tab gate of level 2 or 3 is not met), we cannot skill
    std::vector<std::pair<SkillType, int> > queuedBefore = seat->getQueuedLevels(mSkillPending);
    for(SkillType skillType : dependencies)
    {
        if(std::find(mSkillPending.begin(), mSkillPending.end(), skillType) != mSkillPending.end())
            continue;

        const int level = static_cast<int>(seat->getSkillLevel(skillType)) + 1;
        if(!seat->canResearchLevel(skillType, level, queuedBefore))
            return false;

        queuedBefore.push_back(std::make_pair(skillType, level));
        skillToAdd.push_back(skillType);
    }

    for(SkillType skillType : skillToAdd)
        mSkillPending.push_back(skillType);

    return true;
}

bool GameMode::autoFillSkillWindow(const CEGUI::EventArgs&)
{
    SkillManager::buildRandomPendingSkillsForSeat(mSkillPending,
        mGameMap->getLocalPlayer()->getSeat());
    refreshGuiSkill(true);
    return true;
}

void GameMode::endSkillTree(bool apply)
{
    if(apply)
    {
        uint32_t nbItems = static_cast<uint32_t>(mSkillPending.size());
        ClientNotification *clientNotification = new ClientNotification(
            ClientNotificationType::askSetSkillTree);
        SoundEvents::playInterface(SoundInterface::ResearchQueued);
        clientNotification->mPacket << nbItems;
        for(const SkillType& type : mSkillPending)
        {
            clientNotification->mPacket << type << (mSkillEditLevels[type] + 1);
        }
        ODClient::getSingleton().queueClientNotification(clientNotification);
    }

    mSkillPending.clear();
    mSkillCurrentCompletion.resetValue();
    mIsSkillWindowOpen = false;
    refreshGuiSkill(true);
}

//! \brief Returns a tile of one of the local keeper's ghost rooms; clients know them by the tile visual the server sends.
Tile* GameMode::findOwnGhostRoomTile() const
{
    Player* player = mGameMap->getLocalPlayer();
    if(player == nullptr || player->getSeat() == nullptr)
        return nullptr;
    Tile* remembered = mGameMap->getTile(mGhostRoomX, mGhostRoomY);
    if(remembered != nullptr && remembered->getSeat() == player->getSeat() && tileMatchesRoomType(*remembered, RoomType::ghostRoom))
        return remembered;
    for(int y = 0; y < mGameMap->getMapSizeY(); ++y)
        for(int x = 0; x < mGameMap->getMapSizeX(); ++x)
        {
            Tile* tile = mGameMap->getTile(x, y);
            if(tile != nullptr && tile->getSeat() == player->getSeat() && tileMatchesRoomType(*tile, RoomType::ghostRoom))
                return tile;
        }
    return nullptr;
}

//! \brief Opens or closes the ghost room window from the ghost hunters button, like the merchant button does.
bool GameMode::toggleGhostRoomWindow(const CEGUI::EventArgs&)
{
    if(mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage")->isVisible())
        return hideGhostRoomWindow();
    Player* player = mGameMap->getLocalPlayer();
    if(!isConnected() || player == nullptr || player->getSeat() == nullptr ||
        player->getSeat()->getNbRooms(RoomType::ghostRoom) == 0)
        return true;
    showGhostRoomWindow(findOwnGhostRoomTile());
    return true;
}

//! \brief Opens the window for one own ghost room tile and requests its authoritative switches.
void GameMode::showGhostRoomWindow(Tile* tile)
{
    Player* player = mGameMap->getLocalPlayer();
    if(tile == nullptr || player == nullptr || player->getSeat() == nullptr)
        return;
    mGhostRoomX = tile->getX();
    mGhostRoomY = tile->getY();
    mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage")->show();
    refreshGhostRoomWindow();
    Seat* seat = player->getSeat();
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askGhostRoomSettings,
        mGhostRoomX, mGhostRoomY, static_cast<uint32_t>(seat->getGhostProduct()), seat->getGhostRevive(), false);
}

//! \brief Hides the shared ghost room controls.
bool GameMode::hideGhostRoomWindow(const CEGUI::EventArgs&)
{
    mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage")->hide();
    return true;
}

//! \brief Selects the unlocked apparatus picture the next ectoplasm is carried to.
bool GameMode::cycleGhostProduct(const CEGUI::EventArgs& args)
{
    Player* player = mGameMap->getLocalPlayer();
    if(player == nullptr || player->getSeat() == nullptr)
        return true;
    Seat* seat = player->getSeat();
    // The three apparatus pictures follow the room research unlock order.
    const CEGUI::WindowEventArgs& event = static_cast<const CEGUI::WindowEventArgs&>(args);
    if(event.window->getID() >= 3) return true;
    const GhostProduct nextKind = static_cast<GhostProduct>(event.window->getID());
    if(!RoomGhostRoom::isApparatusUnlocked(*seat, nextKind)) return true;
    const uint32_t next = static_cast<uint32_t>(nextKind);
    seat->setGhostProduct(nextKind);
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askGhostRoomSettings,
        mGhostRoomX, mGhostRoomY, next, seat->getGhostRevive(), true);
    refreshGhostRoomWindow();
    return true;
}

//! \brief Changes the keeper-wide revival switch through the validated room request.
bool GameMode::toggleGhostRevive(const CEGUI::EventArgs&)
{
    Player* player = mGameMap->getLocalPlayer();
    if(player == nullptr || player->getSeat() == nullptr)
        return true;
    Seat* seat = player->getSeat();
    if(mUpdatingGhost) return true;
    seat->setGhostRevive(static_cast<CEGUI::ToggleButton*>(mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage/GhostReviveButton"))->isSelected());
    ODClient::getSingleton().queueClientNotification(ClientNotificationType::askGhostRoomSettings,
        mGhostRoomX, mGhostRoomY, static_cast<uint32_t>(seat->getGhostProduct()), seat->getGhostRevive(), true);
    refreshGhostRoomWindow();
    return true;
}

//! \brief Adopts the owner-only settings reply for the open room.
void GameMode::setGhostRoomSettingsShown(int32_t x, int32_t y, uint32_t product, bool revive)
{
    if(x != mGhostRoomX || y != mGhostRoomY || product > static_cast<uint32_t>(GhostProduct::crystal))
        return;
    Player* player = mGameMap->getLocalPlayer();
    if(player == nullptr || player->getSeat() == nullptr)
        return;
    Seat* seat = player->getSeat();
    seat->setGhostProduct(static_cast<GhostProduct>(product));
    seat->setGhostRevive(revive);
    refreshGhostRoomWindow();
}

//! \brief Follows the private seat update and closes a sold or lost room's controls. Draws the page as the chosen
//! mockup: the vessel fills with the progress to the next ectoplasm, the plaque shows whole levels ("7 / 10"), the path
//! from the vessel to the chosen product is green and the chosen product has the bright gold frame.
void GameMode::refreshGhostRoomWindow()
{
    Player* player = mGameMap->getLocalPlayer();
    // A sold or lost room hands the window to another own ghost room; without one it closes
    Tile* tile = findOwnGhostRoomTile();
    if(player == nullptr || player->getSeat() == nullptr || tile == nullptr)
    {
        hideGhostRoomWindow();
        return;
    }
    mGhostRoomX = tile->getX();
    mGhostRoomY = tile->getY();
    Seat* seat = player->getSeat();
    CEGUI::Window* page = mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage");
    // Only the progress to the next ectoplasm: every full one is already an item next to its cauldron
    const double perEctoplasm = RoomGhostRoom::getLevelsPerEctoplasm(*seat);
    const double progress = perEctoplasm > 0.0 ? std::fmod(seat->getEctoplasmLevels(), perEctoplasm) : 0.0;
    // Whole levels as in the mockup; a fractional target keeps one decimal so it is never rounded away.
    std::ostringstream text;
    text << static_cast<int64_t>(std::floor(progress + 1e-9)) << " / ";
    if(std::fabs(perEctoplasm - std::floor(perEctoplasm + 0.5)) < 1e-9)
        text << static_cast<int64_t>(std::floor(perEctoplasm + 0.5));
    else
        text << std::fixed << std::setprecision(1) << perEctoplasm;
    page->getChild("GhostBarText")->setText(text.str());
    const float fraction = perEctoplasm > 0.0 ?
        std::max(0.0f, std::min(1.0f, static_cast<float>(progress / perEctoplasm))) : 0.0f;
    // The dark cover hides the part of the glass that is not filled yet; it shrinks from the top as ectoplasm rises.
    const float glassTop = 0.223f;
    const float glassBottom = 0.815f;
    CEGUI::Window* empty = page->getChild("Vessel/Empty");
    empty->setArea(CEGUI::URect(CEGUI::UDim(0.165f, 0.0f), CEGUI::UDim(glassTop, 0.0f), CEGUI::UDim(0.895f, 0.0f),
        CEGUI::UDim(glassTop + (glassBottom - glassTop) * (1.0f - fraction), 0.0f)));
    empty->setVisible(fraction < 1.0f);
    // A locked choice is shown grey; the validated effective choice remains the mana still.
    const GhostProduct chosen = RoomGhostRoom::getChosenApparatus(*seat);
    const char* const names[] = {"GhostProductButton", "Product1", "Product2"};
    const GhostProduct kinds[] = {GhostProduct::mana, GhostProduct::research, GhostProduct::crystal};
    const char* const activePath = "FF62E06A";
    const char* const idlePath = "FF6E6A5E";
    uint32_t chosenIndex = 0;
    for(uint32_t index = 0; index < 3; ++index)
    {
        const bool unlocked = RoomGhostRoom::isApparatusUnlocked(*seat, kinds[index]);
        CEGUI::Window* button = page->getChild(names[index]);
        button->setEnabled(unlocked);
        button->getChild("Lock")->setVisible(!unlocked);
        button->getChild("Image")->setAlpha(unlocked ? 1.0f : 0.35f);
        button->getChild("Image")->setProperty("ImageColours", unlocked ? "FFFFFFFF" : "FF707070");
        button->getChild("Selected")->setVisible(chosen == kinds[index]);
        if(chosen == kinds[index])
            chosenIndex = index;
    }
    // Stem from the vessel, trunk halves and one branch per product: the way to the chosen product is green.
    page->getChild("Stem")->setProperty("ImageColours", activePath);
    page->getChild("TrunkUp")->setProperty("ImageColours", chosenIndex == 0 ? activePath : idlePath);
    page->getChild("TrunkDown")->setProperty("ImageColours", chosenIndex == 2 ? activePath : idlePath);
    for(uint32_t index = 0; index < 3; ++index)
        page->getChild("Path" + Helper::toString(index))->setProperty("ImageColours", index == chosenIndex ? activePath : idlePath);
    mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage/Ratio2")->setText(
        Helper::toString(config.getRoomConfigDouble("GhostEctoplasmPerCrystal")) + " : 1");
    mUpdatingGhost = true;
    static_cast<CEGUI::ToggleButton*>(mRootWindow->getChild("RoomManagerWindow/Pages/GhostPage/GhostReviveButton"))->setSelected(seat->getGhostRevive());
    mUpdatingGhost = false;
}
