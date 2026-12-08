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

#ifndef SERVERNOTIFICATION_H
#define SERVERNOTIFICATION_H

#include "network/ODPacket.h"

#include <string>
#include <Ogre.h>

class Tile;
class Creature;
class MovableGameEntity;
class Player;

enum class ServerNotificationType
{
    // Negotiation for multiplayer
    loadLevel, // Tells the client to load the level: + string LevelFilename
    pickNick,
    addPlayers,
    removePlayers,
    startGameMode,
    newMap,
    addClass,
    clientAccepted,
    clientRejected,
    seatConfigurationRefresh,

    
    playerConfigChange,

    chat,
    //! A message of the server: + string text (a text reference, see Translation::makeReference, that each client
    //! shows in its own language), EventShortNoticeType, and for a creature notice string creature name, string
    //! class name, bool worker.
    chatServer,

    turnStarted,

    animatedObjectSetWalkPath,
    setObjectAnimationState,
    entityPickedUp,
    entityDropped,
    entityTeleported,
    entitySlapped,

    playerFighting, // Tells the player he is under attack or attacking
    playerNoMoreFighting, // Tells the player he is no longer under attack or attacking

    addEntity,
    removeEntity,
    entitiesRefresh,
    orientEntity,
    refreshPlayerSeat,
    setEntityOpacity,
    notifyCreatureInfo,
    notifyTileInfo,
    refreshCreatureVisDebug,
    restoreEverVisitedTiles,

    refreshSeatVisDebug,

    playSpatialSound, // Makes the client play a sound at tile coordinates.
    playRelativeSound, // Makes the client play a sound.

    pingCreateAllEntities,
    pingCreateDraggableTileContainer,
    pingDeleteDraggableTileContainer,
    pingEditorAskSetRoundedPositionDraggableTileContainer,
    markTiles,
    markEdgePlaces, // Places beyond the map edge marked or unmarked for digging.
    refreshTiles,
    refreshVisibleTiles,
    revealTiles,
    revealTraps,
    carryEntity,
    releaseCarriedEntity,

    skillTree,
    skillsDone,

    setPlayerSettings,

    setSpellCooldown,

    playerEvents,
    
    //! A text for the pointer or the context line: + string text (a text reference that each client resolves)
    displayText,

    //! \brief Answer to the editor asking what the waves of a wave portal are
    editorPortalWaveData,

    exit,

    // Sent only to clients that negotiated live nickname changes.
    playerNickChanged,

    // Owner-only aggregate counts, sent only after creature-panel negotiation.
    creaturePanel,

    // Presentation-only burst for successfully built or sold gameplay room tiles.
    roomConstructionEffect,

    // Presentation-only creature melee impact.
    creatureCombatImpact,

    // Presentation-only consumption of an authoritative chicken.
    creatureChickenFeeding,

    // Owner-only reply to a production query or reorder request.
    trapProductionQueue,

    //! The team of a seat changed (an alliance of a level script): + int32_t seatId, int32_t teamId
    seatTeam,
    //! Score and room timer of a sandbox level: + int32_t score, int32_t target (0: none), string name of the
    //! next room that becomes available (empty: none; a text reference), int32_t seconds until it, uint32_t number of
    //! bonus objectives, then per bonus: string text (a text reference or a plain text), int32_t points, bool awarded.
    sandboxStatus,
    //! The score of a sandbox realm reached its target: + string name of the realm, string level file of the
    //! next realm (empty: none), string text (a text reference).
    sandboxRealmComplete,

    // Owner-only start of the defeat sequence for a defeated human player:
    // + int32_t conquerorSeatId (-1 if unknown), int32_t heartTileX, int32_t heartTileY (-1/-1 if unknown).
    // Appended last so that no existing numeric value changes.
    playerDefeated,

    // Owner-only debriefing counters, sent right after playerDefeated:
    // + int32_t elapsedSeconds, bool levelWon, int32_t seatCount, then per seat:
    // int32_t seatId and 6 uint32_t (keepers defeated, creatures killed, heroes destroyed,
    // rooms captured, items made, creatures converted).
    // Appended last so that no existing numeric value changes.
    levelStatistics,

    // Owner-only dungeon heart health for the ring of the top-left badge:
    // + float healthFraction (0 to 1, heart health / maximum heart health), bool underAttack,
    // double heartHP (whole points, for the tooltip), double heartMaxHP.
    // Sent to a human owner when the fraction changed by at least one percentage point or the whole
    // heart HP changed, when the heart is destroyed, and once when the game starts or is loaded.
    // Appended last so that no existing numeric value changes.
    heartHealth,

