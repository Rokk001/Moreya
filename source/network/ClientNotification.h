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

#ifndef CLIENTNOTIFICATION_H
#define CLIENTNOTIFICATION_H

#include "network/ODPacket.h"

enum class ClientNotificationType
{
    // Communication with server
    hello,
    levelOK, // Tells the server the level loading was ok.
    setNick,
    readyForSeatConfiguration,
    // Messages that should be sent only by the client side of the server
    // (where the game configuration is done)
    seatConfigurationSet,
    seatConfigurationRefresh,

    chat,

    // Notification in game
    askEntityPickUp,
    askHandDrop,
    askMarkTiles,
    askBuildRoom,
    askSellRoomTiles,
    askBuildTrap,
    askSellTrapTiles,
    ackNewTurn,
    askCreatureInfos,
    askTileInfos,
    askPickupWorker,
    askPickupFighter,
    askSlapEntity,
    askCastSpell,
    askSetSkillTree,
    askSetPlayerSettings,

    askSaveMap,
    askExecuteConsoleCommand,
    notifyTileRevealed,
    
    //  Editor
    createAllEntities,
    editorAskChangeTile,
    editorAskChangeTiles,
    editorAskCreateDraggableTileContainer,    
    editorAskDeleteDraggableTileContainer,
    editorAskMoveDeltaDraggableTileContainer,
    editorAskSetRoundedPositionDraggableTileContainer,
    editorAskCopyRoom,
    editorAskBuildRoom,
    editorAskCopyTrap,
    editorAskBuildTrap,
    editorAskBuildTrapWithActivation,
    editorAskDestroyRoomTiles,
    editorAskDestroyTrapTiles,
    editorAskRevealTiles,
    editorAskRevealRooms,
    editorAskRevealTraps,
    editorCreateWorker,
    editorCreateFighter,
    editorAskCreateMapLight,
    editorSetCreatureLevel,
    editorAskPortalWaveData,
    editorSetPortalWaveData,

    // Append new messages to preserve existing network and replay identifiers.
    changeNick,
    askHandDropAll,

    askTrapProductionQueue,
    askMoveTrapProductionOrder,

    //! \brief Asks for the payout level of the casino on a tile and optionally sets it
    askCasinoPayout,

    //! \brief Editor: creates a special gift box on a tile
    editorCreateGiftBox,

    // Sandbox mode
    askSandboxTakeHero, // Asks for a hero in the hand: + string className + uint32_t level
    askSandboxInvasion, // Asks for hero waves: + bool continual (false = one wave)
    //! Possession: the direction the possessed creature should walk (Vector2, zero to stop)
    askPossessMove,
    //! Possession: the player wants to leave the possessed creature
    askPossessExit,
    //! Possession: left click attack (or the work of a worker with no enemy in front of it), sent again while the
    //! button is held, the direction the creature looks at (Vector2)
    askPossessAttack,
    //! Possession: use the creature skill of the given slot (uint32_t, 0 to 19: keys 1-9, 0 then Shift+1 to Shift+0)
    //! in the given direction (Vector2)
    askPossessSkill,
    //! Editor: change or list the region markers of the level script:
    //! + int32_t operation (an EditorRegionOperation), string name, 4 int32_t (corners, set only).
    //! The server always answers with editorRegionData.
    editorRegionEdit,
    //! Use a stored special (the button of the special was pressed): + int32_t giftBoxType
    askUseSpecial,
    //! \brief Requests the owner's current merchant stock and history, without further fields.
    askMerchantWindow,
    //! \brief Requests merchant settings: int32_t margin, string fair/profit mode.
    askMerchantSettings,
    //! \brief Buys merchant stock for the keeper: uint32_t goods index.
    askMerchantBuy,
    //! \brief Requests the owner's cauldron progress and herb stock, without further fields.
    askLabWindow,
    //! \brief Requests a laboratory production mode: int32_t mode.
    askLabSetting,
    //! Asks for the state shown in the window of a tavern (who pays, whether beer is researched): + int32_t tileX,
    //! int32_t tileY (a tile of the tavern). The server answers with tavernWindow.
    askTavernWindow,
    //! Sets who pays for the beer of a tavern: + int32_t tileX, int32_t tileY, uint32_t payer (TavernPayer).
    //! Only the owner can set it; the server answers with tavernPayer.
    askTavernPayer,
    //! Subscribe to patient updates: bool open.
    askInfirmaryWindow,
    //! Set keeper preferences: int32_t payer, int32_t threshold, bool healOn.
    askInfirmarySettings,
    //! Ghost controls: int32_t x, y, uint32_t product, bool revive, bool isSet.
    askGhostRoomSettings,
    //! Asks for or sets who pays for a bath of a lava spa: + int32_t tileX, int32_t tileY (a tile of the spa),
    //! uint32_t payer (SpaPayer), bool isSet (false only asks). Only the owner can set it; the server answers
    //! with spaPayer.
    askSpaPayer,
    //! \brief Requests or updates the owner worker settings; uint32 isSet followed by a complete record when set.
    askWorkerSettings,
    //! \brief Subscribes to the allied Dungeonbook roster while its window is open.
    askDungeonbookRoster,
    //! \brief The attacked keeper opens the Moreya gate before the countdown of the raid ends, without further fields.
    askOpenRaidGate,
    //! \brief A command of the keeper's group window (combat system K2/K3): uint32_t operation (CombatGroupOperation),
    //! then setMode: bool manual; moveMember: std::string creature, uint32_t groupId (0 = out of its group);
    //! createGroup: nothing; removeGroup: uint32_t groupId; setLeader: uint32_t groupId, std::string creature. The
    //! groups come back with the next seat update.
    askCombatGroupEdit,
    //! \brief An input of the keeper that the tutorial and the campaign hints wait for: + string event (camera:moved,
    //! camera:zoomed, camera:turned, menu:<name> or continue:<step>, see LevelScript::isPlayerInputEvent). The server
    //! counts it for the level script under the tag of the keeper's seat.
    askTutorialInput
};

//! \brief What an askCombatGroupEdit message asks the server to do with the groups of the keeper's seat.
enum class CombatGroupOperation
{
    //! Switch the whole dungeon between automatic and manual mode.
    setMode,
    //! Move a fighter into a group or out of its group (manual mode).
    moveMember,
    //! Create an empty group (manual mode).
    createGroup,
    //! Remove a group; its members become unassigned (manual mode).
    removeGroup,
    //! Name the leader of a group (manual mode).
    setLeader
};

//! \brief What an editorRegionEdit message asks the server to do with the region markers of the level script.
enum class EditorRegionOperation
{
    //! Only send the list of the region markers.
    list,
    //! Create the region with that name, or move it to the given corners if it exists.
    set,
    //! Remove the region with that name.
    remove
};

ODPacket& operator<<(ODPacket& os, const ClientNotificationType& nt);
ODPacket& operator>>(ODPacket& is, ClientNotificationType& nt);

/*! \brief A data structure used to pass messages to the clientNotificationProcessor thread.
 *
 */
class ClientNotification
{
    friend class ODClient;

public:
    ClientNotification(ClientNotificationType type);
    virtual ~ClientNotification()
    {}

    ODPacket mPacket;

    //! \brief Returns the diagnostic name, including merchant and laboratory request types.
    static std::string typeString(ClientNotificationType type);

private:
    ClientNotificationType mType;
};

#endif // CLIENTNOTIFICATION_H