    //! \brief Answer to askCasinoPayout: tile and payout level of the casino on it
    // Appended last so that no existing numeric value changes.
    casinoPayout,
    //! The player now possesses the creature: + string creatureName
    possessionStart,
    //! The player no longer possesses a creature: + bool lost (the creature fell: dead, knocked out or gone)
    possessionEnd,
    //! Answer to editorRegionEdit, all the region markers of the level script:
    //! + uint32_t count, then per region: string name and 4 int32_t (the corners).
    editorRegionData,
    //! The wall torches the receiving player may see (see GameMap::getWallTorches): + bool full (true: the
    //! list replaces all torches), uint32_t number of removed torches, then per torch int32_t x, int32_t y,
    //! int32_t direction; uint32_t number of added torches, then per torch int32_t x, int32_t y,
    //! int32_t direction (WallTorches::getDirX/getDirY: where the open tile is, seen from the wall),
    //! int32_t seatId of the wall owner. Sent once when a client joins or loads (the whole list) and when
    //! the torches or the tiles the player sees change. Inserted before cosmeticEvent; trapEffect and
    //! timeLimit retain their relative order before the appended campaign victory.
    wallTorches,
    //! A short cosmetic note that something happened (a mood change, a full treasury, a blow, a missile
    //! launch): + a CosmeticEvent (see network/CosmeticEvent.h). Only sent to clients that negotiated
    //! cosmetic events; an older client never gets it. Inserted before creatureAppearance; trapEffect
    //! and timeLimit retain their relative order before the appended campaign victory.
    cosmeticEvent,
    //! The server assigned a Dungeonbook appearance to a creature after it spawned (the portrait manifest
    //! was not available before): + string creature name, string appearance token. Sent once to the
    //! human players that see the creature; clients that see it later get it with the creature data.
    //! Inserted before relationshipTier; trapEffect and timeLimit retain their existing positions.
    creatureAppearance,
    //! Owner-only tier of a creature pair that changed (or the current tier, sent once when a
    //! client joins or a game is loaded): + string creatureA, string creatureB, int32_t tier
    //! (RelationshipTier), bool replay (true: replay of the current tier, no Dungeonbook post).
    //! Only sent when the creature relationships option is on.
    relationshipTier,
    //! A hatchery animal changed its kind (egg hatched, chick grew up): + string name, uint32_t kind
    //! (ChickenKind). Sent to the human players that see it, only when the kind changes.
    chickenKindChanged,
    //! Two roosters of one hatchery fight: + string first rooster, string second rooster, uint32_t phase
    //! (0 = the fight starts, 1 = it is over and the first rooster won, 2 = it was called off). The server draws
    //! the winner. Sent to the human players that see the first rooster, only when the phase changes.
    chickenFight,
    //! The places of the straw nests of a hatchery (the server alone computes them, the clients only draw them):
    //! + string room name, uint32_t count, then per nest: float x, float y, float angle in degrees. Sent to the
    //! human players when the places of the hatchery change and once to a client that joined or loaded.
    //! Inserted before trapEffect; trapEffect and timeLimit retain their existing positions.
    hatcheryNests,
    //! Rooster flight to or from a coop roof: string name, start Vector3, goal Vector3, uint32_t total turns,
    //! float turns that are over (a client that joins in the middle starts there).
    chickenRoofFlight,
    //! Exact rooster/hen pair for the mounting pose: two animal names (rooster, hen).
    chickenMount,
    //! Presentation-only effect of a trap or door, sent to the human seats that see the tile:
    //! + int32_t kind (TrapEffectKind), int32_t tileX, int32_t tileY, string type name of the trap or door
    //! (e.g. Alarm, DoorSteel), float health fraction (0 to 1, doors only, else 1).
    //! Inserted before timeLimit, which retains its existing position.
    trapEffect,
    //! The time left until the level is lost: + int32_t seconds (-1: there is no time limit), then an
    //! int32_t with the seconds left until the next hero wave of a level script (-1: none is shown)
    timeLimit,
    //! \brief Owner-only campaign victory after levelStatistics and saved progress: string goalsDisplay (one text or
    //! text reference per line).
    //! Appended so existing notification values remain unchanged.
    campaignVictory,
    //! \brief Owner-only merchant stock, deal history, margin and reservation-mode snapshot.
    merchantWindow,
    //! \brief Owner-only merchant settings: int32_t margin, string fair/profit mode.
    merchantSettings,
    //! \brief Owner-only cauldron progress, herb stocks and laboratory-mode snapshot.
    labWindow,
    //! \brief Owner-only laboratory settings: int32_t production mode.
    labSettings,
    //! \brief Answer to askTavernWindow, owner only: + int32_t tileX, int32_t tileY (a tile of the tavern),
    //! uint32_t payer (TavernPayer), bool beerResearched, double beerPrice (gold per beer), bool hasMinimumBlock.
    //! Appended last so that no existing numeric value changes.
    tavernWindow,
    //! \brief Answer to askTavernPayer, owner only: + int32_t tileX, int32_t tileY, uint32_t payer (TavernPayer)
    //! Appended last so that no existing numeric value changes.
    tavernPayer,
    //! Keeper preferences (int32_t payer, int32_t threshold, bool healOn), uint32_t patient count,
    //! then patient rows: string creature, string class, bool worker, double HP, double maxHP,
    //! double remaining seconds (negative while paused).
    infirmaryWindow,
    //! Current keeper preferences: int32_t payer, int32_t threshold, bool healOn.
    infirmarySettings,
    //! Owner-only ghost controls: int32_t x, y, uint32_t product, bool revive.
    ghostRoomSettings,
    //! \brief Answer to askSpaPayer, owner only: + int32_t tileX, int32_t tileY (a tile of the lava spa),
    //! uint32_t payer (SpaPayer), double bathPrice (gold per bath, the beer price).
    //! Appended after infirmarySettings so that no existing numeric value changes.
    spaPayer,
    //! \brief A creature jumps from the springboard of a lava spa into the mud (presentation only), sent to the
    //! human seats that see the jump: + string creature name, Vector3 start, Vector3 goal, uint32_t total turns,
    //! float turns that are over (a client that joins in the middle starts there).
    //! Appended after spaPayer so that no existing numeric value changes.
    creatureJump,
    //! \brief Current owner worker settings, returned even if a requested change is refused.
    workerSettings,
    //! \brief Complete current roster and profile statistics of allied creatures.
    dungeonbookRoster,
    //! \brief Seconds left of the hand cooldown of a campaign level (HL2), sent to the human keeper when it starts,
    //! when a pickup is refused and when a saved game is loaded: + double seconds.
    //! Appended after dungeonbookRoster so that no existing numeric value changes.
    setHandCooldown,
    //! \brief The server does not start the game the receiving client asked for with seatConfigurationSet:
    //! + int32_t reason (StartGameRefusal::Reason). Sent only to the client that asked.
    //! Appended after setHandCooldown so that no existing numeric value changes.
    startGameRefused,
    //! The skill bar of the possession view, sent to the human player that possesses a creature when the
    //! possession starts, every turn and after a skill key: + uint32_t count (at most PossessionBarRules::MAX_SLOTS),
    //! then per key slot string icon image, double turns of recovery left, double turns of the whole recovery,
    //! bool usable (the creature has the mana). Appended after startGameRefused so that no existing numeric value
    //! changes.
    possessionSkillBar,
    //! \brief The tutorial window of the human keeper (level script actions tutorialstep, tutorialhint, tutorialglow,
    //! tutorialarrow, tutorialclose), sent when it changes and when a saved game is loaded: + bool shown, int64_t step,
    //! int64_t total, bool continue, string hintId, string voice, string text, string glow (HUD button, empty for none),
    //! bool arrow, int32_t arrowX, int32_t arrowY. Appended after possessionSkillBar so that no existing numeric value
    //! changes.
    tutorialWindow
};

ODPacket& operator<<(ODPacket& os, const ServerNotificationType& nt);
ODPacket& operator>>(ODPacket& is, ServerNotificationType& nt);

//! \brief A data structure used to send messages to the clients
class ServerNotification
{
    friend class ODServer;

    public:
        /*! \brief Creates a message to be sent to concernedPlayer. If concernedPlayer is null, the message will be sent to
         *         every connected player.
         */
        ServerNotification(ServerNotificationType type, Player* concernedPlayer);
        virtual ~ServerNotification()
        {}

        ODPacket mPacket;

        //! \brief Returns the diagnostic name of the notification type.
        static std::string typeString(ServerNotificationType type);

    private:
        ServerNotificationType mType;
        Player *mConcernedPlayer;
};

#endif // SERVERNOTIFICATION_H
